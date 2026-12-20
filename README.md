# MiaoShell

面向小屏按键式 ESP32 设备的轻量应用平台，起源于学而思小喵掌机的硬件演示固件。提供统一桌面、应用生命周期、文本输入与后台服务，支持小喵、FoloToy、Matrix:bit、M5StickC 和 M5Stack Core。

保留 PlatformIO / Arduino-ESP32 框架和现有 FreeRTOS。业务逻辑、屏幕驱动、Wi-Fi 和 MQTT 服务使用 C；菜单使用相邻的 tinymenu C 库，按键使用 tinybutton C 状态机。main.cpp 负责 Arduino 入口、启动顺序、主循环和串口桥接；原版 M5StickC 的显示和 AXP192 初始化通过独立 C++ HAL 调用官方库。结构与扩展约定见 [架构说明](docs/architecture.md)。ST7735 位图字体的 BSD 授权见 LICENSE.font。

## 网页刷机

打开 [MiaoShell 网页刷机](https://lsong.org/miaoshell/)。选对板型，用桌面 Chrome 或 Edge 连接 USB 串口。网页使用最新已发布的 Release，并校验下载、芯片和写入结果。

- **仅升级应用**（默认）：沿用当前分区和启动槽位，只接受已知兼容布局。
- **勾选「完整安装」**：适合新设备或需要重装时使用，写入该板型的应用、引导程序、分区表及启动数据。核对芯片、闪存容量以及安全启动／闪存加密状态后才会确认写入；默认不整片擦除，但旧固件和分区表会被覆盖。勾选「抹掉闪存后再安装」并再次确认，可永久清除旧固件、设置和文件。为保留设备身份分区，FoloToy 不提供整片抹掉。
- 烧录保护设备不支持网页完整安装。旧 Release 只含应用镜像，仍可升级，但不能用于完整安装。

Release 的 `.bin` 只有应用分区。尚未安装 MiaoShell、分区不匹配或启动槽位不是串口安装的默认值时，请按下文使用 PlatformIO。网站只打包指定网页文件和五个经过 Release 校验的固件，可用 `python3 scripts/prepare-pages.py _site` 本地复现。

## 菜单与按键

开机先显示启动画面和固件版本。主页参考 tinymenu 的 XiaoMiao demo：30×30 图标横向排列，方向键切换，A 进入。MQTT 和 Morse 分别使用消息分发节点和电键图标。Snake、2048 是独立应用；Settings 和 About 固定排在应用列表最后两项。主页和应用使用整个屏幕，不显示顶部状态栏或常驻按键提示；时间在 Clock 应用中查看。操作反馈在屏幕底部临时显示 3 秒。短按 B 返回；应用中长按 B 约 800 ms 回主页。文本编辑中短按 B 取消并丢弃修改，长按 B 退出应用回主页。MQTT 正在运行时，在 MQTT 页面长按 B 取消连接／断开会话；已连接时也可选择 `Disconnect`。

| 应用 | 功能 |
| --- | --- |
| Wi-Fi | 连接概览、手动扫描与连接、忘记配置、后台断线恢复 |
| Light | tinymenu 光照实时曲线，0–100% 相对亮度（未校准为 lux） |
| Temp | tinymenu 温度实时曲线，NTC 估算，保留一位小数 |
| Sound | 左右键按 100 Hz 调节 100–4000 Hz，A 试听 200 ms |
| Morse | 摩尔斯电码：A 键当电键练习并实时解码（左键删除、右键清空）；编辑消息并以 5–30 WPM 由蜂鸣器播放；A–Z、0–9 码表 |
| Snake | 贪吃蛇，方向键控制、A 暂停，离开时暂停并保留进度，最高分保存在 NVS |
| 2048 | 方向键滑动、结束后 A 重开，离开后保留棋盘，最高分保存在 NVS |
| Files | SDCard 分页文件管理，浏览文件夹与文件列表 |
| MQTT | 编辑连接参数、连接 MQTT 3.1.1、QoS 1 发布 |
| OBD | 连接 Wi-Fi ELM327 适配器，查看车辆实时数据及 Mode 01 PID 明细 |
| Kimi | Coding 配额、窗口限额、总配额、重置倒计时、用量进度及手动／30 秒自动刷新 |
| Codex | ChatGPT 登录账户的用量窗口、代码审查额度、重置倒计时、套餐和 Credits |
| Clock | UTC+8 数字时钟、秒数、日期与星期；联网后自动校时，断网后继续计时 |
| Timer | 1 秒–99 分 59 秒倒计时，开始／暂停／恢复／重置，后台继续计时，到时提示并鸣响 3 秒 |
| Stopwatch | 独立正计时，显示时／分／秒及百分之一秒，开始／暂停／继续／重置，退出后继续计时，最长 99:59:59.99 |
| Settings | 全局外观设置 |
| About（主页最后） | 固件版本、SDK、显示屏、芯片、内存、Flash、运行时间与电池状态 |

板子未提供电池检测手段，暂不显示电量。指南针和陀螺仪仍未加入菜单，C 版 MPU6050／HMC5883L 驱动保留在 src/hal/motion.*，供确认硬件后启用。

## 光照与温度曲线

Light 和 Temp 使用 tinymenu 原生 wave 页面，每 250 ms 采样一次。光照固定 0–100% 纵轴，温度以 0.1°C 精度保存并自动缩放纵轴。页面显示曲线、当前值与纵轴刻度，最多保留 320 个样本（约 80 秒，当前屏幕只显示其中一段）。A 冻结／恢复视窗。冻结时继续采样，可用左右键回看历史。缺测在曲线上留空。B 返回，重新进入时开始新的记录。

温度无效或超出 −40–125°C 时，用原生菜单显示传感器异常，不向曲线写入假零值；恢复后重新开始曲线，避免把缺测区间直接连起来。光照与 NTC 仍未经过实机标定。

上游库的实际接入问题、当前处理方式与优化建议记录在 [上游接入反馈](docs/upstream-feedback.md)。

## 外观

主页第一个图标为 `Wi-Fi`；外观选项可从主页的 `Settings` 直接进入。Wi-Fi 页面短按 B 返回主页。`About` 位于主页最后，固件与原 System 信息合并为可滚动列表。

进入 `Settings` 后，选项与 tinymenu XiaoMiao demo 的 Style 页面一致：

- `Brightness`（10–100%，10% 步进）：调节时即时预览，确认保存，返回恢复原亮度；保存在 NVS `appearance/brightness`。仅在支持的板卡显示：FoloToy 使用 GPIO21 背光 PWM（5 kHz、10 位，LEDC 定时器 1），M5StickC 使用 AXP192 LDO2 电压（2.5–3.2 V，约 8 档可见差别），Matrix:bit 使用 SSD1306 对比度（OLED 亮度变化较小）。小喵的背光没有接 GPIO，不显示此项。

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

设备取得 IP 后通过 NTP 校时，时区 UTC+8；同步前 Clock 显示同步状态，断网后继续计时。

## OBD 车辆数据

先在 Wi-Fi 应用联网。打开 OBD，默认服务器为开发用 ELM327 模拟器 `192.168.2.111:35000`。设置页与 MQTT 一样把服务器地址和端口显示在列表中。可选中 `Host`（窄屏 IPv4 显示为 `IP`）或 `Port` 修改，保存的值优先于默认值。选择 `Connect` 发起连接，连接进度显示在 `Cancel` 行；连接成功后进入读数列表。

连接后读取车辆的模式 01 PID 支持位图。一级列表显示已确认支持且可解码的指标。若车辆未返回完整位图，列表以已确认的分组为准。

后台任务轮询列表视口内的 PID。滚动时订阅跟随实际可见行，已经发出的查询可以完成。单值指标打开 tinymenu 波形页，显示当前值和最近 60 秒的记录，未采样的时间留空。含额外状态或传感器字段的指标打开解码详情。进入曲线或详情时只轮询当前指标。断线后自动重连，返回连接设置或退出应用时关闭连接。

解析器与指标表来自相邻的 `obd-display`（`2619197`），使用 ELM327 TCP 和无报头的 Mode 01 响应。多 ECU 取第一条完整匹配的响应，仅采集车辆数据。开发时可在 `../elm327-go` 运行 `go run ./cmd/elm327-sim -host 0.0.0.0 -port 35000`，并在 OBD 中填写电脑的局域网地址。

## Kimi 用量

由原独立项目 [buddy-usage](https://github.com/lsongdev/buddy-usage) 的 `4c77a86b5a4194fc54a60a5345bcb8081d426167` 移入，适配本项目的 C 应用生命周期、tinymenu 列表和后台网络任务。所有板卡均提供 `Kimi`，位于 Settings 前。

- `Coding`、`Window`、`Total` 显示已用比例，前两项同时显示距重置的时间。选择任一项进入明细，查看 Used / Remaining / Limit / Reset in 和进度条；绿／黄／红分别对应低于 50%、低于 80%、80% 及以上。尚无数据的配额显示 `--`，不作为零用量。
- `Refresh` 手动刷新；明细页 A 也可刷新。进入应用时查询一次，应用打开期间默认每 30 秒刷新，可用 `Auto refresh` 暂停；开关保留至本次运行结束。离开应用或进入 Token 编辑器后暂停自动查询，已经开始的请求继续完成，返回时读取其结果。复用 Wi-Fi 配置和系统 NTP，不更改全局时区。
- `Token` 使用现有文本编辑器，支持最多 2048 字节，输入不带 `Bearer ` 的访问令牌。菜单遮罩显示，编辑器按现有行为明文显示。保存到 NVS `kimi/token_c1`，保存失败保留原配置；保存空字符串清除令牌和缓存。修改 Token 后丢弃旧账户的在途结果。
- 也可复制 `include/KimiConfig.example.h` 为被 Git 忽略的 `include/KimiConfig.h`，设置 `KIMI_INITIAL_TOKEN` 后重新编译。已保存的 NVS 配置优先，包含用户主动保存的空 Token。该配置和 NVS 均未加密；配置头中的凭据会进入本机构建的固件，勿公开该固件。

查询沿用原 Kimi billing `GetUsages` POST 协议和 `FEATURE_CODING` scope，HTTPS 使用 SDK 根证书包校验，等待 NTP 后才能开始。最多一个后台请求，响应上限 12 KiB；Token 或账户凭据不会写入日志。认证失败在 Refresh 行提示更新 Token；网络或解析失败保留上次有效结果并以 `old` 标记。重置时间按 UTC／显式时区解析，避免受到 Shell 的 UTC+8 设置影响。缺失配额和字段异常不会伪造用量。

Kimi 不再依赖原项目。主机测试覆盖解析、菜单、刷新节流、时间回绕、分块响应、凭据保存及在途结果隔离；实际接口访问、TLS 内存峰值和设备显示仍需实机验证。

## Codex

`Codex` 位于 Kimi 后、Settings 前，同样使用原生列表、配额明细和后台任务。显示主／次用量窗口、套餐和 Credits；代码审查窗口有数据时才显示。窗口名称直接采用接口返回的周期（例如 `Limit 5h`、`Limit 7d`），不按套餐猜测限额。进入窗口可查看已用／剩余百分比、周期和重置倒计时，进度条沿用 Kimi 的颜色规则。没有窗口时显示 `--`，不将缺失额度视为未使用。

先使用 ChatGPT 登录 Codex，再运行：

```sh
python3 scripts/import_codex_auth.py
make flash ENV=matrixbit PORT=/dev/cu.usbserialXXXX
```

导入脚本默认读取 `~/.codex/auth.json`，只将 access token 和 account ID 写入被 Git 忽略的 `include/CodexConfig.h`，文件权限为 0600，不导入 refresh token，也不输出凭据；可用 `--auth` 指定其他登录文件。也可以复制 `include/CodexConfig.example.h` 手动配置，或通过 App 的 `Token`、`Account ID` 菜单编辑。两项作为同一个 blob 保存于 NVS `codex/form_c1`，优先于编译时配置。保存空 Token 停止查询；更新任一凭据清除旧账户缓存并丢弃在途结果。

刷新操作和 Kimi 一致：应用打开时每 30 秒自动刷新，可暂时关闭，也可选择 Refresh 或在明细页按 A 手动刷新。错误时保留上次数据并标记 `old`；401／403 提示更新凭据。本应用不续期令牌，过期后需要在电脑重新登录、重新导入并刷机，或在设备上替换 Token。编辑器明文显示，菜单遮罩 Token；NVS 和包含本机凭据的固件均未加密，请勿公开该固件。

查询沿用 `../ai-usage/codex-usage.py` 的 ChatGPT `/backend-api/wham/usage` 接口及账户请求头；已用实际响应验证结构。它属于 ChatGPT 客户端接口，本次查阅的官方文档未提供该接口的公开稳定性保证，字段变化可能需要适配。实现支持 `rate_limit`／`rate_limits` 对象、可空窗口和 Credits，并忽略用户邮箱等无关元数据。官方说明要求以[用量面板](https://learn.chatgpt.com/docs/pricing#where-can-i-see-my-current-usage-limits)查看当前限额和重置时间。

两应用仅共享 `apps/shared/usage_http.*` 的 HTTPS 传输和 `usage_view.*` 的倒计时显示；认证头、响应解析、配置和状态均归各自应用所有。

## SDCard 文件管理

使用 FAT32 格式的 SD 卡。开机尝试挂载 SD，失败不会格式化卡，也不会阻止进入主页。

主页打开 `Files`：上下选择，A 打开文件夹，B 返回上级，根目录 B 回主页；长按 B 回主页。每页最多缓存 8 个文件／文件夹，按文件系统顺序列出，用 `Previous page` / `Next page` 翻页。隐藏文件和 macOS `._` 资源文件不显示。普通文件（包括 `.nes`）只列出，点击提示 `File type unsupported`。重新插卡后回到根目录选择 `Reload SD` 重新挂载。About 显示实际可用 PSRAM 和已挂载 SD 的容量，串口也输出内存诊断。

NES 因内存限制暂时下线：主页入口和 Files 启动调用已移除，默认固件排除整个 `src/apps/nes/` 与 `lib/nofrendo/`。模拟器 App、核心、加载适配及测试源码保留，供后续优化；可用 `make test-nes` 单独验证这些保留代码，不会启用固件中的 NES 功能。核心来源、固定提交、许可证与本地修改见 [lib/nofrendo/README.md](lib/nofrendo/README.md)。

## 硬件

小喵目标使用 ESP32、ST7735 黑标屏，160×128 横屏，旋转值 3。各板卡接线分别位于 `src/boards/`，由 `src/boards/board.h` 选择并派生布局与输入策略。

| 资源 | 引脚 |
| --- | --- |
| 屏幕 SCK / MOSI / CS / DC | 18 / 23 / 5 / 4，使用软件复位 |
| 上 / 下 / 左 / 右 / A / B | 2 / 13 / 27 / 35 / 34 / 12 |
| 光照 / 热敏电阻 | 36 / 39 |
| I²C SDA / SCL | 21 / 15 |
| 蜂鸣器 | 14 |
| SD SCK / MOSI / MISO / CS | 18 / 23 / 19 / 22，与屏幕共享 SPI2 |

GPIO34 和 GPIO35 使用外部上拉。GPIO19 保持 MISO 输入，屏幕通过 ST7735 `SWRESET` 命令复位，不再驱动旧引脚表中的 RES。SPI 总线统一初始化，启动时先让 SD 进入 SPI 模式，再初始化屏幕；无卡也可使用 Shell。该接法参考[小喵社区驱动的共享总线说明](https://github.com/LNC0831/xiaomiao-esp32#关键设计)，实体板修订仍需实机确认。

NTC 参考参数是 10 kΩ 串联电阻、25°C 时 10 kΩ、Beta=3950，参数集中在 `src/boards/xiaomiao.h`。ADC 使用 ESP-IDF 校准接口；上述温度电路和光照算法仍需实机校准。

此前 I²C 探测在 SDA=21、SCL=15 发现 0x40，没有发现 MPU6050 或 HMC5883L。定义 `XIAOMIAO_I2C_DIAGNOSTICS` 可在启动时进行只读地址探测。

## 多硬件目标

支持以下五种硬件目标：

| PlatformIO 环境 | 硬件 | 显示与输入 |
| --- | --- | --- |
| `xiaomiao`（默认） | 小喵 ESP32 | ST7735 160×128，六键，原有外设 |
| `folotoy` | FoloToy AI Passport ESP32-C3，8 MB Flash | ST7789P3 240×320，GPIO0 ADC 三键 |
| `matrixbit` | YFROBOT Matrix:bit ESP32 | SSD1306 128×64，SDA23 / SCL22，A=GPIO0 / B=GPIO2 |
| `m5stick-c` | 原版 M5StickC，AXP192 | ST7735S 160×80，A=GPIO37 / B=GPIO39，电源键返回 |
| `m5stack-core` | 原版三实体键 M5Stack Core / Basic | ILI9341 / ILI9342C 320×240，A=GPIO39 / B=GPIO38 / C=GPIO37 |

Matrix:bit 的 SSD1306 地址为 `0x3c`，使用 400 kHz I²C。`m5stick-c` 不代表 Plus / Plus2。

Folotoy 使用 120×160 逻辑界面，每个像素完整复制为 2×2 像素，铺满 240×320 全屏，不预留上下黑边。整数放大方式与 tinymenu demo 一致，避免非整数缩放造成笔画粗细不均；RGB565 输出使用两行缓冲。通知文字内缩以适应圆角，键盘与数字字号按宽度适配，Snake 使用较小方格，2048 将分数改为顶部横排。MOSI9 / SCLK8 / CS1 / DC20 / 背光21，SPI mode 0、40 MHz、RGB 顺序；初始化会解除原固件深睡留下的 GPIO hold。面板时序和 ADC 阈值来自 tinymenu Folotoy 示例及其 FoloToy MIT 来源，授权见 [LICENSES/FoloToy-MIT.txt](LICENSES/FoloToy-MIT.txt)。

M5Stack Core 使用 160×120 逻辑界面，以整数 2 倍铺满 320×240 横屏，RGB565 帧缓冲占 37.5 KiB。左侧 A 短按上一项、长按对应左；右侧 C 短按下一项、长按对应右；中间 B 短按确认、长按返回、继续按住回主页。屏幕通过 GPIO33 的硬件上拉识别 TN / IPS 修订并选择 ILI9341 / ILI9342C 初始化，方向与官方 rotation 1 相同，按键位于屏幕下方。SPI SCLK18 / MOSI23 / MISO19，屏幕 CS14 / DC27 / RESET33，背光 GPIO32，SD CS4；屏幕与 SD 复用本项目的 SPI2 驱动。扬声器 GPIO25 复用音调和倒计时提醒，背光与音调使用不同 LEDC timer/channel。保留 Sound、Morse、Files、Snake 和 2048；2048 方格、Snake 底边和 Morse 页脚／码表已适配较短的逻辑高度。Morse 练习时按住中间 B 发报，短按 A/C 返回菜单；发报超过 450 ms 不会被普通返回事件截断，继续按住至长返回仍可回主页。引脚、屏幕检测和初始化来源于 [M5Stack 官方 Basic 文档](https://docs.m5stack.com/en/core/Basic)及 [M5Stack 0.4.6](https://github.com/m5stack/M5Stack/tree/0.4.6/src/utility)，授权见 [LICENSE.M5Stack](LICENSE.M5Stack)。此目标对应 Core / Basic，不适用于触摸屏 Core2 或 CoreS3；电池读数和软件电源管理未接入。

三键设备：短按上／下移动，按住约 400 ms 对应左／右并连发；短按 OK 确认，按住约 450 ms 返回，继续按住至约 1.25 秒触发回主页／应用的长返回操作。Folotoy ADC 分界为 150 / 447 / 1900 mV，须实机确认。左侧电源键由硬件电源电路处理（按住约 0.5 秒开机、约 2 秒关机），不接 MCU，固件读不到短按。

双键设备：Matrix:bit A、M5StickC B 短按下一项，长按上一项并连发；另一键短按确认、长按返回，继续按住触发长返回。

文本输入（双键、三键相同）：上一项／下一项在当前页字符间逐个移动并循环，按住连发；确认输入字符；返回进入底部操作并选中 OK。小喵用方向键在网格中选键。串口 115200 接受 `u/d/l/r/e/b`（上下左右确认返回），`h` 触发长返回，所有目标均可用。

小屏目标使用原生分辨率，无顶部状态栏，提供时钟和计时布局（键盘由 tinymenu 按屏幕高度只显示选中行附近）；双键倒计时使用上下调整秒数的弹窗。共同应用为 Wi-Fi、MQTT、OBD、Kimi、Codex、Clock、Timer、Stopwatch、Settings 和 About。小屏暂不显示依赖四方向和大画面的 Snake／2048；Folotoy 和 M5Stack Core 保留这两个应用。小喵以外的板卡未接入光照与 NTC；Folotoy、Matrix:bit 和 M5StickC 也未接入音调及 SD，因此隐藏对应应用并停用这些引脚，倒计时完成保留视觉提示。M5StickC 的 IMU、音频和电池读数未接入。

```sh
make build ENV=folotoy
make build ENV=m5stack-core
make flash ENV=matrixbit PORT=/dev/cu.usbserialXXXX
make build-all
make test test-boards
```

也可运行 `pio run -e <环境>`。CI 构建五个环境并发布分别命名的固件。Folotoy 使用独立的 `src/boards/partitions_folotoy.csv`，保留 `0x356000` 的 `cardid` 区域，应用最大 3 MB；上传会替换原固件。其他目标沿用 4 MB 的 `src/boards/partitions.csv`。M5Stack Core 也按 4 MB 配置，兼容早期 4 MB 和后期 16 MB 的 Basic，暂不使用额外 Flash。编译和主机渲染验证不替代实机验收：需确认屏幕方向、颜色、I²C、ADC 电压、电源唤醒与联网后的内存余量。

## 构建与烧录

安装 PlatformIO Core，并确保三个仓库并列放置：

```text
Projects/
  miaoshell/
  tinymenu/
  tinybutton/
```

PlatformIO 通过 `symlink://../tinymenu` 和 `symlink://../tinybutton` 直接构建本地源码。CI 检出已验证的 tinymenu `eff1232` 和 tinybutton `e733115`。

主页使用与 demo 相同的图标磁贴布局；Wi-Fi、MQTT、Morse 和 Files 文件浏览使用原生列表。启用默认动画、选择高亮、长文字滚动和 LCD 配色，按真实帧间隔推进动画。1 位帧缓冲在 UI 层展开为 RGB565，再与专用彩色画面及临时通知合成，屏幕驱动仍仅发送变化行。文本编辑使用 tinymenu 的键盘弹窗（`tm_text_input_popup`）：标题、输入行和底部操作行固定，中间最多 10 列的字符网格按屏幕高度显示若干行并随选中滚动。双键设备上下项在当前页的字符间逐个移动，方向键设备在网格中移动，A 输入；B 进入操作行（停在 OK），双键在操作行越过两端回到选字，在操作行再按 B 取消（有未保存修改时需再按一次）；长按 B 返回主页。小写、大写字母页各带数字，符号单独一页，底行 Aa、#+ 切换页面并继续输入，另有 Space、Del、OK；只在末尾追加和删除，明文显示末尾内容和字符计数。

按键由 tinybutton 以 15 ms 消抖，方向键和 A 在按下时响应，B 在短按释放或长按 800 ms 时响应；方向键按住 400 ms 后每 110 ms 连续移动，与 demo 一致。B 按住期间屏蔽其他按键。

也可以使用 `make flash` 构建并烧录，串口由 PlatformIO 自动检测。指定串口时运行 `make flash PORT=/dev/cu.usbmodemXXXX`。

```sh
pio run -e xiaomiao
pio device list
pio run -e xiaomiao -t upload --upload-port /dev/cu.usbmodemXXXX
pio device monitor -b 115200 --port /dev/cu.usbmodemXXXX
```

将端口替换为实际设备端口。工程保留 espressif32@6.12.0 与 framework=arduino，Flash 按 4 MB 配置。直接使用原来的 PlatformIO 构建和上传命令。C 模块调用 Arduino-ESP32 自带的 ESP32 SDK 接口，不需要安装或切换到 ESP-IDF 框架。

src/boards/partitions.csv 显式保留此前 Arduino 默认的 NVS、OTA 和数据分区布局；NVS 位于 0x9000，大小为 0x5000。如果设备原先使用自定义分区，请先核对布局。

## 结构与检查

```text
src/
├── main.cpp                入口、启动顺序与主循环
├── version.h               固件名称与版本
├── boards/                 板卡配置与 Flash 分区表
├── hal/                    按键、ADC、蜂鸣器、总线、SD 与运动传感器
│   └── display/            绘图、字体、像素展开与各面板驱动
├── services/               Wi-Fi、MQTT 等系统服务
├── ui/                     Shell、主页、导航、输入、主题和控件
└── apps/
    ├── app.h               应用生命周期契约
    ├── catalog.def         主页顺序、图标与板卡能力裁剪（唯一清单）
    ├── registry.*          从清单生成应用声明和注册表
    ├── shared/             多个应用实际复用的曲线与游戏反馈
    └── <app_name>/
        ├── app.c           应用入口与页面
        └── ...             本应用的规则、状态机、私有头文件与资源

include/                    本地 Wi-Fi 配置示例与可选私有配置
lib/nofrendo/               第三方 NES 核心，默认固件不构建
test/test_*.c               主机回归场景
test/host/                  SDK 替身和共享 UI 测试夹具
scripts/                    构建版本、编译选项与图标生成
docs/                       架构、调查记录和上游反馈
```

主机回归使用系统 cJSON（固件直接使用 ESP-IDF 自带版本）：macOS 执行 `brew install cjson`；Debian / Ubuntu 执行 `sudo apt-get install libcjson-dev`。其他安装路径可通过 `CJSON_CFLAGS`、`CJSON_LIBS` 指定。

```sh
make check
pio run -e xiaomiao
```

GitHub Actions 构建四个固件目标并执行 `make check`（普通测试、三种新增板卡 UI／输入测试与保留的 NES 测试）。测试覆盖凭据边界、扫描／连接互斥、切网与暂停、认证失败预算、重连退避、DHCP 和扫描超时、驱动恢复、计时回绕、按键消抖、短／长按和传感器换算，另有 100,000 次事件交错检查。UI 主机测试运行真实 shell、tinymenu 和显示合成器，检查导航、连续编辑、取消、明文密码输入、动态列表、外观选项与配置恢复，并在 `.pio/host/` 生成 PPM 预览。导航回归另覆盖暂停／恢复顺序、重复打开、栈满、编辑器归属、同批输入隔离和显示初始化重试。

CI 发布标签包含 UTC 日期和提交短哈希，支持同日多次提交以及同一提交重跑；五种固件资产名均包含板卡名。

主机测试无法验证射频、电源或实际路由器兼容性。烧录后需检查：手动重扫、错误密码后重新输入、热点断电后恢复、DHCP 不响应、MQTT 发布确认及长时间运行中的内存余量；同时确认屏幕方向和颜色。
