#include "usart_cmd.h"
#include "timer_tick.h"                 /* Delay_ms */

/**
  * @brief  USART1 字符回显（char 型）
  *         工程里没有加入 stm32f10x_usart.c，这里直接操作 USART1 寄存器
  *
  *         要求：
  *           1. 收发变量全部用 char 型，不用 uint8_t
  *           2. 输入 1 个字符 -> 输出 1 个字符
  *           3. 一次输入多个字符 -> 只输出最后那一位
  *
  *         做法：
  *           中断里只有一个变量 s_last_ch 当"缓冲区"，新字符直接覆盖旧字符，
  *           所以一串字符收完之后，变量里剩下的天然就是最后一位；
  *           主循环等这一串发完（115200 下连续字符间隔只有约 87us，
  *           静默 15ms 就认为发完了），再把 s_last_ch 原样发回去。
  *
  *         回车 / 换行不算字符，收到就直接丢掉，
  *         这样串口助手勾了"发送新行"，回显的仍然是最后一个可见字符。
  */

#define QUIET_MS        5       /* 静默采样一次 5ms */
#define QUIET_CNT       3       /* 连续 3 次没新字符（15ms）就认为这一串发完了 */

static volatile char    s_last_ch = 0;      /* 最后收到的那个字符 */
static volatile uint8_t s_rx_flag = 0;      /* 收到字符的标志 */

static void SendChar(char ch);

/* PA9=TX、PA10=RX，115200 8N1，开接收中断 */
void UsartCmd_Init(void)
{
    /* 1. 开 USART1 和 GPIOA 时钟（都在 APB2 上） */
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN | RCC_APB2ENR_IOPAEN;

    /* 2. PA9 复用推挽 50MHz，PA10 浮空输入（CRH 管 8~15 脚，4 位一个脚） */
    GPIOA->CRH &= ~((0x0FU << 4) | (0x0FU << 8));
    GPIOA->CRH |=  ((0x0BU << 4) | (0x04U << 8));

    /* 3. 72MHz / 115200 = 625，正好整除，直接写 BRR */
    USART1->BRR = 625;

    /* 4. 使能串口 + 发送 + 接收 + 接收非空中断 */
    USART1->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE;

    /* 5. NVIC：定时器是 2，串口设 3，数值越大优先级越低 */
    NVIC_SetPriority(USART1_IRQn, 3);
    NVIC_EnableIRQ(USART1_IRQn);

    /* 6. 上电打一行提示，串口助手能收到就说明链路通了 */
    UsartCmd_SendString("\r\n=== USART1 echo (char) / 115200 8N1 ===\r\n");
    UsartCmd_SendString("1 char in -> 1 char out; many chars in -> only the last one\r\n");
}

/* 串口接收中断：只存字符，不发送 */
void USART1_IRQHandler(void)
{
    char ch;

    if (USART1->SR & USART_SR_RXNE)             /* 收到一个字节 */
    {
        ch = (char)(USART1->DR & 0xFF);         /* 读 DR 会顺带清掉 RXNE */

        if (ch == '\r' || ch == '\n')           /* 回车换行不当字符 */
        {
            return;
        }

        s_last_ch = ch;                         /* 直接覆盖，只留最后一位 */
        s_rx_flag = 1;
    }
}

/* 主循环里调用：等这一串字符收完，把最后一位回显出去 */
void UsartCmd_Process(void)
{
    char    ch;
    uint8_t quiet = 0;

    if (!s_rx_flag)                             /* 没收到东西，直接走 */
    {
        return;
    }

    do
    {
        ch = s_last_ch;

        Delay_ms(QUIET_MS);                     /* 一个字节才 87us，等 15ms 足够 */

        if (s_last_ch != ch)                    /* 又来新字符了，重新计时 */
        {
            quiet = 0;
        }
        else
        {
            quiet++;
        }
    } while (quiet < QUIET_CNT);

    s_rx_flag = 0;

    SendChar(ch);                               /* 回显最后一位 */
}

/* 对外：发一个 char 型字符 */
void UsartCmd_SendChar(char ch)
{
    SendChar(ch);
}

/* 发一个字符串 */
void UsartCmd_SendString(const char *str)
{
    while (*str)
    {
        SendChar(*str++);
    }
}

/* 轮询发送一个字符，115200 下一个字节约 87us */
static void SendChar(char ch)
{
    while (!(USART1->SR & USART_SR_TXE));
    USART1->DR = (uint8_t)ch;
}

/*********************************************END OF FILE**********************/
