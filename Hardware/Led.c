#include "stm32f10x.h"                  // Device header
#include "Led.h"

void Led_Init(void)
{
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB,ENABLE);
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC,ENABLE);
	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_5;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz; 
	GPIO_Init(GPIOB,&GPIO_InitStructure);

 	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_13;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz; 
	GPIO_Init(GPIOC,&GPIO_InitStructure);

    GPIO_ResetBits(GPIOB,GPIO_Pin_5);//LED亮
    GPIO_SetBits(GPIOB,GPIO_Pin_6);//LED灭
	GPIO_ResetBits(GPIOC,GPIO_Pin_13);//上电为自动模式,LED亮
}

void Mode_LED_On(void)
{
	GPIO_ResetBits(GPIOC,GPIO_Pin_13);//LED灭
}

void Mode_LED_Off(void)
{
	GPIO_SetBits(GPIOC,GPIO_Pin_13);//LED灭
}

void Buzzer_Led_On(void)
{
	GPIO_ResetBits(GPIOB,GPIO_Pin_5);
}

void Buzzer_Led_Off(void)
{
	GPIO_SetBits(GPIOB,GPIO_Pin_5);
}
