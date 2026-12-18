# CalcDemo 实现中暴露的框架问题

> 按 `SPEC.md` §0 要求记录：现象、最小复现、根因与处理结果。已修复项同时在
> `tests/test_main.cpp` 增加回归测试，并在 `docs/02-layout-and-style.md` §9 实现记录中说明。

## 1. [已修复] 固定宽 Panel 被放在更宽的父级中测量时，wrap 子项按父级宽度折行

- **现象**：CalcDemo 左侧 `Panel#leftPane width="340"` 嵌在 780 宽的 `Splitter` 中，其中的
  `Panel#keypad layout="row" wrap="true"`（20 个 72×34 按钮，gap 6）在布局后：
  - `keypad` 只有 114 高（按 3 行计算），但按钮按 5 行排布，第 4、5 行按钮被压成 `h = 0`；
  - 点击 `k1` / `k2` / `kAdd` 等键盘按钮无反应（命中的是 `leftPane` 而不是按钮）；
  - 窗口缩小到 600×420 后，溢出按钮的 `window_rect()` 跑到窗口之外。
- **最小复现**：`Splitter(width=780) > Panel(width=340, padding=12) > Panel(layout=row, wrap=true, gap=6)`，
  后者放 20 个 `width=72, height=34` 的 Button。`layout_now()` 后按钮高度为 0。
- **根因**：
  1. `Panel::measure` 没有用本控件显式的 `width/height`（及 `max-width/max-height`）约束子项测量：
     `Splitter` 用自身 780 宽去 measure 子项，`leftPane` 内部又用 `780 - 24 = 756` 宽去 measure
     `keypad`，于是 `keypad` 测得 3 行高 114；真正 arrange 时 `leftPane` 内容宽只有 316，
     `keypad` 重新按 316 折成 5 行，但自身高度仍是 114。
  2. `Panel::arrange_flow` 只在“子项数量/指针变化”时重新测量，不检查可用宽高是否变化；
     即使可用宽度变了也沿用旧测量结果（`resolve_flex_items` 的 `measured` / `basis` 全部过期）。
  3. `clamp_to_bounds` 只钳制了右下角：当子矩形整体落在内容区外（`y > bounds.bottom`）时
     `y0 = max(r.y, bounds.y)` 仍保留界外坐标，导致子项被排到面板/窗口之外。
- **修复**（`src/core/layout.cpp`、`include/fui/widgets.h`）：
  - `Panel::measure` 计算 `outerMaxW/outerMaxH` 时并入自身显式尺寸 / max 约束，再传给子项测量；
  - `Panel` 记录 `measured_max_w_/measured_max_h_`，`arrange_flow` 发现与当前内容区尺寸不一致时
    按当前内容区重新 `measure_flow`（顺带修正该路径 row/column 约束颠倒的问题）；
  - `clamp_to_bounds` 四边都钳制到内容区，完全越界的子项收拢到最近边界（尺寸可退化为 0）。
- **回归测试**：`tests/test_main.cpp::test_panel_measure_own_bounds`。

## 2. [非缺陷，使用提示] ScrollView 的滚动偏移在下一次布局时才作用到内容子控件位置

- **现象**：`helpScroll->scroll_to_widget(ui->tipLast)` / 滚轮 / 拖动滚动条后立刻读取
  `tipLast->window_rect()`，位置仍是滚动前的（`ScrollView::scroll_to` 只更新偏移并 `invalidate_paint`，
  内容子控件的 `rect()` 在 `ScrollView::arrange` 中按 `-scroll` 重排）。
- **说明**：`App::run` 每帧都会执行 `layout_now()`，实际运行时没有视觉问题；`tests/test_main.cpp`
  的既有 ScrollView 测试同样是在滚动后显式 `win.layout_now()` 再断言子控件位置。
  CalcDemo 测试里在 `scroll_to_widget` / `scroll_to(0,0)` 之后调用 `win.layout_now()` 再检查视口包含关系。
