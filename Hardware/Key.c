#include "stm32f10x.h"                  // Device header
#include "delay.h"
#include "Key.h"

void Key_Init(void)
{
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA,ENABLE);
    
	GPIO_InitTypeDef GPIO_InitSturcture;
	GPIO_InitSturcture.GPIO_Mode = GPIO_Mode_IPU; //上拉输入
	GPIO_InitSturcture.GPIO_Pin = GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3 | GPIO_Pin_4 | GPIO_Pin_5;
	GPIO_InitSturcture.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA,&GPIO_InitSturcture);

}

uint8_t Key_GetNum(void)
{
	uint8_t KeyNum = 0;		
	
    // 定义静态变量，用于记录按键的上一次状态（实现松手检测）
    // 使用 static 可以让变量在函数退出后依然保留上次的值
    static uint8_t KeyA1_Last = 1;
    static uint8_t KeyA2_Last = 1;
    static uint8_t KeyA3_Last = 1;
    static uint8_t KeyA4_Last = 1;
    static uint8_t KeyA5_Last = 1;
    
    // 读取当前所有引脚的状态 (1为松开，0为按下)
    uint8_t KeyA1_Now = GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_1);
    uint8_t KeyA2_Now = GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_2);
    uint8_t KeyA3_Now = GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_3);
    uint8_t KeyA4_Now = GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_4);
    uint8_t KeyA5_Now = GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_5);

    // --- 模式切换 PA1---
    if (KeyA1_Now == 0 && KeyA1_Last == 1)			
    {
        Delay_ms(20); // 延时消抖
        if(GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_1) == 0) // 再次确认按下
        {
            KeyNum = 1;
        }
    }
    KeyA1_Last = KeyA1_Now; //按住不放时这里会变成0，下次进函数就不会再触发

    // --- 界面切换 PA2 ---
    if (KeyA2_Now == 0 && KeyA2_Last == 1)			
    {
        Delay_ms(20);											
        if(GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_2) == 0)
        {
            KeyNum = 2;
        }
    }
    KeyA2_Last = KeyA2_Now;

    // --- 数据选择 (PA3) ---
 	if (KeyA3_Now == 0 && KeyA3_Last == 1)			
	{
        Delay_ms(20);											
        if(GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_3) == 0)
        {
            KeyNum = 3;
        }
	}
    KeyA3_Last = KeyA3_Now;
    
    // --- 按键++ (PA4) ---
    if (KeyA4_Now == 0 && KeyA4_Last == 1)			
	{
        Delay_ms(20);											
        if(GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_4) == 0)
        {
            KeyNum = 4;
        }
	}
    KeyA4_Last = KeyA4_Now;

    // --- 按键-- (PA5) ---
    if (KeyA5_Now == 0 && KeyA5_Last == 1)			
	{
        Delay_ms(20);											
        if(GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_5) == 0)
        {
            KeyNum = 5;
        }
	}
    KeyA5_Last = KeyA5_Now;

	return KeyNum; // 如果没有按键按下，或者按住不放，都会返回 0
}

