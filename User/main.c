#include "stm32f10x.h"

/**
  * @brief  野火指南者 STM32F103 单文件版
  *         七色灯（SysTick，每色精准 500ms）+ 蜂鸣器 + 按键中断 + 上位机控制
  *         + DHT11 温湿度：每 1 秒通过 USART1 打印到上位机串口助手
  *
  *         硬件：R/G/B  -> PB5/PB0/PB1（TIM3_CH2/3/4，共阳，低电平点亮）
  *               KEY1   -> PA0(EXTI0)   KEY2 -> PC13(EXTI13)，按下为高电平
  *               BEEP   -> PA8（高电平响，反了就改 BEEP_ON）
  *               DHT11  -> PE6（U16 接口第 2 脚 DATA，板载 4.7K 上拉；VDD=3V3，GND=GND）
  *               TX/RX  -> PA9/PA10（CH340G，115200 8N1）
  *
  *         串口助手设置：115200、8 数据位、无校验、1 停止位
  *         每隔 1 秒输出一行：Temp: 26 C   Humi: 55 %RH
  *         传感器没插或读失败输出：DHT11 read error
  *
  *         上位机（char 型，一个字符回一个字符，多个只回最后一位）：
  *               0 灯灭   1 灯亮   2 七色灯   3 蜂鸣器响   4 蜂鸣器不响
  *         按键：KEY1 灯亮/灯灭      KEY2 七色灯 开/停
  */

#define SEVEN_NUM   7           /* 七种颜色 */
#define SEVEN_MS    500         /* 每种颜色精准 500ms */
#define BEEP_ON     1           /* 1 = 高电平响，板子反了就改 0 */

/* DHT11 数据线：PE6（原理图 U16 第 2 脚 DATA，R71 4.7K 上拉到 3V3） */
#define DHT_PIN     6
#define DHT_LOW()   (GPIOE->BRR  = (1U << DHT_PIN))     /* 拉低 */
#define DHT_HIGH()  (GPIOE->BSRR = (1U << DHT_PIN))     /* 释放，靠上拉变高 */
#define DHT_IN()    (((GPIOE->IDR & (1U << DHT_PIN)) != 0) ? 1 : 0)

/* DWT 周期计数器：内核 72MHz，1us = 72 个周期，用来量 DHT11 的微秒脉宽 */
#define DWT_CTRL_REG     (*(volatile uint32_t *)0xE0001000UL)
#define DWT_CYCCNT_REG   (*(volatile uint32_t *)0xE0001004UL)
#define CYCLES_PER_US    72U

/* 七色：红 橙 黄 绿 青 蓝 紫 */
static const uint8_t s_seven[SEVEN_NUM][3] =
{
    {255,   0,   0}, {255, 127,   0}, {255, 255,   0}, {  0, 255,   0},
    {  0, 255, 255}, {  0,   0, 255}, {139,   0, 255}
};

/* 中断与主循环共用，必须 volatile */
static volatile uint32_t s_ms;          /* 开机毫秒数 */
static volatile uint8_t  s_seven_on;    /* 七色灯正在跑 */
static volatile uint8_t  s_seven_idx;   /* 当前颜色 0~6 */
static volatile uint16_t s_seven_ms;    /* 当前颜色已停留 ms */
static volatile uint8_t  s_rgb[3];      /* 当前占空比，判断灯亮没亮 */
static volatile char     s_rx_ch;       /* 最后收到的字符 */
static volatile uint8_t  s_rx_flag;
static volatile uint8_t  s_key1_evt, s_key2_evt;

static void Delay_ms(uint32_t nms);
static void RGB_Init(void);
static void RGB_SetColor(uint8_t r, uint8_t g, uint8_t b);
static void RGB_On(void);
static void RGB_Off(void);
static void RGB_SevenStart(void);
static void RGB_Toggle(void);
static uint8_t RGB_IsLit(void);
static void Beep(uint8_t on);
static void Key_Init(void);
static void Key_Process(void);
static void Tick_Init(void);
static void Uart_Init(void);
static void Uart_Process(void);
static void Uart_SendChar(char ch);
static void Uart_SendStr(const char *str);
static void Uart_SendUInt(uint16_t val);
static void DHT11_Init(void);
static uint8_t DHT11_Read(uint8_t *temp, uint8_t *humi);

