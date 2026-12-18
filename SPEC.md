# CalcDemo — 控件验证小项目规格（交给实现代理）

> 目的：用一个真实可运行的小应用（表达式计算器 + 历史记录 + 10 万行压测）快速验证第二批控件
> `Splitter` / `ScrollView` / `ListView` + `Model/View` 的集成、布局、事件、模型通知、dev/gen 一致性与热重载。
> 读本文件前先读仓库根 `AGENTS.md`（构建命令、约定、提交前检查清单）。

## 0. 你要交付什么

在 `examples/calc_demo/` 下实现 **CalcDemo** 并用测试暴露问题：

```
examples/calc_demo/
  SPEC.md            （本文件，勿改）
  CMakeLists.txt     （见 §2）
  calc_demo.fui      （界面，见 §3）
  calc_demo.fstyle   （样式，见 §4）
  calc_expr.h/.cpp   （纯 C++ 表达式求值器，见 §5）
  calc_model.h       （VirtualListModel：10 万行按需生成，见 §7）
  calc_app.h/.cpp    （控制器 CalcApp，见 §6）
  main.cpp           （App 主循环入口，见 §2）
  calc_demo_test.cpp （无窗口自动化验收测试，dev/gen 各编一份，见 §8）
```

**硬性要求**

1. 只使用已实现控件：`Window`、`Panel`（含 `wrap`）、`Spacer`、`Label`、`Separator`、`ProgressBar`、`StatusBar`、`Button`、`CheckBox`、`TextBox`、`Splitter`、`ScrollView`、`ListView`。不要使用 `Grid`/`ComboBox`/`Slider` 等未实现控件。
2. 应用代码只使用生成类 `fui::ui::CalcDemoUI` 的接口（成员指针 + 回调 + 控件方法），**不得**直接调用 `detail::attach_ui_file` / `load_ui`；这样 dev/gen 才能无缝切换。
3. 同一份 `calc_app.cpp` / `calc_demo_test.cpp` 在 `MODE dev` 与 `MODE gen` 下都要编译通过、行为一致。
4. 框架的 bug 要暴露出来：如果发现框架缺陷阻塞实现，**不要静默绕开**——在 `examples/calc_demo/KNOWN_ISSUES.md` 记录现象、最小复现；能修则修复并在 `tests/test_main.cpp` 加回归测试（修框架代码时遵守 AGENTS.md，dev/release 全测）。无法确认是框架问题还是应用问题的，先看 `docs/controls/{Splitter,ScrollView,ListView}.md` 的“实现记录”。
5. 若需改动 `.fui` / `.fstyle` / C++ 里的 id，保持 §3 的 id 表不变（测试直接按 id 访问成员）。

## 1. 为什么做这个项目（要暴露的问题）

- **Splitter**：嵌套（水平 mainSplit 内嵌垂直 rightSplit）、拖动/最小尺寸/`Esc` 取消、`set_sizes` 在热重载后恢复、窗口缩小时 flex 重算。
- **ScrollView**：内容溢出时的滚轮、滚动条命中优先（盖在子控件上）、`scroll_to_widget`、`auto` 滚动条显隐、禁用/边界。
- **ListView + Model**：虚拟化（10 万行只查询可见行，用 `text()` 调用计数做确定性断言）、`set_model` 切换模型时监听者退订/订阅、`append` 保持选择与滚动、`clear`（`notify_reset`）清空选择/滚动并显示 `empty-text`、单双击/右键/键盘/增量搜索、overlay 滚动条拖动。
- **双模式与热重载**：dev/gen 样式与行为一致；热重载重建控件树后由 `onReloaded` 重新 `wire()` 恢复模型/表达式/分隔条尺寸；重载失败保留旧界面。
- **布局**：`Panel wrap` 键盘按钮网格、`flex="1"` 列表在纵向 Splitter 内撑满、根 Panel 填满窗口。

## 2. 构建集成

根 `CMakeLists.txt` 末尾（`endif()` 之后，`enable_testing()` 已在 `FUI_BUILD_TESTS` 块里调用）追加：

```cmake
# 示例 / 验证项目
option(FUI_BUILD_EXAMPLES "Build example apps under examples/" ON)
if (FUI_BUILD_EXAMPLES AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/examples/calc_demo/CMakeLists.txt")
    add_subdirectory(examples/calc_demo)
endif()
```

`examples/calc_demo/CMakeLists.txt`（目标名与测试名固定）：

