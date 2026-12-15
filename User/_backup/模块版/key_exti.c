#include "key_exti.h"
#include "led_rgb.h"
#include "timer_tick.h"

/**
  * @brief  按键外部中断实现
  *         中断里只做三件事：清标志、屏蔽中断线、置事件位；
  *         20ms 消抖和真正动作放到主循环的 KEY_Process() 里做
  */

/* 板上按键按下接 3V3，读到 1 即为按下 */
#define KEY1_DOWN()     (((GPIOA->IDR) & (1U << 0))  != 0)
#define KEY2_DOWN()     (((GPIOC->IDR) & (1U << 13)) != 0)

static volatile uint8_t s_key1_evt = 0;     /* KEY1 事件标志 */
static volatile uint8_t s_key2_evt = 0;     /* KEY2 事件标志 */

/* KEY1->PA0->EXTI0，KEY2->PC13->EXTI13 */
void KEY_Init(void)
{
    /* 1. 开 GPIOA / GPIOC / 复用功能(AFIO) 时钟，AFIO 不开 EXTI 映射无效 */
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPCEN | RCC_APB2ENR_AFIOEN;

    /* 2. PA0、PC13 配成下拉输入：模式 1000，ODR 写 0 就是下拉 */
    GPIOA->CRL &= ~(0x0FU << 0);
    GPIOA->CRL |=  (0x08U << 0);
    GPIOA->ODR &= ~(1U << 0);

    GPIOC->CRH &= ~(0x0FU << 20);
    GPIOC->CRH |=  (0x08U << 20);
    GPIOC->ODR &= ~(1U << 13);

    /* 3. 把 EXTI0 映射到 PA0，EXTI13 映射到 PC13（0=PA，1=PB，2=PC…） */
    AFIO->EXTICR[0] = (AFIO->EXTICR[0] & ~(0x0FU << 0)) | (0x0U << 0);   /* EXTI0  -> PA */
    AFIO->EXTICR[3] = (AFIO->EXTICR[3] & ~(0x0FU << 4)) | (0x2U << 4);   /* EXTI13 -> PC */

    /* 4. 只开上升沿（按键按下瞬间），关掉下降沿 */
    EXTI->FTSR &= ~(EXTI_FTSR_TR0 | EXTI_FTSR_TR13);
    EXTI->RTSR |=  (EXTI_RTSR_TR0 | EXTI_RTSR_TR13);

    /* 5. 先清一次挂起标志，再把对应的中断线打开 */
    EXTI->PR    =  (EXTI_PR_PR0 | EXTI_PR_PR13);
    EXTI->IMR  |=  (EXTI_IMR_MR0 | EXTI_IMR_MR13);

    /* 6. NVIC：按键设 1，串口设 3，数值越大优先级越低 */
    NVIC_SetPriority(EXTI0_IRQn, 1);
    NVIC_SetPriority(EXTI15_10_IRQn, 1);
    NVIC_EnableIRQ(EXTI0_IRQn);
    NVIC_EnableIRQ(EXTI15_10_IRQn);
}

/* 主循环里处理按键事件：消抖 + 执行动作 + 重新打开中断线 */
void KEY_Process(void)
{
    if (s_key1_evt)
    {
        s_key1_evt = 0;
        Delay_ms(20);                       /* 软件消抖 20ms */
        if (KEY1_DOWN())                    /* 20ms 后还是高电平，说明真按下了 */
        {
            if (RGB_IsLit())
            {
                RGB_Off();                  /* KEY1：亮着就灭 */
            }
            else
            {
                RGB_On();                   /* KEY1：灭着就亮 */
            }
        }
        EXTI->PR  = EXTI_PR_PR0;            /* 清掉消抖期间可能又挂起的标志 */
        EXTI->IMR |= EXTI_IMR_MR0;          /* 重新使能 EXTI0 */
    }

    if (s_key2_evt)
    {
        s_key2_evt = 0;
        Delay_ms(20);
        if (KEY2_DOWN())
        {
            RGB_SevenToggle();              /* KEY2：七色灯 开 / 停 */
        }
        EXTI->PR  = EXTI_PR_PR13;
        EXTI->IMR |= EXTI_IMR_MR13;
    }
}

/* ---------------------- 中断服务函数（覆盖启动文件的弱定义） --------------- */

/* KEY1：PA0 -> EXTI0 */
void EXTI0_IRQHandler(void)
{
    if (EXTI->PR & EXTI_PR_PR0)             /* 确认是本线触发 */
    {
        EXTI->PR   = EXTI_PR_PR0;           /* 写 1 清除挂起标志 */
        EXTI->IMR &= ~EXTI_IMR_MR0;         /* 先屏蔽该线，防止抖动重复进中断 */
        s_key1_evt  = 1;                    /* 只置标志，具体处理交给主循环 */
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
