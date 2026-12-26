#include "mq2.h"
#include "Delay.h"



void MQ2_Init(void)
{
	#if MODE
	{
		GPIO_InitTypeDef GPIO_InitStructure;
		
		RCC_APB2PeriphClockCmd (MQ2_AO_GPIO_CLK, ENABLE );	// 打开 ADC IO端口时钟
		GPIO_InitStructure.GPIO_Pin = MQ2_AO_GPIO_PIN;					// 配置 ADC IO 引脚模式
		GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AIN;		// 设置为模拟输入
		
		GPIO_Init(MQ2_AO_GPIO_PORT, &GPIO_InitStructure);				// 初始化 ADC IO

		AD_Init();
	}
	#else
	{
		GPIO_InitTypeDef GPIO_InitStructure;
		
		RCC_APB2PeriphClockCmd (MQ2_DO_GPIO_CLK, ENABLE );	// 打开连接 传感器DO 的单片机引脚端口时钟
		GPIO_InitStructure.GPIO_Pin = MQ2_DO_GPIO_PIN;			// 配置连接 传感器DO 的单片机引脚模式
		GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;			// 设置为上拉输入
		
		GPIO_Init(MQ2_DO_GPIO_PORT, &GPIO_InitStructure);				// 初始化 
		
	}
	#endif
	
}

#if MODE
uint16_t MQ2_ADC_Read(void)
{
	//设置指定ADC的规则组通道，采样时间
	return AD_GetValue();
}
#endif

uint16_t MQ2_GetData(void)
{
	
	#if MODE
	uint32_t  tempData = 0;
	for (uint8_t i = 0; i < MQ2_READ_TIMES; i++)
	{
		tempData += MQ2_ADC_Read();
		Delay_ms(5);
	}

	tempData /= MQ2_READ_TIMES;
	return tempData;
	
	#else
	uint16_t tempData;
	tempData = !GPIO_ReadInputDataBit(MQ2_DO_GPIO_PORT, MQ2_DO_GPIO_PIN);
	return tempData;
	#endif
}


/* 洁净空气基准电阻 R0（上电默认按 MQ2_CLEAN_AO_V 计算，可在洁净空气中调用 MQ2_CalibrateR0 重新标定） */
static float s_MQ2_R0 = 0.0f;

/*
 * 函数名：MQ2_CalcRs
 * 描述  ：由 AO 电压换算传感器电阻 RS = RL * (VCC - Vol) / Vol
 * 输入  ：vol-AO 引脚电压(V)
 * 输出  ：传感器电阻 RS(Ω)
 */
static float MQ2_CalcRs(float vol)
{
	if(vol <= 0.01f) vol = 0.01f;                 /* 防止除以 0 */
	if(vol >= MQ2_VCC - 0.01f) vol = MQ2_VCC - 0.01f;
	return MQ2_RL * (MQ2_VCC - vol) / vol;
}

/*
 * 函数名：MQ2_CalibrateR0
 * 描述  ：在洁净空气中标定 R0（建议预热后调用一次）
 * 输入  ：无
 * 输出  ：无
 */
void MQ2_CalibrateR0(void)
{
	#if MODE
	float sum = 0.0f;
	float vol = 0.0f;
	uint8_t i;

	for(i = 0; i < MQ2_READ_TIMES; i++)
	{
		sum += MQ2_ADC_Read();
		Delay_ms(5);
	}
	sum /= MQ2_READ_TIMES;
	/* ADC 实测电压 -> 还原 AO 电压（若加了分压电阻，用 MQ2_AO_DIVIDER 还原） */
	vol = (sum * MQ2_ADC_VREF / MQ2_ADC_MAX) / MQ2_AO_DIVIDER;
	s_MQ2_R0 = MQ2_CalcRs(vol);
	#endif
}

/*
 * 函数名：MQ2_GetData_PPM
 * 描述  ：读取烟雾浓度（ppm）
 * 输入  ：无
 * 输出  ：烟雾浓度，单位 ppm（≥0）
 * 备注  ：基于 STM32 3.3V ADC 参考电压换算，RS/R0 对数曲线拟合
 */
float MQ2_GetData_PPM(void)
{
	#if MODE
	float sum = 0.0f;
	float vol = 0.0f;
	float rs = 0.0f;
	float ratio = 0.0f;
	float ppm = 0.0f;
	uint8_t i;

	for(i = 0; i < MQ2_READ_TIMES; i++)
	{
		sum += MQ2_ADC_Read();
		Delay_ms(5);
	}
	sum /= MQ2_READ_TIMES;

	/* 1. ADC 原始值 -> AO 电压（STM32 ADC 参考电压 3.3V，12 位满量程 4095） */
	vol = (sum * MQ2_ADC_VREF / MQ2_ADC_MAX) / MQ2_AO_DIVIDER;

	/* 2. AO 电压 -> 传感器电阻 RS */
	rs = MQ2_CalcRs(vol);

	/* 3. 若尚未标定，用洁净空气电压计算 R0 */
	if(s_MQ2_R0 <= 0.0f)
	{
		s_MQ2_R0 = MQ2_CalcRs(MQ2_CLEAN_AO_V);
	}

	/* 4. RS/R0 -> ppm（MQ-2 烟雾灵敏度拟合曲线） */
	ratio = rs / s_MQ2_R0;
	ppm = MQ2_PPM_A * pow(ratio, MQ2_PPM_B) - MQ2_PPM_ZERO;
	if(ppm < 0.0f) ppm = 0.0f;

	return ppm;
	#else
	return 0.0f;   /* 数字 DO 模式不输出 ppm */
	#endif
}



