// 휠 기록을 시간 순서대로 다시 흘려 채점한다.  replay.exe 기록파일
#include "score.h"

struct Rec {
    double t;
    int s, truth;
};

static std::vector<Rec> load(const char* f) {
    std::vector<Rec> r;
    Rec x;
    double c;
    FILE* p = fopen(f, "r");
    if (!p) return r;
    while (fscanf(p, "%lf %d %d %lf", &x.t, &x.s, &x.truth, &c) == 4) r.push_back(x);
    fclose(p);
    return r;
}

template <class F>
static void run(const char* name, const std::vector<Rec>& d, F f) {
    Judge j;
    double last = -1e9;
    for (auto& k : d) {
        feed(f, j, k.t, k.t - last, k.s, k.truth);
        last = k.t;
    }
    j.m.print(name);
}

int main(int c, char** v) {
    if (c < 2) return puts("replay.exe data.txt"), 1;
    auto d = load(v[1]);
    Score::head();
    run("보정 없음", d, Raw());
    const char* name[] = {"약", "보통", "강"};
    for (int st = 0; st < 3; ++st) {
        WheelFilter f;
        f.rule = TurnRule::of(st);
        run(name[st], d, f);
    }
}
