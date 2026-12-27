// '직접 전환': 방향이 바뀔 때 포인터 옆에 잠깐 뜨는 표시와, 방향을 바꿀 키 고르기 (main.cpp 에 포함되는 파일)
#pragma once
#include <shellscalingapi.h>
// ---------- 방향 표시 ----------
static HWND g_turnWnd;
static double g_turnAt;
static const double kTurnShow = 800, kTurnFade = 200;

// 선분 a-b 까지의 거리
static float segDist(float x, float y, float ax, float ay, float bx, float by) {
    float dx = bx - ax, dy = by - ay,
          t = std::min(1.f, std::max(0.f, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)));
    return std::hypot(x - ax - t * dx, y - ay - t * dy);
}

static void turnAlpha(BYTE a) {
    BLENDFUNCTION f = {AC_SRC_OVER, 0, a, AC_SRC_ALPHA};
    UpdateLayeredWindow(g_turnWnd, nullptr, nullptr, nullptr, nullptr, nullptr, 0, &f, ULW_ALPHA);
}

static void turnHide() {
    KillTimer(g_wnd, TIMER_TURN);
    if (g_turnWnd) ShowWindow(g_turnWnd, SW_HIDE);
}

// 포인터 옆에 화살표를 띄운다. 클릭과 포커스를 가로채지 않는 창이다
static void turnShow(int dir) {
    if (g_test) {
        setDword(L"TurnShown", dir > 0 ? 1 : 2);
        if (getDword(L"Quiet", 0)) return;  // 사용자 화면에서 도는 검사
    }
    QUERY_USER_NOTIFICATION_STATE q;
    // 화면을 독차지한 게임 위에는 띄우지 않는다
    if (SUCCEEDED(SHQueryUserNotificationState(&q)) && q == QUNS_RUNNING_D3D_FULL_SCREEN) return;
    if (!g_turnWnd) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = g_inst;
        wc.lpszClassName = L"MouseDoctorTurn";
        RegisterClassW(&wc);
        const DWORD ex = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
        g_turnWnd = CreateWindowExW(
            ex, wc.lpszClassName, L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, g_inst, nullptr);
        if (!g_turnWnd) return;
    }
    POINT at = {};
    GetCursorPos(&at);
    HMONITOR mon = MonitorFromPoint(at, MONITOR_DEFAULTTONEAREST);
    MONITORINFO m = {sizeof m};
    GetMonitorInfoW(mon, &m);
    UINT dx = 96, dy = 96;
    GetDpiForMonitor(mon, MDT_EFFECTIVE_DPI, &dx, &dy);
    const float k = (g_testDpi ? g_testDpi : (int)dx) / 96.f, c = 20 * k, d = dir > 0 ? -1.f : 1.f;
    const int n = (int)std::lround(2 * c), off = (int)std::lround(16 * k);
    HDC s = GetDC(nullptr), mem = CreateCompatibleDC(s);
    BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), n, -n, 1, 32}};
    DWORD* px = nullptr;
    HBITMAP bm = CreateDIBSection(s, &bi, DIB_RGB_COLORS, (void**)&px, nullptr, 0);
    if (bm) {
        HGDIOBJ old = SelectObject(mem, bm);
        auto cover = [](float dist) { return std::min(1.f, std::max(0.f, .5f - dist)); };
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x) {
                const float X = x + .5f - c, Y = (y + .5f - c) * d, r = std::hypot(X, Y);
                const float body = cover(r - 18 * k), ring = body * (1 - cover(r - 16.5f * k));
                const float line = std::min({segDist(X, Y, 0, -7 * k, 0, 7 * k),
                    segDist(X, Y, -5.5f * k, 1.5f * k, 0, 7 * k), segDist(X, Y, 5.5f * k, 1.5f * k, 0, 7 * k)});
                const float g = std::max(ring, cover(line - 1.4f * k)), a = body * (g + (1 - g) * .92f);
                auto mixed = [&](int bg, int fg) { return (DWORD)std::lround((bg * (1 - g) + fg * g) * a); };
                px[y * n + x] = (DWORD)std::lround(a * 255) << 24 | mixed(0x14, 0x2B) << 16 | mixed(0x20, 0xF5) << 8 |
                                mixed(0x1B, 0x9B);
            }
        // 화면 끝에서는 포인터의 반대쪽에 띄운다
        POINT to = {at.x + off + n > m.rcMonitor.right ? at.x - off - n : at.x + off,
                  at.y + off + n > m.rcMonitor.bottom ? at.y - off - n : at.y + off},
              from = {};
        SIZE z = {n, n};
        BLENDFUNCTION f = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        UpdateLayeredWindow(g_turnWnd, s, &to, &z, mem, &from, 0, &f, ULW_ALPHA);
        SetWindowPos(g_turnWnd, HWND_TOPMOST, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
        SelectObject(mem, old);
        DeleteObject(bm);
        g_turnAt = nowMs();
        SetTimer(g_wnd, TIMER_TURN, (UINT)kTurnShow, nullptr);
    }
    DeleteDC(mem);
    ReleaseDC(nullptr, s);
}

