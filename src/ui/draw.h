// 그리기 도구: 색, 글자, 카드와 단추. 앱(ui.h)과 설치 프로그램(setup.cpp)이 함께 써서 모양이 늘 같다
//  쓰는 쪽에서 nowMs() 를 먼저 정의하고, 그릴 곳(g_target)과 붓(g_brush)을 준비한다
#pragma once
#include <algorithm>
#include <cmath>
#include <d2d1.h>
#include <dwmapi.h>
#include <dwrite.h>
#include <map>
#include <string>
#include <vector>
#include "../lang/lang.h"
typedef D2D1_RECT_F RF;
static float g_scale = 1;  // 단위당 픽셀
static bool g_dark = false;

// ---------- 색 ----------
// top→card: 카드 위아래 색, accent: 채우는 색, tint: 글자·선·테두리용, neon: 빛 번짐 세기
struct Palette {
    UINT bg, top, card, inset, line, text, sub, accent, onAccent, good, bad, tint;
    float neon;
};

static const Palette kDark = {0x060908, 0x17211D, 0x0C1210, 0x111916, 0x22302A, 0xEEF5F1, 0x95A59D, 0x2BF59A, 0x00180D,
    0x2BF59A, 0xFF5A6E, 0x2BF59A, 1};
static const Palette kLight = {0xF0F5F2, 0xFFFFFF, 0xFBFDFC, 0xE6EEEA, 0xD3DED8, 0x14201B, 0x52625A, 0x25DC8E, 0x00180D,
    0x0B8A55, 0xCB2F45, 0x08774A, .3f};
static Palette P = kDark;

static UINT sys(int i) {
    COLORREF c = GetSysColor(i);
    return GetRValue(c) << 16 | GetGValue(c) << 8 | GetBValue(c);
}

static UINT mix(UINT a, UINT b, float t) {
    UINT r = 0;
    for (int s = 0; s <= 16; s += 8) {
        float x = (float)(a >> s & 255), y = (float)(b >> s & 255);
        r |= (UINT)(x + (y - x) * t + .5f) << s;
    }
    return r;
}

// 0 시스템 1 라이트 2 다크
static void pickTheme(int theme) {
    DWORD light = 1, cb = sizeof light;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &cb);
    g_dark = theme ? theme == 2 : !light;
    P = g_dark ? kDark : kLight;
    HIGHCONTRASTW hc = {sizeof hc};
    // 고대비 모드는 Windows 색을 따른다
    if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof hc, &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON)) {
        UINT bg = sys(COLOR_WINDOW), tx = sys(COLOR_WINDOWTEXT);
        P = {bg, bg, bg, bg, tx, tx, tx, sys(COLOR_HIGHLIGHT), sys(COLOR_HIGHLIGHTTEXT), tx, tx, tx, 0};
        g_dark = (bg >> 16) + (bg >> 8 & 255) + (bg & 255) < 384;
    }
}

// 제목 줄 없는 창의 테두리: 작은 창은 둥근 모서리와 그림자, 최대화하면 없음
static void frameLook(HWND w, bool max) {
    const UINT edge = P.neon > 0 ? mix(P.bg, P.tint, g_dark ? .45f : .35f) : P.line;
    COLORREF line = max ? 0xFFFFFFFE : RGB(edge >> 16, edge >> 8 & 255, edge & 255);
    int round = max ? 1 : 2;
    MARGINS m = {0, 0, max ? 0 : 1, 0};
    DwmSetWindowAttribute(w, 33 /*CORNER*/, &round, sizeof round);
    DwmSetWindowAttribute(w, 34 /*BORDER_COLOR*/, &line, sizeof line);
    DwmExtendFrameIntoClientArea(w, &m);
}

