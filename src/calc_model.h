#pragma once

// VirtualListModel：10 万行按需生成（不分配字符串数组），用于验证 ListView 虚拟化。

#include <cstddef>
#include <string>

#include <fui/model.h>

namespace fui {

class VirtualListModel final : public ListModel {
public:
    static constexpr int kRows = 100000;
    static constexpr int kStressRows = kRows;

    int count() const override { return kRows; }

    std::string text(int row) const override {
        ++text_calls_;
        return "Row " + std::to_string(row) + " — 虚拟化按需生成";
    }

    mutable std::size_t text_calls_ = 0;   // 测试用：统计 text() 调用次数
};

} // namespace fui

// 兼容全局名字写法。
using VirtualListModel = fui::VirtualListModel;
