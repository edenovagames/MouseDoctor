// 마우스닥터 설치 프로그램. 설치, 업데이트, 제거를 한 파일로 한다 (앱 실행 파일은 안에 들어 있다)
//  현재 사용자에게만 설치하므로 관리자 권한이 필요 없다. 화면은 앱과 같은 그리기 도구(draw.h)로 그린다.
//  setup.exe [--silent] [--dir=폴더] [--no-desktop] [--no-autorun] [--lang=ko|en]     Uninstall.exe [--silent] [--wipe]
//  --test: 이름 끝에 -Test4 를 붙여 실제 설치와 섞이지 않게 한다. --light: 라이트 테마로 보기
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <atomic>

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

#pragma warning(disable : 4505)  // draw.h 에서 앱만 쓰는 것
#include "../ui/draw.h"
#include "../version.h"

#define kVersion L"" APP_VERSION
#define kName L"마우스닥터"
using Str = std::wstring;
static HINSTANCE g_inst;
static HWND g_wnd;
// g_remove: 제거하는 중
static bool g_test, g_remove, g_light;
static Str g_nameSuffix, g_dir, g_exe;  // 검사용 이름 끝, 설치할 폴더, 이 프로그램의 경로
static bool g_desktop = true, g_autorun = true, g_run = true, g_wipe = false;
// g_have: 이미 설치되어 있음. 1 다른 버전 2 같은 버전
static int g_have = 0;
static const wchar_t* const kUninstall = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\";
static const wchar_t* const kRunKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* const kApproved = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";

static Str id() { return L"MouseDoctor" + g_nameSuffix; }

static int g_langPick = 0;  // 설치 창이나 --lang 으로 고른 언어. 앱에도 넘긴다

// 바로 가기와 앱 목록에 보이는 이름
static Str labelIn(int lang) {
    Str s = kName;
    const Language& l = kLangs[lang];
    for (size_t i = 0; i < l.count; ++i)
        if (s == l.words[i].ko) {
            s = l.words[i].to;
            break;
        }
    return s + (g_test ? L" Test" : L"");
}

static Str label() { return labelIn(g_lang); }

static Str known(REFKNOWNFOLDERID f) {
    PWSTR p = nullptr;
    Str s;
    if (SUCCEEDED(SHGetKnownFolderPath(f, 0, nullptr, &p))) s = p;
    CoTaskMemFree(p);
    return s;
}

static bool isFile(const Str& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static Str regText(const Str& key, const wchar_t* name) {
    wchar_t b[2048];
    DWORD cb = sizeof b;
    return RegGetValueW(HKEY_CURRENT_USER, key.c_str(), name, RRF_RT_REG_SZ, nullptr, b, &cb) == ERROR_SUCCESS ? b
                                                                                                               : L"";
}

#include "install.h"

// ---------- 화면 ----------
enum { B_GO = 1, B_CLOSE, B_DIR, B_DESK, B_AUTO, B_RUN, B_WIPE, B_MIN, B_X, B_LANG };

// g_shown: 화면에 보이는 진행률
enum { CHOOSE, WORK, DONE, FAILED };

static int g_step = CHOOSE;
static HANDLE g_job;
static std::atomic<int> g_result{0};
static float g_shown = 0;
static double g_shownAt = 0;
static const float kW = 760, kH = 440, kBar = 32, kX = 236, kCW = 496, kZoom = 1.1f;
static int g_dpi = 96;

static void trace() {
    if (!g_test) return;
    DWORD v = (DWORD)g_step;
    RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\MouseDoctor-SetupTest", L"Step", REG_DWORD, &v, sizeof v);
}

static void setStep(int s) {
    g_step = s;
    g_focus = s == WORK ? 0 : B_GO;
    g_hot = g_down = 0;
    trace();
    InvalidateRect(g_wnd, nullptr, FALSE);
}

static void start() {
    g_goal = 0;
    g_shown = 0;
    g_shownAt = nowMs();
    g_result = 0;
    if (g_job) CloseHandle(g_job);
    setStep(WORK);
    g_job = CreateThread(
        nullptr, 0,
        [](void*) -> DWORD {
            CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            bool ok = g_remove ? uninstall() : install();
            CoUninitialize();
            g_result = ok ? 1 : 2;
            return 0;
        },
        nullptr, 0, nullptr);
}

static void pickDir() {
    IFileOpenDialog* d = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return;
    DWORD o = 0;
    d->GetOptions(&o);
    d->SetOptions(o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    d->SetTitle(T(L"설치할 폴더를 고르세요"));
    IShellItem* it = nullptr;
    PWSTR p = nullptr;
    // 늘 전용 폴더에 설치한다. 제거할 때 다른 파일과 섞이지 않는다
    if (SUCCEEDED(d->Show(g_wnd)) && SUCCEEDED(d->GetResult(&it)) &&
        SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p))) {
        Str s = p;
        while (!s.empty() && s.back() == L'\\') s.pop_back();
        g_dir = lstrcmpiW(s.substr(s.rfind(L'\\') + 1).c_str(), id().c_str()) ? s + L"\\" + id() : s;
    }
    CoTaskMemFree(p);
    drop(it);
    drop(d);
    InvalidateRect(g_wnd, nullptr, FALSE);
}

