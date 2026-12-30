// 마우스 신호를 받는 훅 스레드와 바꾼 신호를 내보내는 스레드 (main.cpp 에 포함되는 파일)
#pragma once
// ---------- 훅 스레드 ----------
static WheelBank g_wheels;
static HHOOK g_hook;
static double g_lastWheel = -1e9;
static bool g_wasOn = true;
// 판단하다 난 오류. kFaults 번이면 더 판단하지 않고 모든 신호를 그대로 보낸다
static const int kFaults = 3;
static std::atomic<int> g_faults{0};
static int g_testFault = 0;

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

// false = 맡기지 못했다. 부른 쪽은 받은 신호를 그대로 보낸다
static bool wheelLater(int delta) {
    return !delta || PostThreadMessageW(g_emitTid, WM_EMIT, (WPARAM)(INT_PTR)delta, 0);
}

static bool buttonLater(int b, bool down) { return PostThreadMessageW(g_emitTid, WM_EMITBTN, (WPARAM)b, down) != 0; }

// 바로잡은 횟수와 이 휠에서 배운 값을 UI 스레드에 알린다
static void publish() {
    static unsigned long long last = 0;
    const unsigned long long n = g_wheels.suppressed();
    if (n != last) g_fixed += n - last;
    last = n;
    const int i = g_wheels.active();
    const WheelBank::Slot& w = g_wheels.slot[i];
    const auto lax = std::memory_order_relaxed;
    g_notes[i].key.store(w.key, lax);
    g_notes[i].bounce.store((float)w.f.health.bounce, lax);
    g_notes[i].turn.store((float)w.f.health.turn, lax);
    g_notes[i].twin.store((float)w.f.health.twin, lax);
}

static ScrollGain g_gain;

static int g_notches = 1;  // 방금 판단한 신호의 칸 수

// 휠 신호 하나를 판단한다. true = 그대로 통과
static bool processWheel(double t, int s, int notches, bool fresh) {
    const bool pass = g_wheels.onTick(t, s, fresh);
    g_notches = notches;
    record(t, s, pass ? s * notches : 0);
    publish();
    if (!pass) return false;
    return g_gain.idle() || !wheelLater(g_gain.delta(t, s, notches));
}

// 보조키를 누르거나 뗀 뒤의 첫 칸인지. 스크롤하다 확대로 넘어가는 것처럼 새 조작이므로 앞의 방향과 견주지 않는다
static bool newKeys() {
    static int last = 0;
    int now = 0;
    for (int k : {VK_CONTROL, VK_SHIFT, VK_MENU}) now = now << 1 | (GetAsyncKeyState(k) < 0);
    return std::exchange(last, now) != now;
}

// ---------- 어느 마우스인지 (둘 이상일 때만 Raw Input 을 받는다) ----------
static Mice g_mice;

static void setMice(const Mice& m) {
    g_mice = m;
    bool several = false;
    for (int i = 0; i < m.n; ++i) {
        g_wheels.add(m.m[i].key, m.m[i].health);
        several |= m.m[i].key != m.m[0].key;
    }
    if (!several && m.n) g_wheels.select(m.m[0].key);
    if (several == g_wheels.several) return;
    RAWINPUTDEVICE r = {1, 2, (DWORD)(several ? RIDEV_INPUTSINK : RIDEV_REMOVE), several ? g_hookWnd.load() : nullptr};
    g_wheels.several = RegisterRawInputDevices(&r, 1, sizeof r) && several;
}

static void rawInput(HRAWINPUT h) {
    RAWINPUT r;
    UINT cb = sizeof r;
    if (GetRawInputData(h, RID_INPUT, &r, &cb, sizeof(RAWINPUTHEADER)) == (UINT)-1 ||
        r.header.dwType != RIM_TYPEMOUSE)
        return;
    const RAWMOUSE& m = r.data.mouse;
    const HANDLE dev = g_test ? (HANDLE)(ULONG_PTR)m.ulExtraInformation : r.header.hDevice;
    int i = 0;
    while (i < g_mice.n && g_mice.m[i].dev != dev) ++i;
    if (i == g_mice.n) return;
    const WheelBank::Key key = g_mice.m[i].key;
    const int delta = m.usButtonFlags & RI_MOUSE_WHEEL ? (short)m.usButtonData : 0;
    if (!delta || !g_enabled || delta % WHEEL_DELTA) return g_wheels.select(key);
    const double t = nowMs();
    const int s = delta > 0 ? 1 : -1;
    // 다른 마우스의 칸인 줄 모르고 버렸다
    if (g_wheels.owner(key, t, s)) {
        g_ring[(g_head - 1) % kRing].out = s * g_notches;
        wheelLater(g_gain.idle() ? delta : g_gain.delta(t, s, g_notches));
    }
    publish();
}

// ---------- 클릭과 포인터 (훅 스레드) ----------
static Settings g_hookSettings;
static ClickFilter g_click;
static PointerFilter g_ptr;
static bool g_ptrOn = false;
// 누를 때 정한 역할(보정을 꺼도 적용). 뗄 때까지 유지한다 (-1 = 사용 안 함)
static int g_pressedRole[BTN_COUNT] = {0, 1, 2, 3, 4};

static void applyLive() {
    g_wheels.rule(TurnRule::of(g_strength));
    g_click.rule = g_hookSettings.click;
    g_click.rule.on = g_hookSettings.click.on && g_enabled;
    g_gain.rule = g_hookSettings.scroll;
    g_ptr.rule = g_hookSettings.ptr;
    g_ptrOn = g_enabled && (g_hookSettings.ptr.still || g_hookSettings.ptr.spike);
}

