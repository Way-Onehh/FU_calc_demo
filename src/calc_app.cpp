#include "calc_app.h"

#include <cstdio>
#include <exception>
#include <utility>

#include "calc_expr.h"

namespace {

std::string format_status(const char* fmt, double v) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), fmt, v);
    return std::string(buf);
}

} // namespace

CalcApp::CalcApp()
    : history_model_(std::make_shared<fui::SimpleListModel>(
          std::vector<std::string>{"2 + 2 = 4", "6 * 7 = 42", "(1 + 2) * 3 = 9"})),
      stress_model_(std::make_shared<VirtualListModel>()) {}

CalcApp::~CalcApp() {
    // 先销毁界面（ListView 析构时对模型 remove_listener），再销毁模型。
    ui_.reset();
}

bool CalcApp::members_ok() const {
    if (!ui_) return false;
    return ui_->root && ui_->toolbar && ui_->display && ui_->btnTipEnd && ui_->mainSplit && ui_->leftPane &&
           ui_->expr && ui_->lblResult && ui_->keypad && ui_->rightSplit && ui_->historyPane && ui_->historyHeader &&
           ui_->lblHistory && ui_->btnStress && ui_->btnClear && ui_->history && ui_->helpScroll && ui_->helpContent &&
           ui_->tipLast && ui_->status && ui_->kClear && ui_->kBack && ui_->kLParen && ui_->kRParen && ui_->k7 &&
           ui_->k8 && ui_->k9 && ui_->kDiv && ui_->k4 && ui_->k5 && ui_->k6 && ui_->kMul && ui_->k1 && ui_->k2 &&
           ui_->k3 && ui_->kSub && ui_->k0 && ui_->kDot && ui_->kEqual && ui_->kAdd && ui_->lblHint;
}

bool CalcApp::init() {
    try {
        ui_ = fui::ui::CalcDemoUI::create();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "CalcApp: failed to create UI: %s\n", e.what());
        ui_.reset();
        return false;
    } catch (...) {
        ui_.reset();
        return false;
    }
    if (!members_ok()) {
        ui_.reset();
        return false;
    }
    wire();
    return true;
}

void CalcApp::set_status(std::string message) {
    if (ui_ && ui_->status) ui_->status->set_message(std::move(message));
}

std::string CalcApp::row_text(int row) const {
    if (!history_model_ || row < 0 || row >= history_model_->count()) return {};
    return history_model_->text(row);
}

std::string CalcApp::row_expr(int row) const {
    std::string t = row_text(row);
    const std::size_t sep = t.find(" = ");
    return sep == std::string::npos ? t : t.substr(0, sep);
}

