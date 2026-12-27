// 화면 전체를 배치하고 그리기, 창 단추
#pragma once

static bool winId(int id) { return id >= ID_WMIN && id <= ID_WCLOSE; }

// 창 단추: 최소화, 최대화, 닫기. 안내나 진단이 떠 있을 때도 누를 수 있다
static void winButtons() {
    const wchar_t* icon[] = {L"\uE921", g_full ? L"\uE923" : L"\uE922", L"\uE8BB"};
    for (int i = 0; i < 3; ++i) winButton(ID_WMIN + i, box(kW - 10 - 42 * (3 - i), -25, 40, 28), icon[i], i == 2);
}

static void drawAll() {
    g_hits.clear();
    g_graph = g_gauge = g_stats = {};
    g_measure = g_guide != 0;
    for (auto& a : g_anim) a.second.moving = false;
    if (g_backdropStale || !g_bg) {
        drop(g_bg);
        drop(g_graphBg);
        ID2D1BitmapRenderTarget* b = nullptr;
        if (SUCCEEDED(layer(kW, kH + kBar, &b))) {
            b->BeginDraw();
            backdrop(b, kW, kH, g_barPx / g_scale);
            if (SUCCEEDED(b->EndDraw())) {
                b->GetBitmap(&g_bg);
                g_backdropStale = false;
            }
            b->Release();
        }
    }
    if (g_bg)
        g_target->DrawBitmap(g_bg, RF{0, -g_barPx / g_scale, kW, kH + kBar - g_barPx / g_scale}, 1,
            D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
    else
        g_target->Clear(D2D1::ColorF(P.bg));
    logo(box(20, 24, 34, 34));
    text(kName, box(64, 23, 116, 34), 17, 700, P.text, VMID);
    // state: 고장 보정이 켜져 있는지. 0 꺼짐 1 켜짐 -1 표시 안 함
    const bool on = g_enabled && g_hookOk;
    const PointerRule& pr = g_settings.ptr;

    struct N {
        const wchar_t *icon, *name;
        float y;
        int state;
    };

    const N n[] = {{L"\uE80F", L"홈", 78, -1}, {L"\uE895", L"휠 튐 보정", 150, on},
        {L"\uE8B0", L"더블 클릭 방지", 190, on && g_settings.click.on},
        {L"\uE7C2", L"포인터 떨림 보정", 230, on && (pr.still || pr.spike)}, {L"\uE8CB", L"스크롤 속도", 304, -1},
        {L"\uE962", L"버튼 역할 바꾸기", 344, -1}, {L"\uE713", L"설정", 514, -1}, {L"\uE946", L"정보", 556, -1}};
    text(L"고장 보정", box(22, 128, 180, 20), 11.5f, 600, P.sub);
    text(L"마우스 설정", box(22, 282, 180, 20), 11.5f, 600, P.sub);
    for (int i = 0; i < 8; ++i) {
        RF r = box(12, n[i].y, 200, 38);
        int id = ID_TAB0 + i;
        float t = anim(2000 + id, i == g_page), h = anim(1000 + id, g_hot == id);
        if (h > 0) fill(r, 8, P.sub, h * .1f);
        if (t > 0) {
            grad(r, 8, P.accent, .26f * t, P.accent, .02f * t, {r.left, 0}, {r.right, 0});
            glow({r.left, r.top + 19 - 10 * t, r.left + 3, r.top + 19 + 10 * t}, 1.5f, P.tint, t);
        }
        text(n[i].icon, {r.left + 8, r.top, r.left + 44, r.bottom}, 16, 400, mix(P.sub, P.tint, t),
            CENTER | VMID | ICON);
        text(n[i].name, {r.left + 46, r.top, r.right, r.bottom}, 14, i == g_page ? 600 : 400,
            mix(P.sub, P.text, std::max(t, h)), VMID);
        if (n[i].state >= 0)
            text(n[i].state ? L"켜짐" : L"꺼짐", {r.left, r.top, r.right - 8, r.bottom}, 11, 600,
                n[i].state ? P.tint : P.sub, RIGHT | VMID);
        hit(id, r);
        ring(id, r, 8);
    }
    void (*page[])() = {pageHome, pageWheel, pageClick, pagePointer, pageScroll, pageButtons, pageSettings, pageAbout};
    page[g_page]();
    if (g_guide)
        guide();
    else if (g_diag)
        diagDraw();
    else if (g_sheet)
        sheet();
    winButtons();
}

static const Hit* find(int id) {
    for (auto& h : g_hits)
        if (h.id == id) return &h;
    return nullptr;
}

static RECT px(RF r) {
    float k = g_scale;
    return {(LONG)std::floor(r.left * k), (LONG)std::floor(r.top * k), (LONG)std::ceil(r.right * k),
        (LONG)std::ceil(r.bottom * k)};
}

// 창 크기에 맞춘 조작 화면의 배율과 위치
static void layout(HWND w) {
    RECT c;
    GetClientRect(w, &c);
    if (c.right < 1 || c.bottom < 1) return;
    const float d = g_dpi / 96.f, cw = c.right / d, ch = c.bottom / d;
    const float m = std::min(cw / kW, ch / (kH + kBar));
    // 화면이 좁을 때만 줄인다
    const float z =
        std::max(.4f, std::min(m, g_full ? std::min(kMaxZoom, std::max(kZoom, 1 + (m - 1) * .75f)) : kZoom));
    g_scale = d * z;
    g_panelSize = {
        std::min(c.right, std::lround(kW * g_scale)), std::min(c.bottom, std::lround((kH + kBar) * g_scale))};
    g_barPx = (int)std::lround(kBar * g_scale);
    g_panelAt = {(c.right - g_panelSize.cx) / 2, (c.bottom - g_panelSize.cy) / 2 + g_barPx};
    bool wide = c.right > g_panelSize.cx + 2 || c.bottom > g_panelSize.cy + 2;
    if (!IsWindowVisible(w) || !wide || P.neon <= 0) {
        stopScene();
        return;
    }
    g_still = !motionOn();
    EnterCriticalSection(&g_sceneCs);
    g_scene.client = {c.right, c.bottom};
    LeaveCriticalSection(&g_sceneCs);
    if (!IsIconic(w)) startScene();
}

// 창 픽셀 -> 조작 화면 단위
static float uiX(LPARAM lp) { return (GET_X_LPARAM(lp) - g_panelAt.x) / g_scale; }

static float uiY(LPARAM lp) { return (GET_Y_LPARAM(lp) - g_panelAt.y) / g_scale; }

static bool within(const RECT& u, RF part) {
    RECT g = px(part);
    OffsetRect(&g, 0, g_barPx);
    return part.right > 0 && u.left >= g.left && u.top >= g.top && u.right <= g.right && u.bottom <= g.bottom;
}

// 따로따로 그려야 떨어진 두 곳 사이까지 다시 그리지 않는다
static void repaint(HWND w, RF r) {
    RECT q = px(r);
    OffsetRect(&q, g_panelAt.x, g_panelAt.y);
    InvalidateRect(w, &q, FALSE);
    UpdateWindow(w);
}

static void repaintId(HWND w, int id) {
    // 설명까지
    if (id == ID_LIMIT && g_page == 1) {
        repaint(w, {kLimitTip.left - 14, 4, kLimitTip.right + 14, kLimitTip.bottom + 18});
        return;
    }
    for (auto& h : g_hits)
        if (h.id == id) {
            RF r = {h.r.left - 24, h.r.top - 24, h.r.right + 24, h.r.bottom + 24};
            repaint(w, r);
            return;
        }
}

static void paint(HWND w) {
    layout(w);
    PAINTSTRUCT ps;
    HDC wd = BeginPaint(w, &ps);
    double t0 = nowMs();
    static SIZE size;
    RECT all = {0, 0, g_panelSize.cx, g_panelSize.cy}, at = all, u = ps.rcPaint;
    OffsetRect(&at, g_panelAt.x, g_panelAt.y - g_barPx);
    OffsetRect(&u, -at.left, -at.top);
    if (size.cx != g_panelSize.cx || size.cy != g_panelSize.cy || g_backdropStale) {
        size = g_panelSize;
        u = all;
    }
    if (IntersectRect(&u, &u, &all)) {
        EnterCriticalSection(&g_sceneCs);  // 배경 스레드가 그리다 만 화면을 가져가지 않게 한다
        if (initGfx(w, size)) {
            int part = g_guide || g_sheet || g_diag ? 0 : within(u, g_graph) ? 1 : within(u, g_gauge) ? 2 : 0;
            float k = 1 / g_scale;
            if (g_blank) {
                u = all;
                part = 0;
                g_blank = false;
            }
            // 늘 같은 자리에 그리고 바뀐 부분만 옮긴다. 일부만 다시 그릴 때 좌표를 옮기면 확대된 화면에서 글자가
            // 1픽셀씩 달라져, 전체를 다시 그리는 클릭 때마다 흔들려 보인다
            g_target->BeginDraw();
            g_target->SetTransform(D2D1::Matrix3x2F::Translation(0, g_barPx * k));
            g_clip = {u.left * k, (u.top - g_barPx) * k, u.right * k, (u.bottom - g_barPx) * k};
            g_target->PushAxisAlignedClip(g_clip, D2D1_ANTIALIAS_MODE_ALIASED);
            if (part == 1)
                graph();
            else if (part == 2)
                gauge();
            else {
                g_busy = false;
                drawAll();
            }
            if (g_busy || sweeping())
                SetTimer(w, TIMER_FX, 15, nullptr);
            else
                KillTimer(w, TIMER_FX);
            g_target->PopAxisAlignedClip();
            HRESULT hr = g_target->EndDraw();
            ID2D1Bitmap* pic = nullptr;
            if (SUCCEEDED(hr) && SUCCEEDED(hr = g_dc->BindDC(g_backDc, &u)) &&
                SUCCEEDED(hr = g_canvas->GetBitmap(&pic))) {
                // 그림은 만들 때의 배율을 갖고 있어 g_scale 와 다를 수 있다
                float dx, dy;
                pic->GetDpi(&dx, &dy);
                dx = 96 / dx;
                dy = 96 / dy;
                g_dc->BeginDraw();
                g_dc->DrawBitmap(pic, RF{0, 0, (float)(u.right - u.left), (float)(u.bottom - u.top)}, 1,
                    D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR,
                    RF{u.left * dx, u.top * dy, u.right * dx, u.bottom * dy});
                hr = g_dc->EndDraw();
                drop(pic);
            }
            if (FAILED(hr)) {
                freeGfx();
                if (hr == D2DERR_RECREATE_TARGET) InvalidateRect(w, nullptr, FALSE);
            } else {
                GdiFlush();
                BitBlt(wd, at.left + u.left, at.top + u.top, u.right - u.left, u.bottom - u.top, g_backDc, u.left,
                    u.top, SRCCOPY);
                // 검사용: 그리는 데 걸린 시간
                if (g_test)
                    setDword(part == 1             ? L"GraphUs"
                             : part == 2           ? L"GaugeUs"
                             : EqualRect(&u, &all) ? L"FrameUs"
                                                   : L"PartUs",
                        (DWORD)((nowMs() - t0) * 1000));
                g_scene.panel = at;
                g_scene.bits = (const BYTE*)g_bits;
                g_scene.pitch = g_panelSize.cx * 4;
                UnionRect(&g_scene.dirty, &g_scene.dirty, &u);
                g_scene.bg = P.bg;
                g_scene.tint = g_dark ? P.accent : P.tint;
                g_scene.power = g_dark ? 1.f : .7f;
                g_scene.scale = g_scale;
                g_scene.dark = g_dark;
            }
        }
        LeaveCriticalSection(&g_sceneCs);
        if (g_sceneThread) SetEvent(g_sceneWake);
    }
    // 움직이는 배경이 뜨기 전이나 쓸 수 없을 때의 바탕
    if (at.left > 0 || at.top > 0) {
        ExcludeClipRect(wd, at.left, at.top, at.right, at.bottom);
        HBRUSH b = CreateSolidBrush(RGB(P.bg >> 16, P.bg >> 8 & 255, P.bg & 255));
        FillRect(wd, &ps.rcPaint, b);
        DeleteObject(b);
    }
    EndPaint(w, &ps);
}

// 움직이는 곳만 다시 그린다
static void fxTick(HWND w) {
    if (g_diag == 2 && g_exam.cur == D_SPEED) {
        diagTick();
        if (g_diag == 2 && g_exam.cur == D_SPEED && speedMoved()) repaint(w, kSpeedBox);
        bool busy = false;
        for (auto& a : g_anim) busy |= a.second.moving;
        if (!busy) return;
    }
    std::vector<int> ids;
    bool all = false;
    for (auto& a : g_anim)
        if (a.second.moving) {
            int id = a.first % 1000;
            if (a.first >= 1000 && a.first < 3000 && find(id))
                ids.push_back(id);
            else
                all = true;
        }
    if (g_sheet && g_sheetAt != g_sheetTo)
        repaint(w, {kSheetView.left, kSheetView.top, kSheetView.right + 2, kSheetView.bottom});
    else if (g_page == 0 && !g_guide && !g_diag && sweeping())
        repaint(w, g_gauge);
    else if (!all && ids.empty()) {
        KillTimer(w, TIMER_FX);
        return;
    }
    if (all || ids.size() > 4) {
        InvalidateRect(w, nullptr, FALSE);
        return;
    }
    for (int id : ids) repaintId(w, id);
}

// 제목 줄 노릇을 하는 곳: 단추 줄, 이름과 제목 둘레의 빈 곳. 여기를 끌면 창이 움직이고 두 번 누르면 최대화된다
static const Hit* at(LPARAM lp);

static LRESULT hitTest(HWND w, LPARAM lp) {
    POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    ScreenToClient(w, &p);
    LPARAM q = MAKELPARAM(p.x, p.y);
    if (g_down || at(q)) return HTCLIENT;
    float x = uiX(q), y = uiY(q);
    return x < 0 || x >= kW || y >= kH || y < (g_guide || g_diag || g_sheet ? 0 : 72) ? HTCAPTION : HTCLIENT;
}