static Str windowTitle() { return say(g_remove ? L"%s 제거" : L"%s 설치", label().c_str()); }

static void langMenu();

static void command(int b) {
    switch (b) {
    case B_GO:
        if (g_step == CHOOSE || g_step == FAILED)
            start();
        else if (g_step == DONE) {
            if (!g_remove && g_run) launch(L"", 0);
            DestroyWindow(g_wnd);
        }
        return;
    case B_CLOSE:
    case B_X:
        if (g_step == FAILED && b == B_CLOSE) {
            setStep(CHOOSE);
            return;
        }
        if (g_step != WORK) DestroyWindow(g_wnd);
        return;
    case B_DIR:
        if (g_step == CHOOSE && !g_have && !g_remove) pickDir();
        return;
    case B_MIN: ShowWindow(g_wnd, SW_MINIMIZE); return;
    case B_LANG:
        if (g_step == CHOOSE) langMenu();
        return;
    }
    if (bool* f = b == B_DESK   ? &g_desktop
                  : b == B_AUTO ? &g_autorun
                  : b == B_RUN  ? &g_run
                  : b == B_WIPE ? &g_wipe
                                : nullptr) {
        *f = !*f;
        InvalidateRect(g_wnd, nullptr, FALSE);
    }
}

static void head(const wchar_t* a, const wchar_t* b) {
    text(a, box(kX, 24, kCW, 40), 25, 700, P.text);
    text(b, box(kX + 1, 62, kCW, 30), 13.5f, 400, P.sub);
}

// 앱의 계기판과 같은 눈금
static void ringTo(float cx, float cy, float R, float f) {
    halo(cx, cy, R, R, P.accent, .16f * P.neon);
    g_target->DrawEllipse({{cx, cy}, R + 5, R + 5}, ink(P.line), 1);
    const int n = 50;
    for (int i = 0; i < n; ++i) {
        float a = (-90 + 360.f * (i + .5f) / n) * 3.14159265f / 180, c = std::cos(a), q = std::sin(a);
        D2D1_POINT_2F A = {cx + c * (R - 16), cy + q * (R - 16)}, B = {cx + c * (R - 2), cy + q * (R - 2)};
        bool on = i < f * n - .01f;
        if (on && P.neon > 0) g_target->DrawLine(A, B, ink(P.tint, .2f * P.neon), 10);
        g_target->DrawLine(A, B, ink(on ? P.tint : P.line), 4);
    }
}

// 긴 경로는 가운데를 줄인다. 한글은 영문보다 넓게 센다
static Str shorten(const Str& s, float most) {
    auto wide = [](wchar_t c) { return c > 0x1100 ? 1.8f : 1.f; };
    float n = 0;
    for (wchar_t c : s) n += wide(c);
    if (n <= most) return s;
    size_t i = 0, j = s.size();
    float a = 0, b = 0;
    while (i < j && a + wide(s[i]) < most * .3f) a += wide(s[i++]);
    while (j > i && b + wide(s[j - 1]) < most * .66f) b += wide(s[--j]);
    return s.substr(0, i) + L"\u2026" + s.substr(j);
}

