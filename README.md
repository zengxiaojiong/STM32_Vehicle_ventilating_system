# 车载智能自动通风控制系统

基于 STM32F103C8T6 的车载密闭空间智能通风与烟雾安全预警系统。

## 一、项目简介

系统实时监测车内温度、湿度与烟雾浓度，按设定阈值自动控制散热风扇启停，并在超阈值时驱动蜂鸣器与 LED 声光报警。提供本地 OLED 显示与 5 键人机交互，同时通过 ESP8266（MQTT / OneNET 云平台）周期上报数据，并支持通过 USART1 的蓝牙串口模块（或 USB-TTL）发送指令进行无线控制。

**主要功能**

| 功能 | 实现 |
| --- | --- |
| 环境采集 | DHT11 采集温湿度；MQ-2 经 ADC 采集并换算烟雾 ppm（上电自动标定 R0） |
| 通风控制 | 温度 / 湿度 / 烟雾任一超阈值时通过继电器启动风扇，否则关闭；支持自动 / 手动模式 |
| 声光报警 | 超阈值时蜂鸣器鸣叫、PC13 报警 LED 闪烁（TIM2 1ms 时基驱动） |
| 本地显示 | 0.96 寸 OLED 实时显示温湿度、烟雾浓度、工作模式；支持阈值设置界面 |
| 按键交互 | 5 个按键完成模式切换、界面切换、数据选择、阈值增减、手动开关风扇 |
| 上云 | ESP8266 通过 AT 指令连接 WiFi 与 OneNET，每秒上报一次物模型数据 |
| 蓝牙 / 串口控制 | USART1 接收 `AUTO`、`MANUAL`、`SWITCH`、`DATA`、`KEY++`、`KEY--` 等指令并回复 `*_OK` |

**默认参数（见 `user/main.c`）**

- 温度阈值 `34℃`、湿度阈值 `60%`、烟雾阈值 `2000 ppm`
- 自动模式 `AUTO` 为默认模式；开机先在 OLED 显示 6 句 ESP8266 初始化进度，完成后进入实时数据主界面

**串口分工**

| 串口 | 引脚 | 波特率 | 用途 |
| --- | --- | --- | --- |
| USART1 | PA9(TX) / PA10(RX) | 9600 | 蓝牙 / USB-TTL 指令控制与应答 |
| USART3 | PB10(TX) / PB11(RX) | 115200 | ESP8266 AT 指令通信 |
| USART2 | PA2 / PA3 | — | 已分配给按键，不可用 |

**云平台配置（见 `connection/bsp_onenet.h`、`connection/bsp_esp8266.c`）**

- WiFi：`SSID = "111"`、`密码 = "1008612345"`（按实际热点修改）
- OneNET：`mqtts.heclouds.com:1883`，产品 ID `aU2tZ6RqFX`，设备名 `auto`

## 二、硬件清单

面包板搭建，主控为 STM32F103C8T6 最小系统板（蓝板）。

| 元器件 | 数量 | 说明 |
| --- | --- | --- |
| STM32F103C8T6 最小系统板 | 1 | 主控 |
| 面包板（830 孔） | 1 | 搭建载体 |
| 杜邦线 | 若干 | 公对公为主 |
| DHT11 温湿度传感器模块 | 1 | 单总线，DATA 接 PA11 |
| MQ-2 烟雾传感器模块 | 1 | 模拟输出 AO 接 PA0（ADC1_IN0） |
| 0.96 寸 OLED 显示屏模块（I2C） | 1 | 4 针 VCC/GND/SCL/SDA，软件 I2C |
| 继电器模块（1 路） | 1 | 控制散热风扇电源通断 |
| 散热风扇 + 独立电源 | 1 | 由继电器触点供电 |
| 蜂鸣器模块 | 1 | I/O 接 PB7 |
| LED（报警指示） | 1 | 接 PC13，可用板载 LED |
| 按键 | 5 | 模式 / 界面 / 数据选择 / ++ / -- |
| ESP8266 模块（建议 ESP-01S） | 1 | WiFi 上云，接 USART3，必须 3.3V |
| 蓝牙串口模块（HC-05 / HC-06，可选） | 1 | 与 USB-TTL 二选一接 USART1 |
| USB-TTL 模块（CH340 / CP2102，3.3V） | 1 | 下载 / 调试 / 串口指令 |
| 4.7kΩ 电阻 | 1 | DHT11 DATA 上拉（模块自带可省略） |
| 220Ω~1kΩ 电阻 | 1 | 报警 LED 限流 |
| 分压电阻（20kΩ + 10kΩ） | 2 | MQ-2 AO 降压至 ≤3.3V |

工具：万用表、下载器（ST-Link 或 USB-TTL）。

## 三、接线 / 运行步骤

### 1. 引脚分配速查

| 模块 | STM32 引脚 | 接口 | 供电 |
| --- | --- | --- | --- |
| DHT11 | PA11（DATA） | 单总线 GPIO | 3.3V |
| MQ-2 | PA0（AO） | ADC1_IN0 | 5V（AO 需分压） |
| OLED | PB8（SCL）、PB9（SDA） | 软件 I2C | 3.3V |
| 继电器（风扇） | PB0（IN） | GPIO 输出 | 5V（按模块规格） |
| 蜂鸣器 | PB7（I/O） | GPIO 输出 | 3.3V/5V |
| 报警 LED | PC13 | GPIO 输出 | 经限流电阻接地 |
| 按键 ×5 | PA1 / PA2 / PA3 / PA4 / PA5 | GPIO 上拉输入 | 另一端接 GND |
| ESP8266 | PB10（TX）、PB11（RX） | USART3 | 3.3V（必须） |
| 蓝牙 / USB-TTL | PA9（TX）、PA10（RX） | USART1 | 3.3V TTL |

