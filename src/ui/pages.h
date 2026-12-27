// 왼쪽 메뉴의 화면들: 홈, 보정 설정, 마우스 설정, 설정, 정보
#pragma once

// ---------- 화면 ----------
static void title(const wchar_t* head, const wchar_t* body) {
    text(head, box(kX, 24, kCW, 40), 25, 700, P.text);
    text(body, box(kX + 1, 62, kCW, 30), 13.5f, 400, P.sub);
}

static void label(RF r, const wchar_t* head, const wchar_t* value) {
    text(head, {r.left + 20, r.top + 14, r.right - 20, r.bottom}, 15, 600, P.text);
    if (value)
        text(value, {r.left + 20, r.top + 13, r.right - 20, r.bottom}, 17, 600, P.tint,
            RIGHT | (*value >= L'0' && *value <= L'9' ? NUM : 0));
}

static void ends(RF r, float y, const wchar_t* a, const wchar_t* b) {
    RF q = {r.left + 20, y, r.right - 20, y + 20};
    text(a, q, 12.5f, 400, P.sub);
    text(b, q, 12.5f, 400, P.sub, RIGHT);
}

static const wchar_t* const kRole[] = {
    L"그대로", L"왼쪽 클릭", L"오른쪽 클릭", L"휠 클릭", L"뒤로", L"앞으로", L"사용 안 함"};

// 방향 전환 키
static const wchar_t* const kTrig[] = {L"키보드 키 고르기...", L"옆 버튼 (뒤로)", L"옆 버튼 (앞으로)"};

static std::wstring trigName() {
    return g_settings.trig ? std::wstring(T(kTrig[g_settings.trig])) : keyName(g_settings.key);
}

// 누르면 그 화면으로 가는 카드
static void tile(int id, RF r) {
    card(r);
    neon(r, 14, P.tint, anim(1000 + id, g_hot == id) * .7f);
    hit(id, r);
    ring(id, r, 14);
}

