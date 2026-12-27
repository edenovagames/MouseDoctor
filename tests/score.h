// 보정 결과를 새 마우스와 견주는 채점. 정답 방향대로 한 칸에 1씩 움직이는 것이 만점이다
#pragma once
#include "../src/core/learner.h"
#include "v5.h"
#include <cstdio>

struct Score {
    double n = 0, bounce = 0, back = 0, stall = 0, turns = 0, wait = 0, full = 0, push = 0, fast = 0, sq = 0, pos = 0,
           starts = 0, swait = 0, top = 0;

    void add(const Score& o) {
        double t = std::max(top, o.top);
        double* a = &n;
        const double* b = &o.n;
        for (int i = 0; i < 13; ++i) a[i] += b[i];
        top = t;
    }

    static void head() {
        puts(
            "                  거꾸로 나간 양  튈 때 멈칫  전환: 반응  한 칸 회복  0.1초 안  가던 쪽 밀림 | 칸 오차(RMS)  위치 오차 | 시작 지연  한 칸 최대");
    }

    void print(const char* name) const {
        auto d = [](double a, double b) { return a / std::max(1., b); };
        printf(
            "%-16s  %6.2f/1000칸    %4.0f%%       %4.0fms      %4.0fms     %3.0f%%       %.2f칸      |    %.3f       %.2f칸  |  %4.0fms    %.2f칸\n",
            name, 1000 * d(back, n), 100 * d(stall, bounce), d(wait, turns), d(full, turns), 100 * d(fast, turns),
            d(push, turns), std::sqrt(d(sq, n)), d(pos, n), d(swait, starts), top);
    }
};

// 반응 = 새 방향으로 처음 0.3칸 이상 움직일 때까지, 한 칸 회복 = 전환한
// 자리에서 새 방향으로 한 칸 나아갈 때까지 (가장 길어도 0.8초로 센다)
struct Judge {
    Score m;
    int truth = 0;
    bool pend = false, seen = false, start = false;
    double t0 = 0, net = 0, off = 0, low = 0;

    void close(double t) {
        double d = std::min(800., t - t0);
        if (start) {
            ++m.starts;
            m.swait += d;
        } else {
            if (!seen) {
                m.wait += d;
            }
            ++m.turns;
            m.full += d;
            m.push += low;
        }
        pend = false;
    }

    // 칸이 들어왔다. s 신호, tr 정답
    void in(double t, double gap, int s, int tr) {
        if (truth && tr != truth) {
            if (pend) close(1e18);
            pend = true;
            seen = false;
            start = gap >= 800;
            t0 = t;
            net = low = 0;
        }
        if (gap >= 800) off = 0;
        truth = tr;
        ++m.n;
        m.bounce += s != tr;
    }

    void out(double t, double v) {
        if (!v) return;
        m.top = std::max(m.top, std::abs(v));
        v *= truth;
        if (!pend) return;
        net += v;
        low = std::max(low, -net);
        if (start) {
            if (v > 0) close(t);
            return;
        }
        if (!seen && v >= .3) {
            seen = true;
            double d = std::min(800., t - t0);
            m.wait += d;
            m.fast += d < 100;
        }
        if (net >= 1) close(t);
    }

    // 이 칸에 대해 바로 내보낸 양
    void tick(double t, int s, double v) {
        double e = v * truth;
        if (s != truth) {
            m.back += std::max(0., -e);
            m.stall += std::min(1., std::max(0., 1 - e));
        }
        m.sq += (e - 1) * (e - 1);
        off += v - truth;
        m.pos += std::min(5., std::abs(off));
        out(t, v);
    }
};

static double amt(const FilterAction& a, int s) { return (a.pass ? s : a.inject) * a.share; }

static double amt(const v5::FilterAction& a, int s) { return a.pass ? s : a.inject * a.share; }

struct Raw {
    double deadline() const { return 0; }

    int onTimeout() { return 0; }

    FilterAction onTick(double, int) { return {true, 0, 1}; }
};

static void set(WheelFilter& f, double carry) { f.carry = carry; }

static void set(v5::WheelFilter& f, double carry) { f.carry = v5::CarryRule::of(carry); }

template <class F>
static void feed(F& f, Judge& j, double t, double gap, int s, int tr) {
    if (f.deadline() > 0 && f.deadline() <= t) {
        double q = f.deadline();
        int o = f.onTimeout();
        if (o) {
            j.off += o;
            j.out(q, o);
        }
    }
    j.in(t, gap, s, tr);
    j.tick(t, s, amt(f.onTick(t, s), s));
}
