#ifndef __LED_RGB_H
#define __LED_RGB_H

#include "stm32f10x.h"

/**
  * @brief  RGB 全彩灯驱动（TIM3 三路 PWM）
  *         硬件：R -> PB5(TIM3_CH2)，G -> PB0(TIM3_CH3)，B -> PB1(TIM3_CH4)
  *         板上是共阳极（公共端接 3V3），引脚输出低电平点亮，CCR 越大越亮
  *
  *         七色灯：红 橙 黄 绿 青 蓝 紫，每种颜色精准停留 500ms，
  *         节拍来自 SysTick 的 1ms 中断（RGB_Tick1ms 每毫秒数一次）
  */

void    RGB_Init(void);                     /* 三路 PWM 初始化，上电全灭 */
void    RGB_SetColor(uint8_t r, uint8_t g, uint8_t b);
void    RGB_On(void);                       /* 灯亮：三路全开，白光 */
void    RGB_Off(void);                      /* 灯灭 */
void    RGB_SevenStart(void);               /* 七色灯从头（红）开始跑 */
void    RGB_SevenStop(void);                /* 停七色灯，停在当前颜色 */
uint8_t RGB_SevenToggle(void);              /* 开关七色灯，返回 1=正在跑 */
uint8_t RGB_IsSeven(void);                  /* 1 = 七色灯正在跑 */
uint8_t RGB_IsLit(void);                    /* 1 = 灯是亮的 */
void    RGB_Tick1ms(void);                  /* SysTick 里每 1ms 调一次 */
uint8_t RGB_GetSevenIndex(void);            /* 当前第几种颜色 0~6 */

#endif /* __LED_RGB_H */
