# SD 卡 ROM 与 NES / GBA 模拟器接入调查

调查日期：2026-10-18；本地代码基线：`5d5aa40`。本次仅拉取、阅读、构建与调查，未修改固件逻辑，未烧录或验证实体硬件。

后续实现说明：本文保留调查时的基线结论。现已按用户确认的「Files 文件管理 → 独立 NES App」实现 SD 与 NES 首版；GPIO19 参考社区驱动改为 MISO 输入，使用 LCD 软件复位；2026-10-18 分析更正：当前构建未定义 `BOARD_HAS_PSRAM`，Arduino 不会初始化 PSRAM，尚未据此确认硬件容量；详见 [内存分析](memory-analysis.md)。实际功能、限制与操作以 README 的「SDCard 文件管理与 NES」为准，实体硬件仍未验证。

## 建议结论

先做「SD 卡 + NES 小 ROM」，保留当前 PlatformIO / Arduino 框架和 C 业务层。NES 优先评估 Nofrendo 的 ESP32 移植，抽取核心并编写本项目的平台适配，不整体移植其他掌机固件。能否支持较大 ROM、复杂 mapper 和稳定帧率，要由实际可用内存与实机测试决定。

GBA 不列入当前板卡的首期交付。现有配置是经典 ESP32，未声明启用 PSRAM，但这不能证明实体硬件没有 PSRAM。若 GBA 是硬性需求，建议另立硬件评估，以 ESP32-P4 + PSRAM 的现有移植为候选；不把「能打开 .gba 文件」视为「能运行游戏」。

## 本地已确认事实

| 项目 | 代码证据与影响 |
| --- | --- |
| 芯片配置 | `platformio.ini`：`esp32dev`、Arduino、espressif32@6.12.0，4 MB Flash 配置；真实模块型号、PSRAM 和物理容量尚待确认 |
| 屏幕 | `include/BoardConfig.h`：ST7735，160×128；`src/hal/st7735.c`：SPI2、20 MHz |
| SD 总线 | SCK=18、MOSI=23、SD_CS=22；当前 `miso_io_num=-1`，GPIO19 用作 TFT_RESET。SD 的真实 DO/MISO 接线不能从代码推断 |
| 总线所有权 | `st7735_init()` 自行初始化 SPI bus，需抽到公共 HAL，避免 SD 再次初始化同一 host |
| 显示内存 | `src/hal/display.c` 动态分配两个 160×128×2 缓冲，共 81,920 字节；其中一份要求 DMA 内存 |
| 输入限制 | `src/ui/input.c` 按住 B 时抑制其他键的事件；`shell.c` 长按 B 返回主页，不适合模拟器持续按住 B 和组合操作 |
| 缺少按键 | 只有方向 + A/B；NES 缺 Start/Select，GBA 还缺 L/R |
| 音频 | `src/hal/hardware.c` 用 LEDC 生成单频方波；没有 PCM 输出链路，不能直接播放模拟器混音 |
| 主循环 | `shell_tick()` 负责菜单绘制、按键、后台计时与网络快照；需增加游戏运行模式，协调绘制与时钟 |
| 构建结果 | `pio run -e xiaomiao` 通过：静态 RAM 74,840 B；Flash 963,713 / 1,310,720 B，应用分区余 347,007 B，约 339 KiB |

静态 RAM 报告不含上述动态显示缓冲、网络运行时分配、模拟器堆和任务栈。第一阶段必须记录内部 heap、最大连续可分配块、DMA heap、PSRAM 容量和峰值余量，不能仅按总空闲内存判断。

## 上游选型依据

