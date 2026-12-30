"""실제 입력 경로 검사. 표식이 붙은 가상 휠 신호만 쓰고 관찰용 훅이 모두 삼키므로 다른 창은 스크롤되지 않는다."""

import ctypes, os, shutil, struct, subprocess, sys, threading, time, winreg
from ctypes import wintypes as W

u = ctypes.WinDLL("user32", use_last_error=True)
# PC 가 바쁠 때도 신호를 제때 보내도록 앱과 같은 높은 우선순위로 돈다
ctypes.windll.kernel32.SetPriorityClass(ctypes.c_void_p(-1), 0x80)
ULONG_PTR = ctypes.c_size_t
IN, OUT, IN2 = 0x57485431, 0x57485432, 0x57485433  # IN2: 둘째 마우스인 척하는 신호


class MS(ctypes.Structure):
    _fields_ = [("pt", W.POINT), ("data", W.DWORD), ("flags", W.DWORD), ("time", W.DWORD), ("extra", ULONG_PTR)]


class MI(ctypes.Structure):
    _fields_ = [
        ("dx", W.LONG),
        ("dy", W.LONG),
        ("data", W.DWORD),
        ("flags", W.DWORD),
        ("time", W.DWORD),
        ("extra", ULONG_PTR),
    ]


class INPUT(ctypes.Structure):
    _fields_ = [("type", W.DWORD), ("mi", MI)]


HP = ctypes.WINFUNCTYPE(ctypes.c_ssize_t, ctypes.c_int, W.WPARAM, W.LPARAM)
u.SetWindowsHookExW.argtypes = [ctypes.c_int, HP, W.HINSTANCE, W.DWORD]
u.SetWindowsHookExW.restype = ctypes.c_void_p
u.CallNextHookEx.argtypes = [ctypes.c_void_p, ctypes.c_int, W.WPARAM, W.LPARAM]
u.CallNextHookEx.restype = ctypes.c_ssize_t
u.PostMessageW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM]
u.FindWindowW.restype = u.FindWindowExW.restype = W.HWND
u.FindWindowExW.argtypes = [W.HWND, W.HWND, W.LPCWSTR, W.LPCWSTR]
win = lambda: u.FindWindowW("MouseDoctorMain", "마우스닥터 Test") or u.FindWindowW(
    "MouseDoctorMain", "MouseDoctor Test"
)  # 화면 언어에 따라 이름이 다르다
seen = []
sends = []
took = []
inputs = [0]


@HP
def observer(c, wp, lp):
    if c == 0 and wp == 0x20A:
        m = ctypes.cast(lp, ctypes.POINTER(MS)).contents
        if m.extra in (IN, OUT, IN2):
            seen.append(
                (
                    time.perf_counter(),
                    1 if ctypes.c_short(m.data >> 16).value > 0 else -1,
                    "inj" if m.extra == OUT else "pass",
                )
            )
            return 1
    return u.CallNextHookEx(None, c, wp, lp)


def pump():
    assert u.SetWindowsHookExW(14, observer, None, 0)
    ready.set()
    m = W.MSG()
    while u.GetMessageW(ctypes.byref(m), None, 0, 0) > 0:
        u.DispatchMessageW(ctypes.byref(m))


ready = threading.Event()
threading.Thread(target=pump, daemon=True).start()
assert ready.wait(3)


def tick(d, tag=IN):
    t0 = time.perf_counter()
    i = INPUT(0, MI(0, 0, (120 * d) & 0xFFFFFFFF, 0x800, 0, tag))
    r = u.SendInput(1, ctypes.byref(i), ctypes.sizeof(i))
    sends.append((r, ctypes.get_last_error() if not r else 0))
    took.append((time.perf_counter() - t0) * 1000)


def fg():
    h = u.GetForegroundWindow()
    pid = W.DWORD()
    u.GetWindowThreadProcessId(W.HWND(h), ctypes.byref(pid))
    return pid.value


