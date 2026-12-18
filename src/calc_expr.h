#pragma once

// 纯 C++ 表达式求值器（不依赖 FastUI）。

#include <string>
#include <string_view>

namespace calc {

struct EvalResult {
    bool ok = false;
    double value = 0.0;
    std::string error;   // 中文错误信息；ok==true 时为空
};

// 递归下降求值：
//   expr   := term (('+' | '-') term)*
//   term   := factor (('*' | '/') factor)*
//   factor := ('+' | '-') factor | number | '(' expr ')'
//   number := digits ['.' digits] | '.' digits
EvalResult eval(std::string_view expr);

// 结果格式化：接近 0 → "0"；接近整数 → 整数文本；否则 "%.10g"。
std::string format_number(double v);

} // namespace calc
