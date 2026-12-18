// CalcDemo 应用入口：图形界面、离屏截图与运行时环境自检。

#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

#include <fui/fui.h>

#include "calc_app.h"

namespace {

#ifdef _WIN32
// GUI 子系统程序默认没有控制台；从终端启动 CLI 模式时复用父进程的终端输出，
// 双击启动时 AttachConsole 失败，不会弹出新的 cmd 窗口。
// 已有有效标准句柄（如 stdout/stderr 被重定向或接到管道）时保留，不覆盖。
void attach_parent_console() {
    const HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    const HANDLE err = GetStdHandle(STD_ERROR_HANDLE);
    const bool haveOut = out != nullptr && out != INVALID_HANDLE_VALUE;
    const bool haveErr = err != nullptr && err != INVALID_HANDLE_VALUE;
    if (haveOut && haveErr) return;
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        if (!haveOut) {
            FILE* f = nullptr;
            freopen_s(&f, "CONOUT$", "w", stdout);
        }
        if (!haveErr) {
            FILE* f = nullptr;
            freopen_s(&f, "CONOUT$", "w", stderr);
        }
    }
}
#endif

void usage() {
    std::printf(
        "usage:\n"
        "  fui_calc_demo.exe                               启动图形界面\n"
        "  fui_calc_demo.exe --screenshot <out.bmp> [--size WxH] [--keys <seq>]\n"
        "     离屏渲染截图；--keys 可用字符：0-9 . + - * / ( ) = C B\n"
        "     （C=清空，B=退格；等价于依次点击对应键盘按钮）\n");
}

// 24 位 BMP（自上而下 RGBA8 → 自下而上 BGR，行 4 字节对齐）
bool write_bmp(const std::string& path, std::uint32_t w, std::uint32_t h, const std::vector<std::uint8_t>& rgba) {
    if (rgba.size() != static_cast<std::size_t>(w) * h * 4) return false;
    const std::uint32_t rowBytes = (w * 3u + 3u) & ~3u;
    const std::uint32_t dataSize = rowBytes * h;
    const std::uint32_t fileSize = 54u + dataSize;
    std::vector<std::uint8_t> out(fileSize, 0);
    auto put16 = [&](std::size_t off, std::uint16_t v) {
        out[off] = static_cast<std::uint8_t>(v & 0xFF);
        out[off + 1] = static_cast<std::uint8_t>((v >> 8) & 0xFF);
    };
    auto put32 = [&](std::size_t off, std::uint32_t v) {
        out[off] = static_cast<std::uint8_t>(v & 0xFF);
        out[off + 1] = static_cast<std::uint8_t>((v >> 8) & 0xFF);
        out[off + 2] = static_cast<std::uint8_t>((v >> 16) & 0xFF);
        out[off + 3] = static_cast<std::uint8_t>((v >> 24) & 0xFF);
    };
    out[0] = 'B';
    out[1] = 'M';
    put32(2, fileSize);
    put32(10, 54);
    put32(14, 40);
    put32(18, w);
    put32(22, h);
    put16(26, 1);
    put16(28, 24);
    put32(30, 0);
    put32(34, dataSize);
    put32(38, 2835);
    put32(42, 2835);
    for (std::uint32_t y = 0; y < h; ++y) {
        const std::uint32_t srcY = h - 1u - y;
        std::uint8_t* row = &out[54u + static_cast<std::size_t>(y) * rowBytes];
        const std::uint8_t* src = &rgba[(static_cast<std::size_t>(srcY) * w) * 4u];
        for (std::uint32_t x = 0; x < w; ++x) {
            row[x * 3 + 0] = src[x * 4 + 2];
            row[x * 3 + 1] = src[x * 4 + 1];
            row[x * 3 + 2] = src[x * 4 + 0];
        }
    }
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    f.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
    return static_cast<bool>(f);
}

void click_widget(fui::Window& win, fui::Widget* w) {
    if (w == nullptr) return;
    const fui::Rect r = w->window_rect();
    const fui::Vec2 p{r.x + r.w * 0.5f, r.y + r.h * 0.5f};
    fui::Event e{};
    e.type = fui::EventType::MouseMove;
    e.pos = p;
    win.dispatch_event(e);
    e = {};
    e.type = fui::EventType::MouseDown;
    e.button = fui::MouseButton::Left;
    e.pos = p;
    win.dispatch_event(e);
    e = {};
    e.type = fui::EventType::MouseUp;
    e.button = fui::MouseButton::Left;
    e.pos = p;
    win.dispatch_event(e);
}

const char* button_id_for_key(char c) {
    switch (c) {
        case '0': return "k0";
        case '1': return "k1";
        case '2': return "k2";
        case '3': return "k3";
        case '4': return "k4";
        case '5': return "k5";
        case '6': return "k6";
        case '7': return "k7";
        case '8': return "k8";
        case '9': return "k9";
        case '.': return "kDot";
        case '+': return "kAdd";
        case '-': return "kSub";
        case '*': return "kMul";
        case '/': return "kDiv";
        case '(': return "kLParen";
        case ')': return "kRParen";
        case '=': return "kEqual";
        case 'C': return "kClear";
        case 'B': return "kBack";
        default: return nullptr;
    }
}

