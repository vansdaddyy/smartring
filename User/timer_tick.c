#include "timer_tick.h"
#include "led_rgb.h"

/**
  * @brief  SysTick 1ms 时基实现
  *         72MHz 内核时钟，重装值 72000-1，正好 1ms 中断一次，
  *         七色灯的 500ms 就是靠这个 1ms 累加出来的，不受主循环忙闲影响
  */

#define TICK_LOAD       (72000UL - 1UL)

static volatile uint32_t s_ms = 0;      /* 开机以来的毫秒数 */

void Tick_Init(void)
{
    /* 1. 优先级给最高：七色灯的 500ms 节拍不能被别的中断拖慢 */
    NVIC_SetPriority(SysTick_IRQn, 0);

    /* 2. 重装值 72000，清计数器 */
    SysTick->LOAD = TICK_LOAD;
    SysTick->VAL  = 0;

    /* 3. bit2=内核时钟，bit1=开中断，bit0=使能 */
    SysTick->CTRL = 0x00000007;
}

/* SysTick 中断：每 1ms 进来一次 */
void SysTick_Handler(void)
{
    s_ms++;                 /* 毫秒计数 */
    RGB_Tick1ms();          /* 七色灯：数满 500 次换下一个颜色 */
}

uint32_t Tick_GetMs(void)
{
    return s_ms;
}

/* 延时 nms 毫秒：只读计数，不动 SysTick 的配置 */
void Delay_ms(uint32_t nms)
{
    uint32_t start = s_ms;

    while ((uint32_t)(s_ms - start) < nms)
    {
    }
}

/*********************************************END OF FILE**********************/
