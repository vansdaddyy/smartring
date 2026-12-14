#include "stm32f10x.h"
#include "led_rgb.h"
#include "key_exti.h"
#include "timer_tick.h"

/**
  * @brief  野火指南者 STM32F103 全彩RGB灯（彩虹灯）+ 两路中断
  *
  *         工程文件（都在 User 目录下，已加入 Keil 的 USER 分组）：
  *           main.c           —— 入口：初始化 + 主循环
  *           led_rgb.c/.h     —— TIM3 三路 PWM 驱动 RGB，HSV 转色
  *           timer_tick.c/.h  —— TIM2 8ms 更新中断（推色相）+ SysTick 延时
  *           key_exti.c/.h    —— KEY1/KEY2 外部中断（暂停/继续、换速度）
  *
  *         硬件连接（见指南者原理图）：
  *           R    -> PB5  (TIM3_CH2，串 470R)
  *           G    -> PB0  (TIM3_CH3，串 330R)
  *           B    -> PB1  (TIM3_CH4，串 100R)
  *           KEY1 -> PA0  (EXTI0)
  *           KEY2 -> PC13 (EXTI13)
  *         板上 RGB 灯为共阳极（公共端接 3V3），低电平点亮，CCR 越大越亮。
  *
  *         功能：
  *           KEY1 按下 —— 暂停 / 继续彩虹循环（暂停时保持当前颜色）
  *           KEY2 按下 —— 速度三档循环：1°/次 → 2°/次 → 4°/次（每次 8ms）
  *
  *         注：工程里只编译了 gpio/rcc/misc，没加入 stm32f10x_tim.c、
  *             stm32f10x_exti.c，所以 TIM3/TIM2/EXTI/NVIC 全部按寄存器配置，
  *             三个中断服务函数分别在 timer_tick.c 和 key_exti.c 里定义，
  *             会覆盖启动文件中的同名弱定义。
  */

int main(void)
{
    RGB_Init();                     /* TIM3 三路 PWM，上电全灭 */
    Tick_Init();                    /* TIM2 8ms 更新中断，负责刷新颜色 */
    KEY_Init();                     /* KEY1/KEY2 的外部中断 */

    while (1)
    {
        /* 灯已经交给 TIM2 中断去刷了，主循环只处理按键 */
        KEY_Process();
        Delay_ms(2);
    }
}

/*********************************************END OF FILE**********************/
