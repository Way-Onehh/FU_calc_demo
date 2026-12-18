// CalcDemo 无窗口自动化验收测试。
// 同一份测试分别以 MODE=dev（运行时解析）与 MODE=gen（代码生成）构建并运行。

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include <fui/fui.h>

#include "calc_app.h"
#include "calc_expr.h"

static int g_checks = 0;
static int g_fails = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_checks;                                                              \
        if (!(cond)) {                                                           \
            ++g_fails;                                                           \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                        \
    } while (0)

#define CHECK_NEAR(a, b, eps)                                                                                 \
    do {                                                                                                      \
        ++g_checks;                                                                                           \
        double va = static_cast<double>(a);                                                                   \
        double vb = static_cast<double>(b);                                                                   \
        if (std::fabs(va - vb) > (eps)) {                                                                     \
            ++g_fails;                                                                                        \
            std::fprintf(stderr, "FAIL %s:%d: %s (%.4f) != %s (%.4f)\n", __FILE__, __LINE__, #a, va, #b, vb); \
        }                                                                                                     \
    } while (0)

// ---------------------------------------------------------------------------
// 事件辅助
// ---------------------------------------------------------------------------
static void mouse_move(fui::Window& ui, fui::Vec2 p) {
    fui::Event e{};
    e.type = fui::EventType::MouseMove;
    e.pos = p;
    ui.dispatch_event(e);
}

static void mouse_down(fui::Window& ui, fui::Vec2 p, fui::MouseButton btn = fui::MouseButton::Left) {
    fui::Event e{};
    e.type = fui::EventType::MouseDown;
    e.button = btn;
    e.pos = p;
    ui.dispatch_event(e);
}

static void mouse_up(fui::Window& ui, fui::Vec2 p, fui::MouseButton btn = fui::MouseButton::Left) {
    fui::Event e{};
    e.type = fui::EventType::MouseUp;
    e.button = btn;
    e.pos = p;
    ui.dispatch_event(e);
}

static fui::Vec2 center_of(const fui::Rect& r) {
    return {r.x + r.w * 0.5f, r.y + r.h * 0.5f};
}

static void click_at(fui::Window& ui, fui::Vec2 p, fui::MouseButton btn = fui::MouseButton::Left) {
    mouse_move(ui, p);
    mouse_down(ui, p, btn);
    mouse_up(ui, p, btn);
}

static void click(fui::Window& ui, fui::Widget* w) {
    click_at(ui, center_of(w->window_rect()));
}

static void type_text(fui::Window& ui, const std::string& s) {
    fui::Event e{};
    e.type = fui::EventType::TextInput;
    e.text = s;
    ui.dispatch_event(e);
}

static void press_key(fui::Window& ui, fui::Key k, std::uint8_t mods = 0) {
    fui::Event e{};
    e.type = fui::EventType::KeyDown;
    e.key = k;
    e.mods = mods;
    ui.dispatch_event(e);
}

static void wheel_at(fui::Window& ui, fui::Vec2 p, float dy) {
    mouse_move(ui, p);
    fui::Event e{};
    e.type = fui::EventType::MouseWheel;
    e.pos = p;
    e.wheel = {0.0f, dy};
    ui.dispatch_event(e);
}

static void drag_mouse(fui::Window& ui, fui::Vec2 from, fui::Vec2 to) {
    mouse_move(ui, from);
    mouse_down(ui, from);
    mouse_move(ui, to);
    mouse_up(ui, to);
}

static fui::Rect row_rect(const fui::ListView& lv, int row) {
    const fui::Rect r = lv.window_rect();
    const float h = lv.item_height();
    return {r.x, r.y + static_cast<float>(row) * h - lv.scroll_top(), r.w, h};
}

static fui::Vec2 row_center(const fui::ListView& lv, int row) {
    const fui::Rect rr = row_rect(lv, row);
    return {rr.x + rr.w * 0.5f, rr.y + rr.h * 0.5f};
}

// ---------------------------------------------------------------------------
// 1. 生成类与初始布局
// ---------------------------------------------------------------------------
static void test_initial_layout() {
    CalcApp app;
    CHECK(app.init());
    fui::ui::CalcDemoUI* ui = app.ui();
    CHECK(ui != nullptr);
    if (!ui) return;
    fui::Window& win = app.window();
    win.layout_now();

    CHECK(ui->root && ui->mainSplit && ui->rightSplit && ui->expr && ui->display && ui->lblResult && ui->history &&
          ui->helpScroll && ui->btnStress && ui->btnClear && ui->kEqual && ui->btnTipEnd && ui->tipLast && ui->status);
    if (!ui->root || !ui->mainSplit || !ui->rightSplit || !ui->leftPane || !ui->history || !ui->helpScroll ||
        !ui->status) {
        return;
    }

    CHECK_NEAR(win.window_width(), 780.0f, 0.01);
    CHECK_NEAR(win.window_height(), 500.0f, 0.01);
    CHECK_NEAR(ui->status->window_rect().bottom(), 500.0f, 0.5);

    const fui::Rect root = ui->root->window_rect();
    CHECK_NEAR(root.x, 0.0f, 0.01);
    CHECK_NEAR(root.y, 0.0f, 0.01);
    CHECK_NEAR(root.w, 780.0f, 0.01);
    CHECK_NEAR(root.h, 500.0f, 0.01);

    const fui::Rect left = ui->leftPane->window_rect();
    const fui::Rect right = ui->rightSplit->window_rect();
    CHECK_NEAR(left.w, 340.0f, 1.0);
    CHECK_NEAR(right.x, left.right() + 5.0f, 1.0);
    CHECK(ui->mainSplit->window_rect().h > 350.0f);

    CHECK(ui->history->window_rect().h > 150.0f);
    CHECK_NEAR(ui->helpScroll->window_rect().h, 160.0f, 1.0);

    // keypad：Panel wrap 每行 4 个按钮
    const fui::Rect k7 = ui->k7->window_rect();
    const fui::Rect k8 = ui->k8->window_rect();
    const fui::Rect kDiv = ui->kDiv->window_rect();
    const fui::Rect k0 = ui->k0->window_rect();
    const fui::Rect k1 = ui->k1->window_rect();
    CHECK_NEAR(k7.y, k8.y, 0.01);
    CHECK_NEAR(kDiv.y, k7.y, 0.01);
    CHECK(k8.x > k7.x);
    CHECK(kDiv.x > k8.x);
    CHECK_NEAR(k0.y, k1.y + 34.0f + 6.0f, 0.5);
}

// ---------------------------------------------------------------------------
// 2. 样式 dev/gen 一致抽检 + 绘制
// ---------------------------------------------------------------------------
static void test_styles_and_paint() {
    CalcApp app;
    CHECK(app.init());
    fui::ui::CalcDemoUI* ui = app.ui();
    if (!ui) return;
    app.window().layout_now();

    CHECK_NEAR(ui->display->style().fontSize, 24.0f, 0.01f);
    CHECK(ui->display->style().fontWeight == 700);
    const fui::Color dc = ui->display->style().color;
    const fui::Color rc = ui->lblResult->style().color;
    CHECK(dc.r != rc.r || dc.g != rc.g || dc.b != rc.b);
    CHECK_NEAR(ui->lblResult->style().fontSize, 16.0f, 0.01f);
    CHECK_NEAR(ui->lblHint->style().fontSize, 12.0f, 0.01f);

    // 悬停高亮：数字键 / 运算符键 / 等号键在鼠标移入时背景都应有变化
    auto same_bg = [](const fui::Color& a, const fui::Color& b) {
        return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
    };
    const fui::Color digit_bg = ui->k7->style().background;
    const fui::Color op_bg = ui->kAdd->style().background;
    const fui::Color eq_bg = ui->kEqual->style().background;
    mouse_move(app.window(), center_of(ui->k7->window_rect()));
    CHECK(!same_bg(ui->k7->style().background, digit_bg));
    mouse_move(app.window(), center_of(ui->kAdd->window_rect()));
    CHECK(!same_bg(ui->kAdd->style().background, op_bg));
    mouse_move(app.window(), center_of(ui->kEqual->window_rect()));
    CHECK(!same_bg(ui->kEqual->style().background, eq_bg));

    fui::DrawList dl;
    ui->paint_now(dl);
    CHECK(!dl.commands().empty());
}

// ---------------------------------------------------------------------------
// 3. 求值器（直接测 calc::eval / format_number）
// ---------------------------------------------------------------------------
static void test_evaluator() {
    {
        auto r = calc::eval("1+2*3");
        CHECK(r.ok);
        CHECK_NEAR(r.value, 7.0, 1e-9);
        CHECK(r.error.empty());
    }
    {
        auto r = calc::eval("(1+2)*3");
        CHECK(r.ok);
        CHECK_NEAR(r.value, 9.0, 1e-9);
    }
    CHECK(calc::format_number(calc::eval("10/4").value) == "2.5");
    CHECK(calc::format_number(calc::eval("0.1+0.2").value) == "0.3");
    CHECK(calc::format_number(calc::eval("1/3").value) == "0.3333333333");
    {
        auto r = calc::eval("-3+5");
        CHECK(r.ok);
        CHECK_NEAR(r.value, 2.0, 1e-9);
    }
    {
        auto r = calc::eval(" 7 ");
        CHECK(r.ok);
        CHECK_NEAR(r.value, 7.0, 1e-9);
    }
    {
        auto r = calc::eval("1/0");
        CHECK(!r.ok);
        CHECK(r.error.find("除数") != std::string::npos);
    }
    CHECK(!calc::eval("2+").ok);
    CHECK(calc::eval("2+").error.find("表达式不完整") != std::string::npos);
    CHECK(!calc::eval("abc").ok);
    CHECK(calc::eval("abc").error.find("无效字符") != std::string::npos);
    CHECK(!calc::eval("(1+2").ok);
    CHECK(calc::eval("(1+2").error.find("括号") != std::string::npos);
    CHECK(!calc::eval("1 2").ok);
    CHECK(calc::eval("1 2").error.find("多余的输入") != std::string::npos);
    // 补充：空串、隐式乘法、多余右括号、溢出
    CHECK(calc::eval("").error.find("表达式为空") != std::string::npos);
    CHECK(calc::eval("   ").error.find("表达式为空") != std::string::npos);
    CHECK(!calc::eval("2(3)").ok);
    CHECK(calc::eval("2)").error.find("括号") != std::string::npos);
    CHECK(calc::eval("()").error.find("表达式不完整") != std::string::npos);
    CHECK(!calc::eval("1+*2").ok);
    CHECK(calc::format_number(0.0) == "0");
    CHECK(calc::format_number(-0.0) == "0");
    CHECK(calc::format_number(-42.0) == "-42");
    CHECK(calc::format_number(1e-13) == "0");
    // 超界：strtod 溢出为 inf
    {
        std::string big(400, '9');
        auto r = calc::eval(big + "*" + big);
        CHECK(!r.ok);
        CHECK(r.error.find("超出范围") != std::string::npos);
    }
}

// ---------------------------------------------------------------------------
// 4. 键盘按钮输入与计算
// ---------------------------------------------------------------------------
static void test_keypad_input() {
    CalcApp app;
    CHECK(app.init());
    fui::ui::CalcDemoUI* ui = app.ui();
    if (!ui) return;
    fui::Window& win = app.window();
    win.layout_now();

    click(win, ui->k1);
    click(win, ui->k2);
    click(win, ui->kAdd);
    click(win, ui->k3);
    CHECK(ui->expr->text() == "12+3");
    CHECK(ui->display->text() == "12+3");
    CHECK(app.expr_text() == "12+3");

    click(win, ui->kEqual);
    CHECK(ui->lblResult->text() == "= 15");
    CHECK(app.history_model()->count() == 4);
    CHECK(app.history_model()->text(3) == "12+3 = 15");
    CHECK(ui->history->model() == std::static_pointer_cast<fui::ListModel>(app.history_model()));
    CHECK(ui->history->visible_range().second == 3);
    CHECK(ui->status->message().find("已计算") != std::string::npos);
    CHECK(ui->status->message() == "已计算：12+3 = 15");

    click(win, ui->kBack);
    CHECK(ui->expr->text() == "12+");
    CHECK(ui->display->text() == "12+");
    click(win, ui->kClear);
    CHECK(ui->expr->text().empty());
    CHECK(ui->display->text() == "0");
}

// ---------------------------------------------------------------------------
// 5. TextBox 输入 + Enter；错误路径
// ---------------------------------------------------------------------------
static void test_textbox_input() {
    CalcApp app;
    CHECK(app.init());
    fui::ui::CalcDemoUI* ui = app.ui();
    if (!ui) return;
    fui::Window& win = app.window();
    win.layout_now();

    click(win, ui->expr);
    CHECK(win.focus_widget() == ui->expr);
    type_text(win, "6*7");
    CHECK(ui->expr->text() == "6*7");
    CHECK(ui->display->text() == "6*7");
    press_key(win, fui::Key::Enter);
    CHECK(ui->lblResult->text() == "= 42");
    CHECK(app.history_model()->count() == 4);
    CHECK(app.history_model()->text(3) == "6*7 = 42");
    CHECK(ui->expr->text() == "6*7");
    CHECK(ui->status->message() == "已计算：6*7 = 42");

    click(win, ui->kClear);
    CHECK(ui->expr->text().empty());
    click(win, ui->k2);
    click(win, ui->kAdd);
    click(win, ui->kEqual);
    CHECK(ui->expr->text() == "2+");
    CHECK(ui->lblResult->text().rfind("错误：", 0) == 0);
    CHECK(app.history_model()->count() == 4);
    CHECK(ui->status->message().rfind("错误：", 0) == 0);

    // 空表达式直接按等号：错误：表达式为空
    click(win, ui->kClear);
    click(win, ui->kEqual);
    CHECK(ui->lblResult->text() == "错误：表达式为空");
    CHECK(ui->status->message() == "错误：表达式为空");
    CHECK(app.history_model()->count() == 4);
}

// ---------------------------------------------------------------------------
// 6. 历史交互
// ---------------------------------------------------------------------------
static void test_history_interaction() {
    CalcApp app;
    CHECK(app.init());
    fui::ui::CalcDemoUI* ui = app.ui();
    if (!ui) return;
    fui::Window& win = app.window();
    win.layout_now();
    fui::ListView* history = ui->history;
    const fui::Rect hist = history->window_rect();
    const fui::Vec2 hist_center = center_of(hist);

    // 内容不溢出时滚轮不滚动
    CHECK(app.history_model()->count() == 3);
    wheel_at(win, hist_center, 1.0f);
    CHECK_NEAR(history->scroll_top(), 0.0f, 0.01);

    // 单击行 0：回填表达式
    click_at(win, row_center(*history, 0));
    CHECK((history->selection() == std::vector<int>{0}));
    CHECK(ui->expr->text() == "2 + 2");
    CHECK(ui->display->text() == "2 + 2");
    CHECK(ui->status->message() == "已选中行 0");

    // 立即再次点击行 0（400ms 内）：触发激活 → 重新计算
    click_at(win, row_center(*history, 0));
    CHECK(app.history_model()->count() == 4);
    CHECK(app.history_model()->text(3) == "2 + 2 = 4");
    CHECK(ui->lblResult->text() == "= 4");
    CHECK(ui->status->message().find("已计算") != std::string::npos);

    // 点击行 1，然后 Enter 激活
    click_at(win, row_center(*history, 1));
    CHECK((history->selection() == std::vector<int>{1}));
    CHECK(ui->expr->text() == "6 * 7");
    CHECK(ui->status->message() == "已选中行 1");
    press_key(win, fui::Key::Enter);
    CHECK(app.history_model()->count() == 5);
    CHECK(app.history_model()->text(4) == "6 * 7 = 42");
    CHECK(ui->lblResult->text() == "= 42");
    CHECK(ui->status->message().find("已计算") != std::string::npos);

    // 键盘导航：Down / End
    click_at(win, row_center(*history, 0));
    CHECK((history->selection() == std::vector<int>{0}));
    press_key(win, fui::Key::Down);
    CHECK((history->selection() == std::vector<int>{1}));
    CHECK(ui->expr->text() == "6 * 7");
    CHECK(ui->status->message() == "已选中行 1");
    press_key(win, fui::Key::End);
    CHECK((history->selection() == std::vector<int>{4}));
    CHECK(history->focus_row() == 4);
    CHECK(ui->status->message() == "已选中行 4");

    // 右键：行 1 / 空白区
    click_at(win, row_center(*history, 1), fui::MouseButton::Right);
    CHECK(ui->status->message() == "右键菜单：行 1");
    {
        const fui::Rect hr = history->window_rect();
        const fui::Vec2 blank{hr.x + hr.w * 0.5f, hr.bottom() - 8.0f};
        click_at(win, blank, fui::MouseButton::Right);
        CHECK(ui->status->message() == "右键菜单：空白区域");
    }

    // 追加 12 条（总 17 条）使内容溢出；滚轮滚动 3 行 = 78
    for (int i = 0; i < 12; ++i) app.history_model()->append("追加 " + std::to_string(i));
    CHECK(app.history_model()->count() == 17);
    wheel_at(win, hist_center, 1.0f);
    CHECK_NEAR(history->scroll_top(), 78.0f, 0.5);
    CHECK(ui->status->message() == "历史滚动：78");

    // 清空
    click(win, ui->btnClear);
    CHECK(app.history_model()->count() == 0);
    CHECK((history->visible_range() == std::pair<int, int>{0, -1}));
    CHECK_NEAR(history->scroll_top(), 0.0f, 0.01);
    CHECK(ui->status->message() == "历史已清空");

    // 空态绘制不崩溃（empty-text）
    fui::DrawList dl;
    ui->paint_now(dl);
    CHECK(!dl.commands().empty());
}

// ---------------------------------------------------------------------------
// 7. 压测 / 模型切换 / 虚拟化
// ---------------------------------------------------------------------------
static void test_stress_model() {
    CalcApp app;
    CHECK(app.init());
    fui::ui::CalcDemoUI* ui = app.ui();
    if (!ui) return;
    fui::Window& win = app.window();
    win.layout_now();
    fui::ListView* history = ui->history;

    CHECK(app.stress_mode() == false);
    CHECK(history->model() == std::static_pointer_cast<fui::ListModel>(app.history_model()));
    CHECK(app.history_model()->listener_count() == 1);
    CHECK(app.stress_model()->listener_count() == 0);
    CHECK(app.stress_model()->count() == 100000);

    click(win, ui->btnStress);
    CHECK(app.stress_mode() == true);
    CHECK(ui->btnStress->checked());
    CHECK(history->model() == std::static_pointer_cast<fui::ListModel>(app.stress_model()));
    CHECK(app.history_model()->listener_count() == 0);
    CHECK(app.stress_model()->listener_count() == 1);
    CHECK(ui->status->message() == "压测模式：100000 行虚拟列表");

    win.layout_now();
    app.stress_model()->text_calls_ = 0;
    {
        fui::DrawList dl;
        ui->paint_now(dl);
        CHECK(!dl.commands().empty());
    }
    const std::size_t calls = app.stress_model()->text_calls_;
    CHECK(calls > 0 && calls <= 40);
    CHECK_NEAR(history->scroll_top(), 0.0f, 0.01);
    {
        auto vr = history->visible_range();
        CHECK(vr.first == 0);
        CHECK(vr.second >= 5 && vr.second <= 12);
    }

    // 滚动到最后一行
    history->scroll_to_row(99999, fui::ScrollAlign::End);
    CHECK(history->visible_range().second == 99999);
    CHECK(history->scroll_top() > 0.0f);

    // 压测模式下键盘操作：选择回调不改表达式
    const fui::Vec2 hist_center = center_of(history->window_rect());
    click_at(win, hist_center);
    CHECK(win.focus_widget() == history);
    const int focus_before = history->focus_row();
    CHECK(focus_before >= 0 && focus_before < 100000);
    CHECK(ui->expr->text().empty());
    press_key(win, fui::Key::End);
    CHECK(history->focus_row() == 99999);
    CHECK(history->focus_row() != focus_before);
    CHECK(ui->expr->text().empty());
    press_key(win, fui::Key::Up);
    CHECK(history->focus_row() == 99998);
    {
        auto vr = history->visible_range();
        CHECK(vr.first >= 0 && vr.first <= vr.second && vr.second < 100000);
    }
    CHECK(ui->expr->text().empty());
    CHECK(ui->status->message() == "已选中行 99998");

    // 压测模式下计算：结果仍写入 history_model_（不滚动压测列表），切回后可见
    click(win, ui->k1);
    click(win, ui->kAdd);
    click(win, ui->k2);
    click(win, ui->kEqual);
    CHECK(ui->lblResult->text() == "= 3");
    CHECK(app.history_model()->count() == 4);
    CHECK(app.history_model()->text(3) == "1+2 = 3");
    CHECK(ui->status->message() == "已计算：1+2 = 3");
    CHECK(history->visible_range().second == 99999);   // 压测列表未被拉回顶部

    // 压测模式下 overlay 滚动条拖动（thumb 命中优先于行；拖动中途发生布局不能打断拖动）
    {
        history->scroll_to_row(1800, fui::ScrollAlign::Start);
        win.layout_now();
        const float before = history->scroll_top();
        const std::vector<int> sel_before = history->selection();
        const fui::Rect r = history->window_rect();
        const float vh = r.h;
        const float contentH = static_cast<float>(100000) * history->item_height();
        const float maxScroll = contentH - vh;
        const float th = std::min(r.h, std::max(24.0f, r.h * (vh / contentH)));
        const float t = before / maxScroll;
        const float thumbY = r.y + (r.h - th) * t;
        const fui::Vec2 from{r.right() - 5.0f, thumbY + th * 0.5f};
        mouse_move(win, from);
        mouse_down(win, from);
        mouse_move(win, {from.x, from.y + 10.0f});
        const float after_first = history->scroll_top();
        CHECK(after_first > before + 1000.0f);
        // 模拟 App 主循环：滚动触发 onScrolled → 状态栏 set_message → invalidate_layout → 下一帧重新布局
        win.layout_now();
        mouse_move(win, {from.x, from.y + 60.0f});
        const float after_second = history->scroll_top();
        CHECK(after_second > after_first + 1000.0f);
        mouse_up(win, {from.x, from.y + 60.0f});
        CHECK(ui->status->message().rfind("历史滚动：", 0) == 0);
        CHECK((history->selection() == sel_before));   // 拖滚动条不应改变选中行
        win.layout_now();
        history->scroll_to_row(99999, fui::ScrollAlign::End);
        win.layout_now();
    }

    // 取消压测
    click(win, ui->btnStress);
    CHECK(app.stress_mode() == false);
    CHECK(ui->btnStress->checked() == false);
    CHECK(history->model() == std::static_pointer_cast<fui::ListModel>(app.history_model()));
    CHECK(app.history_model()->listener_count() == 1);
    CHECK(app.stress_model()->listener_count() == 0);
    CHECK(ui->status->message() == "已恢复历史记录");
    CHECK_NEAR(history->scroll_top(), 0.0f, 0.01);
    CHECK(history->selection().empty());
    win.layout_now();
    CHECK(history->visible_range().second == 3);       // 切回后能看到 4 条历史

    // 压测模式下点「清空」：退出压测并显示空历史（status 与可见列表一致）
    click(win, ui->btnStress);
    CHECK(app.stress_mode() == true);
    CHECK(ui->btnStress->checked());
    click(win, ui->btnClear);
    CHECK(app.stress_mode() == false);
    CHECK(ui->btnStress->checked() == false);
    CHECK(history->model() == std::static_pointer_cast<fui::ListModel>(app.history_model()));
    CHECK(app.history_model()->count() == 0);
    CHECK(app.history_model()->listener_count() == 1);
    CHECK(app.stress_model()->listener_count() == 0);
    CHECK((history->visible_range() == std::pair<int, int>{0, -1}));
    CHECK(ui->status->message() == "历史已清空");
}

// ---------------------------------------------------------------------------
// 8. 监听者生命周期（析构自动退订）
// ---------------------------------------------------------------------------
static void test_listener_lifetime() {
    std::shared_ptr<fui::SimpleListModel> hm;
    std::shared_ptr<fui::VirtualListModel> sm;
    {
        CalcApp app;
        CHECK(app.init());
        fui::ui::CalcDemoUI* ui = app.ui();
        if (!ui) return;
        fui::Window& win = app.window();
        win.layout_now();
        hm = app.history_model();
        sm = app.stress_model();
        CHECK(hm->listener_count() == 1);
        CHECK(sm->listener_count() == 0);

        click(win, ui->btnStress);   // ListView 改订阅 stress_model_
        CHECK(hm->listener_count() == 0);
        CHECK(sm->listener_count() == 1);
    }
    CHECK(hm->listener_count() == 0);
    CHECK(sm->listener_count() == 0);
}

// ---------------------------------------------------------------------------
// 8b. wire() 幂等（模拟 onReloaded：重建后的重新挂接不能泄漏监听者或丢状态）
// ---------------------------------------------------------------------------
static void test_reload_wire_idempotent() {
    CalcApp app;
    CHECK(app.init());
    fui::ui::CalcDemoUI* ui = app.ui();
    if (!ui) return;
    fui::Window& win = app.window();
    win.layout_now();

    // 输入表达式 + 拖动分隔条 + 进入压测模式
    click(win, ui->k1);
    {
        const fui::Rect left = ui->leftPane->window_rect();
        const fui::Rect ms = ui->mainSplit->window_rect();
        const fui::Vec2 from{left.right() + 2.5f, ms.y + ms.h * 0.5f};
        drag_mouse(win, from, {from.x + 40.0f, from.y});
        win.layout_now();
        CHECK_NEAR(ui->mainSplit->sizes()[0], 380.0f, 1.0);
    }
    click(win, ui->btnStress);
    CHECK(app.stress_mode() == true);

    // 模拟热重载成功后的 onReloaded → wire()
    ui->onReloaded();
    win.layout_now();
    CHECK(ui->expr->text() == "1");
    CHECK(ui->display->text() == "1");
    CHECK(ui->btnStress->checked() == true);
    CHECK(ui->history->model() == std::static_pointer_cast<fui::ListModel>(app.stress_model()));
    CHECK(app.stress_model()->listener_count() == 1);
    CHECK(app.history_model()->listener_count() == 0);
    CHECK_NEAR(ui->leftPane->window_rect().w, 380.0f, 1.0);
    CHECK(ui->status->message() == "就绪");

    // 重挂后的回调仍然有效
    click(win, ui->k2);
    CHECK(ui->expr->text() == "12");
}

// ---------------------------------------------------------------------------
// 9. Splitter
// ---------------------------------------------------------------------------
static void test_splitter() {
    CalcApp app;
    CHECK(app.init());
    fui::ui::CalcDemoUI* ui = app.ui();
    if (!ui) return;
    fui::Window& win = app.window();
    win.layout_now();

    // ---- 拖动 mainSplit handle 向右 +60 ----
    {
        const fui::Rect left0 = ui->leftPane->window_rect();
        const fui::Rect right0 = ui->rightSplit->window_rect();
        const fui::Rect ms = ui->mainSplit->window_rect();
        const fui::Vec2 from{left0.right() + 2.5f, ms.y + ms.h * 0.5f};
        drag_mouse(win, from, {from.x + 60.0f, from.y});
        win.layout_now();
        CHECK_NEAR(ui->leftPane->window_rect().w, left0.w + 60.0f, 1.0);
        CHECK_NEAR(ui->rightSplit->window_rect().w, right0.w - 60.0f, 1.0);
        // 左面板变宽后键盘仍保持 4 列（keypad max-width=316），不会摊成一长行
        CHECK_NEAR(ui->keypad->window_rect().w, 316.0f, 0.5);
        CHECK_NEAR(ui->kDiv->window_rect().y, ui->k7->window_rect().y, 0.01);
        CHECK_NEAR(ui->k0->window_rect().y, ui->k1->window_rect().y + 40.0f, 0.5);
        const auto sizes = ui->mainSplit->sizes();
        CHECK(sizes.size() == 2);
        if (sizes.size() == 2) {
            CHECK_NEAR(sizes[0], left0.w + 60.0f, 1.0);
            CHECK_NEAR(sizes[1], right0.w - 60.0f, 1.0);
        }
    }

    // ---- 拖动 + Esc 取消并恢复 ----
    {
        const float wBefore = ui->leftPane->window_rect().w;
        const fui::Rect left = ui->leftPane->window_rect();
        const fui::Rect ms = ui->mainSplit->window_rect();
        const fui::Vec2 from{left.right() + 2.5f, ms.y + ms.h * 0.5f};
        mouse_move(win, from);
        mouse_down(win, from);
        mouse_move(win, {from.x + 80.0f, from.y});
        press_key(win, fui::Key::Escape);   // 点击 handle 后 Splitter 获得焦点
        mouse_up(win, {from.x + 80.0f, from.y});
        win.layout_now();
        CHECK_NEAR(ui->leftPane->window_rect().w, wBefore, 1.0);
        CHECK_NEAR(ui->mainSplit->sizes()[0], wBefore, 1.0);
    }

    // ---- 拖动 rightSplit handle 向下 +40 → helpScroll 减少 40 ----
    {
        const float help0 = ui->helpScroll->window_rect().h;
        const fui::Rect hp = ui->historyPane->window_rect();
        const fui::Rect rs = ui->rightSplit->window_rect();
        const fui::Vec2 from{rs.x + rs.w * 0.5f, hp.bottom() + 2.5f};
        drag_mouse(win, from, {from.x, from.y + 40.0f});
        win.layout_now();
        CHECK_NEAR(ui->helpScroll->window_rect().h, help0 - 40.0f, 1.0);
        CHECK(ui->helpScroll->window_rect().h >= 80.0f);
    }

    // ---- 反向拖回（超过起点）并验证约束 ----
    {
        const float helpBefore = ui->helpScroll->window_rect().h;
        const float histBefore = ui->historyPane->window_rect().h;
        const fui::Rect hp = ui->historyPane->window_rect();
        const fui::Rect rs = ui->rightSplit->window_rect();
        const fui::Vec2 from{rs.x + rs.w * 0.5f, hp.bottom() + 2.5f};
        drag_mouse(win, from, {from.x, from.y - 100.0f});
        win.layout_now();
        CHECK_NEAR(ui->helpScroll->window_rect().h, helpBefore + 100.0f, 1.0);
        CHECK_NEAR(ui->historyPane->window_rect().h, histBefore - 100.0f, 1.0);

        // 继续向上拖到极端：historyPane 被钳制到 min-child-size=80
        const fui::Rect hp2 = ui->historyPane->window_rect();
        const fui::Rect rs2 = ui->rightSplit->window_rect();
        const fui::Vec2 from2{rs2.x + rs2.w * 0.5f, hp2.bottom() + 2.5f};
        drag_mouse(win, from2, {from2.x, from2.y - 500.0f});
        win.layout_now();
        CHECK_NEAR(ui->historyPane->window_rect().h, 80.0f, 1.0);
        CHECK(ui->helpScroll->window_rect().h >= 80.0f);

        // 反向拖动立即恢复
        const float helpMin = ui->helpScroll->window_rect().h;
        const fui::Rect hp3 = ui->historyPane->window_rect();
        const fui::Rect rs3 = ui->rightSplit->window_rect();
        const fui::Vec2 from3{rs3.x + rs3.w * 0.5f, hp3.bottom() + 2.5f};
        drag_mouse(win, from3, {from3.x, from3.y + 120.0f});
        win.layout_now();
        CHECK_NEAR(ui->historyPane->window_rect().h, 200.0f, 1.0);
        CHECK_NEAR(ui->helpScroll->window_rect().h, helpMin - 120.0f, 1.0);
    }

    // ---- mainSplit 最小限制：拖到窗口左侧 ----
    {
        const fui::Rect left = ui->leftPane->window_rect();
        const fui::Rect ms = ui->mainSplit->window_rect();
        const fui::Vec2 from{left.right() + 2.5f, ms.y + ms.h * 0.5f};
        drag_mouse(win, from, {0.0f, from.y});
        win.layout_now();
        // leftPane 显式 min-width="340"：拖到最左也停在 340，不会压缩到 180 导致键盘被裁切/压扁
        CHECK_NEAR(ui->leftPane->window_rect().w, 340.0f, 1.0);
        // 键盘保持 4 列、完整的 194 高，不出现按钮被压扁或与提示文字重叠
        CHECK_NEAR(ui->keypad->window_rect().h, 194.0f, 0.5);
        CHECK_NEAR(ui->k0->window_rect().h, 34.0f, 0.01);
        CHECK_NEAR(ui->kAdd->window_rect().h, 34.0f, 0.01);
        CHECK_NEAR(ui->k0->window_rect().y, ui->k1->window_rect().y + 40.0f, 0.5);
        CHECK(ui->lblHint->window_rect().y >= ui->keypad->window_rect().bottom() + 7.0f);
        CHECK(ui->lblHint->window_rect().bottom() <= ui->leftPane->window_rect().bottom() - 12.0f + 0.05f);

        // 反向拖动立即可恢复
        const fui::Rect left2 = ui->leftPane->window_rect();
        const fui::Vec2 from2{left2.right() + 2.5f, ms.y + ms.h * 0.5f};
        drag_mouse(win, from2, {from2.x + 100.0f, from2.y});
        win.layout_now();
        CHECK_NEAR(ui->leftPane->window_rect().w, 440.0f, 1.0);
    }

    // ---- 窗口缩放 ----
    {
        win.set_size(600.0f, 420.0f);
        win.layout_now();
        CHECK_NEAR(win.window_width(), 600.0f, 0.01);
        CHECK_NEAR(win.window_height(), 420.0f, 0.01);

        const float W = win.window_width();
        const float H = win.window_height();
        auto inside = [&](fui::Widget* w) {
            const fui::Rect r = w->window_rect();
            return r.x >= -0.5f && r.y >= -0.5f && r.right() <= W + 0.5f && r.bottom() <= H + 0.5f;
        };
        CHECK(inside(ui->root));
        CHECK(inside(ui->toolbar));
        CHECK(inside(ui->display));
        CHECK(inside(ui->btnTipEnd));
        CHECK(inside(ui->mainSplit));
        CHECK(inside(ui->leftPane));
        CHECK(inside(ui->expr));
        CHECK(inside(ui->k0));
        CHECK(inside(ui->kAdd));
        CHECK(inside(ui->rightSplit));
        CHECK(inside(ui->historyPane));
        CHECK(inside(ui->history));
        CHECK(inside(ui->helpScroll));
        CHECK(inside(ui->status));
        CHECK(ui->leftPane->window_rect().w >= 180.0f - 0.5f);
        CHECK(ui->leftPane->window_rect().w <= 415.0f + 0.5f);
        CHECK(ui->helpScroll->window_rect().h >= 80.0f - 0.5f);
    }
}

// ---------------------------------------------------------------------------
// 10. ScrollView
// ---------------------------------------------------------------------------
static void test_scroll_view() {
    CalcApp app;
    CHECK(app.init());
    fui::ui::CalcDemoUI* ui = app.ui();
    if (!ui) return;
    fui::Window& win = app.window();
    win.layout_now();
    fui::ScrollView* sv = ui->helpScroll;

    CHECK(sv->content_size().h > sv->viewport_size().h);
    CHECK_NEAR(sv->scroll_y_offset(), 0.0f, 0.01);

    // 滚轮：每格 48 DIP
    const fui::Rect hr = sv->window_rect();
    const fui::Vec2 center = center_of(hr);
    wheel_at(win, center, 1.0f);
    CHECK_NEAR(sv->scroll_y_offset(), 48.0f, 0.5);
    CHECK(ui->status->message() == "帮助滚动：48");

    // scroll_to_widget：把最后一行滚入视口（滚动偏移在布局时应用到内容位置）
    click(win, ui->btnTipEnd);
    CHECK(sv->scroll_y_offset() > 0.0f);
    win.layout_now();
    {
        const fui::Rect view = sv->window_rect();
        const fui::Rect last = ui->tipLast->window_rect();
        CHECK(last.top() >= view.top() - 0.05f);
        CHECK(last.bottom() <= view.bottom() + 0.05f);
    }

    // 回到顶部：tipLast 不可见
    sv->scroll_to(0.0f, 0.0f);
    CHECK_NEAR(sv->scroll_y_offset(), 0.0f, 0.01);
    win.layout_now();
    CHECK(ui->tipLast->window_rect().top() >= sv->window_rect().bottom() - 0.05f);

    // 拖动右侧滚动条（命中优先于内容子控件）
    {
        const fui::Rect r = sv->window_rect();
        const fui::Vec2 from{r.right() - 3.0f, r.top() + 4.0f};
        drag_mouse(win, from, {from.x, from.y + 40.0f});
        CHECK(sv->scroll_y_offset() > 0.0f);
    }
}

int main() {
    test_initial_layout();
    test_styles_and_paint();
    test_evaluator();
    test_keypad_input();
    test_textbox_input();
    test_history_interaction();
    test_stress_model();
    test_listener_lifetime();
    test_reload_wire_idempotent();
    test_splitter();
    test_scroll_view();

    std::printf("calc_demo_test: %d checks, %d failures\n", g_checks, g_fails);
    return g_fails == 0 ? 0 : 1;
}