```cmake
# 应用可执行文件：MODE 跟随 FUI_DEV_UI（dev 运行时解析 + 热重载；release 纯代码生成）
add_executable(fui_calc_demo main.cpp calc_expr.cpp calc_app.cpp)
fui_add_ui(fui_calc_demo FUI calc_demo.fui STYLE calc_demo.fstyle)
target_include_directories(fui_calc_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(fui_calc_demo PRIVATE fui_app fui_core ${FUI_RENDER_BACKEND_TARGET})
add_custom_command(TARGET fui_calc_demo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:SDL3::SDL3>" "$<TARGET_FILE_DIR:fui_calc_demo>")

if (FUI_BUILD_TESTS)
    # 同一份测试 + 控制器代码分别链接 dev / gen 生成实现（不需要 OS 窗口，不链接 fui_app）
    add_executable(fui_calc_demo_test_dev calc_demo_test.cpp calc_expr.cpp calc_app.cpp)
    fui_add_ui(fui_calc_demo_test_dev FUI calc_demo.fui STYLE calc_demo.fstyle MODE dev)
    target_include_directories(fui_calc_demo_test_dev PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(fui_calc_demo_test_dev PRIVATE fui_core)
    add_test(NAME fui_calc_demo_test_dev COMMAND fui_calc_demo_test_dev)

    add_executable(fui_calc_demo_test_gen calc_demo_test.cpp calc_expr.cpp calc_app.cpp)
    fui_add_ui(fui_calc_demo_test_gen FUI calc_demo.fui STYLE calc_demo.fstyle MODE gen)
    target_include_directories(fui_calc_demo_test_gen PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(fui_calc_demo_test_gen PRIVATE fui_core)
    add_test(NAME fui_calc_demo_test_gen COMMAND fui_calc_demo_test_gen)
endif()
```

`main.cpp`：`CalcApp app; if (!app.init()) return 1; fui::App osApp; if (!osApp.open(app.window())) return 1; return osApp.run();`（可选先调用 `fui::check_runtime_environment()`）。`main.cpp` 是唯一 include `fui/app.h` 的文件（`fui/fui.h` 已聚合它）。

完成后的测试总数应为 **11**（原 9 个 + `fui_calc_demo_test_dev` + `fui_calc_demo_test_gen`），dev 与 release 两个 preset 都要全过。

## 3. 界面 `calc_demo.fui`（参考骨架，属性名必须合法）

生成类：`fui::ui::CalcDemoUI`（文件 stem `calc_demo` → `CalcDemoUI`）。**id 即生成类成员名**，不要与 `Window`/`Widget` 方法同名（如 `title`、`width`、`paint`、`visible` 等）。