static void pageHome() {
    // 휠 신호 그래프는 휠 튐 보정 화면에만 둔다. 여기는 모든 보정과 설정의 상태만 한 줄씩
    title(L"홈", L"모든 보정과 설정을 한눈에 봅니다. 누르면 그 화면으로 갑니다.");
    button(ID_DIAG, box(kX + kCW - 104, 28, 104, 32), L"마우스 진단");
    bool ok = g_hookOk, on = g_enabled && ok;
    RF r = box(kX, 98, 232, 210);
    card(r);
    g_gaugeCard = r;
    g_gauge = {r.left + 12, r.top + 8, r.right - 12, r.bottom - 8};
    gauge();
    const float x = kX + 244, w = kCW - 244;
    r = box(x, 98, w, 99);
    card(r);
    float t = anim(1, on, 220), cy = (r.top + r.bottom) / 2;
    UINT c = !ok ? P.bad : mix(P.sub, P.tint, t);
    glow({r.left + 1, r.top + 22, r.left + 4, r.bottom - 22}, 1.5f, c);
    text(!ok  ? L"마우스에 연결하지 못했습니다"
         : on ? L"마우스를 보정하고 있습니다"
              : L"보정이 꺼져 있습니다",
        box(r.left + 20, cy - 27, w - 110, 28), 16.5f, 700, P.text);
    text(!ok  ? L"프로그램을 다시 실행해 주세요."
         : on ? L"창을 닫아도 트레이에서 계속 작동합니다."
              : L"스크롤 속도와 버튼 역할은 계속 적용됩니다.",
        box(r.left + 20, cy + 3, w - 110, 24), 12.5f, 400, P.sub);
    knob(ID_TOGGLE, r.right - 20, cy, g_enabled, true, 1.3f);
    RF q0 = {r.right - 86, cy - 24, r.right - 12, cy + 24};
    hit(ID_TOGGLE, q0);
    ring(ID_TOGGLE, q0, 12);
    // 켜고 끄는 것과 상관없이 늘 적용되는 설정
    const Settings& g = g_settings;
    wchar_t a[80], b[80];
    const float sw = (w - 10) / 2;
    int changed = 0, first = -1;
    for (int i = BTN_M; i < BTN_COUNT; ++i)
        if (g.map[i]) {
            ++changed;
            if (first < 0) first = i;
        }
    auto mini = [&](int page, float left, const wchar_t* icon, const wchar_t* name, const wchar_t* value,
                    const wchar_t* sub, bool lit) {
        RF q = box(left, 209, sw, 99);
        tile(ID_GO0 + page, q);
        text(icon, {q.left + 14, q.top + 12, q.left + 34, q.top + 32}, 14, 400, P.sub, VMID | ICON);
        text(name, {q.left + 38, q.top + 12, q.right, q.top + 32}, 12.5f, 400, P.sub, VMID);
        text(value, {q.left + 14, q.top + 34, q.right, q.top + 70}, *value >= L'0' && *value <= L'9' ? 25.f : 19.f, 600,
            lit ? P.tint : P.text, VMID | (*value >= L'0' && *value <= L'9' ? NUM : 0));
        text(sub, {q.left + 14, q.top + 71, q.right - 6, q.bottom}, 12, 400, P.sub);
    };
    swprintf_s(a, L"%d%%", (int)std::lround(g.scroll.sens * 100));
    if (g.scroll.accel)
        swprintf_s(b, T(L"빠르게 굴리면 %.1f배까지"), std::exp(g.scroll.accel / 5. * std::log(3.)));
    else
        lstrcpyW(b, L"가속 없음");
    mini(4, x, L"\uE8CB", L"스크롤 속도", a, b, !(g.scroll.sens == 1 && !g.scroll.accel));
    const wchar_t* nb[] = {L"휠 클릭", L"뒤로", L"앞으로"};
    if (changed) {
        swprintf_s(a, T(L"%d개 바꿈"), changed);
        swprintf_s(b, L"%s \u2192 %s", T(nb[first - BTN_M]), T(kRole[g.map[first]]));
    } else {
        lstrcpyW(a, L"그대로");
        lstrcpyW(b, L"바꾼 버튼이 없습니다");
    }
    mini(5, x + sw + 10, L"\uE962", L"버튼 역할", a, b, changed > 0);
    // 고장 보정 세 가지: 지금 설정과 지금까지 바로잡은 횟수
    unsigned long long clicks = 0;
    for (auto& f : g_clickFixed) clicks += f;
    const PointerRule& p = g.ptr;
    const wchar_t* level[] = {L"약", L"보통", L"강"};
    wchar_t d[3][120];
    if (g.manual)
        swprintf_s(d[0], T(L"직접 전환, %s, 지금 방향 %s"), trigName().c_str(), T(g_lockDir > 0 ? L"위로" : L"아래로"));
    else
        swprintf_s(d[0], T(L"자동, 강도 %s"), T(level[g_strength]));
    swprintf_s(d[1], T(L"기준 시간 %.3f초%s, 드래그 끊김 방지 %s"), g.click.ms / 1000, g.clickAuto ? T(L"(자동)") : L"",
        T(g.click.drag ? L"켜짐" : L"꺼짐"));
    if (p.still)
        swprintf_s(d[2], T(L"멈춘 떨림 %d픽셀까지, 순간 튐 보정 %s"), p.px, T(p.spike ? L"켜짐" : L"꺼짐"));
    else
        lstrcpyW(d[2], L"순간 튐 보정 켜짐, 멈춘 떨림 보정 꺼짐");

    struct R {
        const wchar_t *icon, *name, *off, *unit;
        bool on;
        unsigned long long v;
    };

    const R row[] = {{L"\uE895", L"휠 튐 보정", L"", L"바로잡은 휠 튐", true, g_fixed},
        {L"\uE8B0", L"더블 클릭 방지", L"꺼져 있습니다. 한 번 눌렀는데 두 번 눌리면 켜세요.", L"막은 더블 클릭",
            g.click.on, clicks},
        {L"\uE7C2", L"포인터 떨림 보정", L"꺼져 있습니다. 포인터가 떨리거나 튀면 켜세요.", L"막은 포인터 떨림",
            p.still || p.spike, g_ptrFixed}};
    g_stats = {kX + kCW - 170, 320, kX + kCW - 30, 596};
    for (int i = 0; i < 3; ++i) {
        RF q = box(kX, 320 + i * 96.f, kCW, 84);
        int id = ID_GO0 + 1 + i;
        bool lit = on && row[i].on;
        float h = anim(1000 + id, g_hot == id);
        tile(id, q);
        glow({q.left + 1, q.top + 20, q.left + 4, q.bottom - 20}, 1.5f, lit ? P.tint : P.line);
        text(row[i].icon, {q.left + 16, q.top, q.left + 60, q.bottom}, 21, 400, lit ? P.tint : P.sub,
            CENTER | VMID | ICON);
        text(row[i].name, {q.left + 72, q.top + 18, q.right, q.bottom}, 15, 600, P.text);
        text(!on         ? L"보정을 꺼 두어 쉬고 있습니다."
             : row[i].on ? d[i]
                         : row[i].off,
            {q.left + 72, q.top + 44, q.right - 160, q.bottom}, 12.5f, 400, P.sub);
        text(num(row[i].v), {q.right - 170, q.top + 13, q.right - 44, q.top + 47}, 25, 600,
            lit && row[i].v ? P.tint : P.sub, RIGHT | VMID | NUM);
        text(row[i].unit, {q.right - 170, q.top + 49, q.right - 44, q.bottom}, 12, 400, P.sub, RIGHT);
        text(L"\uE76C", {q.right - 38, q.top, q.right - 12, q.bottom}, 12, 400, mix(P.sub, P.tint, h),
            CENTER | VMID | ICON);
    }
}

