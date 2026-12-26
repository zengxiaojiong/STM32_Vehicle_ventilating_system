#ifndef __MQ2_H
#define	__MQ2_H
#include "stm32f10x.h"
#include "AD.h"
#include "delay.h"
#include "math.h"


#define MQ2_READ_TIMES	10  //MQ-2传感器ADC循环读取次数

/* ======================== MQ-2 烟雾 ppm 换算参数（按实际模块标定） ======================== */
#define MQ2_VCC             5.0f     // MQ-2 模块供电电压(V)，AO 分压基准（模块通常 5V 供电）
#define MQ2_RL              1000.0f  // 模块板载负载电阻 RL(Ω)，常见 1k/5.1k/10k，按实物修改
#define MQ2_ADC_VREF        3.3f     // STM32F103 ADC 参考电压(V)，固定 3.3V
#define MQ2_ADC_MAX         4095.0f  // 12 位 ADC 满量程
#define MQ2_CLEAN_AO_V      0.6f     // 洁净空气下标定的 AO 电压(V)，用于计算洁净空气基准电阻 R0
#define MQ2_AO_DIVIDER      1.0f     // AO 分压比例：无分压填 1.0；若按搭建文档加 20k上/10k下 分压，填 0.3333
/* MQ-2 烟雾浓度拟合曲线：ppm = MQ2_PPM_A * (RS/R0)^MQ2_PPM_B - MQ2_PPM_ZERO
 * 其中 R0 为洁净空气下标定的传感器电阻 RS_clean（RS/R0=1 时 ppm≈0）
 * 依据 MQ-2 datasheet 烟雾灵敏度对数曲线拟合，需按实际传感器标定微调 */
#define MQ2_PPM_A           25.8f
#define MQ2_PPM_B           -2.955f
#define MQ2_PPM_ZERO        25.8f    // 零点偏移，使洁净空气(RS=R0)时显示约 0 ppm
/* ================================================================================ */

//模式选择	
//模拟AO:	1
//数字DO:	0
#define	MODE 	1

/***************根据自己需求更改****************/
// MQ-2 GPIO宏定义
#if MODE
#define		MQ2_AO_GPIO_CLK								RCC_APB2Periph_GPIOA
#define 	MQ2_AO_GPIO_PORT							GPIOA
#define 	MQ2_AO_GPIO_PIN								GPIO_Pin_0
#define   ADC_CHANNEL               		ADC_Channel_0	// ADC 通道宏定义

#else
#define		MQ2_DO_GPIO_CLK								RCC_APB2Periph_GPIOA
#define 	MQ2_DO_GPIO_PORT							GPIOA
#define 	MQ2_DO_GPIO_PIN								GPIO_Pin_1			

#endif
/*********************END**********************/


void MQ2_Init(void);
uint16_t MQ2_GetData(void);
float MQ2_GetData_PPM(void);
void MQ2_CalibrateR0(void);   // 洁净空气中标定 R0（预热后调用一次）

#endif /* __ADC_H */

