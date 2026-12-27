"""클릭·감도·포인터·버튼 역할의 실제 입력 경로 검사. 표식이 붙은 가상 신호(옆 버튼, 휠 클릭, 휠, 1픽셀 이동)만 쓰고 관찰용 훅이 모두 삼킨다. 왼쪽/오른쪽 클릭은 보내지 않는다."""

import ctypes, os, shutil, subprocess, sys, threading, time, winreg
from ctypes import wintypes as W

u = ctypes.WinDLL("user32", use_last_error=True)
# PC 가 바쁠 때도 신호를 제때 보내도록 앱과 같은 높은 우선순위로 돈다
ctypes.windll.kernel32.SetPriorityClass(ctypes.c_void_p(-1), 0x80)
P = ctypes.c_size_t
IN, OUT = 0x57485431, 0x57485432


class MS(ctypes.Structure):
    _fields_ = [("pt", W.POINT), ("data", W.DWORD), ("flags", W.DWORD), ("time", W.DWORD), ("extra", P)]


class MI(ctypes.Structure):
    _fields_ = [("dx", W.LONG), ("dy", W.LONG), ("data", W.DWORD), ("flags", W.DWORD), ("time", W.DWORD), ("extra", P)]


class INPUT(ctypes.Structure):
    _fields_ = [("type", W.DWORD), ("mi", MI)]


HP = ctypes.WINFUNCTYPE(ctypes.c_ssize_t, ctypes.c_int, W.WPARAM, W.LPARAM)
u.SetWindowsHookExW.argtypes = [ctypes.c_int, HP, W.HINSTANCE, W.DWORD]
u.SetWindowsHookExW.restype = ctypes.c_void_p
u.CallNextHookEx.argtypes = [ctypes.c_void_p, ctypes.c_int, W.WPARAM, W.LPARAM]
u.CallNextHookEx.restype = ctypes.c_ssize_t
u.PostMessageW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM]
u.FindWindowW.restype = W.HWND
win = lambda: u.FindWindowW("MouseDoctorMain", "마우스닥터 Test") or u.FindWindowW(
    "MouseDoctorMain", "MouseDoctor Test"
)  # 화면 언어에 따라 이름이 다르다
seen = []
NAME = {
    0x201: "L+",
    0x202: "L-",
    0x204: "R+",
    0x205: "R-",
    0x207: "M+",
    0x208: "M-",
    0x20B: "X+",
    0x20C: "X-",
    0x20A: "W",
    0x200: "mv",
}


@HP
def obs(c, wp, lp):
    if c == 0:
        m = ctypes.cast(lp, ctypes.POINTER(MS)).contents
        if m.extra in (IN, OUT):
            hi = ctypes.c_short(m.data >> 16).value
            n = NAME.get(wp, hex(wp))
            n = n.replace("X", f"X{hi}") if n[0] == "X" else n + str(hi) if n == "W" else n
            seen.append((time.perf_counter(), n))
            return 1
    return u.CallNextHookEx(None, c, wp, lp)


rdy = threading.Event()


def pump():
    assert u.SetWindowsHookExW(14, obs, None, 0)
    rdy.set()
    m = W.MSG()
    while u.GetMessageW(ctypes.byref(m), None, 0, 0) > 0:
        pass


threading.Thread(target=pump, daemon=True).start()
assert rdy.wait(3)


def send(flags, data=0, dx=0):
    i = INPUT(0, MI(dx, 0, data & 0xFFFFFFFF, flags, 0, IN))
    u.SendInput(1, ctypes.byref(i), ctypes.sizeof(i))


S = {
    "W": lambda: send(0x800, -120),
    "Wu": lambda: send(0x800, 120),
    "X2+": lambda: send(0x80, 2),
    "X2-": lambda: send(0x100, 2),
    "M+": lambda: send(0x20),
    "M-": lambda: send(0x40),
    "mv": lambda: send(1, 0, 1),
}
for k in ("W", "X2+", "X2-"):
    S[k]()
    time.sleep(0.15)
