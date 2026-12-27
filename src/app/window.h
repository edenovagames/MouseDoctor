// 설정 창: 크기와 위치, 단추 명령, 창 메시지 (main.cpp 에 포함되는 파일). 그리기와 입력은 ui/
#pragma once
// ---------- 설정 창 ----------
static double g_copied = 0;  // 메일 주소를 복사했다는 표시를 보일 때까지
static void command(int id);
static void setSlider(int id, int v);
static void setGuide(int page);
static void refreshUi();
#include "../ui/ui.h"

// 창은 두 가지 상태뿐이다: 크기가 정해진 작은 창과 최대화
static const DWORD kStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX;

static MONITORINFO monitorOf(HWND w) {
    MONITORINFO m = {sizeof m};
    GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &m);
    return m;
}

// 작은 창의 크기. 제목 줄을 그리지 않으므로 창 크기와 안쪽 크기가 같다. 화면이 좁으면 비율대로 줄인다
static SIZE smallSize(const RECT& work, int dpi) {
    const float w = kW * dpi / 96, h = (kH + kBar) * dpi / 96,
                z = g_testDpi ? kZoom
                              : std::min(kZoom, std::min((work.right - work.left) / w, (work.bottom - work.top) / h));
    return {std::lround(w * z), std::lround(h * z)};
}

// 작은 창을 지금 모니터와 배율에 맞는 크기로, 화면 밖으로 나가지 않게
static void fitWindow() {
    if (IsZoomed(g_wnd)) return;  // 최대화된 창은 Windows 가 맞춘다
    RECT r, k = monitorOf(g_wnd).rcWork;
    GetWindowRect(g_wnd, &r);
    SIZE s = smallSize(k, g_dpi);
    SetWindowPos(g_wnd, nullptr, std::max(k.left, std::min(r.left, k.right - s.cx)),
        std::max(k.top, std::min(r.top, k.bottom - s.cy)), s.cx, s.cy,
        SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE);
}

static void savePlace() {
    WINDOWPLACEMENT p = {sizeof p};
    if (!g_wnd || !GetWindowPlacement(g_wnd, &p)) return;
    p.showCmd = SW_SHOWNORMAL;
    p.flags = 0;
    RegSetKeyValueW(HKEY_CURRENT_USER, regKey(), L"Window", REG_BINARY, &p, sizeof p);
}

// 위치만 이어받는다. 크기는 정해져 있다
static void loadPlace() {
    WINDOWPLACEMENT p;
    DWORD cb = sizeof p;
    if (RegGetValueW(HKEY_CURRENT_USER, regKey(), L"Window", RRF_RT_REG_BINARY, nullptr, &p, &cb) == ERROR_SUCCESS &&
        cb == sizeof p &&
        p.length == sizeof p
        // 그 모니터가 지금은 없으면 가운데
        && MonitorFromRect(&p.rcNormalPosition, MONITOR_DEFAULTTONULL)) {
        p.showCmd = SW_HIDE;
        p.flags = 0;
        SetWindowPlacement(g_wnd, &p);
    }
    fitWindow();
}

// 최대화한 창의 안쪽: 작업 표시줄을 뺀 화면. 작업 표시줄이 자동으로 숨는 쪽은 커서를 대면 나올 수 있게 조금 비워 둔다
static RECT maxRect(HWND w) {
    MONITORINFO m = monitorOf(w);
    RECT r = m.rcWork;
    for (UINT e = 0; e < 4; ++e) {
        APPBARDATA a = {sizeof a};
        a.uEdge = e;
        a.rc = m.rcMonitor;
        if (SHAppBarMessage(ABM_GETAUTOHIDEBAREX, &a))
            (e == ABE_LEFT       ? r.left
                : e == ABE_TOP   ? r.top
                : e == ABE_RIGHT ? r.right
                                 : r.bottom) += e == ABE_LEFT || e == ABE_TOP ? 2 : -2;
    }
    return r;
}

static void setGuide(int page) {
    if (g_guide && !page) setDword(L"GuideSeen", 2);
    g_guide = page;
    g_focus = page ? ID_NEXT : 0;
    g_hot = 0;
    InvalidateRect(g_wnd, nullptr, FALSE);
}

static void refreshUi() {
    g_autorun = autorunOn();
    InvalidateRect(g_wnd, nullptr, FALSE);
    trayUpdate();
}