```xml
<?xml version="1.0" encoding="utf-8"?>
<Window title="FastUI Calc Demo" width="780" height="500" min-width="600" min-height="420">
  <Panel id="root" layout="column">
    <Panel id="toolbar" layout="row" align="center" padding="10 12" gap="8">
      <Label id="display" class="display" text="0" align="right" ellipsis="true" flex="1"/>
      <Button id="btnTipEnd" text="帮助到底部" width="120"/>
    </Panel>
    <Splitter id="mainSplit" flex="1" orientation="horizontal" handle-size="5" min-child-size="180">
      <Panel id="leftPane" layout="column" gap="8" padding="12" width="340">
        <TextBox id="expr" placeholder="输入表达式，回车计算，如 (1+2)*3"/>
        <Label id="lblResult" class="result" text="= —" ellipsis="true"/>
        <Panel id="keypad" layout="row" wrap="true" gap="6">
          <!-- 每行 4 个：4*72 + 3*6 = 306 ≤ 340-24=316；左面板宽度改变时自动换行 -->
          <Button id="kClear" class="key op" text="C" width="72" height="34"/>
          <Button id="kBack"  class="key op" text="←" width="72" height="34"/>
          <Button id="kLParen" class="key op" text="(" width="72" height="34"/>
          <Button id="kRParen" class="key op" text=")" width="72" height="34"/>
          <Button id="k7" class="key" text="7" width="72" height="34"/>
          <Button id="k8" class="key" text="8" width="72" height="34"/>
          <Button id="k9" class="key" text="9" width="72" height="34"/>
          <Button id="kDiv" class="key op" text="/" width="72" height="34"/>
          <Button id="k4" class="key" text="4" width="72" height="34"/>
          <Button id="k5" class="key" text="5" width="72" height="34"/>
          <Button id="k6" class="key" text="6" width="72" height="34"/>
          <Button id="kMul" class="key op" text="*" width="72" height="34"/>
          <Button id="k1" class="key" text="1" width="72" height="34"/>
          <Button id="k2" class="key" text="2" width="72" height="34"/>
          <Button id="k3" class="key" text="3" width="72" height="34"/>
          <Button id="kSub" class="key op" text="-" width="72" height="34"/>
          <Button id="k0" class="key" text="0" width="72" height="34"/>
          <Button id="kDot" class="key" text="." width="72" height="34"/>
          <Button id="kEqual" class="key equals" text="=" variant="primary" width="72" height="34"/>
          <Button id="kAdd" class="key op" text="+" width="72" height="34"/>
        </Panel>
        <Spacer flex="1"/>
        <Label id="lblHint" class="hint" wrap="true"
               text="按键或直接输入表达式；单击历史行回填，双击/回车重新计算；右键历史查看回调。"/>
      </Panel>
      <Splitter id="rightSplit" flex="1" orientation="vertical" handle-size="5" min-child-size="80">
        <Panel id="historyPane" layout="column" gap="6" padding="8" flex="1">
          <Panel id="historyHeader" layout="row" align="center" gap="8">
            <Label id="lblHistory" class="section" text="历史记录"/>
            <Spacer flex="1"/>
            <Button id="btnStress" text="压测 10 万行" toggle="true"/>
            <Button id="btnClear" text="清空" variant="danger"/>
          </Panel>
          <ListView id="history" flex="1" item-height="26" selection-mode="single"
                    empty-text="暂无历史，先算一笔吧"/>
        </Panel>
        <ScrollView id="helpScroll" height="160" scroll-y="true" scrollbar="auto">
          <Panel id="helpContent" layout="column" gap="4" padding="8">
            <Label id="tip0" class="section" text="使用说明 / 验证清单"/>
            <Label id="tip1" text="1) 点击按键或输入表达式，回车或等号计算。"/>
            <Label id="tip2" text="2) 结果自动追加到上方历史列表（ListView + SimpleListModel）。"/>
            <Label id="tip3" text="3) 单击历史行回填表达式；双击或按 Enter 重新计算。"/>
            <Label id="tip4" text="4) 历史列表支持方向键 / PageUp / PageDown / Home / End。"/>
            <Label id="tip5" text="5) 在列表中直接键入字母可增量搜索行首（300ms 内连续输入）。"/>
            <Label id="tip6" text="6) 右键历史行或空白区，状态栏显示回调结果。"/>
            <Label id="tip7" text="7) 拖动两条分隔条调整布局；拖动中按 Esc 取消并恢复。"/>
            <Label id="tip8" text="8) 点击「压测 10 万行」切换虚拟列表模型，滚动应保持流畅。"/>
            <Label id="tip9" text="9) 本区域可滚动：滚轮、右侧滚动条拖动或点轨道翻页。"/>
            <Label id="tip10" text="10) 点击顶部「帮助到底部」按钮把最后一行滚入视口（scroll_to_widget）。"/>
            <Label id="tipLast" class="hint" text="— 帮助到底了 —"/>
          </Panel>
        </ScrollView>
      </Splitter>
    </Splitter>
    <StatusBar id="status" message="就绪"/>
  </Panel>
</Window>
```

布局要点（不要改坏）：

- 根 `Panel#root` 为 column，`mainSplit flex="1"` + `StatusBar` 使根面板撑满窗口高度；`toolbar` 自适应高度。
- `leftPane width="340"` 是 mainSplit 的初始基准宽度；`rightSplit flex="1"` 吃剩余宽度。
- `historyPane flex="1"` + `helpScroll height="160"` 是 rightSplit 的初始垂直分配（history 拿剩余）。
- `Panel wrap` 键盘网格每行 4 个按钮（固定 72×34）。

## 4. 样式 `calc_demo.fstyle`

只能用现有样式属性：`color`、`background-color`、`border-color`、`border-width`、`border-radius`、`font-size`、`font-weight`、`padding`、`placeholder-color`、`selection-background`、`opacity`、`icon-size`、`icon-color`、`icon-fit`、`background-image`、`background-fit`。
选择器仅支持类型 / `.class` / `#id` / `:hover :active :focus :disabled :checked :selected :readonly`（**无后代选择器**；`width/height` 不是样式属性，写在 `.fui` 属性里）。参考：

```css
:root {
  --demo-bg: #1b1c20;
  --demo-panel: #22242a;
  --demo-accent: #4f8ff7;
  --demo-dim: #8b929c;
}
Window { background-color: $demo-bg; }
Panel#root { background-color: $demo-bg; }
Panel#toolbar { background-color: $demo-panel; }
Panel#leftPane { background-color: $demo-panel; }
Panel#historyPane { background-color: $demo-panel; }
Panel#helpContent { background-color: #1d1f24; }
Label.display { color: #ffffff; font-size: 24; font-weight: 700; }
Label.result { color: $demo-accent; font-size: 16; font-weight: 600; }
Label.section { color: #ffffff; font-size: 13; font-weight: 700; }
Label.hint { color: $demo-dim; font-size: 12; }
Button.key { padding: 0 6; border-radius: 5; font-size: 14; }
Button.key.op { background-color: #2c3038; }
Button.equals { background-color: $demo-accent; }
ListView { background-color: #181a1e; selection-background: $demo-accent; }
ScrollView { background-color: #181a1e; }
```

