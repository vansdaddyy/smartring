#ifndef __TIMER_TICK_H
#define __TIMER_TICK_H

#include "stm32f10x.h"

/**
  * @brief  时基：TIM2 每 8ms 的更新中断 + SysTick 毫秒延时
  *         TIM2 中断里只调 RGB_Step()，把彩虹刷新和主循环彻底解耦
  */

void Tick_Init(void);               /* TIM2 配成 8ms 更新中断并启动 */
void Delay_ms(uint32_t nms);        /* SysTick 轮询延时，系统时钟 72MHz */

#endif /* __TIMER_TICK_H */
