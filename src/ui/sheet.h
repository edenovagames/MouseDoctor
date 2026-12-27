// 앱 안에서 뜨는 창: 라이선스, 업데이트 내역, 보정 기록 초기화
#pragma once

// ---------- 글 읽는 창: 1 오픈소스 라이선스, 2 업데이트 내역 ----------
// gap: 위쪽 간격, h: 잰 높이
struct Para {
    std::wstring s;
    float size;
    int weight;
    float indent, gap;
    int how;
    bool dim, dot;
    float h;
};

// 지금 위치, 갈 위치, 글 전체 높이
static std::vector<Para> g_paras;
static float g_sheetAt, g_sheetTo, g_sheetAll, g_sheetK, g_grab = -1;
static double g_sheetT;
static const RF kSheet = {110, 42, 770, 578}, kSheetView = {134, 132, 746, 506};

static float sheetMax() { return std::max(0.f, g_sheetAll - (kSheetView.bottom - kSheetView.top)); }

// 리소스에 든 글을 문단으로 나누어 뒤에 붙인다
static void addText(int which, int res) {
    HRSRC f = FindResourceW(g_inst, MAKEINTRESOURCEW(res), RT_RCDATA);
    if (!f) return;
    const char* p = (const char*)LockResource(LoadResource(g_inst, f));
    int n = (int)SizeofResource(g_inst, f);
    std::wstring all(MultiByteToWideChar(CP_UTF8, 0, p, n, nullptr, 0), 0), cur;
    MultiByteToWideChar(CP_UTF8, 0, p, n, &all[0], (int)all.size());
    size_t in = 0;
    // 모아 둔 문단 하나. 원문의 줄바꿈과 들여쓰기만 화면에 맞게 바꾸고 글자는 그대로 둔다
    auto flush = [&] {
        if (cur.empty()) return;
        float left = in >= 4 ? 18.f : 0;
        size_t d = 0;
        while (d < cur.size() && iswdigit(cur[d])) ++d;
        size_t e = d && d < cur.size() && cur[d] == L'.' ? cur.find(L'.', d + 1) : std::wstring::npos;
        if (e != std::wstring::npos) {
            g_paras.push_back({cur.substr(0, e + 1), 14, 600, 0, 22, 0, false, false, 0});
            cur = e + 2 < cur.size() ? cur.substr(e + 2) : L"";
            left = 0;
        }
        if (!cur.empty()) {
            bool head = cur[0] == L'-';
            g_paras.push_back(
                {cur, head ? 14.f : 13.f, head ? 600 : 400, left, head ? 26.f : 10.f, 0, !head, false, 0});
        }
        cur.clear();
    };
    for (size_t i = 0; i < all.size();) {
        size_t e = std::min(all.find(L'\n', i), all.size());
        std::wstring l = all.substr(i, e - i);
        i = e + 1;
        while (!l.empty() && (l.back() == L'\r' || l.back() == L' ')) l.pop_back();
        size_t sp = std::min(l.find_first_not_of(L' '), l.size());
        l.erase(0, sp);
        // CHANGELOG
        if (which == 2) {
            if (!l.compare(0, 3, L"## "))
                g_paras.push_back({l.substr(3), 17, 700, 0, g_paras.empty() ? 0.f : 28.f, 0, false, false, 0});
            else if (!l.compare(0, 2, L"- "))
                g_paras.push_back({l.substr(2), 13.5f, 400, 18, 8, 0, false, true, 0});
            else if (!l.empty() && l[0] != L'#')
                g_paras.push_back({l, 13.5f, 400, 0, 6, 0, true, false, 0});
        } else if (sp >= 12) {
            flush();
            bool next = !g_paras.empty() && g_paras.back().how == CENTER;
            g_paras.push_back({l, 14, 600, 0, next ? 2.f : 22.f, CENTER, false, false, 0});
        } else if (l.empty())
            flush();
        else {
            if (cur.empty())
                in = sp;
            else
                cur += L' ';
            cur += l;
        }
    }
    if (which == 1) flush();
}

