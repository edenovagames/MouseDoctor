// 마우스닥터(MouseDoctor) - 고장 난 마우스 보정 (Win32)
//  훅 스레드: WH_MOUSE_LL 로 마우스 신호를 받아 core/ 의 필터로 판단한다
//  내보내기 스레드: 바꾼 신호를 SendInput 으로 내보낸다
//  UI 스레드: 트레이 아이콘과 설정 창 (그리기와 입력은 ui/)
//
// 한 번에 컴파일하는 구조다. app/ 과 ui/ 의 파일은 여기에 순서대로 포함되어 static 상태를 함께 쓴다.
// core/ 는 Windows 와 무관해 tests/ 에서도 그대로 쓴다.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wtsapi32.h>
#include <atomic>
#include <string>
#include <utility>
#include <vector>
#include "core/wheels.h"
#include "core/mouse.h"
#include "app/state.h"
#include "app/storage.h"
#include "app/mice.h"
#include "app/hook.h"
#include "app/tray.h"
#include "app/window.h"

// 이미 실행 중인 것이 있으면 이어받는다. false = 이 프로그램은 끝내야 한다
static bool takeOver(const wchar_t* mutexName, const wchar_t* cls, bool tray) {
    HANDLE mutex = CreateMutexW(nullptr, FALSE, mutexName);  // 끝날 때까지 쥐고 있는다
    if (GetLastError() != ERROR_ALREADY_EXISTS) return true;
    HWND w = nullptr;
    for (int i = 0; i < 20 && !(w = findWindow(cls, g_test)); ++i) Sleep(100);
    if (!w) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid);
    wchar_t mine[1024] = L"", theirs[1024] = L"";
    DWORD c = 1024;
    GetModuleFileNameW(nullptr, mine, 1024);
    bool known = p && QueryFullProcessImageNameW(p, 0, theirs, &c);
    // 같은 프로그램이 이미 실행 중: 그 창을 띄운다
    if (!known || !lstrcmpiW(mine, theirs)) {
        if (!tray) {
            AllowSetForegroundWindow(pid);
            PostMessageW(w, WM_SHOWUI, 0, 0);
        }
        return false;
    }
    PostMessageW(w, WM_COMMAND, ID_EXIT, 0);  // 다른 파일(이전 버전)이 실행 중: 끝내고 이어받는다
    if (WaitForSingleObject(p, 5000) != WAIT_OBJECT_0) return false;
    CloseHandle(p);
    CloseHandle(mutex);
    CreateMutexW(nullptr, FALSE, mutexName);
    return true;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmd, int) {
    g_inst = inst;
    g_test = wcsstr(cmd, L"--test") != nullptr;
    g_liveRule = wcsstr(cmd, L"--live") != nullptr;
    g_testMice = g_test && wcsstr(cmd, L"--mice") != nullptr;
    if (g_test)
        g_nameSuffix = wcsstr(cmd, L"--test2")   ? L"-Test2"
                       : wcsstr(cmd, L"--test3") ? L"-Test3"
                       : wcsstr(cmd, L"--test4") ? L"-Test4"
                                                 : L"-Test";
    // 설치 프로그램이 부른다: 예전 앱의 설정을 이어받고 자동 실행을 정한 뒤 끝낸다
    if (auto* a = wcsstr(cmd, L"--setup=")) {
        migrate();
        setAutorun(a[8] == L'1');
        setDword(L"AutorunInit", 1);
        if (int id = langArg(cmd)) setDword(L"Lang", (DWORD)id);
        return 0;
    }
    bool tray = wcsstr(cmd, L"--tray") != nullptr;
    if (!takeOver((std::wstring(L"Local\\") + runName()).c_str(), kClass, tray)) return 0;
    // 예전 이름의 프로그램도 끝낸다. 그 이름표까지 쥐고 있어서 나중에 옛 파일을 실행해도 이중으로 보정되지 않는다
    for (int i = 0; i < 2; ++i) {
        if (!takeOver((L"Local\\" + oldName(i)).c_str(), (std::wstring(kOld[i]) + L"Main").c_str(), tray)) return 0;
    }
    InitializeCriticalSection(&g_sceneCs);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    // 배경 프로그램이라고 Windows 가 속도를 늦추지 않게 한다 (늦으면 스크롤이 밀림)
    SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    PROCESS_POWER_THROTTLING_STATE th = {
        PROCESS_POWER_THROTTLING_CURRENT_VERSION, PROCESS_POWER_THROTTLING_EXECUTION_SPEED, 0};
    SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &th, sizeof th);

    migrate();
    loadAll();
    initAutorun();
    dropLearned();
    applySettings();
    g_iconOn = (HICON)LoadImageW(
        inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    g_iconOff = (HICON)LoadImageW(
        inst, MAKEINTRESOURCEW(2), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    WNDCLASSEXW wc = {sizeof wc};
    wc.lpfnWndProc = wndProc;
    wc.hInstance = inst;
    wc.lpszClassName = kClass;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hIconSm = g_iconOn;
    RegisterClassExW(&wc);
    if (auto* d = wcsstr(cmd, L"--dpi="); d && g_test) g_testDpi = _wtoi(d + 6);
    POINT o = {};
    MONITORINFO mi = {sizeof mi};
    GetMonitorInfoW(MonitorFromPoint(o, MONITOR_DEFAULTTOPRIMARY), &mi);
    RECT k = mi.rcWork;
    SIZE z = smallSize(k, g_testDpi ? g_testDpi : GetDpiForSystem());
    HWND w = CreateWindowExW(0, kClass, windowTitle().c_str(), kStyle, (k.left + k.right - z.cx) / 2,
        (k.top + k.bottom - z.cy) / 2, z.cx, z.cy, nullptr, nullptr, inst, nullptr);
    if (!w) return 1;
    loadPlace();

    HANDLE ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    CreateThread(nullptr, 0, emitThread, ready, 0, &g_emitTid);
    WaitForSingleObject(ready, 5000);
    HANDLE th2 = CreateThread(nullptr, 0, hookThread, ready, 0, nullptr);
    WaitForSingleObject(ready, 5000);
    scanMice();
    if (tray)
        refreshUi();
    else
        showUi();

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    PostMessageW(g_hookWnd, WM_CLOSE, 0, 0);
    WaitForSingleObject(th2, 2000);
    return 0;
}
