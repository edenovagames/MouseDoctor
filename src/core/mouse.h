// 클릭 / 스크롤 양 / 포인터 보정 (Windows API 와 무관한 순수 로직)
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

enum { BTN_L, BTN_R, BTN_M, BTN_X1, BTN_X2, BTN_COUNT };

// ---------- 클릭: 한 번 눌렀는데 두 번 눌리는 현상(접점 떨림) ----------
//  - 뗀 지 ms 안에 다시 눌린 신호는 버린다. 정상 클릭은 늦추지 않는다.
//  - 눌린 시간이 kBlink 보다 짧으면 사람이 뗀 것이 아니다. 떼는 신호를 ms
//  동안 미루고, 그 사이 다시 눌리면 계속 누른 것으로 잇는다.
//  - drag: kHold 이상 누르고 있었다면(드래그) 떼는 신호를 똑같이 미뤄, 도중에 접점이 끊겨도 놓치지 않게 한다.
// dbl: Windows 의 더블클릭 인정 시간
struct ClickRule {
    bool on = true;
    double ms = 50;
    bool drag = false;
    double dbl = 500;
};

// 뗀 뒤 다시 눌리기까지, 그 두 번째 누름이 이어진 시간(ms)
struct ClickSample {
    int gap = 0, len = 0;
};

class ClickFilter {
public:
    static constexpr double kBlink = 25, kHold = 200;
    // 직접 정할 수 있는 범위. 하한 = 실제 고장 마우스에서 잰 가장 짧은 간격 8ms - 여유 2ms (docs/ALGORITHM.md)
    static constexpr int kMinMs = 6, kMaxMs = 120;

    // UpThenDown: 미뤄 둔 '뗌'을 먼저 보내고 이어서 누름을 보낸다
    enum { Block = 0, Pass = 1, UpThenDown = 2 };

    ClickRule rule;
    // 걸러낸 횟수, 드래그가 끊긴 것으로 보이는 횟수
    unsigned fixed[BTN_COUNT] = {}, broken[BTN_COUNT] = {};

    // 방금 잰 두 번째 누름. fresh 면 호출한 쪽이 가져간다
    ClickSample sample;
    bool fresh = false;

    int onDown(int b, double t) {
        S& x = s_[b];
        double gap = t - x.up;
        x.gap = gap < 500 && x.up - x.raw >= kBlink ? gap : -1;
        x.raw = t;
        if (x.pend) {
            x.pend = false;
            if (t < x.due) {
                ++fixed[b];
                return Block;
            }
            x.down = t;
            return UpThenDown;
        }
        if (rule.on && gap < rule.ms) {
            if (t - x.down <= rule.dbl) {
                x.blocked = true;
                ++fixed[b];
                return Block;
            }
            ++broken[b];  // 오래 누르다 끊긴 것: 더블클릭이 되지 않으니 다시 이어지도록 통과시킨다
        }
        x.down = t;
        return Pass;
    }

    bool onUp(int b, double t) {
        S& x = s_[b];
        x.up = t;
        if (x.gap >= 0) {
            sample = {(int)x.gap, (int)(t - x.raw)};
            fresh = true;
            x.gap = -1;
        }
        if (x.blocked) {
            x.blocked = false;
            return false;
        }
        double len = t - x.down;
        if (rule.on && (len < kBlink || (rule.drag && len >= kHold))) {
            x.pend = true;
            x.due = t + rule.ms;
            return false;
        }
        return true;
    }

    double deadline() const {
        double d = 0;
        for (auto& x : s_)
            if (x.pend && (!d || x.due < d)) d = x.due;
        return d;
    }

    // 미뤄 둔 '뗌' 중 때가 된 버튼 하나. 없으면 -1
    int due(double t) {
        for (int b = 0; b < BTN_COUNT; ++b)
            if (s_[b].pend && t >= s_[b].due) {
                s_[b].pend = false;
                return b;
            }
        return -1;
    }

private:
    struct S {
        double down = -1e9, up = -1e9, raw = -1e9, gap = -1, due = 0;
        bool blocked = false, pend = false;
    } s_[BTN_COUNT];
};

