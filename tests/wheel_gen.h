// 정답을 아는 가상 휠 신호. 손가락의 움직임(정상)을 먼저 만들고 고장을 그 위에 얹는다
//  개발용 세계와 검증용 세계는 손놀림의 모양, 간격 분포, 고장의 시점과 비율이 서로 다르다.
//  상수는 개발용으로만 고르고, 문서에 적는 값은 검증용과 실제 기록으로 잰다.
#pragma once
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

// s 신호, want 사람이 굴린 방향. bad: 0 정상, 1 거꾸로 읽힘, 2 없던 반대 칸이 생김, 3 같은 칸이 겹침
struct Tick {
    double t;
    int s, want, bad;
    bool fresh;
    int act;
};

enum Act { SLOW, READ, LONG, FAST, SPIN, SNAP, WIGGLE, NUDGE, ZOOM, ACTS };
static const char* const kAct[ACTS] = {"한 칸씩 천천히", "읽으며 굴리기", "길게 이어 굴리기", "초고속 굴리기", "무한 휠",
    "순간 방향 전환", "위아래 빠르게 반복", "한 칸씩 위아래(무기, 수치)", "보조키와 함께(줌)"};

// 고장의 비율. 손놀림마다 생기는 것은 확률, dup 은 칸마다
struct Fault {
    double start = 0;  // 손놀림의 첫 칸이 거꾸로 읽힘
    double two = .28;  // 그것이 두 칸 이어질 확률
    double mid = 0;  // 굴리는 도중 거꾸로 읽힘
    double after = 0;  // 멈춘 직후 반대 칸이 생김
    double dup = 0;  // 같은 칸이 겹침
    double chat = 0;  // 접점 떨림: 아주 짧은 반대, 원래 방향 신호가 이어짐
    double burst = 0;  // 같은 방향 신호가 한꺼번에 쏟아짐(손놀림마다)
    double duty = 1;  // 간헐: 고장이 나는 시간의 비율
};

struct World {
    bool val;  // 검증용 세계
    std::mt19937_64 g;
    Fault f;
    double hz = 1000;  // 마우스가 보고하는 빈도
    double air = 0;  // 무선: 다시 보내느라 늦어질 확률
    bool mix[ACTS] = {true, true, true, true, false, true, true, true, true};
    double t = 0;
    int dir = -1;
    bool sick = true;
    std::vector<Tick> out;

    World(bool validation, unsigned long long seed, Fault fault) : val(validation), g(seed * 2654435761u + validation), f(fault) {}

    double u() { return std::uniform_real_distribution<double>()(g); }
    double z() { return std::normal_distribution<double>()(g); }
    double in(double a, double b) { return a + (b - a) * u(); }
    int pick(int a, int b) { return a + (int)(g() % (unsigned)(b - a + 1)); }

    // 한 손놀림의 칸 간격. 가운데가 가장 빠르다
    std::vector<double> stroke(int n, double fastest) {
        std::vector<double> v;
        for (int i = 1; i < n; ++i) {
            double x = n > 2 ? 2. * (i - 1) / (n - 2) - 1 : 0, k;
            if (val)
                k = 1 / std::max(.22, 1 - .8 * std::pow(std::abs(x + .1), 1.6));  // 비대칭 종 모양
            else
                k = 1 + 1.6 * x * x;
            v.push_back(fastest * k * std::exp((val ? .2 : .28) * z()));
        }
        return v;
    }

    void put(double at, int s, int bad, bool fresh, int act) { out.push_back({at, s, dir, bad, fresh, act}); }

    // 한 손놀림을 신호로 바꾼다. 첫 칸은 gap 뒤에 온다
    void play(double gap, const std::vector<double>& gaps, int act, bool fresh = false) {
        const bool on = sick;
        // 쉬었다 시작한 첫 칸이 튀는 일은 드물다(실제 기록 378번 중 6번)
        int wrong = on && u() < f.start * (gap >= 800 ? .15 : 1) ? 1 + (u() < f.two) : 0;
        const bool tight = u() < .55;  // 이어진 튐은 대개 거의 동시에 온다
        t += gap;
        const int n = (int)gaps.size() + 1;
        for (int i = 0; i < n; ++i) {
            if (i) t += gaps[i - 1];
            if (i == 0 && wrong) {
                // 손가락을 옮기며 스친 반대 칸이 먼저 나오고, 진짜 손놀림은 잠시 뒤 시작한다
                put(t, -dir, 1, fresh, act);
                if (wrong > 1) {
                    t += tight ? in(1, 7) : in(15, val ? 90 : 60);
                    put(t, -dir, 1, false, act);
                }
                t += val ? 60 + 190 * std::exp(.5 * z()) : in(60, 420);
                continue;
            }
            const bool w = on && i && u() < f.mid;
            put(t, w ? -dir : dir, w, fresh && !i, act);
            if (on && u() < f.dup) put(t + in(1, val ? 4.5 : 4), dir, 3, false, act);
            if (on && u() < f.chat) {
                double k = t;
                for (int c = pick(1, 3); c--;) {
                    put(k += in(.8, val ? 4 : 3), -dir, 2, false, act);
                    put(k += in(.8, val ? 4 : 3), dir, 3, false, act);
                }
            }
        }
        if (on && u() < f.burst) {
            double k = t;
            for (int c = pick(3, 9); c--;) put(k += in(.8, 1.6), dir, 3, false, act);
        }
        if (on && u() < f.after) {
            double d = val ? 45 + 60 * u() * u() : in(55, 110);
            put(t + d, -dir, 2, false, act);
            t += d;
        }
    }

