# XiaoMiao Shell

学而思小喵掌机固件，保留 PlatformIO / Arduino-ESP32 框架。业务逻辑、屏幕驱动、菜单、键盘、Wi-Fi 和 MQTT 服务使用 C；main.cpp 仅把 Arduino 的 setup() / loop() 转交给 firmware.c 的 firmware_init() / firmware_loop()。已移除 Adafruit C++ 和 OledMenu 依赖。ST7735 的位图字体保留 Adafruit GFX 的 BSD 授权，见 LICENSE.font。

## 菜单与按键

开机先显示启动画面和固件版本。主页按上、下选择，A 或右键进入，Wi-Fi 与 MQTT 行右侧显示当前状态。界面只有顶部状态栏和内容区，不显示按键提示；状态栏居中显示时间，NTP 校时前不显示。操作反馈在屏幕底部临时显示 3 秒。短按 B 返回；应用中长按 B 约 800 ms 回主页。键盘中短按 B 取消，长按 B 退出应用。MQTT 正在运行时，在 MQTT 页面长按 B 取消连接／断开会话；已连接时也可选择 `Disconnect`。

| 应用 | 功能 |
| --- | --- |
| Wi-Fi | 扫描与连接、断线恢复、暂停／恢复、隐藏网络、忘记配置 |
| Light | GPIO36 光照 ADC、电压和相对亮度，未校准为 lux |
| Temp | GPIO39 NTC 温度估算，未经硬件校准 |
| Sound | 左右键按 100 Hz 调节 100–4000 Hz，A 试听 200 ms |
| Morse | 摩尔斯电码：A 键当电键练习并实时解码（左键删除、右键清空）；编辑消息并以 5–30 WPM 由蜂鸣器播放；A–Z、0–9 码表 |
| Games | 贪吃蛇（方向键控制，A 暂停）和 2048（方向键滑动，结束后 A 重开），最高分保存在 NVS |
| Buttons | 六个按键的引脚和状态 |
| MQTT | 编辑连接参数、连接 MQTT 3.1.1、QoS 1 发布 |
| System | 芯片、内存、Flash、运行时间与电池状态 |
| About | 固件说明 |

电池没有确认的 ADC 接线，状态栏显示问号，不估算电量。指南针和陀螺仪仍未加入菜单，C 版 MPU6050／HMC5883L 驱动保留在 src/hal/motion.*，供确认硬件后启用。

## Wi-Fi

进入页面会请求异步扫描。连接／获取 IP 期间，扫描会排队，**不会为了显示热点列表打断连接**。A 选择热点；左键重扫。网络列表占满整屏，锁形图标表示加密网络，右侧为信号强度；当前网络标 ✓，连接中标 `...`，失败标 `!`。连接状态、IP 和扫描状态显示在 `Manage networks` 页顶部；企业认证等不支持的网络灰色显示。列表最后的 `Manage networks` 提供以下操作：

- `Reconnect`：恢复连接，或重新尝试当前配置。
- `Pause auto-connect`：主动断开，并在本次运行期间暂停重连；重启后仍会连接保存的网络。
- `Join hidden network`：手动输入 SSID，再输入密码；留空密码表示开放网络。
- `Forget saved network`：在确认页按 A 后删除配置并断开，B 取消。此操作也禁用编译时初始配置的自动回填，重启后不会重新加入已忘记的初始网络。

SSID 支持 1–32 字节；密码为空或 8–63 字节。支持开放网络和 WPA/WPA2/WPA3 Personal，企业认证、WEP 和 64 位十六进制 PSK 未提供输入支持。键盘目前仅支持 ASCII；扫描可以列出 UTF-8 SSID，但屏幕字体无法完整显示中文。

Wi-Fi 由一个 FreeRTOS 任务独占管理，UI 只提交命令并读取加锁快照，ESP 事件回调只投递事件。连接、DHCP 和扫描分别有 15 秒、15 秒、12 秒超时；扫描中切换网络会等待扫描结束，扫描卡住或断开事件缺失时重启驱动。重启前的事件不会推进新连接状态。

拿到 IP 后才标记联网；普通断线按 1、2、4、8、16、30 秒退避重试，附加最多 500 ms 抖动，最终间隔不超过 30 秒。连续三次认证失败停止自动重试，用户可重新输入密码或到管理页重试。页面区分热点缺失、认证失败、连接超时和 DHCP 超时；串口记录断线 reason，不输出密码。

新配置在成功取得 IP 后才写入 NVS；失败尝试不会覆盖旧配置。仍可读取旧 Arduino 固件的 `wifi/network` blob 和早期 `ssid`／`password` 字符串。沿用 Arduino 框架的 NVS 初始化流程，业务代码不执行额外的擦除操作。为优先保证连接延迟和可靠性，当前关闭 Wi-Fi modem sleep，会增加耗电。

也可以复制 include/WifiConfig.example.h 为 include/WifiConfig.h，填写编译时初始凭据。该文件被 Git 忽略。初始配置只在没有有效保存配置且未执行“忘记网络”时启用。

## MQTT 与时间