static const RF kLimitTip = {kX + kCW - 364, 70, kX + kCW, 176};

// '보정의 한계'에 커서를 올리거나 Tab 으로 고르면 뜨는 설명
static void limitTip() {
    if (g_hot != ID_LIMIT && !(g_focusVis && g_focus == ID_LIMIT)) return;
    const RF r = kLimitTip;
    for (float e : {10.f, 6.f, 3.f})
        fill({r.left - e, r.top - e + 4, r.right + e, r.bottom + e + 4}, 12 + e, 0, g_dark ? .22f : .06f);
    fill(r, 12, P.card);
    neon(r, 12, P.tint, .6f);
    text(L"튐이 심하면 조금 남을 수 있습니다", {r.left + 18, r.top + 13, r.right, r.bottom}, 14, 600, P.text);
    text(
        L"반대로 튄 신호가 많을수록 어느 쪽으로 굴렸는지 가려내기 어려워 스크롤이 덜 매끄러울 수 있습니다. 증상이 심하면 '직접 전환'을 쓰거나 휠을 청소해 보세요.",
        {r.left + 18, r.top + 39, r.right - 18, r.bottom}, 12.5f, 400, P.sub);
}

// 직접 전환을 골랐을 때: 방향 전환 키와 지금 방향
static void manualCards(RF r, RF low) {
    const bool key = !g_settings.trig;
    label(low, L"방향 전환 키", nullptr);
    choice(ID_TRIG, {r.right - 256, low.top + 14, r.right - 20, low.top + 48},
        g_catch ? L"키를 누르세요 (Esc: 취소)" : trigName().c_str());
    const wchar_t* bad = g_catch            ? g_catchBad
                         : key && !g_keyOk ? L"다른 프로그램이 이 키를 쓰고 있습니다. 다른 키를 골라 주세요."
                                           : nullptr;
    text(bad     ? bad
            : g_catch ? L"F1~F12 같은 키 하나나, Ctrl 또는 Alt를 함께 누른 키를 쓸 수 있습니다."
            : key     ? L"이 키는 방향을 바꾸는 데만 쓰이고 다른 프로그램에는 전달되지 않습니다."
                      : L"이 버튼의 원래 기능은 쉽니다. '버튼 역할 바꾸기'에서 다른 버튼에 맡길 수 있습니다.",
        {r.left + 20, r.top + 102, r.right - 20, r.bottom}, 12.5f, 400, bad ? P.bad : P.sub);
    r = box(kX, 244, kCW, 106);
    card(r);
    const bool up = g_lockDir > 0, on = g_enabled && g_hookOk;
    RF q = box(r.left + 20, r.top + 21, 64, 64);
    fill(q, 12, P.inset);
    neon(q, 12, P.tint, on ? 1.f : 0.f);
    arrow((q.left + q.right) / 2, (q.top + q.bottom) / 2, 26, up, on ? P.tint : P.sub, 3);
    text(say(L"지금 방향: %s", T(up ? L"위로" : L"아래로")).c_str(), {q.right + 20, r.top + 18, r.right - 20, r.bottom}, 16.5f,
        700, P.text);
    text(L"누를 때마다 방향이 바뀝니다. 누르기 전에는 휠을 반대로 굴려도 움직이지 않습니다.",
        {q.right + 20, r.top + 47, r.right - 20, r.bottom}, 12.5f, 400, P.sub);
}

