# 上游库接入反馈

记录实际接入 tinymenu / tinybutton 时的 API 与开发体验问题。已确认行为与改进建议分开；没有最小复现或源码依据的推测不作为 bug。

验证环境：XiaoMiao ESP32 / ST7735 160×128，纯 C 业务层。本次验证 tinymenu `076a0ba`、tinybutton `e733115`；列表初始化及 flush 契约问题最初在 tinymenu `a541d75` 接入时发现，并在当前版本源码中复核。日期：2026-10-17。

## TM-001：重复初始化列表时，选择坐标残留

- **类型：已确认的问题。**
- 位置：`tinymenu/src/pages/tm_list.c`，`tm_list_page_init()` / `tm_list_page_in_init()`。
- 触发条件：重复利用同一个 `tm_list_page`，先显示较长列表并选择靠后的项目，再初始化较短列表、选择第 0 项。init 重置了 `select_item`，却没有重置 `ind_y_tgt`；进入动画仍使用旧坐标。实际出现列表内容全部落到可视区域之外、只剩滚动条的情况。
- 本项目处理：`ui_menu()` 初始化后显式调用 `tm_list_page_select()`，即使选中的是第 0 项也执行；外观页重新进入时同样重置选择。
- 回归位置：`test/test_ui.c` 的长列表 → 短列表切换与 Wi-Fi 页面渲染。
- 上游建议：让 `tm_list_page_init()` 完整重置布局状态；增加同一对象重复初始化的单元测试，使调用者无需知道内部坐标字段。
- **上游已修复**（2026-10-21，tinymenu `d850b9b`）：init 同时重置 `ind_y_tgt`，并新增 `test_list_reinit`。本项目已删除 `ui_menu()`、外观页和计时器编辑页中重新初始化后强制选中第 0 项的调用；非零选中仍由 `ui_menu()` 按需调用 `tm_list_page_select()`。

## TM-002：无硬件渲染时也必须提供 flush 回调

- **类型：API 契约与易用性建议，源码确认。**
- 位置：`tinymenu/src/core/tm_ui.c`，`tm_ui_init()` / `tm_ui_flush_changed()`。
- 当前行为：`tm_ui_init()` 接收并原样保存 NULL flush，第一次有刷新时直接调用该指针。只想生成帧缓冲、主机截图或与其他 UI 合成时，需要自行提供空回调。
- 本项目处理：`ui_context_init()` 始终提供 `flush_composited()`，由 shell 在稍后合成缓存的位图。
- 上游建议：明确记录回调不可为空并在 init 校验，或支持 NULL 表示仅渲染帧缓冲。后者更方便主机测试和混合彩屏绘制。
- **上游已修复**（2026-10-21，tinymenu `d850b9b`）：flush 为 NULL 时只渲染帧缓冲。本项目已删除空回调 `flush_composited()`，`ui_context_init()` 直接传 NULL。

## TM-003：波形缺少无效样本／缺测区间表达

- **类型：传感器接入的能力建议。**
- 位置：`tinymenu/src/pages/tm_wave.h`，`tm_wave_page_push()` 只接收 `int16_t` 数值。
- 触发场景：NTC 开路、短路或换算得到 NaN 时，不能安全地把异常值转换为整数；传入 0 则会伪造零度测量。跳过样本又会把故障前后的数据连在一起，掩盖缺测时间。
- 本项目处理：异常时切换为原生菜单错误提示，不写入假样本；恢复后从新的曲线开始。代价是丢失故障前的曲线。
- 上游建议：提供有效性位图或显式 gap API；不要占用某个合法的 `int16_t` 数值作为隐含缺测标记。折线遇到 gap 应断开，并能区分“当前无有效读数”和“最后一次有效值”。

## TM-004：波形暂停同时停止接收新样本

- **类型：已确认的设计取舍／API 命名建议，不作为 bug。**
- 位置：`tinymenu/src/pages/tm_wave.c`，`tm_wave_page_push()` 在 `stopped` 时不写环形缓冲。
- 当前行为：暂停后可以回看历史，但不能一边冻结视窗一边继续记录；暂停期间调用 push 也不会更新数据。
- 本项目处理：A 暂停时暂停页面采样；A 恢复后继续采样，与当前库语义一致。
- 上游建议：文档区分“停止采集”和“暂停视窗跟随”；若增加后台记录能力，分别提供 recording / follow 状态，并定义缓冲被覆盖时历史视窗的行为。

## TM-005：相邻工作区的未提交 API 变更使固件无法构建

