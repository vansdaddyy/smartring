#ifndef __KEY_EXTI_H
#define __KEY_EXTI_H

#include "stm32f10x.h"

/**
  * @brief  两个板载按键的外部中断（EXTI）
  *         KEY1 -> PA0  -> EXTI0
  *         KEY2 -> PC13 -> EXTI13（EXTI10~15 共用一个中断向量）
  *
  *         原理图上按键一端接 3V3、另一端经 4.7K 下拉到地、并了一只 104 电容，
  *         所以是"按下为高电平"，配下拉输入 + 上升沿触发
  *
  *         KEY1：灯亮 / 灯灭
  *         KEY2：七色灯 开 / 停
  */

void KEY_Init(void);        /* 配 GPIO/EXTI/NVIC，打开两路按键中断 */
void KEY_Process(void);     /* 主循环里调用：消抖 + 执行按键动作 */

#endif /* __KEY_EXTI_H */