if [n for _, n in seen] != ["W-120", "X2+", "X2-"]:
    raise SystemExit(f"관찰 훅이 신호를 잡지 못함 - 중단 {seen}")
exe = os.path.join(
    os.path.dirname(os.path.dirname(os.path.abspath(__file__))), sys.argv[1] if len(sys.argv) > 1 else "MouseDoctor.exe"
)
KEY = "Software\\MouseDoctor-Test"
ok = []


def clean():
    shutil.rmtree(os.path.join(os.environ["LOCALAPPDATA"], "MouseDoctor-Test"), ignore_errors=True)
    for a in (["HKCU\\" + KEY], ["HKCU\\Software\\Microsoft\\Windows\\CurrentVersion\\Run", "/v", "MouseDoctor-Test"]):
        subprocess.run(["reg", "delete", *a, "/f"], capture_output=True)


def quiet():
    p, q, still, end = W.POINT(), W.POINT(), time.perf_counter(), time.perf_counter() + 6
    u.GetCursorPos(ctypes.byref(p))
    while time.perf_counter() < end and time.perf_counter() - still < 1:
        time.sleep(0.02)
        u.GetCursorPos(ctypes.byref(q))
        if (q.x, q.y) != (p.x, p.y):
            p.x, p.y = q.x, q.y
            still = time.perf_counter()


u.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
u.MonitorFromPoint.argtypes = [W.POINT, W.DWORD]
u.MonitorFromPoint.restype = ctypes.c_void_p


