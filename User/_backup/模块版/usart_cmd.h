#ifndef __USART_CMD_H
#define __USART_CMD_H

#include "stm32f10x.h"

/**
  * @brief  USART1 上位机控制（PA9=TX，PA10=RX，板上 CH340G 转 USB）
  *         115200 8N1，接收中断只把收到的字节存成一个 char，主循环回显并执行
  *
  *         回显（char 型）：输入 1 个字符回 1 个字符；连续输入多个只回最后一位
  *
  *         指令：
  *           0  灯灭
  *           1  灯亮
  *           2  七色灯（红橙黄绿青蓝紫，每色 500ms）
  *           3  蜂鸣器响
  *           4  蜂鸣器不响
  */

/* 名字里带 UsartCmd_ 前缀，避免和库函数 USART_Init() 撞名 */
void UsartCmd_Init(void);                   /* PA9/PA10 + USART1 + 接收中断 */
void UsartCmd_SendChar(char ch);            /* 发一个 char 型字符 */
void UsartCmd_SendString(const char *str);  /* 轮询发送一个字符串 */
void UsartCmd_Process(void);                /* 主循环里调用：回显最后一个字符并执行指令 */

#endif /* __USART_CMD_H */
