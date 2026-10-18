# XiaoMiao Shell

学而思小喵掌机固件，保留 PlatformIO / Arduino-ESP32 框架。业务逻辑、屏幕驱动、Wi-Fi 和 MQTT 服务使用 C；菜单使用相邻的 tinymenu C 库，文本输入使用项目自带矩阵键盘，按键使用 tinybutton C 状态机；main.cpp 仅把 Arduino 的 setup() / loop() 转交给 firmware.c 的 firmware_init() / firmware_loop()。已移除 Adafruit C++ 和 OledMenu 依赖。ST7735 的位图字体保留 Adafruit GFX 的 BSD 授权，见 LICENSE.font。

## 菜单与按键

开机先显示启动画面和固件版本。主页参考 tinymenu 的 XiaoMiao demo：30×30 图标横向排列，方向键切换，A 进入。MQTT、Morse 和 NES 分别使用消息分发节点、电键和手柄图标。Snake、2048、NES 是独立应用；Settings 和 About 固定排在应用列表最后两项。界面只有顶部状态栏和内容区，不显示按键提示；状态栏居中显示时间，NTP 校时前不显示。操作反馈在屏幕底部临时显示 3 秒。短按 B 返回；应用中长按 B 约 800 ms 回主页。文本编辑中短按 B 取消；有未保存修改时，再按一次 B 丢弃，长按 B 退出应用。MQTT 正在运行时，在 MQTT 页面长按 B 取消连接／断开会话；已连接时也可选择 `Disconnect`。

| 应用 | 功能 |
| --- | --- |
| Wi-Fi | 连接概览、手动扫描与连接、忘记配置、后台断线恢复 |
| Light | tinymenu 光照实时曲线，0–100% 相对亮度（未校准为 lux） |
| Temp | tinymenu 温度实时曲线，NTC 估算，保留一位小数 |
| Sound | 左右键按 100 Hz 调节 100–4000 Hz，A 试听 200 ms |
| Morse | 摩尔斯电码：A 键当电键练习并实时解码（左键删除、右键清空）；编辑消息并以 5–30 WPM 由蜂鸣器播放；A–Z、0–9 码表 |
| Snake | 贪吃蛇，方向键控制、A 暂停，离开时暂停并保留进度，最高分保存在 NVS |
| 2048 | 方向键滑动、结束后 A 重开，离开后保留棋盘，最高分保存在 NVS |
| NES | 独立模拟器入口，复用 Files 的 SD 卡列表选择 ROM，沿用原 Games 手柄图标 |
| Files | SDCard 分页文件管理，浏览文件夹并选择 `.nes` 启动独立 NES 模拟器 App |
| MQTT | 编辑连接参数、连接 MQTT 3.1.1、QoS 1 发布 |
| Clock | UTC+8 数字时钟、秒数、日期与星期；联网后自动校时，断网后继续计时 |
| Timer | 1 秒–99 分 59 秒倒计时，开始／暂停／恢复／重置，后台继续计时，到时提示并鸣响 3 秒 |
| Stopwatch | 独立正计时，显示时／分／秒及百分之一秒，开始／暂停／继续／重置，退出后继续计时，最长 99:59:59.99 |
| Settings | 全局外观设置 |
| About（主页最后） | 固件版本、SDK、显示屏、芯片、内存、Flash、运行时间与电池状态 |

板子未提供电池检测手段，状态栏不显示电池图标或电量。指南针和陀螺仪仍未加入菜单，C 版 MPU6050／HMC5883L 驱动保留在 src/hal/motion.*，供确认硬件后启用。

## 光照与温度曲线

Light 和 Temp 使用 tinymenu 原生 wave 页面，每 250 ms 采样一次。光照固定 0–100% 纵轴，温度以 0.1°C 精度保存并自动缩放纵轴。页面显示曲线、当前值与纵轴刻度，最多保留 320 个样本（约 80 秒，当前屏幕只显示其中一段）。A 暂停／恢复，暂停时左右键回看历史，B 返回。重新进入页面开始新的采样记录。

温度无效或超出 −40–125°C 时，用原生菜单显示传感器异常，不向曲线写入假零值；恢复后重新开始曲线，避免把缺测区间直接连起来。光照与 NTC 仍未经过实机标定。

上游库的实际接入问题、当前处理方式与优化建议记录在 [上游接入反馈](docs/upstream-feedback.md)。

## 外观

主页第一个图标为 `Wi-Fi`；外观选项可从主页的 `Settings` 直接进入。Wi-Fi 页面短按 B 返回主页。`About` 位于主页最后，固件与原 System 信息合并为可滚动列表。

