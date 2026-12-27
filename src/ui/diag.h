// 마우스 진단 화면: 문제 고르기 -> 하나씩 재기 -> 맞춘 설정 보여 주기. 재는
// 규칙과 설정을 고르는 식은 diagnose.h (ui.h 에 포함되는 파일)
#pragma once
#include "../core/diagnose.h"

enum { D_WHEEL, D_CLICK, D_DRAG, D_PTR, D_SPEED, D_COUNT };

static int g_diag = 0;  // 0 없음 1 고르기 2 재기 3 결과

struct Diag {
    bool want[D_COUNT] = {};
    // fine: 정밀 휠 신호 수
    int cur = 0, phase = 0, tries = 0, fine = 0;
    // hold: 다 잰 뒤 잠깐 멈춰 보여 주는 끝 시각
    double hold = 0, hintTo = 0;
    const wchar_t* hint = L"";
    unsigned wheelAt = 0, btnAt = 0, moveAt = 0;  // 여기까지 읽었음
    WheelTest wheel[2];
    ClickTest click[BTN_COUNT];
    DragTest drag;
    StillTest still;
    SpikeTest spike;
    SpeedTest speed;
    // seen: 화면에 보이는 문서 위치(부드럽게 따라간다)
    double seen = 0, seenAt = 0;
    // marks: 끊기거나 떨린 칸
    std::vector<int> marks;

    struct Result {
        std::wstring what, set;
        bool found = false;
    } res[D_COUNT];

    bool changed = false, woke = false, undone = false;
    // before: 되돌릴 설정, next: 맞춰 가는 중인 설정
    Settings before, next;
    int strength = 1, nextStrength = 1;
    bool enabled = true;
};

static Diag g_exam;
static void repaint(HWND w, RF r);

// 재는 동안 화면에 보일 것. 달라졌을 때만 다시 그린다
struct DiagView {
    const wchar_t *head = L"", *sub = L"", *unit = L"";
    // seg: 0 아직 1 정상 2 고장
    std::vector<char> seg;
    int arrow = 0, big = -1;
    std::wstring note;
    // tone: 0 보통 1 고장 2 끝남
    int tone = 0;

    bool operator==(const DiagView& o) const {
        return head == o.head && unit == o.unit && seg == o.seg && arrow == o.arrow && big == o.big && note == o.note &&
               tone == o.tone;
    }
};

static DiagView g_dv;
static const wchar_t* const kIssue[D_COUNT][3] = {{L"\uE895", L"스크롤이 반대로 튑니다", L"휠 튐"},
    {L"\uE8B0", L"한 번 눌렀는데 두 번 눌립니다", L"더블 클릭"}, {L"\uE7C9", L"끌어 옮기다가 놓칩니다", L"드래그 끊김"},
    {L"\uE7C2", L"포인터가 떨리거나 갑자기 튑니다", L"포인터 떨림"},
    {L"\uE8CB", L"스크롤 속도가 느립니다", L"스크롤 속도"}};
static const wchar_t* const kIssueBody[D_COUNT] = {L"아래로 굴렸는데 순간 위로 올라갑니다.",
    L"파일을 한 번 눌렀는데 열립니다.", L"누르고 있는데 중간에 떨어집니다.",
    L"가만히 두어도 움직이거나 엉뚱한 곳으로 갑니다.", L"원하는 곳까지 여러 번 굴려야 합니다."};
// kSpeedBox: 스크롤 속도를 잴 때 보이는 문서
static const RF kDiagBox = {150, 62, 730, 558}, kSpeedBox = {270, 172, 610, 432};

// 검사용: 지금 단계
static void diagTrace() {
    if (g_test) {
        setDword(L"DiagAt", g_diag == 2 ? g_exam.cur * 10 + g_exam.phase : 0);
        setDword(L"DiagStep", g_diag);
    }
}

static void diagSkipEvents() {
    g_exam.wheelAt = g_head;
    g_exam.btnAt = g_btnHead;
    g_exam.moveAt = g_moveHead;
}

