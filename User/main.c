#include "stm32f10x.h"

/**
  * @brief  蜂鸣器响三声（野火 F103 指南者：BEEP 接 PA8，高电平响）
  */

#define BEEP_GPIO_PORT   GPIOA
#define BEEP_GPIO_PIN    GPIO_Pin_8
#define BEEP_GPIO_CLK    RCC_APB2Periph_GPIOA

static void BEEP_Init(void);
static void delay_ms(uint32_t nms);

int main(void)
{
	uint8_t i;

	BEEP_Init();   /* 蜂鸣器引脚初始化，上电默认不响 */

	while (1)
	{
		for (i = 0; i < 3; i++)
		{
			GPIO_SetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN);    /* PA8 = 1，蜂鸣器响 */
			delay_ms(200);
			GPIO_ResetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN);  /* PA8 = 0，蜂鸣器停 */
			delay_ms(200);
		}

		delay_ms(1000);  /* 响完三声停 1 秒，再循环 */
	}
}

static void BEEP_Init(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;

	RCC_APB2PeriphClockCmd(BEEP_GPIO_CLK, ENABLE);

	GPIO_InitStructure.GPIO_Pin   = BEEP_GPIO_PIN;
	GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;   /* 推挽输出驱动三极管 */
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(BEEP_GPIO_PORT, &GPIO_InitStructure);

	GPIO_ResetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN);
}

/* 基于 SysTick 的毫秒延时，系统时钟 72MHz */
static void delay_ms(uint32_t nms)
{
	uint32_t temp;

	SysTick->LOAD = 72000 - 1;
	SysTick->VAL  = 0;
	SysTick->CTRL = 0x00000005;   /* 内核时钟 + 使能计数 */

	while (nms--)
	{
		do
		{
			temp = SysTick->CTRL;
		} while ((temp & 0x01) && !(temp & (1 << 16)));
	}

	SysTick->CTRL = 0x00000004;   /* 关闭计数 */
	SysTick->VAL  = 0;
}

/*********************************************END OF FILE**********************/