static void limitTip();

static void pageWheel() {
    title(L"휠 튐 보정", L"굴리는 도중 반대로 튀는 신호를 바로잡습니다.");
    {
        RF b = box(kX + kCW - 116, 28, 116, 32);
        button(ID_LIMIT, b, L"");
        text(L"\uE946", {b.left + 8, b.top, b.left + 32, b.bottom}, 13, 400, P.tint, CENTER | VMID | ICON);
        text(L"보정의 한계", {b.left + 32, b.top, b.right - 8, b.bottom}, 13, 600, P.text, VMID);
    }
    const bool manual = g_settings.manual;
    RF r = box(kX, 98, kCW, 134), low = {r.left, r.top + 44, r.right, r.bottom};
    card(r);
    label(r, L"보정 방식", nullptr);
    const wchar_t* way[] = {L"자동", L"직접 전환"};
    segment(ID_MODE0, 2, way, {r.right - 256, r.top + 14, r.right - 20, r.top + 48}, manual);
    if (manual) {
        manualCards(r, low);
        graphCard(box(kX, 362, kCW, 234));
        limitTip();
        return;
    }
    label(low, L"보정 강도", nullptr);
    const wchar_t* n[] = {L"약", L"보통", L"강"};
    segment(ID_WEAK, 3, n, {r.right - 256, low.top + 14, r.right - 20, low.top + 48}, g_strength);
    const wchar_t* d[] = {L"방향이 가장 빨리 바뀝니다. 짧은 튐이 가끔 보일 수 있습니다.",
        L"권장. 튄 신호를 거르면서 방향 전환도 빨리 따라갑니다.",
        L"튐이 가장 적게 보입니다. 대신 방향이 가장 늦게 바뀝니다."};
    text(d[g_strength], {r.left + 20, r.top + 102, r.right - 20, r.bottom}, 12.5f, 400, P.sub);
    graphCard(box(kX, 244, kCW, 352));
    limitTip();
}

