/*
 * 文件名：bsp_cloud.c
 * 描述  ：OneNET 数据上报应用层（仅上传，不含 App 下行控制）
 * 备注  ：基于 STM32F103 标准外设库
 *
 * 依赖 main.c 提供的 TIM2 1ms 系统滴答全局变量 g_SysMs（与硬件搭建/工程一致），
 * 若工程没有该变量，请把本文件的上报周期计时改为 Delay_ms 或自定义时基。
 */

#include "stm32f10x.h"
#include "bsp_cloud.h"
#include "bsp_esp8266.h"
#include "bsp_onenet.h"
#include "delay.h"

#include <stdio.h>

/* 上报周期（ms） */
#define BSP_CLOUD_UPLOAD_PERIOD_MS  1000

extern volatile uint32_t g_SysMs;   /* TIM2 中断 1ms 累加（main.c 定义） */

static BspCloud_GetDataCb s_GetDataCb = 0;
static uint32_t s_LastUploadMs = 0;
static uint8_t s_CloudConnected = 0;

/*
 * 函数名：BspCloud_Init
 * 描述  ：初始化 ESP8266 并接入 OneNET
 */
uint8_t BspCloud_Init(BspCloud_GetDataCb cb)
{
    s_GetDataCb = cb;
    s_CloudConnected = 0;

    /* ① 初始化 ESP8266（AT / WiFi / TCP 连接 OneNET MQTT 服务器）
     *    失败直接返回，不阻塞 OLED/按键/传感器等本地功能 */
    if(ESP8266_Init())
    {
        BSP_DebugPrintf("Cloud: ESP8266 not ready, local mode only\r\n");
        return 1;
    }

    /* ② 建立 MQTT 连接（有限次重试，避免平台不可达时永久卡死本地控制） */
    {
        uint8_t retry = 0;
        while(OneNet_DevLink() && ++retry < 5)
            Delay_ms(500);
        s_CloudConnected = (retry < 5) ? 1 : 0;
    }

    /* ③ 订阅完不立即上报，让主循环先跑几轮把 CONNACK/PUBACK 消费掉 */
    s_LastUploadMs = g_SysMs;

    return (s_CloudConnected == 0) ? 0 : 1;
}

/*
 * 函数名：BspCloud_Upload
 * 描述  ：按 OneNET 新版物模型格式上报当前数据
 * 备注  ：⚠️ 属性值必须 {"value":...} 包装；bool 属性必须 true/false，不能 1/0
 *         ⚠️ 数值属性按物模型取值范围限幅，防止越界导致 params 整包校验失败
 */
void BspCloud_Upload(const BspCloud_Data_t *data)
{
    char msgBuf[256];
    int32_t  temp;
    int32_t  humi;
    double   smoke;

    if(data == 0)
        return;

    /* 物模型取值范围：temp 0~50, humi 0~100, smoke 0~9999 */
    temp  = (data->temp  < 0)    ? 0    : (data->temp  > 50)   ? 50   : data->temp;
    humi  = (data->humi  < 0)    ? 0    : (data->humi  > 100)  ? 100  : data->humi;
    smoke = (data->smoke < 0.0)  ? 0.0  : (data->smoke > 9999.0) ? 9999.0 : data->smoke;

    sprintf(msgBuf,
        "{\"id\":\"1\",\"version\":\"1.0\",\"params\":{"
        "\"temp\":{\"value\":%d},"
        "\"humi\":{\"value\":%d},"
        "\"smoke\":{\"value\":%.0f},"
        "\"fan_on\":{\"value\":%s},"
        "\"alarm\":{\"value\":%s},"
        "\"mode\":{\"value\":%s}}}",
        (int)temp, (int)humi, smoke,
        data->fan_on ? "true" : "false",
        data->alarm  ? "true" : "false",
        data->mode   ? "true" : "false");

    OneNet_Publish(ONENET_TOPIC_POST, msgBuf);
}

/*
 * 函数名：BspCloud_Process
 * 描述  ：主循环调用：消费回执 + 周期上报
 */
void BspCloud_Process(void)
{
    unsigned char *dataPtr;

    if(!s_CloudConnected)
        return;

    /* 0 = 非阻塞，一次把缓冲区里所有已收到的帧处理完（消费 PUBACK，防止堆积） */
    while((dataPtr = ESP8266_GetIPD(0)) != 0)
    {
        OneNet_RevPro(dataPtr);
    }

    if((uint32_t)(g_SysMs - s_LastUploadMs) >= BSP_CLOUD_UPLOAD_PERIOD_MS)
    {
        s_LastUploadMs = g_SysMs;
        if(s_GetDataCb != 0)
        {
            BspCloud_Data_t data;
            s_GetDataCb(&data);
            BspCloud_Upload(&data);
        }
    }
}