（可按喜好增删，但至少保留 `.display` / `.result` / `.hint` 三处字体/颜色差异，测试会抽检 dev/gen 样式一致。）

## 5. `calc_expr.h/.cpp`：表达式求值器

纯 C++，不依赖 FastUI。接口：

```cpp
namespace calc {
struct EvalResult {
    bool ok = false;
    double value = 0.0;
    std::string error;   // 中文错误信息；ok==true 时为空
};
EvalResult eval(std::string_view expr);
std::string format_number(double v);  // 见下
}
```

语法（递归下降，跳过空白）：

- `expr := term (('+' | '-') term)*`
- `term := factor (('*' | '/') factor)*`
- `factor := ('+' | '-') factor | number | '(' expr ')'`
- `number := digits ['.' digits] | '.' digits`（不支持科学计数法；不支持 `%` 等）。数字用 `std::strtod` 解析，保证 `0.1+0.2` 精度。
- 左结合；`-` 作一元负号；不允许隐式乘法（`2(3)` 报错）。

错误信息（测试按子串检查）：

| 情况 | error |
|---|---|
| 空串或全空白 | `表达式为空` |
| 非法字符 | `无效字符` |
| 期望数字/左括号但遇到其他（如 `2+`、`1+*2`、`()`） | `表达式不完整` |
| 多余字符（如 `1 2`、`2)`） | `多余的输入` |
| 括号未闭合或多余的 `)` | `括号不匹配` |
| 除以 0 | `除数不能为零` |
| 结果非有限（溢出） | `结果超出范围` |

`format_number(double v)`：

- `|v| < 1e-12` → `"0"`；
- 若 `fabs(v - round(v)) < 1e-9` 且 `fabs(v) < 1e15` → 整数文本（`llround`，带负号）；
- 否则 `snprintf("%.10g", v)`（例：`10/4` → `"2.5"`，`0.1+0.2` → `"0.3"`，`1/3` → `"0.3333333333"`）。

## 6. `CalcApp` 控制器（`calc_app.h/.cpp`）

```cpp
class CalcApp {
public:
    CalcApp();
    ~CalcApp();                              // ui_ 析构 → ListView 自动从模型退订
    bool init();                             // create() + wire()；生成类构造抛异常/成员缺失时返回 false（捕获异常）

    fui::Window& window() { return *ui_; }
    fui::ui::CalcDemoUI* ui() { return ui_.get(); }

    // 供测试读取的状态/模型访问器
    const std::string& expr_text() const;
    bool stress_mode() const;
    const std::shared_ptr<fui::SimpleListModel>& history_model() const;
    const std::shared_ptr<fui::VirtualListModel>& stress_model() const;

private:
    void wire();                             // 挂回调 + 恢复状态（init 与 onReloaded 共用，必须幂等）
    void set_expr(std::string text);
    void press_token(std::string_view token);
    void evaluate();
    ...
};
```

**成员析构顺序（重要）**：`ui_` 必须在 `history_model_` / `stress_model_` 之前析构——否则 `ListView` 析构时会对已销毁的模型调用 `remove_listener`（悬空指针）。做法：模型成员先声明、`ui_` 最后声明，或在 `~CalcApp()` 里先 `ui_.reset()`。测试 §8.8 会检查这一点。

启动状态：

- `history_model_` 初始种子 3 条：`"2 + 2 = 4"`、`"6 * 7 = 42"`、`"(1 + 2) * 3 = 9"`（格式统一 `"<表达式> = <结果>"`）。
- `stress_model_`：`VirtualListModel`，`count() == 100000`（常量 `kStressRows`）。
- `expr_text_` 初始空；`stress_mode_` 初始 false；`saved_main_sizes_` / `saved_right_sizes_` 为空。

`wire()`（init 时调用一次；`onReloaded` 时再次调用）执行：

1. `ui_->history->set_model(stress_mode_ ? stress_model_ : history_model_)`。
2. `ui_->btnStress->set_checked(stress_mode_)`。
3. 恢复表达式：`ui_->expr->set_text(expr_text_)`、`ui_->display->set_text(expr_text_.empty() ? "0" : expr_text_)`。
4. 若 `saved_main_sizes_.size() == 2` → `ui_->mainSplit->set_sizes(saved_main_sizes_)`；`saved_right_sizes_` 同理 → `ui_->rightSplit->set_sizes(...)`。
5. 挂接所有回调（见下表；直接整体重新赋值即可）；并设置 `ui_->onReloaded = [this] { wire(); };`。
6. 状态栏设为 `就绪`（重载后同样）。

