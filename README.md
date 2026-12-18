# FastUI CalcDemo

基于 [FastUI](https://github.com/Way-Onehh/FastUI) 的表达式计算器示例（独立示例工程，遵循 `FastUI/examples/PROJECT_FORMAT.md`）：

- 表达式求值：递归下降解析（`+ - * /`、一元正负号、括号、小数），纯 C++ 实现与 UI 解耦
- 按键网格：`Panel layout="row" wrap="true"` 4×5 键盘 + `TextBox` 输入（回车计算）
- 历史记录：`ListView` + `SimpleListModel`（单击回填、双击/Enter 重算、右键回调、方向键/Home/End 导航、增量搜索）
- 10 万行压测：`VirtualListModel` 按需生成，验证 `ListView` 虚拟化（只查询可见行）；压测模式下点「清空」会退出压测并回到已清空的历史列表（显示空态提示）
- 布局与交互：`Splitter` 嵌套（拖动 / Esc 取消 / 最小尺寸 / set_sizes）、`ScrollView`（滚轮 / 滚动条拖动 / `scroll_to_widget`）、键盘 `Panel wrap`（`max-width="316"` 保持 4 列，窄于 316 时自动换行）
- 双模式：`.fui` / `.fstyle` 经 `fui_add_ui` 生成，dev（运行时解析 + 热重载）与 release（纯代码生成）共用同一份代码；`onReloaded` 恢复模型/表达式/分隔条尺寸
- 运行时自检：启动时检查 `SDL3.dll`、`vulkan-1.dll`

## 使用的控件 / 特性

`Window`、`Panel`（含 `wrap`）、`Spacer`、`Label`、`StatusBar`、`Button`（toggle / primary / danger）、`TextBox`、`Splitter`、`ScrollView`、`ListView` + `ListModel` / `SimpleListModel` / 自定义 `VirtualListModel`、`fui_add_ui` 双模式代码生成、热重载（dev）。

## 依赖

- FastUI 源码：默认按 `-DFUI_DIR` > 环境变量 `FASTUI_DIR` > `../../` 或 `../../../`（位于 FastUI 仓库内 `examples/_extern/<name>` 按需检出时）> 同级 `../FastUI` 自动定位
- Visual Studio 2022 C++ 工具链 + CMake + Ninja
- Vulkan Runtime（`vulkan-1.dll`，随显卡驱动安装）
- `SDL3.dll`（构建后自动复制到 exe 同目录）

## 构建与运行

```bat
scripts\build.cmd dev          :: Debug 配置 + 构建 + ctest（FUI_DEV_UI=ON，运行时解析 + 热重载）
scripts\build.cmd release      :: Release 配置 + 构建 + ctest（FUI_DEV_UI=OFF，纯代码生成）
scripts\build.cmd dev stub     :: 可选：CPU 软件光栅化后端对照

build\dev\fui_calc_demo.exe
build\release\fui_calc_demo.exe
```

手工命令（等价）：

```bat
cmake --preset dev -DFUI_DIR=<FastUI 源码目录>
cmake --build --preset dev
ctest --preset dev --output-on-failure
```

离屏截图（无需窗口）：

```bat
build\release\fui_calc_demo.exe --screenshot out\calc_demo.bmp --size 780x500 --keys "12+3="
```

`--keys` 可用字符：`0-9 . + - * / ( ) = C B`（`C` 清空、`B` 退格，等价于依次点击对应键盘按钮）。

dev 构建下修改 `src/calc_demo.fstyle` 或 `src/calc_demo.fui` 保存后约 0.5 秒内热重载；故意写坏 XML 时保留旧界面并在终端输出诊断。

## 测试

`ctest` 运行两个无窗口测试（同一份 `tests/calc_demo_test.cpp` 分别链接 dev / gen 生成实现）：

- `fui_calc_demo_test_dev`：`MODE dev`（运行时解析 `.fui` / `.fstyle`）
- `fui_calc_demo_test_gen`：`MODE gen`（纯 C++ 生成）

覆盖：生成类与初始布局、样式抽检与绘制、求值器、键盘按钮输入与计算、TextBox 输入与错误路径、历史交互（单击/双击/Enter/键盘/右键/滚轮/清空）、压测与模型切换/虚拟化、监听者生命周期、`wire()` 幂等（模拟 `onReloaded`）、Splitter、ScrollView。

## 目录

```
CMakeLists.txt            独立工程根 CMake（定位 FastUI、fui_add_ui、应用与测试目标）
CMakePresets.json         dev / release 预设（Ninja；FUI_DEV_UI 随预设切换）
scripts/build.cmd         ASCII 批处理：vcvars64 → cmake preset → build → ctest
src/calc_demo.fui         界面描述（Window / Panel / Splitter / ScrollView / ListView）
src/calc_demo.fstyle      样式表
src/calc_expr.h/.cpp      纯 C++ 表达式求值器 + 数字格式化
src/calc_model.h          VirtualListModel（10 万行按需生成）
src/calc_app.h/.cpp       CalcApp 控制器（回调挂接、状态恢复、onReloaded 重挂）
src/main.cpp              入口（GUI / --screenshot / --size / --keys / 运行时自检）
tests/calc_demo_test.cpp  无窗口验收测试（dev/gen 共用，255 项检查）
SPEC.md                   原始验证规格（来自 FastUI 主仓库内置阶段，供对照参考）
KNOWN_ISSUES.md           开发中暴露的框架问题记录（均已修复并加回归测试）
```