int main(void)
{
    uint8_t  temp;
    uint8_t  humi;
    uint32_t last_ms = 0;

    RGB_Init();             /* TIM3 三路 PWM，上电全灭 */
    Key_Init();             /* PA8 输出 + PA0/PC13 外部中断 */
    Beep(0);                /* 上电不响 */
    Tick_Init();            /* SysTick 1ms：七色灯节拍 + 延时 */
    Uart_Init();            /* USART1 115200 */
    DHT11_Init();           /* PE6 单总线 + DWT 微秒计时 */

    Uart_SendStr("\r\n=== 0:off 1:on 2:seven 3:beep 4:silence ===\r\n");

    while (1)
    {
        Key_Process();      /* 按键：消抖 + 动作 */
        Uart_Process();     /* 串口：回显最后一位 + 执行指令 */

        /* 每 1 秒读一次 DHT11，温度湿度打印到串口助手 */
        if ((uint32_t)(s_ms - last_ms) >= 1000)
        {
            last_ms = s_ms;

            if (DHT11_Read(&temp, &humi))
            {
                Uart_SendStr("Temp: ");
                Uart_SendUInt(temp);
                Uart_SendStr(" C   Humi: ");
                Uart_SendUInt(humi);
                Uart_SendStr(" %RH\r\n");
            }
            else
            {
                Uart_SendStr("DHT11 read error\r\n");
            }
        }

        Delay_ms(1);
    }
}

/* ------------------------------ 基础延时 ------------------------------ */

/* 只读毫秒计数，不动 SysTick 配置 */
static void Delay_ms(uint32_t nms)
{
    uint32_t t = s_ms;

    while ((uint32_t)(s_ms - t) < nms)
    {
    }
}

/* ------------------------------ DHT11 温湿度 ------------------------------ */

/* PE6 配置成开漏输出（外部 4.7K 上拉，读 IDR 就是读总线电平）；
   DWT 周期计数器拿来测微秒级高电平宽度，不受 1ms SysTick 影响 */
static void DHT11_Init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPEEN;

    /* PE6：通用开漏输出 50MHz（CNF=01，MODE=11） */
    GPIOE->CRL &= ~(0x0FUL << (DHT_PIN * 4));
    GPIOE->CRL |=  (0x07UL << (DHT_PIN * 4));
    GPIOE->BSRR = (1U << DHT_PIN);                      /* 空闲释放总线，上拉为高 */

    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;     /* 开启 DWT */
    DWT_CYCCNT_REG = 0;
    DWT_CTRL_REG  |= 1UL;                               /* CYCCNT 开始计数 */
}