先连接 Wi-Fi，再打开 MQTT。默认 broker.emqx.io:1883，Topic 为 test，Message 为 hi。服务器、端口、用户名、密码、Topic 和 Message 通过单个配置 blob 保存，兼容读取旧表单字段；写入失败会在页面提示。

连接与断开在独立任务执行，使用 Arduino-ESP32 自带 SDK 的 C MQTT 客户端处理协议、keepalive 和断线恢复。发布采用 QoS 1，页面在收到 PUBACK 后显示 `Publish acknowledged`；命令队列和 outbox 有容量上限。Topic 不支持通配符。本页面使用 TCP，没有 TLS。Wi-Fi 与 MQTT 密码均掩码显示。

设备取得 IP 后通过 NTP 校时，时区 UTC+8；同步前状态栏不显示时间，断网后继续计时。

## 硬件

ESP32，ST7735 黑标屏，160×128 横屏，旋转值 3。更换板卡需检查 include/BoardConfig.h。

| 资源 | 引脚 |
| --- | --- |
| 屏幕 SCK / MOSI / CS / DC / RESET | 18 / 23 / 5 / 4 / 19 |
| 上 / 下 / 左 / 右 / A / B | 2 / 13 / 27 / 35 / 34 / 12 |
| 光照 / 热敏电阻 | 36 / 39 |
| I²C SDA / SCL | 21 / 15 |
| 蜂鸣器 | 14 |
| SD CS | 22，未启用 |

GPIO34 和 GPIO35 使用外部上拉。SD 保持取消选择；GPIO19 当前用于屏幕复位，不作为 SPI MISO。

NTC 参考参数是 10 kΩ 串联电阻、25°C 时 10 kΩ、Beta=3950，参数集中在 BoardConfig.h。ADC 使用 ESP-IDF 校准接口；上述温度电路和光照算法仍需实机校准。

此前 I²C 探测在 SDA=21、SCL=15 发现 0x40，没有发现 MPU6050 或 HMC5883L。定义 `XIAOMIAO_I2C_DIAGNOSTICS` 可在启动时进行只读地址探测。

## 构建与烧录

安装 PlatformIO Core，运行：

也可以使用 `make flash` 构建并烧录，串口由 PlatformIO 自动检测。指定串口时运行 `make flash PORT=/dev/cu.usbmodemXXXX`。

```sh
pio run -e xiaomiao
pio device list
pio run -e xiaomiao -t upload --upload-port /dev/cu.usbmodemXXXX
pio device monitor -b 115200 --port /dev/cu.usbmodemXXXX
```

将端口替换为实际设备端口。工程保留 espressif32@6.12.0 与 framework=arduino，Flash 按 4 MB 配置。直接使用原来的 PlatformIO 构建和上传命令。C 模块调用 Arduino-ESP32 自带的 ESP32 SDK 接口，不需要安装或切换到 ESP-IDF 框架。

partitions.csv 显式保留此前 Arduino 默认的 NVS、OTA 和数据分区布局；NVS 位于 0x9000，大小为 0x5000。如果设备原先使用自定义分区，请先核对布局。

## 结构与检查

```text
src/main.cpp                Arduino setup/loop 入口，仅调用 firmware.h
src/firmware.*              启动顺序、版本信息、主循环
src/hal/st7735.*            原生 SPI ST7735 面板驱动
src/hal/display.*           帧缓冲、绘图与位图文字、变化行刷新
src/hal/hardware.*          GPIO 按键、ADC、蜂鸣器、NTP
src/hal/motion.*             可选 I²C、MPU6050、HMC5883L 驱动
src/services/wifi_policy.*  可在主机测试的纯 C 连接策略
src/services/wifi_manager.* ESP32 C 事件、驱动、NVS 与状态快照
src/services/mqtt_service.* MQTT 后台命令、协议客户端与配置
src/ui/input.*              键盘和短／长按状态
src/ui/shell.*              主页、导航、文本编辑器、提示消息
src/ui/app.h                应用接口（enter/tick/input/draw 等钩子）
src/ui/theme.h              配色与布局常量
src/ui/widgets.*            状态栏、提示条、列表、进度条等通用控件
src/ui/apps/*.c             各应用页面
src/services/morse.*        摩尔斯编码、电键解码和播放时序（纯 C，可主机测试）
src/games/*                 贪吃蛇与 2048 规则（纯 C，可主机测试）
scripts/version.py          用 git describe 生成 FIRMWARE_VERSION
```

```sh
cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined \
  test/test_logic.c src/services/wifi_policy.c src/services/morse.c \
  src/games/snake.c src/games/twenty48.c src/ui/input.c \
  -lm -o /tmp/xiaomiao-logic-tests
/tmp/xiaomiao-logic-tests
pio run -e xiaomiao
```

GitHub Actions 执行固件构建和上述检查。测试覆盖凭据边界、扫描／连接互斥、切网与暂停、认证失败预算、重连退避、DHCP 和扫描超时、驱动恢复、计时回绕、键盘和传感器换算，另有 100,000 次事件交错检查。

主机测试无法验证射频、电源或实际路由器兼容性。烧录后需检查：连续重扫、错误密码后重新输入、热点断电后恢复、DHCP 不响应、MQTT 发布确认及长时间运行中的内存余量；同时确认屏幕方向和颜色。