// ---------- 그리기 도구 ----------
template <class T>
static void drop(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

static ID2D1Factory* g_d2d;
static IDWriteFactory* g_dwrite;
static ID2D1RenderTarget* g_target;
static ID2D1SolidColorBrush* g_brush;
// g_numFace: 계기판 느낌의 숫자 글꼴
static const wchar_t *g_face = L"Segoe UI", *g_iconFace = L"Segoe MDL2 Assets", *g_numFace = L"Segoe UI";

static bool initFonts() {
    if (!g_d2d && FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &g_d2d))) return false;
    if (!g_dwrite) {
        if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)&g_dwrite)))
            return false;
        IDWriteFontCollection* fc = nullptr;
        UINT32 i;
        BOOL ok = FALSE;
        if (SUCCEEDED(g_dwrite->GetSystemFontCollection(&fc))) {
            if (SUCCEEDED(fc->FindFamilyName(L"Segoe UI Variable Text", &i, &ok)) && ok)
                g_face = L"Segoe UI Variable Text";
            if (SUCCEEDED(fc->FindFamilyName(L"Segoe Fluent Icons", &i, &ok)) && ok) g_iconFace = L"Segoe Fluent Icons";
            g_numFace = SUCCEEDED(fc->FindFamilyName(L"Bahnschrift", &i, &ok)) && ok ? L"Bahnschrift" : g_face;
            fc->Release();
        }
    }
    return true;
}

// 화면과 픽셀이 정확히 맞는 보관용 그림. 크기를 맡기면 반올림으로 1픽셀 커져 다시 찍을 때 한 줄이 빠진다
static HRESULT layer(float w, float h, ID2D1BitmapRenderTarget** t) {
    return g_target->CreateCompatibleRenderTarget(
        {w, h}, {(UINT32)std::lround(w * g_scale), (UINT32)std::lround(h * g_scale)}, t);
}

static ID2D1SolidColorBrush* ink(UINT c, float a = 1) {
    g_brush->SetColor(D2D1::ColorF(c, a));
    return g_brush;
}

static RF box(float x, float y, float w, float h) { return {x, y, x + w, y + h}; }

static void fill(RF r, float rad, UINT c, float a = 1) { g_target->FillRoundedRectangle({r, rad, rad}, ink(c, a)); }

static void stroke(RF r, float rad, UINT c, float w = 1, float a = 1) {
    float h = w / 2;
    g_target->DrawRoundedRectangle({{r.left + h, r.top + h, r.right - h, r.bottom - h}, rad, rad}, ink(c, a), w);
}

static void dot(float x, float y, float r, UINT c, float a = 1) { g_target->FillEllipse({{x, y}, r, r}, ink(c, a)); }

// 1,234 (다음 네 번 부를 때까지 유효)
static const wchar_t* num(unsigned long long v) {
    static wchar_t b[4][32];
    static int k;
    wchar_t* e = b[k = (k + 1) % 4] + 31;
    *e = 0;
    int i = 0;
    do {
        if (i && i % 3 == 0) *--e = L',';
        *--e = (wchar_t)(L'0' + v % 10);
        v /= 10;
        ++i;
    } while (v);
    return e;
}

enum { LEFT = 0, CENTER = 1, RIGHT = 2, VMID = 4, ICON = 8, NUM = 16 };

// 다시 그리는 범위. 그 밖의 글자는 건너뛴다
static RF g_clip = {};
static bool g_measure = false;

#ifdef LANG_CHECK
// 새 언어를 더할 때 쓴다(set CL=/DLANG_CHECK 뒤에 빌드). 번역되지 않았거나 칸에 넘치거나 두 줄이 된 글을
// %TEMP%\\lang-check.txt 에 적는다
static void langCheck(const wchar_t* s, RF r, IDWriteTextLayout* l) {
    static std::map<std::wstring, int> seen;
    if (seen[s]++) return;
    DWRITE_TEXT_METRICS m;
    l->GetMetrics(&m);
    bool raw = false;
    for (auto* q = s; *q; ++q) raw |= g_lang && *q >= 0xAC00 && *q <= 0xD7A3;
    const bool over = m.height > r.bottom - r.top + 1 || m.width > r.right - r.left + 1;
    wchar_t p[MAX_PATH + 20];
    GetTempPathW(MAX_PATH, p);
    lstrcatW(p, L"lang-check.txt");
    FILE* f = nullptr;
    if ((!raw && !over && m.lineCount < 2) || _wfopen_s(&f, p, L"a, ccs=UTF-8") || !f) return;
    fwprintf(f, L"%s%s%u줄 %.0fx%.0f / %.0fx%.0f | %s\n", raw ? L"번역없음 " : L"", over ? L"넘침 " : L"", m.lineCount,
        m.width, m.height, r.right - r.left, r.bottom - r.top, s);
    fclose(f);
}
#endif

