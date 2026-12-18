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

## 4. [已修复] ListView overlay 滚动条拖不动（只跟动一下就被布局打断）

- **现象**：压测列表（10 万行）右侧 overlay 滚动条 thumb 用鼠标按下拖动时，只移动一点点就停住，
  后续鼠标移动变成行悬停/选中，像"被 item 占用了"。
- **最小复现**：`ListView::onScrolled` 回调里更新了状态栏文本（`StatusBar::set_message` 内部
  `invalidate_layout()`），App 主循环下一帧会 `layout_now()`；`ListView::arrange()` 里无条件
  `dragging_thumb_ = false` 把拖动状态清掉了，于是第二次 `MouseMove` 不再走拖动分支。
  单测里如果两次 `MouseMove` 之间不调用 `layout_now()` 则不会复现。
- **修复**（FastUI `src/widgets/list_view.cpp`）：`ListView::arrange()` 不再重置 `dragging_thumb_`。
  回归测试：`tests/test_main.cpp::test_list_view`（拖动中途 `win.layout_now()` 后继续移动仍滚动）
  与 `tests/calc_demo_test.cpp::test_stress_model`（拖动中模拟 `layout_now`）。

## 5. [已修复] 非 wrap 的 Label 在窄容器里绘制折行导致文字重叠

- **现象**：把右侧面板拖窄到 180（`min-child-size`）后，帮助区/标题等单行 Label 的文字在绘制阶段
  被按控件宽度折成多行，但控件高度只有一行，折出的多行与上下相邻文本叠在一起。
- **根因**：`Label::paint_self` 非 wrap 分支把 `r.w` 作为 `TextEngine::paint` 的 `maxWidth` 传入，
  `FontTextEngine::paint` 见宽度不足就换行；而 `Label::measure` 非 wrap 是按单行高度的。
- **修复**（FastUI `src/widgets/widgets.cpp`）：非 wrap 分支传 `kInfinity` 单行绘制（超宽由父容器裁剪；
  需要截断用 `ellipsis="true"`）。回归测试：`tests/font_text_test.cpp`（窄 Label 字形 quad 的 y 跨度
  不超过一行）。

## 6. [已修复] 启动时先闪出黑屏/空白窗口；双击 exe 弹出黑色控制台窗口

- **现象**：启动 exe 后窗口先以黑屏/空白露出，随后才出现界面；另外 exe 是控制台子系统，双击时
  会先弹出一个黑色控制台窗口。
- **根因**：`App::open()` 以 `desc.hidden=false` 创建窗口并在创建 Vulkan surface / 首次渲染之前
  就 `show()`，窗口在首帧 present 前已可见；`examples/calc_demo` 的 CMake 未设置
  `WIN32_EXECUTABLE`。
- **修复**：
  - FastUI `src/app/app.cpp`：窗口先以 hidden 创建（`desc.hidden = true`），`App::open()` 记录
    `show_pending`，等首帧 `PresentResult::Ok` 呈现后再 `plat->show()`（`run()` 与 live-resize 路径
    都处理）。`open(win, false)` 语义同时修正为真正保持隐藏。
  - 本仓库 `CMakeLists.txt`：`WIN32` 下设置
    `WIN32_EXECUTABLE` + `/ENTRY:mainCRTStartup` + `/DELAYLOAD:SDL3.dll` + `delayimp`（与
    `FU_Calculator` 一致）；CLI 模式由 `main.cpp` 的 `attach_parent_console()` 复用父终端输出，
    并保留已有重定向/管道句柄。

## 7. [应用行为修正，非框架缺陷] 压测模式下点「清空」后列表仍显示虚拟行

- **现象**：开启「压测 10 万行」后点「清空」，状态栏显示"历史已清空"，但列表仍显示
  `Row N — 虚拟化按需生成`，看起来清空无效。
- **原因**：`btnClear` 只清空 `history_model_`，而当前 `ListView` 订阅的是 `VirtualListModel`
  （10 万行虚拟模型不存历史数据，本来也不该被清空）。
- **修正**（`src/calc_app.cpp`）：压测模式点「清空」时同时退出压测模式（`stress_mode_=false`、
  `btnStress->set_checked(false)`、`history->set_model(history_model_)`），可见列表回到已清空的
  历史模型并显示 empty-text；状态栏仍为"历史已清空"。
- **另**：`src/calc_demo.fui` 给 `keypad` 加 `max-width="316"`：左面板被拖宽后键盘仍保持 4 列，
  不会因为 `Panel wrap` 把 20 个按钮摊成一长行；窄于 316 时仍自动换行。
- **再另**：`leftPane` 加 `min-width="340"`：`Splitter` 的 `min-child-size="180"` 只保证面板宽度下限，
  但左面板内容（4 列键盘 + 提示）需要约 340 宽；被压到 180 时 `Panel` 默认 `flex-shrink:1` 会把
  键盘/提示压缩到小于内容高度（按钮被压扁/裁切、文字溢出）。显式 `min-width="340"` 后拖分隔条到最左
  停在 340，键盘保持完整 4×5、提示不重叠；`rightSplit` 仍按 `min-child-size="80"` 约束。

## 8. [样式漏写 + 默认主题小缺口] 数字键悬停有高亮，运算符/等号/清空按钮没有

- **现象**：鼠标移到数字键上按钮背景变亮，移到 `+ - * / ( ) C ←`、`=`、`清空` 等按钮上不变。
- **根因**：
  - CSS 层叠（选择器优先级）：默认主题有 `Button:hover { background-color: $btn-hover; }`（优先级 11），
    数字键只带 `.key` 类（规则里没写 `background-color`），所以默认 `Button:hover` 生效。
    而 `Button.key.op`（优先级 21）和 `Button.equals`（优先级 11，但排在默认主题之后）显式设置了
    `background-color`，悬停时仍是它们胜出，覆盖了 `Button:hover` —— 属于本示例 `.fstyle` 漏写
    `:hover` / `:active` 规则，不是框架缺陷（框架的 `:hover` 状态与级联按 CSS 子集规则正常工作）。
  - 默认主题本身有个小缺口：`Button.danger` 排在 `Button:hover` 之后且没有 `Button.danger:hover`
    （`Button.primary` 有 hover 但没有 `:active`），导致 danger/primary 按钮（如「清空」）的悬停/按下态
    被同权重的基色规则覆盖。
- **修复**：
  - `src/calc_demo.fstyle`：补全 `Button.key:hover/:active`、`Button.key.op:hover/:active`、
    `Button.equals:hover/:active`。
  - FastUI `src/core/style.cpp` 默认主题：补 `Button.danger:hover/:active` 与 `Button.primary:active`；
    回归测试 `tests/test_main.cpp::test_style`（danger/primary 的 hover/active 背景与常态不同）。
  - 回归测试 `tests/calc_demo_test.cpp::test_styles_and_paint`：鼠标移入数字键/运算符键/等号键后
    `style().background` 均发生变化。
