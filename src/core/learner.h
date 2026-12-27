// 휠 기록에서 "반대 신호가 진짜 방향 전환일 확률"을 배운다
//  기록은 묶음으로 받아 한 번 배우고, 배운 뒤에는 필요 없다(호출한 쪽에서 지운다). 남는 것은 크기가 고정된 WheelModel
//  뿐이다. 반대 신호가 나온 구간마다 그 뒤의 결과를 보고 스스로 정답을 붙인다.
//    굴리던 중 2칸 이하로 끝나고 되돌아옴 -> 튐      3칸 이상
//    이어지거나, 쉬었다가도 그 방향으로 계속함 -> 진짜 방향 전환
#pragma once
#include <cstring>
#include <vector>
#include "filter.h"

// 직전 칸과의 간격(ms), 방향
struct RawTick {
    float gap;
    int s;
};

// 파일에 그대로 저장한다
struct WheelModel {
    static constexpr int kCap = 600, kBins = 4;

    // c.gap 0 = 한 칸으로 끝남, c.last < 0 = v5 에서 넘어와 첫 칸의 단서가 없음
    struct Case {
        TurnClue c;
        int real;
    };

    unsigned magic = 0x364D4657, size = sizeof(WheelModel);  // "WFM6"
    unsigned long long ticks = 0;  // 지금까지 배운 칸 수
    int batches = 0, noise = 0, real = 0;  // 배운 횟수, 튐 수, 진짜 전환 수
    // 쉬었다 반대로 시작한 횟수, 그중 0~20/20~40/40~60/60~80ms 안에 튐으로 드러난 수(초깃값 = 조심스러운 가정)
    float starts = 5, startBad[kBins] = {4, 2, 1, .5f};
    float prior = (float)TurnRule().one[0];  // 배우기 전에 가정하는 첫 칸의 전환 확률(로그 승산)
    // 반대 신호의 최근 사례
    int n = 0, next = 0;
    Case s[kCap] = {};

    bool valid() const {
        return magic == WheelModel().magic && size == sizeof(WheelModel) && n >= 0 && n <= kCap && next >= 0 &&
               next < kCap && starts > 0 && std::isfinite(prior);
    }

    void put(const Case& c) {
        s[next] = c;
        next = (next + 1) % kCap;
        n = std::min(n + 1, kCap);
    }

    const Case& at(int i) const { return s[n < kCap ? i : (next + i) % kCap]; }  // 오래된 순

    // 파일 내용에서 읽는다. v5 의 결과도 이어받는다
    bool load(const void* data, size_t bytes) {
        WheelModel m;
        if (bytes == sizeof m) {
            memcpy(&m, data, sizeof m);
            if (!m.valid()) return false;
            *this = m;
            return true;
        }

        struct Old {
            unsigned magic, size;
            unsigned long long ticks;
            int batches, noise, real;
            float starts, bad[4];
            int n, next;

            struct {
                float before, pace, gap;
                int real;
            } s[600];
        } o;

        if (bytes != sizeof o) return false;
        memcpy(&o, data, sizeof o);
        if (o.magic != 0x354D4657 || o.n < 0 || o.n > 600 || o.next < 0 || o.next >= 600 || !(o.starts > 0))
            return false;
        m.ticks = o.ticks;
        m.batches = o.batches;
        m.noise = o.noise;
        m.real = o.real;
        m.starts = o.starts;
        memcpy(m.startBad, o.bad, sizeof o.bad);
        m.prior = (float)std::log((o.real + 5.) / (o.noise + 4.));
        for (int i = std::max(0, o.n - 400); i < o.n; ++i) {
            auto& c = o.s[o.n < 600 ? i : (o.next + i) % 600];
            m.put({{c.before, c.pace, -1, 0, c.gap, 0}, c.real != 0});
        }
        *this = m;
        return true;
    }
};

class WheelLearner {
public:
    static constexpr int kBatch = 500;  // 이만큼 쌓이면 배운다
    // 사례가 이만큼 지날 때마다 비중이 반으로 준다. 마우스 상태는 변하므로 최근 것을 더 믿는다
    static constexpr double kHalf = 200;
    WheelModel m;