// 지금 언어로 바꿔 그리고, 그린 높이를 돌려준다
static float text(const wchar_t* s, RF r, float size, int weight, UINT c, int how = 0) {
    if (!g_measure &&
        (r.left > g_clip.right || r.right < g_clip.left || r.top > g_clip.bottom || r.bottom < g_clip.top))
        return 0;
    s = T(s);
    static std::map<std::pair<int, int>, IDWriteTextFormat*> cache;
    auto*& f = cache[{g_lang, (int)(size * 10) * 10000 + weight + (how & ICON ? 5 : how & NUM ? 7 : 0)}];
    if (!f)
        g_dwrite->CreateTextFormat(how & ICON  ? g_iconFace
                                   : how & NUM ? g_numFace
                                               : g_face,
            nullptr, (DWRITE_FONT_WEIGHT)weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size,
            kLangs[g_lang].locale, &f);
    IDWriteTextLayout* l = nullptr;
    if (!f || FAILED(g_dwrite->CreateTextLayout(s, (UINT32)wcslen(s), f, r.right - r.left, r.bottom - r.top, &l)))
        return 0;
    DWRITE_TEXT_METRICS m = {};
    l->GetMetrics(&m);
    // 한글이 단어 중간에서 끊기지 않게 글자 사이를 붙여 다시 배치한다
    if (m.lineCount > 1) {
        std::wstring j;
        for (auto* q = s; *q; ++q) {
            j += *q;
            if (*q > L' ' && q[1] > L' ') j += L'\x2060';
        }
        IDWriteTextLayout* k = nullptr;
        if (SUCCEEDED(
                g_dwrite->CreateTextLayout(j.c_str(), (UINT32)j.size(), f, r.right - r.left, r.bottom - r.top, &k))) {
            l->Release();
            l = k;
        }
    }
    if (!(how & ICON) && size < 15) l->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM, size * 1.5f, size * 1.15f);
    l->SetTextAlignment(how & CENTER  ? DWRITE_TEXT_ALIGNMENT_CENTER
                        : how & RIGHT ? DWRITE_TEXT_ALIGNMENT_TRAILING
                                      : DWRITE_TEXT_ALIGNMENT_LEADING);
    if (how & VMID) l->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
#ifdef LANG_CHECK
    if (!(how & ICON)) langCheck(s, r, l);
#endif
    g_target->DrawTextLayout({r.left, r.top}, l, ink(c));
    l->GetMetrics(&m);
    l->Release();
    return m.height;
}

static void grad(RF r, float rad, UINT c1, float a1, UINT c2, float a2, D2D1_POINT_2F from, D2D1_POINT_2F to) {
    D2D1_GRADIENT_STOP s[2] = {{0, D2D1::ColorF(c1, a1)}, {1, D2D1::ColorF(c2, a2)}};
    ID2D1GradientStopCollection* g = nullptr;
    ID2D1LinearGradientBrush* b = nullptr;
    if (SUCCEEDED(g_target->CreateGradientStopCollection(s, 2, &g)) &&
        SUCCEEDED(g_target->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(from, to), g, &b)))
        g_target->FillRoundedRectangle({r, rad, rad}, b);
    drop(b);
    drop(g);
}

// 가운데가 밝고 바깥으로 사라지는 빛
static void halo(float x, float y, float rx, float ry, UINT c, float a) {
    D2D1_GRADIENT_STOP s[3] = {{0, D2D1::ColorF(c, a)}, {.5f, D2D1::ColorF(c, a * .3f)}, {1, D2D1::ColorF(c, 0)}};
    ID2D1GradientStopCollection* g = nullptr;
    ID2D1RadialGradientBrush* b = nullptr;
    if (a > 0 && SUCCEEDED(g_target->CreateGradientStopCollection(s, 3, &g)) &&
        SUCCEEDED(
            g_target->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties({x, y}, {0, 0}, rx, ry), g, &b)))
        g_target->FillEllipse({{x, y}, rx, ry}, b);
    drop(b);
    drop(g);
}

