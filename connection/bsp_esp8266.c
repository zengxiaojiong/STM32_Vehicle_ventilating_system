/*
 * 文件名：bsp_esp8266.c
 * 描述  ：ESP8266 AT 指令驱动（USART3：PB10=TX, PB11=RX, 115200）
 * 备注  ：基于 STM32F103 标准外设库；仅用于 OneNET 数据上报（不含 App 下行控制）
 *
 * 串口分工（按本工程硬件搭建）：
 *   - USART1(PA9/PA10, 9600)   = 蓝牙指令应答（Hardware/Serial.c）
 *   - USART3(PB10/PB11, 115200)= ESP8266 AT 通信
 *   - 初始化进度提示           = OLED 显示（BSP_DebugPrintf，仅初始化阶段打开）
 *   - USART2(PA2/PA3) 已分给按键，不可用
 */

#include "stm32f10x.h"
#include "bsp_esp8266.h"

#include "delay.h"      /* Delay_ms */
#include "OLED.h"       /* 初始化进度显示到 OLED */

#include <string.h>
#include <stdio.h>
#include <stdarg.h>

/* ================== 通信配置区（按你的环境修改） ================== */
/* WiFi 账号和密码 */
#define ESP8266_WIFI_SSID       "111"
#define ESP8266_WIFI_PWD        "1008612345"

/* 接入的云平台 MQTT 服务器地址和端口（OneNET 新版物模型固定如下） */
#define ESP8266_TCP_SERVER      "mqtts.heclouds.com"
#define ESP8266_TCP_PORT        "1883"
/* ================================================================ */

#define ESP8266_WIFI_INFO       "AT+CWJAP=\"" ESP8266_WIFI_SSID "\",\"" ESP8266_WIFI_PWD "\"\r\n"
#define ESP8266_ONENET_INFO     "AT+CIPSTART=\"TCP\",\"" ESP8266_TCP_SERVER "\"," ESP8266_TCP_PORT "\r\n"

#define ESP8266_RX_BUF_SIZE     (sizeof(esp8266_buf) - 1)   /* 末字节留给字符串结束符 */
#define ESP8266_IPD_FRAME_SIZE  256                         /* 单帧下行数据最大长度 */
#define ESP8266_INIT_RETRY      3                           /* 每条 AT 指令最多重试次数 */

unsigned char esp8266_buf[512];
unsigned short esp8266_cnt = 0, esp8266_cntPre = 0;

/* 单帧下行数据缓存：取帧后拷到这里，与接收缓冲区解耦 */
static unsigned char g_IpdFrame[ESP8266_IPD_FRAME_SIZE + 1];

/* ======================== 底层串口适配 ======================== */

/* ======================== 初始化进度 OLED 显示 ======================== */

extern uint8_t OLED_DisplayBuf[8][128];   /* OLED 显存，用于满屏上滚 */

static uint8_t s_OledLogEnable = 0;       /* 仅初始化阶段为 1，连接成功后关闭 */
static uint8_t s_OledLine = 0;
static uint8_t s_OledCol  = 0;

/*
 * 函数名：BSP_SetOledLogEnable
 * 描述  ：开关初始化进度 OLED 显示，并使光标回到左上角
 */
void BSP_SetOledLogEnable(uint8_t enable)
{
    s_OledLogEnable = enable;
    s_OledLine = 0;
    s_OledCol  = 0;
}

/* 128x64 OLED，OLED_6X8 字体：21 字符/行，8 行；满屏后整体上滚一行 */
static void BSP_OledLogNewLine(void)
{
    s_OledLine++;
    s_OledCol = 0;
    if(s_OledLine >= 8)
    {
        memmove(OLED_DisplayBuf[0], OLED_DisplayBuf[1], 7 * 128);
        memset(OLED_DisplayBuf[7], 0, 128);
        s_OledLine = 7;
    }
}

