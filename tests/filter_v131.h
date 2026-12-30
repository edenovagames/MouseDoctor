// 1.3.1 까지 쓰던 휠 튐 보정. 새 엔진과 견주는 기준으로만 쓴다
// 휠 튐 보정 (Windows API 와 무관한 순수 로직)
//  WheelScrollFixer 의 판정 방식을 C++ 로 옮긴 것이다.
//    https://github.com/MeteAvci/WheelScrollFixer  Copyright (c) 2025 Me the Tech, MIT License
//    (전문: src/licenses/wheelscrollfixer.txt)
//  굴리던 방향을 기억해 두고 반대 신호를 아래 순서로 거른다.
//    1. 너무 빠른 반전: 사람이 방향을 바꿀 수 없을 만큼 바로 이어진 반대 신호는 버린다.
//    2. 연속 횟수: 반대 신호가 정한 횟수만큼 이어져야 방향이 바뀐 것으로 본다.
//    3. 굴리는 속도: 빠르게 굴리던 중이면 더 여러 번 이어져야 한다.
//    4. 쉬는 시간: 잠시 쉬었으면 기억한 방향을 잊고 첫 칸부터 따라간다.
//  원본에서 바꾼 점과 그 까닭은 docs/ALGORITHM.md 에 있다.
#pragma once
namespace v131 {

struct TurnRule {
    int turns = 2;  // 방향을 바꾸는 데 필요한 연속 반대 신호
    double idle = 800;  // 이만큼 쉬면 기억한 방향을 잊는다(ms)

    // 강도: 0 약 1 보통 2 강
    static TurnRule of(int strength) {
        static constexpr TurnRule kRule[3] = {{2, 300}, {2, 800}, {3, 800}};
        return kRule[strength];
    }
};

class WheelFilter {
public:
    static constexpr double kImpossible = 50;  // 이보다 빠른 반전은 있을 수 없다(ms)
    static constexpr double kVeryFast = 100, kFast = 200;  // 빠르게 굴리던 중으로 보는 간격(ms)

    TurnRule rule;
    unsigned long long suppressed = 0;  // 튐으로 버린 칸

    void reset() {
        dir_ = 0;
        clear();
    }

    // 휠 한 칸. true = 통과, false = 버림
    bool onTick(double t, int s) {
        // 마지막으로 통과한 칸부터 잰다
        const double gap = t - last_;
        if (dir_ && s != dir_) {
            if (gap < kImpossible) {
                ++held_;
                return false;
            }
            if (gap < rule.idle) {
                ++held_;
                if (++opposite_ < rule.turns + (gap < kVeryFast ? 2 : gap < kFast ? 1 : 0)) return false;
            }
        } else
            suppressed += held_;  // 가던 방향으로 돌아왔으니 그 사이의 반대 신호는 튐이다
        dir_ = s;
        last_ = t;
        clear();
        return true;
    }

private:
    int dir_ = 0;  // 굴리던 방향
    int opposite_ = 0;  // 이어진 반대 신호
    int held_ = 0;  // 버렸지만 아직 튐인지 전환인지 모르는 칸
    double last_ = -1e9;

    void clear() { opposite_ = held_ = 0; }
};
}  // namespace v131