// 빛나는 테두리
static void neon(RF r, float rad, UINT c, float a = 1) {
    if (a <= 0) return;
    const float e[] = {4, 2.5f, 1}, o[] = {.06f, .12f, .24f};
    for (int i = 0; i < 3; ++i)
        if (P.neon > 0)
            stroke({r.left - e[i], r.top - e[i], r.right + e[i], r.bottom + e[i]}, rad + e[i], c, e[i] * 2,
                o[i] * a * P.neon);
    stroke(r, rad, c, 1.3f, a);
}

// 빛나는 막대
static void glow(RF r, float rad, UINT c, float a = 1) {
    if (P.neon > 0)
        for (float e : {5.f, 2.5f})
            fill({r.left - e, r.top - e, r.right + e, r.bottom + e}, rad + e, c, .13f * a * P.neon);
    fill(r, rad, c, a);
}

// ---------- 누를 수 있는 것들 ----------
struct Hit {
    int id;
    RF r;
    bool slider;
    int lo, hi, step, val;
    bool link;
};

static std::vector<Hit> g_hits;
static int g_hot = 0, g_down = 0, g_focus = 0;
static bool g_focusVis = false, g_busy = false;

struct Anim {
    float v;
    double at;
    bool moving;
};

static std::map<int, Anim> g_anim;  // 1000+id: 올려놓음, 2000+id: 켜짐, 그 밖: 화면 전체

static bool motionOn() {
    static BOOL m = TRUE;
    static double asked = -1e9;
    if (nowMs() - asked > 3000) {
        asked = nowMs();
        SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &m, 0);
    }
    return m != 0;
}

static float anim(int key, bool on, float ms = 130) {
    float to = on ? 1.f : 0.f;
    double now = nowMs();
    auto it = g_anim.find(key);
    if (it == g_anim.end() || !motionOn()) {
        g_anim[key] = {to, now, false};
        return to;
    }
    Anim& a = it->second;
    float d = (float)std::min(33., now - a.at) / ms;
    a.at = now;
    a.v = a.v < to ? std::min(to, a.v + d) : std::max(to, a.v - d);
    a.moving = a.v != to;
    if (a.moving) g_busy = true;
    return a.v * a.v * (3 - 2 * a.v);
}

static void hit(int id, RF r, bool link = false) { g_hits.push_back({id, r, false, 0, 0, 0, 0, link}); }

static void ring(int id, RF r, float rad) {
    if (g_focusVis && g_focus == id) stroke({r.left - 3, r.top - 3, r.right + 3, r.bottom + 3}, rad + 3, P.tint, 2);
}

// 카드 r 의 일부만 다시 칠할 때도 같은 색이 나온다
static void glass(RF r, RF part, float rad) {
    grad(part, rad, P.top, 1, P.card, 1, {r.left, r.top}, {r.left, std::min(r.bottom, r.top + 150)});
}

static void card(RF r) {
    glass(r, r, 14);
    stroke(r, 14, P.line);
}

// style 0 보통 1 강조 2 위험
static void button(int id, RF r, const wchar_t* s, int style = 0, bool link = false) {
    float h = anim(1000 + id, g_hot == id), d = g_down == id && g_hot == id ? .12f : 0;
    UINT base = style == 1 ? P.accent : P.inset;
    fill(r, 8, mix(base, style == 1 ? P.text : P.sub, h * .12f + d));
    if (style == 1)
        neon(r, 8, P.accent, .5f + h * .5f);
    else {
        stroke(r, 8, P.line);
        neon(r, 8, style == 2 ? P.bad : P.tint, h * .8f);
    }
    text(s, r, 13.5f, 600, style == 1 ? P.onAccent : style == 2 ? P.bad : P.text, CENTER | VMID);
    hit(id, r, link);
    ring(id, r, 8);
}