static void loadSheet(int which) {
    g_paras.clear();
    g_sheetAt = g_sheetTo = g_sheetK = 0;
    g_grab = -1;
    if (which == 1) {
        g_paras.push_back({L"마우스닥터", 17, 700, 0, 0, 0, false, false, 0});
        for (auto s : {L"© 2026 Edenova Games. 누구나 쓰고, 고치고, 나눌 수 있습니다. 보증은 하지 않습니다.",
                 L"앱 이름과 아이콘은 여기에 들어가지 않습니다.", L"소스 코드: github.com/EdenovaGames/MouseDoctor"})
            g_paras.push_back({s, 13.5f, 400, 0, 6, 0, false, false, 0});
        addText(1, 13);
        g_paras.push_back({L"WheelScrollFixer", 17, 700, 0, 40, 0, false, false, 0});
        g_paras.push_back({L"휠 튐을 가려내는 방식을 가져와 고쳐 썼습니다. github.com/MeteAvci/WheelScrollFixer", 13.5f, 400, 0, 6, 0,
            false, false, 0});
        addText(1, 14);
        g_paras.push_back({L"Microsoft C++ Standard Library", 17, 700, 0, 40, 0, false, false, 0});
        addText(1, 10);
    } else
        addText(2, kLangs[g_lang].changes);
    if (!g_paras.empty()) g_paras[0].gap = 0;
}

static RF sheetBar() {
    float H = kSheetView.bottom - kSheetView.top, m = sheetMax(), h = std::max(36.f, H * H / std::max(H, g_sheetAll)),
          y = kSheetView.top + (m > 0 ? g_sheetAt / m : 0) * (H - h);
    return box(kSheetView.right - 5, y, 5, h);
}

static void sheetTo(float y, bool now = false) {
    g_sheetTo = std::min(sheetMax(), std::max(0.f, y));
    if (now || !motionOn()) g_sheetAt = g_sheetTo;
    g_sheetT = nowMs();
    InvalidateRect(g_wnd, nullptr, FALSE);
}

static bool g_wipe[3];  // 초기화할 기록: 휠, 클릭, 포인터

// 보정 기록 초기화: 지울 것을 고르고 확인한다
static void resetSheet() {
    g_hits.clear();
    dim();
    RF r = box((kW - 480) / 2, (kH - 384) / 2, 480, 384);
    glass(r, r, 16);
    neon(r, 16, P.tint, .55f);
    const float x = r.left + 32, w = 480 - 64;
    bool any = false;
    text(L"보정 기록 초기화", {x, r.top + 24, r.right, r.bottom}, 22, 700, P.text);
    text(L"고른 횟수를 0으로 되돌립니다. 설정은 그대로 둡니다.", {x, r.top + 57, r.right - 20, r.bottom},
        13, 400, P.sub);
    unsigned long long clicks = 0;
    for (auto& f : g_clickFixed) clicks += f;
    const unsigned long long v[] = {g_fixed, clicks, g_ptrFixed};
    const wchar_t* name[] = {L"바로잡은 휠 튐", L"막은 더블 클릭", L"막은 포인터 떨림"};
    for (int i = 0; i < 3; ++i) {
        RF q = box(x, r.top + 92 + i * 64.f, w, 56);
        int id = ID_RESET0 + i;
        float s = anim(2000 + id, g_wipe[i]);
        any |= g_wipe[i];
        fill(q, 12, mix(P.inset, P.sub, anim(1000 + id, g_hot == id) * .1f));
        if (s > 0) fill(q, 12, P.accent, .1f * s);
        stroke(q, 12, P.line);
        neon(q, 12, P.tint, s);
        checkbox(box(q.left + 16, q.top + 16, 24, 24), s);
        text(name[i], {q.left + 56, q.top, q.right - 130, q.bottom}, 15, 600, P.text, VMID);
        text(num(v[i]), {q.right - 160, q.top, q.right - 18, q.bottom}, 18, 600, P.text, RIGHT | VMID | NUM);
        hit(id, q);
        ring(id, q, 12);
    }
    const float y = r.bottom - 58;
    button(ID_SHEETEND, {x, y, x + 96, y + 36}, L"취소");
    RF b = {r.right - 142, y, r.right - 32, y + 36};
    if (any)
        button(ID_RESETGO, b, L"초기화", 2);
    else {
        fill(b, 8, P.inset);
        stroke(b, 8, P.line);
        text(L"초기화", b, 13.5f, 600, P.sub, CENTER | VMID);
    }
}

