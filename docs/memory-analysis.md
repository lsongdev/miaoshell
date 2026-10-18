# 固件内存分析（2026-10-18）

## 取样与结论

分析对象为本次独立游戏入口调整前、已烧录的 xiaomiao 固件，基于工作区中的
`firmware.elf` / `firmware.map`、本地 Arduino 2.0.17 / IDF 4.4.7 SDK 和设备串口。
它包含此前的逐行 NES 渲染、单显示帧缓冲和加载 NES 前卸载 Wi-Fi 驱动的改动。
表中的静态数字属于该基线；后续应用入口拆分会稍有变化。

本次 Snake / 2048 / NES 独立入口、Settings 改名与排序完成后的构建结果为
静态 DRAM 86,644 B（data 27,316 + bss 59,328），比基线减少 80 B。
这不是足以改变 ROM 容量上限的内存优化。

设备实际输出：

```text
NES: ROM 131088 bytes, free heap 115344, largest block 36852 bytes
NES: ROM 24592 bytes, free heap 115344, largest block 36852 bytes
NES: System initialized!
MMC: Mapper None (iNES 000)
...
NES: System reset (hard)
```

这两个 heap 指标来自 `nes_player_load()`，已经等待 Wi-Fi suspend 成功，且在打开
ROM 文件、解析头部后取样。它们是该时刻的内部 8 位可访问堆，不是开机总内存或
所有使用场景的峰值。尚未记录失败 ROM 的文件名及 PRG/CHR 分布。

- 总空闲 115,344 B（112.6 KiB），最大连续块 36,852 B（36.0 KiB）。
- 131,088 B 的 ROM 大于所有空闲内部堆，必然失败。
- 当前要求整份 ROM 一次连续分配；即使总空闲足够，超过最大连续块也会失败。
  例如常见的 40 KiB ROM，在这个快照下也放不下。
- 总空闲与连续块的差额同时可能来自多个物理堆区域、常驻分配与碎片；仅凭这个
  快照不能把差额全部归因于运行久了产生的碎片，也不能证明存在泄漏。
- 当前成品固件没有启用 PSRAM 初始化，不能据此认定板子没有 PSRAM。

## 静态数据与代码

`xtensa-esp32-elf-size -A .pio/build/xiaomiao/firmware.elf`：

| 项目 | 字节 | 说明 |
| --- | ---: | --- |
| `.dram0.data` | 27,316 | 有初始值的内部静态数据 |
| `.dram0.bss` | 59,408 | 零初始化的内部静态数据 |
| 静态 DRAM 合计 | 86,724 | 84.7 KiB；不含运行时显示缓冲、任务栈、ROM、网络堆 |
| IRAM vectors + text | 111,918 | 109.3 KiB 指令内存，不能直接等同为可给 ROM 用的 8 位数据堆 |
| 6502 执行函数 | 22,478 | `nes6502_execute()` 在 IRAM 中，换回 Flash 需要评估性能及内存能力 |

按 map 里的输入对象汇总（不含链接对齐填充）：

| 自有模块 | 静态 DRAM / B | 主要来源 |
| --- | ---: | --- |
| Files | 5,144 | browser 2,580，显示标签 2,072，菜单选项等 |
| Shell / 主页 | 4,681 | 主页位图 2,240、UI 上下文、Wi-Fi 快照 1,200 等 |
| Settings（基线文件名 appearance_app.c） | 3,836 | 位图 2,240、菜单与弹窗上下文 |
| 传感器页面 | 3,586 | 位图 2,240、历史数据 640、曲线上下文 |
| 公共 widgets | 3,112 | 单色位图 2,560、列表/UI 上下文 |
| Timer | 3,067 | 数字编辑位图 2,240、弹窗上下文 |
| Wi-Fi 页面 | 2,838 | 网络列表、菜单、显示字符串 |
| Wi-Fi manager | 2,623 | 两份各 1,200 B 的状态快照及连接资料 |
| Snake / 2048 | 1,469 | Snake 状态 1,276 B 等；不含 NES ROM |
| About | 1,348 | 行选项、格式化显示值 |
| NES App | 1,144 | 路径 512 B、播放器 416 B、暂停菜单等 |
| MQTT 页面 | 901 | 设置、菜单和格式化字符串 |
| 其余自有对象 | 1,178 | Morse、HAL、时钟/秒表等 |
| 自有模块合计 | 34,927 | 已包含上述各行，不能再次加到 86,724 上 |
| Nofrendo 核心 | 4,963 | mem 3,076 B（含 NES CPU RAM）、apu 1,100 B、ppu 等 |

