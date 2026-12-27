// 마우스 진단: 정해진 동작을 시키고, 그 동작에서 나올 수 없는 신호를
// 세어 맞는 설정을 고른다 (Windows API 와 무관한 순수 로직)
#pragma once
#include "learner.h"
#include "mouse.h"

// ---------- 휠: 한 방향으로만 굴리게 한다. 반대 신호는 모두 튐이다 ----------
struct WheelTest {
    static constexpr int kTicks = 150;  // 한 방향에 세는 칸 수. 두 방향이면 300칸

    struct Tick {
        double t;
        int s;
    };

    std::vector<Tick> v;
    // want: 시킨 방향(+1 위, -1 아래)
    int want;

    explicit WheelTest(int dir = -1) : want(dir) {}

    // false = 반대로 굴리고 있다. 처음부터 다시 센다
    bool add(double t, int s) {
        // 시킨 방향으로 두 칸 이어질 때부터 센다. 방향을 알아차리고 바꾸는 동안의 칸을 튐으로 세지 않기 위해서다
        if (v.empty()) {
            if (s != want) {
                ready_ = false;
                if (++wrong_ < 12) return true;
                wrong_ = 0;
                return false;
            }
            if (!ready_) {
                ready_ = true;
                first_ = t;
                return true;
            }
            v.push_back({first_, s});
            ready_ = false;
            wrong_ = 0;
        }
        if ((int)v.size() < kTicks) v.push_back({t, s});
        if (v.size() < 12 || bad() * 10 <= (int)v.size() * 7) return true;
        v.clear();
        return false;
    }

    int bad() const {
        int n = 0;
        for (auto& k : v) n += k.s != want;
        return n;
    }

    bool done() const { return (int)v.size() >= kTicks; }

    // 이 기준으로 보정했다면 반대로 새어 나갔을 양(칸)
    double leaks(const TurnRule& r) const {
        WheelFilter f;
        f.rule = r;
        double n = 0;
        if (v.empty()) return 0;
        f.onTick(v[0].t - 5000, want);
        for (auto& k : v) {
            if (f.deadline() > 0 && f.deadline() <= k.t) {
                int o = f.onTimeout();
                n += o && o != want;
            }
            FilterAction a = f.onTick(k.t, k.s);
            if ((a.pass ? k.s : a.inject) == -want) n += a.share;
        }
        return n;
    }

private:
    double first_ = 0;
    int wrong_ = 0;
    bool ready_ = false;
};

struct WheelAdvice {
    int ticks = 0, bad = 0, strength = 1;
};

// 강도: '강'은 방향을 바꿀 때 훨씬 늦으므로, '보통'으로는 100칸에
// 3칸 넘게 새고 '강'이면 크게 줄 때만 쓴다. 아니면 '보통'.
static WheelAdvice wheelAdvice(const WheelTest* test, int n, const WheelLearner& learner) {
    WheelAdvice a;
    double normal = 0, strong = 0;
    TurnRule r1 = learner.rule(1), r2 = learner.rule(2);
    for (int i = 0; i < n; ++i) {
        a.ticks += (int)test[i].v.size();
        a.bad += test[i].bad();
        normal += test[i].leaks(r1);
        strong += test[i].leaks(r2);
    }
    a.strength = normal > .03 * a.ticks && strong < .6 * normal ? 2 : 1;
    return a;
}

// ---------- 클릭: 천천히 한 번씩 누르게 한다. 바로 이어진 누름은 고장이다 ----------
struct ClickTest {
    // 누를 횟수. 두 번 눌림이 kEnough 번 나오면 고장이 확실하므로 거기서 마친다
    static constexpr int kClicks = 60, kEnough = 2;
    static constexpr double kNear = 200, kApart = 300;

    // up 0 = 아직 누르고 있음
    struct Press {
        double down, up;
        bool bad;
    };

    std::vector<Press> v;

    void add(double t, bool down) {
        if (down)
            v.push_back({t, 0, false});
        else if (!v.empty() && !v.back().up)
            v.back().up = t;
        judge(t);
    }

    int clicks() const {
        int n = 0;
        for (auto& p : v) n += !p.bad;
        return n;
    }

    int bad() const { return (int)v.size() - clicks(); }

    double worst() const {
        double g = 0;
        for (size_t i = 1; i < v.size(); ++i)
            if (v[i].bad) g = std::max(g, v[i].down - v[i - 1].up);
        return g;
    }

