// 마우스 신호를 받는 훅 스레드와 바꾼 신호를 내보내는 스레드 (main.cpp 에 포함되는 파일)
#pragma once
// ---------- 훅 스레드 ----------
static WheelFilter g_filter;
static WheelLock g_lock;
static bool g_manual = false;  // 직접 전환이 작동 중
static HHOOK g_hook;
static double g_lastWheel = -1e9;
static bool g_wasOn = true;

static void send(INPUT& in) {
    in.type = INPUT_MOUSE;
    in.mi.dwExtraInfo = g_test ? kTagTestOut : kTagOurs;
    SendInput(1, &in, sizeof in);
}

static void emitWheel(int delta) {
    INPUT in = {};
    in.mi.dwFlags = MOUSEEVENTF_WHEEL;
    in.mi.mouseData = (DWORD)delta;
    send(in);
}

static const DWORD kBtnFlag[BTN_COUNT][2] = {{MOUSEEVENTF_LEFTUP, MOUSEEVENTF_LEFTDOWN},
    {MOUSEEVENTF_RIGHTUP, MOUSEEVENTF_RIGHTDOWN}, {MOUSEEVENTF_MIDDLEUP, MOUSEEVENTF_MIDDLEDOWN},
    {MOUSEEVENTF_XUP, MOUSEEVENTF_XDOWN}, {MOUSEEVENTF_XUP, MOUSEEVENTF_XDOWN}};

static void emitButton(int b, bool down) {
    // 왼손잡이 설정이면 Windows 가 다시 뒤집는다
    if (b <= BTN_R && GetSystemMetrics(SM_SWAPBUTTON)) b ^= 1;
    INPUT in = {};
    in.mi.dwFlags = kBtnFlag[b][down];
    in.mi.mouseData = b == BTN_X1 ? XBUTTON1 : b == BTN_X2 ? XBUTTON2 : 0;
    send(in);
}

// 내보내기 전용 스레드. 훅 스레드가 직접 SendInput 을 부르면, 그 사이 들어온 다른 마우스 입력이 훅 스레드를
// 기다리면서 서로 막혀 훅 제한 시간(약 300ms)만큼 마우스 전체가 멈춘다
static DWORD g_emitTid;

static DWORD WINAPI emitThread(void* ready) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    // 메시지 큐 생성
    MSG m;
    PeekMessageW(&m, nullptr, 0, 0, PM_NOREMOVE);
    SetEvent((HANDLE)ready);
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (m.message == WM_EMIT)
            emitWheel((int)(INT_PTR)m.wParam);
        else if (m.message == WM_EMITBTN)
            emitButton((int)m.wParam, m.lParam != 0);
    }
    return 0;
}

static void wheelLater(int delta) {
    if (delta) PostThreadMessageW(g_emitTid, WM_EMIT, (WPARAM)(INT_PTR)delta, 0);
}

static void buttonLater(int b, bool down) { PostThreadMessageW(g_emitTid, WM_EMITBTN, (WPARAM)b, down); }

static void publish() {
    static unsigned long long last = 0;
    const unsigned long long now = g_filter.suppressed + g_lock.suppressed;
    g_fixed += now - last;
    last = now;
}

static ScrollGain g_gain;

// 휠 신호 하나를 판단한다. true = 그대로 통과
static bool processWheel(int s, int notches) {
    double t = nowMs();
    FilterAction a = g_manual ? g_lock.onTick(t, s) : g_filter.onTick(t, s);
    int out = a.pass ? s * notches : a.inject;
    // 통과하는 칸도 못 움직인 만큼을 조금 얹을 수 있다
    double size = a.pass ? (notches - 1 + a.share) / notches : a.share;
    record(t, s, out, false, size);
    publish();
    if (a.pass && a.share == 1 && g_gain.idle()) return true;
    if (out) wheelLater(g_gain.delta(t, out > 0 ? 1 : -1, std::abs(out) * size));
    return false;
}

// ---------- 클릭과 포인터 (훅 스레드) ----------
static Settings g_hookSettings;
static ClickFilter g_click;
static PointerFilter g_ptr;
static bool g_ptrOn = false;
// 누를 때 정한 역할(보정을 꺼도 적용). 뗄 때까지 유지한다 (-1 = 사용 안 함)
static int g_pressedRole[BTN_COUNT] = {0, 1, 2, 3, 4};

// 고른 키를 받는다. 키 입력을 엿보지 않고 Windows 에 그 키 하나만 등록한다
static void applyKey() {
    static int now = 0;
    const int want = g_manual && !g_hookSettings.trig ? g_hookSettings.key : 0;
    if (want == now) return;
    if (now) UnregisterHotKey(g_hookWnd, 1);
    const bool ok = !want || RegisterHotKey(g_hookWnd, 1, (UINT)(want >> 8) | MOD_NOREPEAT, (UINT)(want & 0xFF));
    now = ok ? want : 0;
    if (g_keyOk.exchange(ok) != ok) PostMessageW(g_wnd, WM_HOOKSTATE, 0, 0);
}