/* 读一次 DHT11：成功返回 1，temp/humi 为整数温度/湿度，失败返回 0 */
static uint8_t DHT11_Read(uint8_t *temp, uint8_t *humi)
{
    uint8_t  buf[5] = {0, 0, 0, 0, 0};
    uint8_t  i, j;
    uint32_t start;

    /* 1. 主机拉低 20ms 作为起始信号（DHT11 要求 >=18ms） */
    DHT_LOW();
    Delay_ms(20);

    /* 2. 主机释放总线，等 DHT11 应答：80us 低电平 + 80us 高电平 */
    DHT_HIGH();

    start = DWT_CYCCNT_REG;
    while (DHT_IN())                        /* 等传感器把总线拉低 */
    {
        if ((uint32_t)(DWT_CYCCNT_REG - start) > 100U * CYCLES_PER_US)
        {
            return 0;
        }
    }

    start = DWT_CYCCNT_REG;
    while (!DHT_IN())                       /* 应答低电平 80us */
    {
        if ((uint32_t)(DWT_CYCCNT_REG - start) > 160U * CYCLES_PER_US)
        {
            return 0;
        }
    }

    start = DWT_CYCCNT_REG;
    while (DHT_IN())                        /* 应答高电平 80us */
    {
        if ((uint32_t)(DWT_CYCCNT_REG - start) > 160U * CYCLES_PER_US)
        {
            return 0;
        }
    }

    /* 3. 收 40 位数据：每 bit 先 50us 低电平，再高电平
         高电平 26~28us 表示 0，70us 表示 1，取 40us 作分界 */
    for (i = 0; i < 5; i++)
    {
        for (j = 0; j < 8; j++)
        {
            start = DWT_CYCCNT_REG;
            while (!DHT_IN())               /* 等 50us 低电平结束 */
            {
                if ((uint32_t)(DWT_CYCCNT_REG - start) > 100U * CYCLES_PER_US)
                {
                    return 0;
                }
            }

            start = DWT_CYCCNT_REG;
            while (DHT_IN())                /* 量高电平持续多久 */
            {
                if ((uint32_t)(DWT_CYCCNT_REG - start) > 120U * CYCLES_PER_US)
                {
                    return 0;
                }
            }

            buf[i] <<= 1;
            if ((uint32_t)(DWT_CYCCNT_REG - start) > 40U * CYCLES_PER_US)
            {
                buf[i] |= 1;
            }
        }
    }

    /* 4. 校验：前 4 字节之和的低 8 位 == 第 5 字节 */
    if ((uint8_t)(buf[0] + buf[1] + buf[2] + buf[3]) != buf[4])
    {
        return 0;
    }

    *humi = buf[0];                         /* 湿度整数部分 %RH */
    *temp = buf[2];                         /* 温度整数部分 ℃ */
    return 1;
}

/* ------------------------------ 七色灯 ------------------------------ */

/* 三路 PWM：PB5/PB0/PB1 = TIM3_CH2/CH3/CH4 */
static void RGB_Init(void)
{
    GPIO_InitTypeDef gpio;
    volatile uint32_t i;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);

    gpio.GPIO_Pin   = GPIO_Pin_5 | GPIO_Pin_0 | GPIO_Pin_1;
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &gpio);

    for (i = 0; i < 8; i++)
    {
        __NOP();
    }

    TIM3->PSC  = 71;                    /* 1MHz 计数，PWM ≈ 3.9kHz */
    TIM3->ARR  = 255;
    TIM3->CCR2 = 0;
    TIM3->CCR3 = 0;
    TIM3->CCR4 = 0;

    TIM3->CCMR1 = (6 << 12) | (1 << 11);                    /* CH2 PWM1 */
    TIM3->CCMR2 = (6 << 4)  | (1 << 3)
                | (6 << 12) | (1 << 11);                    /* CH3 / CH4 PWM1 */

    TIM3->CCER  = (1 << 4)  | (1 << 5)                      /* CC2E | CC2P */
                | (1 << 8)  | (1 << 9)                      /* CC3E | CC3P */
                | (1 << 12) | (1 << 13);                    /* CC4E | CC4P */

    TIM3->EGR = TIM_EGR_UG;
    TIM3->SR  = 0;
    TIM3->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
}

static void RGB_SetColor(uint8_t r, uint8_t g, uint8_t b)
{
    s_rgb[0] = r;
    s_rgb[1] = g;
    s_rgb[2] = b;

    TIM3->CCR2 = r;
    TIM3->CCR3 = g;
    TIM3->CCR4 = b;
}

/* 1：灯亮（白光） */
static void RGB_On(void)
{
    s_seven_on = 0;
    RGB_SetColor(255, 255, 255);
}

/* 0：灯灭 */
static void RGB_Off(void)
{
    s_seven_on = 0;
    RGB_SetColor(0, 0, 0);
}

/* 2：七色灯，从红色开始，每 500ms 换一种 */
static void RGB_SevenStart(void)
{
    s_seven_idx = 0;
    s_seven_ms  = 0;
    RGB_SetColor(s_seven[0][0], s_seven[0][1], s_seven[0][2]);
    s_seven_on  = 1;
}

/* KEY2：七色灯 开 / 停 */
static void RGB_Toggle(void)
{
    if (s_seven_on)
    {
        s_seven_on = 0;
    }
    else
    {
        RGB_SevenStart();
    }
}

