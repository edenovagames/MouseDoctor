// 실제 Windows 입력 경로의 지연, 앱의 CPU 와 메모리를 잰다.  latency.exe [앱.exe [추가 인자]]
//  표식이 붙은 가상 신호만 쓰고 여기서 먼저 건 훅이 모두 삼키므로, 다른 창은 스크롤되지 않고 포인터도 움직이지 않는다.
//  앱 없이 돌린 값과의 차이가 앱이 더한 지연이다. 환경 변수 QUICK 이 있으면 지연만 짧게 잰다(두 앱을 번갈아 견줄 때).
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#include "../src/core/filter.h"
#include "filter_v131.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <string>
#include <vector>
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "advapi32.lib")

static const ULONG_PTR kIn = 0x57485431, kIn2 = 0x57485433, kOut = 0x57485432;
static std::atomic<double> g_seen{0};
static std::atomic<int> g_wheels{0}, g_moves{0};

static double now() {
    static const double f = [] {
        LARGE_INTEGER x;
        QueryPerformanceFrequency(&x);
        return 1e6 / x.QuadPart;
    }();
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return c.QuadPart * f;
}

static LRESULT CALLBACK observer(int code, WPARAM wp, LPARAM lp) {
    auto* m = (MSLLHOOKSTRUCT*)lp;
    if (code == HC_ACTION && (m->dwExtraInfo == kIn || m->dwExtraInfo == kIn2 || m->dwExtraInfo == kOut)) {
        g_seen = now();
        ++(wp == WM_MOUSEWHEEL ? g_wheels : g_moves);
        return 1;
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

static DWORD WINAPI pump(void* ready) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    if (!SetWindowsHookExW(WH_MOUSE_LL, observer, GetModuleHandleW(nullptr), 0)) ExitProcess(2);
    SetEvent((HANDLE)ready);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m);
    return 0;
}

static void put(DWORD flags, int data, ULONG_PTR tag) {
    INPUT i = {};
    i.type = INPUT_MOUSE;
    i.mi.dwFlags = flags;
    i.mi.mouseData = (DWORD)data;
    i.mi.dwExtraInfo = tag;
    SendInput(1, &i, sizeof i);
}

static void wait(double us) {
    for (const double t = now() + us; now() < t;)
        if (t - now() > 2500) Sleep(1);
}

static void show(const char* n, std::vector<double> v) {
    if (v.empty()) return;
    std::sort(v.begin(), v.end());
    auto q = [&](double p) { return v[std::min(v.size() - 1, (size_t)(p * v.size()))]; };
    printf("  %-26s P50 %6.1f  P95 %6.1f  P99 %6.1f  최대 %7.1f us  (%zu번, 5ms 넘은 것 %d)\n", n, q(.5), q(.95), q(.99), v.back(), v.size(),
        (int)std::count_if(v.begin(), v.end(), [](double x) { return x > 5000; }));
}

// 프로세스가 쓴 CPU 사이클 (GetProcessTimes 는 15.6ms 단위라 이 정도의 부하를 재지 못한다)
static double cpu(HANDLE p) {
    ULONG64 n = 0;
    QueryProcessCycleTime(p, &n);
    return (double)n;
}

template <class F>
static void engine(const char* n) {
    static std::vector<std::pair<double, int>> v;
    if (v.empty()) {
        double t = 0;
        unsigned g = 1;
        for (int i = 0; i < 1000000; ++i) {
            g = g * 1664525 + 1013904223;
            v.push_back({t += 1 + (g >> 24), (g >> 20) % 11 < 2 ? -1 : 1});
        }
    }
    F f;
    const double t = now();
    int out = 0;
    for (int r = 0; r < 10; ++r)
        for (auto& k : v) out += f.onTick(k.first + r * 3e8, k.second);
    printf("  판단 한 번(%s): 평균 %.1f ns  (통과 %d)\n", n, (now() - t) / 1e4, out);
}

static void clean() {
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\MouseDoctor-Test");
    RegDeleteKeyValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"MouseDoctor-Test");
}

