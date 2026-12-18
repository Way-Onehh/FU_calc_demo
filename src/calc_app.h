#pragma once

// CalcDemo 控制器：挂接生成类 CalcDemoUI 的回调并维护应用状态。
// 只使用生成类接口（成员指针 + 回调 + 控件方法），dev/gen 共用同一份代码。

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <fui/fui.h>

#include "calc_model.h"
#include "ui_calc_demo.h"

class CalcApp {
public:
    CalcApp();
    ~CalcApp();   // ui_ 析构 → ListView 自动从模型退订

    // create() + wire()；生成类构造抛异常/成员缺失时返回 false（捕获异常）。
    bool init();

    fui::Window& window() { return *ui_; }
    fui::ui::CalcDemoUI* ui() { return ui_.get(); }

    // 供测试读取的状态/模型访问器
    const std::string& expr_text() const { return expr_text_; }
    bool stress_mode() const { return stress_mode_; }
    const std::shared_ptr<fui::SimpleListModel>& history_model() const { return history_model_; }
    const std::shared_ptr<fui::VirtualListModel>& stress_model() const { return stress_model_; }

private:
    void wire();                                   // 挂回调 + 恢复状态（init 与 onReloaded 共用，必须幂等）
    bool members_ok() const;
    void set_expr(std::string text);
    void press_token(std::string_view token);
    void evaluate();
    std::string row_expr(int row) const;           // 从历史行 "<表达式> = <结果>" 取 "<表达式>"
    std::string row_text(int row) const;
    void set_status(std::string message);

    // 成员析构顺序（重要）：ui_ 必须最后析构，保证 ListView 析构时模型仍存活。
    std::shared_ptr<fui::SimpleListModel> history_model_;
    std::shared_ptr<fui::VirtualListModel> stress_model_;
    std::string expr_text_;
    bool stress_mode_ = false;
    std::vector<float> saved_main_sizes_;
    std::vector<float> saved_right_sizes_;
    std::unique_ptr<fui::ui::CalcDemoUI> ui_;
};