    void learn(const std::vector<RawTick>& batch) {
        int dir = 0, before = 0, moves = 0;
        bool start = false, blip = false, first = true;
        double kept = 0;
        TurnClue c;
        Stroke stroke;
        auto add = [&](bool real) {
            ++(real ? m.real : m.noise);
            if (!blip) m.put({c, real});
        };
        for (const RawTick& k : batch) {
            double gap = first ? 1e9 : k.gap;
            first = false;
            ++m.ticks;
            TurnClue now = stroke.clue(gap, dir);
            stroke.add(gap);
            // 새로 시작하는 스크롤
            if (gap >= WheelFilter::kIdle) {
                // 한두 칸 되돌리고 쉬었다가 그 방향으로 이어 감
                if (start)
                    startOk();
                else if (moves && k.s != dir) {
                    add(true);
                    dir = -dir;
                }
                start = dir && k.s != dir;
                before = dir;
                dir = k.s;
                moves = start ? 1 : 0;
                kept = 0;
                continue;
            }
            // 쉬었다 반대로 시작한 것이 맞았는지 확인하는 중
            if (start) {
                kept += gap;
                if (k.s == dir) {
                    if (gap >= WheelFilter::kSame && ++moves >= 3) {
                        startOk();
                        start = false;
                        moves = 0;
                    }
                    continue;
                }
                start = false;
                moves = 0;
                m.starts = m.starts * kFade + 1;
                for (float& b : m.startBad) b *= kFade;
                if (kept < 80) ++m.startBad[(int)(kept / 20)];
                dir = before;
                continue;
            }
            if (k.s == dir) {
                if (moves) add(false);
                moves = 0;
                continue;
            }
            if (!moves) {
                moves = 1;
                c = now;
                blip = gap < WheelFilter::kSame;
                continue;
            }
            if (gap < WheelFilter::kSame) continue;
            if (++moves == 2) c.gap = (float)gap;
            if (moves == 3) {
                add(true);
                dir = -dir;
                moves = 0;
                stroke.restart();
            }
        }
        ++m.batches;
    }

    // 강도: 0 약 1 보통 2 강
    TurnRule rule(int strength) const {
        static constexpr double kCare[3] = {.6, 1, 3};
        // 시작할 때 튐 하나를 통과시키는 것을 몇 ms 의 지연과 같게 볼지
        static constexpr double kCost[3] = {150, 300, 900};
        TurnRule r;
        r.care = kCare[strength];
        if (strength == 2) r.three = 120;
        double best = 1e300;
        // b 구간만큼 기다린다
        for (int b = 0; b <= WheelModel::kBins; ++b) {
            double cost = b * 20 * m.starts;
            for (int i = b; i < WheelModel::kBins; ++i) cost += kCost[strength] * m.startBad[i];
            if (cost < best) {
                best = cost;
                r.startWait = b * 20;
            }
        }
        r.one[0] = m.prior;
        fit<TurnRule::N1>(r.one, 20, TurnRule::see1, [](const WheelModel::Case& c) { return c.c.last >= 0; });
        fit<TurnRule::N2>(r.two, 5, TurnRule::see2, [](const WheelModel::Case& c) { return c.c.gap > 0; });
        return r;
    }

private:
    static constexpr float kFade = .998f;  // 오래된 시작 기록의 비중을 천천히 줄인다

    void startOk() {
        m.starts = m.starts * kFade + 1;
        for (float& b : m.startBad) b *= kFade;
    }

    // 로지스틱 회귀(뉴턴법). w 에 든 처음 값에서 출발해, 사례가 쌓인 만큼만 거기서 벗어난다
    template <int N, class See, class Use>
    void fit(double* w, double hold, See see, Use use) const {
        double from[N];
        for (int j = 0; j < N; ++j) from[j] = w[j];
        for (int it = 0; it < 12; ++it) {
            double H[N][N + 1] = {}, weight = 1;
            const double fade = std::pow(.5, 1 / kHalf);
            for (int j = 0; j < N; ++j) {
                double l = j ? hold : 2;
                H[j][j] = l;
                H[j][N] = -l * (w[j] - from[j]);
            }
            for (int i = m.n; i-- > 0;)
                if (use(m.at(i))) {
                    double x[N];
                    see(m.at(i).c, x);
                    double p = TurnRule::chance(w, x, N), g = weight * (m.at(i).real - p), h = weight * p * (1 - p);
                    weight *= fade;
                    for (int j = 0; j < N; ++j) {
                        H[j][N] += x[j] * g;
                        for (int k = 0; k < N; ++k) H[j][k] += h * x[j] * x[k];
                    }
                }
            for (int j = 0; j < N; ++j)
                for (int r = 0; r < N; ++r)
                    if (r != j) {
                        double q = H[r][j] / H[j][j];
                        for (int k = j; k <= N; ++k) H[r][k] -= q * H[j][k];
                    }
            for (int j = 0; j < N; ++j) w[j] += H[j][N] / H[j][j];
        }
    }
};