// 방향을 바꾼다. 누를 때 떨려도 한 번만 바꾼다
static void turnNow() {
    static double last = -1e9;
    const double t = nowMs();
    if (!g_manual || t - last < 150) return;
    last = t;
    g_lock.flip();
    g_lockDir = g_lock.dir;
    PostMessageW(g_wnd, WM_TURNED, g_lock.dir > 0, 0);
}

static void applyLive() {
    const bool manual = g_enabled && g_hookSettings.manual;
    if (manual != g_manual) {
        g_manual = manual;
        g_filter.reset();
        g_lock.reset();
        g_lockDir = g_lock.dir;
    }
    g_filter.rule = TurnRule::of(g_strength);
    g_click.rule = g_hookSettings.click;
    g_click.rule.on = g_hookSettings.click.on && g_enabled;
    g_gain.rule = g_hookSettings.scroll;
    g_ptr.rule = g_hookSettings.ptr;
    g_ptrOn = g_enabled && (g_hookSettings.ptr.still || g_hookSettings.ptr.spike);
}

static void sendRole(int b, bool down) {
    if (g_pressedRole[b] >= 0) buttonLater(g_pressedRole[b], down);
}

static void armClick() {
    double d = g_click.deadline();
    if (d > 0)
        SetTimer(g_hookWnd, TIMER_CLICK, (UINT)std::max(1.0, d - nowMs()), nullptr);
    else
        KillTimer(g_hookWnd, TIMER_CLICK);
}

static void flushClicks(double t) {
    for (int b; (b = g_click.due(t)) >= 0;) sendRole(b, false);
    armClick();
}

// 버튼 신호 하나를 판단한다. true = 그대로 통과
static bool processButton(int b, bool down) {
    double t = nowMs();
    static double turnUp = -1e9;  // 방향을 바꾸는 옆 버튼을 마지막으로 뗀 때
    const bool turner = g_manual && b > BTN_M && g_hookSettings.trig == b - BTN_M;
    bool pass, held = g_click.deadline() > 0;
    logBtn(t, b, down);
    if (down) {
        ++g_presses[b];
        int r = g_click.onDown(b, t);
        if (r == ClickFilter::UpThenDown) sendRole(b, false);
        // 방향을 바꾸는 옆 버튼의 원래 기능은 쉰다
        if (r && turner) {
            g_pressedRole[b] = -1;
            // 떼자마자 다시 눌린 것은 오래 누른 뒤라도 고장이다. 사람은 이렇게 빨리 다시 누르지 못한다
            if (t - turnUp >= 60) turnNow();
        } else if (r)
            g_pressedRole[b] = !g_hookSettings.map[b] ? b : g_hookSettings.map[b] == 6 ? -1 : g_hookSettings.map[b] - 1;
        pass = r == ClickFilter::Pass && g_pressedRole[b] == b;
        if (r && !pass) sendRole(b, true);
    } else {
        if (turner) turnUp = t;
        bool r = g_click.onUp(b, t);
        pass = r && g_pressedRole[b] == b;
        if (r && !pass) sendRole(b, false);
        if (g_click.fresh) {
            g_click.fresh = false;
            unsigned h = g_sampleHead,
                     v = (unsigned)g_click.sample.gap << 16 | (unsigned)std::min(65535, g_click.sample.len);
            g_sample[h % kSamples] = v;
            g_sampleHead.store(h + 1, std::memory_order_release);
            g_lastGap[b] = g_click.sample.gap;
        }
    }
    static unsigned f[BTN_COUNT], k[BTN_COUNT];
    g_clickFixed[b] += g_click.fixed[b] - f[b];
    f[b] = g_click.fixed[b];
    g_clickBroken[b] += g_click.broken[b] - k[b];
    k[b] = g_click.broken[b];
    if (held || g_click.deadline() > 0) armClick();
    ++g_uiTick;
    return pass;
}

static bool processMove(POINT to) {
    POINT at;
    if (!GetCursorPos(&at)) return true;
    if (g_watch) logMove(nowMs(), to.x - at.x, to.y - at.y);
    bool pass = !g_ptrOn || g_ptr.onMove(nowMs(), to.x - at.x, to.y - at.y);
    if (!pass) {
        ++g_ptrFixed;
        ++g_uiTick;
    }
    return pass;
}

