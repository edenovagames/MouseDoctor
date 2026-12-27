// 휠 신호 그래프와 홈의 계기판
#pragma once
// ---------- 그래프 ----------
// 자주 바뀌는 부분과 그것이 놓인 카드. 비어 있으면 없음
static RF g_graph = {}, g_graphCard = {}, g_gauge = {}, g_gaugeCard = {}, g_stats = {};

// 가운데가 (x, y) 인 화살표
static void arrow(float x, float y, float size, bool up, UINT c, float w) {
    float h = size / 2, k = size * .36f, d = up ? -1.f : 1.f;
    D2D1_POINT_2F tip = {x, y + h * d}, line[3][2] = {{{x, y - h * d}, {x, tip.y - w * .3f * d}},
                                            {{x - k, tip.y - k * d}, tip}, {{x + k, tip.y - k * d}, tip}};
    static ID2D1StrokeStyle* round = nullptr;
    if (!round)
        g_d2d->CreateStrokeStyle(
            D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND), nullptr, 0,
            &round);
    for (int pass = P.neon > 0 && size > 30 ? 0 : 1; pass < 2; ++pass)
        for (auto& l : line)
            g_target->DrawLine(l[0], l[1], ink(c, pass ? 1.f : .13f * P.neon), pass ? w : w + 8, round);
}

// 왼쪽 방향 표시(위로·아래로)의 너비
static float axisW(RF r) { return r.bottom - r.top < 50 ? 74.f : 82.f; }

static void stripBack(RF r) {
    fill(r, 8, P.inset);
    float mid = (r.top + r.bottom) / 2, x = r.left + axisW(r);
    g_target->FillRectangle({x + 10, mid - .5f, r.right - 10, mid + .5f}, ink(P.line));
    g_target->FillRectangle({x - .5f, r.top + 8, x + .5f, r.bottom - 8}, ink(P.line));
}

// 방향 표시 하나. 그 방향으로 굴리는 동안 불이 켜진다
static void axis(RF r, bool up, float lit, UINT c) {
    float mid = (r.top + r.bottom) / 2, e = r.bottom - r.top < 50 ? 3.f : 6.f, w = axisW(r);
    RF q = up ? RF{r.left + 6, r.top + e, r.left + w - 6, mid - e / 2}
              : RF{r.left + 6, mid + e / 2, r.left + w - 6, r.bottom - e};
    float rad = std::min(7.f, (q.bottom - q.top) / 2), big = e > 3 ? 1.f : 0.f, tw = 48 + 5 * big,
          x = std::max(q.left + 4, (q.left + q.right - tw) / 2);
    if (lit > 0) {
        fill(q, rad, c, .16f * lit);
        neon(q, rad, c, lit);
    }
    UINT k = mix(P.sub, c, lit);
    arrow(x + 7 + big, (q.top + q.bottom) / 2, 9 + 2 * big, up, k, 1.5f);
    text(up ? L"위로" : L"아래로", {x + 17 + 2 * big, q.top, q.right + 6, q.bottom}, 11 + big, 600, k, VMID);
}

// 막대 색: 가운데는 옅고 굴린 방향의 끝으로 갈수록 진하다
struct Fade {
    ID2D1GradientStopCollection* g = nullptr;
    ID2D1LinearGradientBrush* b = nullptr;

    explicit Fade(UINT c) {
        D2D1_GRADIENT_STOP s[2] = {{0, D2D1::ColorF(c, .3f)}, {1, D2D1::ColorF(c, 1)}};
        if (SUCCEEDED(g_target->CreateGradientStopCollection(s, 2, &g)))
            g_target->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0, 0}, {0, 1}), g, &b);
    }

    ~Fade() {
        drop(b);
        drop(g);
    }
};

