// 새 엔진과 1.3.1 엔진을 정답을 아는 가상 신호로 견준다.  bench.exe [dev|val] [반복] [act]
#include "../src/core/filter.h"
#include "filter_v131.h"
#include "measure.h"
#include <atomic>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>

int main(int c, char** a) {
    const bool val = c > 1 && !strcmp(a[1], "val");
    const int reps = c > 2 ? atoi(a[2]) : 40;
    const bool acts = c > 3;
    const auto kind = kinds();
    struct Dev {
        const char* name;
        double hz, air;
        bool spin;
    };
    const Dev dev[] = {{"유선 1000Hz", 1000, 0, false}, {"무선 1000Hz", 1000, .01, false}, {"무한 휠 1000Hz", 1000, 0, true}, {"무선 125Hz", 125, .01, false}, {"8000Hz", 8000, 0, false}};
    static constexpr int N = 9;  // 보정 없음, 옛 약/보통/강, 새 약/보통/강, 기법을 하나씩 끈 새 보통
    const char* name[N] = {"보정 없음", "1.3.1 약", "1.3.1 보통", "1.3.1 강", "새 약", "새 보통", "새 강", "학습 끔", "겹침 끔"};
    static Sum got[16][N][ACTS];
    std::mutex mu;
    std::atomic<int> job{0};
    const int K = (int)kind.size();
    auto work = [&] {
        for (int j; (j = job++) < K * reps;) {
            const int k = j % K, r = j / K;
            World w(val, (val ? 5000 : 77) + r, kind[k].f);
            const Dev& d = dev[r % 5];
            w.hz = d.hz, w.air = d.air, w.mix[SPIN] = d.spin;
            const auto v = w.make(12000);
            Sum x[N][ACTS];
            run([](const Tick&) { return true; }, v, x[0]);
            for (int st = 0; st < 3; ++st) {
                v131::WheelFilter o;
                o.rule = v131::TurnRule::of(st);
                run([&](const Tick& q) { return o.onTick(q.t, q.s); }, v, x[1 + st]);
                WheelFilter n;
                n.rule = TurnRule::of(st);
                run([&](const Tick& q) { return n.onTick(q.t, q.s, q.fresh); }, v, x[4 + st]);
            }
            for (int off = 0; off < 2; ++off) {
                WheelFilter n;
                run(
                    [&](const Tick& q) {
                        if (off)
                            n.health.twin = 0;
                        else
                            n.health.bounce = 4, n.health.turn = 6;
                        return n.onTick(q.t, q.s, q.fresh);
                    },
                    v, x[7 + off]);
            }
            std::lock_guard<std::mutex> l(mu);
            for (int i = 0; i < N; ++i)
                for (int q = 0; q < ACTS; ++q) got[k][i][q].add(x[i][q]);
        }
    };
    std::vector<std::thread> th;
    for (unsigned i = 0; i < std::max(1u, std::thread::hardware_concurrency() / 2); ++i) th.emplace_back(work);
    for (auto& t : th) t.join();
    printf("%s 세계, 고장마다 %d칸\n", val ? "검증용" : "개발용", reps * 12000);
    for (int k = 0; k < K; ++k) {
        printf("[%s]\n", kind[k].name);
        Sum::head();
        for (int i = 0; i < N; ++i) {
            Sum all;
            for (auto& q : got[k][i]) all.add(q);
            all.print(name[i]);
        }
    }
    if (acts)
        for (int k : {0, 2})
            for (int q = 0; q < ACTS; ++q) {
                printf("[%s: %s]\n", kind[k].name, kAct[q]);
                for (int i : {2, 5}) got[k][i][q].print(name[i]);
            }
}
