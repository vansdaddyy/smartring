#ifndef __BEEP_H
#define __BEEP_H

#include "stm32f10x.h"

/**
  * @brief  蜂鸣器（原理图：BEEP -> PA8，R19 1K 到三极管基极，R12 10K 拉到地）
  *         有源蜂鸣器，给一个电平就一直响，不需要 PWM 方波
  *         如果实际板子上是"低电平响"，把 BEEP_ON_LEVEL 改成 0 即可
  */

#define BEEP_ON_LEVEL   1       /* 1 = 高电平响；0 = 低电平响 */

void    BEEP_Init(void);        /* PA8 推挽输出，上电不响 */
void    BEEP_On(void);
void    BEEP_Off(void);
uint8_t BEEP_Toggle(void);      /* 翻转，返回 1 = 正在响 */
uint8_t BEEP_IsOn(void);        /* 1 = 正在响 */

#endif /* __BEEP_H */
