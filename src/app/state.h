// 앱 전체가 함께 쓰는 상수, 설정, 최근 신호 기록 (main.cpp 에 포함되는 파일)
#pragma once
#include "../lang/lang.h"
#include "../version.h"

static const ULONG_PTR kTagOurs = 0x57484658;  // 우리가 내보낸 입력 표식 ("WHFX")
static const ULONG_PTR kTagTestIn = 0x57485431;  // --test: 이 표식이 붙은 가상 입력만 처리
static const ULONG_PTR kTagTestOut = 0x57485432;  // --test: 보정 출력 표식
static const wchar_t* kClass = L"MouseDoctorMain";
#define kVersion L"" APP_VERSION
#define kName L"마우스닥터"
static const wchar_t *kSite = L"https://edenovagames.com/", *kDiscord = L"https://discord.gg/y9m83Y4SRe",
                     *kMail = L"edenovagames@gmail.com";

enum {
    WM_TRAY = WM_APP + 1,
    WM_SHOWUI,
    WM_REHOOK,
    WM_SETTINGS,
    WM_HOOKSTATE,
    WM_TESTTICK,
    WM_EMIT,
    WM_EMITBTN,
    WM_TESTBTN,
    WM_TESTMOVE,
    WM_TURNED
};

enum {
    TIMER_REHOOK = 2,
    TIMER_ANIM,
    TIMER_TRAY,
    TIMER_SAVE,
    TIMER_CLICK,
    TIMER_FX,
    TIMER_COPIED,
    TIMER_TURN
};

// 단추와 메뉴의 번호. 0 으로 끝나는 이름은 이어지는 여러 번호의 첫 번째다
// clang-format off
enum {
    // 트레이 메뉴와 기본 명령
    ID_TOGGLE = 100, ID_WEAK, ID_NORMAL, ID_STRONG, ID_AUTORUN, ID_LOG, ID_OPEN, ID_EXIT /* 설치 프로그램도 107 로 보낸다 */,
    // 사용 안내
    ID_GUIDE, ID_PREV, ID_NEXT,
    // 휠 튐 보정 방식: + 0 자동 1 직접 전환. ID_TRIG: 방향 전환 키
    ID_MODE0 = 112, ID_TRIG = 114,
    // 왼쪽 메뉴: + 화면 번호(g_page)
    ID_TAB0 = 120,
    // 켜고 끄는 설정
    ID_WHOLE = 130, ID_SCROLLRESET, ID_CLICK, ID_CLICKAUTO, ID_DRAG, ID_STILL, ID_SPIKE,
    // 버튼 역할을 고르는 단추: + 버튼
    ID_MAP0 = 140,
    // 테마: + 0 시스템 1 라이트 2 다크
    ID_THEME0 = 150,
    // 정보 화면의 링크
    ID_SITE = 153, ID_DISCORD, ID_MAIL, ID_COPYMAIL,
    // 더블 클릭 기준 시간을 1ms 씩
    ID_MSLESS = 158, ID_MSMORE,
    // 글 읽는 창
    ID_LICENSE, ID_CHANGES, ID_SHEETEND,
    // 마우스 진단
    ID_DIAG, ID_DIAGQUIT, ID_DIAGGO, ID_DIAGSKIP, ID_DIAGDONE, ID_DIAGUNDO,
    // '보정의 한계' 설명
    ID_LIMIT,
    // 진단할 문제: + 문제 번호
    ID_ISSUE0 = 170,
    // 창 단추
    ID_WMIN = 180, ID_WFULL, ID_WCLOSE,
    // 보정 기록 초기화. ID_RESET0: + 0 휠 1 클릭 2 포인터
    ID_RESET, ID_RESETGO, ID_RESET0,
    // 홈에서 그 화면으로: + 화면 번호
    ID_GO0 = 190,
    // 버튼 역할 메뉴: + 버튼*10 + 역할
    ID_ROLE0 = 200,
    // 언어 메뉴. ID_LANG0: 시스템, + 1 부터 kLangs 의 순서
    ID_LANG = 260, ID_LANG0,
    // 방향 전환 키 메뉴: + 0 키보드 키 1 뒤로 2 앞으로
    ID_TRIG0 = 290,
    // 막대
    SL_SENS = 300, SL_ACCEL, SL_CLICKMS, SL_STILLPX
};
// clang-format on

static bool g_test = false;
static HINSTANCE g_inst;
static int g_testDpi = 0;  // --test --dpi=144: 다른 화면 배율에서의 모습 검사
static HWND g_wnd;
static std::atomic<HWND> g_hookWnd{nullptr};
static std::atomic<bool> g_enabled{true}, g_hookOk{false};
static std::atomic<int> g_strength{1};
static std::atomic<unsigned long long> g_fixed{0}, g_total{0};