static void diagPhase(int phase) {
    double t = nowMs();
    g_exam.phase = phase;
    g_exam.hold = g_exam.hintTo = 0;
    g_exam.tries = 0;
    g_exam.marks.clear();
    diagSkipEvents();
    g_watch = g_exam.cur == D_PTR;
    if (g_exam.cur == D_WHEEL)
        g_exam.wheel[phase] = WheelTest(phase ? 1 : -1);
    else if (g_exam.cur == D_CLICK)
        for (auto& c : g_exam.click) c = {};
    else if (g_exam.cur == D_DRAG)
        g_exam.drag = {};
    else if (g_exam.cur == D_SPEED) {
        UINT n = 3;
        SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &n, 0);
        g_exam.speed =
            SpeedTest(g_exam.before.scroll, n && n != WHEEL_PAGESCROLL ? std::min(3., std::max(1 / 3., n / 3.)) : 1);
        g_exam.seen = 0;
        g_exam.seenAt = t;
        g_exam.fine = 0;
    } else if (phase)
        g_exam.spike = {};
    else
        g_exam.still = StillTest(t + 2000);
    diagTrace();
}

static double diagWorst() {
    double w = 0;
    for (auto& c : g_exam.click) w = std::max(w, c.worst());
    return w;
}

// 방금 잰 문제의 결과를 정한다. 설정은 모두 잰 뒤 한꺼번에 바꾼다
static void diagJudge(bool skipped) {
    auto& r = g_exam.res[g_exam.cur];
    Settings& c = g_exam.next;
    r = {};
    if (skipped) {
        r.what = L"건너뛰었습니다.";
        r.set = L"설정을 그대로 둡니다.";
        return;
    }
    if (g_exam.cur == D_WHEEL) {
        WheelAdvice a = wheelAdvice(g_exam.wheel, 2);
        if (g_exam.fine > a.ticks / 2) {
            r.what = L"아주 잘게 신호를 보내는 휠입니다.";
            r.set = L"이런 휠에는 휠 튐 보정이 적용되지 않습니다.";
            return;
        }
        r.found = a.bad > 0;
        if (!r.found) {
            r.what = say(L"%d칸을 굴리는 동안 튀지 않았습니다.", a.ticks);
            r.set = L"휠 튐 보정을 지금 설정대로 계속합니다.";
            return;
        }
        r.what = say(L"%d칸 중 %d칸이 반대로 튀었습니다.", a.ticks, a.bad);
        r.set = c.manual ? std::wstring(L"'직접 전환'을 그대로 씁니다.")
                         : say(a.bad * 10 >= a.ticks ? L"보정 강도 '%s'. 그래도 튀면 '직접 전환'을 써 보세요."
                                                     : L"보정 강도 '%s'",
                               T(a.strength == 2 ? L"강" : L"보통"));
        g_exam.nextStrength = a.strength;
    } else if (g_exam.cur == D_CLICK) {
        int n = 0, bad = 0;
        for (auto& k : g_exam.click) {
            n += k.clicks();
            bad += k.bad();
        }
        c.click.on = true;
        r.found = bad > 0;
        if (!bad) {
            r.what = say(L"%d번 모두 한 번씩만 눌렸습니다.", n);
            r.set = L"더블 클릭 방지를 지금 기준 시간으로 계속합니다.";
            return;
        }
        c.clickAuto = false;
        c.clickMs = clickAdvice(diagWorst());
        r.what = say(L"%d번 누르는 동안 %d번이 두 번 눌렸습니다.", n, bad);
        r.set = say(diagWorst() >= 90 ? L"기준 시간 %.3f초. 간격이 길어 일부는 남을 수 있습니다." : L"기준 시간 %.3f초",
            c.clickMs / 1000.);
    } else if (g_exam.cur == D_DRAG) {
        c.click.on = c.click.drag = true;
        r.found = g_exam.drag.bad > 0;
        if (!r.found) {
            r.what = L"8초 동안 끊기지 않았습니다.";
            r.set = L"가끔 끊길 때를 위해 드래그 끊김 방지를 켜 둡니다.";
            return;
        }
        int need = clickAdvice(g_exam.drag.worst),
            now = g_exam.res[D_CLICK].found ? c.clickMs : (int)std::lround(c.click.ms);
        if (need > now) {
            c.clickAuto = false;
            c.clickMs = need;
            now = need;
        }
        r.what = say(L"8초 동안 %d번 끊겼습니다.", g_exam.drag.bad);
        r.set = say(g_exam.drag.worst >= 90 ? L"드래그 끊김 방지 켜짐, 기준 시간 %.3f초. 일부는 남을 수 있습니다."
                                            : L"드래그 끊김 방지 켜짐, 기준 시간 %.3f초",
            now / 1000.);
    } else if (g_exam.cur == D_SPEED) {
        const SpeedTest& s = g_exam.speed;
        double was = g_exam.before.scroll.sens, now = std::max(was, s.advice());
        int a = (int)std::lround(was * 100), b = (int)std::lround(now * 100);
        if (g_exam.fine > 20) {
            r.what = L"아주 잘게 신호를 보내는 휠입니다.";
            r.set = L"이런 휠에는 스크롤 속도 설정이 적용되지 않습니다.";
            return;
        }
        r.found = b > a;
        if (!r.found) {
            r.what = L"지금 속도에서 가장 빨리 맞췄습니다.";
            r.set = say(L"스크롤 감도 %d%%를 그대로 둡니다.", a);
            return;
        }
        c.scroll.sens = now;
        r.what = say(L"한 번 맞추는 데 %.1f초에서 %.1f초로 줄었습니다.", s.got[0].took / 3000, s.best() / 3000);
        r.set = say(L"스크롤 감도 %d%% \u2192 %d%%", a, b);
    } else {
        bool s = g_exam.still.found(), k = g_exam.spike.bad() > 0;
        r.found = s || k;
        int px = g_exam.still.advice();
        if (s) {
            c.ptr.still = true;
            c.ptr.px = px;
        }
        if (k) c.ptr.spike = true;
        r.what = s && k ? say(L"멈춘 포인터가 떨렸고, 움직일 때 %d번 튀었습니다.", g_exam.spike.bad())
                 : s    ? say(L"멈춘 포인터가 %.0f픽셀까지 떨렸습니다.", g_exam.still.reach)
                 : k    ? say(L"천천히 움직일 때 %d번 튀었습니다.", g_exam.spike.bad())
                        : L"떨리거나 튀지 않았습니다.";
        r.set = s && k ? say(L"떨림 보정 %d픽셀, 순간 튐 보정 켜짐", px)
                : s    ? say(L"멈춘 포인터 떨림 보정 %d픽셀", px)
                : k    ? L"포인터 순간 튐 보정 켜짐"
                       : L"포인터 설정을 그대로 둡니다.";
    }
}

