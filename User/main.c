#include "stm32f10x.h"
#include "led_rgb.h"
#include "beep.h"
#include "key_exti.h"
#include "timer_tick.h"
#include "usart_cmd.h"

/**
  * @brief  野火指南者 STM32F103：七色灯（SysTick 每色精准 500ms）+ 蜂鸣器 + 上位机控制
  *
  *         工程文件（都在 User 目录下，已加入 Keil 的 USER 分组）：
  *           main.c           —— 入口：初始化 + 主循环
  *           led_rgb.c/.h     —— TIM3 三路 PWM + 七色表（红橙黄绿青蓝紫）
  *           timer_tick.c/.h  —— SysTick 1ms 时基：七色灯节拍 + Delay_ms
  *           beep.c/.h        —— PA8 蜂鸣器
  *           key_exti.c/.h    —— PA0/PC13 外部中断按键
  *           usart_cmd.c/.h   —— USART1 接收中断 + 字符回显 + 指令解析
  *
  *         硬件连接（见指南者原理图）：
  *           R    -> PB5  (TIM3_CH2，串 470R)
  *           G    -> PB0  (TIM3_CH3，串 330R)
  *           B    -> PB1  (TIM3_CH4，串 100R)
  *           KEY1 -> PA0  (EXTI0，按下为高电平)
  *           KEY2 -> PC13 (EXTI13，按下为高电平)
  *           BEEP -> PA8  (R19 1K 到三极管基极)
  *           TX   -> PA9  (USART1_TX，接板上 CH340G)
  *           RX   -> PA10 (USART1_RX，接板上 CH340G)
  *         板上 RGB 灯为共阳极（公共端接 3V3），低电平点亮，CCR 越大越亮。
  *         USB 线插板上的"USB转串口"口，电脑端串口助手：115200、8、N、1
  *
  *         功能：
  *           KEY1  灯亮 / 灯灭
  *           KEY2  七色灯 开 / 停
  *           上位机（char 型，输入一个字符回一个字符，输入多个只认最后一位）：
  *             0 灯灭   1 灯亮   2 七色灯   3 蜂鸣器响   4 蜂鸣器不响
  *
  *         注：工程里只编译了 gpio/rcc/misc，没加入 stm32f10x_tim.c、
  *             stm32f10x_usart.c、stm32f10x_exti.c，所以 TIM3/USART1/EXTI/SysTick
  *             全部按寄存器配置，中断服务函数写在各模块里，
  *             会覆盖启动文件中的同名弱定义。
  */

int main(void)
{
    RGB_Init();                     /* TIM3 三路 PWM，上电全灭 */
    BEEP_Init();                    /* PA8 蜂鸣器，上电不响 */
    KEY_Init();                     /* PA0 / PC13 外部中断 */
    Tick_Init();                    /* SysTick 1ms：七色灯 500ms 节拍 + 延时 */
    UsartCmd_Init();                /* USART1 115200，收上位机指令 */

    while (1)
    {
        KEY_Process();              /* 按键事件：消抖 + 动作 */
        UsartCmd_Process();         /* 串口：回显最后一位 + 执行指令 */
        Delay_ms(1);
    }
}

/*********************************************END OF FILE**********************/
