// #639: real windows kept off screen. Stand in for focus, visibility and the bridge.
// MinGW-w64, with LTO to drop the rest of ui.cpp:
//   g++ -std=c++17 -O1 -flto -fwhole-program -Isrc -Isdk/vicehook/inc tests/overlay_watch_test.cpp -o build/overlay_watch_test.exe -luser32
#define NOMINMAX
#define VICEHOOK_BUILDING
#include "../src/kerosene.h"
#include <cstdarg>
#include <cstdio>

static HWND g_front, g_visible;
static bool g_bridge;
#define GetForegroundWindow() g_front
#define IsWindowVisible(w) ((w) == g_visible)
#include "../src/ui.cpp"
#undef IsWindowVisible
#undef GetForegroundWindow

namespace vhx { bool viseBridge() { return g_bridge; } }
static int g_warnings, g_pass, g_fail;
static std::string g_last;
namespace util {
void log(const char* format, ...) {
    char line[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof line, format, args);
    va_end(args);
    if (strstr(line, "menu open but ViceHook")) ++g_warnings, g_last = line;
}
}
static void check(bool ok, const char* what) {
    ok ? ++g_pass : ++g_fail;
    if (!ok) printf("FAIL  %s\n", what);
}

int main() {
    using ui::overlayWatch;
    WNDCLASSW cls{};
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpfnWndProc = DefWindowProcW;
    cls.lpszClassName = L"ViceHookOverlay";
    auto window = [&](const wchar_t* name) {
        return CreateWindowW(name, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, cls.hInstance, nullptr);
    };
    g_front = window(L"STATIC");
    if (!g_front || !RegisterClassW(&cls)) { printf("Window setup failed: %lu\n", GetLastError()); return 2; }

    g_bridge = true;
    overlayWatch(1, true); overlayWatch(4, true); overlayWatch(5, false);
    check(!g_warnings, "VISE draws without a separate window");
    g_bridge = false;
    g_warnings = 0;
    overlayWatch(6, true); overlayWatch(7.99, true);
    check(!g_warnings, "give ViceHook two seconds");
    overlayWatch(8, true); overlayWatch(11, true); overlayWatch(12, false);
    check(g_warnings == 1 && g_last.find("overlay not created") != std::string::npos, "missing window warns once");

    HWND overlay = window(cls.lpszClassName);
    if (!overlay) { printf("Overlay setup failed: %lu\n", GetLastError()); return 2; }
    g_bridge = true;
    g_warnings = 0;
    overlayWatch(13, true); overlayWatch(16, true); overlayWatch(17, false);
    check(!g_warnings, "VISE does not rely on a hidden window either");
    g_warnings = 0;
    g_visible = overlay;
    overlayWatch(18, true); overlayWatch(21, true); overlayWatch(22, false);
    check(!g_warnings, "VISE with a visible window stays quiet");
    g_bridge = false;
    g_visible = nullptr;
    overlayWatch(23, true);
    g_visible = overlay;
    overlayWatch(24, true); overlayWatch(27, true);
    g_visible = nullptr;
    overlayWatch(28, true); overlayWatch(29.99, true);
    check(!g_warnings, "a visible window resets the timer");
    HWND foreground = g_front;
    g_front = nullptr;
    overlayWatch(30, true);
    g_front = foreground;
    overlayWatch(33, true); overlayWatch(34.99, true);
    check(!g_warnings, "losing focus resets the timer");
    overlayWatch(35, true); overlayWatch(38, true);
    check(g_warnings == 1 && g_last.find("overlay exists") != std::string::npos, "hidden window warns once");
    overlayWatch(39, false); overlayWatch(43, false); overlayWatch(44, true);
    check(g_warnings == 1, "time with the menu closed does not count");
    overlayWatch(46, true);
    check(g_warnings == 2, "reopening allows a new warning");
    DestroyWindow(overlay);
    DestroyWindow(g_front);
    printf("overlay_watch_test: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