static bool sameSettings(const Settings& a, const Settings& b) {
    return a.click.on == b.click.on && a.click.drag == b.click.drag && a.clickAuto == b.clickAuto &&
           a.clickMs == b.clickMs && a.scroll.sens == b.scroll.sens && a.ptr.still == b.ptr.still &&
           a.ptr.px == b.ptr.px && a.ptr.spike == b.ptr.spike;
}

static void setDiag(int step) {
    g_diag = step;
    // 재는 동안은 위아래로 굴려야 하므로 직접 전환을 쉰다
    if (const int p = step ? g_pause | PAUSE_DIAG : g_pause & ~PAUSE_DIAG; p != g_pause) {
        g_pause = p;
        applySettings();
    }
    g_watch = false;
    g_hot = g_down = 0;
    g_focusVis = false;
    g_focus = step == 1 ? ID_DIAGGO : step == 2 ? ID_DIAGSKIP : step == 3 ? ID_DIAGDONE : 0;
    g_dv = {};
    diagTrace();
    InvalidateRect(g_wnd, nullptr, FALSE);
}

static void diagOpen(bool undone = false) {
    Diag d;
    if (undone)
        for (int i = 0; i < D_COUNT; ++i) d.want[i] = g_exam.want[i];
    d.undone = undone;
    g_exam = d;
    setDiag(1);
}

static void diagRestore() {
    g_settings = g_exam.before;
    g_strength = g_exam.strength;
    g_enabled = g_exam.enabled;
}

// 재는 도중에 그만두면 아무것도 바꾸지 않는다
static void diagEnd() {
    setDword(L"DiagSeen", 1);
    setDword(L"DiagDue", 0);
    setDiag(0);
}

// 고른 문제 중 from 번부터 다음 것으로. 더 없으면 결과
static void diagNext(int from) {
    int i = from;
    while (i < D_COUNT && !g_exam.want[i]) ++i;
    if (i < D_COUNT) {
        g_exam.cur = i;
        setDiag(2);
        diagPhase(0);
        return;
    }
    g_settings = g_exam.next;
    g_strength = g_exam.nextStrength;
    bool found = false;
    for (int k = 0; k < D_SPEED; ++k) found |= g_exam.want[k] && g_exam.res[k].found;
    g_exam.woke = found && !g_enabled;
    if (g_exam.woke) g_enabled = true;
    g_exam.changed = g_exam.woke || g_strength != g_exam.strength || !sameSettings(g_settings, g_exam.before);
    applySettings();
    setDword(L"DiagSeen", 1);
    setDword(L"DiagDue", 0);
    saveAll();
    setDiag(3);
    trayUpdate();
}

