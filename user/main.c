#include "stm32f10x.h"                  // Device header
#include "delay.h"
#include "OLED.h"
#include "Led.h"
#include "dht11.h"	
#include "MOTOR.h"
#include "Key.h"
#include "BUZZER.h"
#include "Timer.h"
#include "mq2.h"
#include "AD.h"
#include <stdio.h>
#include "Serial.h"
#include <string.h>
#include "bsp_cloud.h"
#include "bsp_esp8266.h"

volatile uint32_t g_SysMs = 0; // TIM2 中断 1ms 累加，供上云周期上报使用
u8 temp,humi;
float mq2_ppm;
u8 buff[30];
unsigned char Key_Num = 0;
u8 UI_Page = 0; // 0=实时数据界面，1=阈值设置界面
u8 Temp_Threshold = 34;   // 温度阈值 默认34度
u8 humi_Threshold = 60;   // 湿度阈值 默认60
u16 MQ2_Threshold = 2000;  // 烟雾阈值 默认2000ppm
u8 select_data = 0;//0-温度  1-湿度  2-MQ2浓度
u8  blink_flag = 1; // 闪烁标志位 (1显示，0隐藏)
u8 Ctrl_Mode = 0; // 0=自动模式，1=手动模式
u8 Buzzer_Led_Flag = 0; // 蜂鸣器LED状态标志位 (1开启，0关闭)



void System_Control(void); // 系统自动控制逻辑函数声明
void OLED_Show_Data_Page(void); // 显示数据界面
void OLED_Show_Set_Page(void);  // 显示设置界面
void Bluetooth_Control(void);

/* 提供给 bsp_cloud 的数据采集回调：填充当前传感器/控制状态 */
static void App_GetCloudData(BspCloud_Data_t *d)
{
    d->temp   = (int32_t)temp;
    d->humi   = (int32_t)humi;
    d->smoke  = (double)mq2_ppm;
    d->fan_on = (GPIO_ReadOutputDataBit(GPIOB, GPIO_Pin_0) == SET) ? 1 : 0;
    d->alarm  = (Buzzer_Led_Flag != 0) ? 1 : 0;
    d->mode   = (Ctrl_Mode == 1) ? 1 : 0;
}