- **类型：已确认的接入行为／开发体验建议，不作为上游缺陷。** 日期：2026-10-17。
- 触发条件：本项目使用 `symlink://../tinymenu`，相邻仓库基于 `8bc853f` 的未提交修改删除了 `tm_style.switch_look` 和 `TM_SWITCH_LOOK_SWITCH`。本项目 `appearance.c` 与 `appearance_app.c` 仍使用这些接口。
- 证据／最小复现：在该工作区执行 `make flash`，编译器报告 `tm_style has no member named switch_look` 和 `TM_SWITCH_LOOK_SWITCH undeclared`；`git -C ../tinymenu show 076a0ba -- src/core/tm_ui.h` 可定位接口删除，`src/pages/tm_list.c` 已改用直接绘制开关的方式。
- 本次处理：首次构建时使用 `8bc853f` 独立副本；用户确认采用新 API 后，直接迁移到已发布的 `076a0ba`：移除 Switches 外观选项及保存字段，配置记录版本升为 2（旧记录回退默认值），同步 CI 固定提交与 UI 测试。开关行由 `TM_OPTION_SWITCH` 固定绘制开关，确认行由 `TM_OPTION_CHECK` 绘制选框。未修改相邻仓库。
- 上游建议：记录外观开关 API 的删除及迁移方式；相邻库协同开发时提供固定提交的构建入口，便于应用修改与库 API 修改分别验证，不要求保留旧 API。

## TM-006：数字弹窗的可选位数固定为八位

- **类型：已确认的界面设计取舍／易用性建议，不作为 bug。** 日期：2026-10-17，tinymenu `076a0ba`。
- 触发条件：Timer 用 `tm_digit_popup_init()` 编辑 1–5999 秒。弹窗始终显示八位数字，左右键也能选中超出该范围的高位；修改这些高位会被范围检查拒绝。
- 源码依据：`src/popups/tm_digit_popup.c` 的 `tm_digit_popup_in_init()` 按八位计算宽度，`tm_digit_popup_move_digit()` 允许 `selected_digit` 达到 7，`tm_digit_popup_change_digit()` 单独校验 min/max。
- 本项目处理：保留原生按位编辑，明确标注 Seconds；使用 `tm_page_set_auto_input()` 与公开的选位／改值函数，让 A 保存、B 取消，进入弹窗后开启当前数字高亮。大步调整可直接选中十位／百位，无需逐秒长按。
- 上游建议：支持按 min/max 自动确定有效位数，或提供显式位数配置，同时限制左右键只选中有效位。

## tinybutton

本轮接入尚未发现需要上游修复的具体问题。GPIO 采样、按键到 UI 消息的映射保留在应用层，符合库的职责划分。后续发现实际问题再补充最小复现。

## TM-007：少键设备不能直接用上下方向表达跨布局的上一项／下一项

- **类型：已确认的设计取舍／接入建议，不作为 bug。** 日期：2026-10-19，tinymenu `fbf8a9b`。
- 触发条件：将 Folotoy 三键或 Matrix:bit / M5StickC 双键映射为统一的 UP / DOWN，再切换主页的 Tile / List 布局，期待“上=上一项、下=下一项”。
- 源码证据：`src/pages/tm_tile.c:tm_tile_page_react()` 中 DOWN 与 PREV / LEFT 一组，UP 与 NEXT / RIGHT 一组；`src/pages/tm_list.c:tm_list_page_react()` 中 UP 对应上一项，DOWN 对应下一项。上游少键示例已使用 PREV / NEXT，说明库提供了对应抽象。
- 本项目处理：少键设备的主页显式将 UP / DOWN 转为 PREV / NEXT；应用内的列表、数值编辑和键盘保留各自方向语义。为双键键盘提供线性遍历，为计时器使用无需左右选位的 value popup。板卡 ADC、GPIO 和面板时序仍由本项目 HAL 负责。
- 上游建议：在输入接入文档中明确区分“物理方向”和“上一项／下一项”，附少键硬件跨 Tile / Grid / List 布局的推荐映射；无需改变现有 API。

## 接入记录：FoloToy 的像素清晰度与整数缩放