def play(name, seq, expect, settle=1.0):
    seen.clear()
    took.clear()
    t0 = time.perf_counter()
    sent = []
    inputs[0] += len(seq)
    for gap, d, *tag in seq:
        time.sleep(gap / 1000)
        sent.append(time.perf_counter())
        tick(d, *tag)
    time.sleep(settle)
    got = "".join("+" if s > 0 else "-" for _, s, _ in seen)
    if not seen:
        raise SystemExit("신호가 관찰되지 않음 (관리자 권한 창이 활성 상태일 수 있음) - 새어 나가지 않도록 중단")
    ts = [x[0] for x in seen]
    near = [b - a for a, b in zip(ts, ts[1:])]
    burst = len(got) > len(seq) or (min(x[0] for x in seq) >= 30 and near and min(near) < 0.015)
    ok = got in expect.split('|') and max(took) < 20 and not burst
    print(
        ("PASS" if ok else "FAIL"),
        name,
        "| in",
        "".join("+" if x[1] > 0 else "-" for x in seq),
        "| out",
        got,
        "| expect",
        expect,
        f"| 입력 막힘 최대 {max(took):.1f}ms",
        "|",
        " ".join(f"{(t - t0) * 1000:.0f}{k[0]}" for t, _, k in seen),
        "| 몰림",
        burst,
        "| fail",
        [x for x in sends[-len(seq) :] if x[0] != 1],
        "| fg",
        fg(),
    )
    return ok, sent


tick(1)
time.sleep(0.2)
assert len(seen) == 1, "관찰 훅이 신호를 받지 못함 (관리자 권한 창이 활성 상태면 정상) - 중단"
exe = os.path.join(
    os.path.dirname(os.path.dirname(os.path.abspath(__file__))), sys.argv[1] if len(sys.argv) > 1 else "MouseDoctor.exe"
)


def clean():
    shutil.rmtree(os.path.join(os.environ["LOCALAPPDATA"], "MouseDoctor-Test"), ignore_errors=True)
    for k, v in (
        ("Software\\MouseDoctor-Test", None),
        ("Software\\Microsoft\\Windows\\CurrentVersion\\Run", "MouseDoctor-Test"),
    ):
        subprocess.run(["reg", "delete", "HKCU\\" + k] + (["/v", v] if v else []) + ["/f"], capture_output=True)


def stop(p):
    u.PostMessageW(win(), 0x111, 107, 0)
    try:
        print("exit", p.wait(5))
    except subprocess.TimeoutExpired:
        p.kill()
        print("KILLED")


def hook_window(p):
    h = None
    while h := u.FindWindowExW(W.HWND(-3), h, "MouseDoctorHook", None):
        pid = W.DWORD()
        u.GetWindowThreadProcessId(W.HWND(h), ctypes.byref(pid))
        if pid.value == p.pid:
            return h


def learned():
    """휠마다 배운 값 {이름: (튐, 전환, 겹침)}"""
    out = {}
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, "Software\\MouseDoctor-Test\\Wheels") as k:
            for i in range(winreg.QueryInfoKey(k)[1]):
                n, v, _ = winreg.EnumValue(k, i)
                out[n] = struct.unpack("3f", v)
    except OSError:
        pass
    return out


def check(good, name, *more):
    ok.append(bool(good))
    print("PASS" if good else "FAIL", name, *more)


clean()
p = subprocess.Popen([exe, "--test", "--tray"])
time.sleep(1.5)
ok = []
try:
    h = win()
    assert h and not u.IsWindowVisible(h)
    print("PASS --tray 로 시작하면 창이 뜨지 않음")
    dn = lambda n, g=40: [(g, -1)] * n
    o, sent = play("정상 스크롤", dn(10), "-" * 10)
    ok.append(o)
    if o:
        lat = sorted((a[0] - b) * 1000 for a, b in zip(seen, sent))
        print(f"     전달 지연 중앙값 {lat[len(lat)//2]:.2f}ms 최대 {lat[-1]:.2f}ms")
    ok.append(play("중간에 튐 하나", dn(5) + [(40, 1)] + dn(4), "---------|----------")[0])
    ok.append(play("접점 떨림", dn(4) + [(2, 1), (2, -1)] + dn(3), "-" * 7 + "|" + "-" * 8)[0])  # PC 가 바빠 벌어지면 8칸
    ok.append(play("멈춘 직후 튐", dn(5) + [(50, 1)], "-----|------")[0])
    ok.append(
        play(
            "진짜 방향 전환: 가던 쪽으로 밀리지 않고 둘째 칸부터 따라감",
            dn(5) + [(250, 1)] + [(60, 1)] * 4,
            "-----++++",
        )[0]
    )
    ok.append(play("쉬었다가 반대로 한 칸", [(900, -1)], "-")[0])
    ok.append(play("새 굴림 첫 칸이 반대로 읽힘", dn(5) + [(400, 1), (45, -1)] + dn(3), "-" * 9)[0])
    ok.append(
        play("느리게 두 칸만 되돌렸다가 돌아옴", dn(5) + [(300, 1), (300, 1), (100, -1)] + dn(3), "-----+--|-----+---")[0]
    )
    ok.append(
        play(
            "빠른 방향 전환 반복",
            dn(4, 30) + [(300, 1)] + [(30, 1)] * 3 + [(300, -1)] + dn(3, 30),
            "----+++---|-----+++---|----++++---|-----++++---",
        )[0]
    )
    u.PostMessageW(h, 0x111, 100, 0)
    time.sleep(0.3)
    ok.append(play("보정을 끄면 그대로 통과", [(40, -1), (40, 1), (40, -1)], "-+-")[0])
