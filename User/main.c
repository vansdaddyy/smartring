#include "stm32f10x.h"

/**
  * @brief  野火指南者 STM32F103 全彩RGB灯（彩虹灯）
  *         用 TIM3 三路 PWM 驱动，色相 0~359 循环一周即为一道彩虹
  *
  *         硬件连接（见指南者原理图）：
  *           R -> PB5  (TIM3_CH2，串 470R)
  *           G -> PB0  (TIM3_CH3，串 330R)
  *           B -> PB1  (TIM3_CH4，串 100R)
  *         板上 RGB 灯为共阳极（公共端接 3V3），引脚输出低电平点亮，
  *         所以 PWM 输出极性取反，CCR 值越大越亮。
  *
  *         注：工程里只编译了 gpio/rcc/misc，没有加入 stm32f10x_tim.c，
  *             这里直接操作 TIM3 寄存器，无需改动工程文件。
  */

#define RGB_GPIO_PORT   GPIOB
#define RGB_R_PIN       GPIO_Pin_5
#define RGB_G_PIN       GPIO_Pin_0
#define RGB_B_PIN       GPIO_Pin_1
#define RGB_GPIO_CLK    RCC_APB2Periph_GPIOB

#define RGB_PWM_ARR     255     /* 8 位 PWM 分辨率：0~255 */
#define RGB_PWM_PSC     71      /* 72MHz / (71+1) = 1MHz 计数频率 */

static void RGB_PWM_Init(void);
static void RGB_SetColor(uint8_t r, uint8_t g, uint8_t b);
static void HSV_To_RGB(uint16_t h, uint8_t s, uint8_t v,
                       uint8_t *r, uint8_t *g, uint8_t *b);
static void delay_ms(uint32_t nms);

int main(void)
{
    uint16_t hue;
    uint8_t r, g, b;

    RGB_PWM_Init();                     /* 上电默认全灭 */

    while (1)
    {
        /* 色相从 0° 走到 359°，红-黄-绿-青-蓝-品红-红，完整一圈彩虹 */
        for (hue = 0; hue < 360; hue++)
        {
            HSV_To_RGB(hue, 255, 255, &r, &g, &b);
            RGB_SetColor(r, g, b);
            delay_ms(8);                /* 一圈约 2.9 秒，改小跑得更快 */
        }
    }
}

/* 三路 PWM 初始化：PB0/PB1 与 PB5 复用为 TIM3 的 CH3/CH4/CH2 */
static void RGB_PWM_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    volatile uint32_t i;

    /* 1. 打开 GPIOB 与 TIM3 时钟 */
    RCC_APB2PeriphClockCmd(RGB_GPIO_CLK, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);

    /* 2. 三个引脚配成复用推挽输出 */
    GPIO_InitStructure.GPIO_Pin   = RGB_R_PIN | RGB_G_PIN | RGB_B_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(RGB_GPIO_PORT, &GPIO_InitStructure);

    for (i = 0; i < 8; i++)             /* 等外设时钟稳定 */
    {
        __NOP();
    }

    /* 3. 时基：1MHz 计数，PWM 频率 = 1MHz / 256 ≈ 3.9kHz，人眼不闪 */
    TIM3->PSC  = RGB_PWM_PSC;
    TIM3->ARR  = RGB_PWM_ARR;
    TIM3->CCR2 = 0;
    TIM3->CCR3 = 0;
    TIM3->CCR4 = 0;

    /* 4. 三个通道均设为 PWM1 模式，并使能预装载 */
    TIM3->CCMR1 = (6 << 12) | (1 << 11);            /* CH2：OC2M=PWM1，OC2PE=1 */
    TIM3->CCMR2 = (6 << 4)  | (1 << 3)              /* CH3：OC3M=PWM1，OC3PE=1 */
                | (6 << 12) | (1 << 11);            /* CH4：OC4M=PWM1，OC4PE=1 */

    /* 5. 使能 CH2/CH3/CH4，并把输出极性取反（共阳极，低电平点亮） */
    TIM3->CCER = (1 << 4)  | (1 << 5)               /* CC2E | CC2P */
               | (1 << 8)  | (1 << 9)               /* CC3E | CC3P */
               | (1 << 12) | (1 << 13);             /* CC4E | CC4P */

    /* 6. 产生更新事件让 PSC/ARR 立即生效，清标志后启动计数 */
    TIM3->EGR = TIM_EGR_UG;
    TIM3->SR  = 0;
    TIM3->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
}

/* 写入三路占空比：0 全灭，255 全亮 */
static void RGB_SetColor(uint8_t r, uint8_t g, uint8_t b)
{
    TIM3->CCR2 = r;                     /* CH2 -> PB5 -> R */
    TIM3->CCR3 = g;                     /* CH3 -> PB0 -> G */
    TIM3->CCR4 = b;                     /* CH4 -> PB1 -> B */
}

/* HSV 转 RGB（h: 0~359，s/v: 0~255），输出 8 位 R/G/B */
static void HSV_To_RGB(uint16_t h, uint8_t s, uint8_t v,
                       uint8_t *r, uint8_t *g, uint8_t *b)
{
    uint8_t region, f;
    uint16_t p, q, t;

    if (h >= 360)
    {
        h %= 360;
    }
    region = h / 60;
    f = (uint8_t)((h % 60) * 255 / 60);

    p = (uint16_t)v * (255 - s) / 255;
    q = (uint16_t)v * (255 - (uint16_t)s * f / 255) / 255;
    t = (uint16_t)v * (255 - (uint16_t)s * (255 - f) / 255) / 255;

    switch (region)
    {
        case 0:  *r = v;  *g = t;  *b = p;  break;
        case 1:  *r = q;  *g = v;  *b = p;  break;
        case 2:  *r = p;  *g = v;  *b = t;  break;
        case 3:  *r = p;  *g = q;  *b = v;  break;
        case 4:  *r = t;  *g = p;  *b = v;  break;
        default: *r = v;  *g = p;  *b = q;  break;
    }
}

/* 基于 SysTick 的毫秒延时，系统时钟 72MHz */
static void delay_ms(uint32_t nms)
{
    uint32_t temp;

    SysTick->LOAD = 72000 - 1;
    SysTick->VAL  = 0;
    SysTick->CTRL = 0x00000005;         /* 内核时钟 + 使能计数 */

    while (nms--)
    {
        do
        {
            temp = SysTick->CTRL;
        } while ((temp & 0x01) && !(temp & (1 << 16)));
    }

    SysTick->CTRL = 0x00000004;         /* 关闭计数 */
    SysTick->VAL  = 0;
}

/*********************************************END OF FILE**********************/