// true = 처리함
static bool diagCommand(int id) {
    if (id == ID_DIAG) {
        diagOpen();
        return true;
    }
    if (!g_diag) return false;
    if (id >= ID_ISSUE0 && id < ID_ISSUE0 + D_COUNT) {
        g_exam.want[id - ID_ISSUE0] = !g_exam.want[id - ID_ISSUE0];
        InvalidateRect(g_wnd, nullptr, FALSE);
        return true;
    }
    switch (id) {
    case ID_DIAGQUIT: diagEnd(); return true;
    case ID_DIAGGO: {
        bool any = false;
        for (bool b : g_exam.want) any |= b;
        if (!any || g_diag != 1) return true;
        g_exam.before = g_exam.next = g_settings;
        g_exam.strength = g_exam.nextStrength = g_strength;
        g_exam.enabled = g_enabled;
        diagNext(0);
        return true;
    }
    case ID_DIAGSKIP:
        if (g_diag == 2) {
            diagJudge(true);
            diagNext(g_exam.cur + 1);
        }
        return true;
    case ID_DIAGUNDO:
        if (g_diag == 3) {
            diagRestore();
            applySettings();
            saveAll();
            diagOpen(true);
            trayUpdate();
        }
        return true;
    case ID_DIAGDONE:
        diagEnd();
        refreshUi();
        return true;
    }
    return false;
}

static DiagView diagView() {
    DiagView v;
    Diag& d = g_exam;
    double t = nowMs();
    auto part = [&](int n, double f) {
        v.seg.assign(n, 0);
        int k = std::min(n, std::max(0, (int)(n * f + 1e-6)));
        for (int i = 0; i < k; ++i) v.seg[i] = 1;
        for (int m : d.marks)
            if (m >= 0 && m < n) v.seg[m] = 2;
    };
    if (d.cur == D_WHEEL) {
        // 눈금 하나가 each 칸. 그중 하나라도 튀면 빨갛다
        auto& w = d.wheel[d.phase];
        v.head = d.phase ? L"이번에는 위로 계속 굴려 주세요" : L"휠을 아래로 계속 굴려 주세요";
        v.sub = L"평소처럼 굴리면 됩니다. 반대로 튀는 신호를 셉니다.";
        v.arrow = w.want;
        v.seg.assign(50, 0);
        const int each = WheelTest::kTicks / 50;
        int n = (int)w.v.size();
        v.big = WheelTest::kTicks - n;
        for (int i = 0; i < n; ++i) {
            char& g = v.seg[i / each];
            if (w.v[i].s != w.want)
                g = 2;
            else if (!g && (i + 1) % each == 0)
                g = 1;
        }
        v.note = say(L"반대로 튄 신호 %d번", w.bad());
        v.tone = w.bad() > 0;
    } else if (d.cur == D_CLICK) {
        std::vector<ClickTest::Press> a;
        int bad = 0;
        for (auto& c : d.click) {
            a.insert(a.end(), c.v.begin(), c.v.end());
            bad += c.bad();
        }
        std::sort(a.begin(), a.end(), [](auto& x, auto& y) { return x.down < y.down; });
        for (auto& p : a)
            if (!p.bad)
                v.seg.push_back(1);
            else if (!v.seg.empty())
                v.seg.back() = 2;
        int n = std::min(ClickTest::kClicks, (int)v.seg.size());
        v.seg.resize(ClickTest::kClicks, 0);
        v.head = L"천천히 한 번씩 눌러 주세요";
        v.sub = L"두 번 눌리는 버튼을 1초에 한 번쯤 누르세요. 증상이 2번 나오면 바로 끝납니다.";
        v.big = ClickTest::kClicks - n;
        v.unit = L"번 남음";
        v.note = say(L"두 번 눌림 %d번", bad);
        v.tone = bad > 0;
    } else if (d.cur == D_DRAG) {
        v.head = L"왼쪽 버튼을 누른 채로 계세요";
        v.sub = L"이 창 안에서 누른 채 마우스를 천천히 움직이세요.";
        part(40, d.drag.held / DragTest::kNeed);
        v.big = (int)std::ceil(std::max(0., DragTest::kNeed - d.drag.held) / 1000);
        v.unit = d.drag.on ? L"초 남음" : L"초 더 누르기";
        v.note = say(L"끊김 %d번", d.drag.bad);
        v.tone = d.drag.bad > 0;
    } else if (d.cur == D_SPEED) {
        v.head = L"초록 줄을 가운데 칸에 맞춰 주세요";
        v.sub = L"평소처럼 굴려 맞추고 잠깐 멈추세요. 가장 빨리 맞추는 속도를 찾습니다.";
        v.big = d.speed.hits;
        v.note = d.speed.hits ? say(L"%d번 맞췄습니다", d.speed.hits) : L"처음 한 번은 연습입니다";
    } else if (!d.phase) {
        double el = t - d.still.from;
        v.head = L"마우스에서 손을 떼 주세요";
        v.sub = L"가만히 둔 포인터가 떨리는지 봅니다.";
        part(40, el / StillTest::kNeed);
        v.big = (int)std::ceil((el < 0 ? -el : std::max(0., StillTest::kNeed - el)) / 1000);
        v.unit = el < 0 ? L"초 뒤 시작" : L"초 남음";
        v.note = d.still.found() ? say(L"떨림 %.0f픽셀", d.still.reach) : L"떨림 없음";
        v.tone = d.still.found();
    } else {
        v.head = L"마우스를 천천히 움직여 주세요";
        v.sub = L"포인터가 갑자기 멀리 튀는지 봅니다.";
        part(40, d.spike.moved / SpikeTest::kNeed);
        v.big = (int)std::ceil(std::max(0., SpikeTest::kNeed - d.spike.moved) / 1000);
        v.unit = L"초 남음";
        v.note = say(L"튐 %d번", d.spike.bad());
        v.tone = d.spike.bad() > 0;
    }
    if (d.hold) {
        v.note = d.cur == D_CLICK && v.big > 0 ? L"증상을 확인했습니다" : L"다 쟀습니다";
        v.tone = 2;
    } else if (t < d.hintTo) {
        v.note = d.hint;
        v.tone = 1;
    }
    return v;
}