进入 `Settings` 后，选项与 tinymenu XiaoMiao demo 的 Style 页面一致：

- `Animate`、`Pages`（Fade / Slide / Cascade）、`Highlight`（Fill / Frame / Corners）。
- `Home as`（Tile / Grid / List，List 为图标列表）。开关行固定使用 Switch 样式，确认选框使用 Checkbox。
- `Rounded`、`Full row`、`Wrap around`（同时控制主页、应用列表和选择弹窗）。
- `Popup dim`（五档遮罩）、`Motion ms`（0–500 ms，25 ms 步进）。
- `Classic look` 与 `Default look` 两套预设；保留当前主页布局。

外观即时生效并写入独立的 NVS `appearance/style` 配置。返回主页会保留当前选中的应用，新打开的应用列表和文本编辑器也使用相同外观。保存失败时提示 `Appearance not saved`，本次运行的修改仍然有效。旧版或无效配置回退到默认外观。页面文字沿用现有 ASCII 字体。

## Wi-Fi

Wi-Fi 页面全部由同一个 tinymenu 列表渲染（包含忘记网络的确认页）。顶部用网络名和标记合并显示连接概况；已连接且有 IP 时才显示地址行，离线时改为断开或失败原因。没有网络信息时仅显示 `Not connected`，没有保存网络时隐藏 `Forget`。省去 Status / IP / Wi-Fi 等重复标签和空值占位。连接请求、密码校验、扫描失败、队列繁忙和忘记网络的提示均显示在对应菜单行，不使用浮动提示条；后台连接状态更新后替换临时连接提示。

点击 `Scan` 才请求一次异步扫描，扫描完成后原地显示热点与 RSSI（dBm），当前连接的网络不会在结果中重复出现。连接／获取 IP 期间扫描排队，不打断连接；扫描期间直接将菜单行改为 `Scanning...` 或 `Scan queued...`。重复点击不增加请求。开放网络点击即连接，加密网络通过密码编辑器连接；`*` 表示加密，`N/A` 表示不支持的认证方式。

结果和信号强度保留到下次手动点击 `Scan again`，进入页面、连接变化或重绘不会自动扫描或重排缓存。连接状态改变、IP 行或 Forget 行隐藏时，光标保持在原操作／热点上；被隐藏的行回退到 Scan。扫描失败保留上次结果，没有结果时在 Scan 行显示 `No networks`。

点击 `Forget` 打开菜单确认页，选择 `Forget` 删除配置并断开，`Cancel` 或 B 返回。自动重连由后台服务管理；忘记网络同时禁用编译时初始配置自动回填。

SSID 支持 1–32 字节；密码为空或 8–63 字节。支持开放网络和 WPA/WPA2/WPA3 Personal，企业认证、WEP 和 64 位十六进制 PSK 未提供输入支持。键盘目前仅支持 ASCII；扫描可以列出 UTF-8 SSID，但屏幕字体无法完整显示中文。

Wi-Fi 由一个 FreeRTOS 任务独占管理，UI 只提交命令并读取加锁快照，ESP 事件回调只投递事件。连接、DHCP 和扫描分别有 15 秒、15 秒、12 秒超时；扫描中切换网络会等待扫描结束，扫描卡住或断开事件缺失时重启驱动。重启前的事件不会推进新连接状态。

拿到 IP 后才标记联网；普通断线按 1、2、4、8、16、30 秒退避重试，附加最多 500 ms 抖动，最终间隔不超过 30 秒。连续三次认证失败停止自动重试，用户可重新选择热点并输入密码重试。页面区分热点缺失、认证失败、连接超时和 DHCP 超时；串口记录断线 reason，不输出密码。

新配置在成功取得 IP 后才写入 NVS；失败尝试不会覆盖旧配置。仍可读取旧 Arduino 固件的 `wifi/network` blob 和早期 `ssid`／`password` 字符串。沿用 Arduino 框架的 NVS 初始化流程，业务代码不执行额外的擦除操作。为优先保证连接延迟和可靠性，当前关闭 Wi-Fi modem sleep，会增加耗电。

也可以复制 include/WifiConfig.example.h 为 include/WifiConfig.h，填写编译时初始凭据。该文件被 Git 忽略。初始配置只在没有有效保存配置且未执行“忘记网络”时启用。

## MQTT 与时间

先连接 Wi-Fi，再打开 MQTT。默认 broker.emqx.io:1883，Topic 为 test，Message 为 hi。服务器、端口、用户名、密码、Topic 和 Message 通过单个配置 blob 保存，兼容读取旧表单字段；写入失败会在页面提示。

