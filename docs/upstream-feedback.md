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

## TM-002：无硬件渲染时也必须提供 flush 回调

- **类型：API 契约与易用性建议，源码确认。**
- 位置：`tinymenu/src/core/tm_ui.c`，`tm_ui_init()` / `tm_ui_flush_changed()`。
- 当前行为：`tm_ui_init()` 接收并原样保存 NULL flush，第一次有刷新时直接调用该指针。只想生成帧缓冲、主机截图或与其他 UI 合成时，需要自行提供空回调。
- 本项目处理：`ui_context_init()` 始终提供 `flush_composited()`，由 shell 在稍后合成缓存的位图。
- 上游建议：明确记录回调不可为空并在 init 校验，或支持 NULL 表示仅渲染帧缓冲。后者更方便主机测试和混合彩屏绘制。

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
