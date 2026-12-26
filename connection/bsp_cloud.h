#ifndef __BSP_CLOUD_H
#define __BSP_CLOUD_H

/*
 * 文件名：bsp_cloud.h
 * 描述  ：OneNET 数据上报应用层头文件（仅上传，不含 App 下行控制）
 * 备注  ：基于 STM32F103 标准外设库
 */

#include "stm32f10x.h"

/* ================== OneNET 物模型属性定义（与平台保持一致） ==================
 * 标识符      功能名称    数据类型        数据值定义                     读写类型
 * alarm      报警状态    bool(布尔)     true-1, false-0                只读
 * fan_on     风扇开关    bool(布尔)     true-1, false-0                读写
 * humi       湿度        int32(整数)    0~100, 步长1, 相对湿度/%RH       只读
 * mode       控制模式    bool(布尔)     true-1, false-0                读写
 * smoke      烟雾浓度    double(双精度) 0~9999, 步长1, 百万分率/ppm      只读
 * temp       温度        int32(整数)    0~50, 步长1, 摄氏温度/℃          只读
 * ⚠️ 物模型里的 "true-1, false-0" 是平台内部取值映射，上报仍须用 JSON 布尔
 *    true/false，写成数字 1/0 会导致 params 整包校验失败、所有属性不更新
 * ========================================================================== */
typedef struct
{
    int32_t  temp;     /* temp  温度 ℃    0~50  */
    int32_t  humi;     /* humi  湿度 %RH   0~100 */
    double   smoke;    /* smoke 烟雾 ppm   0~9999 */
    uint8_t  fan_on;   /* fan_on 风扇开关  0-关, 1-开 (上报 true/false) */
    uint8_t  alarm;    /* alarm 报警状态   0-正常, 1-报警 (上报 true/false) */
    uint8_t  mode;     /* mode  控制模式   0-自动, 1-手动 (上报 true/false) */
} BspCloud_Data_t;

/*
 * 数据提供回调类型：由应用层实现， filling 当前传感器/控制状态
 * 输入：data-待填充的数据结构体指针
 */
typedef void (*BspCloud_GetDataCb)(BspCloud_Data_t *data);

/*
 * 函数名：BspCloud_Init
 * 描述  ：初始化 ESP8266 并接入 OneNET，注册数据提供回调
 * 输入  ：cb-数据提供回调（由 main.c 实现）
 * 返回  ：0-成功 1-失败（失败时仅本地模式，不阻塞其它功能）
 */
uint8_t BspCloud_Init(BspCloud_GetDataCb cb);

/*
 * 函数名：BspCloud_Process
 * 描述  ：主循环调用，处理平台回执 + 周期上报（周期 2s）
 * 输入  ：无
 */
void BspCloud_Process(void);

/*
 * 函数名：BspCloud_Upload
 * 描述  ：立即上报一次当前数据（组 JSON 并发布到 ONENET_TOPIC_POST）
 * 输入  ：data-待上报的数据
 */
void BspCloud_Upload(const BspCloud_Data_t *data);

#endif
