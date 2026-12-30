// 클릭·스크롤·포인터 로직 검사와 무작위 시뮬레이션
#include "../src/core/mouse.h"
#include "../src/core/diagnose.h"
#include "../src/core/wheels.h"
#include "measure.h"
#include <algorithm>
#include <cstdio>
#include <limits>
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
    // ---------- 휠 튐 보정 ----------
    {
        // 간격과 방향을 차례로 넣고 통과한 칸을 +, -, 버린 칸을 . 로 적는다
        auto play = [](int strength, std::vector<std::pair<double, int>> v, WheelFilter* keep = nullptr) {
            WheelFilter f;
            f.rule = TurnRule::of(strength);
            double t = 1e6;
            std::string o;
            for (auto& k : v) o += !f.onTick(t += k.first, k.second) ? '.' : k.second > 0 ? '+' : '-';
            if (keep) *keep = f;
            return o;
        };
        WheelFilter f;
        ok(play(1, {{900, -1}, {40, -1}, {40, -1}, {120, 1}, {60, -1}, {40, -1}}, &f) == "---.--" && f.suppressed == 1,
            "휠: 한 칸 튐은 버리고 가던 쪽으로 이어 감");
        ok(play(1, {{900, -1}, {40, -1}, {250, 1}, {60, 1}, {40, 1}, {40, 1}}, &f) == "--.+++" && !f.suppressed,
            "휠: 진짜 전환은 둘째 칸부터 따라가고, 버린 첫 칸을 튐으로 세지 않음");
        ok(play(2, {{900, -1}, {40, -1}, {250, 1}, {60, 1}, {40, 1}, {40, 1}}) == "--..++", "휠: '강'은 셋째 칸부터");
        ok(play(1, {{900, -1}, {60, 1}, {20, 1}, {15, 1}, {4, 1}, {900, 1}}) == "-.++++" &&
                play(1, {{900, -1}, {110, 1}, {20, 1}, {20, 1}}) == "-.++",
            "휠: 빠르게 되돌려도 둘째 칸부터 따라감");
        ok(play(1, {{900, -1}, {40, -1}, {275, 1}, {3, 1}, {434, -1}, {40, -1}}, &f) == "--..--" && f.suppressed == 2,
            "휠: 거의 동시에 온 두 칸은 한 번의 튐으로 봄");
        ok(play(1, {{900, -1}, {40, -1}, {2, 1}, {2, -1}, {2, 1}, {2, -1}, {40, -1}}, &f) == "--....-" && f.suppressed == 4,
            "휠: 접점 떨림은 되돌아온 칸까지 버려 이동량이 맞음");
        ok(play(1, {{900, -1}, {2, 1}, {2, 1}, {2, 1}, {2, 1}, {2, 1}, {2, -1}}, &f) == "-.....-" && f.suppressed == 5,
            "휠: 0.05초 안의 반전은 몇 번이 이어져도 버림");
        ok(play(0, {{900, -1}, {310, 1}}) == "-+" && play(1, {{900, -1}, {310, 1}}) == "-." &&
                play(1, {{900, -1}, {810, 1}}) == "-+" && play(2, {{900, -1}, {810, 1}}) == "-+",
            "휠: 쉬었다 굴리면 첫 칸부터 그 방향('약' 0.3초, 나머지 0.8초)");
        // 정상 휠의 갖가지 굴림(초고속, 무한 휠, 고폴링 포함)에서 전환이 아닌 칸은 하나도 버리지 않고, 확인이 끝나면 전환도 모두 통과한다
        int lost = 0, late[3] = {}, turns[3] = {};
        for (int seed = 0; seed < 12; ++seed)
            for (int st = 0; st < 3; ++st) {
                World w(seed % 2, 9000 + seed, {});
                w.hz = seed % 3 ? 1000 : 8000;
                w.mix[SPIN] = true;
                WheelFilter z;
                z.rule = TurnRule::of(st);
                int way = 0, n = 0;
                double last = 0;
                for (auto& k : w.make(20000)) {
                    const bool turn = way && k.want != way && k.t - last < 800, pass = z.onTick(k.t, k.s, k.fresh);
                    if (k.want != way) n = 0;
                    way = k.want;
                    last = k.t;
                    if (k.t > w.t * .5) turns[st] += turn;
                    // 전환하고 세 칸 안의 칸은 확인 중일 수 있다
                    if (!pass && ++n > 3) ++lost;
                    if (!pass && k.t > w.t * .5) ++late[st];
                }
            }
        printf("  정상 휠을 배운 뒤 전환 1000번에 버린 칸: 약 %.1f 보통 %.1f 강 %.1f\n", 1000. * late[0] / turns[0],
            1000. * late[1] / turns[1], 1000. * late[2] / turns[2]);
        ok(!lost, "휠: 정상 휠에서 전환 첫머리 말고는 한 칸도 버리지 않음");
        ok(late[0] < .02 * turns[0] && late[1] < .02 * turns[1], "휠: 정상 휠로 확인되면 전환도 첫 칸부터 통과");
        // 어떤 신호 뒤에도 한쪽으로 굴리면 그쪽으로 움직인다
        std::mt19937 g(5);
        std::uniform_real_distribution<double> q;
        bool stuck = false;
        for (int st = 0; st < 3; ++st) {
            WheelFilter z;
            z.rule = TurnRule::of(st);
            double t = 0;
            for (int c = 0; c < 3000; ++c) {
                for (int i = 0; i < 20; ++i) z.onTick(t += (c % 3 ? 150 : 4) * q(g), q(g) < .5 ? 1 : -1);
                bool moved = false;
                for (int i = 0; i < 5; ++i) moved = z.onTick(t += 45, c % 2 ? 1 : -1);
                stuck |= !moved;
            }
        }
        ok(!stuck, "휠: 어떤 신호 뒤에도 새 방향으로 굴리면 다섯 칸 안에 따라감");
    }
    {
        // 세 칸씩 위아래로 굴린다. odd 번째 손놀림마다 첫 칸이 튄다
        auto use = [](WheelFilter& z, double& t, int strokes, int odd) {
            for (int i = 0; i < strokes; ++i) {
                const int d = i / 2 % 2 ? 1 : -1;
                if (odd && i % odd == 1) z.onTick(t += 300, -d);
                for (int k = 0; k < 3; ++k) z.onTick(t += k ? 30 : 300, d);
            }
        };
        WheelFilter z;
        double t = 0;
        ok(z.health.share() == .4, "휠 학습: 처음에는 튀는 휠로 봄");
        use(z, t, 200, 0);
        const bool free = z.health.share() < .05;
        z.onTick(t += 2000, 1);
        ok(free && z.onTick(t += 200, -1) && z.onTick(t += 200, 1) && z.onTick(t += 200, -1),
            "휠 학습: 튀지 않으면 한 칸씩 위아래로 굴려도 모두 통과");
        for (int i = 0; i < 200; ++i) z.onTick(t += 200, i % 2 ? -1 : 1);
        ok(z.health.share() < .05, "휠 학습: 한 칸씩 번갈아 굴린 것을 튐으로 배우지 않음");
        use(z, t, 24, 2);
        ok(z.health.share() > .05, "휠 학습: 튀기 시작하면 다시 확인함");
        for (int i = 0; i < 300; ++i) z.onTick(t += i % 2 ? 2 : 40, i % 2 ? -1 : 1);
        ok(z.health.bounce < 1e3 && z.health.turn < 1e3, "휠 학습: 값이 끝없이 커지지 않음");

        // 천천히 굴리는데 한 칸씩 겹친다
        WheelFilter w;
        t = 0;
        int out = 0, tail = 0;
        for (int i = 0; i < 40; ++i) {
            out += w.onTick(t += 200, 1);
            const bool p = w.onTick(t += 3, 1);
            tail += p && i >= 8;
        }
        ok(out == 40 && !tail && w.health.twins(), "휠: 같은 칸이 겹치는 휠이면 겹친 칸만 버림");
        WheelFilter y;
        t = 0;
        int all = 0;
        for (int i = 0; i < 400; ++i) all += y.onTick(t += i % 150 == 149 ? 3 : 60, 1);
        ok(all == 400, "휠: 어쩌다 붙은 칸은 버리지 않음");
        // 무한 휠은 차츰 빨라지고, PC 가 바쁘면 밀린 신호가 한꺼번에 온다
        w.onTick(t = 1e6, 1);
        bool spin = true;
        for (double gap = 40; gap > 1.2; gap *= .7) spin &= w.onTick(t += gap, 1);
        for (int i = 0; i < 300; ++i) spin &= w.onTick(t += 1.2, 1);
        w.onTick(t += 60, 1);
        for (int i = 0; i < 6; ++i) spin &= w.onTick(t += .1, 1);
        ok(spin, "휠: 겹치는 휠이어도 무한 휠과 밀려서 온 신호는 버리지 않음");

        WheelFilter m;
        m.onTick(1000, 1);
        ok(!m.onTick(1200, -1) && m.onTick(1400, -1, true), "휠: 보조키가 바뀐 뒤의 첫 칸은 바로 통과");
        m.onTick(5000, 1);
        ok(m.onTick(100, -1) && m.onTick(std::numeric_limits<double>::quiet_NaN(), 1), "휠: 시각이 이상하면 그대로 통과");
        WheelHealth h;
        const double nan = std::numeric_limits<double>::quiet_NaN();
        h.restore(nan, 1, 1), h.restore(-1, 5, 0), h.restore(0, 0, 0), h.restore(1e9, 1, 0);
        const bool kept = h.bounce == 4 && h.turn == 6 && h.twin == 0;
        h.restore(1, 30, 2);
        ok(kept && h.bounce == 1 && h.turn == 30 && h.twin == 2, "휠 학습: 저장한 값이 망가졌으면 처음 값을 씀");
    }
    // ---------- 마우스 여러 대 ----------
    {
        WheelBank b;
        WheelHealth clean;
        clean.restore(0, 40, 0);
        b.rule(TurnRule::of(1));
        b.add(11, {});
        b.add(22, clean);
        ok(b.find(11) >= 0 && b.find(22) >= 0, "여러 대: 자리가 겹치지 않음");
        b.several = true;
        b.select(11);
        // 신호를 판단한 뒤 주인을 알려 준다
        auto tick = [&](unsigned long long who, double t, int s) {
            const int pass = b.onTick(t, s, false);
            return pass + 2 * b.owner(who, t + .03, s);
        };
        ok(tick(11, 500, 1) == 1 && tick(11, 700, -1) == 0 && tick(11, 1000, 1) == 1,
            "여러 대: 튀는 마우스의 첫 반대 칸은 버림");
        ok(tick(22, 1200, -1) == 2 && b.slot[b.active()].key == 22,
            "여러 대: 다른 마우스의 칸이었으면 되돌리고 바로 내보냄");
        ok(tick(22, 1400, 1) == 1 && tick(22, 1500, -1) == 1, "여러 대: 멀쩡한 마우스는 첫 칸부터 통과");
        const auto n = b.suppressed();
        tick(11, 1550, -1);
        tick(11, 1700, 1);
        ok(b.suppressed() == n + 1, "여러 대: 앞 마우스의 상태가 그대로 남아 그 튐을 셈");
        for (unsigned long long k = 100; k < 130; ++k) b.select(k);
        ok(b.suppressed() == n + 1 && b.find(129) == b.active(), "여러 대: 오래된 것을 비워도 횟수는 그대로");
        std::mt19937 g(3);
        bool sane = true;
        double t = 0;
        for (int i = 0; i < 200000; ++i) {
            const unsigned long long who = 1 + g() % 12;
            const int s = g() % 2 ? 1 : -1;
            b.onTick(t += g() % 300 * .7, s, g() % 50 == 0);
            if (g() % 4) b.owner(who, t, s);
            if (g() % 100 == 0) b.select(who);
            const double x = b.slot[b.active()].f.health.share();
            sane &= x >= 0 && x <= 1;
        }
        ok(sane, "여러 대: 무작위로 섞여도 상태가 망가지지 않음");
    }
    // ---------- 진단 ----------
    {
        auto roll = [](int want, std::vector<int> bad, double gap = 45) {
            WheelTest w(want);
            double x = 1000;
            w.add(x += gap, want);
            for (int i = 1; i < WheelTest::kTicks; ++i)
                w.add(x += gap, std::count(bad.begin(), bad.end(), i) ? -want : want);
            return w;
        };
        WheelTest a[2] = {roll(-1, {10, 30, 60, 90, 120}), roll(1, {7, 25, 50, 80, 110, 140})};
        auto v = wheelAdvice(a, 2);
        ok(v.ticks == 300 && v.bad == 11 && v.strength == 1, "진단: 300칸에 11번 튀면 보통");
        WheelTest b[2] = {roll(-1, {}), roll(1, {})};
        v = wheelAdvice(b, 2);
        ok(v.bad == 0 && v.strength == 1, "진단: 튀지 않으면 0번");
        std::vector<int> runs;
        for (int i = 6; i < 148; i += 7)
            for (int k = 0; k < 3; ++k) runs.push_back(i + k);
        WheelTest c[2] = {roll(-1, runs, 60), roll(1, runs, 60)};
        v = wheelAdvice(c, 2);
        printf("  세 칸씩 튀는 휠: 보통이면 %d칸, 강이면 %d칸이 샘 -> 강도 %d\n",
            c[0].leaks(TurnRule::of(1)) + c[1].leaks(TurnRule::of(1)), c[0].leaks(TurnRule::of(2)) + c[1].leaks(TurnRule::of(2)), v.strength);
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