动作与回调行为（状态栏文案是测试断言的一部分，必须逐字一致）：

| 触发 | 行为 | `status->set_message(...)` |
|---|---|---|
| `btnStress` 的 `onCheckedChanged(true)` | `stress_mode_ = true`；`history->set_model(stress_model_)` | `压测模式：100000 行虚拟列表` |
| `btnStress` 的 `onCheckedChanged(false)` | `stress_mode_ = false`；`history->set_model(history_model_)` | `已恢复历史记录` |
| `btnClear` 的 `onClick` | `history_model_->clear()` | `历史已清空` |
| `btnTipEnd` 的 `onClick` | `helpScroll->scroll_to_widget(ui_->tipLast)` | 由 `helpScroll` 的 `onScrolled` 负责 |
| `expr` 的 `onTextChanged(s)` | `expr_text_ = s`；`display` 设为 `s.empty() ? "0" : s` | 不改 |
| `expr` 的 `onSubmit(_)` | `evaluate()` | 见下 |
| 按键按钮（`k0`..`k9`、`kAdd`、`kSub`、`kMul`、`kDiv`、`kLParen`、`kRParen`、`kDot`） | `press_token(按钮文本)`：追加到 `expr_text_` 并 `set_expr(...)` | 不改 |
| `kClear` | `press_token("C")`：`set_expr("")` | 不改 |
| `kBack` | `press_token("←")`：用 `fui::utf8PrevBoundary(expr_text_, expr_text_.size())` 删最后一个码点后 `set_expr` | 不改 |
| `kEqual` | `press_token("=")`：`evaluate()` | 见下 |
| `history` 的 `onSelectionChanged(rows)` | 非空且**非压测**：取 `rows[0]`，从 `history_model_->text(row)` 取 `" = "` 之前的部分 `set_expr(表达式)`（不计算）；非空且**压测模式**：只更新状态，不改表达式；空：无操作 | 非空 `已选中行 <row>`；空 `未选中` |
| `history` 的 `onActivated(row)` | 若 `stress_mode_`：不计算；否则：取该行表达式 `set_expr` 后立即 `evaluate()` | 压测模式 `压测行 <row>`；正常由 `evaluate()` 设置 |
| `history` 的 `onContextMenuRequested(row, pos)` | 无其它副作用 | `row >= 0` → `右键菜单：行 <row>`；`row < 0` → `右键菜单：空白区域` |
| `history` 的 `onScrolled(top)` | 无 | `历史滚动：<整数 top>`（`snprintf("%.0f")`） |
| `helpScroll` 的 `onScrolled(x, y)` | 无 | `帮助滚动：<整数 y>` |
| `mainSplit` 的 `onDragEnd(h)` | `saved_main_sizes_ = mainSplit->sizes()` | 不改 |
| `rightSplit` 的 `onDragEnd(h)` | `saved_right_sizes_ = rightSplit->sizes()` | 不改 |

`set_expr(text)`：`expr_text_ = text; ui_->expr->set_text(expr_text_); ui_->display->set_text(expr_text_.empty() ? "0" : expr_text_);`（`set_text` 不触发 `onTextChanged`）。

`evaluate()`：

1. 若 `expr_text_` 为空：`lblResult = "错误：表达式为空"`；status 同文案（`错误：表达式为空`）；返回。
2. `calc::eval(expr_text_)` 失败：`lblResult = "错误：" + error`；status 同文案；不追加历史；返回。
3. 成功：`result = calc::format_number(value)`；`lblResult = "= " + result`；`line = expr_text_ + " = " + result`；`history_model_->append(line)`；若当前非压测模式：`history->scroll_to_row(history_model_->count() - 1, fui::ScrollAlign::End)`；status `已计算：<line>`。

（计算始终写入 `history_model_`，即使当前 ListView 显示的是压测模型；切回后可见。）

`button` 绑定可用一个小 lambda/循环把 token→按钮成员映射起来。

## 7. `VirtualListModel`（`calc_model.h`）

```cpp
class VirtualListModel final : public fui::ListModel {
public:
    static constexpr int kRows = 100000;
    int count() const override { return kRows; }
    std::string text(int row) const override {
        ++text_calls_;   // mutable std::size_t
        return "Row " + std::to_string(row) + " — 虚拟化按需生成";
    }
    mutable std::size_t text_calls_ = 0;   // 测试用：统计 text() 调用次数
};
```

要求：`count()` 恒定 100000（不分配 10 万个字符串）；布局/绘制/滚动过程中不得遍历全部行。