- **类型：本项目集成缺陷及接入经验，上游实现正确。** 日期：2026-10-20，tinymenu `fbf8a9b`。
- 触发条件：本项目把 160 像素宽的界面按 3:2 放大到 240 像素；用户实机反馈文字和图标发虚，而同一设备上的 tinymenu demo 清晰。
- 源码证据：上游 `examples/folotoy/src/board.h` 使用 `UI_SCALE=2`；`src/main.cpp:flush()` 调用 `tm_fb_expand16()`。`src/gfx/tm_fb.h` 已明确说明每个源像素展开为 `scale × scale` 像素块，`tm_fb.c` 实际逐行复制。最小对比：旧映射 `source_x=x*2/3` 的前六个源索引为 `0,0,1,2,2,3`，相邻一像素笔画会交替变成两列／一列；整数 2 倍则始终占两列。
- 本项目处理：使用 120×160 逻辑界面和整数 2 倍展开，铺满 240×320；为较窄的逻辑宽度调整键盘、数字字号与游戏布局。主机回归把本项目的 RGB565 展开结果与真实 `tm_fb_expand16()` 逐像素比较，覆盖整块和部分行。
- 上游建议：现有 API 和像素块说明已满足需求，无需修改实现；跨板卡移植文档可引用这段说明，提示优先选择可整除面板尺寸的逻辑分辨率。本轮未修改上游仓库。

## TM-008：竖线按画布宽度裁剪，竖屏列表滚动条轨道中断