static bool sendRole(int b, bool down) { return g_pressedRole[b] < 0 || buttonLater(g_pressedRole[b], down); }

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
    bool pass, held = g_click.deadline() > 0;
    logBtn(t, b, down);
    if (down) {
        ++g_presses[b];
        int r = g_click.onDown(b, t);
        if (r == ClickFilter::UpThenDown) sendRole(b, false);
        if (r)
            g_pressedRole[b] = !g_hookSettings.map[b] ? b : g_hookSettings.map[b] == 6 ? -1 : g_hookSettings.map[b] - 1;
        pass = r == ClickFilter::Pass && g_pressedRole[b] == b;
        if (r && !pass) pass = !sendRole(b, true);
    } else {
        bool r = g_click.onUp(b, t);
        pass = r && g_pressedRole[b] == b;
        if (r && !pass) pass = !sendRole(b, false);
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

// 마우스 신호 하나를 판단한다. true = 그대로 통과
static bool judge(WPARAM wp, const MSLLHOOKSTRUCT& m) {
    // 터치·펜이 만든 마우스 신호
    bool injected = (m.flags & LLMHF_INJECTED) != 0, touch = (m.dwExtraInfo & 0xFFFFFF00) == 0xFF515700;
    // 다른 프로그램이 만든 입력은 건드리지 않는다
    bool ours = g_test ? injected && (m.dwExtraInfo == kTagTestIn || m.dwExtraInfo == kTagTestIn2) : !injected && !touch;
    if (!ours) return true;
    bool on = g_enabled;
    if (on != g_wasOn) {
        g_wheels.reset();
        g_wasOn = on;
        applyLive();
    }

    if (wp == WM_MOUSEMOVE) return processMove(m.pt);
    if (wp == WM_MOUSEWHEEL) {
        if (g_testFault > 0) {
            --g_testFault;
            RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, nullptr);
        }
        int delta = (short)HIWORD(m.mouseData);
        if (!delta) return true;
        double t = nowMs();
        g_lastWheel = t;
        ++g_total;
        int s = delta > 0 ? 1 : -1, notches = std::abs(delta) / WHEEL_DELTA;
        const bool fine = std::abs(delta) % WHEEL_DELTA != 0;  // 120 단위가 아닌 정밀 휠/터치패드
        if (!on || fine) {
            record(t, s, s, fine);
            // 보정을 꺼도 스크롤 속도는 그대로 적용한다
            return fine || g_gain.idle() || !wheelLater(g_gain.delta(t, s, notches));
        }
        // 한 번에 여러 칸이 와도 방향 증거로는 한 번만 센다
        return processWheel(t, s, notches, newKeys());
    }
    int b = -1;
    bool x2 = HIWORD(m.mouseData) == XBUTTON2,
         down = wp == WM_LBUTTONDOWN || wp == WM_RBUTTONDOWN || wp == WM_MBUTTONDOWN || wp == WM_XBUTTONDOWN;
    if (wp == WM_LBUTTONDOWN || wp == WM_LBUTTONUP)
        b = BTN_L;
    else if (wp == WM_RBUTTONDOWN || wp == WM_RBUTTONUP)
        b = BTN_R;
    else if (wp == WM_MBUTTONDOWN || wp == WM_MBUTTONUP)
        b = BTN_M;
    else if (wp == WM_XBUTTONDOWN || wp == WM_XBUTTONUP)
        b = x2 ? BTN_X2 : BTN_X1;
    return b < 0 || processButton(b, down);
}

// 판단하다 무슨 일이 나도 마우스는 멈추지 않아야 한다. 오류가 나면 받은 신호를 그대로 보낸다
static LRESULT CALLBACK hookProc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION && (wp != WM_MOUSEMOVE || g_ptrOn || g_watch) && g_faults < kFaults) {
        __try {
            if (!judge(wp, *(MSLLHOOKSTRUCT*)lp)) return 1;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            ++g_faults;
            g_wheels.reset();
        }
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

static void rehook() {
    HHOOK h = SetWindowsHookExW(WH_MOUSE_LL, hookProc, g_inst, 0);
    if (h) {
        if (g_hook) UnhookWindowsHookEx(g_hook);
        g_hook = h;
    }
    bool ok = h && g_faults < kFaults;
    if (g_hookOk.exchange(ok) != ok) PostMessageW(g_wnd, WM_HOOKSTATE, 0, 0);
}

static LRESULT CALLBACK hookWndProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_TIMER:
        if (wp == TIMER_CLICK)
            flushClicks(nowMs() + 1);
        // Windows 가 훅을 조용히 떼어냈을 때를 대비한 주기적 재설치
        else if (nowMs() - g_lastWheel > 1500)
            rehook();
        return 0;
    case WM_REHOOK: rehook(); return 0;
    case WM_SETTINGS: {
        auto* c = (Settings*)lp;
        g_hookSettings = *c;
        delete c;
        applyLive();
        return 0;
    }
    case WM_MICE: {
        auto* m = (Mice*)lp;
        setMice(*m);
        delete m;
        return 0;
    }
    case WM_INPUT: rawInput((HRAWINPUT)lp); break;
    // 검사용
    case WM_TESTFAULT:
        if (g_test) g_testFault = (int)wp;
        return 0;
    case WM_TESTTICK:
        if (g_test) processWheel(nowMs(), wp ? 1 : -1, 1, false);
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
    rehook();
    SetTimer(g_hookWnd, TIMER_REHOOK, 20000, nullptr);
    SetEvent((HANDLE)ready);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m);
    return 0;
}