## 8. 自动化验收测试 `calc_demo_test.cpp`

无 OS 窗口：`CalcApp app; CHECK(app.init());`，`app.window().layout_now()`；事件用 `window.dispatch_event(e)` 模拟（辅助函数可照抄 `tests/ui_app_test.cpp` 的 `click / type_text / press_key`，再补一个按坐标点击的版本）。使用 `CHECK` / `CHECK_NEAR` 风格，输出 `calc_demo_test: N checks, M failures`，失败返回 1。**至少覆盖以下断言**（可按需补充）：

1. **生成类与初始布局**
   - `init()` 成功；`ui->mainSplit/rightSplit/expr/display/lblResult/history/helpScroll/btnStress/btnClear/kEqual/btnTipEnd/tipLast/status` 等成员均非空。
   - 窗口 780×500；`status->window_rect().bottom() ≈ 500`；`root` 填满 780×500。
   - `leftPane->window_rect().w ≈ 340`；`rightSplit->window_rect().x ≈ leftPane.right() + 5`；`mainSplit` 高度 > 350。
   - `history->window_rect().h > 150`；`helpScroll->window_rect().h ≈ 160`（±1，初始 height 属性）。
   - `keypad` 内按钮按 4 列换行：`k7` 与 `k8` 的 y 相同、`kDiv` 与 `k7` 同一行；`k0` 在下一行（`k0.y ≈ k1.y + 34 + 6`）。
2. **样式 dev/gen 一致抽检**：`display` 的 `style().fontSize ≈ 24`、`fontWeight == 700`；`lblResult` 颜色与 `display` 不同；`lblHint` 字号 ≈ 12。绘制 `DrawList dl; ui->paint_now(dl); CHECK(!dl.commands().empty());`
3. **求值器**（直接测 `calc::eval` / `format_number`）：`1+2*3`=7、`(1+2)*3`=9、`10/4`→`"2.5"`、`0.1+0.2`→`"0.3"`、`-3+5`=2、` 7 `=7、`1/0` 失败且 error 含 `除数`、`2+` 失败、`abc` 失败、`(1+2` 失败、`1 2` 失败。
4. **键盘按钮输入与计算**：依次 `click(k1)`、`click(k2)`、`click(kAdd)`、`click(k3)` → `expr->text()=="12+3"`、`display->text()=="12+3"`；`click(kEqual)` → `lblResult->text()=="= 15"`，`history_model()->count()==4`（3 条种子 + 1），最后一条 `"12+3 = 15"`，`history->model() == history_model()`，`history->visible_range().second == 3`（追加后自动滚到底，行 3 可见），status 含 `已计算`。
   - `click(kBack)` 后表达式少最后一个字符；`click(kClear)` 后 `expr->text().empty()` 且 `display->text()=="0"`。
5. **TextBox 输入 + Enter**：点击 `expr`（焦点在它）→ `type_text("6*7")` → `press_key(Enter)` → 结果 `"= 42"`，历史再 +1；`expr->text()` 同步为 `"6*7"`。再按 `kClear`，然后依次 `click(k2)`、`click(kAdd)`、`click(kEqual)`（表达式 `"2+"`）→ `lblResult` 以 `"错误："` 开头、历史条数不变、status 以 `"错误："` 开头。
6. **历史交互**：清到只剩种子 3 条（重新 `init` 或直接使用新 `CalcApp` 第二个实例更干净；确保同一测试里模型隔离）。
   - 单击行 0：`history->selection() == {0}`；`expr->text()=="2 + 2"`；status `已选中行 0`。
   - 立即再次点击行 0（400ms 内）：触发激活 → 历史 +1，最后一条 `"2 + 2 = 4"`；status 含 `已计算`。
   - 点击行 1，然后对 `ListView` 发 `Key::Enter`：激活行 1 → 历史 +1，最后一条 `"6 * 7 = 42"`。
   - 键盘导航：点击行 0 后按 `Down` → `selection()=={1}`，`expr->text()=="6 * 7"`；`End` → 选中最后一行。
   - 右键行 1：status `右键菜单：行 1`；右键列表下方空白区（`y = history.window_rect().bottom() - 8`，行数少时命中 `row=-1`）：status `右键菜单：空白区域`。
   - 滚轮：列表内容 3 行不溢出时不滚动；给 `history_model_->append` 追加若干条（例如再 append 12 条）使总高超过列表高度；发送 `MouseWheel`（`wheel={0,1}`，pos 在列表中心）→ `history->scroll_top() ≈ 78`（3 行），status 变为 `历史滚动：78`。
   - `btnClear` 点击 → `history_model()->count()==0`、`history->visible_range() == {0,-1}`、status `历史已清空`；此时 `DrawList` 绘制不崩溃（空态 `empty-text`）。