static void pageScroll() {
    title(L"스크롤 속도", L"한 칸에 움직이는 양과 빠르게 굴릴 때의 가속을 조절합니다.");
    wchar_t s[80];
    const ScrollRule& c = g_settings.scroll;
    button(ID_SCROLLRESET, box(kX + kCW - 104, 28, 104, 32), L"기본값으로");
    RF r = box(kX, 98, kCW, 106);
    card(r);
    int pct = (int)std::lround(c.sens * 100);
    swprintf_s(s, L"%d%%", pct);
    label(r, L"감도", s);
    slider(SL_SENS, r.left + 20, r.top + 58, kCW - 40, 25, 400, 5, pct);
    ends(r, r.top + 76, L"100%가 Windows 설정 그대로입니다.", L"");
    r = box(kX, 216, kCW, 106);
    card(r);
    double top = std::exp(c.accel / 5. * std::log(3.));
    if (c.accel)
        swprintf_s(s, T(L"%.1f배까지"), top);
    else
        lstrcpyW(s, L"그대로");
    label(r, L"빠르게 굴릴 때", s);
    slider(SL_ACCEL, r.left + 20, r.top + 58, kCW - 40, -5, 5, 1, c.accel);
    ends(r, r.top + 76, L"덜 움직임", L"더 움직임");
    r = box(kX, 334, kCW, 168);
    card(r);
    text(L"굴리는 속도에 따라 한 칸에 움직이는 양", {r.left + 20, r.top + 14, r.right, r.bottom}, 12.5f, 400, P.sub);
    RF g = {r.left + 62, r.top + 46, r.right - 24, r.bottom - 32};
    double hi = std::max(1.2, c.sens * std::max(1., top)) * 1.1;
    auto X = [&](double v) { return g.left + (float)((v - 2) / 58) * (g.right - g.left); };
    auto Y = [&](double m) { return g.bottom - (float)(m / hi) * (g.bottom - g.top); };
    for (double m : {0., 1.}) {
        g_target->DrawLine({g.left, Y(m)}, {g.right, Y(m)}, ink(P.line));
        text(m ? L"1칸" : L"0", {r.left + 16, Y(m) - 10, g.left - 8, Y(m) + 10}, 12, 400, P.sub, RIGHT | VMID);
    }
    for (int v : {10, 30, 50}) {
        swprintf_s(s, T(L"초당 %d칸"), v);
        text(s, {X(v) - 50, g.bottom + 6, X(v) + 50, g.bottom + 26}, 12, 400, P.sub, CENTER);
    }
    D2D1_POINT_2F c_[59];
    for (int i = 0; i <= 58; ++i) {
        double v = 2 + i,
               x = std::min(1., std::max(0., (std::log(125.) - std::log(1000 / v)) / (std::log(125.) - std::log(20.))));
        D2D1_POINT_2F q = {X(v), Y(c.sens * std::exp(c.accel / 5. * std::log(3.) * x))};
        c_[i] = q;
    }
    ID2D1PathGeometry* pg = nullptr;
    ID2D1GeometrySink* gs = nullptr;
    if (SUCCEEDED(g_d2d->CreatePathGeometry(&pg)) && SUCCEEDED(pg->Open(&gs))) {
        gs->BeginFigure(c_[0], D2D1_FIGURE_BEGIN_HOLLOW);
        gs->AddLines(c_ + 1, 58);
        gs->EndFigure(D2D1_FIGURE_END_OPEN);
        gs->Close();
        if (P.neon > 0)
            for (float e : {10.f, 6.f}) g_target->DrawGeometry(pg, ink(P.tint, .14f * P.neon), e);
        g_target->DrawGeometry(pg, ink(P.tint), 2.5f);
    }
    drop(gs);
    drop(pg);
    rowToggle(ID_WHOLE, box(kX, 514, kCW, 82), L"한 칸 단위로만 보내기",
        L"스크롤이 안 되는 오래된 프로그램이 있을 때만 켜세요.\n감도를 낮추면 몇 칸에 한 번씩 움직입니다.", c.whole);
}

