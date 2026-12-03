# 上游库接入反馈

记录当前仍适用的 tinymenu / tinybutton 接入问题。行为限制和接口建议各自注明依据。

2026-12-03 已按 tinymenu `eff1232` 和 tinybutton `e733115` 复核。

## TM-011：窄屏双栏列表的长值会退回固定列宽

- **类型：已确认的布局取舍与 API 建议，不作为缺陷。** 日期：2026-12-03，tinymenu `ac2493a`。
- 触发条件：在 FoloToy 的 120 px 逻辑屏上，将 `Host` 和 `192.168.0.10` 分别设为 `TM_OPTION_TEXT` 的 `text` 和 `content`，初始选中下一项 `Connect`。在 OBD 设置页的主机渲染中，地址右侧被截断。
- 源码证据：`src/pages/tm_list.c` 中 `tm_list_auto_canvas_draw_line_tail_val_txt()` 在两字段及边距放不下、值又超过 `LIST_VAL_MAX_LEN` 时沿用默认栏宽；只有选中行的值参与文本滚动。
- 本项目处理：按 MQTT 的设置布局把地址放回原生列表，窄屏上用 `IP` 作为 IPv4 字段标签，让默认模拟器地址能在行内显示。超长地址可选中该行滚动查看，也可进入编辑器。
- 上游建议：为 `TM_OPTION_TEXT` 提供可选的值优先布局，允许简短标签与边距占用最小宽度、其余宽度给地址等较长的值。
