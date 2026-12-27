// 휠 튐 보정 v6 (Windows API 와 무관한 순수 로직)
//  굴리던 중 반대 신호가 오면 튐인지 진짜 전환인지 첫 칸만으로는 알 수 없다. 그래서 둘 중 하나로 정하지 않고 전환일
//  확률 p 를 어림해, 그만큼만 움직인다.
//    움직일 양 x (+ 가던 쪽, - 새 방향) 은 튐일 때의 오차 care(1-x)^2 와 전환일 때의 오차 (1+x)^2 의 기댓값을 가장 작게
//    하는 값이다. 확률이 확실해질수록 저절로 원래 신호와 같아진다: 멀쩡한 마우스에서는 첫 칸부터 거의 그대로 나간다.
//  반대로 3칸 이어지면 전환이 확실하다. 그동안 못 움직인 만큼은 다음 칸들에 kRepay 씩만 얹어 돌려준다. 한꺼번에
//  내보내지 않으므로 순간 가속이 없다. 확률은 learner.h 가 사용 기록에서 배운다.
#pragma once
#include <algorithm>
#include <cmath>

// 반대 신호가 나왔을 때의 단서(ms). 모두 0.8초까지만 본다
struct TurnClue {
    // 반대 신호 직전의 간격, 굴리던 칸 간격의 평균, 그 전 칸의 간격, 손놀림을 시작하기 전에 쉰 시간, 반대 두 칸의 간격
    float before = 0, pace = 0, last = 0, pause = 0, gap = 0;
    int dir = 0;  // 굴리던 방향
};

struct TurnRule {
    static constexpr int N1 = 6, N2 = 4;
    // 첫 반대 칸: 상수, before, pace, last, pause, 방향. 처음 값은 실제 기록에서 구했다
    double one[N1] = {.247, .186, .147, .156, .257, -.214};
    double two[N2] = {2.124, .467, .321, -.278};  // 둘째 반대 칸: 상수, before, pace, gap
    double care = 1;  // 튐을 얼마나 더 꺼릴지
    double three = 0;  // 3칸 이상일 때 필요한 유지 시간(ms)
    double startWait = 80;  // 쉬었다가 반대로 시작할 때 확인하는 시간(ms)

    static double norm(double ms, double mean, double sd) { return (std::log(ms + 3) - mean) / sd; }

    static void see1(const TurnClue& c, double* x) {
        x[0] = 1;
        x[1] = norm(c.before, 5.52, .63);
        x[2] = norm(c.pace, 3.86, .85);
        x[3] = norm(c.last, 4.11, 1.23);
        x[4] = norm(c.pause, 5.81, .49);
        x[5] = c.dir;
    }

    static void see2(const TurnClue& c, double* x) {
        x[0] = 1;
        x[1] = norm(c.before, 5.54, .67);
        x[2] = norm(c.pace, 3.73, .8);
        x[3] = norm(c.gap, 3.61, .96);
    }

    static double chance(const double* w, const double* x, int n) {
        double u = 0;
        for (int i = 0; i < n; ++i) u += w[i] * x[i];
        return 1 / (1 + std::exp(-u));
    }

    double first(const TurnClue& c) const {
        double x[N1];
        see1(c, x);
        return chance(one, x, N1);
    }

    double second(const TurnClue& c) const {
        double x[N2];
        see2(c, x);
        return chance(two, x, N2);
    }
};

// 최근 한 번의 손놀림. 필터와 학습기가 같은 값을 쓰도록 공유한다
struct Stroke {
    static constexpr double kPause = 130, kMax = 800;
    double sum = 0, last = kMax, pause = kMax;
    int n = 0;

    void add(double gap) {
        last = std::min(gap, kMax);
        if (gap < kPause) {
            sum += gap;
            ++n;
        } else {
            pause = last;
            restart();
        }
    }

    void restart() {
        sum = 0;
        n = 0;
    }

    TurnClue clue(double gap, int dir) const {
        return {(float)std::min(gap, kMax), (float)(n ? sum / n : kPause), (float)last, (float)pause, 0, dir};
    }
};

struct FilterAction {
    bool pass = false;  // 지금 들어온 칸을 그 방향으로 통과시킬지
    int inject = 0;  // 대신 내보낼 방향 (-1, 0, +1)
    double share = 1;  // 내보낼 크기(칸)
};

class WheelFilter {
public:
    static constexpr double kSame = 6;  // 이보다 붙은 칸은 한 번의 움직임으로 센다(ms)
    static constexpr double kIdle = 800;  // 이만큼 쉬었으면 새로 시작하는 스크롤(ms)
    static constexpr double kRepay = .25;  // 못 움직인 만큼을 한 칸에 얹어 돌려주는 최대량(칸)
    static constexpr double kMost = 3;  // 돌려줄 양의 한도(칸)

    TurnRule rule;
    // carry: 가던 쪽으로 이어 가는 정도 0 ~ 1. 전환 확률이 60%일 때 이만큼 이어 간다
    double carry = .1;
    unsigned long long suppressed = 0;