    bool hurried() const {
        size_t n = v.size();
        return n > 2 && !v[n - 1].bad && !v[n - 2].bad && gap(n - 1) < kApart && gap(n - 2) < kApart;
    }

private:
    double gap(size_t i) const { return i && i < v.size() && v[i - 1].up ? v[i].down - v[i - 1].up : 1e9; }

    // 사람이 낼 수 없는 신호는 바로, 애매한 것은 앞뒤로 떨어져 있을 때만 고장으로 본다. 빠르게 연달아 누른 것을
    // 고장으로 세지 않기 위해서다
    void judge(double now) {
        for (size_t i = 1; i < v.size(); ++i) {
            double g = gap(i), len = (v[i].up ? v[i].up : now) - v[i].down, before = v[i - 1].up - v[i - 1].down;
            bool blink = (v[i].up && len < ClickFilter::kBlink) || before < ClickFilter::kBlink;
            v[i].bad = g < kNear && (g < 50 || blink || (gap(i - 1) >= kApart && gap(i + 1) >= kApart));
        }
    }
};

// 다 쟀는지. 마지막으로 뗀 뒤 kApart 만큼 기다려, 그 클릭의 떨림까지 보고 애매한 누름의 판정도 끝난 다음에 마친다
static bool clicksDone(const ClickTest* c, int n, double now) {
    int good = 0, bad = 0;
    for (int i = 0; i < n; ++i) {
        good += c[i].clicks();
        bad += c[i].bad();
        if (!c[i].v.empty() && (!c[i].v.back().up || now - c[i].v.back().up <= ClickTest::kApart)) return false;
    }
    return good >= ClickTest::kClicks || bad >= ClickTest::kEnough;
}

// ---------- 드래그: 누른 채로 있게 한다. 뗐다가 바로 다시 눌린 것은 끊김이다 ----------
struct DragTest {
    // 누르고 있어야 하는 시간(ms), 이 안에 다시 눌리면 끊김
    static constexpr double kNeed = 8000, kBreak = 400;
    double held = 0, last = 0, up = -1e9, worst = 0;
    bool on = false;
    int bad = 0;

    void add(double t, bool down) {
        step(t);
        if (down && !on) {
            if (t - up < kBreak) {
                ++bad;
                worst = std::max(worst, t - up);
            }
        } else if (!down && on)
            up = t;
        on = down;
    }

    void step(double t) {
        if (on && t > last) held += t - last;
        last = t;
    }

    bool done() const { return held >= kNeed; }
};

// 기준 시간: 잰 가장 긴 간격보다 넉넉하게. 짧은 시험이라 더 긴 떨림을 놓쳤을 수 있어 40ms 아래로는 낮추지 않고, 일부러
// 한 더블 클릭까지 막지 않도록 90ms 를 넘기지 않는다
static int clickAdvice(double worst) { return std::min(90, std::max(40, (int)std::ceil(worst * 1.5) + 5)); }

// ---------- 포인터: 손을 떼게 하고(떨림), 천천히 움직이게 한다(튐) ----------
struct StillTest {
    static constexpr double kNeed = 4000;
    double from = 0;
    int moves = 0;
    // reach: 0.25초 안에 움직인 가장 먼 거리(픽셀)
    double sx = 0, sy = 0, reach = 0;

    explicit StillTest(double t = 0) : from(t) {}

    void add(double t, double dx, double dy) {
        if (t < from) return;
        ++moves;
        sx += dx;
        sy += dy;
        if (t - since_ > 250) {
            since_ = t;
            ax_ = ay_ = 0;
        }
        ax_ += dx;
        ay_ += dy;
        reach = std::max(reach, std::hypot(ax_, ay_));
    }

    // 떨림이 아니라 손으로 움직이고 있다
    bool pushed() const { return moves >= 8 && std::hypot(sx, sy) > 60; }

    bool found() const { return moves >= 2; }

    int advice() const { return std::min(10, std::max(2, (int)std::ceil(reach) + 1)); }

private:
    double since_ = -1e9, ax_ = 0, ay_ = 0;
};

struct SpikeTest {
    static constexpr double kNeed = 6000;  // 움직인 시간(ms)
    double moved = 0, last = -1e9;
    PointerFilter f;

    SpikeTest() { f.rule.spike = true; }

    void add(double t, double dx, double dy) {
        if (t - last < 100) moved += t - last;
        last = t;
        f.onMove(t, dx, dy);
    }

    int bad() const { return (int)f.spikes; }

