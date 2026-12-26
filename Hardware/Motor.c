#include "Motor.h"
#include "stm32f10x.h"   

#define FAN_PIN         GPIO_Pin_0
#define FAN_PORT        GPIOB

void Motor_Init(void)	
{
	GPIO_InitTypeDef  GPIO_InitStructure; 
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB,ENABLE);
	
	GPIO_InitStructure.GPIO_Pin =  FAN_PIN;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
	GPIO_Init(FAN_PORT, &GPIO_InitStructure);

    GPIO_ResetBits(FAN_PORT,FAN_PIN);
}

void Motor_On(void)
{
	GPIO_SetBits(FAN_PORT,FAN_PIN);
}

void Motor_Off(void)
{
	GPIO_ResetBits(FAN_PORT,FAN_PIN);
}