其余静态量主要来自 SDK：net80211 7,664 B、coredump 5,735 B、FreeRTOS
4,965 B、libbt 4,532 B、lwIP 4,379 B、libpp 3,795 B、PHY 2,998 B 等。
SDK 静态数字不等同于可安全裁掉的空间；Arduino 已在不用蓝牙时调用
`esp_bt_controller_mem_release(ESP_BT_MODE_BTDM)`，不能再把“关闭蓝牙”算成一笔
新的几十 KiB 收益。字体、图标等只读资产主要在 Flash，删图标对 RAM 收益很小。

## 运行时的主要占用

| 项目 | 已知大小 / 预算 | 生命周期 |
| --- | --- | --- |
| LCD RGB565 framebuffer | 40,960 B / 40 KiB | 启动后常驻，`MALLOC_CAP_DMA` 内部 RAM |
| Arduino loop 栈 | 8,192 B | 常驻；实际最大栈使用量尚未测量 |
| Wi-Fi manager 栈 | 6,144 B | 常驻，卸载无线驱动后任务仍在 |
| MQTT service 栈 | 6,144 B | 常驻，即使尚未连接 MQTT |
| 自有命令队列 | 约 5.4 KiB | Wi-Fi 32 条、MQTT 4 条，另有 RTOS 管理开销 |
| MQTT client | 另有默认 6,144 B 栈、默认收/发各 1,024 B 缓冲 | 连接创建后持有，还有 transport/socket/outbox 等 |
| MQTT outbox | 代码限制约 8 KiB admission | 可能跨越 NES 启动存活；实际值未测量 |
| Wi-Fi 驱动 | 默认静态 RX/TX 各 8 个缓冲，约 25 KiB 缓冲本体，另有驱动开销 | `esp_wifi_deinit()` 后释放；不能再算作游戏中可额外释放的收益 |
| 系统、TCP/IP、事件、计时任务和 SD | 随 SDK 与使用状态分配 | 尚未逐阶段实测，不用静态表推算精确运行时总数 |

MQTT 当前不会因为 Wi-Fi 卸载就自动销毁 client，只会掉线、等待重连。
因此玩游戏前是否使用过 MQTT，会影响后续剩余内存与分配布局。
栈和队列的表格值不能覆盖 TCP 连接、文件系统缓存、TCB 和分配器开销。

NES 加载的额外动态分配：

| 项目 | 字节 |
| --- | ---: |
| 原始 ROM 镜像 | 文件总长，包括 16 B 头部及可选 trainer |
| 缩放后的索引画面 136×128 | 17,408 |
| PRG RAM（当前所有游戏均分配） | 8,192 |
| PPU nametable | 4,096 |
| 未映射地址 dummy page | 2,048 |
| APU 8 kHz 单声道输出缓冲 | 324 |
| CHR RAM（没有 CHR ROM 时） | 8,192 |

所以有 CHR ROM 时约需 **ROM 大小 + 31.3 KiB**；需要 CHR RAM 时约需
**ROM 大小 + 39.3 KiB**。这不含分配器、打开的文件和运行时安全余量。
CPU 的 2 KiB RAM 在核心静态状态内，不应重复计入动态表。

加载器先检查 `free_internal >= ROM + 17 KiB video + 20 KiB reserve`，再调用
连续分配。因此本次快照按总量允许的 ROM 上限约 75.6 KiB，但连续块实际只允许
约 36.0 KiB。20 KiB 的 core reserve 对 CHR-RAM 游戏也偏紧：核心本身就约
22.3 KiB，应按 cartridge 类型计算预算，避免 ROM 通过后在后续初始化才失败。
调低 reserve 只会改变失败位置，不会解决容量问题。

## PSRAM 能提供什么

现有 `bulk_alloc()` 已优先使用 `MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT`；问题在于
当前 `esp32dev` 构建未定义 `BOARD_HAS_PSRAM`。
Arduino 的 `esp32-hal-psram.h` 会因此取消 `CONFIG_SPIRAM_SUPPORT` 和
`CONFIG_SPIRAM`，`initArduino()` 不会调用 `psramInit()`。ELF 符号表也没有
`psramInit` / `spiramDetected` / `esp_spiram_init`。SDK 原始 sdkconfig 里出现
PSRAM 配置，并不代表这些宏经过 Arduino 头文件后仍然启用。

因此需要纠正旧调查文档中“当前 Arduino 核心会尝试初始化 PSRAM”的说法。
当前只能确认 PSRAM 未被初始化使用；尚未通过硬件探测确认芯片是否存在。
启动的 `ESP_LOGI` PSRAM 输出也被当前 ERROR 日志等级过滤，缺少日志不代表
已经完成了硬件探测。

