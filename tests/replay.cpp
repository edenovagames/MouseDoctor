// 휠 기록을 시간 순서대로 다시 흘려 잰다.  replay.exe 기록파일...
#include "filter_v131.h"
#include "measure.h"
#include "score.h"

static std::vector<Tick> load(const char* f) {
    std::vector<Tick> r;
    double t, c;
    int s, want;
    FILE* p = fopen(f, "r");
    if (!p) return r;
    while (fscanf(p, "%lf %d %d %lf", &t, &s, &want, &c) == 4) r.push_back({t, s, want, s != want, false, 0});
    fclose(p);
    // 앞뒤가 모두 떨어진 채 5ms 안에 혼자 붙은 칸은 겹친 것이다(근거는 docs/ALGORITHM.md)
    for (size_t i = 2; i + 1 < r.size(); ++i) {
        const double a = r[i - 1].t - r[i - 2].t, g = r[i].t - r[i - 1].t, b = r[i + 1].t - r[i].t, far = std::max(20., 5 * g);
        if (!r[i].bad && r[i].s == r[i - 1].s && g > .4 && g < 5 && a >= far && b >= far) r[i].bad = 3;
    }
    return r;
}

template <class F>
static void one(const char* name, const std::vector<Tick>& v, F f) {
    Sum m[ACTS];
    int back = 0, backOut = 0, twin = 0, twinOut = 0, other = 0;
    double last = -1e9;
    run(
        [&](const Tick& k) {
            const bool pass = f.onTick(k.t, k.s);
            back += k.bad == 1, backOut += k.bad == 1 && pass;
            twin += k.bad == 3, twinOut += k.bad == 3 && pass;
            other += !k.bad && !pass && k.t - last < 5;  // 겹친 것으로 보고 버렸지만 뚜렷하지는 않은 칸
            last = k.t;
            return pass;
        },
        v, m);
    m[0].print(name);
    printf("             반대로 튄 칸 %d 중 %d 샘, 뚜렷한 겹침 %d 중 %d 샘, 그 밖에 5ms 안에 붙어 버린 칸 %d\n", back, backOut, twin, twinOut, other);
}

template <class F>
static void feel(const char* name, const std::vector<Tick>& v, F f) {
    Judge j;
    double last = -1e9;
    for (auto& k : v) {
        feed(f, j, k.t, k.t - last, k.s, k.want);
        last = k.t;
    }
    j.m.print(name);
}

int main(int c, char** a) {
    if (c < 2) return puts("replay.exe data.txt..."), 1;
    const char* old[] = {"1.3.1 약", "1.3.1 보통", "1.3.1 강"};
    const char* now[] = {"새 약", "새 보통", "새 강"};
    for (int i = 1; i < c; ++i) {
        const auto v = load(a[i]);
        int bad = 0;
        for (auto& k : v) bad += k.bad == 1;
        printf("== %s: %zu칸, 반대로 튄 칸 %d\n", a[i], v.size(), bad);
        v131::WheelFilter o[3];
        WheelFilter n[3];
        for (int st = 0; st < 3; ++st) o[st].rule = v131::TurnRule::of(st), n[st].rule = TurnRule::of(st);
        Sum::head();
        for (int st = 0; st < 3; ++st) one(old[st], v, o[st]);
        for (int st = 0; st < 3; ++st) one(now[st], v, n[st]);
        Score::head();
        feel("보정 없음", v, Raw());
        for (int st = 0; st < 3; ++st) feel(old[st], v, o[st]);
        for (int st = 0; st < 3; ++st) feel(now[st], v, n[st]);
        for (auto& k : v) n[1].onTick(k.t, k.s);
        printf("배운 값: 첫 반대 칸이 튐인 비율 %.2f, 겹친 칸 %.1f\n",
            n[1].health.bounce / (n[1].health.bounce + n[1].health.turn), n[1].health.twin);
    }
}
