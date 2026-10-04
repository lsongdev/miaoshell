# 小喵菜单应用（PlatformIO）

ESP32 小喵掌机的状态栏、菜单和硬件应用示例。屏幕顶部 16 像素显示页面标题、中间时间、Wi-Fi 信号、电池图标和右侧电量；其余区域由主页菜单或当前应用绘制。标题过长时省略显示，避免与时间重叠。Wi-Fi 连通后异步启动 NTP 校时，时区为 UTC+8；未校时显示 `--:--`，校时后断网仍继续走时，断电后需要重新校时。

## 硬件假设

本项目按 [小喵掌机开发资料](https://github.com/pysn2012/xueersi-xiaomiao) 中的 ESP32 + ST7735（横屏 160×128）配置实现，已在用户设备写入并调整屏幕方向。原项目的 ESP8266 配置已替换。若你的设备是其他版本，先核对 `include/BoardConfig.h` 和屏幕初始化参数。

| 功能 | GPIO |
| --- | --- |
| TFT SCK / MOSI / CS / DC / RESET | 18 / 23 / 5 / 4 / 19 |
| 上 / 下 / 左 / 右 / A / B | 2 / 13 / 27 / 35 / 34 / 12 |
| 光照 / 热敏电阻 | 36 / 39 |
| I2C SDA / SCL | 21 / 15 |
| 蜂鸣器 | 14 |
| SD CS（本项目保持未选中） | 22 |

GPIO34/35 采用 INPUT，依赖板载外部上拉；其他按键采用 INPUT_PULLUP，低电平按下。屏幕初始化使用 Adafruit ST7735 `INITR_BLACKTAB`、旋转 3；颜色、方向或偏移不匹配时按实际面板调整 `src/hal/Screen.cpp`。

参考资料没有明确的电池采样引脚，默认 `batteryPin = -1`，实际未进行电池采样。状态栏仅显示靠右的问号电池图标，隐藏未知电量数字；Wi-Fi 图标随电池位置紧凑排列。读到电量时才在电池右侧显示数字。System 显示 `Battery: unavailable`，启动串口也会报告原因。未知电量不表示空电池。确认 ADC 引脚和分压电路后，在 BoardConfig.h 设置 `batteryPin`、`batteryDivider` 和空/满电压。电量为电压线性估算，不表示充电状态。Wi-Fi 工作时应选择可用的 ADC1 引脚，避免与传感器和按键冲突。

## 构建和使用

```sh
pio run
pio run -t upload
pio device monitor
```

上传方式、串口及是否需要 USB-TTL 转接器取决于硬件版本。项目不指定固定串口，可用 `pio device list` 查找后加 `--upload-port`。仓库现有 CI 使用 `pio run` 构建此环境。

可选 Wi-Fi 配置：复制 `include/WifiConfig.example.h` 为 `include/WifiConfig.h`，填写 SSID 和密码，重新编译。该文件已被 Git 忽略。启动时优先连接设备保存的 Wi-Fi；没有保存信息时使用该可选配置。两者均为空则保持未连接。

- 主菜单：上/下循环选择，A 或右键进入。
- 应用：短按 B 返回，长按 B 达到 800 ms 时立即退出到菜单，保持原选择位置；无需应用实现 input。键盘内短按 B 取消输入，长按 B 关闭键盘并退出应用。MQTT 正在运行时，页面内长按 B 断开 MQTT 并留在连接表单；短按 B 返回菜单。
- Wi-Fi setup（配置应用）：显示已保存的网络，异步扫描并按信号排序，去重后最多保留 24 个热点。列表显示信号图标、名称、锁图标；上/下选择，A 或右键直接连接选中的热点，左键重新扫描；有密码的热点直接打开屏幕键盘，B 返回主菜单。提交配置时将 SSID/密码一起保存至 NVS；每次开机自动读取并连接。15 秒未连接显示离线状态，10 秒后后台重试，配置仍保留。支持开放网络和 WPA 个人认证，未接入 WEP/企业认证。
- Light（照度计）：每 200 ms 平均采样光照 ADC，显示相对强度百分比、进度条、原始 ADC 与电压。百分比按 0–3.3 V 估算，未校准为 lux。
- Thermometer（温度计）：每 250 ms 平均采样 NTC 电压，按 Beta 模型估算摄氏度，标注未校准。默认假设 NTC 接地、串联电阻 10 kΩ、NTC 在 25°C 为 10 kΩ、Beta=3950，来自[上游参考配置](https://github.com/pysn2012/xueersi-xiaomiao/blob/main/esphome/packages/sensors.yaml)，并非本机电路实测结论。可在 BoardConfig.h 调整；开路、短路或估算超出 -40–125°C 时显示 `--`。
- Sound：上/下调整频率，A 播放 200 ms；离开页面立即关闭蜂鸣器。
- Buttons：实时显示按键状态；B 仍用于返回。
- System：芯片、CPU、堆内存、Flash、运行时间和电池可用状态。
- MQTT：未连接时显示服务器连接表单，连接后显示服务器地址和 Topic / Message / Send，长按 B 断开。

屏幕文案暂用英文，Adafruit GFX 默认字体不包含中文；中文菜单需要额外的字体绘制方案。

指南针和陀螺仪尚未确认对应硬件，已从菜单移除，并停用启动检测与后台采样。相关应用和 HAL 实现保留在源码中，确认硬件后再注册启用。

## 代码结构

```text
include/BoardConfig.h     板级引脚、屏幕尺寸、电池参数
src/hal/Screen.*          TFT 与 SPI 初始化
src/hal/Buttons.*         按键去抖、按键状态
src/hal/Battery.*         电池 ADC
src/hal/Clock.*           Wi-Fi 连通后异步 NTP 校时与时间格式化
src/hal/Buzzer.*          蜂鸣器
src/hal/Light.*           光照 ADC
src/hal/Thermistor.*      热敏电阻 ADC 与估算温度
src/hal/I2c.*             共享 I2C 总线与寄存器读写（10 ms 超时）
src/hal/Imu.*             MPU6050 检测、三轴采样和归零
src/hal/Magnetometer.*    HMC5883L 检测、方向与硬铁校准
src/hal/SensorMath.h      无硬件依赖的传感器换算
src/hal/Wifi.*            Wi-Fi 扫描、配置保存、开机连接与重试
src/hal/WifiSettings.h    可验证的 NVS 配置布局
src/hal/System.*          芯片与运行信息
src/services/MqttClient.* MQTT 后台任务与事件快照
src/ui/Keyboard.*         屏幕键盘与完成回调
src/ui/KeyboardState.h    独立可测试的键盘状态
src/ui/BackButton.h       短按/长按 B 状态，长按不重复触发
src/ui/Shell.*            应用注册、导航、状态栏、帧刷新
src/apps/App.h            应用接口
src/apps/*App.cpp         各硬件功能应用
src/main.cpp             启动和循环
```

菜单直接依赖 [arduino-oled-menu](https://github.com/lsongdev/arduino-oled-menu)，在 platformio.ini 固定到已检查的提交。库使用 Adafruit GFX，可在单色画布上绘制，不要求实际设备是 OLED。Shell 使用 160×112 的 `GFXcanvas1` 作为内容区域，在 TFT 的 y=16 位置映射为前景/背景颜色；状态栏使用独立的彩色画布，以深蓝灰背景区分内容区，右侧直接显示 Wi-Fi 与电池信息，主菜单四周留出 6 像素间距并使用淡蓝灰背景。这避免菜单动画滚入状态栏，无需修改菜单库。

新增应用：在 apps 下定义一个 `App`（title、enter、leave、input、longBack、update、draw），并加入 Shell.cpp 的 registry；菜单项由注册表自动生成。draw 坐标从内容区域的 (0,0) 开始。input 返回 true 表示事件已消费，可用于子页面处理短按 B；无 input 或未消费的 B 由 Shell 返回主菜单。longBack 返回 true 消费长按 B，否则直接退出；键盘的长按 B 直接退出应用。update 应避免长时间阻塞，leave 应释放或关闭应用使用的硬件；Wi-Fi 和 MQTT 连接跨页面保留。

SD 卡、其他 I2C 扩展、麦克风和功放尚未接入。参考资料的 SD MISO 与 TFT RESET 都标为 GPIO19，接入 SD 前需要验证实际共享机制；当前 SPI 不配置 MISO，SD CS 保持高电平。

## 验证

使用 `pio run` 检查依赖与 ESP32 固件编译。新增联网功能还需用实际 Wi-Fi 与 broker 验证连接、订阅、发布和掉线恢复。电池采样需校准。

本机检查：正常启动、MQTT 服务初始化和 NTP 校时均已确认。I2C 地址探测在 SDA=21 / SCL=15 上只发现 `0x40`，交换引脚后无响应；没有检测到 MPU6050 或 HMC5883L，陀螺仪和指南针应用暂未启用。这只表示当前总线上未取得响应，不据此断言板上没有芯片。电池 ADC 仍未确认，百分比不可用；光照量程与 NTC 电路参数仍需要实物校准。

需要重做总线诊断时，可用 `PLATFORMIO_BUILD_FLAGS='-DXIAOMIAO_I2C_DIAGNOSTICS' pio run -t upload --upload-port <port>` 构建；该选项只做地址探测、不写外设寄存器，结束后恢复配置的引脚顺序。普通固件不执行额外地址扫描。

刷新采用单个 SPI 地址窗口批量写入内容区变化的行，未变化的画面不重复传输；SPI 为 20 MHz。菜单动画关闭，按键去抖为 12 ms，按键事件立即触发刷新。


## 屏幕键盘

方向键选择，A 输入；底部 `abc/ABC/123` 切换字符页，`SP` 输入空格，`DEL` 删除，`OK` 确认，`BACK` 或 B 取消。提供完整可打印 ASCII 字符，输入上限由调用方指定（最多 128 字符）；Wi-Fi 密码最多 63 字符。所有输入字符直接显示，包括 Wi-Fi 和 MQTT 密码。

应用通过 `keyboard::open({title, initial, maxLength, complete})` 打开输入层。键盘不负责联网或保存数据，完成后调用 `complete(accepted, value)`；调用方应在回调内复制 value。状态逻辑独立于 Arduino 和显示驱动。

## MQTT

本版使用 ESP32 SDK 自带 ESP-MQTT，无需额外 MQTT 依赖。连接采用 MQTT 3.1.1 / TCP（默认端口 1883），当前页面不配置 TLS。

未连接时显示 Broker / Port / User / Pass 四个字段，左侧标签、右侧值，底部固定 Connect 按钮。默认 Broker 为 `broker.emqx.io`，主机字段填写域名或 IPv4，不含 `mqtt://`、端口或路径，用户名/密码可留空。先在 Wi-Fi setup 配置网络，再选择 Connect。连接中底部变为 Cancel，表单暂停编辑。

连接成功后自动切换到发送页面，顶部显示本次连接的服务器地址和端口；页面包含 Topic、Message 和底部 Send。长按 B 断开连接，短按 B 返回主菜单。连接后默认选中 Topic。Topic 不接受通配符，Message 支持空消息，Send 发送 QoS 1、非 retained 消息，状态行显示排队或 broker 确认。断开后返回连接表单；掉线重连过程中也显示连接状态，可 Cancel 停止后台重试。B 返回主菜单，连接可跨页面保持。

服务器和 Topic 配置在编辑确认或选择 Connect 时保存至 NVS，设备重启后加载但不自动连接 broker。Topic 默认 `test`，Message 默认 `hi`。升级时会把旧版本中的空白或 `xiaomiao/demo` 示例主题迁移为 `test`，其他自定义主题保留；Message 不持久化，每次启动默认为 `hi`。连接页与发送页不显示订阅或收件列表；服务层仍提供订阅、分片接收和状态快照接口。

FreeRTOS `mqtt-control` 任务处理连接/断开和订阅等命令，ESP-MQTT 任务处理网络与重连。UI 使用 4 条容量的命令队列及受临界区保护的状态快照，回调不操作显示。发布 outbox 限制约 8 KB，网络操作超时 3 秒，自动重连间隔 5 秒。退出 MQTT 页面保持连接，不阻塞菜单。

## 本机逻辑测试

```sh
c++ -std=c++11 -Wall -Wextra -Werror -fsanitize=address,undefined test/test_logic.cpp -o /tmp/xiaomiao-logic-tests
/tmp/xiaomiao-logic-tests
```

覆盖键盘切页、字符覆盖、删除、确认/取消、长度边界，MQTT topic 校验、空消息、分片拼接、截断和异常片段，Wi-Fi 配置的长度与终止符，B 键短按/长按/保持/释放/计时回绕，以及 NTC 换算、磁北方向和无效输入。CI 同时运行固件编译与这些检查。