static void BSP_OledLogChar(char c)
{
    if(c == '\r') return;                 /* 忽略回车，统一由 \n 换行 */
    if(c == '\n') { BSP_OledLogNewLine(); return; }
    if(c < 0x20 || c > 0x7E) return;      /* 过滤中文 GBK 字节与 \t 等不可显示字符 */
    if(s_OledCol >= 21) BSP_OledLogNewLine();
    OLED_ShowChar(s_OledCol * 6, s_OledLine * 8, c, OLED_6X8);
    s_OledCol++;
}

/* OLED 白名单：只显示 ESP8266 初始化的这 6 句，其余日志全部忽略 */
static uint8_t BSP_IsInitBanner(const char *s)
{
    return (strcmp(s, "1. AT") == 0 ||
            strcmp(s, "2. CWMODE") == 0 ||
            strcmp(s, "3. AT+CWDHCP") == 0 ||
            strcmp(s, "4. CWJAP") == 0 ||
            strcmp(s, "5. CIPSTART") == 0 ||
            strcmp(s, "6. ESP8266 Init OK") == 0);
}

/*
 * 函数名：BSP_DebugPrintf
 * 描述  ：仅把 6 句初始化提示显示到 OLED，其余调用（OneNET 连接信息、
 *         失败警告、RX 转储等）一律忽略；初始化外不输出。
 */
void BSP_DebugPrintf(char *format, ...)
{
    if(!s_OledLogEnable) return;

    char buf[256];
    va_list arg;
    va_start(arg, format);
    vsnprintf(buf, sizeof(buf), format, arg);
    va_end(arg);

    /* 去掉末尾的 \r\n 后做精确匹配 */
    size_t len = strlen(buf);
    while(len > 0 && (buf[len - 1] == '\r' || buf[len - 1] == '\n'))
        buf[--len] = '\0';
    if(!BSP_IsInitBanner(buf)) return;

    uint16_t i;
    for(i = 0; buf[i] != '\0'; i++)
        BSP_OledLogChar(buf[i]);
    BSP_OledLogNewLine();
    OLED_Update();
}

/*
 * 函数名：BSP_ESP8266_USART3_Init
 * 描述  ：初始化 ESP8266 通信串口 USART3（PB10=TX, PB11=RX, 115200）
 */
static void BSP_ESP8266_USART3_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3, ENABLE);

    /* PB10 -> USART3_TX，复用推挽输出 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    /* PB11 -> USART3_RX，上拉输入 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_11;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    USART_InitStructure.USART_BaudRate = 115200;
    USART_InitStructure.USART_WordLength = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits = USART_StopBits_1;
    USART_InitStructure.USART_Parity = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode = USART_Mode_Tx | USART_Mode_Rx;
    USART_Init(USART3, &USART_InitStructure);

    USART_ITConfig(USART3, USART_IT_RXNE, ENABLE);

    /* NVIC 优先级组沿用工程 Timer_Init/Serial_Init 的 PriorityGroup_2，
     * 抢占优先级 2，避免与调试串口(1,1)冲突 */
    NVIC_InitStructure.NVIC_IRQChannel = USART3_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 2;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 2;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    USART_Cmd(USART3, ENABLE);
}

/*
 * 函数名：BSP_ESP8266_SendBuf
 * 描述  ：通过 USART3 发送指定长度数据
 */
static void BSP_ESP8266_SendBuf(unsigned char *buf, unsigned short len)
{
    unsigned short i;
    for(i = 0; i < len; i++)
    {
        USART_SendData(USART3, buf[i]);
        while(USART_GetFlagStatus(USART3, USART_FLAG_TXE) == RESET);
    }
}

/* ======================== 接收缓冲区管理 ======================== */

void ESP8266_Clear(void)
{
    NVIC_DisableIRQ(USART3_IRQn);
    memset(esp8266_buf, 0, sizeof(esp8266_buf));
    esp8266_cnt = 0;
    esp8266_cntPre = 0;
    NVIC_EnableIRQ(USART3_IRQn);
}

/*
 * 函数名：ESP8266_FindInBuf
 * 描述  ：在接收缓冲区 [0, esp8266_cnt) 内按字节查找子串（不受 0x00 影响）
 * 备注  ：⚠️ 绝不能用 strstr 替代：缓冲区里可能停着含 0x00 的二进制 +IPD 帧，
 *         strstr 遇到 0x00 就停，帧后面的 AT 应答（OK / > / SEND OK）会全部漏掉
 */