// 누르면 메뉴가 열리는 칸
static void choice(int id, RF b, const wchar_t* now) {
    fill(b, 8, mix(P.inset, P.sub, anim(1000 + id, g_hot == id) * .12f));
    stroke(b, 8, P.line);
    text(now, {b.left + 14, b.top, b.right - 34, b.bottom}, 13.5f, 600, P.text, VMID);
    text(L"\uE70D", {b.right - 34, b.top, b.right - 8, b.bottom}, 11, 400, P.sub, CENTER | VMID | ICON);
    hit(id, b);
    ring(id, b, 8);
}

static void knob(int id, float right, float cy, bool on, bool enabled, float k = 1) {
    float t = anim(2000 + id, on), a = enabled ? 1.f : .4f, w = 44 * k, h = 24 * k;
    RF r = {right - w, cy - h / 2, right, cy + h / 2};
    fill(r, h / 2, mix(P.inset, P.accent, t * (g_dark ? .2f : 1)), a);
    stroke(r, h / 2, P.sub, 1, a * (1 - t) * .7f);
    neon(r, h / 2, P.tint, a * t);
    float x = r.left + h / 2 + (w - h) * t, q = h / 2 - 5 * k + anim(1000 + id, enabled && g_hot == id) * k;
    if (g_dark) halo(x, cy, h * .9f, h * .9f, P.accent, .5f * t * a);
    dot(x, cy, q, mix(P.sub, g_dark ? P.accent : P.onAccent, t), a);
}

static void rowToggle(int id, RF r, const wchar_t* head, const wchar_t* body, bool on, bool enabled = true) {
    card(r);
    text(head, {r.left + 20, r.top + 14, r.right - 80, r.bottom}, 15, 600, enabled ? P.text : P.sub);
    text(body, {r.left + 20, r.top + 38, r.right - 80, r.bottom}, 12.5f, 400, P.sub);
    knob(id, r.right - 20, r.top + 35, on, enabled);
    if (enabled) {
        hit(id, r);
        ring(id, r, 12);
    }
}

// 네모 안의 체크 표시. s 0 = 풀림, 1 = 고름
static void checkbox(RF c, float s) {
    fill(c, 7, mix(P.inset, P.accent, s));
    stroke(c, 7, P.sub, 1.3f, 1 - s);
    if (s <= 0) return;
    D2D1_POINT_2F a = {c.left + 6.5f, c.top + 12.5f}, m = {c.left + 10.5f, c.top + 16.5f},
                  e = {c.left + 17.5f, c.top + 8.5f};
    g_target->DrawLine(a, m, ink(P.onAccent, s), 2.4f);
    g_target->DrawLine(m, e, ink(P.onAccent, s), 2.4f);
}

static void segment(int first, int n, const wchar_t* const* names, RF r, int sel) {
    fill(r, 9, P.inset);
    stroke(r, 9, P.line);
    float w = (r.right - r.left) / n;
    for (int i = 0; i < n; ++i) {
        RF q = {r.left + w * i + 3, r.top + 3, r.left + w * (i + 1) - 3, r.bottom - 3};
        float t = anim(2000 + first + i, i == sel), h = anim(1000 + first + i, g_hot == first + i);
        fill(q, 7, P.accent, std::max(t * (g_dark ? .16f : 1), h * .1f));
        neon(q, 7, P.tint, t);
        text(names[i], q, 13.5f, 600, mix(mix(P.sub, P.text, h), g_dark ? P.accent : P.onAccent, t), CENTER | VMID);
        hit(first + i, q);
        ring(first + i, q, 7);
    }
}

