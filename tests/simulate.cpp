// 대량 시뮬레이션: 휠 기록을 쉰 구간(0.8초) 단위 조각으로 나눠
// 무작위로 이어 붙이고 간격을 흔들어 가상의 스크롤을 만든다.
//   학습에 쓰는 조각과 시험하는 조각은 겹치지 않는다(5토막 교차 검증).  simulate.exe 기록파일 [반복 수] [v5 의 이어 가기 %]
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

static constexpr int F = 5, C = 6, W = 5;  // 토막 수, 학습량 단계 수, 마우스 상태 수
static constexpr long cp[C] = {0, 500, 2000, 5000, 15000, 40000}, T = 20000;
static Score raw[W], a5[W][C], a6[W][3][C];

int main(int c, char** v) {
    if (c < 2) return 1;
    Pool all = load(v[1]);
    int reps = c > 2 ? atoi(v[2]) : 20;
    const double carry = (c > 3 ? atoi(v[3]) : 10) / 100.;
    const double wear[W] = {0, .4, 1, 2, 4};
    const char* wn[W] = {"튐 없는 새 마우스", "튐이 가끔 (기록의 0.4배)", "기록할 때 수준", "튐 2배", "튐 4배"};
    std::mutex mu;
    std::atomic<int> job{0};
    auto t0 = std::chrono::steady_clock::now();
    auto work = [&] {
        for (int q; (q = job++) < W * F * reps;) {
            int w = q % W, fo = q / W % F, r = q / W / F;
            Pool tr, te;
            for (size_t i = 0; i < all.size(); ++i) ((int)(i * F / all.size()) == fo ? te : tr).push_back(all[i]);
            // 토막의 실제 칸 수만큼 비중을 준다
            size_t nt = 0, na = 0;
            for (auto& y : te) nt += y.r.size();
            for (auto& y : all) na += y.r.size();
            const long T = (long)(::T * F * nt / na);
            unsigned seed = 1000 + r * 97 + fo;
            Gen test{te, std::mt19937(seed), wear[w]};
            Raw f0;
            Score a = run(f0, test, T), x5[C], x6[3][C];
            WheelLearner L;
            v5::WheelLearner O;
            Gen g{tr, std::mt19937(seed + 7777), wear[w]};
            std::vector<Rec> s;
            std::vector<RawTick> bt;
            std::vector<v5::RawTick> bo;
            long n = 0;
            int k = 0;
            auto check = [&] {
                v5::WheelFilter o;
                o.rule = O.rule(1);
                set(o, carry);
                x5[k] = run(o, test, T);
                for (int st = 0; st < 3; ++st) {
                    WheelFilter f;
                    f.rule = L.rule(st);
                    set(f, carry);
                    x6[st][k] = run(f, test, T);
                }
                ++k;
            };
            check();
            while (k < C) {
                g.next(s);
                for (auto& y : s) {
                    bt.push_back({(float)y.gap, y.s});
                    bo.push_back({(float)y.gap, y.s});
                }
                if (bt.size() >= WheelLearner::kBatch) {
                    n += (long)bt.size();
                    L.learn(bt);
                    O.learn(bo);
                    bt.clear();
                    bo.clear();
                    if (n >= cp[k]) check();
                }
            }
            std::lock_guard<std::mutex> l(mu);
            raw[w].add(a);
            for (int i = 0; i < C; ++i) {
                a5[w][i].add(x5[i]);
                for (int st = 0; st < 3; ++st) a6[w][st][i].add(x6[st][i]);
            }
        }
    };
    std::vector<std::thread> th;
    for (unsigned i = 0; i < std::max(1u, std::thread::hardware_concurrency() / 2); ++i) th.emplace_back(work);
    for (auto& t : th) t.join();
    for (int w = 0; w < W; ++w) {
        printf("\n[%s]\n", wn[w]);
        Score::head();
        raw[w].print("보정 없음");
        char b[64];
        for (int i : {0, C - 1}) {
            snprintf(b, sizeof b, "v5 %ld", cp[i]);
            a5[w][i].print(b);
        }
        for (int i = 0; i < C; ++i) {
            snprintf(b, sizeof b, "v7 %ld", cp[i]);
            a6[w][1][i].print(b);
        }
        a6[w][0][C - 1].print("v7 약");
        a6[w][2][C - 1].print("v7 강");
    }
    printf("%.1f초\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
}