- [Espressif esp32-nesemu](https://github.com/espressif/esp32-nesemu)：经典 ESP32 上的 Nofrendo 概念验证，作者说明可接近全速但有丢帧、没有声音。它使用旧 IDF、ILI9341 和 Flash 内 ROM，适合作为可行性与适配参考，不能直接套用到本项目或承诺相同速度。
- [Retro-Go](https://github.com/ducalex/retro-go)：支持 NES、GB/GBC 等，未列出 GBA；可参考优化和存档实现。但[移植指南](https://github.com/ducalex/retro-go/blob/master/PORTING.md)明确要求 PSRAM，因此不建议把整套固件作为当前默认无 PSRAM 配置的依赖。
- [arduino-nofrendo](https://github.com/moononournation/arduino-nofrendo)：可作为 Arduino 适配候选；其 [nes_rom.c](https://github.com/moononournation/arduino-nofrendo/blob/master/src/nes/nes_rom.c)包含 ROM 分配、文件读取及电池 SRAM 保存路径，需要在选定版本后逐项审计内存、错误回收和可重复退出重进。
- [gpSP ESP32](https://github.com/midworld/gpsp-esp32)：面向 ESP32-P4 的 RV32 JIT。上游报告的约 60 FPS 来自 P4 400 MHz + 32 MiB PSRAM 环境；Xtensa 经典 ESP32 无法直接使用其 RV32 JIT。当前项目要求 IDF 6.1，迁移代价远超增加一个组件。
- [esp-mgba](https://github.com/SmartArduino/esp-mgba)：另一条 GBA 路线，但明确面向 ESP32-S31、Octal PSRAM、RGB LCD 和 IDF >=6.1，不能当作当前板卡的直接可用库。

GBA 内存压力也明显更大：[mGBA 内存定义](https://github.com/mgba-emu/mgba/blob/master/include/mgba/internal/gba/memory.h)中 EWRAM=256 KiB、IWRAM=32 KiB、VRAM=96 KiB，仅这三项就有 384 KiB，尚未包含 ROM 缓存、模拟器状态、显示输出和系统。按当前无外部 RAM 配置，不适合采用常规完整内存映射实现；这是工程评估，不是对所有极端优化方案的不可行性证明。

选定核心时应固定 commit，保留许可和来源，并逐文件确认许可证。不同 Nofrendo 分支的说明存在 GPL / Library GPL 差异，不按项目名称推定统一许可证。

## 接入设计

建议目录与责任：

```text
src/hal/spi_bus.*            统一初始化共享 SPI 与 CS 状态
src/hal/sdcard.*             SDSPI + FATFS 挂载、卸载与错误转换
src/services/rom_library.*   分页目录、类型/头部校验、ROM 元信息
src/services/emulator.*      运行生命周期、暂停、停止、资源所有权
src/emulators/nes/*          NES 核心平台适配；核心代码单独保存
src/ui/apps/emulator_app.c   选游戏、加载进度、暂停菜单和错误页
```

先实现 NES 所需的清晰 C 接口和显式 context；等第二个核心确有需求时再抽象公共 backend。文件读取、视频输出、按键状态、音频与时间由平台回调提供，模拟器核心不依赖 shell 或 tinymenu。

### SD 卡与文件

1. 核实 SD DO/MISO 线路；若实际连到 GPIO19，必须先解决与 TFT_RESET 的冲突，不能简单配置 GPIO19 为 MISO。若连到别处，则按实际接线配置。需要原理图、原厂驱动或通断测量作为证据。
2. 使用当前框架内的 ESP-IDF C API：SDSPI + `esp_vfs_fat_sdspi_mount()`，挂载到 `/sdcard`。避免混用 Arduino `SD.begin()` 与现有原生 SPI 驱动对同一 host 的管理。
3. 共享总线只初始化一次；全部 CS 先拉高，SD 进入 SPI 模式后才开始 LCD 通信。当前显示先于 SD 初始化的流程需要调整。无卡/挂载失败仍可进入 Shell，失败不自动格式化。
4. 首期支持 FAT32、未压缩 `.nes`，按需重扫，限制单页缓存和路径长度；跳过目录外路径与 macOS `._` 文件。检查 iNES 标记、头部、trainer、PRG/CHR 长度和 mapper，拒绝不支持格式与截断文件。
5. 协议和共享总线参考 [IDF 4.4.8 SDSPI 驱动](https://docs.espressif.com/projects/esp-idf/en/v4.4.8/esp32/api-reference/peripherals/sdspi_host.html)及[共享总线初始化说明](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/sdspi_share.html)；后者为新版说明，落地 API 以项目自带 IDF 头文件为准。

建议 SD 卡目录：

```text
roms/nes/game.nes
saves/nes/<ROM内容标识>.sav
```

ROM 内容标识可由流式 CRC32 配合长度生成，用于避免不同目录下同名 ROM 误用存档。首期不提供 GBA 入口，避免把预留目录表现为已支持。

### ROM 加载与内存

先检查头部和资源预算，再加载；不同时保留「整份文件副本 + 核心里的 PRG/CHR 副本」。首个验证对象选小型 mapper 0 ROM，后续按核心支持情况扩展 mapper 2/3/1/4。发布说明按实测游戏与 mapper 列表描述兼容性。

有 PSRAM 时可把 ROM 等大块只读数据放到外部内存，DMA 行缓冲留在内部。没有 PSRAM 时先限定可分配的小 ROM；较大 ROM 可以另行评估专用 Flash 缓存分区 + mmap，但会改变分区布局、加载延迟和擦写行为，不作为首期默认方案。不要把共享 SPI 上的 SD 随机读取当作无成本 ROM 总线：读卡会占用 LCD 带宽，且存储延迟不稳定。

游戏模式应通过 Wi-Fi/MQTT 各自服务接口协调暂停、释放或恢复，禁止直接强制挂起网络任务；现有服务生命周期能力需在实现时补齐。进入失败和正常退出都恢复原状态。不要在未经需求确认时修改 NVS、OTA 或数据分区布局。

### 显示、输入与音频

- 游戏占用整个 160×128 屏幕，隐藏状态栏和 toast；NES 可提供保比例约 136×128 与铺满两种缩放，最终按选定核心输出区域调整。使用查表最近邻缩放，优先按行输出 RGB565，减少完整中间帧。
- 20 MHz 下全屏 RGB565 仅像素传输约需 16.4 ms，理论约 61 FPS，尚未计入命令、计算和 SD 访问；不能承诺 60 FPS 显示。先以正确模拟时序运行，允许跳过显示帧，测量后再优化 SPI/DMA。
- 明确显示所有权：运行游戏时不执行 shell 的完整清屏重画；退出恢复菜单缓冲。若释放现有双缓冲节省内存，需处理返回时重建失败。屏幕仅由一个任务操作，跨任务交接帧必须定义缓冲生命周期。
- 保留 tinybutton 消抖；游戏每帧读取所有键的稳定状态位图，不使用菜单连发、B 独占或长按 B 退出规则。可用长按 A+B 打开暂停菜单，菜单提供 Start/Select 脉冲和退出；组合键识别需避免长按后误触。额外实体 Start/Select 或外接手柄是更好的长期方案。
- GBA 若后续更换硬件，应补足 L/R/Start/Select；六键布局无法舒适覆盖全部操作。
- 首期静音。若要声音，先确认蜂鸣器类型、驱动电路和可用引脚，再评估 PWM PCM 或外置 I2S DAC/功放。现有 `buzzer_play(frequency)` 不适合作为 APU PCM 接口。

## 实施顺序与验收

| 阶段 | 工作 | 通过条件 |
| --- | --- | --- |
| 1：硬件与 SD | 确认 MISO、PSRAM，抽取 SPI bus，挂载与 ROM 浏览 | 无卡仍开机；读卡与 LCD 同时工作；顺序/随机读校验通过；错误不格式化卡 |
| 2：NES 最小闭环 | 小 mapper 0 ROM、静音、全屏、组合按键、暂停退出 | 文件从 SD 加载并可操作；模拟速度与显示 FPS 分别记录；连续加载/退出后内存稳定 |
| 3：兼容性与存档 | 扩展 mapper、SRAM 保存、性能优化 | 各 mapper 有实测清单；存档能跨重启恢复；无内存泄漏、看门狗复位和显示冲突 |
| 4：后续平台 | 根据需求加入音频、GB/GBC，或单独开展 GBA 硬件迁移 | 先完成目标硬件的性能样机，再接入正式 Shell |

主机检查覆盖 ROM 头部/长度边界、目录分页、内存失败回收、输入组合和生命周期；实机检查 SD 读写失败、存档中断后的旧档回退、长时间运行、帧时与内存最低水位。存档可先写临时文件、同步后替换并保留旧档，但 FAT 上不能仅凭 rename 承诺断电原子性。首期不做即时存档、ZIP 解压和多系统通用框架。

当前最大的前置不确定性是 SD MISO 的实际线路与实体 PSRAM 配置。确认这两项后，再决定 NES ROM 容量上限和是否需要单独调整 Flash 分区。