static void turnTick() {
    const double t = nowMs() - g_turnAt - kTurnShow;
    if (t >= kTurnFade) {
        turnHide();
        return;
    }
    turnAlpha((BYTE)std::lround(255 * (1 - std::max(0., t) / kTurnFade)));
    SetTimer(g_wnd, TIMER_TURN, 15, nullptr);
}

// ---------- 키 고르기 ----------
static bool g_catch = false;  // 누를 키를 기다리는 중
static const wchar_t* g_catchBad = nullptr;  // 방금 누른 키를 쓸 수 없는 까닭

static void setCatch(bool on) {
    if (g_catch == on) return;
    g_catch = on;
    g_catchBad = nullptr;
    g_pause = on ? g_pause | PAUSE_KEY : g_pause & ~PAUSE_KEY;
    applySettings();
    InvalidateRect(g_wnd, nullptr, FALSE);
}

static std::wstring keyName(int key) {
    std::wstring s;
    const int vk = key & 0xFF, mod = key >> 8;
    if (mod & MOD_CONTROL) s += L"Ctrl + ";
    if (mod & MOD_ALT) s += L"Alt + ";
    if (mod & MOD_SHIFT) s += L"Shift + ";
    if (vk >= VK_F1 && vk <= VK_F24) return s + L"F" + std::to_wstring(vk - VK_F1 + 1);
    if (vk == VK_PAUSE) return s + L"Pause";
    const UINT c = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC_EX);
    wchar_t b[64] = L"";
    if (!GetKeyNameTextW((LONG)((c & 0xFF) << 16 | (c & 0xFF00 ? 1 << 24 : 0)), b, 64))
        swprintf_s(b, L"0x%02X", vk);
    return s + b;
}

// 고른 키는 다른 프로그램에 전달되지 않으므로, 글자나 이동에 쓰는 키는 Ctrl 이나 Alt 와 함께일 때만 받는다
static bool keyFits(int vk, int mod) {
    if (vk == VK_PROCESSKEY || vk == VK_PACKET || (vk == VK_F4 && mod & MOD_ALT)) return false;
    return mod & (MOD_CONTROL | MOD_ALT) || (vk >= VK_F1 && vk <= VK_F24) || vk == VK_INSERT || vk == VK_PAUSE ||
           vk == VK_SCROLL || vk == VK_APPS || (vk >= VK_BROWSER_BACK && vk <= VK_LAUNCH_APP2);
}

// 키를 기다리는 동안 누른 것. 받아들였으면 키, 아니면 0
static int catchKey(int vk) {
    const int mod = (GetKeyState(VK_CONTROL) < 0 ? MOD_CONTROL : 0) | (GetKeyState(VK_MENU) < 0 ? MOD_ALT : 0) |
                    (GetKeyState(VK_SHIFT) < 0 ? MOD_SHIFT : 0);
    if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU || vk == VK_LWIN || vk == VK_RWIN) return 0;
    if (vk == VK_ESCAPE) {
        setCatch(false);
        return 0;
    }
    g_catchBad = nullptr;
    if (!keyFits(vk, mod))
        g_catchBad = L"글자나 이동에 쓰는 키는 Ctrl이나 Alt와 함께 눌러 주세요.";
    else if (!RegisterHotKey(g_wnd, 1, (UINT)mod, (UINT)vk))
        g_catchBad = L"다른 프로그램이 쓰는 키입니다. 다른 키를 눌러 주세요.";
    else
        UnregisterHotKey(g_wnd, 1);
    InvalidateRect(g_wnd, nullptr, FALSE);
    return g_catchBad ? 0 : vk | mod << 8;
}
