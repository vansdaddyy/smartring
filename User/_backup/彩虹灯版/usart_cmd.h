#ifndef __USART_CMD_H
#define __USART_CMD_H

#include "stm32f10x.h"

/**
  * @brief  USART1 字符回显（PA9=TX，PA10=RX，板上 CH340G 转 USB）
  *         115200 8N1，接收中断只把收到的字节存成一个 char，主循环统一回显
  *
  *         效果（char 型）：
  *           输入 1 个字符  -> 回 1 个字符
  *           输入多个字符    -> 只回最后那一位
  *           回车 / 换行     -> 不算字符，不回显（助手勾"发送新行"也不影响）
  */

/* 名字里带 UsartCmd_ 前缀，避免和库函数 USART_Init() 撞名 */
void UsartCmd_Init(void);                   /* PA9/PA10 + USART1 + 接收中断 */
void UsartCmd_SendChar(char ch);            /* 发一个 char 型字符 */
void UsartCmd_SendString(const char *str);  /* 轮询发送一个字符串 */
void UsartCmd_Process(void);                /* 主循环里调用：把收到的最后一个字符回显出去 */

#endif /* __USART_CMD_H */