static void draw() {
    static ID2D1Bitmap* back;
    static float backK;
    static bool backDark;
    static ID2D1RenderTarget* owner;
    if (!back || backK != g_scale || backDark != g_dark || owner != g_target) {
        drop(back);
        ID2D1BitmapRenderTarget* t = nullptr;
        if (SUCCEEDED(layer(kW, kH + kBar, &t))) {
            t->BeginDraw();
            backdrop(t, kW, kH, kBar);
            if (SUCCEEDED(t->EndDraw())) t->GetBitmap(&back);
            t->Release();
        }
        backK = g_scale;
        backDark = g_dark;
        owner = g_target;
    }
    g_hits.clear();
    g_busy = false;
    g_clip = {-1, -kBar - 1, kW + 1, kH + 1};
    for (auto& a : g_anim) a.second.moving = false;
    if (back)
        g_target->DrawBitmap(back, RF{0, -kBar, kW, kH}, 1, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
    else
        g_target->Clear(D2D1::ColorF(P.bg));
    // 왼쪽: 앱의 옆 메뉴와 같은 모양의 단계 표시
    logo(box(20, 24, 34, 34));
    text(kName, box(64, 23, 116, 34), 17, 700, P.text, VMID);
    const int now = g_step == FAILED ? 1 : g_step;
    const wchar_t* icon[] = {L"\uE713", g_remove ? L"\uE74D" : L"\uE896", L"\uE73E"};
    const wchar_t* name[] = {g_remove ? L"제거 준비" : L"설치 준비",
        g_remove ? L"제거"
        : g_have ? L"업데이트"
                 : L"설치",
        L"완료"};
    for (int i = 0; i < 3; ++i) {
        RF r = box(12, 92 + i * 42.f, 200, 38);
        float t = anim(3000 + i, i == now);
        if (t > 0) {
            grad(r, 8, P.accent, .26f * t, P.accent, .02f * t, {r.left, 0}, {r.right, 0});
            glow({r.left, r.top + 19 - 10 * t, r.left + 3, r.top + 19 + 10 * t}, 1.5f, P.tint, t);
        }
        text(i < now ? L"\uE73E" : icon[i], {r.left + 8, r.top, r.left + 44, r.bottom}, 16, 400,
            i < now ? P.tint : mix(P.sub, P.tint, t), CENTER | VMID | ICON);
        text(name[i], {r.left + 46, r.top, r.right, r.bottom}, 14, i == now ? 600 : 400, mix(P.sub, P.text, t), VMID);
    }
    text(say(L"버전 %s", kVersion).c_str(), box(22, kH - 56, 180, 18), 12, 600, P.sub);
    text(L"Edenova Games", box(22, kH - 36, 180, 18), 12, 400, P.sub);
    if (g_step == CHOOSE) choice(B_LANG, box(20, kH - 104, 160, 32), kLangs[g_lang].name);
    const float y = kH - 58;
    auto left = [&](const wchar_t* s) { button(B_CLOSE, {kX, y, kX + 96, y + 36}, s); };
    auto right = [&](const wchar_t* s, int style) { button(B_GO, {kX + kCW - 124, y, kX + kCW, y + 36}, s, style); };
    if (g_step == CHOOSE && !g_remove) {
        head(g_have == 2 ? L"마우스닥터를 다시 설치합니다"
             : g_have    ? L"새 버전으로 바꿉니다"
                         : L"마우스닥터를 설치합니다",
            g_have ? L"설정과 학습한 내용은 그대로 이어집니다."
                   : L"고장 난 마우스를 바로잡는 앱입니다. 관리자 권한은 필요 없습니다.");
        RF r = box(kX, 98, kCW, 70);
        card(r);
        const Str d = shorten(g_dir, g_have ? 72.f : 57.f);
        text(g_have ? L"설치된 위치" : L"설치 위치", {r.left + 20, r.top + 14, r.right, r.bottom}, 15, 600, P.text);
        text(d.c_str(), {r.left + 20, r.top + 38, r.right - (g_have ? 20 : 120), r.bottom}, 12.5f, 400, P.sub);
        if (!g_have) button(B_DIR, {r.right - 104, r.top + 18, r.right - 20, r.top + 52}, L"변경");
        rowToggle(
            B_DESK, box(kX, 180, kCW, 70), L"바탕 화면에 바로 가기 만들기", L"시작 메뉴에는 항상 만듭니다.", g_desktop);
        rowToggle(B_AUTO, box(kX, 262, kCW, 70), L"Windows 시작 시 자동 실행",
            L"로그인하면 창 없이 트레이에서 시작합니다.", g_autorun);
        left(L"취소");
        right(g_have == 2 ? L"다시 설치" : g_have ? L"업데이트" : L"설치", 1);
    } else if (g_step == CHOOSE) {
        head(L"마우스닥터를 제거합니다", L"제거하면 마우스 보정이 멈춥니다.");
        RF r = box(kX, 98, kCW, 70);
        card(r);
        text(L"지우는 것", {r.left + 20, r.top + 14, r.right, r.bottom}, 15, 600, P.text);
        text(L"프로그램, 바로 가기, 자동 실행 등록", {r.left + 20, r.top + 38, r.right, r.bottom}, 12.5f, 400, P.sub);
        rowToggle(B_WIPE, box(kX, 180, kCW, 70), L"설정과 학습한 내용도 지우기",
            L"남겨 두면 다시 설치했을 때 그대로 이어 쓸 수 있습니다.", g_wipe);
        left(L"취소");
        right(L"제거", 2);
    } else if (g_step == WORK) {
        head(g_remove ? L"제거하고 있습니다"
             : g_have ? L"업데이트하고 있습니다"
                      : L"설치하고 있습니다",
            L"잠시만 기다려 주세요.");
        const float cx = kX + kCW / 2, cy = 226;
        ringTo(cx, cy, 104, g_shown / 100);
        wchar_t t[8];
        swprintf_s(t, L"%d", (int)std::lround(g_shown));
        text(t, box(cx - 80, cy - 42, 160, 62), 50, 600, P.text, CENTER | VMID | NUM);
        text(L"%", box(cx - 80, cy + 22, 160, 22), 14, 400, P.sub, CENTER | VMID);
        text(g_doing.load(), box(kX, 352, kCW, 26), 14, 600, P.sub, CENTER | VMID);
        g_busy = true;
    } else if (g_step == DONE) {
        head(g_remove ? L"제거했습니다"
             : g_have ? L"업데이트를 마쳤습니다"
                      : L"설치를 마쳤습니다",
            g_remove ? (g_wipe ? L"설정과 학습한 내용도 지웠습니다." : L"설정과 학습한 내용은 남겨 두었습니다.")
                     : L"시작 메뉴에서 언제든 열 수 있습니다.");
        const float cx = kX + kCW / 2, cy = g_remove ? 222.f : 188.f, R = g_remove ? 96.f : 78.f, s = R / 96;
        ringTo(cx, cy, R, 1);
        D2D1_POINT_2F a = {cx - 30 * s, cy + 2 * s}, m = {cx - 8 * s, cy + 24 * s}, e = {cx + 32 * s, cy - 22 * s};
        static ID2D1StrokeStyle* rnd;
        if (!rnd)
            g_d2d->CreateStrokeStyle(
                D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND), nullptr,
                0, &rnd);
        for (int k = P.neon > 0 ? 0 : 1; k < 2; ++k) {
            auto* c = ink(P.tint, k ? 1.f : .16f * P.neon);
            g_target->DrawLine(a, m, c, k ? 7.f : 17.f, rnd);
            g_target->DrawLine(m, e, c, k ? 7.f : 17.f, rnd);
        }
        if (!g_remove)
            rowToggle(B_RUN, box(kX, 290, kCW, 70), L"마우스닥터 바로 열기",
                L"처음이라면 사용 안내와 마우스 진단이 이어집니다.", g_run);
        right(L"완료", 1);
    } else {
        head(g_remove ? L"제거하지 못했습니다" : L"설치하지 못했습니다", L"아래 내용을 확인해 주세요.");
        RF r = box(kX, 98, kCW, 104);
        card(r);
        text(L"\uE7BA", {r.left + 14, r.top + 16, r.left + 54, r.top + 46}, 20, 400, P.bad, CENTER | VMID | ICON);
        text(g_error.c_str(), {r.left + 62, r.top + 20, r.right - 20, r.bottom}, 14, 400, P.text);
        left(L"뒤로");
        right(L"다시 시도", 1);
    }
    winButton(B_MIN, box(kW - 10 - 84, -25, 40, 28), L"\uE921", false);
    if (g_step != WORK) winButton(B_X, box(kW - 10 - 42, -25, 40, 28), L"\uE8BB", true);
}

