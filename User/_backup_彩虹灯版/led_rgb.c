#include "led_rgb.h"

/**
  * @brief  RGB 彩虹灯驱动实现
  *         工程里没有加入 stm32f10x_tim.c，这里直接操作 TIM3 寄存器
  */

#define RGB_GPIO_PORT   GPIOB
#define RGB_R_PIN       GPIO_Pin_5
#define RGB_G_PIN       GPIO_Pin_0
#define RGB_B_PIN       GPIO_Pin_1
#define RGB_GPIO_CLK    RCC_APB2Periph_GPIOB

#define RGB_PWM_ARR     255     /* 8 位 PWM 分辨率：0~255 */
#define RGB_PWM_PSC     71      /* 72MHz / (71+1) = 1MHz 计数频率 */

#define RGB_SPEED_NUM   3       /* 速度档位个数 */

/* 每次中断色相前进的角度：档位越高，一圈转得越快 */
static const uint8_t s_step_deg[RGB_SPEED_NUM] = {1, 2, 4};

/* 中断和主循环都会用到，必须 volatile */
static volatile uint16_t s_hue       = 0;   /* 当前色相 0~359 */
static volatile uint8_t  s_run       = 1;   /* 1 = 流动中，0 = 暂停 */
static volatile uint8_t  s_speed_idx = 1;   /* 速度档位：0 慢 / 1 中 / 2 快 */

static void HSV_To_RGB(uint16_t h, uint8_t s, uint8_t v,
                       uint8_t *r, uint8_t *g, uint8_t *b);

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
    TIM3->CCR2 = r;                     /* CH2 -> PB5 -> R */
    TIM3->CCR3 = g;                     /* CH3 -> PB0 -> G */
    TIM3->CCR4 = b;                     /* CH4 -> PB1 -> B */
}

/* 色相前进一格：暂停时什么都不做，CCR 保持原值，灯就停在当前颜色 */
void RGB_Step(void)
{
    uint8_t r, g, b;

    if (!s_run)
    {
        return;
    }

    s_hue = (uint16_t)((s_hue + s_step_deg[s_speed_idx]) % 360u);
    HSV_To_RGB(s_hue, 255, 255, &r, &g, &b);
    RGB_SetColor(r, g, b);
}

/* 暂停 / 继续 */
uint8_t RGB_ToggleRun(void)
{
    s_run ^= 1;
    return s_run;
}

/* 恢复流动（串口发 c 时用） */
uint8_t RGB_Resume(void)
{
    s_run = 1;
    return s_run;
}

/* 暂停并停在指定色相（串口发 0~5 时用） */
uint8_t RGB_HoldHue(uint16_t hue)
{
    uint8_t r, g, b;

    s_run = 0;
    s_hue = (uint16_t)(hue % 360u);
    HSV_To_RGB(s_hue, 255, 255, &r, &g, &b);
    RGB_SetColor(r, g, b);

    return s_run;
}

/* 快一档 */
uint8_t RGB_NextSpeed(void)
{
    s_speed_idx = (uint8_t)((s_speed_idx + 1) % RGB_SPEED_NUM);
    return s_speed_idx;
}

/* 慢一档 */
uint8_t RGB_PrevSpeed(void)
{
    s_speed_idx = (uint8_t)((s_speed_idx + RGB_SPEED_NUM - 1) % RGB_SPEED_NUM);
    return s_speed_idx;
}

/* 当前档位每 8ms 前进的角度 */
uint8_t RGB_GetStepDeg(void)
{
    return s_step_deg[s_speed_idx];
}

/* HSV 转 RGB：h 取 0~359，s/v 取 0~255，输出 8 位 R/G/B */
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

/*********************************************END OF FILE**********************/
