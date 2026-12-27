// 비교용으로 보관한 v5 (필터와 학습기)
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace v5 {
// 휠 튐 보정 v5 (Windows API 와 무관한 순수 로직)
//  - 칸 하나가 들어오면 많아야 칸 하나가 바로 나간다. 몰아서 내보내지 않으므로 스크롤이 순간 가속되지 않는다.
//  - 굴리던 방향의 신호는 그대로 통과한다. 굴리던 중의 반대 신호는 진행 방향으로 살짝만 이어 간다(CarryRule).
//    끊기지 않으면서, 진짜 전환이었을 때 가던 쪽으로 더 나가는 양을 줄인다.
//  - 반대로 3칸 이어지면 방향을 바꾼다. 학습한 모델이 확신하면 2칸째에 바꾼다.
//  - 쉬었다가 반대로 시작하면 startWait 동안만 확인한다. 이 시간은 learner.h 가 기록을 보고 0 까지 줄인다.

// 반대 신호 2칸이 진짜 방향 전환인지 보는 단서
// 반대 신호 직전의 간격, 직전에 굴리던 칸 간격, 반대 두 칸의 간격(ms)
struct TurnClue {
    float before = 0, pace = 0, gap = 0;
};

struct TurnRule {
    double w[4] = {};  // 로지스틱 회귀: w0 + w1*ln(before) + w2*ln(pace) + w3*ln(gap)
    double need = 2;  // 이 확률 이상이면 2칸째에 전환 (1 초과 = 사용 안 함)
    double three = 0;  // 3칸 이상일 때 필요한 유지 시간(ms)
    double startWait = 80;  // 쉬었다가 반대로 시작할 때 확인하는 시간(ms)

    static double ln(double x) { return std::log(x + 3); }

    double chance(const TurnClue& c) const {
        return 1 / (1 + std::exp(-(w[0] + w[1] * ln(c.before) + w[2] * ln(c.pace) + w[3] * ln(c.gap))));
    }
};

// 최근 한 번의 손놀림에서 칸 간격 평균. 필터와 학습기가 같은 값을 쓰도록 공유한다
struct Pace {
    static constexpr double kStroke = 130;
    double sum = 0;
    int n = 0;

    void add(double gap) {
        if (gap < kStroke) {
            sum += gap;
            ++n;
        } else
            reset();
    }

    void reset() {
        sum = 0;
        n = 0;
    }

    double value() const { return n ? sum / n : kStroke; }
};

struct FilterAction {
    bool pass = false;  // 지금 들어온 칸을 그대로 통과시킬지
    int inject = 0;  // 대신 내보낼 방향 (-1, 0, +1)
    double share = 1;  // inject 의 크기(칸). 1 보다 작으면 살짝만 이어 간다
};

// 튐인지 전환인지 모르는 반대 칸을 진행 방향으로 얼마나 이어 갈지(칸). 쉬지 않고 굴리던 중이면 flow, 손을 옮기느라
// pause(ms) 이상 쉰 뒤면 first, 두 번째 반대 칸은 second
struct CarryRule {
    double pause = 130, flow = .45, first = .3, second = .225;

    // v: 이어 가는 정도 0(버림) ~ 1(한 칸 통째로)
    static CarryRule of(double v) { return {130, std::min(1., 1.5 * v), v, v >= 1 ? 1 : .75 * v}; }
};

class WheelFilter {
public:
    static constexpr double kSame = 6;  // 이보다 붙은 칸은 한 번의 움직임으로 센다(ms)
    static constexpr double kIdle = 800;  // 이만큼 쉬었으면 새로 시작하는 스크롤(ms)

    TurnRule rule;
    CarryRule carry;
    unsigned long long suppressed = 0;

    void reset() {
        dir_ = held_ = moves_ = unsure_ = 0;
        deadline_ = 0;
        last_ = -1e9;
        pace_.reset();
    }

    double deadline() const { return deadline_; }

    FilterAction onTick(double t, int s) {
        FilterAction a;
        double gap = t - last_;
        last_ = t;
        TurnClue clue = clue_;
        if (!held_) {
            clue.before = (float)std::min(gap, kIdle);
            clue.pace = (float)pace_.value();
        }
        pace_.add(gap);
        if (!dir_) dir_ = s;
        if (s == dir_) {
            suppressed += held_;
            clear();
            if (unsure_ && gap >= kSame) --unsure_;
            a.pass = true;
            return a;
        }
        // 쉬었다가 반대로 시작
        if (gap >= kIdle) {
            clear();
            if (rule.startWait <= 0) return turn(2);
            held_ = moves_ = 1;
            first_ = t;
            deadline_ = t + rule.startWait;
            return a;
        }
        if (deadline_ > 0) return gap >= kSame ? turn(1) : a;  // 확인하는 동안 같은 방향이 한 번 더 왔다
        // 방금 서둘러 바꾼 방향이 틀렸다: 바로 되돌린다
        if (unsure_ && gap >= kSame) {
            ++suppressed;
            return turn(0);
        }

        if (!held_) {
            first_ = t;
            clue_ = clue;
            blip_ = gap < kSame;
        }
        if (!held_ || gap >= kSame) ++moves_;
        ++held_;
        if (moves_ >= 3 && t - first_ >= rule.three) return turn(0);
        if (moves_ == 2 && gap >= kSame && !blip_) {
            clue_.gap = (float)gap;
            if (rule.need <= 1 && rule.chance(clue_) >= rule.need) return turn(1);
        }
        if (moves_ > 1) blip_ = false;
        // 아직 튐으로 본다: 진행 방향으로 이어 간다. 몇 ms 만의 접점 떨림은 칸이 아니다
        if (!blip_) {
            a.share = moves_ > 1 ? carry.second : clue_.before < carry.pause ? carry.flow : carry.first;
            if (a.share > 0) a.inject = dir_;
        }
        return a;
    }

    // 쉬었다가 반대로 시작한 뒤 원래 방향 신호가 없었다: 진짜 새 스크롤이다
    int onTimeout() {
        deadline_ = 0;
        if (!held_) return 0;
        turn(2);
        return dir_;
    }

private:
    int dir_ = 0, held_ = 0, moves_ = 0;
    int unsure_ = 0;  // 서둘러 정한 방향이 확인되기까지 남은 칸
    bool blip_ = false;
    double first_ = 0, last_ = -1e9, deadline_ = 0;
    TurnClue clue_;
    Pace pace_;

    void clear() {
        held_ = moves_ = 0;
        deadline_ = 0;
    }

    FilterAction turn(int unsure) {
        dir_ = -dir_;
        unsure_ = unsure;
        clear();
        pace_.reset();
        return {true, 0};
    }
};

// 휠 기록에서 방향 전환 기준을 배운다
//  기록은 묶음으로 받아 한 번 배우고, 배운 뒤에는 필요 없다(호출한 쪽에서 지운다). 남는 것은 크기가 고정된 WheelModel
//  뿐이다. 반대 신호가 나온 구간마다 그 뒤의 결과를 보고 스스로 정답을 붙인다.
//    굴리던 중 2칸 이하로 끝나고 되돌아옴 -> 튐      3칸 이상 이어짐 -> 진짜 방향 전환

// 직전 칸과의 간격(ms), 방향
struct RawTick {
    float gap;
    int s;
};

// 파일에 그대로 저장한다
struct WheelModel {
    static constexpr int kCap = 600, kBins = 4;

    struct Sample {
        TurnClue c;
        int real;
    };

    unsigned magic = 0x354D4657, size = sizeof(WheelModel);  // "WFM5"
    unsigned long long ticks = 0;  // 지금까지 배운 칸 수
    int batches = 0, noise = 0, real = 0;  // 배운 횟수, 튐 수, 진짜 전환 수
    // 쉬었다 반대로 시작한 횟수, 그중 0~20/20~40/40~60/60~80ms 안에 튐으로 드러난 수(초깃값 = 조심스러운 가정)
    float starts = 5, startBad[kBins] = {4, 2, 1, .5f};
    // 2칸까지 간 반대 신호의 최근 사례
    int n = 0, next = 0;
    Sample s[kCap] = {};

    bool valid() const {
        return magic == WheelModel().magic && size == sizeof(WheelModel) && n >= 0 && n <= kCap && next >= 0 &&
               next < kCap && starts > 0;
    }
};

class WheelLearner {
public:
    static constexpr int kBatch = 500;  // 이만큼 쌓이면 배운다
    WheelModel m;

    void learn(const std::vector<RawTick>& batch) {
        int dir = 0, before = 0, moves = 0;
        bool start = false, blip = false;
        double kept = 0;
        TurnClue c;
        Pace pace;
        auto add = [&](bool real) {
            ++(real ? m.real : m.noise);
            if (moves >= 2 && c.gap > 0) {
                m.s[m.next] = {c, real};
                m.next = (m.next + 1) % WheelModel::kCap;
                m.n = std::min(m.n + 1, WheelModel::kCap);
            }
        };
        bool first = true;
        for (const RawTick& k : batch) {
            double gap = first ? 1e9 : k.gap;
            first = false;
            ++m.ticks;
            double p = pace.value();
            pace.add(gap);
            // 새로 시작하는 스크롤
            if (gap >= WheelFilter::kIdle) {
                if (start) startOk();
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
                c = {(float)gap, (float)p, 0};
                blip = gap < WheelFilter::kSame;
                continue;
            }
            if (gap < WheelFilter::kSame) continue;
            if (++moves == 2 && !blip) c.gap = (float)gap;
            if (moves == 3) {
                add(true);
                dir = -dir;
                moves = 0;
                pace.reset();
            }
        }
        ++m.batches;
    }

    // 강도: 0 약 1 보통 2 강
    TurnRule rule(int strength) const {
        static constexpr double kLeak[3] = {.35, .15, 0};  // 2칸짜리 튐 중 통과를 감수할 비율
        // 시작할 때 튐 하나를 통과시키는 것을 몇 ms 의 지연과 같게 볼지
        static constexpr double kCost[3] = {150, 300, 900};
        TurnRule r;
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
        int bad = 0;
        for (int i = 0; i < m.n; ++i) bad += !m.s[i].real;
        if (kLeak[strength] <= 0 || bad < 8 || m.n - bad < 20) return r;
        // 배우지 않은 구간에서의 확률로 문턱을 정한다(5토막 교차 검증).
        // 튐 사례가 적을수록 엄격하고, 쌓일수록 문턱이 낮아진다
        std::vector<double> leak;
        const int kFold = 5;
        for (int f = 0; f < kFold; ++f) {
            TurnRule q;
            fit(q.w, f, kFold);
            for (int i = 0; i < m.n; ++i)
                if (i * kFold / m.n == f && !at(i).real) leak.push_back(q.chance(at(i).c));
        }
        std::sort(leak.rbegin(), leak.rend());
        int allow = (int)(kLeak[strength] * (bad + 2)) - 1;  // (통과 + 1) / (튐 + 2) <= 허용 비율
        if (allow < 0) return r;
        fit(r.w, -1, kFold);
        r.need = std::min(.999, std::max(.6, leak[std::min(allow, bad - 1)] + 1e-6));
        return r;
    }

private:
    static constexpr float kFade = .998f;  // 오래된 시작 기록의 비중을 천천히 줄인다

    void startOk() {
        m.starts = m.starts * kFade + 1;
        for (float& b : m.startBad) b *= kFade;
    }

    // 오래된 순
    const WheelModel::Sample& at(int i) const {
        return m.s[m.n < WheelModel::kCap ? i : (m.next + i) % WheelModel::kCap];
    }

    // L2 로지스틱 회귀, 뉴턴법
    void fit(double* w, int skip, int folds) const {
        double mu[4] = {}, sd[4] = {1, 1, 1, 1}, v[4] = {};
        int cnt = 0;
        auto x = [&](int i, int j) {
            const TurnClue& c = at(i).c;
            return j == 0 ? 1. : TurnRule::ln(j == 1 ? c.before : j == 2 ? c.pace : c.gap);
        };
        auto use = [&](int i) { return skip < 0 || i * folds / m.n != skip; };
        for (int i = 0; i < m.n; ++i)
            if (use(i)) {
                ++cnt;
                for (int j = 1; j < 4; ++j) mu[j] += x(i, j);
            }
        for (int j = 1; j < 4; ++j) {
            mu[j] /= std::max(1, cnt);
            double q = 0;
            for (int i = 0; i < m.n; ++i)
                if (use(i)) q += (x(i, j) - mu[j]) * (x(i, j) - mu[j]);
            sd[j] = std::sqrt(q / std::max(1, cnt)) + 1e-6;
        }
        for (int it = 0; it < 15; ++it) {
            double H[4][5] = {};
            for (int j = 0; j < 4; ++j) {
                double l = j ? 1 : 1e-3;
                H[j][j] = l;
                H[j][4] = -l * v[j];
            }
            for (int i = 0; i < m.n; ++i)
                if (use(i)) {
                    double z[4], u = 0;
                    for (int j = 0; j < 4; ++j) {
                        z[j] = (x(i, j) - mu[j]) / sd[j];
                        u += z[j] * v[j];
                    }
                    double p = 1 / (1 + std::exp(-u)), g = at(i).real - p, h = p * (1 - p);
                    for (int j = 0; j < 4; ++j) {
                        H[j][4] += z[j] * g;
                        for (int k = 0; k < 4; ++k) H[j][k] += h * z[j] * z[k];
                    }
                }
            for (int j = 0; j < 4; ++j)
                for (int r = 0; r < 4; ++r)
                    if (r != j) {
                        double q = H[r][j] / H[j][j];
                        for (int k = j; k < 5; ++k) H[r][k] -= q * H[j][k];
                    }
            for (int j = 0; j < 4; ++j) v[j] += H[j][4] / H[j][j];
        }
        w[0] = v[0];
        for (int j = 1; j < 4; ++j) {
            w[j] = v[j] / sd[j];
            w[0] -= w[j] * mu[j];
        }
    }
};
}  // namespace v5