7. **压测 / 模型切换 / 虚拟化**
   - 点击 `btnStress` → `stress_mode()==true`、`history->model() == stress_model()`、`history_model()->listener_count()==0`、`stress_model()->listener_count()==1`、status `压测模式：100000 行虚拟列表`。
   - `layout_now()`；`stress_model()->text_calls_ = 0;` 然后 `paint_now(dl)`：`CHECK(stress_model()->text_calls_ > 0 && stress_model()->text_calls_ <= 40)`（只查询可见行）；`visible_range().first == 0`，`last` 在 5..12 之间。
   - `history->scroll_to_row(99999, fui::ScrollAlign::End)` → `visible_range().second == 99999`、`scroll_top() > 0`。
   - 压测模式下点一下列表使其聚焦，再按 `End` / 方向键：`focus_row()` 变化、`visible_range` 合法，表达式 `expr->text()` 不被改动（压测模式的选择回调不识别历史行）。
   - 再次点击 `btnStress`（取消 toggle）→ `stress_mode()==false`、`history->model() == history_model()`、`history_model()->listener_count()==1`、`stress_model()->listener_count()==0`、status `已恢复历史记录`；ListView 被 `set_model` 重置（`scroll_top()==0`、选择为空）。
8. **监听者生命周期**：在独立作用域 `{ auto m = std::make_shared<SimpleListModel>(); ... }` 或者直接检查 `app.history_model()->listener_count()==1`；`CalcApp` 析构后（把 `app` 放在内层作用域，外面保留 `auto hm = app.history_model();`）`CHECK(hm->listener_count() == 0)`（ListView 析构自动退订，热重载不泄漏监听者）。
9. **Splitter**
   - 拖动 `mainSplit` 的 handle：按下点取 `x = leftPane->window_rect().right() + 2.5`（handle 宽 5），`y = mainSplit` 中部；`MouseDown` → `MouseMove` 向右 +60 → `MouseUp`。`layout_now()` 后 `leftPane->window_rect().w` 比原来多约 60（±1），`rightSplit` 宽度相应减少；`saved_main_sizes` 变化可通过再次检查 `mainSplit->sizes()[0]` 与原值差 ≈ +60。
   - 拖动 + 按 `Esc`：`MouseDown` → `MouseMove` +80 → `KeyDown(Escape)`（点击 handle 会让 Splitter 获得焦点）→ `MouseUp`；`layout_now()` 后尺寸恢复到拖动前（±1）。
   - 拖动 `rightSplit` 的 handle 向下 +40：`helpScroll->window_rect().h` 减少约 40（不得小于 80）；反向拖回（可拖动超过起点）并验证约束。
   - 最小限制：把 `mainSplit` handle 拖到极端（如 x 到窗口左侧）→ `leftPane` 宽 ≈ 180（`min-child-size`）；反向拖立即可恢复。
   - 窗口缩放：`app.window().set_size(600, 420); layout_now();` 所有子项仍在窗口内，`leftPane` 宽在 [180, 415] 内，`helpScroll` 高 ≥ 80。
10. **ScrollView**
    - `helpScroll->content_size().h > helpScroll->viewport_size().h`（内容溢出）。
    - 鼠标移到 `helpScroll` 中部并滚轮 `wheel={0,1}` → `scroll_y_offset() ≈ 48`；status 变为 `帮助滚动：48`（后续滚动会覆盖，可在滚动后立即检查）。
    - 点击 `btnTipEnd`（位于顶部 toolbar，始终可见）→ `scroll_y_offset() > 0`，`tipLast->window_rect()` 完整落在 `helpScroll` 视口矩形内（`top >= view.top && bottom <= view.bottom`）。
    - `helpScroll->scroll_to(0, 0)` 后 `tipLast` 不可见；然后拖动 `helpScroll` 右侧滚动条（x 取 `helpScroll->window_rect().right() - 3`，y 取视口顶部 + 4 → 拖到 +40）：`scroll_y_offset()` 增大（命中优先于内容子控件）。

> 测试注意：两个 `CalcApp` 实例不要同时用于同一断言上下文；单次双击判定窗口是 400ms（真实时钟），测试里的两次连续 `dispatch_event` 会落在窗口内，不要在两个点击之间插入耗时操作。
> 状态栏文案断言用 `==` 或 `find(...)` 均可，但表中文案要严格实现。

## 9. 手工验证清单（实现代理完成自动化后逐条跑一遍）

