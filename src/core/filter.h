// 휠 튐 보정 (Windows API 와 무관한 순수 로직)
//  반대 칸이 왔을 때 몇째 칸에서 진짜 전환으로 볼지를, 이 휠의 반대 칸이 튐이었던 비율(배운 값)로 정한다.
//  멀쩡한 휠에서는 첫 칸부터 그대로 통과하고, 튀는 휠에서는 둘째나 셋째 칸까지 확인한다.
//  신호를 붙잡아 두었다가 늦게 내보내는 일은 없다. 그 자리에서 통과시키거나 버린다.
//  반전 불가 시간과 연속 확인은 WheelScrollFixer 의 방식에서 이어받았다.
//    https://github.com/MeteAvci/WheelScrollFixer  Copyright (c) 2025 Me the Tech, MIT License
//    (전문: src/licenses/wheelscrollfixer.txt)
//  상수의 근거와 측정값은 docs/ALGORITHM.md 에 있다.
#pragma once
#include <algorithm>

// 시간은 모두 ms
namespace wheel {
constexpr double kImpossible = 50;  // 사람은 이보다 빨리 방향을 바꿀 수 없다
constexpr double kPair = 7;  // 이보다 붙어 온 칸은 따로 굴린 칸이 아니다
constexpr double kTwin = 5;  // 천천히 굴리던 중 이보다 붙어 온 칸은 같은 칸이 겹친 것이다
constexpr double kFlood = 1.7;  // 휠이 이 간격으로 이어서 돌 수는 없다
constexpr double kBacklog = .8;  // 마우스의 보고 간격(1ms)보다 짧다: PC 가 바빠 밀렸다가 한꺼번에 온 신호

// 굴리던 빠르기(before)에서 갑자기 붙었는지. 무한 휠도 빨라질 때는 간격이 차츰 줄어든다
inline bool sudden(double before, double gap) { return before >= 20 && before >= 5 * gap; }
}  // namespace wheel

// 강도: 0 약 1 보통 2 강
struct TurnRule {
    // 첫 반대 칸이 튐인 비율이 trust[n] 이하인 휠이면 이어진 n+1 째 반대 칸에서 전환으로 본다. 넷째 칸은 늘 전환이다
    double trust[3] = {.05, .65, 1};
    double idle = 800;  // 이만큼 쉬면 기억한 방향을 잊는다

    static TurnRule of(int strength) {
        static constexpr TurnRule kRule[3] = {{{.15, .9, 1}, 300}, {{.05, .65, 1}, 800}, {{.01, .12, .6}, 800}};
        return kRule[strength];
    }
};

// 휠 하나의 상태. 보정한 결과가 아니라 마우스가 보낸 원래 신호만 보고 배우므로 보정이 스스로를 속이지 않는다
class WheelHealth {
public:
    static constexpr double kNear = 800;  // 이 안에 이어진 칸끼리만 견준다
    static constexpr double kTurns = 40, kTicks = 600;  // 기억하는 길이(전환 수, 칸 수)
    static constexpr double kSure = 5;  // 겹친 칸이 이만큼 보이면 한 칸이 두 번 읽히는 휠로 본다

    // 첫 반대 칸이 튐이었던 것과 진짜 전환이었던 것, 겹친 칸. 오래된 것일수록 가볍게 친다.
    // 처음에는 튀는 휠로 보고, 멀쩡하면 전환을 마흔 번쯤 하는 동안 확인되어 보정이 물러난다
    double bounce = 4, turn = 6, twin = 0;

    double share() const { return bounce / (bounce + turn); }

    bool twins() const { return twin >= kSure; }

    // 저장해 둔 값을 되살린다. 말이 안 되는 값이면 처음 값 그대로 둔다
    void restore(double b, double t, double w) {
        if (!(b >= 0 && t >= 0 && w >= 0 && b + t >= 1 && b + t < 1e3 && w < 1e4)) return;
        bounce = b;
        turn = t;
        twin = w;
    }

