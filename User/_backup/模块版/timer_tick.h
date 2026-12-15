#ifndef __TIMER_TICK_H
#define __TIMER_TICK_H

#include "stm32f10x.h"

/**
  * @brief  SysTick 1ms 时基
  *         SysTick 中断里做两件事：毫秒计数 +1，并驱动七色灯换色（每 500 个 1ms）
  *         Delay_ms 直接等这个毫秒计数，不再反复改写 SysTick 寄存器
  */

void     Tick_Init(void);           /* SysTick 配成 1ms 中断并启动 */
void     Delay_ms(uint32_t nms);    /* 基于毫秒计数的延时 */
uint32_t Tick_GetMs(void);          /* 上电到现在的毫秒数 */

#endif /* __TIMER_TICK_H */