// 새 신호를 읽고, 다 쟀으면 다음으로 넘어간다
static void diagTick() {
    if (g_diag != 2) return;
    Diag& d = g_exam;
    double t = nowMs();
    if (d.hold) {
        diagSkipEvents();
        if (t >= d.hold) {
            if ((d.cur == D_WHEEL || d.cur == D_PTR) && !d.phase)
                diagPhase(1);
            else {
                diagJudge(false);
                diagNext(d.cur + 1);
                return;
            }
        }
    } else {
        auto hint = [&](const wchar_t* s) {
            d.hint = s;
            d.hintTo = t + 2500;
        };
        bool done = false;
        unsigned h;
        if (d.cur == D_WHEEL) {
            auto& w = d.wheel[d.phase];
            for (h = g_head.load(std::memory_order_acquire), d.wheelAt = std::max(d.wheelAt, h > kRing ? h - kRing : 0);
                d.wheelAt != h; ++d.wheelAt) {
                Ev e = g_ring[d.wheelAt % kRing];
                if (!e.in || w.done()) continue;
                d.fine += e.fine;
                if (!w.add(e.t, e.in))
                    hint(d.phase ? L"반대로 굴리고 있습니다. 위로 굴려 주세요."
                                 : L"반대로 굴리고 있습니다. 아래로 굴려 주세요.");
            }
            done = w.done();
        } else if (d.cur == D_CLICK || d.cur == D_DRAG) {
            for (h = g_btnHead.load(std::memory_order_acquire),
                d.btnAt = std::max(d.btnAt, h > kBtnRing ? h - kBtnRing : 0);
                d.btnAt != h; ++d.btnAt) {
                BtnEv e = g_btnRing[d.btnAt % kBtnRing];
                if (d.cur == D_CLICK) {
                    d.click[e.b].add(e.t, e.down);
                    if (d.click[e.b].hurried()) hint(L"조금 더 천천히 눌러 주세요.");
                } else if (e.b == BTN_L) {
                    int was = d.drag.bad;
                    d.drag.add(e.t, e.down);
                    if (d.drag.bad > was) d.marks.push_back((int)(d.drag.held / DragTest::kNeed * 40));
                }
            }
            if (d.cur == D_DRAG) {
                d.drag.step(t);
                done = d.drag.done();
            } else
                done = clicksDone(d.click, BTN_COUNT, t);
        } else if (d.cur == D_SPEED) {
            // 튐 보정을 거친 양으로 잰다
            for (h = g_head.load(std::memory_order_acquire), d.wheelAt = std::max(d.wheelAt, h > kRing ? h - kRing : 0);
                d.wheelAt != h; ++d.wheelAt) {
                Ev e = g_ring[d.wheelAt % kRing];
                if (e.in && e.fine) {
                    ++d.fine;
                    continue;
                }
                if (e.out) {
                    d.speed.step(e.t);
                    d.speed.add(e.t, e.out > 0 ? 1 : -1, std::abs(e.out) * e.size);
                }
            }
            d.speed.step(t);
            done = d.speed.over || d.fine > 20;
            if (g_test) {
                setDword(L"SpeedSens", (DWORD)std::lround(d.speed.sens() * 100));
                setDword(L"SpeedAway", (DWORD)std::lround((d.speed.target - d.speed.pos + 100) * 100));
            }
        } else {
            for (h = g_moveHead.load(std::memory_order_acquire),
                d.moveAt = std::max(d.moveAt, h > kMoveRing ? h - kMoveRing : 0);
                d.moveAt != h; ++d.moveAt) {
                MoveEv e = g_moveRing[d.moveAt % kMoveRing];
                if (d.phase) {
                    int was = d.spike.bad();
                    d.spike.add(e.t, e.dx, e.dy);
                    if (d.spike.bad() > was) d.marks.push_back((int)(d.spike.moved / SpikeTest::kNeed * 40));
                } else {
                    d.still.add(e.t, e.dx, e.dy);
                    if (e.t >= d.still.from) d.marks.push_back((int)((e.t - d.still.from) / StillTest::kNeed * 40));
                }
            }
            if (d.marks.size() > 200) {
                std::sort(d.marks.begin(), d.marks.end());
                d.marks.erase(std::unique(d.marks.begin(), d.marks.end()), d.marks.end());
            }
            if (!d.phase && d.still.pushed() && d.tries < 3) {
                ++d.tries;
                d.still = StillTest(t + 2000);
                d.marks.clear();
                hint(L"마우스가 움직여서 다시 잽니다.");
            }
            done = d.phase ? d.spike.done() : t >= d.still.from + StillTest::kNeed;
        }
        if (done) {
            d.hold = t + 1000;
            d.hintTo = 0;
        }
    }
    if (!(diagView() == g_dv))
        repaint(g_wnd, {kDiagBox.left + 20, kDiagBox.top + 16, kDiagBox.right - 20, kDiagBox.bottom - 66});
}

