#ifndef __KEY_EXTI_H
#define __KEY_EXTI_H

#include "stm32f10x.h"

/**
  * @brief  两个板载按键的外部中断（EXTI）
  *         KEY1 -> PA0  -> EXTI0
  *         KEY2 -> PC13 -> EXTI13（EXTI10~15 共用一个中断向量）
  *         板上按键外接 10K 上拉，按下接地，所以配成下降沿触发
  */

void KEY_Init(void);        /* 配 GPIO/EXTI/NVIC，打开两路按键中断 */
void KEY_Process(void);     /* 主循环里调用：消抖 + 执行按键动作 */

#endif /* __KEY_EXTI_H */
