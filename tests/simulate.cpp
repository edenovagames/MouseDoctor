// 대량 시뮬레이션: 휠 기록을 쉰 구간(0.8초) 단위 조각으로 나눠
// 무작위로 이어 붙이고 간격을 흔들어 가상의 스크롤을 만든다.
//   simulate.exe 기록파일 [반복 수]
#include "filter_v131.h"
#include "score.h"
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <mutex>
#include <random>
#include <thread>

// 부호는 조각의 첫 의도 방향을 + 로 맞춘 값
struct Rec {
    double gap;
    int s, truth;
};

// flip: 쉬기 전과 반대 방향으로 시작했는지
struct Piece {
    std::vector<Rec> r;
    bool flip;
};

using Pool = std::vector<Piece>;

static Pool load(const char* f) {
    Pool p;
    double t, c, last = -1e9;
    int s, d, prev = 0, base = 1;
    FILE* fp = fopen(f, "r");
    if (!fp) return p;
    while (fscanf(fp, "%lf %d %d %lf", &t, &s, &d, &c) == 4) {
        if (t - last >= 800) {
            p.push_back({{}, prev && d != prev});
            base = d;
        }
        p.back().r.push_back({std::min(t - last, 5000.), s * base, d * base});
        prev = d;
        last = t;
    }
    fclose(fp);
    return p;
}

// wear: 0 새 마우스, 1 기록할 때 수준, 1 보다 작으면 튐을 그 비율만 남기고, k = 튐이 k배
struct Gen {
    const Pool& p;
    std::mt19937 g;
    double wear;
    int dir = 1;

    void next(std::vector<Rec>& out) {
        const Piece& q = p[g() % p.size()];
        int d = q.flip ? -dir : dir;
        std::normal_distribution<double> z(0, .15);
        std::uniform_real_distribution<double> u;
        out.clear();
        int two = 0;
        bool drop = false;
        for (size_t i = 0; i < q.r.size(); ++i) {
            Rec x = q.r[i];
            x.gap *= std::exp(z(g));
            if (i)
                x.gap = std::min(x.gap, 799.);
            else
                x.gap = std::max(x.gap, 800.);
            if (wear < 1 && x.s != x.truth) {
                if (!i || q.r[i - 1].s == q.r[i - 1].truth) drop = u(g) >= wear;
                if (drop) x.s = x.truth;
            }
            // 실제 튐은 새 손놀림의 첫 칸 근처에 몰려 있다
            else if (wear > 1 && x.s == x.truth) {
                bool start = i && x.gap >= 130 && x.truth == q.r[i - 1].truth;
                if (two) {
                    x.s = -x.s;
                    two = 0;
                } else if (start && u(g) < .085 * (wear - 1)) {
                    x.s = -x.s;
                    two = u(g) < .35;
                }
            } else
                two = 0;
            x.s *= d;
            x.truth *= d;
            out.push_back(x);
        }
        dir = out.back().truth;
    }
};

template <class F>
static Score run(F& f, Gen g, long n) {
    Judge j;
    double t = 0;
    std::vector<Rec> v;
    long k = 0;
    while (k < n) {
        g.next(v);
        for (auto& x : v) {
            ++k;
            t += x.gap;
            feed(f, j, t, x.gap, x.s, x.truth);
        }
    }
    return j.m;
}

static constexpr int W = 5;  // 마우스 상태 수
static constexpr long T = 20000;
static Score raw[W], got[W][6];

int main(int c, char** v) {
    if (c < 2) return 1;
    const Pool all = load(v[1]);
    const int reps = c > 2 ? atoi(v[2]) : 20;
    const double wear[W] = {0, .4, 1, 2, 4};
    const char* wn[W] = {"튐 없는 새 마우스", "튐이 가끔 (기록의 0.4배)", "기록할 때 수준", "튐 2배", "튐 4배"};
    const char* name[] = {"1.3.1 약", "1.3.1 보통", "1.3.1 강", "새 약", "새 보통", "새 강"};
    std::mutex mu;
    std::atomic<int> job{0};
    auto t0 = std::chrono::steady_clock::now();
    auto work = [&] {
        for (int q; (q = job++) < W * reps;) {
            const int w = q % W;
            const Gen test{all, std::mt19937(1000 + q / W), wear[w]};
            Raw r;
            const Score a = run(r, test, T);
            Score x[6];
            for (int st = 0; st < 3; ++st) {
                v131::WheelFilter o;
                o.rule = v131::TurnRule::of(st);
                x[st] = run(o, test, T);
                WheelFilter f;
                f.rule = TurnRule::of(st);
                x[3 + st] = run(f, test, T);
            }
            std::lock_guard<std::mutex> l(mu);
            raw[w].add(a);
            for (int i = 0; i < 6; ++i) got[w][i].add(x[i]);
        }
    };
    std::vector<std::thread> th;
    for (unsigned i = 0; i < std::max(1u, std::thread::hardware_concurrency() / 2); ++i) th.emplace_back(work);
    for (auto& t : th) t.join();
    for (int w = 0; w < W; ++w) {
        printf("\n[%s]\n", wn[w]);
        Score::head();
        raw[w].print("보정 없음");
        for (int i = 0; i < 6; ++i) got[w][i].print(name[i]);
    }
    printf("%.1f초\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
}