int main(void)
{
	OLED_Init();
    DHT11_Init();
    Key_Init();
    Led_Init();	
    MQ2_Init();
    Delay_ms(500);          /* 等待 MQ-2 上电 AO 电压稳定 */
    MQ2_CalibrateR0();      /* 以当前洁净空气 AO 自动标定 R0（零 ppm 基准），避免硬编码 0.6V 与实际不符导致恒 0 */
	Motor_Init();
    Buzzer_Init();
    Timer_Init();
    Serial_Init();
    BSP_SetOledLogEnable(1);           // 打开 ESP8266 初始化进度的 OLED 显示
    BspCloud_Init(App_GetCloudData);   // 初始化 ESP8266 并接入 OneNET
    BSP_SetOledLogEnable(0);           // 关闭初始化日志，避免运行期覆盖主界面
    OLED_Clear();
    OLED_Show_Data_Page();

    

	while(1)
	{
        BspCloud_Process();  // 消费回执 + 周期上报
		//读取传感器数据
		DHT11_Read_Data(&temp,&humi);
		mq2_ppm = MQ2_GetData_PPM();
            //mq2_ppm = AD_GetValue();
        Bluetooth_Control();
        // 增加限幅
        if(mq2_ppm > 9999.9) {
            mq2_ppm = 9999.9;
        }
        if(mq2_ppm < 0.0) {
            mq2_ppm = 0.0;
        }

        /* 烟雾调试：每秒打印一次 ADC 原始值 / AO 电压(mV) / ppm*10
         * ⚠️ 工程开了 MicroLib，vsprintf 不支持 %f，故全部用整数打印 */
        {
            static uint32_t s_Mq2DbgMs = 0;
            if((uint32_t)(g_SysMs - s_Mq2DbgMs) >= 1000)
            {
                uint16_t adc = MQ2_GetData();
                uint16_t volMv = (uint16_t)((uint32_t)adc * 3300 / 4095);
                s_Mq2DbgMs = g_SysMs;
//                Serial_Printf("MQ2 ADC=%d Vol=%dmV ppmx10=%d\r\n",
//                    adc, volMv, (int)(mq2_ppm * 10));
            }
        }

        
        Key_Num = Key_GetNum(); // 获取按键编号

        if(Key_Num == 1)
        {
            Ctrl_Mode =! Ctrl_Mode;
            
            if(Ctrl_Mode == 0)//进入自动模式
                {
                    Mode_LED_On();//LED亮
                    System_Control();
                }
            else //进入手动模式
            {
                
                Mode_LED_Off();//LED灭
                Motor_Off(); // 关风扇
                Buzzer_Off(); // 关闭蜂鸣器
            }
        }
                  
        //界面切换
        if (Key_Num == 2)   
        {
            UI_Page = !UI_Page; 
            OLED_Clear();       
            
            if (UI_Page == 0) {
                OLED_Show_Data_Page(); 
            } else {
                OLED_Show_Set_Page();  
            }
        }     
        
        //实时温度显示界面
        if (UI_Page == 0) 
        {
            select_data = 0;//选择索引清零
            OLED_ShowNum(47, 0, temp, 2, OLED_8X16);
            OLED_ShowNum(47, 20, humi, 2, OLED_8X16);
            OLED_ShowString(47, 40, "      ", OLED_8X16); 
            {
                uint16_t smoke_int  = (uint16_t)mq2_ppm;
                uint16_t smoke_frac = (uint16_t)((mq2_ppm - smoke_int) * 10.0f + 0.5f);
                if(smoke_frac >= 10) { smoke_frac = 0; smoke_int++; }
                OLED_ShowNum(47, 40, smoke_int, 4, OLED_8X16);
                OLED_ShowChar(47 + 4 * OLED_8X16, 40, '.', OLED_8X16);
                OLED_ShowNum(47 + 5 * OLED_8X16, 40, smoke_frac, 1, OLED_8X16);
            }
            OLED_Update();
            // 刷新底部阈值显示
//            OLED_ShowNum(110, 0, Temp_Threshold, 2, OLED_8X16);
//            OLED_ShowNum(110, 20, humi_Threshold, 2, OLED_8X16);

    if(Ctrl_Mode == 0)//进入自动模式
    {
        OLED_ShowString(110, 0, "A", OLED_8X16);
    }
    else //进入手动模式
    {
        OLED_ShowString(110, 0, "M", OLED_8X16);
    }

            OLED_Update();   
            System_Control();

        }  
        //设置界面
        else
        {      
            if(Key_Num == 3)
            {
                if(++select_data == 3)
                    select_data = 0;
            }
            
            switch(select_data)
            {
                //温度
                case 0:
                    if (Key_Num == 4)//按键++
                    {
                        Temp_Threshold += 1;
                        if(Temp_Threshold > 99) Temp_Threshold = 99;
                    }
                    else if (Key_Num == 5)//按键--
                    {
                        if(Temp_Threshold > 0) Temp_Threshold -= 1;
                    } 
                break;
                //湿度  
                case 1:
                    if (Key_Num == 4)//按键++
                    {
                        humi_Threshold += 1;
                        if(humi_Threshold > 99) humi_Threshold = 99;
                    }
                    else if (Key_Num == 5)//按键--
                    {
                        if(humi_Threshold > 0) humi_Threshold -= 1;
                    } 
                break; 
                
                //浓度
                case 2:
                    if (Key_Num == 4)//按键++
                    {
                        MQ2_Threshold += 500;
                        if(MQ2_Threshold > 9000) MQ2_Threshold = 9000;
                    }
                    else if (Key_Num == 5)//按键--
                    {
                        if(MQ2_Threshold > 0) MQ2_Threshold -= 500;
                    } 
                break;                    
            }           
            
            if(select_data == 0 && blink_flag == 0)
                OLED_ShowString(80, 0, "  ", OLED_8X16); // 隐藏
            else
                OLED_ShowNum(80, 0, Temp_Threshold, 2, OLED_8X16); // 显示
            
            // 显示湿度阈值
            if(select_data == 1 && blink_flag == 0)
                OLED_ShowString(80, 18, "  ", OLED_8X16);
            else
                OLED_ShowNum(80, 18, humi_Threshold, 2, OLED_8X16);
                
            
            if(select_data == 2 && blink_flag == 0)
                OLED_ShowString(80, 35, "    ", OLED_8X16);
            else
                OLED_ShowNum(80, 35, MQ2_Threshold, 4, OLED_8X16);
                
            OLED_Update();
        }           


    
    
    }
}