1. `scripts\build.cmd dev` 与 `scripts\build.cmd release` 均 **11/11** 通过。
2. `build\dev\fui_preview.exe --check examples\calc_demo\calc_demo.fui` 输出 OK。
3. 运行 `build\dev\examples\calc_demo\fui_calc_demo.exe`（路径以实际构建目录为准）：
   - 界面布局正常：左侧键盘 4×5、右侧历史 + 帮助区、底部状态栏；缩放/最大化窗口布局不重叠、不跑出窗口。
   - 点击按键计算 `12+3=`，历史出现 `12+3 = 15` 并自动滚到最新；键盘输入表达式回车同样生效。
   - 点击/双击/右键历史、方向键/PageUp/PageDown/Home/End 导航正常；增量搜索（先在列表上点一下使其聚焦，再快速键入 `6`）跳到 `6 * 7 = 42`。
   - 拖动两条分隔条流畅跟手；Esc 取消恢复；拖动左侧到底停在 180 附近且反向立即恢复；右侧帮助区最小 80。
   - 帮助区滚轮、滚动条拖动、点轨道翻页；点击「滚到最后一行」把 `— 帮助到底了 —` 滚入视野。
   - 点击「压测 10 万行」：瞬间切换、滚动/滚轮/拖动/键盘无明显卡顿；再点一次恢复历史。
   - 「清空」后显示空态提示 `暂无历史，先算一笔吧`。
4. **热重载（仅 dev 构建）**：
   - 应用运行中先算几笔、拖动一次分隔条、保持某个表达式在输入框。
   - 修改 `calc_demo.fstyle`（如改 `Label.display` 颜色）保存 → ~0.5s 内界面刷新；历史条目、输入框表达式、分隔条尺寸仍在；`status` 回到 `就绪`。
   - 修改 `calc_demo.fui`（如改 `lblHint` 文案）保存 → 新文案生效、状态保留。
   - 故意写坏 XML（删掉 `</Panel>`）保存 → 终端/输出有诊断，旧界面仍可用；改回后恢复。
   - 取消压测 toggle 状态后重载：按钮 `checked` 与列表模型应与 `stress_mode_` 一致（`wire()` 恢复）。
5. 运行 release 构建 exe：功能同上（热重载无效属预期）。
6. `git status` 不残留测试临时文件；若 schema 未变，`docs/controls.md` 无需重新生成。

## 10. 已知框架限制（按此设计，不要当 bug 修）

- **没有 Grid 控件**：键盘用 `Panel layout="row" wrap="true"` + 固定 `width/height` 的 Button 实现 4 列网格。
- **没有子部件样式选择器**（`ListView .row`、`Splitter .handle`）：行的选中/悬停/文字颜色由 `ListView` 自身计算样式（`selection-background`、`color`、`border-color`）决定；分隔条用 `border-color`（常态）/`selection-background`（悬停、拖动）。不要尝试写后代选择器（样式解析器会诊断/忽略）。
- **没有 Menu/Tooltip/Dialog 控件**：右键只用 `onContextMenuRequested` 更新状态栏；悬停提示不渲染，不要依赖 `tooltip` 属性做验收。
- **Button 不可获得键盘焦点**（`accepts_focus()==false`），Tab 焦点顺序只在 TextBox、Splitter（含嵌套）、ListView 之间循环；手柄的 Esc/方向键依赖点击 handle 后 Splitter 获得焦点。
- **热重载会重建整棵控件树**：C++ 里挂在旧控件上的回调、ListView 的 model、Splitter 的尺寸全部丢失，必须在 `onReloaded` 里 `wire()` 恢复（这正是本项目要验证的点）。
- **`ListView::set_model` 会重置滚动与选择**（压测切换后回到顶部）；`SimpleListModel` 是值语义字符串表，10 万行压测必须用自定义 `VirtualListModel`（按需 `text(row)`），否则违背虚拟化测试意图。
- **`ListView` 高度默认 `min(count*行高, 可用高)`**：历史列表靠 `flex="1"` 撑满；行数少时下方空白区域仍在（因为父容器给了完整高度），右键空白区测试依赖这一点。
- 中文源码文件必须 UTF-8；`.fui` 可带/不带 BOM（解析器已容错）。

## 11. 完成后更新文档

- `AGENTS.md`：§7 当前状态补一行 CalcDemo 示例；§3 与 §8 的测试数量 9→11（并在 README 同步）。
- `README.md`：示例文件列表补 `examples/calc_demo/`（含 `SPEC.md`），说明 `fui_calc_demo` 目标与验证范围。
- 如框架有改动：对应 `docs/controls/*.md` 实现记录 + `tests/test_main.cpp` 回归测试 + dev/release 全部测试。
- 发现但未修的问题写入 `examples/calc_demo/KNOWN_ISSUES.md`。