连接与断开在独立任务执行，使用 Arduino-ESP32 自带 SDK 的 C MQTT 客户端处理协议、keepalive 和断线恢复。发布采用 QoS 1，Publish 菜单行在等待 PUBACK 时显示 `Waiting for ACK`，确认后显示 `ACK received`；命令队列和 outbox 有容量上限。Topic 不支持通配符。本页面使用 TCP，没有 TLS。Wi-Fi 与 MQTT 编辑器均明文显示输入内容。MQTT 内容区全部使用菜单渲染：连接进度和错误显示在 Connect / Cancel 行，已连接时以 broker 地址和 `+` 标记显示会话，发布状态显示在 Publish 行，不再单独绘制顶部状态区和分割线。

设备取得 IP 后通过 NTP 校时，时区 UTC+8；同步前状态栏不显示时间，断网后继续计时。

## SDCard 文件管理与 NES

使用 FAT32 格式的 SD 卡，把未压缩 `.nes` 文件放在根目录或任意子目录，例如 `roms/nes/game.nes`。开机尝试挂载 SD，失败不会格式化卡，也不会阻止进入主页。

主页的 `NES` 入口复用 `Files` 的同一套文件列表选择 ROM。上下选择、A 打开文件夹或 NES ROM，B 返回上级，根目录 B 回主页；长按 B 回主页。每页最多缓存 8 个文件／文件夹，按文件系统顺序列出，用 `Previous page` / `Next page` 翻页。隐藏文件和 macOS `._` 资源文件不显示，其他文件可列出但暂不支持打开。重新插卡后回到根目录选择 `Reload SD` 重新挂载；不要在游戏运行中拔卡。

选择 `.nes` 后进入独立 NES App，暂停菜单的 `Exit` 返回主页。方向键与 A/B 支持持续按住、组合操作；游戏中长按 A+B 约 800 ms 打开暂停菜单：`Resume` 继续，`Start` / `Select` 发送对应按键后继续。暂停菜单短按 B 继续，长按 B 回主页。菜单原有的 B 独占／长按行为只用于非游戏画面。

首版使用 Nofrendo 核心，支持传统 iNES 格式及 mapper 0/1/2/3/4/7，文件总大小上限 2 MiB；容量仍受可用内存限制。拒绝 NES 2.0、FDS、NSF、ZIP、额外 PRG RAM、长度错误及脏头部。ROM 和缩小后的 136×128 索引画面优先分配到已探测的 PSRAM，没有 PSRAM 时尝试内部内存并预留核心工作空间。PPU 逐行输出，只额外使用一行 272 字节缓冲区，分配失败会显示错误并允许返回。

游戏使用完整 160×128 屏幕，NES 画面保比例缩放为 136×128，左右留黑边；按 NTSC/PAL 的 60/50 Hz 时序调度，每两帧输出一次画面，实际运行速度需要实机测量。加载 NES 前暂时停止 Wi-Fi 无线驱动，释放收发缓冲区；退出或加载失败后恢复原先的 Wi-Fi 启用状态，MQTT 会随网络恢复重连。计时服务继续运行。当前静音，尚无电池存档或即时存档持久化；退出游戏后重新加载会从头开始。About 增加实际可用 PSRAM 容量和已挂载 SD 容量，串口也输出内存诊断。

核心来源、固定提交、许可证与本地修改见 [lib/nofrendo/README.md](lib/nofrendo/README.md)。主机测试使用自建 ROM 验证加载、CPU/PPU、输入、分配失败恢复、各 mapper 初始化和 App 导航，不包含商业游戏 ROM。当前尚未烧录验证 SD/LCD 共用线路、实际帧率和具体游戏兼容性。

## 硬件

ESP32，ST7735 黑标屏，160×128 横屏，旋转值 3。更换板卡需检查 include/BoardConfig.h。

| 资源 | 引脚 |
| --- | --- |
| 屏幕 SCK / MOSI / CS / DC | 18 / 23 / 5 / 4，使用软件复位 |
| 上 / 下 / 左 / 右 / A / B | 2 / 13 / 27 / 35 / 34 / 12 |
| 光照 / 热敏电阻 | 36 / 39 |
| I²C SDA / SCL | 21 / 15 |
| 蜂鸣器 | 14 |
| SD SCK / MOSI / MISO / CS | 18 / 23 / 19 / 22，与屏幕共享 SPI2 |