static char *ESP8266_FindInBuf(const char *needle)
{
    unsigned short nlen = (unsigned short)strlen(needle);
    unsigned short i = 0;

    if(nlen == 0 || esp8266_cnt < nlen)
        return 0;

    for(i = 0; i <= (unsigned short)(esp8266_cnt - nlen); i++)
    {
        if(memcmp(esp8266_buf + i, needle, nlen) == 0)
            return (char *)(esp8266_buf + i);
    }
    return 0;
}

/*
 * 函数名：ESP8266_DropRx
 * 描述  ：从接收缓冲区头部丢弃 n 字节（剩余前移），带临界区保护
 */
static void ESP8266_DropRx(unsigned short n)
{
    if(n == 0)
        return;

    NVIC_DisableIRQ(USART3_IRQn);

    if(n >= esp8266_cnt)
    {
        memset(esp8266_buf, 0, sizeof(esp8266_buf));
        esp8266_cnt = 0;
    }
    else
    {
        memmove(esp8266_buf, esp8266_buf + n, (unsigned short)(esp8266_cnt - n));
        esp8266_cnt = (unsigned short)(esp8266_cnt - n);
        esp8266_buf[esp8266_cnt] = 0;
    }
    esp8266_cntPre = 0;

    NVIC_EnableIRQ(USART3_IRQn);
}

/*
 * 函数名：ESP8266_TailIsIpdHead
 * 描述  ：判断缓冲区末尾是不是 "+IPD," 的一部分（帧头只收到一半）
 * 输出  ：1-是（此时绝不能清缓冲）；0-否
 */
static unsigned char ESP8266_TailIsIpdHead(void)
{
    const char *pat = "+IPD,";
    unsigned short n = (esp8266_cnt < 5) ? esp8266_cnt : 5;
    short i = 0;

    for(i = (short)n; i > 0; i--)
    {
        if(memcmp(esp8266_buf + esp8266_cnt - i, pat, (unsigned short)i) == 0)
            return 1;
    }
    return 0;
}

/*
 * 函数名：ESP8266_DropAtEcho
 * 描述  ：丢弃第一个 "IPD," 之前的 AT 回显，保留已收到的下行帧
 * 备注  ：⚠️ 发送 AT 指令时绝不能用 ESP8266_Clear() 粗暴清空整个缓冲区
 */
static void ESP8266_DropAtEcho(void)
{
    char *ipd = strstr((char *)esp8266_buf, "IPD,");

    if(ipd != 0)
    {
        ESP8266_DropRx((unsigned short)(ipd - (char *)esp8266_buf));
        return;
    }
    if(ESP8266_TailIsIpdHead() != 0)
        return;

    ESP8266_Clear();
}

/*
 * 函数名：ESP8266_TryGetFrame
 * 描述  ：按 "+IPD,<len>:<payload>" 长度精确取一帧，拷到 g_IpdFrame
 * 输出  ：1-取到一帧；0-还没有完整帧
 */
static unsigned char ESP8266_TryGetFrame(void)
{
    char *ipd = 0;
    char *colon = 0;
    char *p = 0;
    unsigned short cnt = 0;
    unsigned short len = 0;
    unsigned short headLen = 0;
    unsigned short frameLen = 0;
    unsigned short i = 0;

    ESP8266_DropAtEcho();

    NVIC_DisableIRQ(USART3_IRQn);
    cnt = esp8266_cnt;
    NVIC_EnableIRQ(USART3_IRQn);

    if(cnt == 0)
        return 0;

    ipd = strstr((char *)esp8266_buf, "IPD,");
    if(ipd == 0)
        return 0;

    colon = strchr(ipd, ':');
    if(colon == 0)
        return 0;

    for(p = ipd + 4; p < colon; p++)
    {
        if(*p >= '0' && *p <= '9')
            len = (unsigned short)(len * 10 + (*p - '0'));
    }

    headLen = (unsigned short)(colon + 1 - (char *)esp8266_buf);
    frameLen = (unsigned short)(headLen + len);

    if(cnt < frameLen)
        return 0;

    if(len == 0)
    {
        ESP8266_DropRx(frameLen);
        return 0;
    }

    if(len > ESP8266_IPD_FRAME_SIZE)
        len = ESP8266_IPD_FRAME_SIZE;

    for(i = 0; i < len; i++)
        g_IpdFrame[i] = esp8266_buf[headLen + i];
    g_IpdFrame[len] = 0;

    ESP8266_DropRx(frameLen);
    return 1;
}

