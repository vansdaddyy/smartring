#include "stm32f10x.h"
#include "led_rgb.h"
#include "timer_tick.h"
#include "usart_cmd.h"

/**
  * @brief  野火指南者 STM32F103 全彩RGB灯（彩虹灯）+ 串口控制
  *
  *         工程文件（都在 User 目录下，已加入 Keil 的 USER 分组）：
  *           main.c           —— 入口：初始化 + 主循环
  *           led_rgb.c/.h     —— TIM3 三路 PWM 驱动 RGB，HSV 转色
  *           timer_tick.c/.h  —— TIM2 8ms 更新中断（推色相）+ SysTick 延时
  *           usart_cmd.c/.h   —— USART1 接收中断 + 字符回显（char 型）
  *
  *         硬件连接（见指南者原理图）：
  *           R    -> PB5  (TIM3_CH2，串 470R)
  *           G    -> PB0  (TIM3_CH3，串 330R)
  *           B    -> PB1  (TIM3_CH4，串 100R)
  *           TX   -> PA9  (USART1_TX，接板上 CH340G)
  *           RX   -> PA10 (USART1_RX，接板上 CH340G)
  *         板上 RGB 灯为共阳极（公共端接 3V3），低电平点亮，CCR 越大越亮。
  *         USB 线插板上的"USB转串口"口，电脑端开串口助手：115200、8、N、1
  *
  *         串口回显（char 型）：
  *           输入 1 个字符 -> 回 1 个字符
  *           输入多个字符  -> 只回最后那一位
  *
  *         注：工程里只编译了 gpio/rcc/misc，没加入 stm32f10x_tim.c、
  *             stm32f10x_usart.c，所以 TIM3/TIM2/USART1/NVIC 全部按寄存器配置，
  *             中断服务函数分别在 timer_tick.c 和 usart_cmd.c 里定义，
  *             会覆盖启动文件中的同名弱定义。
  */

int main(void)
{
    RGB_Init();                     /* TIM3 三路 PWM，上电全灭 */
    Tick_Init();                    /* TIM2 8ms 更新中断，负责刷新颜色 */
    UsartCmd_Init();                /* USART1 接收中断，负责收字符并回显 */

    while (1)
    {
        /* 灯交给 TIM2 中断刷，字符交给串口中断收，主循环只管回显 */
        UsartCmd_Process();
        Delay_ms(2);
    }
}

/*********************************************END OF FILE**********************/