static void sheet() {
    if (g_sheet == 3) {
        resetSheet();
        return;
    }
    g_hits.clear();
    dim();
    RF r = kSheet, v = kSheetView;
    glass(r, r, 16);
    neon(r, 16, P.tint, .55f);
    const float w = v.right - v.left - 24;
    text(g_sheet == 1 ? L"오픈소스 라이선스" : L"업데이트 내역", {v.left, r.top + 20, v.right, r.bottom}, 22, 700,
        P.text);
    text(g_sheet == 1 ? L"마우스닥터는 GPL 3.0으로 공개합니다." : L"마우스닥터에서 달라진 점입니다.",
        {v.left, r.top + 51, v.right, r.bottom}, 13, 400, P.sub);
    if (g_sheetK != g_scale) {
        g_sheetK = g_scale;
        g_sheetAll = 8;
        g_measure = true;
        g_target->PushAxisAlignedClip(RF{0, 0, 0, 0}, D2D1_ANTIALIAS_MODE_ALIASED);
        for (auto& p : g_paras) {
            p.h = text(p.s.c_str(), {0, 0, w - p.indent, 9999}, p.size, p.weight, P.text, p.how);
            g_sheetAll += p.gap + p.h;
        }
        g_target->PopAxisAlignedClip();
        g_measure = false;
        g_sheetTo = std::min(g_sheetTo, sheetMax());
        g_sheetAt = std::min(g_sheetAt, sheetMax());
    }
    if (g_sheetAt != g_sheetTo) {
        double t = nowMs();
        g_sheetAt += (g_sheetTo - g_sheetAt) * (1 - std::exp(-(float)std::min(50., t - g_sheetT) / 55));
        g_sheetT = t;
        if (std::fabs(g_sheetTo - g_sheetAt) < .4f)
            g_sheetAt = g_sheetTo;
        else
            g_busy = true;
    }
    for (float y : {v.top - 9, v.bottom + 8}) g_target->FillRectangle({v.left, y, v.right, y + 1}, ink(P.line));
    g_target->PushAxisAlignedClip(v, D2D1_ANTIALIAS_MODE_ALIASED);
    float y = v.top - std::round(g_sheetAt * g_scale) / g_scale;
    for (auto& p : g_paras) {
        y += p.gap;
        if (y < v.bottom && y + p.h > v.top) {
            text(p.s.c_str(), {v.left + p.indent, y, v.left + w, y + p.h + 1}, p.size, p.weight, p.dim ? P.sub : P.text,
                p.how);
            if (p.dot) dot(v.left + 6, y + 10, 2.5f, P.tint);
        }
        y += p.h;
    }
    g_target->PopAxisAlignedClip();
    if (sheetMax() > 0) fill(sheetBar(), 2.5f, g_grab >= 0 ? P.tint : P.sub, g_grab >= 0 ? 1.f : .55f);
    if (g_test) {
        setDword(L"SheetAt", (DWORD)std::lround(g_sheetAt));
        setDword(L"SheetMax", (DWORD)std::lround(sheetMax()));
    }
    button(ID_SHEETEND, {v.right - 110, r.bottom - 54, v.right, r.bottom - 18}, L"닫기", 1);
}

// 글 읽는 창의 스크롤. true = 처리함
static bool sheetInput(UINT msg, WPARAM wp, float x, float y) {
    if (g_sheet == 3) {
        if (msg != WM_KEYDOWN || wp != VK_ESCAPE) return false;
        command(ID_SHEETEND);
        return true;
    }
    const float H = kSheetView.bottom - kSheetView.top;
    RF b = sheetBar();
    if (msg == WM_MOUSEWHEEL) {
        sheetTo(g_sheetTo - GET_WHEEL_DELTA_WPARAM(wp) / 120.f * 72);
        return true;
    }
    if (msg == WM_LBUTTONDOWN && sheetMax() > 0 && x > kSheetView.right - 14 && x < kSheetView.right + 10 &&
        y >= kSheetView.top && y < kSheetView.bottom) {
        g_grab = y >= b.top && y < b.bottom ? y - b.top : (b.bottom - b.top) / 2;
        SetCapture(g_wnd);
        msg = WM_MOUSEMOVE;
    }
    if (msg == WM_MOUSEMOVE && g_grab >= 0) {
        sheetTo((y - g_grab - kSheetView.top) / std::max(1.f, H - (b.bottom - b.top)) * sheetMax(), true);
        return true;
    }
    if ((msg == WM_LBUTTONUP || msg == WM_CAPTURECHANGED) && g_grab >= 0) {
        g_grab = -1;
        if (msg == WM_LBUTTONUP) ReleaseCapture();
        InvalidateRect(g_wnd, nullptr, FALSE);
        return true;
    }
    if (msg != WM_KEYDOWN) return false;
    switch (wp) {
    case VK_ESCAPE: command(ID_SHEETEND); return true;
    case VK_UP: sheetTo(g_sheetTo - 48); return true;
    case VK_DOWN: sheetTo(g_sheetTo + 48); return true;
    case VK_PRIOR: sheetTo(g_sheetTo - H * .9f); return true;
    case VK_NEXT: sheetTo(g_sheetTo + H * .9f); return true;
    case VK_HOME: sheetTo(0); return true;
    case VK_END: sheetTo(sheetMax()); return true;
    }
    return false;
}