static void pageClick() {
    title(L"더블 클릭 방지", L"한 번 눌렀는데 두 번 눌리는 고장을 막습니다. 일부러 한 더블 클릭은 거의 그대로 됩니다.");
    wchar_t s[240];
    const Settings& c = g_settings;
    bool on = c.click.on;
    rowToggle(ID_CLICK, box(kX, 98, kCW, 70), L"더블 클릭 방지",
        L"뗀 직후 다시 들어온 신호를 버립니다. 보통 클릭은 늦어지지 않습니다.", on);
    RF r = box(kX, 180, kCW, 122);
    card(r);
    swprintf_s(s, T(L"기준 시간  %.3f초"), c.click.ms / 1000);
    text(s, {r.left + 20, r.top + 15, r.right, r.bottom}, 15, 600, on ? P.text : P.sub);
    RF a = {r.right - 226, r.top + 8, r.right - 10, r.top + 44};
    text(L"내 클릭에 맞춰 자동으로", {a.left, a.top, r.right - 74, a.bottom}, 12.5f, 400, P.sub, RIGHT | VMID);
    knob(ID_CLICKAUTO, r.right - 20, r.top + 26, c.clickAuto, on);
    if (on) {
        hit(ID_CLICKAUTO, a);
        ring(ID_CLICKAUTO, a, 8);
    }
    slider(SL_CLICKMS, r.left + 20, r.top + 66, kCW - 40, ClickFilter::kMinMs, ClickFilter::kMaxMs, 1,
        (int)std::lround(c.click.ms), on && !c.clickAuto);
    // 0.001초씩
    if (on && !c.clickAuto) {
        button(ID_MSLESS, box(r.left + 164, r.top + 11, 30, 28), L"\u2212");
        button(ID_MSMORE, box(r.left + 200, r.top + 11, 30, 28), L"+");
    }
    unsigned k = std::min(g_sampleHead.load(), kSamples), chat = 0;
    for (unsigned i = 0; i < k; ++i) chat += (g_sample[i] & 0xFFFF) < ClickFilter::kBlink;
    if (!c.clickAuto)
        lstrcpyW(s, L"짧으면 고장으로 생긴 더블 클릭이 남고, 길면 일부러 한 빠른 더블 클릭까지 막힙니다.");
    else
        swprintf_s(
            s, T(L"최근 연속 클릭 %u번 중 고장 신호로 보이는 것은 %u번입니다. 직접 정하려면 자동을 끄세요."), k, chat);
    text(s, {r.left + 20, r.top + 88, r.right - 20, r.bottom}, 12.5f, 400, P.sub);
    rowToggle(ID_DRAG, box(kX, 314, kCW, 70), L"드래그 끊김 방지",
        L"끌어 옮기다 놓치는 현상을 막습니다. 오래 누르다 뗄 때만 기준 시간만큼 늦어집니다.", c.click.drag, on);
    const float rh = 30;
    r = box(kX, 396, kCW, 200);
    card(r);
    const wchar_t* h[] = {L"버튼", L"누름", L"걸러냄", L"드래그 끊김", L"마지막 간격"};
    const float hx[] = {20, 160, 260, 370, 490};
    for (int i = 0; i < 5; ++i) text(h[i], box(r.left + hx[i], r.top + 14, 110, 20), 12.5f, 400, P.sub);
    const wchar_t* nm[] = {L"왼쪽", L"오른쪽", L"휠 클릭", L"뒤로", L"앞으로"};
    for (int b = 0; b < BTN_COUNT; ++b) {
        float y = r.top + 40 + b * rh;
        unsigned f = g_clickFixed[b], q = g_clickBroken[b];
        g_target->FillRectangle({r.left + 20, y, r.right - 20, y + 1}, ink(P.line));
        auto cell = [&](int i, const wchar_t* t, bool bad, int w) {
            text(t, box(r.left + hx[i], y + 1, 110, rh - 1), 13.5f, w, bad ? P.bad : P.text, VMID | (i ? NUM : 0));
        };
        cell(0, nm[b], false, 600);
        cell(1, num(g_presses[b]), false, 400);
        cell(2, num(f), f > 0, 400);
        cell(3, num(q), q > 0, 400);
        int gap = g_lastGap[b];
        if (gap)
            swprintf_s(s, T(L"%.3f초"), gap / 1000.);
        else
            lstrcpyW(s, L"-");
        cell(4, s, false, 400);
    }
}

static void pagePointer() {
    title(L"포인터 떨림 보정", L"센서 고장으로 포인터가 떨리거나 갑자기 튀는 것을 바로잡습니다.");
    wchar_t s[240];
    const PointerRule& c = g_settings.ptr;
    RF r = box(kX, 98, kCW, 126);
    card(r);
    RF q = {r.left, r.top, r.right, r.top + 70};
    text(L"멈춘 포인터 떨림 보정", {r.left + 20, r.top + 14, r.right - 80, r.bottom}, 15, 600, P.text);
    swprintf_s(s, T(L"가만히 둔 포인터가 %d픽셀 이하로 움직이면 무시합니다. 센서 먼지를 먼저 닦아 보세요."), c.px);
    text(s, {r.left + 20, r.top + 38, r.right - 80, r.bottom}, 12.5f, 400, P.sub);
    knob(ID_STILL, r.right - 20, r.top + 35, c.still, true);
    hit(ID_STILL, q);
    ring(ID_STILL, q, 12);
    slider(SL_STILLPX, r.left + 20, r.top + 94, kCW - 40, 1, 10, 1, c.px, c.still);
    rowToggle(ID_SPIKE, box(kX, 236, kCW, 70), L"포인터 순간 튐 보정",
        L"혼자 멀리 튄 신호 하나를 버립니다. 게임에서는 끄는 편이 좋습니다.", c.spike);
}