- **类型：已确认的上游绘制缺陷，现已修复并合并。** 日期：2026-10-20，修复前 tinymenu `fbf8a9b`。
- 触发条件：FoloToy 使用 120×160 逻辑分辨率，进入 Settings 等原生列表；画布高度大于宽度。
- 源码证据：`src/pages/tm_list.c:tm_list_page_scroll_bar_ctrl()` 请求绘制贯穿画布高度的竖轴；`src/gfx/tm_draw.c:tm_canvas_draw_line_v()` 却以 `canvas->w` 限制 `y_start`、`y_end`，而非画布高度。设置页自身已使用完整 `LCD_HEIGHT`，不是本地预留状态栏空间或面板缩放造成的。
- 渲染复现：读取 `make test-boards` 生成的 `.pio/host/FOLOTOY/board-settings.ppm`，轨道中心列 x=118 的前景像素区间为 y=0..120 和 y=159；y=121..158 共 38 行缺失，末行的横向端帽仍存在。2 倍展开后竖轴与底端横线之间有 76 个物理像素的断口。
- 本项目处理：用户确认修复后，直接修正相邻 tinymenu 的实线／虚线竖向裁剪：按高度裁剪，保留最后一个像素，处理反向端点和完全越界的线段；未在 Settings 单独补线。新增上游单元测试覆盖竖屏、横屏、单像素画布、偏移、反向和越界，另在本项目逐行检查设置列表从第一项到最后一项的轨道连续性。
- 上游修复：用户要求的 [tinymenu PR #1](https://github.com/lsongdev/tinymenu/pull/1) 已合并。修复提交为 `aa4f8b5b01e9ce9f9da4217b200f3ad9e6a8b044`，master 合并提交为 `ac85daa7b882fdaad4d6e39b3c1bf25090216b45`。本地相邻仓库已快进到 master；本项目 CI 固定到合并提交并运行上游单元测试。
- 验证：上游 `make -C test check` 通过，原有六种屏幕快照保持一致；本项目 `make check` 与四板卡构建通过。FoloToy 设置页轨道中心列 x=118 的 y=0..159 全部连续；已刷入并输出 `Ready`，16 KiB `cardid` 与初始备份一致。
- 上游建议：按画布高度及端点语义裁剪 Y 坐标；同时审查 `tm_canvas_draw_dashed_line_v()` 的同类宽高使用。增加高大于宽的画布、边界端点和非零画布偏移测试，并对竖屏列表进行逐像素回归。

## TM-009：横线与单字节写入越过画布右边界一列

- **类型：已确认的上游绘制缺陷，已修复。** 日期：2026-10-21，修复前 tinymenu `ac85daa`。
- 触发条件：TM-008 审查时发现，`tm_canvas_draw_line_h()`／`tm_canvas_draw_dashed_line_h()` 把 x 限制到 `canvas->w` 而非 `w-1`，`tm_canvas_write_byte()` 以 `x > canvas->w` 判断越界，横线或文字画到子画布最右侧时会多写一列到相邻区域。
- 上游修复：tinymenu `d850b9b` 增加 `clip_horizontal()`，边界改为 `>= w/h`，新增 `test_horizontal_clipping`；快照变化均为原来越界的单列像素。

## 接入记录：Grid 居中与图标名称截断／滚动

- **类型：上游界面改进，非本项目缺陷。** 日期：2026-10-21，tinymenu `d850b9b`。
- 变化：Grid 图标按整屏宽度居中，不再因预留滚动条整体偏左；名称放不下时未选中项截断、互不重叠，选中项在动画结束后单次滚动，与列表选中行一致。
- 本项目影响：无需改代码；`tm_icon_item_draw()` 签名变化，本项目未直接调用。CI 固定到 `d850b9b84f13edd49cf1781cfcfb04d9c2276c8b`。
- 验证：上游 `make -C test` 通过；本项目 `make check`、`make test-boards` 与四板卡构建通过；小喵（ESP32-D0WD）已刷入并输出 `Ready`，空闲堆 45,788 B。

## 接入记录：统一文本滚动，Tile 名称跟随图标

- **类型：上游界面改进，非本项目缺陷。** 日期：2026-10-21，tinymenu `200a76e`。
- 变化：所有放不下的文本共用 `ui.params.slide_mode` 和固定速度（1 px／10 ms），删除按类别的步长／模式参数；Tile 间距固定，不再按最长名称加宽；名称随图标移动、仅被画布裁剪，修复 Tile 滑动时名称贴边吸附；相邻名称区域留 2 px 间隔。
- 本项目影响：未使用被删除的滚动参数，无需改代码；CI 固定到 `200a76e32249396ee87e347ebbba36ec9cde4e92`。
- 验证：上游 `make -C test` 通过；本项目 `make check` 与四板卡构建通过；小喵已刷入并输出 `Ready`，空闲堆 45,952 B。

## TM-010：Tile 名称只在第一次聚焦时滚动

- **类型：已确认的上游缺陷，已修复。** 日期：2026-10-21，修复前 tinymenu `200a76e`。
- 触发条件：Tile 主页选中超长名称的项，滚动一次后左右切走再切回，名称不再滚动；Grid 正常。
- 原因：`tm_tile_page_react()` 直接调用 `tile_prev()`／`tile_next()`，绕过了只在 `tm_tile_page_move()` 中执行的滚动重置；Grid 经 `tm_grid_page_select()`，因此不受影响。
- 上游修复：tinymenu `a59b5b0` 由图标菜单记录滚动状态所属的项，选中项变化（不论来源）即从头滚动；Tile 图标间距由 6 px 增至 14 px，可完整显示 7 个字符的名称。新增按键切走再切回的单元测试。
- 验证：上游 `make -C test` 通过；本项目 `make check`、`make test-boards` 与四板卡构建通过；小喵已刷入并输出 `Ready`。CI 固定到 `a59b5b0`。

## 接入记录：文本输入改为网格键盘弹窗

- **类型：上游界面重做，替换本项目自带键盘。** 日期：2026-10-21，tinymenu `29e7583`。
- 背景：tinymenu 原文本输入是 32 px 高的单行字符带（70 项环形，最远 35 次按键，操作为小图标），实际难以使用，本项目因此自带 4×10 键盘状态机（`src/ui/keyboard.c`）及绘制。
- 上游变化：`tm_text_input_popup` 改为全屏键盘：标题和计数、末尾编辑的文本框、按屏宽最多 10 列的字符网格（行高均分，矮屏只显示选中行附近），底行 Aa／#+／Space／Del／OK；方向键网格移动并循环，PREV／NEXT 线性遍历全部按键。默认三页覆盖全部可打印 ASCII；去掉光标移动。同时修正 Font_6_8 的 `\` `{` `}` `|` `~` 字形。
- 本项目处理：删除 `keyboard.c/.h`、对应逻辑测试与绘制；`shell_edit()` 在独立 `tm_ui` 上打开文本输入弹窗，双键设备将上下映射为 PREV／NEXT，每帧推进后再处理保存／取消，回调中可安全打开下一个编辑器。B 在有未保存修改时需要按两次才取消（上游防误触行为）。原自带键盘符号页 42 个字符只显示 40 个（`8` `9` 不可达，字母页仍有数字），随替换一并消失。
- 验证：上游 `make -C test` 通过；本项目 `make check`（含四板卡 UI 测试，原有按键序列无需修改）与四板卡构建通过；小喵已刷入并输出 `Ready`。
- 后续（tinymenu `f32fa44`）：按用户要求恢复弹窗外观（距屏幕 2 px、带边框、透出模糊背景）；标题、输入行和底部操作行固定，只有字符网格按屏幕高度显示若干行并随选中滚动；过矮的屏幕（如 128×32）操作行随网格一起滚动。Matrix:bit 示例实机验证。
- 后续（tinymenu `389a1f6`）：按用户要求提高双键选字效率，改为先选行再选键（双键：上下项整行移动，确认进入行后选键，输入后回到行；方向键仍直接逐键），操作移出字符循环、由返回键进入并停在 OK；小写、大写、数字、符号各一页（Aa／123／#+）。按随机目标估算，双键只用下一项时平均按键约从 23 次降到 7 次。本项目四板卡测试按新按键序列更新。CI 固定到 `389a1f6`。