如果板子确有 4 MiB PSRAM，ROM 和索引画面移到外部内存后，在现有 2 MiB ROM
解析上限内，容量问题通常会明显改善。CPU RAM、DMA 发送缓冲与任务栈应优先保留
内部内存；外部 RAM 不能替代所有内部 RAM，也不解决不支持的 mapper 或帧率问题。
LCD 当前完整帧缓冲直接用于 SPI DMA，不能直接换成 PSRAM 指针；需要内部 DMA
行缓冲做搬运。ESP32 的这些限制见
[IDF 4.4 外部 RAM 文档](https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32/api-guides/external-ram.html)。

启用前还要核对总线：当前 SDK 选用 PSRAM 80 MHz、占用 HSPI；LCD/SD 也使用
SPI2（HSPI）。若实际启用外部内存，应核对该占用并调整 host/速度，不能只增加
编译宏。板子的实际 PSRAM 型号、连线和供电也未确认。
Arduino 宏逻辑见
[2.0.17 psram 头文件](https://github.com/espressif/arduino-esp32/blob/2.0.17/cores/esp32/esp32-hal-psram.h)。

## 建议的优化顺序

1. **先补齐可观测性并确认 PSRAM 硬件。** 分阶段记录 internal free/largest、
   DMA free/largest、PSRAM total/free/largest 和任务栈最小余量；覆盖开机、MQTT
   使用前后、网络卸载、ROM/video/core 分配前后、退出恢复、反复进出。
   在验证硬件前不把 PSRAM 容量写成板卡能力。
2. **没有 PSRAM 时，较大 ROM 优先考虑 Flash 缓存 + mmap。** 首次从 SD 分块
   写入独立数据分区，校验后把只读 PRG/CHR 映射给核心，免去整份 ROM 的 heap
   复制。现有 `spiffs` 分区 0x160000 = 1.375 MiB，源码没有挂载使用它，但更改分区
   用途仍需要明确设计。它小于解析器的 2 MiB 上限，需要同步限制或调整分区。
   需要定义只读所有权、映射释放、缓存有效性、断电恢复及擦写次数，验证 mapper
   不会写 ROM。官方接口见
   [SPI Flash mmap 文档](https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32/api-reference/storage/spi_flash.html#memory-mapping-api)。
3. **合并页面的单色绘图工作区。** home、Settings、sensor、Timer 各 2,240 B，
   widgets 2,560 B，总共 11,520 B；若共享一个 2,560 B 缓冲，理论可省 8,960 B，
   上下文也有合并空间。返回父页面时要恢复/重建绘制上下文，保留列表选择及
   计时状态。此项是本项目的资源生命周期设计，不是 tinymenu 的已确认缺陷。
4. **缩减显示工作内存。** 现有 40 KiB RGB565 帧缓冲是最大固定堆分配。可评估
   游戏期间直接用 NES 索引画面展开至 1–8 行 DMA 缓冲，再发送 LCD；8 行只需
   2,560 B，最多替代 38,400 B。要统一暂停菜单/错误页恢复流程及清屏、避免并行
   写屏。全局改为索引显示也能节省内存，但要核对彩色游戏配色。
5. **MQTT 按需创建，游戏期间完全释放 client。** 未使用 MQTT 时可避免常驻
   6 KiB service 栈；已连接时释放 client 栈、缓冲、socket/outbox。需等待释放
   完成才加载 ROM，退出按用户意图恢复，不能只停 Wi-Fi 而让 client 一直重连。
6. **压缩 Files 重复标签及审视队列/任务栈。** 标签数组与文件名重复，占 2,072 B，
   可用现有 entry 名称加菜单标记显示目录。栈缩小必须先测量最小剩余量；UI
   `ui_bitmap()` 自己就有 2,560 B 局部数组，不适合直接把 loop 栈压至 4 KiB。
   Wi-Fi 扫描也应限制临时 AP records 的分配数量，当前按全部扫描结果 calloc。
7. **必要时才重编 SDK。** 裁剪不用的功能和调小 Wi-Fi/LwIP 峰值预算有收益，
   但当前 Arduino 使用预编译库，修改应用头文件里的 SDK 宏不能可靠改变库。

把 ROM 拆成多个小 bank 分配能缓解连续块限制，但需要更改目前按线性地址计算的
`mmc_bankprg()` / `mmc_bankchr()`，且不能解决总容量不足。直接从共享 SPI 的 SD
随机取指则会引入卡延迟与 LCD 总线竞争，不宜作为第一选择。

本次先完成分析及记录，没有把上述优化建议当作已实现或已经实测的收益。
