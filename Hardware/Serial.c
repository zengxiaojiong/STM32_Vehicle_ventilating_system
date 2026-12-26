#include "stm32f10x.h"                  // Device header
#include <stdio.h> 
#include <stdarg.h>
#include "Serial.h"


char Serial_RxPacket[100];//接收接收缓存区，char用于接收字符
uint8_t Serial_RxFlag; 		

void Serial_Init(void)
{
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1,ENABLE);
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA,ENABLE);
	
	/*引脚初始化*/
	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;				//复用推挽输出
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9  ;					//
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA,&GPIO_InitStructure);
	//PA10
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;				//上拉输入
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10  ;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA,&GPIO_InitStructure);
	
	USART_InitTypeDef USART_InitStructure;
	USART_InitStructure.USART_BaudRate = 9600;
	USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;	//不使用流控
	USART_InitStructure.USART_Mode = USART_Mode_Tx |USART_Mode_Rx;	 //同时开启发送和接收					
	USART_InitStructure.USART_Parity = USART_Parity_No;				//无需校验
	USART_InitStructure.USART_StopBits = USART_StopBits_1;			//停止位
	USART_InitStructure.USART_WordLength =USART_WordLength_8b;		//字长
	USART_Init(USART1,&USART_InitStructure);
	
	USART_ITConfig(USART1,USART_IT_RXNE,ENABLE);

	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
	
	NVIC_InitTypeDef NVIC_InitStructure;
	NVIC_InitStructure.NVIC_IRQChannel = USART1_IRQn;
	NVIC_InitStructure.NVIC_IRQChannelCmd =ENABLE;
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
	NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
	NVIC_Init(&NVIC_InitStructure);
	
	USART_Cmd(USART1,ENABLE);

}

void Serial_SendBite(uint8_t Byte)
{
	USART_SendData(USART1,Byte); //Byte变量写到TDR
	while(USART_GetFlagStatus(USART1,USART_FLAG_TXE)==RESET);

}

void Serial_SendArray(uint8_t *Array,uint16_t Length)
{
	uint16_t i;
	for(i = 0; i < Length; i++)
	{
		Serial_SendBite(Array[i]);
	}
}


void Serial_SendString(char* String)
{
	uint8_t i;
	for(i = 0; String[i] != '\0'; i++)
	{
		Serial_SendBite(String[i]); //发送字符串
	}
}

uint32_t Serial_Pow(uint32_t X,uint32_t Y)//取X的Y次方
{
	uint32_t Result = 1;
	while(Y--)
	{
		Result *= X;
	}
	return Result;
}

void Serial_SendNumber(uint32_t Number,uint8_t Length)
{
	uint8_t i;
	for(i = 0; i<Length; i++)
	{ 
		Serial_SendBite(Number /Serial_Pow(10,Length-i-1)%10 + '0'); //发送字符串
	}
}

int fputc(int ch,FILE *f)
{
	Serial_SendBite(ch);
	return ch;
}

void Serial_Printf(char *format,...)
{
	char String[100];
	va_list arg;
	va_start(arg,format);
	vsprintf(String,format,arg);
	va_end(arg);
	Serial_SendString(String);
}


///*标志位*/
//uint8_t Serial_GetRxFlag(void)
//{
//	if(Serial_RxFlag == 1)
//	{
//		Serial_RxFlag = 0;
//		return 1;  //拿到数据返回1
//	}
//	return 0;  //没收到数据返回0
//		
//}


void USART1_IRQHandler(void)
{
	static uint8_t pRxPacket = 0;
	if(USART_GetITStatus(USART1,USART_IT_RXNE)==SET)
	{
		uint8_t RxData = USART_ReceiveData(USART1);
		// 1. 如果收到的是回车符('\r') 或 换行符('\n')
		if(RxData == '\r' || RxData == '\n')
		{
			if(pRxPacket > 0) // 如果之前收到过数据
			{
				//GPIO_ResetBits(GPIOC, GPIO_Pin_13); 
				Serial_RxPacket[pRxPacket] = '\0'; // 手动加上字符串结束符
				Serial_RxFlag = 1;                 // 通知主程序：我收到一包完整数据啦！
				pRxPacket = 0;                     // 归零，准备接收下一句
			}
		}
		// 2. 如果收到的是普通字符（如 L, E, D...）
		else
		{
			if(pRxPacket < 99) // 防止数组越界
			{
				Serial_RxPacket[pRxPacket] = RxData;
				pRxPacket++;
			}
		}
		USART_ClearITPendingBit(USART1,USART_IT_RXNE);
	}
}
