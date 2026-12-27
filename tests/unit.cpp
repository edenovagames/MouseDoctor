// 클릭·스크롤·포인터 로직 검사와 무작위 시뮬레이션
#include "../src/core/mouse.h"
#include "../src/core/diagnose.h"
#include <algorithm>
#include <cstdio>
#include <random>
#include <string>
static int bad = 0;

static void ok(bool c, const char* n) {
    printf("%s %s\n", c ? "PASS" : "FAIL", n);
    bad += !c;
}

struct E {
    double t;
    bool down;
};

// 프로그램이 받게 되는 신호. D/U 와 시각
static std::vector<E> run(ClickFilter& f, const std::vector<E>& in) {
    std::vector<E> o;
    auto flush = [&](double t) {
        while (f.deadline() > 0 && f.deadline() <= t) {
            double d = f.deadline();
            f.due(d);
            o.push_back({d, false});
        }
    };
    for (auto& e : in) {
        flush(e.t);
        if (e.down) {
            int r = f.onDown(0, e.t);
            if (r == ClickFilter::UpThenDown) o.push_back({e.t, false});
            if (r) o.push_back({e.t, true});
        } else if (f.onUp(0, e.t))
            o.push_back(e);
    }
    flush(1e18);
    return o;
}

static std::string s(const std::vector<E>& v) {
    std::string r;
    for (auto& e : v) r += e.down ? 'D' : 'U';
    return r;
}