    bool done() const { return moved >= kNeed; }
};

// ---------- 스크롤 속도: 표시한 줄을 가운데에 맞추게 하고, 감도를 올려 가며 걸린 시간을 견준다 ----------
//  느리면 여러 번 굴려야 해서 늦고, 너무 빠르면 지나쳤다 되돌아오느라 늦다. 그 사이에서 가장 빨리 맞춘 감도를 고른다.
//  거리의 단위는 감도 100%, Windows 기본값(3줄)일 때의 한 칸이다
struct SpeedTest {
    // 맞은 것으로 보는 범위(칸), 멈춘 것으로 보는 시간(ms), 감도를 올리는
    // 배율, 재는 가장 빠른 속도(이보다 빠르면 한 칸이 범위를 건너뛴다)
    static constexpr double kBand = 1.6, kRest = 450, kStep = 1.5, kFast = 3.2;
    static constexpr int kLegs = 3, kLevels = 5;

    // took: 먼 곳, 가까운 곳, 중간 거리를 맞추는 데 걸린 시간의 합(ms)
    struct Level {
        double sens, took;
    };

    std::vector<Level> got;
    double pos = 0, target = 20;
    int hits = 0;
    bool over = false;

    explicit SpeedTest(ScrollRule r = {}, double lines = 1) : lines_(lines), top_(std::min(4., kFast / lines)) {
        r.whole = false;
        r.sens = std::min(r.sens, top_);
        gain_.rule = r;
    }

    double sens() const { return gain_.rule.sens; }

    bool fits() const { return std::abs(target - pos) <= kBand; }

    void add(double t, int dir, double notches) {
        if (over) return;
        if (!last_) from_ = t;
        last_ = t;
        pos = std::min(76., std::max(-5., pos - gain_.delta(t, dir, notches) / 120. * lines_));
    }

    // 맞춘 채로 멈췄으면 다음 줄로
    void step(double t) {
        if (over || !last_ || t - last_ < kRest || !fits()) return;
        static const double go[kLegs] = {36, -12, -24};
        // 첫 번째는 연습이라 세지 않는다
        if (hits++) {
            sum_ += last_ - from_;
            ++leg_;
        }
        last_ = 0;
        if (leg_ == kLegs) {
            level();
            leg_ = 0;
        }
        target += go[leg_];
    }

    // 잰 점이 셋 이상이면 로그 감도의 이차식을 맞춰 가장 낮은 곳을 고른다. 한 번 잘못 잰 값에 덜 흔들린다
    double advice() const {
        size_t b = 0, n = got.size();
        if (!n) return sens();
        for (size_t i = 1; i < n; ++i)
            if (got[i].took < got[b].took) b = i;
        double r = got[b].sens;
        if (n >= 3) {
            double a[3][4] = {};
            for (auto& g : got) {
                double x = std::log(g.sens / got[0].sens), v[3] = {1, x, x * x}, y = g.took / got[0].took;
                for (int i = 0; i < 3; ++i) {
                    a[i][3] += v[i] * y;
                    for (int j = 0; j < 3; ++j) a[i][j] += v[i] * v[j];
                }
            }
            for (int i = 0; i < 3; ++i)
                for (int k = 0; k < 3; ++k)
                    if (k != i) {
                        double q = a[k][i] / a[i][i];
                        for (int j = i; j < 4; ++j) a[k][j] -= q * a[i][j];
                    }
            double c1 = a[1][3] / a[1][1], c2 = a[2][3] / a[2][2];
            if (c2 > .01)
                r = got[0].sens *
                    std::exp(std::min(std::log(got.back().sens / got[0].sens), std::max(0., -c1 / (2 * c2))));
        }
        return std::round(r * 20) / 20;
    }

    double best() const {
        double m = 1e300;
        for (auto& g : got) m = std::min(m, g.took);
        return m;
    }

private:
    ScrollGain gain_;
    double lines_, top_, from_ = 0, last_ = 0, sum_ = 0;
    int leg_ = 0, idle_ = 0;

    void level() {
        double was = got.empty() ? 1e300 : best();
        got.push_back({sens(), sum_});
        idle_ = sum_ < was ? 0 : idle_ + 1;
        over = sum_ > 1.1 * was || idle_ >= 2 || (int)got.size() >= kLevels || sens() >= top_ - 1e-9;
        sum_ = 0;
        if (!over) gain_.rule.sens = std::min(top_, sens() * kStep);
    }
};