// 클릭·스크롤·포인터 설정 (UI 스레드 소유, 훅 스레드에는 복사본을 보낸다)
struct Settings {
    ClickRule click;
    bool clickAuto = true;
    // clickMs: 직접 정한 값. 실제로 쓰는 값은 click.ms
    int clickMs = 50;
    ScrollRule scroll;
    PointerRule ptr;
    // 휠 방향을 직접 바꾸는 방식. trig: 0 키보드 키 1 뒤로 버튼 2 앞으로 버튼, key: 가상 키 | MOD_* << 8. 처음 키는 왼손으로
    // 보지 않고 찾기 쉽고 원래 기능(도움말)을 거의 쓰지 않는 F1 이다. Caps Lock 은 모든 키를 엿보는 훅 없이는 대문자 전환을
    // 막을 수 없어 쓰지 않는다
    bool manual = false;
    int trig = 0, key = VK_F1;
    int map[BTN_COUNT] = {};  // 버튼 역할: 0 그대로, 1~5 왼쪽/오른쪽/가운데/뒤로/앞으로, 6 사용 안 함
};

static Settings g_settings;
// 직접 전환을 잠시 쉬는 까닭 (UI 스레드)
enum { PAUSE_DIAG = 1, PAUSE_KEY = 2 };
static int g_pause = 0;
static std::atomic<int> g_lockDir{-1};  // 직접 전환의 지금 방향
static std::atomic<bool> g_keyOk{true};  // 고른 키를 쓸 수 있음
static int g_theme = 0;  // 0 시스템 1 라이트 2 다크
static std::atomic<unsigned> g_clickFixed[BTN_COUNT], g_clickBroken[BTN_COUNT], g_presses[BTN_COUNT];
static std::atomic<int> g_lastGap[BTN_COUNT];
static std::atomic<unsigned long long> g_ptrFixed{0};
static std::atomic<unsigned> g_uiTick{0};  // 클릭·포인터 수치가 바뀔 때마다 늘어난다
// 두 번째 누름의 (간격 << 16 | 길이). 훅 스레드가 쓰고 UI 스레드가 읽는다
static const unsigned kSamples = 256;
static std::atomic<unsigned> g_sample[kSamples], g_sampleHead{0};

static double nowMs() {
    static LARGE_INTEGER f = [] {
        LARGE_INTEGER x;
        QueryPerformanceFrequency(&x);
        return x;
    }();
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return c.QuadPart * 1000.0 / f.QuadPart;
}

// ---------- 최근 신호 기록 (훅 스레드가 쓰고 UI 스레드가 읽는다) ----------
// in: 마우스 신호(±1), out: 실제로 내보낸 칸 수, fine: 한 칸보다 잘게 온 신호인지, size: 살짝만 이어 간 칸의 크기
struct Ev {
    double t;
    int in, out;
    bool fine;
    float size;
};

static const unsigned kRing = 2048;
static Ev g_ring[kRing];
static std::atomic<unsigned> g_head{0};

static void record(double t, int in, int out, bool fine = false, double size = 1) {
    unsigned h = g_head.load(std::memory_order_relaxed);
    g_ring[h % kRing] = {t, in, out, fine, (float)size};
    g_head.store(h + 1, std::memory_order_release);
}

static std::vector<Ev> recent(double since) {
    std::vector<Ev> v;
    unsigned h = g_head.load(std::memory_order_acquire);
    unsigned n = std::min(h, kRing - 64);
    for (unsigned i = h; i-- > h - n;) {
        Ev e = g_ring[i % kRing];
        if (e.t < since) break;
        v.push_back(e);
    }
    std::reverse(v.begin(), v.end());
    return v;
}

// 진단이 읽는 누름과 이동 기록. 휠과 같은 방식으로 훅 스레드가 쓴다. 이동은 포인터를 재는 동안에만 적는다
struct BtnEv {
    double t;
    int b;
    bool down;
};

struct MoveEv {
    double t;
    int dx, dy;
};

static const unsigned kBtnRing = 256, kMoveRing = 4096;
static BtnEv g_btnRing[kBtnRing];
static MoveEv g_moveRing[kMoveRing];
static std::atomic<unsigned> g_btnHead{0}, g_moveHead{0};
static std::atomic<bool> g_watch{false};

static void logBtn(double t, int b, bool down) {
    unsigned h = g_btnHead.load(std::memory_order_relaxed);
    g_btnRing[h % kBtnRing] = {t, b, down};
    g_btnHead.store(h + 1, std::memory_order_release);
}

static void logMove(double t, int dx, int dy) {
    unsigned h = g_moveHead.load(std::memory_order_relaxed);
    g_moveRing[h % kMoveRing] = {t, dx, dy};
    g_moveHead.store(h + 1, std::memory_order_release);
}