static void slider(int id, float x, float y, float w, int lo, int hi, int step, int val, bool enabled = true) {
    float t = (float)(val - lo) / (hi - lo), cx = x + 9 + (w - 18) * t, a = enabled ? 1.f : .35f,
          h = anim(1000 + id, enabled && (g_hot == id || g_down == id));
    fill({x, y - 2.5f, x + w, y + 2.5f}, 2.5f, P.inset);
    stroke({x, y - 2.5f, x + w, y + 2.5f}, 2.5f, P.line);
    if (enabled)
        glow({x, y - 2.5f, cx, y + 2.5f}, 2.5f, P.tint);
    else
        fill({x, y - 2.5f, cx, y + 2.5f}, 2.5f, P.tint, a);
    if (enabled) halo(cx, y, 22 + 4 * h, 22 + 4 * h, P.accent, (.35f + .3f * h) * std::max(P.neon, .5f));
    dot(cx, y, 9, enabled ? P.tint : mix(P.card, P.tint, .35f));
    dot(cx, y, 7.5f, enabled ? P.accent : mix(P.card, P.accent, .35f));
    dot(cx, y, 4.5f, P.card);
    if (enabled) {
        g_hits.push_back({id, {x - 6, y - 14, x + w + 6, y + 14}, true, lo, hi, step, val, false});
        ring(id, {cx - 9, y - 9, cx + 9, y + 9}, 9);
    }
}

static void winButton(int id, RF r, const wchar_t* icon, bool close) {
    float h = anim(1000 + id, g_hot == id), d = g_down == id && g_hot == id ? .12f : 0;
    if (h > 0) fill(r, 8, close ? P.bad : P.sub, close ? h * (1 - d) : h * .18f + d);
    text(icon, r, 10.5f, 400, mix(P.sub, close ? 0xFFFFFF : P.text, h), CENTER | VMID | ICON);
    hit(id, r);
}

// 배경: 은은한 빛과 옆 메뉴의 빛 줄. bar: 위쪽 창 단추 줄의 높이
static void backdrop(ID2D1RenderTarget* t, float kW, float kH, float bar) {
    auto* was = g_target;
    g_target = t;
    t->SetTransform(D2D1::Matrix3x2F::Translation(0, bar));
    t->Clear(D2D1::ColorF(P.bg));
    if (P.neon > 0) {
        if (g_dark) {
            halo(kW * .78f, -60, kW * .62f, 420, P.accent, .17f);
            halo(60, kH + 40, 420, 320, P.accent, .11f);
        }
        float m = kH / 2;
        RF a = {223.5f, 20, 224.7f, m}, b = {223.5f, m, 224.7f, kH - 20};
        for (float e : {4.f, 2.f, 0.f})
            for (RF q : {a, b})
                grad({q.left - e, q.top, q.right + e, q.bottom}, 0, P.accent,
                    e > 0 ? .07f * P.neon : .6f * std::max(P.neon, .5f), P.accent, 0, {0, m},
                    {0, q.top < m ? 20 : kH - 20});
    } else
        fill({223.5f, -bar - 1, 224.5f, kH + 1}, 0, P.line);
    g_target = was;
}