int main(int c, char** a) {
    SetConsoleOutputCP(CP_UTF8);
    SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    HANDLE ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    CreateThread(nullptr, 0, pump, ready, 0, nullptr);
    WaitForSingleObject(ready, 3000);
    put(MOUSEEVENTF_WHEEL, 120, kIn);
    Sleep(200);
    if (!g_wheels) return puts("관찰 훅이 신호를 받지 못함(관리자 권한 창이 활성 상태일 수 있음)"), 1;
    PROCESS_INFORMATION p = {};
    if (c > 1) {
        clean();
        std::string cmd = "\"" + std::string(a[1]) + "\" --test --tray" + (c > 2 ? " " + std::string(a[2]) : "");
        STARTUPINFOA si = {sizeof si};
        if (!CreateProcessA(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &p)) return puts("앱을 켜지 못함"), 1;
        Sleep(1500);
    }
    printf("== %s %s\n", c > 1 ? a[1] : "앱 없음", c > 2 ? a[2] : "");
    if (c == 1) {
        engine<v131::WheelFilter>("1.3.1");
        engine<WheelFilter>("새");
    }
    auto mem = [&] {
        PROCESS_MEMORY_COUNTERS_EX m = {};
        m.cb = sizeof m;
        GetProcessMemoryInfo(p.hProcess, (PROCESS_MEMORY_COUNTERS*)&m, sizeof m);
        return m.PrivateUsage / 1048576.;
    };
    const double mem0 = c > 1 ? mem() : 0;
    // 한 방향으로 계속: 모두 그대로 통과해야 한다
    std::vector<double> reach, call;
    int gone = 0;
    for (int i = 0; i < 2000; ++i) {
        g_seen = 0;
        const double t = now();
        put(MOUSEEVENTF_WHEEL, 120, kIn);
        call.push_back(now() - t);
        while (!g_seen && now() - t < 20000) YieldProcessor();
        if (g_seen > 0)
            reach.push_back(g_seen - t);
        else
            ++gone;
        wait(1500);
    }
    show("통과한 칸이 도착하기까지", reach);
    show("입력 한 번에 걸린 시간", call);
    printf("  사라진 칸 %d\n", gone);
    // 위아래를 섞어: 버리는 칸도 있다
    call.clear();
    for (int i = 0; i < 1500; ++i) {
        const double t = now();
        put(MOUSEEVENTF_WHEEL, i * 7 % 5 < 2 ? -120 : 120, i % 9 ? kIn : kIn2);
        call.push_back(now() - t);
        wait(1500);
    }
    show("위아래 섞인 입력", call);
    const bool quick = getenv("QUICK") != nullptr;
    if (c > 1 && quick) {
        HWND w = FindWindowW(L"MouseDoctorMain", L"마우스닥터 Test");
        if (!w) w = FindWindowW(L"MouseDoctorMain", L"MouseDoctor Test");
        if (w) PostMessageW(w, WM_COMMAND, 107, 0);
        if (WaitForSingleObject(p.hProcess, 5000)) TerminateProcess(p.hProcess, 1);
        clean();
    }
    if (c > 1 && !quick) {
        DWORD h0 = 0, h1 = 0;
        GetProcessHandleCount(p.hProcess, &h0);
        const double q0 = now(), k0 = (double)__rdtsc();
        Sleep(200);
        const double perUs = ((double)__rdtsc() - k0) / (now() - q0);
        for (int hz : {0, 1000, 8000}) {
            const double t0 = now(), c0 = cpu(p.hProcess);
            const int m0 = g_moves;
            int n = 0;
            while (now() - t0 < 3e6) {
                if (!hz) {
                    Sleep(100);
                    continue;
                }
                INPUT i = {};
                i.type = INPUT_MOUSE;
                i.mi.dwFlags = MOUSEEVENTF_MOVE;
                i.mi.dx = n % 2 ? 1 : -1;
                i.mi.dwExtraInfo = kIn;
                SendInput(1, &i, sizeof i);
                ++n;
                while (now() < t0 + n * 1e6 / hz && now() - t0 < 3e6) YieldProcessor();
            }
            const double sec = (now() - t0) / 1e6;
            printf("  CPU: %s %.0f번/초(훅 %.0f) -> 코어 하나의 %.3f%%\n", hz ? "마우스 이동" : "가만히 있을 때", n / sec,
                (g_moves - m0) / sec, (cpu(p.hProcess) - c0) / perUs / 1e4 / sec);
        }
        HWND w = FindWindowW(L"MouseDoctorMain", L"마우스닥터 Test");
        if (!w) w = FindWindowW(L"MouseDoctorMain", L"MouseDoctor Test");
        // 마우스 다시 찾기(TIMER_MICE)를 되풀이해도 새는 것이 없어야 한다
        const double mem1 = mem();
        for (int i = 0; w && i < 3000; ++i) PostMessageW(w, WM_TIMER, 9, 0);
        Sleep(1500);
        GetProcessHandleCount(p.hProcess, &h1);
        printf("  메모리(전용): 시작 %.2fMB, 입력 뒤 %.2fMB, 마우스 찾기 3000번 뒤 %.2fMB / 핸들 %lu -> %lu\n", mem0, mem1, mem(), h0, h1);
        if (w) PostMessageW(w, WM_COMMAND, 107, 0);
        if (WaitForSingleObject(p.hProcess, 5000)) TerminateProcess(p.hProcess, 1);
        clean();
    }
}