void simulate_keys(fui::Window& win, const std::string& keys) {
    for (char c : keys) {
        const char* id = button_id_for_key(c);
        if (id == nullptr) {
            std::fprintf(stderr, "fui_calc_demo: unknown key '%c'\n", c);
            continue;
        }
        fui::Widget* w = win.find<fui::Widget>(id);
        if (w == nullptr) {
            std::fprintf(stderr, "fui_calc_demo: button id '%s' not found\n", id);
            continue;
        }
        click_widget(win, w);
    }
    if (win.layout_dirty()) win.layout_now();
}

int run_gui() {
    CalcApp app;
    if (!app.init()) {
        std::fprintf(stderr, "fui_calc_demo: failed to create UI\n");
        return 1;
    }
    fui::App osApp;
    if (!osApp.open(app.window())) {
        std::fprintf(stderr, "fui_calc_demo: failed to open window\n");
        return 1;
    }
    return osApp.run();
}

int run_screenshot(const std::string& outPath, const std::string& keys, int width, int height) {
    fui::RenderDeviceOptions opt;
    opt.vulkan = nullptr;  // 离屏模式
    auto dev = fui::createRenderDevice(opt);
    if (!dev) {
        std::fprintf(stderr, "fui_calc_demo: failed to create render device\n");
        return 1;
    }
    fui::FontTextEngine fontEngine(*dev);
    if (!fontEngine.valid()) {
        std::fprintf(stderr, "fui_calc_demo: warning: no usable system font found, text will not render\n");
    }

    CalcApp app;
    if (!app.init()) {
        std::fprintf(stderr, "fui_calc_demo: failed to create UI\n");
        return 1;
    }
    fui::Window& win = app.window();
    win.set_render_device(dev.get());
    if (fontEngine.valid()) win.set_text_engine(&fontEngine);
    if (width > 0 && height > 0) win.set_size(static_cast<float>(width), static_cast<float>(height));
    win.layout_now();
    if (!keys.empty()) simulate_keys(win, keys);

    fui::DrawList dl;
    win.paint_now(dl);

    const std::uint32_t pw = static_cast<std::uint32_t>(win.window_width());
    const std::uint32_t ph = static_cast<std::uint32_t>(win.window_height());
    auto target = dev->createOffscreen(pw, ph, 1.0f);
    if (!target) {
        std::fprintf(stderr, "fui_calc_demo: failed to create offscreen target\n");
        return 1;
    }
    fui::Color bg = win.style().background;
    bg.a = 1.0f;
    if (!target->render(dl, bg)) {
        std::fprintf(stderr, "fui_calc_demo: offscreen render failed\n");
        return 1;
    }
    std::vector<std::uint8_t> pixels;
    if (!target->readPixels(pixels)) {
        std::fprintf(stderr, "fui_calc_demo: readPixels failed\n");
        return 1;
    }
    {
        std::error_code ec;
        const std::filesystem::path p(outPath);
        if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
    }
    if (!write_bmp(outPath, pw, ph, pixels)) {
        std::fprintf(stderr, "fui_calc_demo: failed to write '%s'\n", outPath.c_str());
        return 1;
    }
    std::printf("OK: expr=\"%s\" result=\"%s\" (%ux%u, %zu draw commands) -> %s\n",
                app.expr_text().c_str(), app.ui()->lblResult->text().c_str(), pw, ph, dl.commands().size(),
                outPath.c_str());
    return 0;
}

bool parse_size(const std::string& text, int& width, int& height) {
    const std::size_t x = text.find_first_of("xX");
    if (x == std::string::npos) return false;
    try {
        const int w = std::stoi(text.substr(0, x));
        const int h = std::stoi(text.substr(x + 1));
        if (w <= 0 || h <= 0) return false;
        width = w;
        height = h;
        return true;
    } catch (...) {
        return false;
    }
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    attach_parent_console();
#endif
    const fui::RuntimeCheckResult check = fui::check_runtime_environment();
    if (!check.ok()) {
        fui::show_runtime_error("CalcDemo - 运行时环境检查失败", check.message);
        return 1;
    }

    std::string screenshotPath;
    std::string keys;
    int width = 0;
    int height = 0;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--screenshot") {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "fui_calc_demo: --screenshot requires a path\n");
                return 2;
            }
            screenshotPath = argv[++i];
        } else if (a == "--keys") {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "fui_calc_demo: --keys requires a value\n");
                return 2;
            }
            keys = argv[++i];
        } else if (a == "--size") {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "fui_calc_demo: --size requires WxH\n");
                return 2;
            }
            if (!parse_size(argv[++i], width, height)) {
                std::fprintf(stderr, "fui_calc_demo: invalid --size value\n");
                return 2;
            }
        } else if (a == "--help" || a == "-h") {
            usage();
            return 0;
        } else {
            std::fprintf(stderr, "fui_calc_demo: unknown argument '%s'\n", a.c_str());
            usage();
            return 2;
        }
    }
    if (!keys.empty() && screenshotPath.empty()) {
        std::fprintf(stderr, "fui_calc_demo: --keys can only be used with --screenshot\n");
        return 2;
    }
    try {
        if (!screenshotPath.empty()) return run_screenshot(screenshotPath, keys, width, height);
        return run_gui();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "fui_calc_demo: %s\n", e.what());
        return 1;
    } catch (...) {
        std::fprintf(stderr, "fui_calc_demo: unknown exception\n");
        return 1;
    }
}