static uint8_t RGB_IsLit(void)
{
    return (uint8_t)((s_rgb[0] | s_rgb[1] | s_rgb[2]) != 0);
}

/* ------------------------------ 蜂鸣器 ------------------------------ */

/* PA8：0 不响 / 1 响 */
static void Beep(uint8_t on)
{
    uint8_t level = BEEP_ON ? on : (uint8_t)!on;

    if (level)
    {
        GPIO_SetBits(GPIOA, GPIO_Pin_8);
    }
    else
    {
        GPIO_ResetBits(GPIOA, GPIO_Pin_8);
    }
}

/* ------------------------------ 按键中断 ------------------------------ */

#define KEY1_DOWN()     (((GPIOA->IDR) & (1U << 0))  != 0)   /* 按下为高电平 */
#define KEY2_DOWN()     (((GPIOC->IDR) & (1U << 13)) != 0)

static void Key_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPCEN | RCC_APB2ENR_AFIOEN;

    /* PA8 蜂鸣器：推挽输出 */
    gpio.GPIO_Pin   = GPIO_Pin_8;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOA, &gpio);

    /* PA0、PC13：下拉输入（模式 1000 + ODR 写 0） */
    GPIOA->CRL &= ~(0x0FU << 0);
    GPIOA->CRL |=  (0x08U << 0);
    GPIOA->ODR &= ~(1U << 0);

    GPIOC->CRH &= ~(0x0FU << 20);
    GPIOC->CRH |=  (0x08U << 20);
    GPIOC->ODR &= ~(1U << 13);

    /* EXTI0 -> PA0，EXTI13 -> PC13（0=PA，1=PB，2=PC…） */
    AFIO->EXTICR[0] = (AFIO->EXTICR[0] & ~(0x0FU << 0)) | (0x0U << 0);
    AFIO->EXTICR[3] = (AFIO->EXTICR[3] & ~(0x0FU << 4)) | (0x2U << 4);

    /* 上升沿触发 */
    EXTI->FTSR &= ~(EXTI_FTSR_TR0 | EXTI_FTSR_TR13);
    EXTI->RTSR |=  (EXTI_RTSR_TR0 | EXTI_RTSR_TR13);

    EXTI->PR   =  (EXTI_PR_PR0 | EXTI_PR_PR13);
    EXTI->IMR |=  (EXTI_IMR_MR0 | EXTI_IMR_MR13);

    NVIC_SetPriority(EXTI0_IRQn, 1);
    NVIC_SetPriority(EXTI15_10_IRQn, 1);
    NVIC_EnableIRQ(EXTI0_IRQn);
    NVIC_EnableIRQ(EXTI15_10_IRQn);
}

/* 主循环里处理：20ms 消抖后执行动作，再放开中断线 */
static void Key_Process(void)
{
    if (s_key1_evt)
    {
        s_key1_evt = 0;
        Delay_ms(20);

        if (KEY1_DOWN())
        {
            if (RGB_IsLit())
            {
                RGB_Off();              /* KEY1：亮着就灭 */
            }
            else
            {
                RGB_On();               /* KEY1：灭着就亮 */
            }
        }

        EXTI->PR  = EXTI_PR_PR0;
        EXTI->IMR |= EXTI_IMR_MR0;
    }

    if (s_key2_evt)
    {
        s_key2_evt = 0;
        Delay_ms(20);

        if (KEY2_DOWN())
        {
            RGB_Toggle();               /* KEY2：七色灯 开 / 停 */
        }

        EXTI->PR   = EXTI_PR_PR13;
        EXTI->IMR |= EXTI_IMR_MR13;
    }
}

/* ------------------------------ SysTick ------------------------------ */

/* 72MHz / 72000 = 1ms，优先级最高，节拍最准 */
static void Tick_Init(void)
{
    NVIC_SetPriority(SysTick_IRQn, 0);

    SysTick->LOAD = 72000 - 1;
    SysTick->VAL  = 0;
    SysTick->CTRL = 0x00000007;         /* 内核时钟 + 中断 + 使能 */
}