_Bool ESP8266_WaitRecive(void)
{
    if(esp8266_cnt == 0)
        return REV_WAIT;

    if(esp8266_cnt == esp8266_cntPre)
        return REV_OK;      /* 只返回"计数已稳定"，绝不清零接收缓冲区 */

    esp8266_cntPre = esp8266_cnt;
    return REV_WAIT;
}

/* ======================== AT 指令收发 ======================== */

/*
 * 函数名：ESP8266_SendCmdEx
 * 描述  ：发送 AT 指令并等待关键字，超时时间以 10ms 为单位可配置
 * 备注  ：CWJAP 连路由器通常需要 2~5s，默认 200×10ms=2s 太短会误判失败
 */
static _Bool ESP8266_SendCmdEx(char *cmd, char *res, unsigned short timeout10ms)
{
    unsigned short timeOut = timeout10ms;

    BSP_ESP8266_SendBuf((unsigned char *)cmd, strlen((const char *)cmd));

    while(timeOut--)
    {
        if(ESP8266_WaitRecive() == REV_OK)
        {
            if(ESP8266_FindInBuf(res) != 0)
            {
                ESP8266_DropAtEcho();
                return 0;
            }
        }
        Delay_ms(10);
    }
    return 1;
}

_Bool ESP8266_SendCmd(char *cmd, char *res)
{
    return ESP8266_SendCmdEx(cmd, res, 200);   /* 默认 2s */
}

/*
 * 函数名：ESP8266_WaitSendDone
 * 描述  ：等 ESP8266 把上一包发完（回 "SEND OK"），只读缓冲区不做清理
 */
static void ESP8266_WaitSendDone(void)
{
    unsigned char timeOut = 0;
    for(timeOut = 0; timeOut < 30; timeOut++)
    {
        if(ESP8266_FindInBuf("SEND OK") != 0)
            return;
        if(ESP8266_FindInBuf("SEND FAIL") != 0)
            return;
        Delay_ms(10);
    }
}

void ESP8266_SendData(unsigned char *data, unsigned short len)
{
    char cmdBuf[32];

    ESP8266_DropAtEcho();
    sprintf(cmdBuf, "AT+CIPSEND=%d\r\n", len);

    if(ESP8266_SendCmd(cmdBuf, ">"))
    {
        Delay_ms(300);
        ESP8266_DropAtEcho();
        if(ESP8266_SendCmd(cmdBuf, ">"))
        {
            BSP_DebugPrintf("WARN: CIPSEND %d Failed!\r\n", len);
            return;
        }
    }

    BSP_ESP8266_SendBuf(data, len);
    ESP8266_WaitSendDone();
}

unsigned char *ESP8266_GetIPD(unsigned short timeOut)
{
    unsigned short i = 0;

    do
    {
        if(ESP8266_TryGetFrame() != 0)
            return g_IpdFrame;

        if(timeOut == 0)
            break;

        Delay_ms(5);
        i++;
    } while(i < timeOut);

    return 0;
}

/* ======================== 初始化 ======================== */

/*
 * 函数名：ESP8266_DebugDumpRx
 * 描述  ：把 USART3 接收缓冲区内容以可打印形式打到 USART1(9600)，用于定位 AT 失败原因：
 *         - 完全收不到字节 (RX(0))  → 接线/供电/引脚/串口选错
 *         - 收到乱码 (如 [FF][FE])  → ESP8266 波特率与代码 115200 不一致
 *         - 收到 +CWJAP:1/2/3/4     → WiFi 连接失败(超时/密码错/找不到AP/禁止)
 *         - 收到 OK / WIFI GOT IP   → 模块其实成功，只是超时判太短
 *         打印末尾 120 字节（含 AT 应答与错误码），避免 512 缓冲打印过长
 */
