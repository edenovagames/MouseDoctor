// 트레이 아이콘 (main.cpp 에 포함되는 파일)
#pragma once
// ---------- 트레이 ----------
static UINT g_taskbarCreated;
static bool g_trayOk = false;
static HICON g_iconOn, g_iconOff;

static NOTIFYICONDATAW trayData() {
    NOTIFYICONDATAW n = {sizeof n};
    n.hWnd = g_wnd;
    n.uID = 1;
    n.uCallbackMessage = WM_TRAY;
    n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    n.hIcon = g_enabled && g_hookOk ? g_iconOn : g_iconOff;
    lstrcpynW(n.szTip,
        T(!g_hookOk     ? L"마우스닥터 - 마우스에 연결하지 못함"
            : g_enabled ? L"마우스닥터 - 마우스 보정 중"
                        : L"마우스닥터 - 보정 꺼짐"),
        128);
    return n;
}

static void trayUpdate() {
    auto n = trayData();
    if (g_trayOk && Shell_NotifyIconW(NIM_MODIFY, &n)) return;
    g_trayOk = Shell_NotifyIconW(NIM_ADD, &n) || Shell_NotifyIconW(NIM_MODIFY, &n);
    if (g_trayOk) KillTimer(g_wnd, TIMER_TRAY);
    // 로그인 직후 작업 표시줄이 아직 없으면 될 때까지 재시도
    else
        SetTimer(g_wnd, TIMER_TRAY, 2000, nullptr);
}

static void trayBalloon(const wchar_t* text) {
    auto n = trayData();
    n.uFlags |= NIF_INFO;
    n.dwInfoFlags = NIIF_USER | NIIF_LARGE_ICON;
    lstrcpynW(n.szInfoTitle, T(kName), 64);
    lstrcpynW(n.szInfo, T(text), 256);
    Shell_NotifyIconW(NIM_MODIFY, &n);
}
