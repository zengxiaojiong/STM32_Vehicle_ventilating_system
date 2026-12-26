/*
 * 文件名：bsp_onenet.c
 * 描述  ：OneNET 云平台应用层（仅属性上报，不含 App 下行控制）
 * 备注  ：基于 STM32F103 标准外设库
 *
 * 物模型属性上报要点（详见 references/onenet-guide.md 第二、三节）：
 *   ① 属性值必须包裹在 {"value":...} 中，否则平台静默丢弃
 *   ② bool 属性必须用 true/false，不能写 1/0（整包校验失败会导致所有属性都不更新）
 *   ③ 属性上报必须用 QoS1（QoS0 会被 OneNET 平台直接丢弃）
 * 本文件只负责连接与发布；JSON 组包由上层 bsp_cloud.c 完成。
 */

#include "stm32f10x.h"

#include "bsp_esp8266.h"
#include "bsp_onenet.h"
#include "bsp_mqttkit.h"

#include <string.h>
#include <stdio.h>

/* ======================== 连接 ======================== */

/*
 * 函数名：OneNet_DevLink
 * 描述  ：与 OneNET 建立 MQTT 连接
 * 返回  ：0-成功 1-失败
 */
_Bool OneNet_DevLink(void)
{
    MQTT_PACKET_STRUCTURE mqttPacket = {NULL, 0, 0, 0};
    unsigned char *dataPtr;
    _Bool status = 1;

    BSP_DebugPrintf("OneNet_DevLink\r\nPROID: %s, DEVID: %s\r\n", ONENET_PROID, ONENET_DEVID);

    if(MQTT_PacketConnect(ONENET_PROID, ONENET_TOKEN, ONENET_DEVID, 256, 1,
                          MQTT_QOS_LEVEL0, NULL, NULL, 0, &mqttPacket) == 0)
    {
        ESP8266_SendData(mqttPacket._data, mqttPacket._len);     /* 发送 CONNECT */
        dataPtr = ESP8266_GetIPD(250);                           /* 等待 CONNACK */

        if(dataPtr != 0)
        {
            if(MQTT_UnPacketRecv(dataPtr) == MQTT_PKT_CONNACK)
            {
                switch(MQTT_UnPacketConnectAck(dataPtr))
                {
                    case 0: BSP_DebugPrintf("Tips: OneNET Connected\r\n"); status = 0; break;
                    case 1: BSP_DebugPrintf("WARN: Protocol error\r\n"); break;
                    case 2: BSP_DebugPrintf("WARN: Illegal clientid\r\n"); break;
                    case 3: BSP_DebugPrintf("WARN: Server error\r\n"); break;
                    case 4: BSP_DebugPrintf("WARN: User/pwd error\r\n"); break;
                    case 5: BSP_DebugPrintf("WARN: Illegal token\r\n"); break;
                    default: BSP_DebugPrintf("ERR: Unknown error\r\n"); break;
                }
            }
        }
        MQTT_DeleteBuffer(&mqttPacket);
    }
    else
    {
        BSP_DebugPrintf("WARN:\tMQTT_PacketConnect Failed\r\n");
    }

    return status;
}

/* ======================== 发布 ======================== */

/*
 * 函数名：OneNet_Publish
 * 描述  ：发布消息（属性上报，固定 QoS1）
 * 输入  ：topic-发布主题；msg-消息内容（JSON 字符串）
 */
void OneNet_Publish(const char *topic, const char *msg)
{
    MQTT_PACKET_STRUCTURE mqttPacket = {NULL, 0, 0, 0};

    //BSP_DebugPrintf("Publish Topic: %s, Msg: %s\r\n", topic, msg);

    /* 新版物模型属性上报必须使用 QoS1，QoS0 会被 OneNET 平台直接丢弃 */
    if(MQTT_PacketPublish(MQTT_PUBLISH_ID, topic, msg, strlen(msg),
                          MQTT_QOS_LEVEL1, 0, 1, &mqttPacket) == 0)
    {
        ESP8266_SendData(mqttPacket._data, mqttPacket._len);
        MQTT_DeleteBuffer(&mqttPacket);
    }
}

/* ======================== 平台应答处理 ======================== */

/*
 * 函数名：OneNet_RevPro
 * 描述  ：消费平台回执帧（PUBACK 等）。仅上报不订阅时仍需及时消费 PUBACK，
 *         否则 +IPD 帧会在接收缓冲区堆积，影响后续 AT 应答判断。
 *         本版本不含 App 下行控制，故不解析属性设置/命令帧。
 */
void OneNet_RevPro(unsigned char *cmd)
{
    unsigned char type = MQTT_UnPacketRecv(cmd);

    switch(type)
    {
        case MQTT_PKT_PUBACK:   /* QoS1 上报的确认帧 */
            if(MQTT_UnPacketPublishAck(cmd) == 0)
                //BSP_DebugPrintf("Tips:\tMQTT Publish Send OK\r\n");
            break;

        case MQTT_PKT_PUBREC:   /* QoS2 场景（默认 QoS1 不会收到，保留兼容） */
            if(MQTT_UnPacketPublishRec(cmd) == 0)
            {
                MQTT_PACKET_STRUCTURE mqttPacket = {NULL, 0, 0, 0};
                BSP_DebugPrintf("Tips:\tRev PublishRec\r\n");
                if(MQTT_PacketPublishRel(MQTT_PUBLISH_ID, &mqttPacket) == 0)
                {
                    ESP8266_SendData(mqttPacket._data, mqttPacket._len);
                    MQTT_DeleteBuffer(&mqttPacket);
                }
            }
            break;

        case MQTT_PKT_PUBCOMP:
            if(MQTT_UnPacketPublishComp(cmd) == 0)
                BSP_DebugPrintf("Tips:\tRev PublishComp\r\n");
            break;

        default:
            /* 下行控制已关闭：忽略属性设置等帧，但打印类型便于调试 */
            BSP_DebugPrintf("Info:\t忽略下行帧 type=%d\r\n", type);
            break;
    }
}
