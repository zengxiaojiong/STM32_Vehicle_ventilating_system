#ifndef __BSP_ONENET_H
#define __BSP_ONENET_H

/*
 * 文件名：bsp_onenet.h
 * 描述  ：OneNET 云平台应用层头文件（仅属性上报，不含 App 下行控制）
 * 备注  ：基于 STM32F103 标准外设库
 */

/* ================== OneNET 设备配置区（在 OneNET 平台创建产品/设备后填入） ================== */
/* 产品 ID（OneNET 控制台 -> 产品 -> 产品ID） */
#define ONENET_PROID    "aU2tZ6RqFX"

/* 设备名称（OneNET 控制台 -> 设备 -> 设备名称） */
#define ONENET_DEVID    "auto"

/* 鉴权 Token（OneNET 控制台 -> 设备详情 -> 鉴权信息，或由 Token 工具生成） */
#define ONENET_TOKEN    "version=2018-10-31&res=products%2FaU2tZ6RqFX%2Fdevices%2Fauto&et=2019091457&method=md5&sign=nPrUStoROTND3VfbRpyxkg%3D%3D"

/* ================== 物模型主题（由上面的配置自动拼接，一般无需修改） ================== */
/* 属性上报：设备 -> 平台（发布，QoS1） */
#define ONENET_TOPIC_POST   "$sys/" ONENET_PROID "/" ONENET_DEVID "/thing/property/post"

/* 与 OneNET 建立 MQTT 连接；返回 0-成功 1-失败 */
_Bool OneNet_DevLink(void);

/* 发布消息（属性上报，内部固定 QoS1） */
void OneNet_Publish(const char *topic, const char *msg);

/* 平台返回数据处理（仅消费 PUBACK 等确认帧，保证上报通道不堵塞） */
void OneNet_RevPro(unsigned char *cmd);

#endif