// 진단 파형이 지나는 마우스. 아이콘(src/icon 의 large, small)과 같은 모양이며 좌표도 같은 1024칸을 쓴다. 작을 때는
// 마우스로 먼저 읽히게 몸통을 채운다
static void logo(RF m) {
    static ID2D1StrokeStyle* round;
    static ID2D1PathGeometry *mouse, *wave[2], *body, *low;
    ID2D1GeometrySink* k = nullptr;
    const float w = m.right - m.left;
    const bool big = w > 60;
    if (!round)
        g_d2d->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                     D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND),
            nullptr, 0, &round);
    if (!mouse && SUCCEEDED(g_d2d->CreatePathGeometry(&mouse)) && SUCCEEDED(mouse->Open(&k))) {
        const D2D1_BEZIER_SEGMENT a[] = {{{668, 150}, {742, 262}, {742, 420}}, {{742, 480}, {742, 546}, {742, 606}},
            {{742, 776}, {650, 874}, {512, 874}}, {{374, 874}, {282, 776}, {282, 606}},
            {{282, 546}, {282, 480}, {282, 420}}, {{282, 262}, {356, 150}, {512, 150}}};
        k->BeginFigure({512, 150}, D2D1_FIGURE_BEGIN_FILLED);
        k->AddBeziers(a, 6);
        k->EndFigure(D2D1_FIGURE_END_CLOSED);
        k->Close();
        drop(k);
    }
    if (!body && SUCCEEDED(g_d2d->CreatePathGeometry(&body)) && SUCCEEDED(body->Open(&k))) {
        const D2D1_BEZIER_SEGMENT a[] = {{{704, 64}, {832, 192}, {832, 384}}, {{832, 470}, {832, 554}, {832, 640}},
            {{832, 832}, {704, 960}, {512, 960}}, {{320, 960}, {192, 832}, {192, 640}},
            {{192, 554}, {192, 470}, {192, 384}}, {{192, 192}, {320, 64}, {512, 64}}};
        k->BeginFigure({512, 64}, D2D1_FIGURE_BEGIN_FILLED);
        k->AddBeziers(a, 6);
        k->EndFigure(D2D1_FIGURE_END_CLOSED);
        k->Close();
        drop(k);
    }
    // 파형이 보이는 아래쪽 창
    if (!low && SUCCEEDED(g_d2d->CreatePathGeometry(&low)) && SUCCEEDED(low->Open(&k))) {
        k->BeginFigure({224, 512}, D2D1_FIGURE_BEGIN_FILLED);
        k->AddLine({800, 512});
        k->AddLine({800, 640});
        k->AddBezier({{800, 814}, {686, 928}, {512, 928}});
        k->AddBezier({{338, 928}, {224, 814}, {224, 640}});
        k->EndFigure(D2D1_FIGURE_END_CLOSED);
        k->Close();
        drop(k);
    }
    const D2D1_POINT_2F p[2][7] = {{{296, 704}, {404, 704}, {468, 592}, {560, 816}, {624, 704}, {728, 704}, {728, 704}},
        {{130, 590}, {370, 590}, {442, 462}, {528, 738}, {596, 530}, {626, 590}, {894, 590}}};
    for (int i = 0; i < 2; ++i)
        if (!wave[i] && SUCCEEDED(g_d2d->CreatePathGeometry(&wave[i])) && SUCCEEDED(wave[i]->Open(&k))) {
            k->BeginFigure(p[i][0], D2D1_FIGURE_BEGIN_HOLLOW);
            k->AddLines(p[i] + 1, i ? 6 : 5);
            k->EndFigure(D2D1_FIGURE_END_OPEN);
            k->Close();
            drop(k);
        }
    if (!round || !mouse || !wave[0] || !wave[1] || !body || !low) return;
    grad(m, w * .27f, 0x2B3F38, 1, 0x0A110E, 1, {0, m.top}, {0, m.bottom});
    stroke({m.left + .5f, m.top + .5f, m.right - .5f, m.bottom - .5f}, w * .27f, 0xFFFFFF, 1, .10f);
    D2D1_MATRIX_3X2_F old;
    g_target->GetTransform(&old);
    const float z = w / 1024 * (big ? 1 : .93f), in = (w - 1024 * z) / 2;
    g_target->SetTransform(D2D1::Matrix3x2F::Scale(z, z) * D2D1::Matrix3x2F::Translation(m.left + in, m.top + in) *
                           D2D1::Matrix3x2F(old._11, old._12, old._21, old._22, old._31, old._32));
    ID2D1PathGeometry* v = wave[big];
    const UINT dark = 0x101916, white = 0xE6F2EC, green = 0x2BF59A;
    if (big) {
        g_target->FillGeometry(mouse, ink(0x1C2B25));
        g_target->DrawGeometry(mouse, ink(white), 42);
        g_target->DrawLine({512, 262}, {512, 356}, ink(0xE9F6F0), 46, round);
        g_target->DrawGeometry(v, ink(dark), 92, round);
        for (float e : {86.f, 66.f}) g_target->DrawGeometry(v, ink(green, .16f), e, round);
        g_target->DrawGeometry(v, ink(green), 40, round);
    } else {
        g_target->FillGeometry(body, ink(white));
        g_target->DrawLine({512, 64}, {512, 200}, ink(dark), 56);
        fill({448, 176, 576, 400}, 64, dark);
        g_target->FillGeometry(low, ink(dark));
        g_target->DrawGeometry(v, ink(green), 84, round);
    }
    g_target->SetTransform(old);
}
