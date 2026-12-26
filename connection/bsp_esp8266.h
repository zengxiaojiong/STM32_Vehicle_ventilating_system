#ifndef __BSP_ESP8266_H
#define __BSP_ESP8266_H

/*
 * 文件名：bsp_esp8266.h
 * 描述  ：ESP8266 AT 指令驱动头文件（USART3：PB10=TX, PB11=RX, 115200）
 * 备注  ：基于 STM32F103 标准外设库；仅用于 OneNET 数据上报（不含 App 下行控制）
 *
 * ⚠️ 接收层是"修复版"：发送 AT 指令时用 ESP8266_DropAtEcho() 只丢 AT 回显，
 *    绝不能把 ESP8266_Clear() 加回发送路径，否则会吃掉正在到达的 +IPD 帧。
 * ⚠️ 发送层是"修复版"：查找 AT 应答关键字必须用 ESP8266_FindInBuf()（按字节比较），
 *    绝不能用 strstr —— 缓冲区里的二进制 +IPD 帧含 0x00 会让 strstr 提前停下，
 *    导致 OK / > / SEND OK 全部"隐身"，数据静默发不出去。
 *    详见 references/onenet-guide.md 第七、八节。
 */

#include "stm32f10x.h"

/* 初始化进度显示到 OLED；仅初始化阶段打开，连接成功后关闭 */
void BSP_SetOledLogEnable(uint8_t enable);
void BSP_DebugPrintf(char *format, ...);

#define REV_OK      0   /* 接收完成标志 */
#define REV_WAIT    1   /* 接收未完成标志 */

/* 初始化 USART3 并完成 AT / WiFi / TCP 连接；返回 0-成功 1-失败 */
_Bool ESP8266_Init(void);

/* 清空接收缓冲区（整体清零）。仅允许在确认无下行数据时调用；
 * 发送 AT 指令前后请用内部函数 ESP8266_DropAtEcho()，它会保留 +IPD 帧 */
void ESP8266_Clear(void);

_Bool ESP8266_SendCmd(char *cmd, char *res);

void ESP8266_SendData(unsigned char *data, unsigned short len);

/* 取出一帧下行数据（"+IPD,<len>:<payload>"），返回 payload 指针。
 * 返回值指向驱动内部静态缓存 g_IpdFrame，会被下一次调用覆盖。
 * timeOut：0-非阻塞，只尝试一次，取不到立即返回 0；
 *          其他值-最多等待 timeOut×5ms。
 * 按 <len> 长度精确取帧，凑齐才返回；返回后只把这一帧从接收缓冲区消费掉 */
unsigned char *ESP8266_GetIPD(unsigned short timeOut);

#endif
