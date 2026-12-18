#include "calc_expr.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace calc {

namespace {

bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

bool is_digit(char c) {
    return c >= '0' && c <= '9';
}

bool is_allowed(char c) {
    return is_digit(c) || c == '.' || c == '+' || c == '-' || c == '*' || c == '/' || c == '(' || c == ')' ||
           is_space(c);
}

class Parser {
public:
    explicit Parser(std::string_view s) : s_(s) {}

    EvalResult run() {
        skip_space();
        if (s_.empty()) return fail("表达式为空");

        EvalResult r = parse_expr();
        if (!r.ok) return r;
        skip_space();
        if (pos_ < s_.size()) {
            if (s_[pos_] == ')') return fail("括号不匹配");
            return fail("多余的输入");
        }
        if (!std::isfinite(r.value)) return fail("结果超出范围");
        return r;
    }

private:
    EvalResult fail(const char* msg) const {
        EvalResult r;
        r.ok = false;
        r.error = msg;
        return r;
    }

    EvalResult ok(double v) const {
        EvalResult r;
        r.ok = true;
        r.value = v;
        r.error.clear();
        return r;
    }

    void skip_space() {
        while (pos_ < s_.size() && is_space(s_[pos_])) ++pos_;
    }

    EvalResult parse_expr() {
        EvalResult lhs = parse_term();
        if (!lhs.ok) return lhs;
        for (;;) {
            skip_space();
            if (pos_ >= s_.size()) break;
            const char op = s_[pos_];
            if (op != '+' && op != '-') break;
            ++pos_;
            EvalResult rhs = parse_term();
            if (!rhs.ok) return rhs;
            lhs.value = (op == '+') ? (lhs.value + rhs.value) : (lhs.value - rhs.value);
        }
        return lhs;
    }

    EvalResult parse_term() {
        EvalResult lhs = parse_factor();
        if (!lhs.ok) return lhs;
        for (;;) {
            skip_space();
            if (pos_ >= s_.size()) break;
            const char op = s_[pos_];
            if (op != '*' && op != '/') break;
            ++pos_;
            EvalResult rhs = parse_factor();
            if (!rhs.ok) return rhs;
            if (op == '*') {
                lhs.value = lhs.value * rhs.value;
            } else {
                if (rhs.value == 0.0) return fail("除数不能为零");
                lhs.value = lhs.value / rhs.value;
            }
        }
        return lhs;
    }

    EvalResult parse_factor() {
        skip_space();
        if (pos_ >= s_.size()) return fail("表达式不完整");
        const char c = s_[pos_];
        if (c == '+') {
            ++pos_;
            return parse_factor();
        }
        if (c == '-') {
            ++pos_;
            EvalResult r = parse_factor();
            if (!r.ok) return r;
            r.value = -r.value;
            return r;
        }
        if (c == '(') {
            ++pos_;
            EvalResult r = parse_expr();
            if (!r.ok) return r;
            skip_space();
            if (pos_ >= s_.size() || s_[pos_] != ')') return fail("括号不匹配");
            ++pos_;
            return r;
        }
        if (is_digit(c) || c == '.') return parse_number();
        return fail("表达式不完整");
    }

    EvalResult parse_number() {
        const std::size_t start = pos_;
        if (s_[pos_] == '.') {
            ++pos_;
            if (pos_ >= s_.size() || !is_digit(s_[pos_])) return fail("表达式不完整");
            while (pos_ < s_.size() && is_digit(s_[pos_])) ++pos_;
        } else {
            while (pos_ < s_.size() && is_digit(s_[pos_])) ++pos_;
            if (pos_ + 1 < s_.size() && s_[pos_] == '.' && is_digit(s_[pos_ + 1])) {
                ++pos_;
                while (pos_ < s_.size() && is_digit(s_[pos_])) ++pos_;
            }
        }
        const std::string token(s_.substr(start, pos_ - start));
        char* end = nullptr;
        const double v = std::strtod(token.c_str(), &end);
        if (end == token.c_str()) return fail("表达式不完整");
        return ok(v);
    }

    std::string_view s_;
    std::size_t pos_ = 0;
};

} // namespace

EvalResult eval(std::string_view expr) {
    // 先判空，再检查非法字符（非法字符优先于其它语法错误）。
    bool has_non_space = false;
    for (char c : expr) {
        if (!is_space(c)) {
            has_non_space = true;
            break;
        }
    }
    if (!has_non_space) {
        EvalResult r;
        r.ok = false;
        r.error = "表达式为空";
        return r;
    }
    for (char c : expr) {
        if (!is_allowed(c)) {
            EvalResult r;
            r.ok = false;
            r.error = "无效字符";
            return r;
        }
    }
    Parser p(expr);
    return p.run();
}

std::string format_number(double v) {
    if (!std::isfinite(v)) return "0";
    if (std::fabs(v) < 1e-12) return "0";
    if (std::fabs(v) < 1e15 && std::fabs(v - std::round(v)) < 1e-9) {
        return std::to_string(std::llround(v));
    }
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.10g", v);
    return std::string(buf);
}

} // namespace calc