static void strip(RF r, bool raw, const std::vector<Ev>& ev, double now) {
    float mid = (r.top + r.bottom) / 2, top = (r.bottom - r.top) / 2 - 7, x0 = r.left + axisW(r), lit[2] = {};
    UINT litC[2] = {P.tint, P.tint};
    auto dir = [&](const Ev& e) { return raw ? e.in : e.out > 0 ? 1 : e.out < 0 ? -1 : 0; };
    auto bad = [&](const Ev& e) { return raw && (e.out * e.in < 0 || !e.out); };
    // 받은 신호는 튄 쪽도 함께, 보정한 쪽은 마지막 방향만
    for (size_t i = ev.size(); i-- > 0 && now - ev[i].t < 600;)
        if (int s = dir(ev[i])) {
            int k = s < 0;
            if (!lit[k]) {
                lit[k] = (float)std::min(1., (600 - (now - ev[i].t)) / 250);
                if (raw) litC[k] = bad(ev[i]) ? P.bad : P.text;
            }
            if (!raw) break;
        }
    axis(r, true, lit[0], litC[0]);
    axis(r, false, lit[1], litC[1]);
    Fade good(raw ? P.sub : P.good), wrong(P.bad);
    g_target->PushAxisAlignedClip({x0 + 1, r.top, r.right - 4, r.bottom}, D2D1_ANTIALIAS_MODE_ALIASED);
    auto old = g_target->GetAntialiasMode();
    g_target->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
    const float w = std::max(1.f, std::floor(4 * g_scale)) / g_scale;
    // 0: 번지는 빛, 1: 막대
    for (int pass = P.neon > 0 ? 0 : 1; pass < 2; ++pass)
        for (auto& e : ev) {
            int s = dir(e);
            if (!s) continue;
            float x = std::round((r.right - 14 - (float)((now - e.t) / 6000) * (r.right - x0 - 20)) * g_scale) /
                      g_scale,
                  h = std::max(5.f, top * (raw ? 1 : std::min(1.f, e.size)));
            // 오래된 막대는 왼쪽 끝에서 옅어진다
            if (x < x0) continue;
            RF b = s > 0 ? RF{x, mid - 2 - h, x + w, mid - 2} : RF{x, mid + 2, x + w, mid + 2 + h};
            bool no = bad(e);
            float a = std::min(1.f, (x - x0) / 48);
            if (!pass && raw && !no) continue;
            auto* f = (no ? wrong : good).b;
            if (!f) continue;
            f->SetStartPoint({0, s > 0 ? b.bottom : b.top});
            f->SetEndPoint({0, s > 0 ? b.top : b.bottom});
            f->SetOpacity(pass ? a : .13f * a * P.neon);
            if (pass)
                g_target->FillRectangle(b, f);
            else
                for (float g : {3.5f, 1.5f})
                    g_target->FillRectangle({b.left - g, b.top - g, b.right + g, b.bottom + g}, f);
        }
    g_target->SetAntialiasMode(old);
    g_target->PopAxisAlignedClip();
    if (raw && ev.empty()) {
        float c = (x0 + r.right) / 2;
        fill({c - 112, mid - 10, c + 112, mid + 10}, 0, P.inset);
        text(L"휠을 굴리면 방향이 여기에 나타납니다", {x0, mid - 12, r.right, mid + 12}, 12.5f, 400, P.sub,
            CENTER | VMID);
    }
}

