#include "beep.h"

#define BEEP_PORT       GPIOA
#define BEEP_PIN        GPIO_Pin_8

static uint8_t s_on = 0;        /* 1 = 正在响 */

void BEEP_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;         /* GPIOA 时钟，和串口共用 */

    GPIO_InitStructure.GPIO_Pin   = BEEP_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(BEEP_PORT, &GPIO_InitStructure);

    BEEP_Off();                                 /* 上电不响 */
}

/* 蜂鸣器响 */
void BEEP_On(void)
{
#if BEEP_ON_LEVEL
    GPIO_SetBits(BEEP_PORT, BEEP_PIN);          /* 高电平：三极管导通 */
#else
    GPIO_ResetBits(BEEP_PORT, BEEP_PIN);
#endif
    s_on = 1;
}

/* 蜂鸣器不响 */
void BEEP_Off(void)
{
#if BEEP_ON_LEVEL
    GPIO_ResetBits(BEEP_PORT, BEEP_PIN);
#else
    GPIO_SetBits(BEEP_PORT, BEEP_PIN);
#endif
    s_on = 0;
}

/* 翻转，返回 1 = 正在响 */
uint8_t BEEP_Toggle(void)
{
    if (s_on)
    {
        BEEP_Off();
    }
    else
    {
        BEEP_On();
    }

    return s_on;
}

uint8_t BEEP_IsOn(void)
{
    return s_on;
}

/*********************************************END OF FILE**********************/
