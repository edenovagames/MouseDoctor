// 마우스마다 따로 둔 휠 보정 (Windows API 와 무관한 순수 로직)
//  훅에서는 신호를 보낸 마우스를 알 수 없고, 어느 마우스였는지는 판단한 바로 뒤에 Raw Input 이 알려 준다.
//  그래서 방금 쓰던 마우스의 것으로 먼저 판단하고, 주인이 달랐으면 되돌린 뒤 주인의 상태로 다시 판단한다.
#pragma once
#include "filter.h"

class WheelBank {
public:
    static constexpr int kMax = 8;  // 넘치면 가장 오래 쓰지 않은 것을 비운다
    using Key = unsigned long long;  // 0 = 모르는 마우스

    struct Slot {
        Key key = 0;
        double used = -1e9;
        WheelFilter f;
    };

    Slot slot[kMax];
    bool several = false;  // 마우스가 둘 이상 연결되어 있다

    int active() const { return now_; }

    unsigned long long suppressed() const {
        unsigned long long n = gone_;
        for (auto& s : slot) n += s.f.suppressed;
        return n;
    }

    void rule(const TurnRule& r) {
        for (auto& s : slot) s.f.rule = r;
    }

    void reset() {
        for (auto& s : slot) s.f.reset();
        judged_ = false;
    }

    int find(Key k) const {
        for (int i = 0; i < kMax; ++i)
            if (slot[i].key == k) return i;
        return -1;
    }

    // 배운 값을 넣어 자리를 만든다. 이미 있으면 그대로 둔다
    int add(Key k, const WheelHealth& h) {
        int i = find(k);
        if (i >= 0) return i;
        // 빈 자리부터, 없으면 가장 오래 쓰지 않은 자리
        const auto age = [&](int j) { return slot[j].key ? slot[j].used : -1e300; };
        i = now_ ? 0 : 1;
        for (int j = 0; j < kMax; ++j)
            if (j != now_ && age(j) < age(i)) i = j;
        gone_ += slot[i].f.suppressed;
        const TurnRule r = slot[i].f.rule;
        slot[i] = {};
        slot[i].key = k;
        slot[i].f.rule = r;
        slot[i].f.health = h;
        if (judged_ && by_ == i) judged_ = false;
        return i;
    }

    void select(Key k) {
        if (slot[now_].key != k) now_ = add(k, {});
    }

    bool onTick(double t, int s, bool fresh) {
        Slot& x = slot[now_];
        if (several) before_ = x.f;
        x.used = t;
        t_ = t, s_ = s, fresh_ = fresh, by_ = now_, judged_ = several;
        return pass_ = x.f.onTick(t, s, fresh);
    }

    // 방금 칸의 주인은 k 였다. true = 주인의 상태로는 통과였는데 버렸으므로 지금이라도 내보내야 한다
    bool owner(Key k, double t, int s) {
        const bool mine = judged_ && s == s_ && t - t_ < 30;
        judged_ = false;
        const int by = by_;
        const bool wrong = mine && slot[by].key != k;
        if (wrong) slot[by].f = before_;
        select(k);
        if (!wrong) return false;
        slot[now_].used = t_;
        return slot[now_].f.onTick(t_, s_, fresh_) && !pass_;
    }

private:
    int now_ = 0, by_ = 0, s_ = 0;
    bool judged_ = false, fresh_ = false, pass_ = true;
    double t_ = 0;
    WheelFilter before_;
    unsigned long long gone_ = 0;
};