void CalcApp::wire() {
    if (!ui_) return;

    // 1. 列表模型（按当前模式）
    ui_->history->set_model(stress_mode_ ? std::static_pointer_cast<fui::ListModel>(stress_model_)
                                         : std::static_pointer_cast<fui::ListModel>(history_model_));

    // 2. 压测按钮状态
    ui_->btnStress->set_checked(stress_mode_);

    // 3. 恢复表达式与显示
    ui_->expr->set_text(expr_text_);
    ui_->display->set_text(expr_text_.empty() ? "0" : expr_text_);

    // 4. 恢复分隔条尺寸（热重载后控件树重建）
    if (saved_main_sizes_.size() == 2) ui_->mainSplit->set_sizes(saved_main_sizes_);
    if (saved_right_sizes_.size() == 2) ui_->rightSplit->set_sizes(saved_right_sizes_);

    // 5. 回调（整体重新赋值，幂等）
    ui_->btnStress->onCheckedChanged = [this](bool on) {
        stress_mode_ = on;
        ui_->history->set_model(on ? std::static_pointer_cast<fui::ListModel>(stress_model_)
                                   : std::static_pointer_cast<fui::ListModel>(history_model_));
        set_status(on ? "压测模式：100000 行虚拟列表" : "已恢复历史记录");
    };

    ui_->btnClear->onClick = [this] {
        history_model_->clear();
        // 压测模式下界面显示的是 10 万行虚拟模型（不是历史记录）；清空时退出压测模式，
        // 让可见列表回到已清空的历史模型（显示 empty-text），避免状态栏"历史已清空"却仍显示虚拟行。
        if (stress_mode_) {
            stress_mode_ = false;
            ui_->btnStress->set_checked(false);
            ui_->history->set_model(std::static_pointer_cast<fui::ListModel>(history_model_));
        }
        set_status("历史已清空");
    };

    ui_->btnTipEnd->onClick = [this] { ui_->helpScroll->scroll_to_widget(ui_->tipLast); };

    ui_->expr->onTextChanged = [this](const std::string& s) {
        expr_text_ = s;
        ui_->display->set_text(s.empty() ? "0" : s);
    };
    ui_->expr->onSubmit = [this](const std::string&) { evaluate(); };

    auto bind_key = [this](fui::Button* b) {
        if (!b) return;
        b->onClick = [this, b] { press_token(b->text()); };
    };
    bind_key(ui_->k0);
    bind_key(ui_->k1);
    bind_key(ui_->k2);
    bind_key(ui_->k3);
    bind_key(ui_->k4);
    bind_key(ui_->k5);
    bind_key(ui_->k6);
    bind_key(ui_->k7);
    bind_key(ui_->k8);
    bind_key(ui_->k9);
    bind_key(ui_->kAdd);
    bind_key(ui_->kSub);
    bind_key(ui_->kMul);
    bind_key(ui_->kDiv);
    bind_key(ui_->kLParen);
    bind_key(ui_->kRParen);
    bind_key(ui_->kDot);
    bind_key(ui_->kClear);
    bind_key(ui_->kBack);
    bind_key(ui_->kEqual);

    ui_->history->onSelectionChanged = [this](const std::vector<int>& rows) {
        if (rows.empty()) {
            set_status("未选中");
            return;
        }
        const int row = rows[0];
        if (!stress_mode_) set_expr(row_expr(row));
        set_status("已选中行 " + std::to_string(row));
    };

    ui_->history->onActivated = [this](int row) {
        if (stress_mode_) {
            set_status("压测行 " + std::to_string(row));
            return;
        }
        set_expr(row_expr(row));
        evaluate();
    };

    ui_->history->onContextMenuRequested = [this](int row, fui::Vec2) {
        set_status(row >= 0 ? "右键菜单：行 " + std::to_string(row) : std::string("右键菜单：空白区域"));
    };

    ui_->history->onScrolled = [this](float top) { set_status(format_status("历史滚动：%.0f", top)); };

    ui_->helpScroll->onScrolled = [this](float, float y) { set_status(format_status("帮助滚动：%.0f", y)); };

    ui_->mainSplit->onDragEnd = [this](int) { saved_main_sizes_ = ui_->mainSplit->sizes(); };
    ui_->rightSplit->onDragEnd = [this](int) { saved_right_sizes_ = ui_->rightSplit->sizes(); };

    ui_->onReloaded = [this] { wire(); };

    // 6. 状态栏复位
    set_status("就绪");
}

void CalcApp::set_expr(std::string text) {
    expr_text_ = std::move(text);
    ui_->expr->set_text(expr_text_);
    ui_->display->set_text(expr_text_.empty() ? "0" : expr_text_);
}

void CalcApp::press_token(std::string_view token) {
    if (token == "C") {
        set_expr("");
    } else if (token == "←") {
        if (!expr_text_.empty()) {
            const std::size_t prev = fui::utf8PrevBoundary(expr_text_, expr_text_.size());
            std::string next = expr_text_.substr(0, prev);
            set_expr(std::move(next));
        }
    } else if (token == "=") {
        evaluate();
    } else {
        std::string next = expr_text_;
        next.append(token.data(), token.size());
        set_expr(std::move(next));
    }
}

void CalcApp::evaluate() {
    if (expr_text_.empty()) {
        ui_->lblResult->set_text("错误：表达式为空");
        set_status("错误：表达式为空");
        return;
    }
    const calc::EvalResult r = calc::eval(expr_text_);
    if (!r.ok) {
        const std::string msg = "错误：" + r.error;
        ui_->lblResult->set_text(msg);
        set_status(msg);
        return;
    }
    const std::string result = calc::format_number(r.value);
    ui_->lblResult->set_text("= " + result);
    const std::string line = expr_text_ + " = " + result;
    history_model_->append(line);
    if (!stress_mode_) {
        ui_->history->scroll_to_row(history_model_->count() - 1, fui::ScrollAlign::End);
    }
    set_status("已计算：" + line);
}
