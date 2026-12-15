#ifndef __LED_RGB_H
#define __LED_RGB_H

#include "stm32f10x.h"

/**
  * @brief  RGB 全彩灯驱动（TIM3 三路 PWM）
  *         硬件：R -> PB5(TIM3_CH2)，G -> PB0(TIM3_CH3)，B -> PB1(TIM3_CH4)
  *         板上是共阳极（公共端接 3V3），引脚输出低电平点亮，CCR 越大越亮
  *
  *         色相 0~359 循环一周即为一道彩虹，色相步进由 TIM2 中断驱动，
  *         运行/暂停、速度档位、固定色相都可以用函数从外部改（串口指令就是这么做的）
  */

void    RGB_Init(void);                                 /* 初始化三路 PWM，上电全灭 */
void    RGB_SetColor(uint8_t r, uint8_t g, uint8_t b);  /* 直接写三路占空比 */
void    RGB_Step(void);                                 /* 色相前进一格并刷新（中断里调用） */
uint8_t RGB_ToggleRun(void);                            /* 暂停/继续，返回 1=运行 0=暂停 */
uint8_t RGB_Resume(void);                               /* 恢复流动，返回 1 */
uint8_t RGB_HoldHue(uint16_t hue);                      /* 暂停并显示指定色相，返回 0 */
uint8_t RGB_NextSpeed(void);                            /* 快一档，返回档位 0/1/2 */
uint8_t RGB_PrevSpeed(void);                            /* 慢一档，返回档位 0/1/2 */
uint8_t RGB_GetStepDeg(void);                           /* 当前每 8ms 前进多少度 */

#endif /* __LED_RGB_H */