// 문서를 부드럽게 옮긴다. true = 다시 그려야 함
static bool speedMoved() {
    Diag& d = g_exam;
    double t = nowMs(), f = motionOn() ? 1 - std::exp(-(t - d.seenAt) / 45) : 1, was = d.seen;
    d.seenAt = t;
    d.seen += (d.speed.pos - d.seen) * f;
    if (std::abs(d.speed.pos - d.seen) < .01) d.seen = d.speed.pos;
    return d.seen != was;
}

// 글줄이 흐르는 문서와 가운데 칸
static void speedDraw() {
    const Diag& d = g_exam;
    RF b = kSpeedBox;
    const float cy = (b.top + b.bottom) / 2, u = 25, band = (float)SpeedTest::kBand * u;
    const bool in = std::abs(d.speed.target - d.seen) <= SpeedTest::kBand;
    g_busy = true;
    fill(b, 12, P.inset);
    g_target->PushAxisAlignedClip({b.left + 1, b.top + 4, b.right - 1, b.bottom - 4}, D2D1_ANTIALIAS_MODE_ALIASED);
    auto Y = [&](double v) { return cy + (float)(v - d.seen) * u; };
    for (int i = (int)std::floor(d.seen - 6); i <= d.seen + 6; ++i) {
        unsigned k = (unsigned)(i + 50) * 2654435761u >> 24;
        float y = Y(i);
        if (std::abs(i - d.speed.target) < .5) continue;
        fill(box(b.left + 24, y - 4, i % 7 ? 170.f + k * .45f : 110.f, 8), 4,
            i % 7 ? mix(P.line, P.sub, .12f) : mix(P.line, P.sub, .55f));
    }
    {
        float y = Y(d.speed.target);
        glow(box(b.left + 24, y - 6, b.right - b.left - 48, 12), 6, P.tint);
    }
    g_target->PopAxisAlignedClip();
    stroke(b, 12, P.line);
    RF q = {b.left + 10, cy - band, b.right - 10, cy + band};
    if (in)
        neon(q, 10, P.tint, .8f);
    else
        stroke(q, 10, P.sub, 1.5f);
    float away = (float)(d.speed.target - d.seen) * u;
    if (std::abs(away) > (b.bottom - b.top) / 2) {
        bool up = away < 0;
        float y = up ? b.top + 26 : b.bottom - 26;
        dot(b.right - 34, y, 17, P.card, .9f);
        arrow(b.right - 34, y, 18, up, P.tint, 3);
    }
}