static void langMenu() {
    POINT p = {(LONG)(20 * g_scale), (LONG)((kH - 104 + kBar) * g_scale)};
    ClientToScreen(g_wnd, &p);
    HMENU m = CreatePopupMenu();
    for (int i = 0; i < kLangCount; ++i)
        AppendMenuW(m, MF_STRING | (i == g_lang ? MF_CHECKED : 0), 1 + i, kLangs[i].name);
    int k = TrackPopupMenu(m, TPM_RETURNCMD | TPM_BOTTOMALIGN, p.x, p.y, 0, g_wnd, nullptr);
    DestroyMenu(m);
    if (!k) return;
    g_langPick = kLangs[k - 1].id;
    setLang(g_langPick);
    SetWindowTextW(g_wnd, windowTitle().c_str());
    InvalidateRect(g_wnd, nullptr, FALSE);
}

static float unit(int px, bool y) { return px / g_scale - (y ? kBar : 0); }

static const Hit* under(LPARAM lp) {
    float x = unit(GET_X_LPARAM(lp), false), y = unit(GET_Y_LPARAM(lp), true);
    for (size_t i = g_hits.size(); i-- > 0;) {
        RF r = g_hits[i].r;
        if (x >= r.left && x < r.right && y >= r.top && y < r.bottom) return &g_hits[i];
    }
    return nullptr;
}

