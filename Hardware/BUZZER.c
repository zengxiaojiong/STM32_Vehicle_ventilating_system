#include "BUZZER.h"
#include "stm32f10x.h"   
#include "stm32f10x_gpio.h"

#define ALARM_PIN       GPIO_Pin_7
#define ALARM_PORT      GPIOB

extern u8 Buzzer_Led_Flag; // 声明外部变量

void Buzzer_Init(void)	
{
	GPIO_InitTypeDef  GPIO_InitStructure; 
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB,ENABLE);
	
	GPIO_InitStructure.GPIO_Pin =  ALARM_PIN;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
	GPIO_Init(ALARM_PORT, &GPIO_InitStructure);
    
	/* 初始化后默认关闭蜂鸣器，避免上电瞬间误响 */
	GPIO_ResetBits(ALARM_PORT, ALARM_PIN);
}

void Buzzer_On(void)
{
	GPIO_SetBits(ALARM_PORT, ALARM_PIN);
	
    
	Buzzer_Led_Flag = 1;             // 开启闪烁标志位，让定时器去闪灯
}

void Buzzer_Off(void)
{
    GPIO_ResetBits(ALARM_PORT, ALARM_PIN);
	Buzzer_Led_Flag = 0;             // 关闭闪烁标志位
}