def follow(
    got,
):  # 3픽셀까지 막고 그 뒤는 통과. 배율이 125%인 화면에서는 신호 1 이 1~2픽셀로 들어오므로 막히는 횟수가 달라진다 (100%면 정확히 3번)
    p, x, y = W.POINT(), W.UINT(), W.UINT()
    u.GetCursorPos(ctypes.byref(p))
    ctypes.WinDLL("shcore").GetDpiForMonitor(
        ctypes.c_void_p(u.MonitorFromPoint(p, 2)), 0, ctypes.byref(x), ctypes.byref(y)
    )
    s = max(1, x.value / 96)
    most = sum(int(k * s) <= 3 for k in range(1, 11))
    least = sum(-int(-k * s // 1) <= 3 for k in range(1, 11))
    n = got.split()
    print("  화면 배율", s, "막혀야 하는 횟수", least, "~", most, "실제", 10 - len(n))
    return set(n) == {"mv"} and least <= 10 - len(n) <= most


def session(cfg, tests):
    clean()
    k = winreg.CreateKey(winreg.HKEY_CURRENT_USER, KEY)
    for n, v in cfg.items():
        winreg.SetValueEx(k, n, 0, winreg.REG_BINARY if isinstance(v, bytes) else winreg.REG_DWORD, v)
    p = subprocess.Popen([exe, "--test", "--tray"])
    time.sleep(1.2)
    try:
        for name, seq, want in tests:
            for attempt in range(
                1, 5
            ):  # 실제 마우스를 쓰는 중이면 시간과 위치가 흐트러진다. 커서가 멈추기를 기다려 같은 기준으로 다시 잰다
                seen.clear()
                t0 = time.perf_counter()
                for gap, key in seq:
                    e = time.perf_counter() + gap / 1000
                    while time.perf_counter() < e:
                        time.sleep(0 if e - time.perf_counter() < 0.003 else 0.001)
                    S[key]()
                time.sleep(0.25)
                got = " ".join(n for _, n in seen)
                good = want(got) if callable(want) else got == want
                if good or attempt == 4:
                    break
                print("재시도", attempt, name, "|", got[:110])
                quiet()
            ok.append(good)
            print(
                "PASS" if good else "FAIL",
                name,
                "|",
                got[:110],
                "|",
                " ".join(f"{(t - t0) * 1000:.0f}" for t, _ in seen)[:60],
            )
    finally:
        u.PostMessageW(win(), 0x111, 107, 0)
        try:
            ok.append(p.wait(5) == 0)
        except subprocess.TimeoutExpired:
            p.kill()
            ok.append(False)
            print("KILLED")
    try:
        k = winreg.OpenKey(winreg.HKEY_CURRENT_USER, KEY)
        return winreg.QueryValueEx(k, "ClickSamples")[0]
    except OSError:
        return b""


click = lambda b="X2", g=0, n=90: [(g, b + "+"), (n, b + "-")]
amounts = lambda got: [int(x[1:]) for x in got.split() if x[0] == "W"]
turn = lambda got: (
    lambda v: sum(x for x in v if x < 0) >= -645
    and [x for x in v if x > 0][0] >= 60
    and [x for x in v if x > 0][1:] == [150, 150]
)(amounts(got))
bounce = lambda got: (lambda v: all(-150 <= x < 0 for x in v) and abs(sum(v) + 9 * 120) <= 45)(
    amounts(got)
)  # 끊기거나 거꾸로 가지 않고, 간 거리도 거의 같다
s = session(
    {},
    [
        ("정상 클릭", click(), "X2+ X2-"),
        ("뗄 때 떨림", click() + click(g=12, n=5), "X2+ X2-"),
        ("누를 때 떨림", [(600, "X2+"), (5, "X2-"), (8, "X2+"), (200, "X2-")], "X2+ X2-"),
        ("일부러 한 더블클릭", click(g=600) + click(g=110), "X2+ X2- X2+ X2-"),
        ("짧게만 눌린 신호도 뗌이 나옴", [(600, "X2+"), (6, "X2-")], "X2+ X2-"),
        ("휠은 그대로", [(40, "W")] * 5, " ".join(["W-120"] * 5)),
        (
            "진짜 전환: 거의 밀리지 않고 둘째 칸부터 따라감",
            [(40, "W")] * 5 + [(250, "Wu"), (60, "Wu"), (60, "Wu"), (60, "Wu")],
            turn,
        ),
        (
            "굴리던 중 튐: 끊기지 않음 (첫 칸은 시작 확인에 쓰임)",
            [(900, "W")] + [(40, "W")] * 4 + [(40, "Wu")] + [(40, "W")] * 3,
            bounce,
        ),
        ("이동은 그대로", [(10, "mv")] * 20, " ".join(["mv"] * 20)),
    ],
)
v = [int.from_bytes(s[i : i + 4], "little") for i in range(0, len(s), 4)]
g = [(x >> 16, x & 0xFFFF) for x in v]
ok.append(any(a < 25 and b < 25 for a, b in g) and any(a > 90 and b > 60 for a, b in g))
print("PASS" if ok[-1] else "FAIL", "잰 간격과 길이가 저장됨", g)
btn = lambda *m: b"".join(x.to_bytes(4, "little") for x in list(m) + [0] * 10)
total = lambda want, tol: lambda got: abs(sum(int(x[1:]) for x in got.split()) - want) <= tol
session(
    {"Drag": 1, "Sens": 50, "Buttons": btn(0, 0, 4, 0, 6), "Still": 1, "StillPx": 3},
    [
        ("휠 클릭 -> 뒤로", click("M"), "X1+ X1-"),
        ("앞으로 버튼 사용 안 함", click(), ""),
        ("역할을 바꾼 버튼의 드래그 끊김", [(600, "M+"), (300, "M-"), (12, "M+"), (300, "M-")], "X1+ X1-"),
        ("감도 50%", [(40, "W")] * 10, total(-600, 1)),
        ("멈춘 포인터 떨림", [(400, "mv"), (400, "mv"), (400, "mv")], ""),
        ("움직이면 따라감", [(400, "mv")] + [(8, "mv")] * 9, follow),
    ],
)
# 홈에서 보정을 꺼도 마우스 설정(스크롤 속도, 버튼 역할)은 적용되고, 고장 보정은 모두 쉰다. 바꾸면 그 자리에서 적용된다
for n, i in (("보정 전환", 100), ("앞으로 -> 휠 클릭", 200 + 4 * 10 + 3), ("앞으로 그대로", 200 + 4 * 10)):
    S[n] = lambda i=i: u.PostMessageW(win(), 0x111, i, 0)
session(
    {"Enabled": 0, "Drag": 1, "Sens": 50, "Accel": 5, "Buttons": btn(0, 0, 4, 0, 6), "Still": 1, "StillPx": 3},
    [
        ("끔: 휠 클릭 -> 뒤로", click("M"), "X1+ X1-"),
        ("끔: 앞으로 버튼 사용 안 함", click(), ""),
        ("끔: 감도 50%, 튄 신호도 그대로", [(900, "W"), (300, "W"), (300, "Wu"), (300, "W")], "W-60 W-60 W60 W-60"),
        ("끔: 두 번 눌림은 막지 않음", click("M") + click("M", g=12, n=60), "X1+ X1- X1+ X1-"),
        ("끔: 포인터는 그대로", [(400, "mv")] * 3, "mv mv mv"),
        ("끈 채 역할을 바꾸면 바로 적용", [(0, "앞으로 -> 휠 클릭")] + click(g=300), "M+ M-"),
        ("  원래대로도 바로", [(0, "앞으로 그대로")] + click(g=300), "X2+ X2-"),
        (
            "다시 켜면 두 번 눌림을 막고 역할은 그대로",
            [(0, "보정 전환")] + click("M", g=300) + click("M", g=12, n=5),
            "X1+ X1-",
        ),
        (
            "  다시 꺼도 역할은 그대로",
            [(0, "보정 전환")] + click("M", g=300) + click("M", g=12, n=60),
            "X1+ X1- X1+ X1-",
        ),
    ],
)
session(
    {"Enabled": 0, "Sens": 100, "Accel": 10},
    [
        ("끔: 가속도 적용", [(15, "W")] * 25, lambda g: sum(int(x[1:]) for x in g.split()) < -4000),
        ("끔: 천천히 굴리면 한 칸 그대로", [(900, "W")] + [(450, "W")] * 2, "W-120 W-120 W-120"),
    ],
)
session(
    {"Enabled": 0, "Sens": 100, "Accel": 5},
    [("끔, 속도 그대로: 신호를 손대지 않음", [(40, "W"), (40, "Wu"), (40, "W")], "W-120 W120 W-120")],
)
session(
    {"Accel": 10, "Whole": 1},
    [
        (
            "가속 최대, 한 칸 단위",
            [(15, "W")] * 25,
            lambda g: all(int(x[1:]) % 120 == 0 for x in g.split()) and sum(int(x[1:]) for x in g.split()) < -6000,
        )
    ],
)


# 직접 전환: 누를 때만 방향이 바뀐다. 사용자 화면에서 도는 검사이므로 화살표는 띄우지 않는다(Quiet)
flip = lambda g=600: click(g=g)
# 보정을 껐다 켜면 아래로 돌아간다. 다시 잴 때도 늘 같은 방향에서 시작한다
down = [(600, "보정 전환"), (60, "보정 전환")]
session(
    {"Manual": 1, "Trig": 2, "Quiet": 1, "Click": 0, "Buttons": btn(0, 0, 0, 3, 0)},
    [
        (
            "직접: 튐은 버리고 모자란 만큼 나눠 돌려줌",
            down + [(900, "W"), (40, "W"), (40, "Wu")] + [(40, "W")] * 5,
            "W-120 W-120 W-150 W-150 W-150 W-150 W-120",
        ),
        ("직접: 누르기 전에는 반대로 굴려도 그대로", down + [(900, "Wu")] + [(40, "Wu")] * 5, ""),
        (
            "직접: 옆 버튼으로 바꾸면 첫 칸부터 새 방향, 다시 누르면 원래대로",
            down + flip() + [(60, "Wu")] * 3 + [(60, "W")] + flip(300) + [(60, "W"), (60, "Wu")],
            "W120 W120 W120 W-120",
        ),
        (
            "직접: 그 버튼이 고장 나 두 번 눌려도 한 번만 바뀜",
            down + flip() + click(g=12, n=5) + [(60, "Wu")] * 2,
            "W120 W120",
        ),
        (
            "직접: 오래 누르고 뗄 때 떨려도 한 번만 바뀜",
            down + click(g=600, n=400) + click(g=12, n=30) + [(60, "Wu")] * 2,
            "W120 W120",
        ),
        (
            "직접: 빨리 두 번 누르면 두 번 바뀜",
            down + click(g=600) + click(g=110) + [(60, "W")],
            "W-120",
        ),
        ("직접: 휠 클릭은 원래대로", click("M"), "M+ M-"),
        (
            "직접: 보정을 끄면 그 버튼도 휠도 원래대로",
            [(0, "보정 전환")] + click(g=300) + [(60, "Wu"), (60, "W"), (60, "보정 전환"), (300, "W"), (60, "Wu")],
            "X2+ X2- W120 W-120 W-120",
        ),
    ],
)
session(
    {"Manual": 1, "Trig": 2, "Quiet": 1, "Sens": 50},
    [
        ("직접: 감도도 함께", down + click(g=600) + [(60, "Wu")] * 4, total(240, 1)),
    ],
)


# 마우스 진단: 실제 훅을 지난 신호로 잰다. 창은 띄우지 않고, 화면이 하던 0.05초마다의 확인을 여기서 대신 보낸다
def diag():
    clean()
    k = winreg.CreateKey(winreg.HKEY_CURRENT_USER, KEY)
    winreg.SetValueEx(k, "GuideSeen", 0, winreg.REG_DWORD, 2)
    p = subprocess.Popen([exe, "--test", "--tray"])
    time.sleep(1.2)
    w = win()
    reg = lambda n: next((v for v in [winreg.QueryValueEx(k, n)[0]] if True), None)
    quit_ = threading.Event()

    def drive():
        while not quit_.wait(0.05):
            u.PostMessageW(w, 0x113, 3, 0)

    threading.Thread(target=drive, daemon=True).start()

    def play(*seq):
        for gap, key in seq:
            time.sleep(gap / 1000)
            S[key]()

    def step(want, name, sec=10):
        t = time.time()
        while (reg("DiagStep"), reg("DiagAt")) != want and time.time() - t < sec:
            time.sleep(0.03)
        ok.append((reg("DiagStep"), reg("DiagAt")) == want)
        print("PASS" if ok[-1] else "FAIL", "진단:", name, reg("DiagStep"), reg("DiagAt"))

    try:
        for i in (163, 170, 171, 173, 165):
            u.PostMessageW(w, 0x111, i, 0)
        time.sleep(0.3)
        step((2, 0), "시작")
        play(*[(15, "W")] * 50, (15, "Wu"), *[(15, "W")] * 40, (15, "Wu"), *[(15, "W")] * 60)
        step((2, 1), "아래로 150칸")
        play(*[(15, "Wu")] * 45, (15, "W"), *[(15, "Wu")] * 105)
        step((2, 10), "위로 150칸")
        for i in range(12):
            play((330, "X2+"), (60, "X2-"), *([(15, "X2+"), (6, "X2-")] if i in (5, 11) else []))
        step((2, 30), "두 번 눌림이 2번 나오면 끝남")
        time.sleep(2.3)
        play(*[(150, "mv")] * 6)
        step((2, 31), "떨림")
        t = time.time()
        while reg("DiagStep") == 2 and time.time() - t < 15:
            play((10, "mv"))
        step((3, 0), "결과")
        got = [reg(n) for n in ("Strength", "ClickAuto", "ClickMs", "Still", "Spike")]
        ok.append(got[:2] == [1, 0] and 40 <= got[2] <= 50 and got[3:] == [1, 0])
        print("PASS" if ok[-1] else "FAIL", "진단: 실제 신호로 맞춘 설정", got)
    finally:
        quit_.set()
        u.PostMessageW(w, 0x111, 107, 0)
        try:
            ok.append(p.wait(5) == 0)
        except subprocess.TimeoutExpired:
            p.kill()
            ok.append(False)
            print("KILLED")


diag()
clean()
print("ALL PASS" if all(ok) else "SOME FAILED")
