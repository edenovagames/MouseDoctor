// 조작 화면의 배치 값, 테마, 그리기 자원
#pragma once
#include "draw.h"

// 조작 화면의 크기, 본문 왼쪽과 너비 (96dpi 기준). 작은 창은 kZoom 배로 띄우고, 최대화해도 kMaxZoom 배까지만 커진다.
// kBar: 조작 화면 맨 위의 창 단추 줄. 좌표로는 y 가 -kBar ~ 0 인 곳이다
static const float kW = 880, kH = 620, kX = 236, kCW = 616, kZoom = 1.1f, kMaxZoom = 1.2f, kBar = 32;
// 창 안에서 조작 화면의 (0, 0) 이 놓인 곳, 단추 줄까지 합친 크기,
// 단추 줄의 높이(픽셀). 나머지는 scene.h 의 배경이 채운다
static POINT g_panelAt = {};
static SIZE g_panelSize = {};
static int g_barPx = 0;
static bool g_full = false;  // 최대화된 상태
static const int kGuidePages = 5;
// g_page: 0 홈 1 휠 튐 2 더블 클릭 3 포인터 4 스크롤 5 버튼 6 설정 7 정보.  g_guide: 1~5 = 사용 안내
static int g_dpi = 96, g_page = 0, g_guide = 0;
static bool g_autorun = false;
// g_sheet: 떠 있는 글 읽는 창
static int g_sheet = 0;

// ---------- 색 ----------
static bool g_backdropStale = true;  // 배경을 다시 그려야 함

static void loadTheme() {
    pickTheme(g_theme);
    g_backdropStale = true;
    if (g_wnd) {
        BOOL d = g_dark;
        COLORREF cap = RGB(P.bg >> 16, P.bg >> 8 & 255, P.bg & 255),
                 tx = RGB(P.text >> 16, P.text >> 8 & 255, P.text & 255);
        DwmSetWindowAttribute(g_wnd, 20 /*DARK_MODE*/, &d, sizeof d);
        DwmSetWindowAttribute(g_wnd, 35 /*CAPTION_COLOR*/, &cap, sizeof cap);
        DwmSetWindowAttribute(g_wnd, 36 /*TEXT_COLOR*/, &tx, sizeof tx);
        frameLook(g_wnd, g_full);
        InvalidateRect(g_wnd, nullptr, FALSE);
    }
    // 메뉴도 같은 테마로 (문서화되지 않은 함수라 없으면 건너뛴다)
    if (HMODULE uiX = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) {
        auto mode = (int(WINAPI*)(int))GetProcAddress(uiX, MAKEINTRESOURCEA(135));
        auto flush = (void(WINAPI*)())GetProcAddress(uiX, MAKEINTRESOURCEA(136));
        if (mode && flush) {
            mode(g_dark ? 2 : 3);
            flush();
        }
    }
}

// ---------- 그리기 도구 ----------
#include "scene.h"
// g_canvas: 조작 화면 전체를 그려 두는 그림, g_dc: 거기서 바뀐
// 부분만 g_back 으로 옮긴다, g_blank: g_canvas 가 비어 있음
static ID2D1DCRenderTarget* g_dc;
static ID2D1BitmapRenderTarget* g_canvas;
static bool g_blank;
static ID2D1Bitmap *g_bg, *g_graphBg;
static HDC g_backDc;
static HBITMAP g_back;
static void* g_bits;
static HGDIOBJ g_backOld;
static SIZE g_backSize;

static void freeGfx() {
    g_scene.bits = nullptr;
    drop(g_bg);
    drop(g_graphBg);
    drop(g_brush);
    drop(g_canvas);
    drop(g_dc);
    g_target = nullptr;
    if (g_backDc) {
        SelectObject(g_backDc, g_backOld);
        DeleteObject(g_back);
        DeleteDC(g_backDc);
        g_backDc = nullptr;
    }
}

// 창을 숨기면 그리기 메모리를 돌려준다. g_sceneCs 를 쥔 채로 부르면 안 된다 (서로 기다린다)
static void releaseGfx() {
    stopScene();
    freeGfx();
}

static bool initGfx(HWND w, SIZE px) {
    if (!initFonts()) return false;
    if (g_backDc && (g_backSize.cx != px.cx || g_backSize.cy != px.cy)) {
        SelectObject(g_backDc, g_backOld);
        DeleteObject(g_back);
        DeleteDC(g_backDc);
        g_backDc = nullptr;
        g_backdropStale = true;
    }
    if (!g_backDc) {
        HDC d = GetDC(w);
        g_backDc = CreateCompatibleDC(d);
        BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), px.cx, -px.cy, 1, 32}};
        g_back = CreateDIBSection(d, &bi, DIB_RGB_COLORS, &g_bits, nullptr, 0);
        g_backOld = SelectObject(g_backDc, g_back);
        g_backSize = px;
        ReleaseDC(w, d);
    }
    if (!g_dc) {
        auto p = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
        RECT all = {0, 0, px.cx, px.cy};
        if (FAILED(g_d2d->CreateDCRenderTarget(&p, &g_dc)) || FAILED(g_dc->BindDC(g_backDc, &all)) ||
            FAILED(g_dc->CreateSolidColorBrush(D2D1::ColorF(0), &g_brush))) {
            freeGfx();
            return false;
        }
    }
    if (g_canvas) {
        auto z = g_canvas->GetPixelSize();
        if ((LONG)z.width != px.cx || (LONG)z.height != px.cy) drop(g_canvas);
    }
    if (!g_canvas) {
        if (FAILED(g_dc->CreateCompatibleRenderTarget(
                {(float)px.cx, (float)px.cy}, {(UINT32)px.cx, (UINT32)px.cy}, &g_canvas))) {
            freeGfx();
            return false;
        }
        g_canvas->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
        g_backdropStale = g_blank = true;
    }
    g_target = g_canvas;
    g_target->SetDpi(96 * g_scale, 96 * g_scale);
    return true;
}

// 위에 다른 창을 띄울 때 뒤를 어둡게
static void dim() { g_target->FillRectangle({0, -kBar - 1, kW, kH + 1}, ink(0, g_dark ? .62f : .38f)); }