static void ESP8266_DebugDumpRx(void)
{
    char dump[400];
    unsigned short i = 0, pos = 0;
    unsigned short cnt = esp8266_cnt;
    unsigned short start = 0;
    const char hex[] = "0123456789ABCDEF";
    unsigned char c;

    if(cnt > 120) { start = cnt - 120; cnt = 120; }
    for(i = start; i < (unsigned short)(start + cnt); i++)
    {
        c = esp8266_buf[i];
        if(c >= 0x20 && c <= 0x7E)
        {
            if(pos < 390) dump[pos++] = (char)c;
        }
        else
        {
            if(pos < 386)
            {
                dump[pos++] = '[';
                dump[pos++] = hex[(c >> 4) & 0x0F];
                dump[pos++] = hex[c & 0x0F];
                dump[pos++] = ']';
            }
        }
    }
    dump[pos] = '\0';
    BSP_DebugPrintf("RX(%d): %s\r\n", esp8266_cnt, dump);
}

/* 单步 AT 指令带有限重试：成功返回 0，超限返回 1；timeout10ms 为单步等待超时(×10ms) */
static _Bool ESP8266_InitStep(char *cmd, char *res, char *tag, unsigned short timeout10ms)
{
    unsigned char retry = 0;
    BSP_DebugPrintf("%s\r\n", tag);
    while(ESP8266_SendCmdEx(cmd, res, timeout10ms))
    {
        if(++retry >= ESP8266_INIT_RETRY)
        {
            BSP_DebugPrintf("WARN: %s Failed, skip cloud\r\n", tag);
            ESP8266_DebugDumpRx();
            return 1;
        }
        Delay_ms(500);
    }
    return 0;
}

_Bool ESP8266_Init(void)
{
    BSP_ESP8266_USART3_Init();      /* 初始化 USART3（PB10/PB11, 115200） */
    ESP8266_Clear();

    /* 1. AT：测试模块是否存在 */
    if(ESP8266_InitStep("AT\r\n", "OK", "1. AT", 100)) return 1;
    /* 2. CWMODE：Station 模式 */
    if(ESP8266_InitStep("AT+CWMODE=1\r\n", "OK", "2. CWMODE", 100)) return 1;
    /* 3. CWDHCP：自动获取 IP */
    if(ESP8266_InitStep("AT+CWDHCP=1,1\r\n", "OK", "3. AT+CWDHCP", 100)) return 1;
    /* 4. CWJAP：连接 WiFi 热点（连路由器+DHCP 常需 2~5s，给 8s 超时） */
    if(ESP8266_InitStep(ESP8266_WIFI_INFO, "GOT IP", "4. CWJAP", 800)) return 1;
    /* 5. CIPSTART：连接 OneNET MQTT 服务器（TCP 握手给 5s） */
    if(ESP8266_InitStep(ESP8266_ONENET_INFO, "CONNECT", "5. CIPSTART", 500)) return 1;

    BSP_DebugPrintf("6. ESP8266 Init OK\r\n");
    return 0;
}

/* ======================== USART3 接收中断 ======================== */

void USART3_IRQHandler(void)
{
    unsigned short drop = 0;

    if(USART_GetITStatus(USART3, USART_IT_RXNE) != RESET)
    {
        /* 缓冲区满：丢掉最旧的 1/4，保住最新数据 */
        if(esp8266_cnt >= ESP8266_RX_BUF_SIZE)
        {
            drop = ESP8266_RX_BUF_SIZE / 4;
            memmove(esp8266_buf, esp8266_buf + drop, (unsigned short)(esp8266_cnt - drop));
            esp8266_cnt = (unsigned short)(esp8266_cnt - drop);
            esp8266_cntPre = 0;
        }

        esp8266_buf[esp8266_cnt++] = USART3->DR;
        esp8266_buf[esp8266_cnt] = 0;   /* 维持字符串结尾，便于查找 */

        USART_ClearFlag(USART3, USART_FLAG_RXNE);
    }
}