static SIZE wanted(HWND w) {
    MONITORINFO m = {sizeof m};
    GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &m);
    const float d = g_dpi / 96.f, z = std::min(kZoom, std::min((m.rcWork.right - m.rcWork.left) / (kW * d),
                                                          (m.rcWork.bottom - m.rcWork.top) / ((kH + kBar) * d)));
    g_scale = d * z;
    return {std::lround(kW * g_scale), std::lround((kH + kBar) * g_scale)};
}

static void paint(HWND w) {
    PAINTSTRUCT ps;
    HDC wd = BeginPaint(w, &ps);
    RECT c;
    GetClientRect(w, &c);
    static HDC mem;
    static HBITMAP bmp;
    static SIZE have;
    static ID2D1DCRenderTarget* dc;
    if (c.right > 0 && c.bottom > 0 && initFonts()) {
        if (!mem || have.cx != c.right || have.cy != c.bottom) {
            if (mem) DeleteDC(mem);
            if (bmp) DeleteObject(bmp);
            BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), c.right, -c.bottom, 1, 32}};
            void* bits;
            mem = CreateCompatibleDC(wd);
            bmp = CreateDIBSection(wd, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
            SelectObject(mem, bmp);
            have = {c.right, c.bottom};
        }
        if (!dc) {
            auto p = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
            if (SUCCEEDED(g_d2d->CreateDCRenderTarget(&p, &dc))) dc->CreateSolidColorBrush(D2D1::ColorF(0), &g_brush);
        }
        if (dc && g_brush && SUCCEEDED(dc->BindDC(mem, &c))) {
            g_target = dc;
            dc->SetDpi(96 * g_scale, 96 * g_scale);
            dc->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
            dc->BeginDraw();
            dc->SetTransform(D2D1::Matrix3x2F::Translation(0, kBar));
            draw();
            if (FAILED(dc->EndDraw())) {
                drop(g_brush);
                drop(dc);
                InvalidateRect(w, nullptr, FALSE);
            }
        }
        GdiFlush();
        BitBlt(wd, 0, 0, c.right, c.bottom, mem, 0, 0, SRCCOPY);
        if (g_busy)
            SetTimer(w, 1, 15, nullptr);
        else
            KillTimer(w, 1);
    }
    EndPaint(w, &ps);
}

static void tick() {
    // 눈금은 실제 진행을 부드럽게 따라가고, 다 차면 다음 화면으로 간다
    if (g_step == WORK) {
        double t = nowMs();
        float dt = (float)std::min(50., t - g_shownAt);
        g_shownAt = t;
        const int r = g_result;
        const float to = (float)g_goal;
        g_shown = motionOn() ? std::min(to, g_shown + dt * .16f) : to;
        if (r == 2) {
            setStep(FAILED);
            MessageBeep(MB_ICONWARNING);
        } else if (r == 1 && g_shown >= 99.9f)
            setStep(DONE);
    }
    InvalidateRect(g_wnd, nullptr, FALSE);
}