    // 조작 하나
    void act(int a) {
        if (f.duty < 1 && u() < .05) sick = u() < f.duty;
        double rest = val ? 900 + 2500 * -std::log(1 - u()) : in(900, 7000);
        auto reach = [&] { return val ? 130 + 170 * std::exp(.45 * z()) : in(150, 450); };  // 손가락을 되돌리는 시간
        if (u() < .4) dir = -dir;
        switch (a) {
        case SLOW:
            for (int i = pick(4, 14); i--; rest = in(260, val ? 1300 : 1000)) play(rest, {}, a);
            break;
        case READ:
            for (int i = pick(2, 9); i--; rest = reach()) play(rest, stroke(pick(3, 8), in(11, 24)), a);
            break;
        case LONG:
            for (int i = pick(1, 3); i--; rest = reach()) play(rest, stroke(pick(12, 40), in(14, 32)), a);
            break;
        case FAST:
            for (int i = pick(2, 6); i--; rest = in(90, 200)) play(rest, stroke(pick(8, 16), in(5, 9)), a);
            break;
        case SPIN: {
            std::vector<double> v;
            const double top = in(1.6, 5), slow = val ? 1.012 : 1.02;
            for (double x = in(14, 30); x > top; x *= in(.62, .88)) v.push_back(x);
            for (double x = top; x < 60; x *= slow) v.push_back(x * std::exp(.05 * z()));
            play(rest, v, a);
            break;
        }
        case SNAP:
            for (int i = pick(2, 5); i--; rest = val ? 85 + 110 * std::exp(.5 * z()) : in(95, 420)) {
                play(rest, stroke(pick(3, 9), in(11, 24)), a);
                dir = -dir;
            }
            break;
        case WIGGLE:
            for (int i = pick(5, 12); i--; rest = in(85, val ? 220 : 180)) {
                play(rest, stroke(pick(2, 5), in(12, 25)), a);
                dir = -dir;
            }
            break;
        case NUDGE:
            for (int i = pick(4, 10); i--; rest = in(140, val ? 700 : 600)) {
                play(rest, {}, a);
                dir = -dir;
            }
            break;
        case ZOOM:
            for (int i = pick(2, 4); i--; rest = in(250, 700)) {
                const bool turn = u() < .5;
                if (turn) dir = -dir;
                play(rest, stroke(pick(1, 4), in(30, 70)), a, turn);
            }
            break;
        }
    }

    // 칸 n 개쯤
    std::vector<Tick> make(size_t n) {
        out.clear();
        std::vector<int> can;
        for (int a = 0; a < ACTS; ++a)
            if (mix[a]) can.push_back(a);
        while (out.size() < n) act(can[g() % can.size()]);
        std::stable_sort(out.begin(), out.end(), [](const Tick& a, const Tick& b) { return a.t < b.t; });
        // 마우스가 보고하는 시각으로 맞춘다. 무선은 가끔 늦게 도착한다
        double sent = -1;
        for (auto& k : out) {
            const double each = 1000 / hz, at = std::ceil(k.t / each) * each + (air && u() < air ? std::ceil(in(8, 30) / each) * each : 0);
            sent = std::max(at, sent + each);
            k.t = sent;
        }
        for (auto& k : out) k.t += .08 * u();
        return out;
    }
};

// 고장 유형. 실제 기록(2,760칸)의 튐은 손놀림 시작에 몰려 있고 전환 100번에 튐 80번쯤이다
struct Kind {
    const char* name;
    Fault f;
};

inline std::vector<Kind> kinds() {
    std::vector<Kind> k(11);
    k[0].name = "정상 휠";
    k[1].name = "가끔 튐";
    k[1].f.start = .03;
    k[2].name = "실측 수준 튐";
    k[2].f.start = .12, k[2].f.after = .02, k[2].f.dup = .015;
    k[3].name = "심한 튐";
    k[3].f.start = .25, k[3].f.after = .05, k[3].f.dup = .02;
    k[4].name = "굴리는 도중 튐";
    k[4].f.mid = .03;
    k[5].name = "같은 칸 겹침";
    k[5].f.dup = .05;
    k[6].name = "접점 떨림";
    k[6].f.chat = .06;
    k[7].name = "멈춘 직후 오입력";
    k[7].f.after = .15;
    k[8].name = "신호 폭증";
    k[8].f.burst = .06, k[8].f.dup = .01;
    k[9].name = "간헐적 고장";
    k[9].f.start = .15, k[9].f.dup = .03, k[9].f.chat = .02, k[9].f.duty = .25;
    k[10].name = "복합 고장";
    k[10].f.start = .12, k[10].f.mid = .01, k[10].f.after = .05, k[10].f.dup = .03, k[10].f.chat = .02, k[10].f.burst = .01;
    return k;
}