    void reset() {
        dir_ = unsure_ = 0;
        owed_ = 0;
        last_ = -1e9;
        stroke_ = {};
        clear();
    }

    double deadline() const { return deadline_; }

    FilterAction onTick(double t, int s) {
        double gap = t - last_;
        last_ = t;
        TurnClue now = stroke_.clue(gap, dir_);
        stroke_.add(gap);
        if (!dir_) dir_ = s;
        if (gap >= kIdle) owed_ = 0;
        if (s == dir_) {
            suppressed += held_;
            if (gap < kIdle && moves_ > (int)blip_) owed_ = std::min(kMost, owed_ + lost());
            clear();
            if (unsure_ && gap >= kSame) --unsure_;
            return go();
        }
        // 쉬었다가 반대로 시작
        if (gap >= kIdle) {
            clear();
            if (rule.startWait <= 0) {
                turn(2, 0);
                return go();
            }
            held_ = moves_ = 1;
            first_ = t;
            deadline_ = t + rule.startWait;
            return {};
        }
        // 확인하는 동안 같은 방향이 한 번 더 왔다
        if (deadline_ > 0) {
            if (gap < kSame) return {};
            turn(1, 1);
            return go();
        }
        // 쉬었다 시작한 방향이 틀렸다: 바로 되돌린다
        if (unsure_ && gap >= kSame) {
            ++suppressed;
            turn(0, 2 * (3 - unsure_));
            return go();
        }

        bool move = !held_ || gap >= kSame;  // 몇 ms 만의 접점 떨림은 칸이 아니다
        if (!held_) {
            first_ = t;
            clue_ = now;
            blip_ = gap < kSame;
        }
        ++held_;
        moves_ += move;
        if (moves_ >= 3 && t - first_ >= rule.three) {
            turn(0, moves_ - 1 - blip_ + sent_);
            return go();
        }
        if (!move || (blip_ && moves_ == 1)) return {};
        if (moves_ == 2) clue_.gap = (float)gap;
        const bool one = moves_ == 1 || blip_;
        const double p = one ? rule.first(clue_) : rule.second(clue_), x = one ? first(p) : second(p);
        if (moves_ == 1) p_ = p;
        sent_ += x;
        return {false, x > 0 ? dir_ : x < 0 ? s : 0, std::abs(x)};
    }

    // 쉬었다가 반대로 시작한 뒤 원래 방향 신호가 없었다: 진짜 새 스크롤이다
    int onTimeout() {
        deadline_ = 0;
        if (!held_) return 0;
        turn(2, 0);
        return dir_;
    }

    // 전환일 확률이 p 일 때 움직일 양. 너무 작은 움직임은 떨림으로 보이므로 내보내지 않는다
    static double amount(double p, double care) {
        const double a = care * (1 - p), x = (a - p) / (a + p);
        return std::abs(x) < .08 ? 0 : x;
    }

    // 첫 칸: 반반에 가까우니 조심한다. 정한 정도의 1.5배보다 더 밀지 않고, 새 방향으로는 아주 확실할 때만 움직인다
    double first(double p) const {
        const double k = rule.care * 1.5 * (1 + carry) / std::max(.02, 1 - carry), x = amount(p, k);
        return x >= 0 ? std::min(1.5 * carry, x) : std::min(0., amount(p, 2 * k));
    }

    // 둘째 칸: 대부분 진짜 전환이므로 덜 조심한다
    double second(double p) const { return std::min(1.5 * carry, amount(p, rule.care * (.8 + carry))); }

private:
    int dir_ = 0, held_ = 0, moves_ = 0;
    int unsure_ = 0;  // 쉬었다 시작한 방향이 확인되기까지 남은 칸
    bool blip_ = false;
    // sent_: 반대 신호가 이어지는 동안 가던 쪽으로 내보낸 합, p_: 첫 반대 칸의 전환 확률, owed_: 돌려줄 양
    double first_ = 0, last_ = -1e9, deadline_ = 0, sent_ = 0, p_ = 0, owed_ = 0;
    TurnClue clue_;
    Stroke stroke_;

    void clear() {
        held_ = moves_ = 0;
        deadline_ = sent_ = 0;
        p_ = .5;
    }

    // 반대 신호가 2칸 안에 끝났을 때 모자란 양. 일부러 한두 칸만 되돌린 것일 수도 있으므로 그 확률을 뺀다(진짜 전환의
    // 5%가 한두 칸이고, 튐은 한 칸 70%, 두 칸 30%라고 본다)
    double lost() const {
        int k = moves_ - blip_;
        double q = .05 * p_, b = (k > 1 ? .3 : .7) * (1 - p_);
        return std::max(0., k * (1 - 2 * q / (q + b)) - sent_);
    }

    void turn(int unsure, double owed) {
        dir_ = -dir_;
        unsure_ = unsure;
        owed_ = std::min(kMost, std::max(0., owed - owed_));
        clear();
        stroke_.restart();
    }

    FilterAction go() {
        double x = std::min(kRepay, owed_);
        owed_ -= x;
        return {true, 0, 1 + x};
    }
};