static void pageButtons() {
    title(L"버튼 역할 바꾸기", L"고장 난 버튼을 끄거나, 잘 눌리는 버튼에 그 역할을 맡깁니다.");
    RF r = box(kX, 98, kCW, 214);
    card(r);
    label(r, L"버튼별 역할", nullptr);
    text(L"저절로 눌리는 버튼은 '사용 안 함'으로 두세요.", {r.left + 20, r.top + 38, r.right - 20, r.bottom}, 12.5f,
        400, P.sub);
    const wchar_t* nm[] = {L"휠 클릭", L"옆 버튼 (뒤로)", L"옆 버튼 (앞으로)"};
    for (int i = 0; i < 3; ++i) {
        float y = r.top + 70 + i * 44;
        int id = ID_MAP0 + BTN_M + i;
        text(nm[i], {r.left + 20, y, r.right - 220, y + 34}, 14, 400, P.text, VMID);
        const RF q = {r.right - 200, y, r.right - 20, y + 34};
        // 방향을 바꾸는 옆 버튼은 그 화면에서 정한다
        if (g_settings.manual && i && g_settings.trig == i)
            choice(ID_GO0 + 1, q, L"휠 방향 바꾸기");
        else
            choice(id, q, kRole[g_settings.map[BTN_M + i]]);
    }
}

static const float kRowH = 62, kRowStep = 71;

static void rowText(RF r, const wchar_t* head, const wchar_t* body) {
    card(r);
    text(head, {r.left + 20, r.top + 10, r.right - 150, r.bottom}, 15, 600, P.text);
    text(body, {r.left + 20, r.top + 33, r.right - 150, r.bottom}, 12.5f, 400, P.sub);
}

static void rowButton(int id, RF r, const wchar_t* head, const wchar_t* body, const wchar_t* b, int style = 0) {
    rowText(r, head, body);
    button(id, {r.right - 130, r.top + 14, r.right - 20, r.top + 48}, b, style);
}

static void pageSettings() {
    title(L"설정", L"언어, 화면 테마, 실행 방식을 정합니다.");
    int i = 0;
    auto row = [&] { return box(kX, 98 + kRowStep * i++, kCW, kRowH); };
    RF r = row();
    rowText(r, L"언어 (Language)", L"시스템은 Windows 언어를 따릅니다.");
    choice(ID_LANG, {r.right - 200, r.top + 14, r.right - 20, r.top + 48},
        g_langId ? kLangs[g_lang].name : say(L"시스템 (%s)", kLangs[g_lang].name).c_str());
    r = row();
    rowText(r, L"테마", L"시스템은 Windows 설정을 따릅니다.");
    const wchar_t* n[] = {L"시스템", L"라이트", L"다크"};
    segment(ID_THEME0, 3, n, {r.right - 286, r.top + 14, r.right - 20, r.top + 48}, g_theme);
    r = row();
    rowText(r, L"Windows 시작 시 자동 실행", L"로그인하면 창 없이 트레이에서 시작합니다.");
    knob(ID_AUTORUN, r.right - 20, r.top + kRowH / 2, g_autorun, true);
    hit(ID_AUTORUN, r);
    ring(ID_AUTORUN, r, 12);
    rowButton(ID_GUIDE, row(), L"사용 안내", L"무엇을 어떻게 고치는지 처음부터 설명합니다.", L"열기");
    rowButton(ID_LOG, row(), L"진단 기록", L"이상한 움직임이 있었을 때 최근 신호를 파일로 저장합니다.", L"저장");
    rowButton(ID_RESET, row(), L"보정 기록", L"지금까지 바로잡고 막은 횟수를 0으로 되돌립니다.", L"초기화");
    rowButton(ID_EXIT, row(), L"완전히 끝내기", L"보정이 멈춥니다. 다시 쓰려면 마우스닥터를 실행하세요.", L"끝내기", 2);
}