static void setSlider(int id, int v) {
    Settings& c = g_settings;
    if (id == SL_SENS)
        c.scroll.sens = v / 100.;
    else if (id == SL_ACCEL)
        c.scroll.accel = v;
    else if (id == SL_CLICKMS)
        c.clickMs = v;
    else if (id == SL_STILLPX)
        c.ptr.px = v;
    else
        return;
    applySettings();
    InvalidateRect(g_wnd, nullptr, FALSE);
}

static void openLink(const std::wstring& u) {
    // 검사 중에는 열지 않고 적어 둔다
    if (g_test)
        RegSetKeyValueW(HKEY_CURRENT_USER, regKey(), L"LastLink", REG_SZ, u.c_str(), (DWORD)((u.size() + 1) * 2));
    else
        ShellExecuteW(g_wnd, L"open", u.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

static void copyMail() {
    if (g_test)
        openLink(std::wstring(L"copy:") + kMail);
    else {
        size_t n = (wcslen(kMail) + 1) * 2;
        HGLOBAL m = GlobalAlloc(GMEM_MOVEABLE, n);
        if (!m) return;
        memcpy(GlobalLock(m), kMail, n);
        GlobalUnlock(m);
        if (!OpenClipboard(g_wnd)) {
            GlobalFree(m);
            return;
        }
        EmptyClipboard();
        bool ok = SetClipboardData(CF_UNICODETEXT, m) != nullptr;
        CloseClipboard();
        if (!ok) {
            GlobalFree(m);
            return;
        }
    }
    g_copied = nowMs() + 2000;
    SetTimer(g_wnd, TIMER_COPIED, 2050, nullptr);
    InvalidateRect(g_wnd, nullptr, FALSE);
}

// 누른 자리 바로 아래에 메뉴를 띄우고 고른 것을 실행한다
static void popup(int id, HMENU m) {
    auto* h = find(id);
    if (h) {
        RECT r = px(h->r);
        POINT p = {r.left + g_panelAt.x, r.bottom + g_panelAt.y};
        ClientToScreen(g_wnd, &p);
        id = TrackPopupMenu(m, TPM_RETURNCMD, p.x, p.y, 0, g_wnd, nullptr);
    }
    DestroyMenu(m);
    if (h && id) command(id);
}

// 버튼 역할 고르기
static void roleMenu(int b) {
    HMENU m = CreatePopupMenu();
    for (int i = 0; i < 7; ++i)
        AppendMenuW(m, MF_STRING | (g_settings.map[b] == i ? MF_CHECKED : 0), ID_ROLE0 + b * 10 + i, T(kRole[i]));
    popup(ID_MAP0 + b, m);
}

// 방향 전환 키 고르기
static void trigMenu() {
    HMENU m = CreatePopupMenu();
    for (int i = 0; i < 3; ++i)
        AppendMenuW(m, MF_STRING | (g_settings.trig == i ? MF_CHECKED : 0), ID_TRIG0 + i, T(kTrig[i]));
    popup(ID_TRIG, m);
}

// 언어 이름은 늘 그 언어로 적는다. 모르는 언어로 바뀌어도 되돌릴 수 있다
static void langMenu() {
    HMENU m = CreatePopupMenu();
    AppendMenuW(
        m, MF_STRING | (g_langId ? 0 : MF_CHECKED), ID_LANG0, say(L"시스템 (%s)", kLangs[systemLang()].name).c_str());
    for (int i = 0; i < kLangCount; ++i)
        AppendMenuW(m, MF_STRING | (g_langId == kLangs[i].id ? MF_CHECKED : 0), ID_LANG0 + 1 + i, kLangs[i].name);
    popup(ID_LANG, m);
}

// 작업 표시줄과 Alt+Tab 에 보이는 이름
static std::wstring windowTitle() { return std::wstring(T(kName)) + (g_test ? L" Test" : L""); }

static void saveLog() {
    std::wstring d = dataDir();
    std::wstring f = d + L"\\wheel-log.csv";
    FILE* fp = nullptr;
    if (_wfopen_s(&fp, f.c_str(), L"w") || !fp) {
        MessageBoxW(g_wnd, T(L"기록 파일을 저장하지 못했습니다."), T(kName), MB_ICONWARNING);
        return;
    }
    auto ev = recent(-1);
    double t0 = ev.empty() ? 0 : ev[0].t;
    fprintf(fp,
        "# v7 manual=%d strength=%d fixed=%llu\nms,mouse,output\n",
        g_settings.manual, g_strength.load(), g_fixed.load());
    for (auto& e : ev) fprintf(fp, "%.1f,%d,%d\n", e.t - t0, e.in, e.out);
    fprintf(fp, "# clicks ms=%.0f drag=%d sens=%.2f accel=%d still=%d spike=%d\ngap_ms,second_press_ms\n",
        g_settings.click.ms, g_settings.click.drag, g_settings.scroll.sens, g_settings.scroll.accel,
        g_settings.ptr.still, g_settings.ptr.spike);
    for (unsigned i = 0, n = std::min(g_sampleHead.load(), kSamples); i < n; ++i) {
        unsigned x = g_sample[i];
        fprintf(fp, "%u,%u\n", x >> 16, x & 0xFFFF);
    }
    fclose(fp);
    if (!g_test)
        ShellExecuteW(nullptr, L"open", L"explorer.exe", (L"/select,\"" + f + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
}

static void showUi() {
    fitClicks();
    // 예전 안내만 본 사람에게는 새 기능부터
    if (!g_guide) {
        DWORD seen = getDword(L"GuideSeen", 0);
        if (seen < 2) setGuide(seen ? 3 : 1);
    }
    // 안내를 다 본 뒤 진단을 마치지 않고 창을 닫았다
    if (!g_guide && !g_diag && getDword(L"DiagDue", 0)) diagOpen();
    g_focusVis = false;
    refreshUi();
    if (!IsWindowVisible(g_wnd) && motionOn()) g_sweep = nowMs();
    ShowWindow(g_wnd, IsIconic(g_wnd) ? SW_RESTORE : SW_SHOW);
    SetForegroundWindow(g_wnd);
    SetTimer(g_wnd, TIMER_ANIM, 50, nullptr);
}

static void command(int id) {
    if (diagCommand(id)) return;
    switch (id) {
    case ID_TOGGLE:
        g_enabled = !g_enabled;
        applySettings();
        break;
    case ID_WEAK:
    case ID_NORMAL:
    case ID_STRONG:
        g_strength = id - ID_WEAK;
        g_settings.manual = false;
        applySettings();
        break;
    case ID_MODE0:
    case ID_MODE0 + 1:
        g_settings.manual = id != ID_MODE0;
        applySettings();
        break;
    case ID_TRIG: trigMenu(); return;
    case ID_TRIG0: setCatch(true); return;
    case ID_TRIG0 + 1:
    case ID_TRIG0 + 2:
        g_settings.trig = id - ID_TRIG0;
        applySettings();
        break;
    case ID_AUTORUN: setAutorun(!autorunOn()); break;
    case ID_LOG: saveLog(); return;
    case ID_OPEN: showUi(); return;
    case ID_GUIDE: setGuide(1); return;
    case ID_PREV:
        if (g_guide > 1) setGuide(g_guide - 1);
        return;
    case ID_NEXT:
        if (!g_guide) return;
        setGuide(g_guide < kGuidePages ? g_guide + 1 : 0);
        if (!g_guide && diagPending()) {
            setDword(L"DiagDue", 1);
            diagOpen();
        }
        return;
    case ID_EXIT: DestroyWindow(g_wnd); return;
    case ID_SITE: openLink(kSite); return;
    case ID_DISCORD: openLink(kDiscord); return;
    case ID_MAIL: openLink(std::wstring(L"mailto:") + kMail); return;
    case ID_COPYMAIL: copyMail(); return;
    case ID_RESET:
        g_sheet = 3;
        for (bool& b : g_wipe) b = true;
        g_focus = ID_SHEETEND;
        g_hot = 0;
        InvalidateRect(g_wnd, nullptr, FALSE);
        return;
    case ID_RESET0:
    case ID_RESET0 + 1:
    case ID_RESET0 + 2:
        if (g_sheet != 3) return;
        g_wipe[id - ID_RESET0] = !g_wipe[id - ID_RESET0];
        InvalidateRect(g_wnd, nullptr, FALSE);
        return;
    case ID_RESETGO:  // 횟수만 0으로. 설정, 기준 시간을 정하는 클릭 표본은 남긴다
        if (g_sheet != 3 || !(g_wipe[0] || g_wipe[1] || g_wipe[2])) return;
        if (g_wipe[0]) g_fixed = 0;
        if (g_wipe[1])
            for (int b = 0; b < BTN_COUNT; ++b) {
                g_clickFixed[b] = g_clickBroken[b] = g_presses[b] = 0;
                g_lastGap[b] = 0;
            }
        if (g_wipe[2]) g_ptrFixed = 0;
        command(ID_SHEETEND);
        break;
    case ID_LICENSE:
    case ID_CHANGES:
    case ID_SHEETEND:
        if (id == ID_SHEETEND) {
            g_focus = g_sheet == 1 ? ID_LICENSE : g_sheet == 2 ? ID_CHANGES : ID_RESET;
            g_sheet = 0;
            g_paras.clear();
        } else {
            g_sheet = id == ID_LICENSE ? 1 : 2;
            loadSheet(g_sheet);
            g_focus = ID_SHEETEND;
        }
        g_hot = 0;
        InvalidateRect(g_wnd, nullptr, FALSE);
        return;
    case ID_WFULL: ShowWindow(g_wnd, IsZoomed(g_wnd) ? SW_RESTORE : SW_MAXIMIZE); return;
    case ID_WMIN: ShowWindow(g_wnd, SW_MINIMIZE); return;
    case ID_WCLOSE: PostMessageW(g_wnd, WM_CLOSE, 0, 0); return;
    case ID_MSLESS:
    case ID_MSMORE:
        if (g_settings.clickAuto) return;
        setSlider(SL_CLICKMS, std::min(ClickFilter::kMaxMs,
                                  std::max(ClickFilter::kMinMs, g_settings.clickMs + (id == ID_MSMORE ? 1 : -1))));
        break;
    case ID_THEME0:
    case ID_THEME0 + 1:
    case ID_THEME0 + 2:
        g_theme = id - ID_THEME0;
        loadTheme();
        break;
    case ID_LANG: langMenu(); return;
    default: {
        Settings& c = g_settings;
        if (id >= ID_GO0 && id < ID_GO0 + 8) id += ID_TAB0 - ID_GO0;
        if (id >= ID_TAB0 && id < ID_TAB0 + 8) {
            g_page = id - ID_TAB0;
            refreshUi();
            return;
        }
        if (id >= ID_LANG0 && id <= ID_LANG0 + kLangCount) {
            setLang(id > ID_LANG0 ? kLangs[id - ID_LANG0 - 1].id : 0);
            SetWindowTextW(g_wnd, windowTitle().c_str());
            g_backdropStale = true;  // 그래프 바탕에도 글이 있다
            break;
        }
        if (id >= ID_MAP0 + BTN_M && id < ID_MAP0 + BTN_COUNT) {
            roleMenu(id - ID_MAP0);
            return;
        }
        int rb = (id - ID_ROLE0) / 10, rr = (id - ID_ROLE0) % 10;
        bool* flag = id == ID_WHOLE       ? &c.scroll.whole
                     : id == ID_CLICK     ? &c.click.on
                     : id == ID_CLICKAUTO ? &c.clickAuto
                     : id == ID_DRAG      ? &c.click.drag
                     : id == ID_STILL     ? &c.ptr.still
                     : id == ID_SPIKE     ? &c.ptr.spike
                                          : nullptr;
        // 자동에서 직접으로 바꾸면 지금 값에서 시작
        if (id == ID_CLICKAUTO) c.clickMs = (int)std::lround(c.click.ms);
        if (flag)
            *flag = !*flag;
        else if (id == ID_SCROLLRESET)
            c.scroll = {};
        else if (id >= ID_ROLE0 && rb >= BTN_M && rb < BTN_COUNT && rr < 7)
            c.map[rb] = rr;
        else
            return;
        applySettings();
    }
    }
    saveAll();
    refreshUi();
}

static void trayMenu() {
    HMENU m = CreatePopupMenu(), s = CreatePopupMenu();
    const wchar_t* names[] = {L"약", L"보통", L"강"};
    for (int i = 0; i < 3; ++i)
        AppendMenuW(
            s, MF_STRING | (!g_settings.manual && i == g_strength ? MF_CHECKED : 0), ID_WEAK + i, T(names[i]));
    AppendMenuW(s, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(s, MF_STRING | (g_settings.manual ? MF_CHECKED : 0), ID_MODE0 + 1, T(L"직접 전환"));
    AppendMenuW(m, MF_STRING, ID_OPEN, T(L"마우스닥터 열기"));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING | (g_enabled ? MF_CHECKED : 0), ID_TOGGLE, T(L"마우스 보정"));
    AppendMenuW(m, MF_POPUP, (UINT_PTR)s, T(L"휠 튐 보정"));
    AppendMenuW(m, MF_STRING | (autorunOn() ? MF_CHECKED : 0), ID_AUTORUN, T(L"Windows 시작 시 자동 실행"));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, ID_EXIT, T(L"완전히 끝내기"));
    SetMenuDefaultItem(m, ID_OPEN, FALSE);
    POINT p;
    GetCursorPos(&p);
    SetForegroundWindow(g_wnd);
    int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, g_wnd, nullptr);
    PostMessageW(g_wnd, WM_NULL, 0, 0);
    DestroyMenu(m);
    if (id) command(id);
}

static LRESULT CALLBACK wndProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    // 탐색기가 재시작됨
    if (msg == g_taskbarCreated && msg) {
        g_trayOk = false;
        trayUpdate();
        return 0;
    }
    // 방향을 바꿀 키를 기다리는 중
    if (g_catch) {
        if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) {
            if (int k = catchKey((int)wp)) {
                g_settings.key = k;
                g_settings.trig = 0;
                setCatch(false);
                saveAll();
            }
            return 0;
        }
        if (msg == WM_LBUTTONDOWN || msg == WM_CLOSE || (msg == WM_ACTIVATE && LOWORD(wp) == WA_INACTIVE))
            setCatch(false);
    }
    switch (msg) {
    case WM_TURNED:
        turnShow(wp ? 1 : -1);
        if (g_page < 2 && IsWindowVisible(w)) InvalidateRect(w, nullptr, FALSE);
        return 0;
    case WM_CREATE: {
        g_wnd = w;
        g_dpi = g_testDpi ? g_testDpi : GetDpiForWindow(w);
        loadTheme();
        WTSRegisterSessionNotification(w, NOTIFY_FOR_THIS_SESSION);
        SetTimer(w, TIMER_SAVE, 60000, nullptr);
        return 0;
    }
    case WM_COMMAND:
        if (!HIWORD(wp)) command(LOWORD(wp));
        return 0;
    case WM_SETTINGCHANGE:
    case WM_SYSCOLORCHANGE:
    case WM_THEMECHANGED:
        if (msg != WM_SETTINGCHANGE || (lp && !lstrcmpW((LPCWSTR)lp, L"ImmersiveColorSet")) ||
            wp == SPI_SETHIGHCONTRAST)
            loadTheme();
        break;
    case WM_MOUSEMOVE:
    case WM_MOUSELEAVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_CAPTURECHANGED:
    case WM_KEYDOWN:
    case WM_MOUSEWHEEL:
        if (uiInput(w, msg, wp, lp)) return 0;
        break;
    case WM_SETCURSOR:
        if (uiInput(w, msg, wp, lp)) return TRUE;
        break;
    case WM_ERASEBKGND: return 1;
    // Windows 의 제목 줄 대신 앱이 그린 단추를 쓴다. 창 스타일은 남겨
    // 두어 그림자, 최소화 효과, 창 메뉴(Alt+Space)는 그대로다
    case WM_NCCALCSIZE:
        if (IsZoomed(w)) *(RECT*)lp = maxRect(w);
        return 0;
    case WM_NCHITTEST: return hitTest(w, lp);
    case WM_NCACTIVATE: return DefWindowProcW(w, msg, wp, -1);
    // WM_NCUAHDRAWCAPTION, WM_NCUAHDRAWFRAME: 예전 모양의 제목 줄을 덧그리지 않게 한다
    case 0xAE:
    case 0xAF: return 0;
    case WM_SIZE:
        if (wp == SIZE_MINIMIZED) return 0;
        if (g_full != (wp == SIZE_MAXIMIZED)) {
            g_full = !g_full;
            g_hot = 0;
            frameLook(w, g_full);
        }
        layout(w);
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    case WM_DISPLAYCHANGE:
        if (!IsIconic(w)) fitWindow();
        break;
    // 작은 창의 크기는 바꿀 수 없다
    case WM_WINDOWPOSCHANGING: {
        auto* p = (WINDOWPOS*)lp;
        if (p->flags & SWP_NOSIZE || IsZoomed(w) || IsIconic(w) || (g_test && getDword(L"AnySize", 0))) break;
        SIZE s = smallSize(monitorOf(w).rcWork, g_dpi);
        p->cx = s.cx;
        p->cy = s.cy;
        return 0;
    }
    case WM_PAINT: paint(w); return 0;
    case WM_TIMER:
        if (wp == TIMER_ANIM) {
            static unsigned last, lastUi;
            static unsigned long long lastFixed;
            static double until;
            unsigned h = g_head, n = g_uiTick;
            unsigned long long f = g_fixed;
            if (h != last) {
                last = h;
                until = nowMs() + 6500;
            }
            bool stat = n != lastUi || f != lastFixed;
            lastUi = n;
            lastFixed = f;
            if (g_diag) diagTick();
            if (g_guide || g_diag || IsIconic(w)) return 0;
            if (g_test) setDword(L"Frames", g_frames);
            if (stat && g_page == 0)
                repaint(w, g_stats);
            else if (stat && g_page == 2)
                InvalidateRect(w, nullptr, FALSE);
            if (g_page < 2 && nowMs() < until) {
                if (g_page)
                    repaint(w, g_graph);
                else if (stepSpeed())
                    repaint(w, g_gauge);
            }
        } else if (wp == TIMER_FX)
            fxTick(w);
        else if (wp == TIMER_COPIED) {
            KillTimer(w, TIMER_COPIED);
            InvalidateRect(w, nullptr, FALSE);
        } else if (wp == TIMER_TURN)
            turnTick();
        else if (wp == TIMER_TRAY)
            trayUpdate();
        else if (wp == TIMER_SAVE) {
            static int n;
            fitClicks();
            if (++n % 10 == 0) saveAll();
            if (g_page == 1) InvalidateRect(w, nullptr, FALSE);
        }
        return 0;
    case WM_DPICHANGED: {
        g_dpi = HIWORD(wp);
        auto* r = (RECT*)lp;
        if (g_full)
            SetWindowPos(
                w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        // 끌어 옮기는 중일 수 있으니 위치는 Windows 가 준 대로
        else {
            SIZE s = smallSize(monitorOf(w).rcWork, g_dpi);
            SetWindowPos(w, nullptr, r->left, r->top, s.cx, s.cy, SWP_NOZORDER | SWP_NOACTIVATE);
        }
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    }
    case WM_TRAY:
        if (LOWORD(lp) == WM_LBUTTONUP)
            showUi();
        else if (LOWORD(lp) == WM_RBUTTONUP || LOWORD(lp) == WM_CONTEXTMENU)
            trayMenu();
        return 0;
    case WM_SHOWUI: showUi(); return 0;
    case WM_HOOKSTATE: refreshUi(); return 0;
    case WM_CLOSE:  // 닫기 = 트레이로 숨김
        ShowWindow(w, SW_HIDE);
        KillTimer(w, TIMER_ANIM);
        KillTimer(w, TIMER_FX);
        if (g_guide) setGuide(0);
        if (g_diag) setDiag(0);
        if (g_sheet) command(ID_SHEETEND);
        saveAll();
        releaseGfx();
        if (!getDword(L"TrayTip", 0)) {
            setDword(L"TrayTip", 1);
            trayBalloon(L"트레이에서 계속 마우스를 보정하고 있습니다.");
        }
        return 0;
    case WM_POWERBROADCAST:
        if (wp == PBT_APMRESUMEAUTOMATIC) PostMessageW(g_hookWnd, WM_REHOOK, 0, 0);
        return TRUE;
    case WM_WTSSESSION_CHANGE:
        if (wp == WTS_SESSION_UNLOCK || wp == WTS_CONSOLE_CONNECT) PostMessageW(g_hookWnd, WM_REHOOK, 0, 0);
        return 0;
    case WM_ENDSESSION:
        if (wp) {
            fitClicks();
            saveAll();
        }
        return 0;
    case WM_DESTROY: {
        stopScene();
        fitClicks();
        saveAll();
        auto n = trayData();
        Shell_NotifyIconW(NIM_DELETE, &n);
        WTSUnRegisterSessionNotification(w);
        PostQuitMessage(0);
        return 0;
    }
    }
    return DefWindowProcW(w, msg, wp, lp);
}
