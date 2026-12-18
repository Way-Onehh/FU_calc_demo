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

## 3. [已修复] 点击 exe 启动后窗口空白（首帧从未渲染）

- **现象**：图形界面启动后窗口里没有任何内容（只有空白/未呈现的窗口），移动鼠标/改窗口大小后才出现画面；
  `--screenshot` 离屏截图正常（所以自动化测试没发现）。
- **最小复现**：`fui::App app; fui::Window win; ...; app.open(win); app.run();` —— `open()` 末尾调用
  `win.layout_now()` 会把 `layout_dirty_`/`paint_dirty_` 清为 false，`run()` 首轮判断
  `dirty = layout_dirty_ || paint_dirty_` 为 false，不渲染也不 present，随后阻塞在 `wait_events()`。
- **修复**（FastUI `src/app/app.cpp`）：`App::open()` 在 `win.layout_now()` 之后调用
  `win.mark_paint_dirty()`，确保 `run()` 首轮渲染并呈现首帧；回归测试
  `tests/app_integration_test.cpp` 断言 `app.open(win)` 后 `win.paint_dirty()` 为 true。
- **注意（stub 后端限制）**：`FUI_RENDER_BACKEND=stub` 的 CPU 软件光栅化后端不做真实窗口呈现
  （`SoftSurface::render` 只写内存画布，见 `src/render/stub/soft_device.cpp`），用 stub 构建的 exe
  窗口当然不会显示图像；查看窗口画面请使用默认 `vk` 后端（`scripts\build.cmd dev|release`，不带 `stub`）。
  另外如果既有的 `build/dev/CMakeCache.txt` 里缓存过 `FUI_RENDER_BACKEND=stub`，切回 vk 需执行
  `scripts\build.cmd dev vk` 或删除 `build/dev` 后重建。