finally:
    stop(p)
left = [f for f in ("history.csv", "model.dat") if os.path.exists(os.path.join(os.environ["LOCALAPPDATA"], "MouseDoctor-Test", f))]
ok.append(not left)
print("PASS" if ok[-1] else "FAIL", "휠을 굴린 기록을 남기지 않음", left)

# 판단하다 오류가 나도 신호는 그대로 나간다. 세 번 나면 더 판단하지 않는다
clean()
p = subprocess.Popen([exe, "--test", "--tray"])
time.sleep(1.5)
try:
    h = hook_window(p)
    u.PostMessageW(h, 0x800C, 1, 0)
    time.sleep(0.1)
    ok.append(play("오류 한 번: 그 칸은 그대로, 다음부터 다시 보정", dn(4) + [(300, 1), (40, -1)] + dn(2), "-------|--------")[0])
    u.PostMessageW(h, 0x800C, 2, 0)
    time.sleep(0.1)
    ok.append(play("오류 세 번: 받은 그대로 나감", dn(4) + [(300, 1), (40, -1)] + dn(2), "----+---")[0])
    check(p.poll() is None, "오류가 나도 앱이 꺼지지 않음")
finally:
    stop(p)

# 마우스 두 대: 상태와 배운 값이 서로 섞이지 않는다
clean()
p = subprocess.Popen([exe, "--test", "--tray", "--mice"])
time.sleep(1.5)
try:
    up2 = lambda n, g=40: [(g, 1, IN2)] * n
    ok.append(play("두 대: 하나는 아래로, 하나는 위로 번갈아", [x for _ in range(6) for x in ((60, -1), (60, 1, IN2))], "-+" * 6)[0])
    ok.append(play("두 대: 첫 마우스의 튐만 버림", dn(4) + [(300, 1)] + up2(2) + dn(2) + up2(2), "----++--++")[0])
    # 둘째 마우스만 튀지 않게 많이 굴린다. 전환을 40번쯤 보면 멀쩡하다고 확신한다
    turns = [(g, d, IN2) for i in range(60) for g, d in [(120, 1 if i % 2 else -1)] + [(25, 1 if i % 2 else -1)] * 2]
    seen.clear()
    for g, d, t in turns:
        time.sleep(g / 1000)
        tick(d, t)
    time.sleep(0.3)
    ok.append(play("두 대: 멀쩡한 둘째는 배운 뒤 첫 칸부터 전환", [(300, 1, IN2), (300, -1, IN2), (300, 1, IN2)], "+-+")[0])
    ok.append(play("두 대: 첫째는 여전히 확인", dn(4) + [(300, 1), (40, -1)], "-----")[0])
finally:
    stop(p)
kept = learned()
share = sorted(b / (b + t) for b, t, _ in kept.values())
check(len(kept) == 2 and share[0] < 0.1 and share[1] > 0.3, "배운 값을 마우스마다 저장", kept)

# 다시 켜면 배운 값에서 이어 간다. 망가진 값은 버린다
p = subprocess.Popen([exe, "--test", "--tray", "--mice"])
time.sleep(1.5)
try:
    ok.append(play("다시 켜도 둘째는 첫 칸부터 전환", [(100, 1, IN2), (300, -1, IN2), (300, 1, IN2)], "+-+")[0])
finally:
    stop(p)
with winreg.CreateKey(winreg.HKEY_CURRENT_USER, "Software\\MouseDoctor-Test\\Wheels") as k:
    for n in kept:
        winreg.SetValueEx(k, n, 0, winreg.REG_BINARY, struct.pack("3f", float("nan"), -5, 1e30))
p = subprocess.Popen([exe, "--test", "--tray", "--mice"])
time.sleep(1.5)
try:
    ok.append(play("저장한 값이 망가졌으면 처음부터", [(100, 1, IN2), (300, -1, IN2), (300, 1, IN2)], "++")[0])
finally:
    stop(p)
clean()
print("SendInput 반환값:", {x: sends.count(x) for x in set(sends)})
print("ALL PASS" if all(ok) else "SOME FAILED")