void SysTick_Handler(void)
{
    s_ms++;

    if (!s_seven_on)                    /* 七色灯没跑就只计毫秒 */
    {
        return;
    }

    if (++s_seven_ms < SEVEN_MS)        /* 数满 500 个 1ms = 500ms */
    {
        return;
    }

    s_seven_ms  = 0;
    s_seven_idx = (uint8_t)((s_seven_idx + 1) % SEVEN_NUM);
    RGB_SetColor(s_seven[s_seven_idx][0],
                 s_seven[s_seven_idx][1],
                 s_seven[s_seven_idx][2]);
}

/* ------------------------------ 串口 ------------------------------ */

static void Uart_SendChar(char ch)
{
    while (!(USART1->SR & USART_SR_TXE));
    USART1->DR = (uint8_t)ch;
}

static void Uart_SendStr(const char *str)
{
    while (*str)
    {
        Uart_SendChar(*str++);
    }
}

/* 发送无符号整数（十进制，不依赖 printf） */
static void Uart_SendUInt(uint16_t val)
{
    char    buf[5];
    uint8_t n = 0;

    if (val == 0)
    {
        Uart_SendChar('0');
        return;
    }

    while (val > 0 && n < 5)
    {
        buf[n++] = (char)('0' + (val % 10));
        val /= 10;
    }

    while (n > 0)
    {
        Uart_SendChar(buf[--n]);
    }
}

/* PA9=TX，PA10=RX，115200 8N1 */
static void Uart_Init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN | RCC_APB2ENR_IOPAEN;

    GPIOA->CRH &= ~((0x0FU << 4) | (0x0FU << 8));
    GPIOA->CRH |=  ((0x0BU << 4) | (0x04U << 8));

    USART1->BRR = 625;                  /* 72MHz / 115200 */
    USART1->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE;

    NVIC_SetPriority(USART1_IRQn, 3);
    NVIC_EnableIRQ(USART1_IRQn);
}

/* 中断里只存最后一个字符 */
void USART1_IRQHandler(void)
{
    char ch;

    if (USART1->SR & USART_SR_RXNE)
    {
        ch = (char)(USART1->DR & 0xFF);     /* 读 DR 顺带清 RXNE */

        if (ch == '\r' || ch == '\n')       /* 回车换行不算字符 */
        {
            return;
        }

        s_rx_ch   = ch;                     /* 覆盖，只留最后一位 */
        s_rx_flag = 1;
    }
}

/* 等这一串发完（静默 15ms），回显最后一位，再执行指令 */
static void Uart_Process(void)
{
    char    ch;
    uint8_t quiet = 0;

    if (!s_rx_flag)
    {
        return;
    }

    do
    {
        ch = s_rx_ch;
        Delay_ms(5);

        if (s_rx_ch != ch)
        {
            quiet = 0;                      /* 又来新字符，重新计时 */
        }
        else
        {
            quiet++;
        }
    } while (quiet < 3);

    s_rx_flag = 0;

    Uart_SendChar(ch);                      /* 回显（char 型输出） */

    switch (ch)                             /* 执行指令 */
    {
        case '0': RGB_Off();        break;
        case '1': RGB_On();         break;
        case '2': RGB_SevenStart(); break;
        case '3': Beep(1);          break;
        case '4': Beep(0);          break;
        default:                    break;
    }
}

/* ------------------------------ 中断服务函数 ------------------------------ */

/* KEY1：PA0 -> EXTI0，先屏蔽，消抖交给主循环 */
void EXTI0_IRQHandler(void)
{
    if (EXTI->PR & EXTI_PR_PR0)
    {
        EXTI->PR   = EXTI_PR_PR0;
        EXTI->IMR &= ~EXTI_IMR_MR0;
        s_key1_evt = 1;
    }
}

/* KEY2：PC13 -> EXTI13，和 EXTI10~15 共用一个向量 */
void EXTI15_10_IRQHandler(void)
{
    if (EXTI->PR & EXTI_PR_PR13)
    {
        EXTI->PR    = EXTI_PR_PR13;
        EXTI->IMR  &= ~EXTI_IMR_MR13;
        s_key2_evt  = 1;
    }
}

/*********************************************END OF FILE**********************/