static LRESULT CALLBACK hookProc(int code, WPARAM wp, LPARAM lp) {
    if (code != HC_ACTION || (wp == WM_MOUSEMOVE && !g_ptrOn && !g_watch)) return CallNextHookEx(nullptr, code, wp, lp);
    auto* m = (MSLLHOOKSTRUCT*)lp;
    // 터치·펜이 만든 마우스 신호
    bool injected = (m->flags & LLMHF_INJECTED) != 0, touch = (m->dwExtraInfo & 0xFFFFFF00) == 0xFF515700;
    // 다른 프로그램이 만든 입력은 건드리지 않는다
    bool ours = g_test ? injected && m->dwExtraInfo == kTagTestIn : !injected && !touch;
    if (!ours) return CallNextHookEx(nullptr, code, wp, lp);
    bool on = g_enabled;
    if (on != g_wasOn) {
        g_filter.reset();
        g_wasOn = on;
        applyLive();
    }

    if (wp == WM_MOUSEMOVE)
        return (!g_ptrOn && !g_watch) || processMove(m->pt) ? CallNextHookEx(nullptr, code, wp, lp) : 1;
    if (wp == WM_MOUSEWHEEL) {
        int delta = (short)HIWORD(m->mouseData);
        if (!delta) return CallNextHookEx(nullptr, code, wp, lp);
        double t = nowMs();
        g_lastWheel = t;
        ++g_total;
        int s = delta > 0 ? 1 : -1, notches = std::abs(delta) / WHEEL_DELTA;
        const bool fine = std::abs(delta) % WHEEL_DELTA != 0;  // 120 단위가 아닌 정밀 휠/터치패드
        if (!on || fine) {
            record(t, s, s, fine);
            if (fine || g_gain.idle()) return CallNextHookEx(nullptr, code, wp, lp);
            // 보정을 꺼도 스크롤 속도는 그대로 적용한다
            wheelLater(g_gain.delta(t, s, notches));
            return 1;
        }
        // 한 번에 여러 칸이 와도 방향 증거로는 한 번만 센다
        return processWheel(s, notches) ? CallNextHookEx(nullptr, code, wp, lp) : 1;
    }
    int b = -1;
    bool x2 = HIWORD(m->mouseData) == XBUTTON2,
         down = wp == WM_LBUTTONDOWN || wp == WM_RBUTTONDOWN || wp == WM_MBUTTONDOWN || wp == WM_XBUTTONDOWN;
    if (wp == WM_LBUTTONDOWN || wp == WM_LBUTTONUP)
        b = BTN_L;
    else if (wp == WM_RBUTTONDOWN || wp == WM_RBUTTONUP)
        b = BTN_R;
    else if (wp == WM_MBUTTONDOWN || wp == WM_MBUTTONUP)
        b = BTN_M;
    else if (wp == WM_XBUTTONDOWN || wp == WM_XBUTTONUP)
        b = x2 ? BTN_X2 : BTN_X1;
    return b < 0 || processButton(b, down) ? CallNextHookEx(nullptr, code, wp, lp) : 1;
}

static void rehook() {
    HHOOK h = SetWindowsHookExW(WH_MOUSE_LL, hookProc, g_inst, 0);
    if (h) {
        if (g_hook) UnhookWindowsHookEx(g_hook);
        g_hook = h;
    }
    bool ok = h != nullptr;
    if (g_hookOk.exchange(ok) != ok) PostMessageW(g_wnd, WM_HOOKSTATE, 0, 0);
}

static LRESULT CALLBACK hookWndProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_TIMER:
        if (wp == TIMER_CLICK)
            flushClicks(nowMs() + 1);
        // Windows 가 훅을 조용히 떼어냈을 때를 대비한 주기적 재설치
        else {
            applyKey();  // 다른 프로그램이 쓰던 키가 풀렸을 수 있다
            if (nowMs() - g_lastWheel > 1500) rehook();
        }
        return 0;
    case WM_HOTKEY: turnNow(); return 0;
    case WM_REHOOK: rehook(); return 0;
    case WM_SETTINGS: {
        auto* c = (Settings*)lp;
        g_hookSettings = *c;
        delete c;
        applyLive();
        applyKey();
        return 0;
    }
    // 화면 검사용
    case WM_TESTTICK:
        if (g_test) processWheel(wp ? 1 : -1, 1);
        return 0;
    case WM_TESTBTN:
        if (g_test) logBtn(nowMs(), (int)wp % BTN_COUNT, lp != 0);
        return 0;
    case WM_TESTMOVE:
        if (g_test && g_watch) logMove(nowMs(), (int)wp, (int)lp);
        return 0;
    case WM_CLOSE:
        if (g_hook) UnhookWindowsHookEx(g_hook);
        // 미뤄 둔 뗌을 남기지 않는다
        for (int b; (b = g_click.due(1e300)) >= 0;)
            if (g_pressedRole[b] >= 0) emitButton(g_pressedRole[b], false);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}

static DWORD WINAPI hookThread(void* ready) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = hookWndProc;
    wc.hInstance = g_inst;
    wc.lpszClassName = L"MouseDoctorHook";
    RegisterClassW(&wc);
    // 이 스레드가 준비될 때까지 UI 스레드는 기다린다
    g_hookSettings = g_settings;
    applyLive();
    g_hookWnd = CreateWindowW(wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, g_inst, nullptr);
    applyKey();
    rehook();
    SetTimer(g_hookWnd, TIMER_REHOOK, 20000, nullptr);
    SetEvent((HANDLE)ready);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m);
    return 0;
}