static void loadTheme(HWND w) {
    pickTheme(g_light ? 1 : 0);
    BOOL d = g_dark;
    DwmSetWindowAttribute(w, 20, &d, sizeof d);
    frameLook(w, false);
    InvalidateRect(w, nullptr, FALSE);
}

static LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        g_wnd = w;
        loadTheme(w);
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_NCCALCSIZE: return 0;
    case WM_NCACTIVATE: return DefWindowProcW(w, msg, wp, -1);
    case 0xAE:
    case 0xAF: return 0;  // 예전 모양의 제목 줄을 덧그리지 않게 한다
    case WM_NCHITTEST: {
        POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(w, &p);
        return g_down || under(MAKELPARAM(p.x, p.y)) || unit(p.y, true) >= 72 ? HTCLIENT : HTCAPTION;
    }
    case WM_PAINT: paint(w); return 0;
    case WM_TIMER: tick(); return 0;
    case WM_COMMAND:
        if (!HIWORD(wp)) command(LOWORD(wp));
        return 0;
    case WM_SETTINGCHANGE:
    case WM_THEMECHANGED:
        if (msg == WM_THEMECHANGED || (lp && !lstrcmpW((LPCWSTR)lp, L"ImmersiveColorSet")) || wp == SPI_SETHIGHCONTRAST)
            loadTheme(w);
        break;
    case WM_DPICHANGED: {
        g_dpi = HIWORD(wp);
        auto* r = (RECT*)lp;
        SIZE s = wanted(w);
        SetWindowPos(w, nullptr, r->left, r->top, s.cx, s.cy, SWP_NOZORDER | SWP_NOACTIVATE);
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    }
    case WM_MOUSEMOVE: {
        auto* h = under(lp);
        int i = h ? h->id : 0;
        if (i != g_hot) {
            g_hot = i;
            InvalidateRect(w, nullptr, FALSE);
        }
        if (!g_test) {
            TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, w, 0};
            TrackMouseEvent(&t);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        g_hot = 0;
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    case WM_LBUTTONDOWN: {
        auto* h = under(lp);
        g_focusVis = false;
        if (h) {
            g_down = h->id;
            if (h->id < B_MIN) g_focus = h->id;
            SetCapture(w);
        }
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    }
    case WM_LBUTTONUP: {
        int d = g_down;
        g_down = 0;
        if (GetCapture() == w) ReleaseCapture();
        auto* h = under(lp);
        InvalidateRect(w, nullptr, FALSE);
        if (d && h && h->id == d) command(d);
        return 0;
    }
    case WM_CAPTURECHANGED: g_down = 0; return 0;
    case WM_KEYDOWN: {
        if (wp == VK_ESCAPE) {
            command(B_X);
            return 0;
        }
        std::vector<int> v;
        for (auto& h : g_hits)
            if (h.id < B_MIN) v.push_back(h.id);
        if (v.empty()) return 0;
        int n = (int)v.size(), i = -1;
        for (int k = 0; k < n; ++k)
            if (v[k] == g_focus) i = k;
        if (wp == VK_TAB) {
            g_focus = v[i < 0 ? 0 : (i + (GetKeyState(VK_SHIFT) < 0 ? n - 1 : 1)) % n];
            g_focusVis = true;
            InvalidateRect(w, nullptr, FALSE);
        } else if ((wp == VK_RETURN || wp == VK_SPACE) && !(lp & 0x40000000) && i >= 0)
            command(g_focus);
        return 0;
    }
    case WM_CLOSE: command(B_X); return 0;
    case WM_ENDSESSION: return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    // 내려받은 폴더에 섞여 있는 다른 DLL 을 불러오지 않는다
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    g_inst = inst;
    {
        wchar_t p[2048];
        GetModuleFileNameW(nullptr, p, 2048);
        g_exe = p;
    }
    int n = 0;
    PWSTR* a = CommandLineToArgvW(GetCommandLineW(), &n);
    bool silent = false, noDesk = false, noAuto = false;
    Str want;
    for (int i = 1; i < n; ++i) {
        Str s = a[i];
        if (s == L"--test")
            g_test = true;
        else if (s == L"--light")
            g_light = true;
        else if (s == L"--silent")
            silent = true;
        else if (s == L"--uninstall")
            g_remove = true;
        else if (s == L"--wipe")
            g_wipe = true;
        else if (s == L"--no-desktop")
            noDesk = true;
        else if (s == L"--no-autorun")
            noAuto = true;
        else if (!s.compare(0, 6, L"--dir="))
            want = s.substr(6);
    }
    if (g_test) g_nameSuffix = L"-Test4";
    // 이미 쓰던 앱이 있으면 그 언어로 보여 준다
    {
        DWORD v = 0, cb = sizeof v;
        RegGetValueW(HKEY_CURRENT_USER, (L"Software\\" + id()).c_str(), L"Lang", RRF_RT_REG_DWORD, nullptr, &v, &cb);
        g_langPick = langArg(GetCommandLineW());
        setLang(g_langPick ? g_langPick : (int)v);
    }
    const Str self = g_exe.substr(g_exe.rfind(L'\\') + 1), here = g_exe.substr(0, g_exe.rfind(L'\\')),
              key = kUninstall + id();
    if (!lstrcmpiW(self.c_str(), L"Uninstall.exe")) g_remove = true;
    // 설치 폴더를 지금 폴더로 쥐고 있으면 지울 수 없다
    {
        wchar_t t[MAX_PATH + 1];
        GetTempPathW(MAX_PATH, t);
        SetCurrentDirectoryW(t);
    }
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;
    CreateMutexW(nullptr, FALSE, (L"Local\\MouseDoctorSetup" + g_nameSuffix).c_str());
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND w = FindWindowW(L"MouseDoctorSetup", nullptr); w && !silent) SetForegroundWindow(w);
        return 1;
    }
    g_dir = regText(key, L"InstallLocation");
    const bool there = !g_dir.empty() && isFile(g_dir + L"\\MouseDoctor.exe");
    if (g_remove) {
        if (!lstrcmpiW(self.c_str(), L"Uninstall.exe"))
            g_dir = here;
        else if (g_dir.empty()) {
            if (!silent) MessageBoxW(nullptr, T(L"설치된 마우스닥터가 없습니다."), T(kName), MB_ICONINFORMATION);
            return 1;
        }
    }
    // 이미 있으면 그 자리에 덮어 쓰고, 지금 상태를 처음 값으로 보여 준다
    else if (there) {
        g_have = regText(key, L"DisplayVersion") == kVersion ? 2 : 1;
        g_desktop = hasLink(FOLDERID_Desktop);
        g_autorun = !regText(kRunKey, id().c_str()).empty();
        BYTE b[64];
        DWORD cb = sizeof b;
        if (RegGetValueW(HKEY_CURRENT_USER, kApproved, id().c_str(), RRF_RT_REG_BINARY, nullptr, b, &cb) ==
                ERROR_SUCCESS &&
            cb && (b[0] & 1))
            g_autorun = false;
    } else
        g_dir = want.empty() ? known(FOLDERID_LocalAppData) + L"\\Programs\\" + id() : want;
    if (noDesk) g_desktop = false;
    if (noAuto) g_autorun = false;
    if (silent) {
        bool ok = g_remove ? uninstall() : install();
        leave();
        return ok ? 0 : 1;
    }
    WNDCLASSEXW wc = {sizeof wc};
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.lpszClassName = L"MouseDoctorSetup";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    RegisterClassExW(&wc);
    POINT o = {};
    MONITORINFO mi = {sizeof mi};
    GetMonitorInfoW(MonitorFromPoint(o, MONITOR_DEFAULTTOPRIMARY), &mi);
    RECT k = mi.rcWork;
    g_dpi = GetDpiForSystem();
    HWND w = CreateWindowExW(0, wc.lpszClassName, windowTitle().c_str(),
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, k.left, k.top, 100, 100, nullptr, nullptr, inst,
        nullptr);
    if (!w) return 1;
    g_dpi = GetDpiForWindow(w);
    SIZE s = wanted(w);
    SetWindowPos(w, nullptr, (k.left + k.right - s.cx) / 2, (k.top + k.bottom - s.cy) / 2, s.cx, s.cy,
        SWP_NOZORDER | SWP_FRAMECHANGED);
    setStep(CHOOSE);
    ShowWindow(w, SW_SHOW);
    SetForegroundWindow(w);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if (g_job) WaitForSingleObject(g_job, 20000);
    leave();
    return 0;
}