按键功能：`PA1`=模式切换、`PA2`=界面切换、`PA3`=数据选择、`PA4`=++、`PA5`=--。

### 2. 接线要点

1. **电源先行**：先接好 3.3V / 5V / GND 电源轨，用万用表确认电压；所有 GND 必须共地。
2. **TX/RX 交叉**：ESP8266 的 TX→PB11、RX→PB10；蓝牙 / USB-TTL 的 TXD→PA10、RXD→PA9。
3. **电平安全**：ESP8266 必须 3.3V，严禁 5V；MQ-2 的 AO 最高接近 5V，须经 20kΩ+10kΩ 分压到 ≤3.3V 再接 PA0；5V TTL 的蓝牙 TXD 接 PA10 也需分压。
4. **供电电流**：ESP8266 发射峰值约 300mA，建议独立 3.3V 供电并加 100µF + 0.1µF 滤波电容，且与 STM32 共地；蓝牙模块同样建议避免与 ESP8266 共用电源。
5. **风扇隔离**：继电器触点侧由外部电源给风扇供电，勿把风扇直接接到开发板电源。
6. **逐个验证**：接一个模块测一个，不要带电插拔，信号线尽量短。

完整逐模块接线与接线总表见 `车载智能自动通风控制系统硬件搭建文档.md`。

### 3. 编译与运行

1. 用 Keil MDK 打开 `project.uvprojx`（工程使用标准外设库 + MicroLib，启动文件 `startup_stm32f10x_md.s`）。
2. 按实际环境修改 `connection/bsp_esp8266.c` 中的 WiFi 账号密码，以及 `connection/bsp_onenet.h` 中的 OneNET 产品 ID / 设备名 / Token。
3. 编译并下载到 STM32F103C8T6（ST-Link 或 USB-TTL）。
4. 上电后 OLED 依次显示 6 句 ESP8266 初始化进度（`1. AT` ~ `6. ESP8266 Init OK`），随后自动清屏进入实时数据主界面；若 ESP8266 未就绪则进入本地模式，不影响按键 / 显示 / 通风控制。
5. 蓝牙 APP 或串口助手设为 **9600bps、8N1**，发送指令需以 `\r` 或 `\n` 结尾。

**蓝牙 / 串口指令**

| 指令 | 作用 | 回复 |
| --- | --- | --- |
| `AUTO` | 切到自动模式 | `AUTO_OK` |
| `MANUAL` | 切到手动模式 | `MANUAL_OK` |
| `SWITCH` | 切换数据 / 阈值界面 | `SWITCH_OK` |
| `DATA` | 切换选择的数据项 | `DATA_OK` |
| `KEY++` | 设置界面阈值 +1；手动模式下开风扇 | `KEY++_OK` / `Motor_On_OK` |
| `KEY--` | 设置界面阈值 -1；手动模式下关风扇 | `KEY--_OK` / `Motor_OFF_OK` |

## 四、目录结构

```
代码+esp8266/
├── project.uvprojx / project.uvoptx   Keil MDK 工程文件
├── keilkill.bat                       清理编译中间文件
├── onenet步骤.docx                    OneNET 平台配置步骤
├── 车载智能自动通风控制系统需求功能清单.md
├── 车载智能自动通风控制系统硬件搭建文档.md
├── README.md                          本文档
│
├── user/                              用户应用层
│   ├── main.c                         主函数、初始化、主循环、蓝牙指令与界面逻辑、TIM2 中断
│   ├── stm32f10x_it.c/.h              中断服务模板
│   └── stm32f10x_conf.h               标准外设库头文件配置
│
├── Hardware/                          硬件驱动
│   ├── OLED.c/.h, OELD_Data.c/.h      OLED 显示驱动与字库（软件 I2C，PB8/PB9）
│   ├── DHT11/dht11.c/.h               DHT11 温湿度（PA11）
│   ├── mq2.c/.h                       MQ-2 烟雾采集与 ppm 换算（PA0，工程实际编译）
│   ├── MQ2/MQ2.c/.h                   MQ-2 备用驱动（未加入工程）
│   ├── Motor.c/.h                     风扇继电器控制（PB0）
│   ├── BUZZER.c/.h                    蜂鸣器控制（PB7）
│   ├── Led.c/.h                       模式 / 报警 LED（PC13、PB5）
│   ├── Key.c/.h                       5 按键扫描（PA1~PA5）
│   └── Serial.c/.h                    USART1 初始化、收发与中断接收（9600）
│
├── System/                            系统基础
│   ├── AD.c/.h                        ADC 采集（MQ-2 用）
│   ├── Delay.c/.h                     延时
│   ├── Timer.c/.h                     TIM2 1ms 时基初始化
│   └── sys/sys.c/.h                   系统相关
│
├── connection/                        联网与云平台
│   ├── bsp_esp8266.c/.h               ESP8266 AT 指令驱动（USART3）、初始化进度 OLED 显示
│   ├── bsp_mqttkit.c/.h, bsp_mqtt_common.h  MQTT 报文组包 / 解包
│   ├── bsp_onenet.c/.h                OneNET 连接与发布、设备三元组配置
│   └── bsp_cloud.c/.h                 数据上报应用层（1s 周期上报、采集回调）
│
├── Start/                             启动与内核
│   ├── startup_stm32f10x_md.s         启动文件（中容量，工程使用）
│   ├── core_cm3.c/.h                  Cortex-M3 内核
│   └── system_stm32f10x.c/.h          系统时钟
│
├── library/                           STM32F10x 标准外设库（stm32f10x_*.c/.h、misc.c）
├── DebugConfig/                       调试配置
├── Objects/ , Listings/               Keil 编译输出
└── .vscode/                           VS Code 配置
```
