#ifndef __DHT11_H
#define __DHT11_H 
#include "sys.h"   

//IO��������
#define DHT11_IO_IN()  {GPIOA->CRH&=0XFFFF0FFF;GPIOA->CRH|=8<<12;}// 1000 ����ODR�Ĵ����ж� ����or����  ����
#define DHT11_IO_OUT() {GPIOA->CRH&=0XFFFF0FFF;GPIOA->CRH|=3<<12;}//ͨ���������
////IO��������			


#define	DHT11_DQ_OUT PAout(11) //���ݶ˿�	PA0 
#define	DHT11_DQ_IN  PAin(11)  //���ݶ˿�	PA0 


u8 DHT11_Init(void);//��ʼ��DHT11
u8 DHT11_Read_Data(u8 *temp,u8 *humi);//��ȡ��ʪ��
u8 DHT11_Read_Byte(void);//����һ���ֽ�
u8 DHT11_Read_Bit(void);//����һ��λ
u8 DHT11_Check(void);//����Ƿ����DHT11
void DHT11_Rst(void);//��λDHT11    
#endif















