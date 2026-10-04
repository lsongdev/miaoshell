# XiaoMiao Shell

学而思小喵掌机的 PlatformIO / Arduino 固件。主界面是应用菜单；顶部状态栏显示页面标题、时间、Wi-Fi 信号和电池图标。每个应用独立处理一种设备功能。

## 菜单

主页使用上、下键选择，按 A 或右键进入应用。短按 B 返回上一层；在应用中长按 B 约 800 ms 返回主页。打开键盘时，短按 B 取消输入，长按 B 退出应用。MQTT 正在连接或已连接时，长按 B 会取消连接或断开 MQTT。

菜单从上到下依次为 Wi-Fi、Light、Thermometer、Sound、Buttons、MQTT、System、About。System 和 About 固定在最后。

| 应用 | 功能 |
| --- | --- |
| Wi-Fi | 扫描网络、选择网络、输入密码并保存配置。已保存的网络会在开机时自动连接。左键重新扫描。 |
| Light | 显示 GPIO36 光敏传感器的相对亮度、ADC 读数和电压。百分比按 ADC 电压估算，未经 lux 校准。 |
| Thermometer | 根据 GPIO39 热敏电阻读数估算摄氏温度，页面会标注未校准。 |
| Sound | 左、右键通过进度条以 100 Hz 步进调节 100–4000 Hz；按 A 试听约 200 ms。离开页面时停止蜂鸣器。 |
| Buttons | 显示六个按键的 GPIO 和按下状态。 |
| MQTT | 编辑服务器参数；连接后发布 Topic 和 Message。默认服务器 broker.emqx.io:1883、Topic 为 test、Message 为 hi。 |
| System | 显示芯片、CPU、内存、Flash、运行时间和电池读数状态。 |
| About | 显示固件和主要功能简介。 |

指南针和陀螺仪暂未加入菜单：本机 I²C 检查没有确认到对应传感器。相关应用代码保留在源码中，确认硬件后再启用。

## Wi-Fi 与 MQTT

选择 Wi-Fi 应用后，从扫描列表中选择网络。带锁的网络会提示输入密码；保存后设备重启时自动连接。设备也支持从本机配置文件读取初始网络，文件模板位于 include/WifiConfig.example.h。复制为 include/WifiConfig.h 并填写 SSID 和密码；该本机配置文件已被 Git 忽略，请勿提交真实凭据。

使用 MQTT 前先连接 Wi-Fi。未连接时可编辑 Broker、Port、User、Pass，底部按钮发起连接。默认 Broker 为 broker.emqx.io，端口为 1883，用户名和密码可留空。连接成功后页面显示服务器地址、Topic、Message 和 Send。Topic 默认 test，Message 默认 hi。服务器和 Topic 保存到设备；Message 在每次启动时恢复为 hi。

MQTT 使用 3.1.1 over TCP，当前页面没有 TLS。发布使用 QoS 1，Topic 不支持通配符。屏幕键盘显示输入字符，包括 Wi-Fi 密码和 MQTT 密码。

## 状态栏与已知硬件情况

Wi-Fi 连通后设备通过 NTP 校时，时区为 UTC+8；同步前显示 --:--。断网后时钟继续运行，断电后需要再次联网校时。

当前没有经过确认的电池采样引脚，因此固件不显示猜测的电池百分比。状态栏显示问号电池图标，System 页面和启动日志会报告电池读数不可用。确认实际 ADC 引脚和分压电路后，才能启用电池估算。

温度计算目前采用参考参数：10 kΩ 串联电阻、NTC 在 25°C 时为 10 kΩ、Beta=3950。这些参数尚未对本机电路校准。Light 显示的是相对强度，不是照度单位 lux。

本机的只读 I²C 地址探测在 SDA=21、SCL=15 时发现地址 0x40；交换两根线后没有响应。未检测到 MPU6050 或 HMC5883L，指南针和陀螺仪因此没有出现在菜单中。未启用的应用与 HAL 驱动仍保留在源码中。

## 硬件引脚

项目按 ESP32、ST7735、160×128 横屏的小喵掌机配置。其他板卡版本请先核对 include/BoardConfig.h。

| 资源 | 引脚 |
| --- | --- |
| 屏幕 SCK / MOSI / CS / DC / RESET | 18 / 23 / 5 / 4 / 19 |
| 上 / 下 / 左 / 右 / A / B | 2 / 13 / 27 / 35 / 34 / 12 |
| 光照 / 热敏电阻 | 36 / 39 |
| I²C SDA / SCL | 21 / 15 |
| 蜂鸣器 | 14 |
| SD 卡 CS | 22（当前未启用） |

GPIO34 和 GPIO35 使用板上的外部上拉。屏幕使用 ST7735 初始化参数 INITR_BLACKTAB 和旋转值 3。SD 卡未启用；参考接线把 GPIO19 同时标作屏幕复位和 SD MISO，接入前需确认实际电路。

## 构建与烧录

先安装 PlatformIO Core。工程在 platformio.ini 中固定 ESP32 平台和库版本。

~~~sh
pio run -e xiaomiao
pio device list
pio run -e xiaomiao -t upload --upload-port /dev/cu.usbmodemXXXX
pio device monitor -b 115200 --port /dev/cu.usbmodemXXXX
~~~

把示例串口替换为设备实际显示的端口。本项目不固定串口。

## 项目结构

~~~text
include/BoardConfig.h       板卡引脚和硬件参数
src/hal/                    屏幕、按键、Wi-Fi、电池、时钟和传感器接口
src/services/MqttClient.*   MQTT 后台任务和状态快照
src/ui/                     菜单外壳、状态栏、键盘和按键导航
src/apps/                   各菜单应用的页面与交互
test/test_logic.cpp         键盘、配置、导航状态和传感器换算检查
~~~

新增应用时，在 src/apps/ 实现 App，然后把它加入 src/ui/Shell.cpp 的 registry。注册表决定菜单顺序。应用页面使用内容区左上角为坐标原点；短按 B 可以由应用处理，未处理时返回主页。长按 B 默认返回主页，MQTT 可处理该事件以断开连接。

## 本地检查

~~~sh
pio run -e xiaomiao
c++ -std=c++11 -Wall -Wextra -Werror -fsanitize=address,undefined test/test_logic.cpp -o /tmp/xiaomiao-logic-tests
/tmp/xiaomiao-logic-tests
~~~

GitHub Actions 会构建固件并运行逻辑检查。传感器参数和电池换算仍需在实际硬件上校准。