GPIO34 和 GPIO35 使用外部上拉。GPIO19 保持 MISO 输入，屏幕通过 ST7735 `SWRESET` 命令复位，不再驱动旧引脚表中的 RES。SPI 总线统一初始化，启动时先让 SD 进入 SPI 模式，再初始化屏幕；无卡也可使用 Shell。该接法参考[小喵社区驱动的共享总线说明](https://github.com/LNC0831/xiaomiao-esp32#关键设计)，实体板修订仍需实机确认。

NTC 参考参数是 10 kΩ 串联电阻、25°C 时 10 kΩ、Beta=3950，参数集中在 BoardConfig.h。ADC 使用 ESP-IDF 校准接口；上述温度电路和光照算法仍需实机校准。

此前 I²C 探测在 SDA=21、SCL=15 发现 0x40，没有发现 MPU6050 或 HMC5883L。定义 `XIAOMIAO_I2C_DIAGNOSTICS` 可在启动时进行只读地址探测。

## 构建与烧录

安装 PlatformIO Core，并确保三个仓库并列放置：

```text
Projects/
  xiaomiao-shell/
  tinymenu/
  tinybutton/
```

PlatformIO 通过 `symlink://../tinymenu` 和 `symlink://../tinybutton` 直接构建本地源码。当前验证版本为 tinymenu `076a0ba`、tinybutton `e733115`。CI 检出这两个固定版本的相邻仓库。

主页使用与 demo 相同的图标磁贴布局；Wi-Fi、MQTT、Morse 和 NES 文件浏览使用原生列表。启用默认动画、选择高亮、长文字滚动和 LCD 配色，按真实帧间隔推进动画。1 位帧缓冲在 UI 层展开为 RGB565，再与状态栏和专用彩色画面合成，屏幕驱动仍仅发送变化行。文本编辑复用原有独立 C 键盘状态机：4×10 字符矩阵，方向键循环移动，A 选择，B 取消编辑，长按 B 返回主页。底行提供 abc（大小写切换）、123（符号切换）、Space、Del、OK；支持所有可打印 ASCII 字符，明文显示末尾内容、光标和字符计数。

按键由 tinybutton 以 15 ms 消抖，方向键和 A 在按下时响应，B 在短按释放或长按 800 ms 时响应；方向键按住 400 ms 后每 110 ms 连续移动，与 demo 一致。B 按住期间屏蔽其他按键。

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
src/hal/spi_bus.*           LCD/SD 共用 SPI2 总线初始化
src/hal/sdcard.*            SDSPI + FATFS 挂载与重试
src/hal/display.*           帧缓冲、绘图与位图文字、变化行刷新
src/hal/hardware.*          GPIO 按键、ADC、蜂鸣器、NTP
src/hal/motion.*             可选 I²C、MPU6050、HMC5883L 驱动
src/services/wifi_policy.*  可在主机测试的纯 C 连接策略
src/services/wifi_manager.* ESP32 C 事件、驱动、NVS 与状态快照
src/services/mqtt_service.* MQTT 后台命令、协议客户端与配置
src/ui/input.*              tinybutton 事件到应用按键的映射
src/ui/shell.*              主页、导航、文本编辑器、提示消息
src/ui/app.h                应用接口（enter/tick/input/draw 等钩子）
src/ui/theme.h              配色与布局常量
src/ui/appearance.*         全局外观、主页布局和 NVS 保存
src/ui/widgets.*            tinymenu 列表／帧缓冲适配、状态栏和通用控件
src/ui/apps/*.c             各应用页面
src/services/morse.*        摩尔斯编码、电键解码和播放时序（纯 C，可主机测试）
src/games/*                 贪吃蛇与 2048 规则（纯 C，可主机测试）
src/services/file_browser.* 有界目录分页与路径处理（可主机测试）
src/emulators/*             NES 文件校验、内存加载与核心适配
lib/nofrendo/               固定版本的 NES 核心与六个 mapper
scripts/version.py          用 git describe 生成 FIRMWARE_VERSION
```

```sh
make test
pio run -e xiaomiao
```

GitHub Actions 执行固件构建和上述检查。测试覆盖凭据边界、扫描／连接互斥、切网与暂停、认证失败预算、重连退避、DHCP 和扫描超时、驱动恢复、计时回绕、按键消抖、短／长按和传感器换算，另有 100,000 次事件交错检查。UI 主机测试运行真实 shell、tinymenu 和显示合成器，检查导航、连续编辑、取消、明文密码输入、动态列表、外观选项与配置恢复，并在 `.pio/host/` 生成主页和密码输入 PPM 预览。

主机测试无法验证射频、电源或实际路由器兼容性。烧录后需检查：手动重扫、错误密码后重新输入、热点断电后恢复、DHCP 不响应、MQTT 发布确认及长时间运行中的内存余量；同时确认屏幕方向和颜色。