static void diagDraw() {
    g_hits.clear();
    dim();
    RF r = kDiagBox;
    glass(r, r, 16);
    neon(r, 16, P.tint, .55f);
    const float x = r.left + 36, w = 508, by = r.bottom - 62;
    auto left = [&](int id, const wchar_t* s) { button(id, {x, by, x + 96, by + 36}, s); };
    auto right = [&](int id, const wchar_t* s) { button(id, {r.right - 146, by, r.right - 36, by + 36}, s, 1); };
    if (g_diag == 1) {
        text(L"어떤 문제가 있나요?", {x, r.top + 30, r.right, r.bottom}, 22, 700, P.text);
        text(g_exam.undone ? L"이전 설정으로 되돌렸습니다. 다시 잴 수도 있습니다."
                           : L"해당하는 것을 모두 고르세요. 하나씩 재 보고 맞는 설정을 찾아 드립니다.",
            {x, r.top + 64, r.right - 36, r.bottom}, 13, 400, P.sub);
        bool any = false;
        for (int i = 0; i < D_COUNT; ++i) {
            RF q = box(x, r.top + 100 + i * 64.f, w, 56);
            int id = ID_ISSUE0 + i;
            float s = anim(2000 + id, g_exam.want[i]), h = anim(1000 + id, g_hot == id);
            any |= g_exam.want[i];
            fill(q, 12, mix(P.inset, P.sub, h * .1f));
            if (s > 0) fill(q, 12, P.accent, .1f * s);
            stroke(q, 12, P.line);
            neon(q, 12, P.tint, s);
            text(kIssue[i][0], {q.left + 14, q.top, q.left + 54, q.bottom}, 20, 400, mix(P.sub, P.tint, s),
                CENTER | VMID | ICON);
            text(kIssue[i][1], {q.left + 66, q.top + 8, q.right - 60, q.bottom}, 15, 600, P.text);
            text(kIssueBody[i], {q.left + 66, q.top + 30, q.right - 60, q.bottom}, 12.5f, 400, P.sub);
            checkbox(box(q.right - 44, q.top + 16, 24, 24), s);
            hit(id, q);
            ring(id, q, 12);
        }
        left(ID_DIAGQUIT, L"나중에");
        RF b = {r.right - 146, by, r.right - 36, by + 36};
        if (any)
            right(ID_DIAGGO, L"진단 시작");
        else {
            fill(b, 8, P.inset);
            stroke(b, 8, P.line);
            text(L"진단 시작", b, 13.5f, 600, P.sub, CENTER | VMID);
        }
    } else if (g_diag == 2) {
        int n = 0, k = 0;
        for (int i = 0; i < D_COUNT; ++i)
            if (g_exam.want[i]) {
                ++n;
                if (i <= g_exam.cur) ++k;
            }
        g_dv = diagView();
        const DiagView& v = g_dv;
        text(say(L"%d / %d   %s", k, n, T(kIssue[g_exam.cur][2])).c_str(), {x, r.top + 24, r.right, r.bottom}, 12.5f,
            600, P.tint);
        text(v.head, {x, r.top + 46, r.right - 20, r.bottom}, 22, 700, P.text);
        text(v.sub, {x, r.top + 80, r.right - 36, r.bottom}, 13, 400, P.sub);
        const float cx = (r.left + r.right) / 2, cy = r.top + 246, R = 112;
        if (g_exam.cur == D_SPEED)
            speedDraw();
        else {
            halo(cx, cy, R, R, v.tone == 1 ? P.bad : P.accent, .16f * P.neon);
            g_target->DrawEllipse({{cx, cy}, R + 5, R + 5}, ink(P.line), 1);
            int m = (int)v.seg.size();
            // 한 칸(또는 한 번, 한 순간)이 눈금 하나
            for (int i = 0; i < m; ++i) {
                float a = (-90 + 360.f * (i + .5f) / m) * 3.14159265f / 180, c = std::cos(a), q = std::sin(a);
                D2D1_POINT_2F A = {cx + c * (R - 16), cy + q * (R - 16)}, B = {cx + c * (R - 2), cy + q * (R - 2)};
                UINT col = v.seg[i] == 2 ? P.bad : P.tint;
                float th = m > 30 ? 4.f : 7.f;
                if (v.seg[i] && P.neon > 0) g_target->DrawLine(A, B, ink(col, .2f * P.neon), th + 6);
                g_target->DrawLine(A, B, ink(v.seg[i] ? col : P.line), th);
            }
            if (v.arrow) {
                arrow(cx, cy - 24, 52, v.arrow > 0, P.tint, 6);
                text(v.arrow > 0 ? L"위로" : L"아래로", box(cx - 60, cy + 12, 120, 26), 15, 600, P.text, CENTER | VMID);
                text(say(L"%d칸 남음", v.big).c_str(), box(cx - 60, cy + 38, 120, 22), 13, 400, P.sub, CENTER | VMID);
            } else {
                text(num(v.big), box(cx - 80, cy - 44, 160, 62), 50, 600, P.text, CENTER | VMID | NUM);
                text(v.unit, box(cx - 80, cy + 22, 160, 22), 13, 400, P.sub, CENTER | VMID);
            }
        }
        text(v.note.c_str(), box(r.left, r.top + 378, r.right - r.left, 26), 15, 600,
            v.tone == 1   ? P.bad
            : v.tone == 2 ? P.tint
                          : P.sub,
            CENTER | VMID);
        left(ID_DIAGQUIT, L"그만두기");
        button(ID_DIAGSKIP, {r.right - 146, by, r.right - 36, by + 36}, L"건너뛰기");
    } else {
        bool found = false;
        for (int i = 0; i < D_COUNT; ++i) found |= g_exam.want[i] && g_exam.res[i].found;
        // 다섯 가지를 다 재면 조금 낮게
        text(found ? L"내 마우스에 맞게 설정했습니다" : L"진단을 마쳤습니다", {x, r.top + 30, r.right, r.bottom}, 22,
            700, P.text);
        text(g_exam.woke ? L"꺼져 있던 보정도 켰습니다. 왼쪽 메뉴에서 언제든 바꿀 수 있습니다."
                         : L"왼쪽 메뉴에서 언제든 바꿀 수 있습니다.",
            {x, r.top + 64, r.right - 36, r.bottom}, 13, 400, P.sub);
        float y = r.top + 102;
        int rows = 0;
        for (bool b : g_exam.want) rows += b;
        const float H = rows > 4 ? 58.f : 70.f, up = rows > 4 ? 5.f : 0;
        for (int i = 0; i < D_COUNT; ++i)
            if (g_exam.want[i]) {
                auto& e = g_exam.res[i];
                RF q = box(x, y, w, H);
                fill(q, 12, P.inset);
                stroke(q, 12, P.line);
                text(kIssue[i][0], {q.left + 14, q.top, q.left + 54, q.bottom}, 20, 400, e.found ? P.tint : P.sub,
                    CENTER | VMID | ICON);
                text(e.what.c_str(), {q.left + 66, q.top + 13 - up, q.right - 14, q.bottom}, 14.5f, 600, P.text);
                text(e.set.c_str(), {q.left + 66, q.top + 38 - up * 1.4f, q.right - 14, q.bottom}, 13,
                    e.found ? 600 : 400, e.found ? P.tint : P.sub);
                y += H + (rows > 4 ? 6 : 8);
            }
        if (g_exam.changed)
            left(ID_DIAGUNDO, L"되돌리기");
        else
            left(ID_DIAG, L"다시 진단");
        right(ID_DIAGDONE, L"완료");
    }
}
