// 마우스와 키보드 입력
#pragma once

// ---------- 입력 ----------
static const Hit* at(LPARAM lp) {
    float x = uiX(lp), y = uiY(lp);
    for (size_t i = g_hits.size(); i-- > 0;) {
        RF r = g_hits[i].r;
        if (x >= r.left && x < r.right && y >= r.top && y < r.bottom) return &g_hits[i];
    }
    return nullptr;
}

static void slideTo(const Hit& h, float x) {
    float t = (x - h.r.left - 15) / (h.r.right - h.r.left - 30);
    int v = h.lo + (int)std::lround(std::min(1.f, std::max(0.f, t)) * (h.hi - h.lo) / h.step) * h.step;
    if (v != h.val) setSlider(h.id, v);
}

// true = 처리함
static bool uiInput(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    auto redraw = [&] { InvalidateRect(w, nullptr, FALSE); };
    if (g_sheet && !g_guide && sheetInput(msg, wp, uiX(lp), uiY(lp))) return true;
    switch (msg) {
    case WM_MOUSEMOVE: {
        if (g_test) g_testCur = (LONG)lp;
        if (g_down)
            if (auto* d = find(g_down))
                if (d->slider) {
                    Hit c = *d;
                    slideTo(c, uiX(lp));
                    return true;
                }
        auto* h = at(lp);
        int id = h ? h->id : 0;
        if (id != g_hot) {
            int o = g_hot;
            g_hot = id;
            repaintId(w, o);
            repaintId(w, id);
        }
        // 검사할 때는 진짜 커서가 창 위에 없어 곧바로 나갔다고 나온다
        if (!g_test) {
            TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, w, 0};
            TrackMouseEvent(&t);
        }
        return true;
    }
    case WM_MOUSELEAVE:
        if (g_hot) {
            int o = g_hot;
            g_hot = 0;
            repaintId(w, o);
        }
        return true;
    case WM_LBUTTONDOWN: {
        g_focusVis = false;
        auto* h = at(lp);
        SetFocus(w);
        if (h) {
            Hit c = *h;
            g_down = c.id;
            if (!winId(c.id)) g_focus = c.id;
            SetCapture(w);
            if (c.slider) slideTo(c, uiX(lp));
        }
        redraw();
        return true;
    }
    case WM_LBUTTONUP: {
        int d = g_down;
        g_down = 0;
        if (GetCapture() == w) ReleaseCapture();
        auto* h = at(lp);
        auto* s = d ? find(d) : nullptr;
        bool sl = s && s->slider, same = h && h->id == d;
        redraw();
        if (sl)
            saveAll();
        else if (d && same)
            command(d);
        return true;
    }
    case WM_CAPTURECHANGED:
        if (g_down) {
            g_down = 0;
            redraw();
        }
        return true;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            auto* h = find(g_hot);
            SetCursor(LoadCursor(nullptr, h && h->link ? IDC_HAND : IDC_ARROW));
            return true;
        }
        return false;
    case WM_KEYDOWN: {
        // 맨 끝의 창 단추 셋은 Tab 으로 고르지 않는다
        int n = (int)g_hits.size() - 3, i = -1;
        if (n < 1) return false;
        for (int k = 0; k < n; ++k)
            if (g_hits[k].id == g_focus) i = k;
        if (wp == VK_TAB) {
            i = i < 0 ? (GetKeyState(VK_SHIFT) < 0 ? n - 1 : 0) : (i + (GetKeyState(VK_SHIFT) < 0 ? n - 1 : 1)) % n;
            g_focus = g_hits[i].id;
            g_focusVis = true;
            redraw();
            return true;
        }
        if (wp == VK_ESCAPE && g_guide) {
            setGuide(0);
            return true;
        }
        if (wp == VK_ESCAPE && g_diag) {
            command(ID_DIAGQUIT);
            return true;
        }
        if (i < 0) return false;
        Hit h = g_hits[i];
        if (h.slider && (wp == VK_LEFT || wp == VK_DOWN || wp == VK_RIGHT || wp == VK_UP)) {
            int v = h.val + (wp == VK_RIGHT || wp == VK_UP ? h.step : -h.step);
            g_focusVis = true;
            if (v >= h.lo && v <= h.hi) {
                setSlider(h.id, v);
                saveAll();
            }
            return true;
        }
        if (!h.slider && (wp == VK_SPACE || wp == VK_RETURN) && !(lp & 0x40000000)) {
            g_focusVis = true;
            command(h.id);
            return true;
        }
        return false;
    }
    }
    return false;
}