    void see(double t, int s, bool fresh = false) {
        const double g = t - last_;
        const bool same = s == prev_;
        twin *= 1 - 1 / kTicks;
        // 앞 칸이 앞뒤로 떨어진 채 혼자 붙어 있었다
        if (pair_ && wheel::sudden(g, g1_)) twin += 1;
        pair_ = same && g > wheel::kBacklog && g < wheel::kTwin && wheel::sudden(g1_, g);
        // 갑자기 쏟아졌다. 사람도 무한 휠도 낼 수 없으므로 한 번이면 충분하다.
        // 다만 앞의 멈춤이 쏟아진 칸을 굴릴 만큼 길었으면, 무선 마우스가 밀린 것을 이어 보낸 것일 수 있다
        if (!same || g >= wheel::kFlood || g <= wheel::kBacklog)
            flood_ = 0;
        else if (flood_)
            twin += ++flood_ == 3 ? kSure : 0;
        else
            flood_ = pair_ && g1_ < 3 * g2_;
        prev_ = s;
        g2_ = g1_;
        g1_ = g;
        last_ = t;

        if (!dir_ || fresh || !(g < kNear)) {
            dir_ = s;
            away_ = 0;
            back_ = false;
        } else if (s != dir_) {
            back_ = false;  // 한 칸씩 번갈아 굴리는 것은 일부러 한 것일 수 있어 튐으로 배우지 않는다
            if (!away_) shaky_ = g < wheel::kImpossible;  // 접점 떨림은 전환과 헷갈리지 않으므로 비율에 넣지 않는다
            if (!away_ || g >= wheel::kPair) ++away_;
            if (away_ < 3) return;
            if (!shaky_) learn(turn);
            dir_ = s;
            away_ = 0;
        } else {
            if (back_) learn(bounce);
            back_ = away_ == 1 && !shaky_;  // 두 칸이면 튐인지 짧은 왕복인지 알 수 없어 배우지 않는다
            away_ = 0;
        }
    }

private:
    int dir_ = 0, prev_ = 0, away_ = 0, flood_ = 0;
    bool back_ = false, shaky_ = false, pair_ = false;
    double last_ = -1e9, g1_ = 1e9, g2_ = 0;  // 마지막 신호와 그 앞의 간격 둘

    void learn(double& what) {
        bounce *= 1 - 1 / kTurns;
        turn *= 1 - 1 / kTurns;
        what += 1;
    }
};

class WheelFilter {
public:
    TurnRule rule;
    WheelHealth health;
    unsigned long long suppressed = 0;  // 튐으로 버린 칸

    void reset() {
        dir_ = 0;
        clear();
    }

    // 휠 한 칸. fresh: 보조키가 바뀌는 등 새 조작이 시작되었다. true = 통과, false = 버림
    bool onTick(double t, int s, bool fresh = false) {
        const double gap = t - last_, step = t - raw_, pace = pace_;
        raw_ = t;
        pace_ = step;
        health.see(t, s, fresh);
        if (!dir_ || fresh || !(gap >= 0 && gap < rule.idle)) return pass(t, s);
        if (s == dir_) {
            const bool shaken = held_ > 0;
            suppressed += held_;  // 가던 방향으로 돌아왔으니 그 사이의 반대 신호는 튐이다
            clear();
            if (!twin(gap, step, pace, shaken)) return pass(t, s);
            ++suppressed;
            ++twins_;
            pace_ = pace;
            return false;
        }
        if (!held_ || step >= wheel::kPair) ++count_;
        if (gap >= wheel::kImpossible && (count_ > 3 || health.share() <= rule.trust[count_ - 1])) return pass(t, s);
        ++held_;
        return false;
    }

private:
    int dir_ = 0;  // 굴리던 방향
    int held_ = 0, count_ = 0;  // 버린 반대 칸, 그중 따로 굴린 것으로 센 칸
    int twins_ = 0;  // 이어서 버린 겹친 칸
    double last_ = -1e9, raw_ = -1e9;  // 마지막으로 통과한 칸, 마지막 신호
    double pace_ = 0;  // 직전 신호까지의 간격 = 굴리던 빠르기

    void clear() { held_ = count_ = 0; }

    bool pass(double t, int s) {
        dir_ = s;
        last_ = t;
        twins_ = 0;
        clear();
        return true;
    }

    // 굴리던 빠르기로는 나올 수 없게 붙어 온 같은 방향 칸인지.
    // shaken: 반대로 갔다가 온 칸이다. 그 왕복이 사람보다 빨랐으면 접점이 떨린 것이고, 없던 칸이 하나 늘어난 것이다
    bool twin(double gap, double step, double pace, bool shaken) const {
        if (step <= wheel::kBacklog) return false;
        if (shaken) return gap < 2 * wheel::kTwin;
        if (!health.twins() || !wheel::sudden(pace, step)) return false;
        return twins_ < 2 ? gap < wheel::kTwin : step < wheel::kFlood && twins_ < 20;
    }
};
