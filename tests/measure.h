// 정답을 아는 신호로 보정 결과를 잰다. 가상 신호(bench)와 실제 기록(replay)이 함께 쓴다
#pragma once
#include "wheel_gen.h"
#include <cstdio>

struct Sum {
    double normal = 0, lost = 0, lostTurn = 0, bad = 0, leak = 0, turns = 0, first = 0, second = 0, drift = 0, want = 0;

    void add(const Sum& o) {
        double* a = &normal;
        const double* b = &o.normal;
        for (int i = 0; i < 10; ++i) a[i] += b[i];
    }

    static void head() {
        puts("              샌 튐/1000칸  이상 제거  정상 오차단(전환 첫머리 제외)  전환: 첫 칸  둘째 안  이동량 오차");
    }

    void print(const char* n) const {
        auto p = [](double a, double b) { return b ? 100 * a / b : 0; };
        printf("  %-11s %8.1f    %6.1f%%    %6.2f%% (%.2f%%)          %8.1f%%  %6.1f%%   %6.2f%%\n", n,
            10 * p(leak, normal + bad), bad ? 100 - p(leak, bad) : 0, p(lost, normal), p(lost - lostTurn, normal),
            p(first, turns), p(second, turns), p(drift, want));
    }
};

// 통과/버림의 결과를 정답과 견준다. 이동량 오차는 조작 하나하나의 차이를 모두 더한 것이다(서로 상쇄하지 않는다)
template <class F>
static void run(F on, const std::vector<Tick>& v, Sum* by) {
    int way = 0, nth = 0, open = 0;
    bool done = true;
    double last = -1e9, off = 0;
    int act = -1;
    Sum* turn = by;  // 전환은 시작된 조작의 것으로 센다
    for (auto& k : v) {
        Sum& m = by[k.act];
        if (k.act != act || k.t - last > 1500) {
            if (act >= 0) by[act].drift += std::abs(off);
            off = 0;
            act = k.act;
        }
        const bool pass = on(k);
        if (k.want != way) {
            turn = &m;
            nth = 0;
            // 쉬었다 시작한 것은 전환으로 세지 않는다
            open = way && k.t - last < 800;
            done = !open;
            m.turns += open;
            way = k.want;
        }
        last = k.t;
        if (k.bad) {
            ++m.bad;
            m.leak += pass;
        } else {
            ++m.normal;
            ++nth;
            m.lost += !pass;
            if (!pass && !done) ++m.lostTurn;
            if (pass && !done) {
                done = true;
                turn->first += nth == 1;
                turn->second += nth <= 2;
            }
        }
        if (k.bad <= 1) {  // 사람이 실제로 굴린 칸
            ++m.want;
            off -= k.want;
        }
        if (pass) off += k.s;
    }
    if (act >= 0) by[act].drift += std::abs(off);
}