int main() {
    auto t = [](ClickRule r, std::vector<E> in) {
        ClickFilter f;
        f.rule = r;
        return run(f, in);
    };
    ClickRule n, dr;
    dr.drag = true;
    auto one = t(n, {{0, true}, {90, false}});
    ok(s(one) == "DU" && one[1].t == 90, "정상 클릭은 늦추지 않음");
    ok(s(t(n, {{0, true}, {90, false}, {110, true}, {118, false}})) == "DU", "뗄 때 떨림 -> 한 번");
    ok(s(t(n, {{0, true}, {90, false}, {95, true}, {97, false}, {104, true}, {106, false}})) == "DU",
        "여러 번 떨림 -> 한 번");
    auto p = t(n, {{0, true}, {6, false}, {14, true}, {700, false}});
    ok(s(p) == "DU" && p[1].t == 700, "누를 때 떨림 -> 끝까지 누른 것으로");
    ok(s(t(n, {{0, true}, {80, false}, {180, true}, {260, false}})) == "DUDU", "일부러 한 더블클릭은 유지");
    ok(s(t(n, {{0, true}, {1500, false}, {1510, true}, {3000, false}})) == "DUDU", "드래그 보호 꺼짐: 다시 이어 잡음");
    auto g = t(dr, {{0, true}, {1500, false}, {1510, true}, {3000, false}});
    ok(s(g) == "DU" && g[1].t == 3050, "드래그 보호 켜짐: 끊기지 않음");
    auto q = t(dr, {{0, true}, {90, false}});
    ok(q[1].t == 90, "드래그 보호를 켜도 짧은 클릭은 늦추지 않음");
    ClickRule off;
    off.on = false;
    ok(s(t(off, {{0, true}, {90, false}, {95, true}, {97, false}})) == "DUDU", "끄면 그대로");
    {
        ClickFilter f;
        f.onDown(0, 0);
        f.onUp(0, 90);
        f.onDown(0, 100);
        f.rule.on = false;
        ok(!f.onUp(0, 110), "막은 누름의 뗌은 끈 뒤에도 막음");
    }

    // 무작위: 떨림 간격 2~75ms, 사람의 더블클릭 간격 중앙 130ms 로 가정. 신호 짝이 항상 맞는지도 본다
    std::mt19937 r(1);
    std::uniform_real_distribution<double> u;
    std::normal_distribution<double> z;
    // 아주 짧은 기준 시간 (하한 ~ 0.010초)
    {
        auto second = [](double ms, double gap) {
            ClickFilter f;
            f.rule.ms = ms;
            f.onDown(0, 0);
            f.onUp(0, 90);
            return f.onDown(0, 90 + gap) != ClickFilter::Block;
        };
        bool good = true;
        for (int ms = ClickFilter::kMinMs; ms <= 10; ++ms)
            for (double gap = .5; gap < 15; gap += 1) good = good && second(ms, gap) == (gap >= ms);
        ok(good, "하한~0.010초: 기준보다 짧은 간격만 막음");
        ok(!second(ClickFilter::kMaxMs, 7.893) && !second(8, 7.893) && second(ClickFilter::kMinMs, 7.893),
            "실측 최저 간격 7.893ms: 기준 8ms 면 막고 하한에서는 통과");
    }
    {
        ClickFilter f;
        f.onDown(0, 0);
        f.onUp(0, 90);
        f.onDown(0, 110);
        f.onUp(0, 118);
        ok(f.fresh && f.sample.gap == 20 && f.sample.len == 8, "고장 신호의 간격과 길이를 잼");
    }
    for (double top : {30., 75.})
        for (int fit = 0; fit < 2; ++fit) {
            ClickFilter f;
            std::vector<ClickSample> gaps;
            double now = 0;
            int N = 200000, extra = 0, lost = 0, dbl = 0, chat = 0;
            bool pair = true;
            for (int i = 0; i < N; ++i) {
                now += 2000;
                std::vector<E> in;
                bool two = u(r) < .3;
                double a = now, len = std::max(35., 90 + 25 * z(r));
                in.push_back({a, true});
                in.push_back({a + len, false});
                int want = 1;
                dbl += two;
                double e = a + len;
                if (u(r) < .2) {
                    ++chat;
                    double g1 = 2 + (top - 2) * u(r) * u(r), l = 1 + 10 * u(r);
                    in.push_back({e + g1, true});
                    in.push_back({e + g1 + l, false});
                    e += g1 + l;
                }
                if (two) {
                    double g2 = std::max(e + 5, a + len + 130 * std::exp(.35 * z(r)));
                    in.push_back({g2, true});
                    in.push_back({g2 + 80, false});
                    want = 2;
                }
                for (size_t k = 2; k < in.size(); k += 2)
                    gaps.push_back({(int)(in[k].t - in[k - 1].t), (int)(in[k + 1].t - in[k].t)});
                if (gaps.size() > 200) gaps.erase(gaps.begin(), gaps.end() - 200);
                if (fit && i % 50 == 0) f.rule.ms = autoClickMs(gaps);
                auto o = run(f, in);
                int d = 0;
                for (size_t k = 0; k < o.size(); ++k) {
                    d += o[k].down;
                    pair &= o[k].down == (k % 2 == 0);
                }
                pair &= o.size() % 2 == 0;
                extra += d > want;
                lost += d < want;
            }
            printf(
                "  떨림 최대 %.0fms, %s: 떨림 %d번 중 샌 것 %.2f%%, 더블클릭 %d번 중 잃은 것 %.2f%%, 마지막 기준 %.0fms\n",
                top, fit ? "자동" : "50ms 고정", chat, 100. * extra / chat, dbl, 100. * lost / dbl, f.rule.ms);
            ok(pair, "누름/뗌 짝이 항상 맞음");
        }

    ScrollGain w;
    ok(w.idle(), "감도 100%, 가속 0 이면 손대지 않음");
    w.rule.sens = .5;
    int sum = 0;
    double tm = 0;
    for (int i = 0; i < 100; ++i) sum += w.delta(tm += 37, 1, 1);
    ok(std::abs(sum - 6000) <= 1, "감도 50%: 100칸 -> 50칸");
    w = {};
    w.rule.sens = 1.37;
    w.rule.whole = true;
    sum = 0;
    bool whole = true;
    for (int i = 0; i < 100; ++i) {
        int d = w.delta(tm += 37, -1, 1);
        whole &= d % 120 == 0;
        sum += d;
    }
    ok(whole && std::abs(sum + 16440) <= 120, "120 단위로만 보내도 합계가 맞음");
    for (int acc : {5, -5}) {
        w = {};
        w.rule.accel = acc;
        double slow = 0, prev = 0, jump = 1;
        for (int i = 0; i < 10; ++i) slow = w.delta(tm += 300, 1, 1);
        prev = slow;
        double d = 0;
        for (int i = 0; i < 25; ++i) {
            d = w.delta(tm += 15, 1, 1);
            jump = std::max(jump, std::max(d / prev, prev / d));
            prev = d;
        }
        printf("  가속 %+d: 느릴 때 %.0f, 빠를 때 %.0f, 한 칸 사이 최대 변화 %.2f배\n", acc, slow, d, jump);
        ok(slow == 120 && (acc > 0 ? d > 350 : d < 42) && jump < 1.8, "가속은 서서히 바뀜");
    }

    PointerFilter m;
    m.rule.still = true;
    double x = 0;
    int moved = 0;
    for (int i = 0; i < 2000; ++i) moved += m.onMove(x += 1000 + 20 * u(r), i % 2 ? 1 : -1, 0);
    ok(moved <= 1, "멈춘 포인터의 떨림을 잡음");
    x += 1000;
    int first = -1;
    for (int i = 0; i < 50; ++i)
        if (m.onMove(x += 1, 1, 0)) {
            if (first < 0) first = i;
        } else if (first >= 0)
            first = 999;
    ok(first == 3, "움직이기 시작하면 바로 따라감(3px 뒤)");
    m = {};
    m.rule.spike = true;
    int blocked = 0;
    for (int i = 0; i < 100; ++i) blocked += !m.onMove(x += 8, i == 50 ? 900 : 5, 0);
    ok(blocked == 1, "혼자 튄 신호만 막음");
    m = {};
    m.rule.spike = true;
    blocked = 0;
    for (int i = 0; i < 40; ++i) blocked += !m.onMove(x += 8, i < 20 ? 5 : 260, 0);
    ok(blocked == 1 && m.spikes == 0, "진짜 빠른 이동은 첫 신호만 늦음");
    // ---------- 휠 튐 보정 v7 ----------
    {
        auto out = [](const FilterAction& a, int s) { return (a.pass ? s : a.inject) * a.share; };
        auto play = [&](WheelFilter& f, std::vector<std::pair<double, int>> v) {
            static double t = 1e6;
            t += 5000;
            std::vector<double> o;
            for (auto& k : v) {
                t += k.first;
                if (f.deadline() > 0 && f.deadline() <= t) {
                    int q = f.onTimeout();
                    if (q) o.push_back(q);
                }
                o.push_back(out(f.onTick(t, k.second), k.second));
            }
            return o;
        };
        WheelFilter f;
        auto o = play(f, {{900, -1}, {40, -1}, {40, -1}, {40, -1}, {250, 1}, {40, -1}, {40, -1}, {40, -1}, {40, -1},
                             {40, -1}, {40, -1}});
        double sum = 0;
        bool back = false;
        for (double x : o) {
            sum += x;
            back |= x > 0;
        }
        ok(!back && o[4] == 0 && std::abs(sum + 11) < .3 && *std::min_element(o.begin(), o.end()) >= -1.2501,
            "v7: 한 칸 튐은 무시하고 가던 쪽으로 이어 가며, 모자란 만큼은 나눠서 돌려줌");
        f.reset();
        std::vector<std::pair<double, int>> v = {{900, -1}, {40, -1}, {40, -1}, {40, -1}};
        for (int i = 0; i < 12; ++i) v.push_back({i ? 40. : 250., 1});
        o = play(f, v);
        sum = 0;
        for (size_t i = 4; i < o.size(); ++i) sum += o[i];
        ok(o[4] == 0 && o[5] == 1 && o[6] == 1.25 && std::abs(sum - 12) < .3 &&
                *std::max_element(o.begin(), o.end()) <= 1.2501,
            "v7: 전환은 첫 칸에서 밀리지 않고 둘째 칸부터 한 칸씩 따라가며, 끝까지 굴리면 간 거리가 같음");
        // 멀쩡한 마우스로 배우면 첫 칸부터 그대로 따라가고, 심하게 튀는 마우스로 배우면 조심한다
        std::mt19937 g(5);
        std::uniform_real_distribution<double> q;
        WheelLearner good, worn;
        for (int b = 0; b < 30; ++b)
            for (int w = 0; w < 2; ++w) {
                std::vector<RawTick> h;
                int d = 1;
                while (h.size() < 500) {
                    int n = 4 + g() % 12;
                    for (int i = 0; i < n; ++i) {
                        h.push_back({(float)(i ? 20 + 40 * q(g) : 150 + 300 * q(g)), d});
                        if (w && i > 1 && q(g) < .2) h.push_back({(float)(150 + 200 * q(g)), -d});
                    }
                    if (q(g) < .5) d = -d;
                }
                (w ? worn : good).learn(h);
            }
        double one[] = {1};
        TurnRule rg = good.rule(1), rw = worn.rule(1);
        double pg = TurnRule::chance(rg.one, one, 1), pw = TurnRule::chance(rw.one, one, 1);
        printf("  첫 반대 칸의 전환 확률: 멀쩡한 마우스 %.2f, 튀는 마우스 %.2f\n", pg, pw);
        f.rule = rg;
        ok(f.first(pg) < -.8, "v7: 멀쩡한 마우스로 배우면 첫 칸부터 따라감");
        f.rule = rw;
        ok(f.first(pw) == 0, "v7: 튀는 마우스로 배우면 첫 칸에서 거꾸로 가지 않음");
        // 아무 신호나 넣어도 값이 정상 범위이고, 한 칸에 나가는 양이 1.25칸을 넘지 않는다
        // 신호가 온 쪽의 반대로는 어떤 때도 밀지 않는다
        bool fine = true, push = false;
        for (int c = 0; c < 11; ++c)
            for (int st = 0; st < 3; ++st) {
                WheelFilter z;
                z.rule = (st ? worn : good).rule(st);
                double t = 0;
                for (int i = 0; i < 20000; ++i) {
                    t += q(g) < .1 ? 900 * q(g) + 100 : q(g) < .1 ? 3 * q(g) : 120 * q(g);
                    if (z.deadline() > 0 && z.deadline() <= t) z.onTimeout();
                    int s = q(g) < .5 ? 1 : -1;
                    double x = out(z.onTick(t, s), s) * s;
                    push |= x < 0;
                    x = std::abs(x);
                    fine &= std::isfinite(x) && x <= 1.2501 && (x == 0 || x >= .05);
                }
            }
        ok(fine, "v7: 어떤 신호에도 한 칸에 1.25칸을 넘지 않음");
        ok(!push, "v7: 어떤 신호에도 가던 쪽으로 밀지 않음");
    }
    // v5 의 학습 결과를 이어받는다
    {
        struct Old {
            unsigned magic = 0x354D4657, size = 9656;
            unsigned long long ticks = 31388;
            int batches = 42, noise = 432, real = 641;
            float starts = 380, bad[4] = {1, 1, 0, 0};
            int n = 600, next = 139;

            struct {
                float before, pace, gap;
                int real;
            } s[600];
        } o;

        static_assert(sizeof(Old) == 9656, "v5");
        for (int i = 0; i < 600; ++i) o.s[i] = {200, 40, (float)(i == 138 ? 77 : 30), i % 9 != 0};
        WheelModel m;
        ok(m.load(&o, sizeof o) && m.valid() && m.ticks == 31388 && m.n == 400 && m.at(399).c.gap == 77 &&
                std::abs(m.prior - .39f) < .02f,
            "v5 의 학습 결과를 이어받음");
        WheelModel k;
        ok(k.load(&m, sizeof m) && k.ticks == 31388 && !k.load(&m, 100) && k.ticks == 31388,
            "저장한 모델을 다시 읽음, 깨진 파일은 무시");
    }
    // ---------- 진단 ----------
    {
        WheelLearner L;
        auto roll = [](int want, std::vector<int> bad, double gap = 45) {
            WheelTest w(want);
            double x = 1000;
            w.add(x += gap, want);
            for (int i = 1; i < WheelTest::kTicks; ++i)
                w.add(x += gap, std::count(bad.begin(), bad.end(), i) ? -want : want);
            return w;
        };
        WheelTest a[2] = {roll(-1, {10, 30, 60, 90, 120}), roll(1, {7, 25, 50, 80, 110, 140})};
        auto v = wheelAdvice(a, 2, L);
        ok(v.ticks == 300 && v.bad == 11 && v.strength == 1, "진단: 300칸에 11번 튀면 보통");
        WheelTest b[2] = {roll(-1, {}), roll(1, {})};
        v = wheelAdvice(b, 2, L);
        ok(v.bad == 0 && v.strength == 1, "진단: 튀지 않으면 0번");
        std::vector<int> runs;
        for (int i = 6; i < 148; i += 7)
            for (int k = 0; k < 3; ++k) runs.push_back(i + k);
        WheelTest c[2] = {roll(-1, runs, 30), roll(1, runs, 30)};
        v = wheelAdvice(c, 2, L);
        printf("  세 칸씩 튀는 휠: 보통이면 %.1f칸, 강이면 %.1f칸이 샘 -> 강도 %d\n",
            c[0].leaks(L.rule(1)) + c[1].leaks(L.rule(1)), c[0].leaks(L.rule(2)) + c[1].leaks(L.rule(2)), v.strength);
        ok(v.strength == 2, "진단: 세 칸씩 튀면 강");
        WheelTest d(-1);
        bool same = true;
        for (int i = 0; i < 12; ++i) same = d.add(i * 50, 1) && same;
        ok(!same && d.v.empty(), "진단: 시킨 방향과 반대로 굴리면 다시 셈");
        for (int i = 12; i < 17; ++i) d.add(i * 50, 1);
        for (int i = 0; i < WheelTest::kTicks; ++i) d.add(2000 + i * 50, -1);
        ok(d.done() && !d.bad(), "진단: 방향을 고쳐 굴리기까지의 칸은 튐이 아님");
        WheelTest e(-1);
        same = true;
        for (int i = 0; i < 151; ++i) same = e.add(i * 50, i < 2 || i % 2 ? -1 : 1) && same;
        ok(same && e.done() && e.bad() == 74, "진단: 절반이 튀는 휠도 끝까지 셈");
    }
    {
        auto tap = [](ClickTest& c, double& x, double wait, double len) {
            c.add(x += wait, true);
            c.add(x += len, false);
        };
        ClickTest c;
        double x = 0;
        for (int i = 0; i < 20; ++i) {
            tap(c, x, 700, 90);
            if (i == 4) tap(c, x, 12, 6);
            if (i == 9) tap(c, x, 30, 8);
        }
        int ms = clickAdvice(c.worst());
        ok(c.clicks() == 20 && c.bad() == 2 && c.worst() == 30 && ms == 50, "진단: 두 번 눌림 2번, 기준 0.050초");
        {
            ClickTest b[2];
            double y = 0;
            for (int i = 0; i < 59; ++i) tap(b[0], y, 700, 90);
            bool early = clicksDone(b, 2, y + 400);
            tap(b[0], y, 700, 90);
            ok(!early && !clicksDone(b, 2, y + 200) && clicksDone(b, 2, y + 400),
                "진단: 고장이 없으면 60번을 다 눌러야 끝남");
            ClickTest d[2];
            y = 0;
            tap(d[0], y, 700, 90);
            tap(d[0], y, 12, 6);
            bool one = clicksDone(d, 2, y + 400);
            tap(d[1], y, 700, 90);
            tap(d[1], y, 20, 8);
            ok(!one && !clicksDone(d, 2, y + 200) && clicksDone(d, 2, y + 400),
                "진단: 두 번 눌림이 2번 나오면 바로 끝남 (버튼이 달라도)");
            d[0].add(y + 700, true);
            ok(!clicksDone(d, 2, y + 1200), "진단: 누르고 있는 동안에는 끝내지 않음");
        }
        ClickTest q;
        x = 0;
        for (int i = 0; i < 20; ++i) tap(q, x, 100, 80);
        ok(q.bad() == 0 && q.hurried(), "진단: 빠르게 연달아 누른 것은 고장으로 세지 않음");
        ClickTest fa;
        x = 0;
        tap(fa, x, 700, 90);
        tap(fa, x, 120, 60);
        tap(fa, x, 700, 90);
        ok(fa.bad() == 1 && fa.clicks() == 2 && clickAdvice(120) == 90,
            "진단: 혼자 겹친 누름은 고장, 기준은 0.090초까지만");
        ClickTest pr;
        pr.add(100, true);
        pr.add(105, false);
        pr.add(113, true);
        pr.add(400, false);
        ok(pr.clicks() == 1 && pr.bad() == 1, "진단: 누를 때의 떨림도 셈");
        ClickRule r;
        r.ms = ms;
        ok(s(t(r, {{0, true}, {90, false}, {120, true}, {128, false}})) == "DU", "진단이 고른 기준으로 잰 고장이 막힘");
    }
    {
        DragTest d;
        d.add(0, true);
        d.add(3000, false);
        d.add(3020, true);
        d.step(6000);
        ok(!d.done() && d.bad == 1 && d.worst == 20, "진단: 드래그 끊김을 셈");
        d.add(6100, false);
        d.add(8000, true);
        ok(d.bad == 1, "진단: 손을 뗀 것은 끊김이 아님");
        d.step(11000);
        ok(d.done(), "진단: 누른 시간만 더해 8초");
    }
    {
        StillTest q(1000);
        q.add(900, 50, 0);
        ok(!q.found(), "진단: 손을 떼기 전의 움직임은 세지 않음");
        for (int i = 0; i < 40; ++i) q.add(1000 + i * 90, i % 2 ? 2 : -2, 0);
        ok(q.found() && !q.pushed() && q.advice() == 3, "진단: 2픽셀 떨림에는 3픽셀");
        PointerFilter f;
        f.rule.still = true;
        f.rule.px = q.advice();
        int m2 = 0;
        for (int i = 0; i < 40; ++i) m2 += f.onMove(5000 + i * 90, i % 2 ? 2 : -2, 0);
        ok(!m2, "진단이 고른 값으로 그 떨림이 막힘");
        StillTest h(0);
        for (int i = 0; i < 20; ++i) h.add(i * 10, 5, 1);
        ok(h.pushed(), "진단: 손으로 움직이면 알아챔");
        SpikeTest p;
        for (int i = 0; i < 800; ++i) p.add(i * 8, i == 300 || i == 500 ? 700 : 3, 1);
        ok(p.done() && p.bad() == 2, "진단: 순간 튐 2번");
    }
    // 가상의 사람: 한 번에 몇 칸씩 굴리고, 화면을 0.2초 늦게 보고 멈춘다. 느리면 여러 번 굴려야 하고 빠르면 지나친다
    {
        auto person = [](double start, double lines, double flick, double noise, unsigned seed, int* legs) {
            std::mt19937 g(seed);
            std::normal_distribution<double> z;
            ScrollRule r;
            r.sens = start;
            SpeedTest q(r, lines);
            double t = 1000;
            int guard = 0;
            while (!q.over && ++guard < 5000) {
                double away = q.target - q.pos;
                if (std::abs(away) <= SpeedTest::kBand) {
                    t += 100;
                    q.step(t);
                    continue;
                }
                int dir = away > 0 ? -1 : 1;
                double one = q.sens() * lines, rate = 28 * std::exp(noise * z(g));
                if (std::abs(away) < 8) rate *= 3;
                int n = std::max(1,
                    (int)std::min(flick,
                        std::round((std::abs(away) + (std::abs(away) > 8 ? one * 1.5 * z(g) + one * .8 : 0)) / one)));
                for (int i = 0; i < n; ++i) {
                    t += rate;
                    q.step(t);
                    q.add(t, dir, 1);
                }
                t += 230 * std::exp(noise * z(g));
                q.step(t);
            }
            *legs = q.hits;
            return q;
        };
        double lo = 9, hi = 0;
        int most = 0;
        bool ended = true;
        for (unsigned k = 0; k < 200; ++k) {
            int legs;
            auto q = person(1, 1, 6, .2, k, &legs);
            double a = q.advice();
            ended &= q.over;
            lo = std::min(lo, a);
            hi = std::max(hi, a);
            most = std::max(most, legs);
        }
        int legs;
        double slow = person(1, 1 / 3., 6, 0, 1, &legs).advice(), high = person(3.2, 1, 6, 0, 1, &legs).advice(),
               four = person(4, 1, 6, 0, 1, &legs).advice();
        printf("  속도 진단: 100%%에서 시작한 200명 -> %.0f~%.0f%%, 많아야 %d번 맞춤. Windows 1줄이면 %.0f%%\n",
            lo * 100, hi * 100, most, slow * 100);
        ok(ended && lo >= 1 && hi <= 3.2 && most <= 16, "진단: 스크롤 속도는 잰 범위 안에서 정해지고 끝이 있음");
        ok(slow > 2 && high == 3.2 && four == 3.2, "진단: Windows 설정이 느리면 그만큼 더 올림");
        SpeedTest q;
        q.got = {{1, 9000}, {1.5, 7000}, {2.25, 6000}, {3.2, 7000}};
        ok(q.advice() > 1.9 && q.advice() < 2.8, "진단: 가장 빨리 맞춘 속도 근처를 고름");
        q.got = {{1, 5000}, {1.5, 6000}};
        ok(q.advice() == 1, "진단: 빨라지지 않으면 그대로");
        q.got = {};
        ok(q.advice() == 1, "진단: 재지 못하면 그대로");
    }
    puts(bad ? "SOME FAILED" : "ALL PASS");
    return bad;
}