// 바탕은 한 번만 그려 두고, 막대만 매번 그린다
static void graph() {
    double now = nowMs();
    auto ev = recent(now - 6300);
    RF r = g_graph;
    float gap = r.bottom - r.top < 150 ? 26.f : 32.f, h = (r.bottom - r.top - gap) / 2;
    RF a = {r.left, r.top, r.right, r.top + h}, b = {r.left, r.bottom - h, r.right, r.bottom};
    static RF made;
    if (!g_graphBg || memcmp(&made, &r, sizeof r)) {
        drop(g_graphBg);
        ID2D1BitmapRenderTarget* t = nullptr;
        if (SUCCEEDED(layer(r.right - r.left, r.bottom - r.top, &t))) {
            RF clip = g_clip;
            g_clip = r;
            g_target = t;
            t->BeginDraw();
            t->SetTransform(D2D1::Matrix3x2F::Translation(-r.left, -r.top));
            glass(g_graphCard, r, 0);
            stripBack(a);
            stripBack(b);
            text(L"보정한 스크롤", {r.left + 2, r.top + h + gap / 2 - 8, r.right, r.bottom}, 12.5f, 400, P.sub);
            if (SUCCEEDED(t->EndDraw())) {
                t->GetBitmap(&g_graphBg);
                made = r;
            }
            g_target = g_canvas;
            g_clip = clip;
            t->Release();
        }
    }
    if (g_graphBg) g_target->DrawBitmap(g_graphBg, r, 1, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
    strip(a, true, ev, now);
    strip(b, false, ev, now);
}

static void graphCard(RF r) {
    bool low = r.bottom - r.top < 200;
    card(r);
    text(L"마우스가 보낸 휠 신호", {r.left + 22, r.top + (low ? 11 : 14), r.right, r.bottom}, 12.5f, 400, P.sub);
    dot(r.right - 118, r.top + (low ? 21 : 24), 4, P.bad);
    text(L"반대로 튄 신호", {r.right - 108, r.top + (low ? 11 : 14), r.right - 16, r.bottom}, 12.5f, 400, P.sub);
    g_graphCard = r;
    auto snap = [](float v) { return std::round(v * g_scale) / g_scale; };
    g_graph = {snap(r.left + 20), snap(r.top + (low ? 34 : 38)), snap(r.right - 20), snap(r.bottom - (low ? 12 : 18))};
    graph();
}

// 계기판: 지금 휠을 굴리는 속도. 창을 열 때 자동차 시동처럼 한 번 훑는다
static float g_speed = 0;
static double g_sweep = -1e9;
static const double kSweepMs = 1000;
static const int kMaxSpeed = 40;

static bool sweeping() { return nowMs() - g_sweep < kSweepMs + 60; }

// 바뀌었으면 true
static bool stepSpeed() {
    double now = nowMs();
    int n = 0;
    for (auto& e : recent(now - 600)) n += e.in != 0;
    float to = n / .6f, was = g_speed;
    g_speed += (to - g_speed) * .35f;
    if (std::fabs(to - g_speed) < .4f) g_speed = to;
    return std::lround(g_speed) != std::lround(was) || (int)(g_speed * 60 / kMaxSpeed) != (int)(was * 60 / kMaxSpeed);
}

static void gauge() {
    RF r = g_gauge;
    float x = (r.left + r.right) / 2, y = (r.top + r.bottom) / 2 + 6,
          R = std::min(r.right - r.left, r.bottom - r.top) / 2 - 8;
    bool on = g_enabled && g_hookOk;
    glass(g_gaugeCard, r, 0);
    if (on) halo(x, y, R * 1.02f, R * 1.02f, P.accent, .16f * P.neon);
    g_target->DrawEllipse({{x, y}, R + 3, R + 3}, ink(P.line), 1);
    double s = (nowMs() - g_sweep) / kSweepMs;
    float f = std::max(
        std::min(1.f, g_speed / kMaxSpeed), s >= 0 && s < 1 ? (float)std::pow(std::sin(s * 3.14159265), 1.5) : 0.f);
    const int n = 60;
    wchar_t t[16];
    for (int i = 0; i <= n; ++i) {
        float a = (135 + 270.f * i / n) * 3.14159265f / 180, c = std::cos(a), q = std::sin(a);
        bool lit = on && i <= f * n + .01f && f > 0, big = i % 15 == 0;
        float in = R - (big ? 15 : 10);
        D2D1_POINT_2F A = {x + c * in, y + q * in}, B = {x + c * (R - 2), y + q * (R - 2)};
        if (lit && P.neon > 0) g_target->DrawLine(A, B, ink(P.accent, .22f * P.neon), 7);
        g_target->DrawLine(A, B, ink(lit ? P.tint : big ? P.sub : mix(P.line, P.sub, .25f)), lit || big ? 2.2f : 1.5f);
        if (big) {
            swprintf_s(t, L"%d", kMaxSpeed * i / n);
            float z = std::min(17.f, std::max(10.5f, R * .13f)), m = R - 15 - z * 1.15f;
            text(t, box(x + c * m - 30, y + q * m - 15, 60, 30), z, 400, P.sub, CENTER | VMID | NUM);
        }
    }
    swprintf_s(t, L"%d", (int)std::lround(g_speed));
    text(t, box(x - R, y - R * .46f, 2 * R, R * .66f), R * .56f, 600, on ? P.text : P.sub, CENTER | VMID | NUM);
    text(L"칸/초", box(x - R, y + R * .2f, 2 * R, 20), 12, 400, P.sub, CENTER);
    text(L"휠 속도", box(x - R, y + R * .7f, 2 * R, 20), 12.5f, 600, on ? P.tint : P.sub, CENTER);
}
