#include "timer_tick.h"
#include "led_rgb.h"

/**
  * @brief  时基实现
  *         工程里没有加入 stm32f10x_tim.c，这里直接操作 TIM2 寄存器
  */

#define TICK_PSC        71      /* 72MHz / (71+1) = 1MHz 计数频率 */
#define TICK_ARR        7999    /* 1MHz / (7999+1) = 125Hz，即 8ms 一次更新中断 */

/* TIM2 配成 8ms 更新中断 */
void Tick_Init(void)
{
    /* 1. 开 TIM2 时钟（挂在 APB1 上） */
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;

    /* 2. 1MHz 计数，计满 8000 个数溢出一次 = 8ms */
    TIM2->PSC = TICK_PSC;
    TIM2->ARR = TICK_ARR;

    /* 3. 产生一次更新事件把 PSC/ARR 装进影子寄存器，并清掉这次的标志 */
    TIM2->EGR = TIM_EGR_UG;
    TIM2->SR  = (uint16_t)~TIM_SR_UIF;

    /* 4. 只开"更新中断"，不用比较/捕获中断 */
    TIM2->DIER |= TIM_DIER_UIE;

    /* 5. NVIC：定时器设 2，串口接收设 3，数值越大优先级越低 */
    NVIC_SetPriority(TIM2_IRQn, 2);
    NVIC_EnableIRQ(TIM2_IRQn);

    /* 6. 启动计数 */
    TIM2->CR1 |= TIM_CR1_CEN;
}

/* TIM2 更新中断：每 8ms 一次，真正干活的地方——把色相往前推并刷新 PWM */
void TIM2_IRQHandler(void)
{
    if (TIM2->SR & TIM_SR_UIF)              /* 确认是更新中断 */
    {
        TIM2->SR = (uint16_t)~TIM_SR_UIF;   /* 写 0 清除更新标志 */
        RGB_Step();                         /* 暂停时 RGB_Step 内部会直接返回 */
    }
}

/* 用 SysTick 的轮询延时，系统时钟 72MHz */
void Delay_ms(uint32_t nms)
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
