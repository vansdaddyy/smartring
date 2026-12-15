#include "led_rgb.h"

/**
  * @brief  RGB 全彩灯驱动实现（TIM3 三路 PWM + 七色灯）
  *         工程里没有加入 stm32f10x_tim.c，这里直接操作 TIM3 寄存器
  *
  *         七色灯：红 橙 黄 绿 青 蓝 紫，每种颜色精准停留 500ms。
  *         换色节拍由 SysTick 的 1ms 中断提供（RGB_Tick1ms），
  *         数满 500 次正好 500ms，所以每个颜色都是精准的 500 毫秒。
  */

#define RGB_GPIO_PORT   GPIOB
#define RGB_R_PIN       GPIO_Pin_5
#define RGB_G_PIN       GPIO_Pin_0
#define RGB_B_PIN       GPIO_Pin_1
#define RGB_GPIO_CLK    RCC_APB2Periph_GPIOB

#define RGB_PWM_ARR     255     /* 8 位 PWM 分辨率：0~255 */
#define RGB_PWM_PSC     71      /* 72MHz / (71+1) = 1MHz 计数频率 */

#define SEVEN_NUM       7       /* 七色灯的颜色个数 */
#define SEVEN_MS        500     /* 每种颜色停留 500ms */

/* 七色：红 橙 黄 绿 青 蓝 紫（0~255 的 R/G/B 占空比） */
static const uint8_t s_seven[SEVEN_NUM][3] =
{
    {255,   0,   0},            /* 红 */
    {255, 127,   0},            /* 橙 */
    {255, 255,   0},            /* 黄 */
    {  0, 255,   0},            /* 绿 */
    {  0, 255, 255},            /* 青 */
    {  0,   0, 255},            /* 蓝 */
    {139,   0, 255}             /* 紫 */
};

/* 中断和主循环都会用到，必须 volatile */
static volatile uint8_t  s_seven_on  = 0;   /* 1 = 七色灯正在跑 */
static volatile uint8_t  s_seven_idx = 0;   /* 当前第几种颜色 0~6 */
static volatile uint16_t s_seven_ms  = 0;   /* 当前颜色已经停留多少 ms */
static volatile uint8_t  s_cur_r = 0;       /* 当前三路占空比，用来判断灯亮没亮 */
static volatile uint8_t  s_cur_g = 0;
static volatile uint8_t  s_cur_b = 0;

/* 三路 PWM 初始化：PB0/PB1 和 PB5 分别作为 TIM3 的 CH3/CH4/CH2 */
void RGB_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    volatile uint32_t i;

    /* 1. 开 GPIOB 和 TIM3 时钟 */
    RCC_APB2PeriphClockCmd(RGB_GPIO_CLK, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);

    /* 2. 三个引脚配置为复用推挽输出 */
    GPIO_InitStructure.GPIO_Pin   = RGB_R_PIN | RGB_G_PIN | RGB_B_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(RGB_GPIO_PORT, &GPIO_InitStructure);

    for (i = 0; i < 8; i++)             /* 稍作延时等时钟稳定 */
    {
        __NOP();
    }

    /* 3. 时基：1MHz 计数，PWM 频率 = 1MHz / 256 ≈ 3.9kHz，肉眼不闪 */
    TIM3->PSC  = RGB_PWM_PSC;
    TIM3->ARR  = RGB_PWM_ARR;
    TIM3->CCR2 = 0;
    TIM3->CCR3 = 0;
    TIM3->CCR4 = 0;

    /* 4. 四个通道配成 PWM1 模式，并使能预装载 */
    TIM3->CCMR1 = (6 << 12) | (1 << 11);            /* CH2：OC2M=PWM1，OC2PE=1 */
    TIM3->CCMR2 = (6 << 4)  | (1 << 3)              /* CH3：OC3M=PWM1，OC3PE=1 */
                | (6 << 12) | (1 << 11);            /* CH4：OC4M=PWM1，OC4PE=1 */

    /* 5. 使能 CH2/CH3/CH4，输出取反（共阳极，低电平点亮） */
    TIM3->CCER = (1 << 4)  | (1 << 5)               /* CC2E | CC2P */
               | (1 << 8)  | (1 << 9)               /* CC3E | CC3P */
               | (1 << 12) | (1 << 13);             /* CC4E | CC4P */

    /* 6. 产生更新事件把 PSC/ARR 装进影子寄存器，然后启动计数 */
    TIM3->EGR = TIM_EGR_UG;
    TIM3->SR  = 0;
    TIM3->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
}

/* 写三路占空比：0 全灭，255 全亮 */
void RGB_SetColor(uint8_t r, uint8_t g, uint8_t b)
{
    s_cur_r = r;
    s_cur_g = g;
    s_cur_b = b;

    TIM3->CCR2 = r;                     /* CH2 -> PB5 -> R */
    TIM3->CCR3 = g;                     /* CH3 -> PB0 -> G */
    TIM3->CCR4 = b;                     /* CH4 -> PB1 -> B */
}

/* 灯亮：三路全开，白光 */
void RGB_On(void)
{
    s_seven_on = 0;                     /* 亮灯优先，先把七色灯停掉 */
    RGB_SetColor(255, 255, 255);
}

/* 灯灭：三路全关 */
void RGB_Off(void)
{
    s_seven_on = 0;
    RGB_SetColor(0, 0, 0);
}

/* 七色灯：从红色开始，每 500ms 换一种 */
void RGB_SevenStart(void)
{
    s_seven_idx = 0;
    s_seven_ms  = 0;
    RGB_SetColor(s_seven[0][0], s_seven[0][1], s_seven[0][2]);
    s_seven_on  = 1;                    /* 最后再开，避免中断里读到半截状态 */
}

/* 停七色灯：停在当前颜色上，不灭灯 */
void RGB_SevenStop(void)
{
    s_seven_on = 0;
}

/* 开 / 停 七色灯，返回 1 表示正在跑 */
uint8_t RGB_SevenToggle(void)
{
    if (s_seven_on)
    {
        s_seven_on = 0;
    }
    else
    {
        RGB_SevenStart();
    }

    return s_seven_on;
}

uint8_t RGB_IsSeven(void)
{
    return s_seven_on;
}

/* 灯亮没亮：三路只要有一路不为 0 就算亮 */
uint8_t RGB_IsLit(void)
{
    return (uint8_t)((s_cur_r | s_cur_g | s_cur_b) != 0);
}

uint8_t RGB_GetSevenIndex(void)
{
    return s_seven_idx;
}

/* SysTick 里每 1ms 调一次：数满 500 次（=500ms）换下一个颜色 */
void RGB_Tick1ms(void)
{
    if (!s_seven_on)
    {
        return;
    }

    if (++s_seven_ms < SEVEN_MS)
    {
        return;
    }

    s_seven_ms  = 0;
    s_seven_idx = (uint8_t)((s_seven_idx + 1) % SEVEN_NUM);
    RGB_SetColor(s_seven[s_seven_idx][0],
                 s_seven[s_seven_idx][1],
                 s_seven[s_seven_idx][2]);
}

/*********************************************END OF FILE**********************/
