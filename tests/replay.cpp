// 휠 기록을 시간 순서대로 다시 흘려 본다. 500칸마다 배우고, 항상 "아직 배우지 않은" 다음 구간에서 잰다.
#include "score.h"
#include <chrono>

struct Rec {
    double t;
    int s, truth;
};

static std::vector<Rec> load(const char* f) {
    std::vector<Rec> r;
    Rec x;
    double c;
    FILE* p = fopen(f, "r");
    if (!p) return r;
    while (fscanf(p, "%lf %d %d %lf", &x.t, &x.s, &x.truth, &c) == 4) r.push_back(x);
    fclose(p);
    return r;
}

template <class F, class L, class T>
static void run(const char* name, const std::vector<Rec>& d, int st, double carry, bool learn) {
    L l;
    F f;
    f.rule = l.rule(st);
    set(f, carry);
    std::vector<T> b;
    Judge j;
    Score half;
    double last = -1e9;
    for (size_t i = 0; i < d.size(); ++i) {
        auto& k = d[i];
        if (i == d.size() / 2) {
            half = j.m;
            j.m = {};
        }
        if (learn && (int)b.size() >= L::kBatch && k.t - last >= 800) {
            l.learn(b);
            b.clear();
            f.rule = l.rule(st);
        }
        feed(f, j, k.t, k.t - last, k.s, k.truth);
        b.push_back({(float)std::min(99999., k.t - last), k.s});
        last = k.t;
    }
    Score all = half;
    all.add(j.m);
    all.print(name);
    j.m.print("  뒤쪽 절반");
}

int main(int c, char** v) {
    if (c < 2) return puts("replay.exe data.txt"), 1;
    auto d = load(v[1]);
    Score::head();
    {
        Raw f;
        Judge j;
        double last = -1e9;
        for (auto& k : d) {
            feed(f, j, k.t, k.t - last, k.s, k.truth);
            last = k.t;
        }
        j.m.print("보정 없음");
    }
    for (double carry : {.1, .3}) {
        printf("[이어 가기 %.0f%%]\n", carry * 100);
        run<v5::WheelFilter, v5::WheelLearner, v5::RawTick>("v5 보통", d, 1, carry, true);
        run<WheelFilter, WheelLearner, RawTick>("v6 보통", d, 1, carry, true);
        run<WheelFilter, WheelLearner, RawTick>("v6 학습 안 함", d, 1, carry, false);
    }
    run<WheelFilter, WheelLearner, RawTick>("v6 약", d, 0, .3, true);
    run<WheelFilter, WheelLearner, RawTick>("v6 강", d, 2, .3, true);
    run<v5::WheelFilter, v5::WheelLearner, v5::RawTick>("v5 강", d, 2, .3, true);
    WheelLearner l;
    for (int i = 0; i < WheelModel::kCap; ++i)
        l.m.put({{200, 40, 40, 300, i % 2 ? 30.f : 0.f, i % 3 ? 1 : -1}, i % 5 != 0});
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 20; ++i) l.rule(1);
    printf("기준 계산 %.2fms, 모델 %zu바이트\n",
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 20,
        sizeof(WheelModel));
}