static void logo(RF m);

// 한 프레임: 아이콘·이름·버전·소개, 링크, 저작권
static void pageAbout() {
    title(L"정보", L"");
    const float H = 170, R = 56;
    RF r = box(kX, 78, kCW, H + R * 5 + 46);
    card(r);
    halo(r.left + 80, r.top + H / 2, 120, 80, P.tint, g_dark ? .20f : .12f);
    logo(box(r.left + 28, r.top + 33, 104, 104));
    const float x = r.left + 160, e = r.right - 24;
    text(kName, {x, r.top + 39, e, r.bottom}, 27, 700, P.text);
    text(say(L"버전 %s", kVersion).c_str(), {x, r.top + 49, e, r.bottom}, 13.5f, 600, P.sub, RIGHT);
    text(L"고장 난 마우스를 다시 편하게 쓰도록 휠 튐, 더블 클릭, 포인터 떨림을 바로잡아 줍니다.",
        {x, r.top + 84, e, r.top + H}, 13.5f, 400, P.sub);

    struct L {
        int id;
        const wchar_t *icon, *head, *body, *mark;
    };

    const L l[] = {{ID_SITE, L"\uE774", L"홈페이지", L"edenovagames.com", L"\uE8A7"},
        {ID_DISCORD, L"\uE8F2", L"Discord", L"커뮤니티 참여하기", L"\uE8A7"},
        {ID_MAIL, L"\uE715", L"이메일", L"edenovagames@gmail.com", nullptr},
        {ID_CHANGES, L"\uE81C", L"업데이트 내역", L"버전별로 달라진 점", L"\uE76C"},
        {ID_LICENSE, L"\uE8A5", L"오픈소스 라이선스", L"GPL 3.0 · Microsoft STL (Apache 2.0)", L"\uE76C"}};
    for (int i = 0; i < 5; ++i) {
        RF q = box(kX, r.top + H + i * R, kCW, R), in = {q.left + 8, q.top + 4, q.right - 8, q.bottom - 4};
        float h = anim(1000 + l[i].id, g_hot == l[i].id);
        g_target->FillRectangle({q.left + 20, q.top, q.right - 20, q.top + 1}, ink(P.line));
        if (h > 0) fill(in, 9, P.tint, h * .10f);
        text(l[i].icon, {q.left + 18, q.top, q.left + 58, q.bottom}, 18, 400, P.tint, CENTER | VMID | ICON);
        text(l[i].head, {q.left + 68, q.top, q.left + 200, q.bottom}, 14, 600, P.text, VMID);
        text(l[i].body, {q.left + 210, q.top, q.right - 110, q.bottom}, 13.5f, 400, P.sub, VMID);
        if (l[i].mark)
            text(l[i].mark, {q.right - 56, q.top, q.right - 20, q.bottom}, 14, 400, mix(P.sub, P.tint, h),
                CENTER | VMID | ICON);
        hit(l[i].id, in, true);
        ring(l[i].id, {in.left + 3, in.top + 3, in.right - 3, in.bottom - 3}, 7);
        if (!l[i].mark)
            button(ID_COPYMAIL, {q.right - 92, q.top + 12, q.right - 20, q.bottom - 12},
                g_copied > nowMs() ? L"복사됨" : L"복사");
    }
    g_target->FillRectangle({r.left + 20, r.bottom - 46, r.right - 20, r.bottom - 45}, ink(P.line));
    text(L"© 2026 Edenova Games", {r.left, r.bottom - 46, r.right, r.bottom}, 12, 400, P.sub, CENTER | VMID);
}