void OLED_Show_Data_Page(void)
{
    OLED_ShowString(0, 0, "Temp:",OLED_8X16);
    OLED_ShowChinese(70, 0, "℃");

    OLED_ShowString(0, 20, "Humi:",OLED_8X16);
    OLED_ShowString(70, 20, "%",OLED_8X16);
    OLED_ShowString(77, 20, "RH", OLED_8X16);

    OLED_ShowString(0, 40, "Smoke:",OLED_8X16); 
    OLED_ShowString(96, 40, "ppm", OLED_8X16);   /* 烟雾浓度单位 ppm，放在数值右侧、模式字符左侧 */
    OLED_Update();
}

void OLED_Show_Set_Page(void)
{
    OLED_Clear();
    OLED_ShowString(0, 0, "Set_Temp:",OLED_8X16);
    OLED_ShowString(0, 18, "Set_Humi:",OLED_8X16);
    OLED_ShowString(0, 35, "Set_PPM:",OLED_8X16);
    OLED_Update();
}


void System_Control(void)
{
    if (Ctrl_Mode == 0)//进入自动模式下
    {
        if (temp >= Temp_Threshold) 
        {
            Motor_On();
            Buzzer_On();
        }   
        else if (mq2_ppm > (float)MQ2_Threshold)
        {
            Motor_On();
            Buzzer_On();
        }
        
        else if(humi >= humi_Threshold)
        {
            Motor_On();
        }
        else 
        {
            //关闭风扇
            Motor_Off();
            //关闭声光报警
            Buzzer_Off(); 
        }
    }
    else//手动模式下
    {
        //启动风扇
        if(Key_Num == 4)Motor_On();
        //关闭风扇
        else if(Key_Num == 5)Motor_Off();
    }   
}