// 실제로 잰 두 번째 누름에서 기준 시간을 정한다. 사람은 kBlink 보다 짧게 눌렀다 뗄 수 없으므로 그런 누름은 고장 신호,
// 나머지는 일부러 한 클릭이다.
//  (놓친 떨림 + 2 x 막아 버린 진짜 클릭)이 가장 적은 값. 기록이 적으면 50ms 근처에 머문다
static double autoClickMs(const std::vector<ClickSample>& v) {
    double best = 50, bestCost = 1e300;
    for (int ms = 25; ms <= 90; ms += 5) {
        double c = 2 * std::abs(std::log(ms / 50.));
        for (auto& k : v) c += k.len < ClickFilter::kBlink ? k.gap >= ms : 2 * (k.gap < ms);
        if (c < bestCost - 1e-9) {
            bestCost = c;
            best = ms;
        }
    }
    return best;
}

// ---------- 스크롤 양: 감도와 가속 ----------
// accel -5(빠르게 굴리면 덜) ~ +5(더), whole: 120 단위로만
struct ScrollRule {
    double sens = 1;
    int accel = 0;
    bool whole = false;
};

class ScrollGain {
public:
    ScrollRule rule;

    bool idle() const { return rule.sens == 1 && rule.accel == 0; }

    // 직전 칸과의 간격(ms). 평균을 내서 배율이 갑자기 뛰지 않게 한다
    double gain(double gap) {
        double g = std::log(std::min(400., std::max(8., gap)));
        ema_ = gap >= 400 ? g : ema_ + .35 * (g - ema_);
        // 초당 8칸 이하 0, 50칸 이상 1
        double x = (std::log(125.) - ema_) / (std::log(125.) - std::log(20.));
        return rule.sens * std::exp(rule.accel / 5. * std::log(3.) * std::min(1., std::max(0., x)));
    }

    // 내보낼 휠 값(120 = 한 칸)
    int delta(double t, int dir, double notches) {
        double gap = t - last_;
        last_ = t;
        if (dir != dir_ || gap > 800) rest_ = 0;
        dir_ = dir;
        rest_ += 120. * notches * gain(gap);
        int unit = rule.whole ? 120 : 1, n = (int)(rest_ / unit + 1e-6) * unit;
        rest_ -= n;
        return dir * n;
    }

private:
    double ema_ = std::log(400.), last_ = -1e9, rest_ = 0;
    int dir_ = 0;
};

// ---------- 포인터: 가만히 둬도 떨림 / 갑자기 멀리 튐 ----------
struct PointerRule {
    bool still = false;
    int px = 3;
    bool spike = false;
};

class PointerFilter {
public:
    PointerRule rule;
    unsigned long long stilled = 0, spikes = 0;

    // true = 통과
    bool onMove(double t, double dx, double dy) {
        double d = std::hypot(dx, dy), gap = t - last_;
        last_ = t;
        if (rule.spike) {
            // 계속 같은 쪽: 진짜 빠른 이동이었다
            if (wait_ && gap < 60 && dx * sx_ + dy * sy_ > 0 && d > .25 * std::hypot(sx_, sy_)) {
                free_ = t + 150;
                --spikes;
            }
            wait_ = false;
            double usual = gap < 100 ? avg_ : 0;
            if (t >= free_ && d > std::max(200., 8 * usual)) {
                wait_ = true;
                sx_ = dx;
                sy_ = dy;
                ++spikes;
                return false;
            }
            avg_ = gap < 100 ? avg_ + .3 * (d - avg_) : d;
        }
        if (rule.still) {
            // 멈춰 있다: 짧은 시간에 px 넘게 움직여야 진짜 이동
            if (t - moved_ > 300) {
                if (t - since_ > 250) {
                    since_ = t;
                    ax_ = ay_ = 0;
                }
                ax_ += dx;
                ay_ += dy;
                if (std::hypot(ax_, ay_) <= rule.px) {
                    ++stilled;
                    return false;
                }
            }
            moved_ = t;
        }
        return true;
    }

private:
    double last_ = -1e9, moved_ = -1e9, since_ = -1e9, ax_ = 0, ay_ = 0, avg_ = 0, sx_ = 0, sy_ = 0, free_ = -1e9;
    bool wait_ = false;
};