void Bluetooth_Control(void)
{
        if(Serial_RxFlag == 1)
        { 
            //模式切换
            if(strstr((char*)Serial_RxPacket,"AUTO") != NULL) 
            {
                Ctrl_Mode = 0;
                Mode_LED_On();//LED亮
                Serial_SendString("AUTO_OK\r\n");
                System_Control();
            }
            else if(strstr((char*)Serial_RxPacket,"MANUAL") != NULL)
            {
                Ctrl_Mode = 1;
                Mode_LED_Off();//LED灭
                Motor_Off(); // 关风扇
                Buzzer_Off(); // 关闭蜂鸣器
                Serial_SendString("MANUAL_OK\r\n");
            }
            Serial_RxFlag = 0;

            //切换界面 
            if(strstr((char*)Serial_RxPacket,"SWITCH") != NULL) 
            {
                UI_Page = !UI_Page; 
                OLED_Clear();       
                
                if (UI_Page == 0) {
                    OLED_Show_Data_Page(); 
                } else {
                    OLED_Show_Set_Page();  
                }
                Serial_SendString("SWITCH_OK\r\n");
            }
            Serial_RxFlag = 0;

            //数据选择
            if(strstr((char*)Serial_RxPacket,"DATA") != NULL) 
            {
                if(++select_data == 3)
                    select_data = 0;
                Serial_SendString("DATA_OK\r\n");
            }
            Serial_RxFlag = 0;

            //按键++ / 启动风扇
            if(strstr((char*)Serial_RxPacket,"KEY++") != NULL) 
            {
                if(UI_Page == 1)//处于设置界面下才触发
                {                
                    switch(select_data)
                    {
                        //温度
                        case 0:
                                Temp_Threshold += 1;
                                if(Temp_Threshold > 99) Temp_Threshold = 99;
                                Serial_SendString("KEY++_OK\r\n");
                        break;
                        //湿度  
                        case 1:
                                humi_Threshold += 1;
                                if(humi_Threshold > 99) humi_Threshold = 99;
                                Serial_SendString("KEY++_OK\r\n");
                        break; 
                        
                        //浓度
                        case 2:
                                MQ2_Threshold += 500;
                                if(MQ2_Threshold > 9000) MQ2_Threshold = 9000;
                                Serial_SendString("KEY++_OK\r\n");
                        break;                    
                    }
                }
                if(Ctrl_Mode == 1 && UI_Page == 0)//处于手动模式下才触发,且在显示界面下
                {
                    Motor_On(); // 启动风扇  
                    Serial_SendString("Manual_Mode\r\n");
                    Serial_SendString("Motor_On_OK\r\n");
                }
            } 
            Serial_RxFlag = 0;
  
            //按键-- /关闭风扇
            if(strstr((char*)Serial_RxPacket,"KEY--") != NULL) 
            {
                if(UI_Page == 1)//处于设置界面下才触发
                {
                    switch(select_data)
                    {
                        //温度
                        case 0:
                                if(Temp_Threshold > 0) Temp_Threshold -= 1;
                                Serial_SendString("KEY--_OK\r\n");
                        break;
                        //湿度  
                        case 1:
                                if(humi_Threshold > 0) humi_Threshold -= 1;
                                Serial_SendString("KEY--_OK\r\n");
                        break; 
                        
                        //浓度
                        case 2:
                                if(MQ2_Threshold > 0) MQ2_Threshold -= 500;
                                Serial_SendString("KEY--_OK\r\n");
                        break;                    
                    }     
                 }
                if(Ctrl_Mode == 1 && UI_Page == 0)//处于手动模式下才触发,且在显示界面下
                {
                    Motor_Off(); // 关闭风扇  
                    Serial_SendString("Manual_Mode\r\n");
                    Serial_SendString("Motor_OFF_OK\r\n");
                }
            }
            Serial_RxFlag = 0;
        } 
}

void TIM2_IRQHandler(void)
{
	if (TIM_GetITStatus(TIM2, TIM_IT_Update) == SET)
    {
        g_SysMs++;   // 1ms 系统滴答（TIM2: 72MHz/7200/10 = 1kHz）

        static uint16_t blink_cnt = 0;
        static uint16_t buzzer_led_cnt = 0;
        static uint8_t led_toggle_flag = 0; // 0表示现在该亮，1表示现在该灭

        if(++blink_cnt >= 500)
        {
            blink_cnt = 0;
            blink_flag = !blink_flag; // 翻转闪烁标志位
        }

        if(Buzzer_Led_Flag == 1) 
        {
            if(++buzzer_led_cnt >= 500) // 500ms = 0.5s 翻转一次
            {
                buzzer_led_cnt = 0;
                if(led_toggle_flag == 0)
                {
                    Buzzer_Led_On();
                    led_toggle_flag = 1;
                }
                else
                {
                    Buzzer_Led_Off();
                    led_toggle_flag = 0;
                }
            }
        }
        else 
        {
            Buzzer_Led_Off();
            led_toggle_flag = 0; 
        }

		TIM_ClearITPendingBit(TIM2, TIM_IT_Update);

    }
}

