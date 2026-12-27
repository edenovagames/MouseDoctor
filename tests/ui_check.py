"""설정 창 검사와 캡처. 화면에 뜨지 않도록 run_hidden.py 로 실행한다:
python -I run_hidden.py -- python tests/ui_check.py <출력폴더> [옛 실행 파일...]
화면 언어는 환경 변수 MM_LANG=ko(처음 값), en 으로 정한다. 빨리 끝내려면 환경 변수 MM_PART=1, 2, 3 으로, 출력 폴더를 달리해 1초 간격으로 실행한다 (같은 순간에 시작하면 run_hidden.py 의 숨은 화면 이름이 겹쳐 서로의 창을 잡는다).
"""

import ctypes, shutil, struct, subprocess, sys, time, os, winreg
from ctypes import wintypes as W
from PIL import Image, ImageChops, ImageStat

u, g = ctypes.WinDLL("user32"), ctypes.WinDLL("gdi32")
u.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
u.FindWindowW.restype = u.FindWindowExW.restype = u.GetDC.restype = W.HWND
u.FindWindowExW.argtypes = [W.HWND, W.HWND, W.LPCWSTR, W.LPCWSTR]
u.SendMessageW.restype = ctypes.c_void_p
u.PostMessageW.argtypes = u.SendMessageW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM]
for f in (g.CreateCompatibleDC, g.CreateCompatibleBitmap, g.SelectObject):
    f.restype = ctypes.c_void_p
g.CreateCompatibleDC.argtypes = [ctypes.c_void_p]
g.CreateCompatibleBitmap.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int]
g.SelectObject.argtypes = [ctypes.c_void_p] * 2
g.GetDIBits.argtypes = [ctypes.c_void_p, ctypes.c_void_p, W.UINT, W.UINT, ctypes.c_void_p, ctypes.c_void_p, W.UINT]
g.DeleteObject.argtypes = g.DeleteDC.argtypes = [ctypes.c_void_p]
u.PrintWindow.argtypes = [W.HWND, ctypes.c_void_p, W.UINT]
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
exe = os.path.join(root, os.environ.get("MM_EXE", "MouseDoctor.exe"))
out = os.path.abspath(sys.argv[1])
os.makedirs(out, exist_ok=True)
olds = sys.argv[2:]
PART = os.environ.get("MM_PART")
LANG = {"ko": 0x12, "en": 0x09}[os.environ.get("MM_LANG", "ko")]
FLAG = "--test" + (PART if PART in ("2", "3") else "")
TAIL = (
    "-Test" + FLAG[6:]
)  # MM_PART=1, 2, 3: 셋으로 나눈 한 부분만 (3 = 마우스 진단). 저장 공간이 달라 동시에 돌려도 된다
NEW, OLD, RUN = "MouseDoctor" + TAIL, "WheelFix" + TAIL, r"Software\Microsoft\Windows\CurrentVersion\Run"
data = lambda n=NEW: os.path.join(os.environ["LOCALAPPDATA"], n)
HK = winreg.HKEY_CURRENT_USER
ctypes.windll.kernel32.SetPriorityClass(
    ctypes.c_void_p(-1), 0x80
)  # 다른 일이 겹쳐도 보내는 신호의 간격이 흐트러지지 않게 한다
log = open(os.path.join(out, "ui.log"), "w", encoding="utf-8")
ok = []


def say(*a):
    print(*a, file=log, flush=True)


def check(name, good, *info):
    ok.append(bool(good))
    say("PASS" if good else "FAIL", name, *info)


def reg(n, key="Software\\" + NEW):
    try:
        with winreg.OpenKey(HK, key) as k:
            return winreg.QueryValueEx(k, n)[0]
    except OSError:
        return None


def clean():
    for n in (NEW, "WheelFix" + TAIL, "MouseMend" + TAIL):
        subprocess.run(["reg", "delete", "HKCU\\Software\\" + n, "/f"], capture_output=True)
        subprocess.run(["reg", "delete", "HKCU\\" + RUN, "/v", n, "/f"], capture_output=True)
        shutil.rmtree(data(n), ignore_errors=True)
    seedreg(Lang=LANG)


def seedreg(**v):
    with winreg.CreateKey(HK, "Software\\" + NEW) as k:
        for n, x in v.items():
            winreg.SetValueEx(k, n, 0, winreg.REG_DWORD, x)


LEARNED = ("model.dat", "history.csv", "history-old.csv")  # 1.1.0 까지 휠을 배우느라 남기던 파일


def shot(h, name):
    r = W.RECT()
    u.GetClientRect(h, ctypes.byref(r))
    w, hh = r.right, r.bottom
    dc = g.CreateCompatibleDC(None)
    s = u.GetDC(None)
    bm = g.CreateCompatibleBitmap(s, w, hh)
    o = g.SelectObject(dc, bm)
    u.PrintWindow(h, dc, 3)
    bi = (ctypes.c_uint32 * 10)(40, w, (-hh) & 0xFFFFFFFF, 1 | 32 << 16)
    buf = ctypes.create_string_buffer(w * hh * 4)
    g.GetDIBits(dc, bm, 0, hh, buf, bi, 0)
    im = Image.frombuffer("RGB", (w, hh), buf, "raw", "BGRX", 0, 1).copy()
    g.SelectObject(dc, o)
    g.DeleteObject(bm)
    g.DeleteDC(dc)
    if name:
        im.save(os.path.join(out, name))
    return im


win = lambda: u.FindWindowW("MouseDoctorMain", "마우스닥터 Test") or u.FindWindowW(
    "MouseDoctorMain", "MouseDoctor Test"
)
hook = lambda: u.FindWindowExW(W.HWND(-3), None, "MouseDoctorHook", None)


def client(h):
    r = W.RECT()
    u.GetClientRect(h, ctypes.byref(r))
    return r.right, r.bottom


def place(h, d=None, full=None):  # 앱의 배치 계산과 같은 식. 작은 창은 1.1배, 최대화하면 1.2배까지만 커진다
    global K, OX, OY
    d = (d or u.GetDpiForWindow(h)) / 96
    w, hh = client(h)
    cw, ch = w / d, hh / d
    m = min(cw / 880, ch / 652)
    z = min(m, min(1.2, max(1.1, 1 + (m - 1) * 0.75)) if (u.IsZoomed(h) if full is None else full) else 1.1)
    K = d * z
    pw, ph = min(w, round(880 * K)), min(hh, round(652 * K))
    OX, OY = (w - pw) // 2, (hh - ph) // 2 + round(32 * K)
    return pw, ph  # 조작 화면 위 32 는 창 단추 줄이고, 좌표는 그 아래에서 시작한다


def panel(im):
    return im.crop(
        (OX + 16, OY + 16, OX + round(880 * K) - 16, OY + round(620 * K) - 16)
    )  # 움직이는 배경을 뺀 조작 화면만


def start(*a):
    p = subprocess.Popen([exe, FLAG, *a])
    time.sleep(1.4)
    h = win()
    d = [int(x[6:]) for x in a if x.startswith("--dpi=")]
    if h:
        place(h, d[0] if d else None)
    return p, h


def quit(p, name="끝내기"):
    t = time.perf_counter()
    u.PostMessageW(win(), 0x111, 107, 0)
    gone = [None, None]
    while (
        p.poll() is None and time.perf_counter() - t < 6
    ):  # 늦게 끝나면 어디서 멈췄는지 알 수 있게 창과 훅 창이 사라진 때를 적는다
        for i, f in enumerate((win, hook)):
            gone[i] = gone[i] or (None if f() else round(time.perf_counter() - t, 2))
        time.sleep(0.005)
    c = p.wait(1)
    check(
        name,
        c == 0 and time.perf_counter() - t < 1,
        f"코드 {c}, {time.perf_counter() - t:.2f}초, 창과 훅 창이 사라진 때 {gone}",
    )


cmd = lambda h, i: (u.PostMessageW(h, 0x111, i, 0), time.sleep(0.25))
K = 1.0
OX = OY = 0


def mouse(h, msg, x, y):
    u.PostMessageW(h, msg, 1 if msg == 0x201 else 0, int(y * K + OY) << 16 | int(x * K + OX))
    time.sleep(0.05)


def click(h, x, y):
    mouse(h, 0x200, x, y)
    mouse(h, 0x201, x, y)
    mouse(h, 0x202, x, y)
    time.sleep(0.2)


def key(h, vk):
    u.PostMessageW(h, 0x100, vk, 1)
    time.sleep(0.12)


def picked():  # 떠 있는 메뉴에서 선택된 항목들. 메뉴가 없으면 None (가끔 선택 없이 닫힌 원인을 찾기 위한 기록)
    w = u.FindWindowW("#32768", None)
    m = u.SendMessageW(w, 0x1E1, 0, 0) if w else None
    return [i for i in range(7) if u.GetMenuState(ctypes.c_void_p(m), i, 0x400) & 0x80] if m else None


roll = lambda seq, gap=0.06: [(u.PostMessageW(hook(), 0x8006, d, 0), time.sleep(gap)) for d in seq]
p = None
clean()
try:
    names = ["home", "wheel", "click", "pointer", "scroll", "buttons", "settings", "about"]
    Y = [97, 169, 209, 249, 323, 363, 533, 575]
    if PART in (None, "1"):
        # 1. 옛 WheelFix 가 켜진 채로 새 앱을 실행
        for old in olds:
            base = "MouseMend" if "MouseMend" in old else "WheelFix"
            OLD = base + "-Test"
            oldwin = lambda: u.FindWindowW(base + "Main", base + " Test")
            say("이전 이름", base)
            subprocess.run(
                ["reg", "delete", "HKCU\\Software\\" + NEW, "/f"], capture_output=True
            )  # 새 앱을 처음 쓰는 상태
            q = subprocess.Popen([old, "--test", "--tray"])
            time.sleep(1.5)
            oh = oldwin()
            check("옛 앱 실행 중", oh)
            u.PostMessageW(oh, 0x111, 101, 0)
            time.sleep(0.3)
            t = time.perf_counter()
            p, h = start("--tray")
            while not h and time.perf_counter() - t < 8:
                time.sleep(0.2)
                h = win()
            time.sleep(0.5)
            check("옛 앱이 스스로 끝남", q.poll() == 0, q.poll())
            check("새 앱이 창 없이 시작", h and not u.IsWindowVisible(h))
            check("설정을 이어받음 (강도 '약')", reg("Strength") == 0, reg("Strength"))
            check(
                "자동 실행이 새 이름으로 옮겨짐",
                reg(OLD, RUN) is None and os.path.basename(exe) in (reg(NEW, RUN) or ""),
                reg(NEW, RUN),
            )
            q2 = subprocess.Popen([old, "--test"])
            r = q2.wait(8)
            check("나중에 옛 앱을 켜도 이중으로 돌지 않음", r == 0 and not oldwin() and p.poll() is None)
            quit(p)
            clean()
        # 2. 첫 실행: 안내
        os.makedirs(data())
        for f in LEARNED:
            open(os.path.join(data(), f), "w").close()
        seedreg(Theme=2)
        p, h = start()
        say("배율", K, (OX, OY), "창 안쪽", client(h), "보임", u.IsWindowVisible(h))
        left = [f for f in LEARNED if os.path.exists(os.path.join(data(), f))]
        check("예전 학습 파일을 지움", not left, left)
        for i in range(1, 5):
            time.sleep(0.3)
            shot(h, f"dark-guide{i}.png")
            if i == 3:
                click(h, 150 + 36 + 40, 558 - 44)
                time.sleep(0.2)
                click(h, 730 - 36 - 50, 558 - 44)  # 이전 -> 다음
            click(h, 730 - 36 - 50, 558 - 44)
        time.sleep(0.3)
        check(
            "안내를 다 보면 기록되고 진단이 열림",
            reg("GuideSeen") == 2 and reg("DiagStep") == 1 and reg("DiagDue") == 1,
            reg("DiagStep"),
        )
        key(h, 0x1B)
        check("Esc 로 진단을 미룸", (reg("DiagStep"), reg("DiagSeen"), reg("DiagDue")) == (0, 1, 0))
        # 3. 화면별 모습
        for theme, tn in ((2, "dark"), (1, "light")):
            cmd(h, 150 + theme)
            check("테마 저장 " + tn, reg("Theme") == theme)
            px = shot(h, None).getpixel((5, 5))
            check("바탕색이 바뀜", (sum(px) < 200) == (theme == 2), px)
            roll([0] * 5 + [1] + [0] * 4 + [1] + [0] * 3)
            time.sleep(0.8)
            roll([1] * 4 + [0] + [1] * 4, 0.07)
            time.sleep(0.2)
            click(h, 100, Y[0])
            mouse(h, 0x200, 500, 456)
            time.sleep(0.3)
            shot(h, f"{tn}-home-hover.png")
            for i, n in enumerate(names):
                click(h, 100, Y[i])
                mouse(h, 0x200, 225, 300)
                time.sleep(0.35)
                shot(h, f"{tn}-{n}.png")
        # 4. 마우스 조작
        click(h, 100, Y[0])
        click(h, 236 + 616 - 50, 147)
        check("홈 스위치로 끄기", reg("Enabled") == 0)
        mouse(h, 0x200, 225, 300)
        time.sleep(0.4)
        shot(h, "light-off.png")
        click(h, 236 + 616 - 50, 147)
        check("다시 켜기", reg("Enabled") == 1)
        for n, x, y, i in (
            ("휠 튐 보정", 500, 360, 1),
            ("더블 클릭 방지", 500, 456, 2),
            ("포인터 떨림 보정", 500, 552, 3),
            ("스크롤 속도", 560, 260, 4),
            ("버튼 역할", 760, 260, 5),
        ):
            click(h, 100, Y[i])
            mouse(h, 0x200, 225, 300)
            time.sleep(0.4)
            a = shot(h, None)
            click(h, 100, Y[0])
            check("  홈 화면이 다름", ImageChops.difference(a, shot(h, None)).getbbox())
            click(h, x, y)
            mouse(h, 0x200, 225, 300)
            time.sleep(0.4)
            d = ImageChops.difference(a, shot(h, None)).getbbox()
            check("홈에서 바로 가기: " + n, d is None, d)
        click(h, 100, Y[1])
        click(h, 236 + 616 - 40, 173)
        check("강도 '강'", reg("Strength") == 2)
        click(h, 236 + 616 - 138, 173)
        check("강도 '보통'", reg("Strength") == 1)
        # 직접 전환: 버튼과 키 고르기, 방향 표시
        taken = lambda vk=0x87: not (  # 앱이 그 키를 등록해 두었으면 여기서는 등록할 수 없다
            u.RegisterHotKey(None, 9, 0x4000, vk) and u.UnregisterHotKey(None, 9)
        )

        def trig(downs):
            click(h, 714, 173)
            time.sleep(0.4)
            [key(h, v) for v in [0x28] * downs + [0x0D]]
            time.sleep(0.3)

        turn = lambda: (time.sleep(0.2), u.PostMessageW(hook(), 0x312, 1, 0), time.sleep(0.2), reg("TurnShown"))[3]
        click(h, 773, 129)
        check("직접 전환으로 바꾸기", (reg("Manual"), reg("Trig"), reg("TrigKey")) == (1, 0, 0x70) and taken(0x70), reg("TrigKey"))
        for th, tn in ((2, "dark"), (1, "light")):
            cmd(h, 150 + th)
            time.sleep(0.3)
            shot(h, tn + "-manual.png")
        check("방향을 바꾸면 위로", turn() == 1, reg("TurnShown"))
        w = u.FindWindowW("MouseDoctorTurn", None)
        check("  포인터 옆에 표시가 뜸", w and u.IsWindowVisible(w))
        shot(w, "turn-up.png")
        shot(h, "manual-up.png")
        time.sleep(1.2)
        check("  1초 뒤 사라짐", not u.IsWindowVisible(w))
        check("다시 바꾸면 아래로", turn() == 2, reg("TurnShown"))
        shot(w, "turn-down.png")
        trig(2)
        check("옆 버튼으로 고르기", reg("Trig") == 1, reg("Trig"))
        trig(1)
        shot(h, "key-wait.png")
        key(h, 0x41)
        shot(h, "key-refused.png")
        check("글자 키는 받지 않음", (reg("Trig"), reg("TrigKey")) == (1, 0x70), reg("Trig"), reg("TrigKey"))
        key(h, 0x1B)
        key(h, 0x87)
        check("Esc 로 그만두기", reg("Trig") == 1 and not taken(), reg("Trig"))
        trig(1)
        key(h, 0x87)
        time.sleep(0.3)
        check("키 고르기 (F24)", (reg("Trig"), reg("TrigKey")) == (0, 0x87) and taken(), reg("Trig"), reg("TrigKey"))
        shot(h, "key-set.png")
        trig(1)
        check("고르는 동안은 키를 놓아줌", not taken())
        key(h, 0x87)
        time.sleep(0.3)
        check("같은 키를 다시 고를 수 있음", reg("TrigKey") == 0x87 and taken())
        cmd(h, 163)
        time.sleep(0.2)
        check("진단하는 동안은 쉼", not taken())
        cmd(h, 164)
        time.sleep(0.2)
        check("  끝나면 다시 작동", taken())
        cmd(h, 100)
        check("보정을 끄면 키를 놓아줌", not taken())
        cmd(h, 100)
        trig(2)
        click(h, 100, Y[5])
        time.sleep(0.3)
        shot(h, "manual-buttons.png")
        click(h, 750, 229)
        check("버튼 역할 화면에서 휠 화면으로 가기", not u.FindWindowW("#32768", None))
        time.sleep(0.3)
        shot(h, "manual-from-buttons.png")
        click(h, 100, Y[0])
        time.sleep(0.3)
        shot(h, "manual-home.png")
        cmd(h, 102)
        check("트레이에서 강도를 고르면 자동으로", (reg("Manual"), reg("Strength")) == (0, 1) and not taken())
        click(h, 100, Y[4])
        mouse(h, 0x201, 300, 156)
        [mouse(h, 0x200, x, 156) for x in (400, 500, 700, 900)]
        mouse(h, 0x202, 900, 156)
        time.sleep(0.1)
        check("감도를 끝까지 끌기", reg("Sens") == 400, reg("Sens"))
        click(h, 258, 156)
        check("눌러서 감도 최소", reg("Sens") == 25, reg("Sens"))
        click(h, 830, 156)
        check("감도 최대", reg("Sens") == 400, reg("Sens"))
        click(h, 258, 274)
        check("가속 최소", reg("Accel") == 0)
        click(h, 500, 550)
        check("한 칸 단위", reg("Whole") == 1)
        click(h, 800, 44)
        check("기본값으로", (reg("Sens"), reg("Accel"), reg("Whole")) == (100, 5, 0))
        click(h, 100, Y[2])
        click(h, 810, 206)
        check("클릭 자동 끄기", reg("ClickAuto") == 0)
        click(h, 830, 246)
        check("기준 시간 0.12초", reg("ClickMs") == 120, reg("ClickMs"))
        click(h, 451, 205)
        check("+ 는 0.120초에서 멈춤", reg("ClickMs") == 120, reg("ClickMs"))
        click(h, 415, 205)
        check("- 로 0.001초 줄이기", reg("ClickMs") == 119, reg("ClickMs"))
        click(h, 265, 246)
        check("막대 맨 왼쪽은 0.006초", reg("ClickMs") == 6, reg("ClickMs"))
        time.sleep(0.3)
        shot(h, "click-min.png")
        click(h, 415, 205)
        check("- 는 0.006초에서 멈춤", reg("ClickMs") == 6, reg("ClickMs"))
        [click(h, 451, 205) for _ in range(5)]
        check("+ 다섯 번에 0.011초", reg("ClickMs") == 11, reg("ClickMs"))
        click(h, 265 + 558 * 0.5, 246)
        check("막대로 0.063초", reg("ClickMs") == 63, reg("ClickMs"))
        click(h, 451, 205)
        check("+ 로 0.064초", reg("ClickMs") == 64, reg("ClickMs"))
        time.sleep(0.3)
        shot(h, "click-manual.png")
        click(h, 810, 206)
        click(h, 500, 340)
        check("드래그 끊김 막기", reg("Drag") == 1)
        click(h, 500, 130)
        check("두 번 눌림 끄기", reg("Click") == 0)
        time.sleep(0.3)
        shot(h, "light-click-off.png")
        click(h, 500, 340)
        check("꺼진 항목은 눌러도 그대로", reg("Drag") == 1)
        click(h, 500, 130)
        click(h, 100, Y[3])
        click(h, 500, 130)
        check("떨림 막기", reg("Still") == 1)
        click(h, 830, 192)
        check("떨림 10픽셀", reg("StillPx") == 10)
        click(h, 500, 270)
        check("튐 막기", reg("Spike") == 1)
        roles = lambda: struct.unpack("<15I", reg("Buttons"))[:5]
        click(h, 100, Y[5])
        click(h, 750, 185)
        t0 = time.time()
        while not (menu := u.FindWindowW("#32768", None)) and time.time() - t0 < 2:
            time.sleep(0.05)
        t1 = round(time.time() - t0, 2)
        time.sleep(0.3)
        alive = bool(u.FindWindowW("#32768", None))
        trace = [(key(h, v), picked())[1] for v in (0x28, 0x28, 0x28, 0x28, 0x28, 0x0D)]
        time.sleep(0.3)
        check(
            "버튼 역할 메뉴에서 고르기",
            menu and roles()[2] == 4,
            roles(),
            "메뉴가 뜬 시간",
            t1,
            "키를 보낼 때 떠 있음",
            alive,
            "키마다 선택된 항목",
            trace,
        )
        shot(h, "light-pointer-set.png")
        click(h, 100, Y[0])
        mouse(h, 0x200, 225, 300)
        time.sleep(0.4)
        shot(h, "home-set.png")
        cmd(h, 246)
        check("옆 버튼 끄기", roles()[4] == 6, roles())
        click(h, 100, Y[6])
        click(h, 500, 271)
        check("자동 실행 끄기", reg(NEW, RUN) is None)
        click(h, 500, 271)
        check("자동 실행 켜기", reg(NEW, RUN) is not None)
        click(h, 236 + 616 - 286 + 44, 200)
        check("시스템 테마", reg("Theme") == 0)
        click(h, 790, 413)
        check("진단 기록 저장", os.path.exists(os.path.join(data(), "wheel-log.csv")))
        # 언어: 메뉴에서 고르면 바로 바뀌고, 창 이름과 저장값도 따라간다
        name = lambda: (lambda b: (u.GetWindowTextW(h, b, 80), b.value)[1])(ctypes.create_unicode_buffer(80))
        for keys, want in (
            (3 if LANG == 0x12 else 2, 0x1B - LANG),
            (1, 0),
            (2 if LANG == 0x12 else 3, LANG),
        ):
            click(h, 760, 129)
            time.sleep(0.4)
            [key(h, v) for v in [0x28] * keys + [0x0D]]
            time.sleep(0.4)
            lang = want or ctypes.windll.kernel32.GetUserDefaultUILanguage() & 0x3FF
            check(
                "언어 바꾸기",
                reg("Lang") == want and name() == ("마우스닥터 Test" if lang == 0x12 else "MouseDoctor Test"),
                reg("Lang"),
                want,
                name(),
            )
            shot(h, f"lang-{want}.png")
        click(h, 100, Y[7])
        for y, want in (
            (267, "https://edenovagames.com/"),
            (329, "https://discord.gg/y9m83Y4SRe"),
            (391, "mailto:edenovagames@gmail.com"),
        ):
            click(h, 400, y)
            check("링크", reg("LastLink") == want, reg("LastLink"))
        click(h, 805, 391)
        check("메일 복사", reg("LastLink") == "copy:edenovagames@gmail.com")
        shot(h, "about-copied.png")
        # 5. 키보드
        cmd(h, 121)
        key(h, 9)
        [key(h, 9) for _ in range(8)]
        shot(h, "limit-key.png")
        [key(h, 9) for _ in range(3)]
        shot(h, "focus.png")
        key(h, 0x20)
        check("키보드로 강도 '약' 고르기", reg("Strength") == 0, reg("Strength"))
        cmd(h, 124)
        [key(h, 9) for _ in range(10)]
        key(h, 0x27)
        check("키보드로 슬라이더 옮기기", reg("Sens") == 105, reg("Sens"))
        # 6. 닫기, 다시 열기
        roll([i // 9 % 2 for i in range(520)], 0.004)
        left = [f for f in LEARNED if os.path.exists(os.path.join(data(), f))]
        check("휠을 굴린 기록을 남기지 않음", not left, left)
        u.PostMessageW(h, 0x10, 0, 0)
        time.sleep(0.4)
        check("닫으면 트레이로", p.poll() is None and not u.IsWindowVisible(h))
        subprocess.run([exe, FLAG], timeout=5)
        time.sleep(0.5)
        check("다시 실행하면 창이 열림", u.IsWindowVisible(h))
        shot(h, "reopened.png")
        quit(p)
    if PART in (None, "2"):
        # 6-0. 보정 기록 초기화: 고른 것만 0 이 되고 설정과 학습은 그대로
        q8 = lambda n: struct.unpack("<Q", reg(n) or bytes(8))[0] if not isinstance(reg(n), int) else reg(n)
        btns = lambda: struct.unpack("<15I", reg("Buttons"))
        got = lambda: (q8("Fixed"), btns()[5:], q8("PtrFixed"))
        clean()
        seedreg(Theme=2, GuideSeen=2, Enabled=1, Sens=140, ClickAuto=0, ClickMs=33)
        k = winreg.CreateKey(HK, "Software\\" + NEW)
        full = (1234, (5, 1, 0, 0, 0, 2, 0, 0, 0, 0), 77)
        winreg.SetValueEx(k, "Fixed", 0, winreg.REG_QWORD, 1234)
        winreg.SetValueEx(k, "PtrFixed", 0, winreg.REG_QWORD, 77)
        winreg.SetValueEx(k, "Buttons", 0, winreg.REG_BINARY, struct.pack("<15I", 0, 0, 4, 0, 0, *full[1]))
        k.Close()
        p, h = start()
        click(h, 100, Y[6])
        time.sleep(0.3)
        shot(h, "dark-settings-reset.png")
        click(h, 790, 484)
        time.sleep(0.3)
        shot(h, "reset-dark.png")
        click(h, 260, 462)
        cmd(h, 101)
        cmd(h, 102)
        check("초기화: 취소하면 그대로", got() == full, got())
        click(h, 790, 484)
        key(h, 0x1B)
        cmd(h, 101)
        cmd(h, 102)
        check("  Esc 도 그대로", got() == full, got())
        click(h, 790, 484)
        [click(h, 440, 238 + 64 * i) for i in range(3)]
        time.sleep(0.3)
        shot(h, "reset-none.png")
        click(h, 600, 462)
        cmd(h, 101)
        cmd(h, 102)
        check("  아무것도 고르지 않으면 초기화되지 않음", got() == full, got())
        click(h, 440, 238 + 64)
        click(h, 600, 462)
        check("  고른 것만 0 (더블 클릭)", got() == (1234, (0,) * 10, 77), got())
        cmd(h, 151)
        click(h, 790, 484)
        time.sleep(0.3)
        shot(h, "reset-light.png")
        [key(h, 9) for _ in range(1)]
        key(h, 0x0D)
        time.sleep(0.2)
        check("  키보드로 모두 초기화", got() == (0, (0,) * 10, 0), got())
        check(
            "  설정은 그대로",
            (reg("Sens"), reg("ClickMs"), btns()[2]) == (140, 33, 4),
            reg("Sens"),
            reg("ClickMs"),
            btns()[:5],
        )
        roll([0] * 5 + [1] + [0] * 5)
        time.sleep(0.2)
        cmd(h, 101)
        cmd(h, 102)
        check("  다시 1부터 셈", q8("Fixed") == 1, q8("Fixed"))
        click(h, 100, Y[0])
        time.sleep(0.3)
        shot(h, "reset-home.png")
        quit(p)
        # 6-1. 글 읽는 창 (라이선스 전문, 업데이트 내역)
        clean()
        seedreg(Theme=2, GuideSeen=2)
        p, h = start()
        click(h, 100, Y[7])
        click(h, 805, 388)
        at = lambda: reg("SheetAt")
        wheel = lambda d: (u.PostMessageW(h, 0x20A, (d & 0xFFFF) << 16, 0), time.sleep(0.6))
        blob = open(exe, "rb").read()
        check(
            "전문과 업데이트 내역이 실행 파일에 그대로 들어 있음",
            all(
                open(os.path.join(root, *f), "rb").read() in blob
                for f in (("LICENSE",), ("src", "licenses", "microsoft-stl.txt"), ("CHANGELOG.md",), ("CHANGELOG.ko.md",))
            ),
        )
        for th, tn in ((2, "dark"), (1, "light")):
            cmd(h, 150 + th)
            click(h, 400, 444)
            time.sleep(0.3)
            shot(h, tn + "-changes.png")
            cmd(h, 162)
            click(h, 400, 500)
            time.sleep(0.3)
            shot(h, tn + "-license.png")
            cmd(h, 162)
        click(h, 400, 500)
        top = at()
        most = reg("SheetMax")
        check("라이선스 창이 맨 위에서 열리고 스크롤이 있음", top == 0 and most > 500, top, most)
        click(h, 400, 276)
        check("뒤의 단추는 눌리지 않음", reg("LastLink").startswith("copy:"), reg("LastLink"))
        wheel(-120)
        check("휠을 아래로 굴리면 내려감", at() == 72, at())
        wheel(-30)
        check("작은 휠 값도 그만큼", at() == 90, at())
        wheel(1200)
        check("맨 위에서 멈춤", at() == 0, at())
        key(h, 0x22)
        time.sleep(0.6)
        check("Page Down", at() == 337, at())
        shot(h, "license-mid.png")
        for i in range(20):
            key(h, 0x22)
            time.sleep(0.5)
            if i in (4, 16, 17, 18, 19):
                shot(h, "license-%d.png" % i)
        key(h, 0x23)
        time.sleep(0.8)
        check("End 로 맨 끝까지", at() == most, at(), most)
        shot(h, "license-end.png")
        key(h, 0x24)
        time.sleep(0.8)
        check("Home", at() == 0, at())
        mouse(h, 0x201, 743, 140)
        mouse(h, 0x200, 743, 300)
        mid = at()
        mouse(h, 0x200, 743, 600)
        low = at()
        mouse(h, 0x202, 743, 600)
        check("막대를 끌어 스크롤", 0 < mid < most and low == most, mid, low, most)
        click(h, 690, 542)
        click(h, 400, 276)
        check("닫기를 누르면 정보 화면으로", reg("LastLink") == "https://edenovagames.com/", reg("LastLink"))
        click(h, 400, 444)
        check("업데이트 내역은 맨 위에서 열림", at() == 0 and reg("SheetMax") < most, reg("SheetMax"))
        key(h, 0x1B)
        time.sleep(0.2)
        click(h, 400, 332)
        check("Esc 로 닫기", reg("LastLink").startswith("https://discord"), reg("LastLink"))
        click(h, 400, 500)
        key(h, 0x20)
        time.sleep(0.2)
        click(h, 400, 276)
        check("스페이스로 닫기", reg("LastLink") == "https://edenovagames.com/", reg("LastLink"))
        quit(p)
        # 6-1-1. 휠 튐 보정의 한계 설명: 올리면 뜨고 떼면 흔적 없이 사라진다
        for th, tn in ((2, "dark"), (1, "light")):
            clean()
            seedreg(Theme=th, GuideSeen=2)
            p, h = start()
            click(h, 100, Y[1])
            mouse(h, 0x200, 224, 612)
            time.sleep(0.4)
            a = shot(h, None)
            mouse(h, 0x200, 800, 44)
            time.sleep(0.4)
            b = shot(h, tn + "-limit.png")
            mouse(h, 0x200, 224, 612)
            time.sleep(0.4)
            c = shot(h, None)
            tip = (
                lambda q, least=3: ImageChops.difference(panel(a), panel(q))
                .convert("L")
                .point(lambda v: 255 if v > least else 0)
                .getbbox()
            )
            t = tip(b, 16)
            t = t and tuple(round(v / K) for v in t)
            check("한계 설명이 뜸", t and t[0] > 300 and t[1] < 44 and 130 < t[3] < 184, t)
            check("  떼면 흔적 없이 사라짐", tip(c) is None, tip(c))
            quit(p)
        # 6-2. 창 크기, 최대화, 전체 화면
        u.GetWindowLongW.restype = ctypes.c_long
        cr = lambda: (lambda r: (u.GetClientRect(h, ctypes.byref(r)), (r.right, r.bottom))[1])(W.RECT())
        wr = lambda: (lambda r: (u.GetWindowRect(h, ctypes.byref(r)), (r.left, r.top, r.right, r.bottom))[1])(W.RECT())

        def zoom():
            return place(h)

        raw = lambda x, y: (u.PostMessageW(h, 0x200, 0, y << 16 | x), time.sleep(1.2))

        def light(im, x, y, r=90):
            c = im.crop((max(0, x - r), max(0, y - r), x + r, y + r)).convert("L").resize((1, 1), Image.BOX)
            return c.getpixel((0, 0))

        def size(w, hh):
            u.SetWindowPos(W.HWND(h), None, 40, 40, w, hh, 0x14)
            time.sleep(0.4)
            return zoom()

        clean()
        seedreg(Theme=2, GuideSeen=2, ClickAuto=0, ClickMs=3)
        p, h = start()
        click(h, 100, Y[2])
        click(h, 500, 340)
        check(
            "하한보다 짧게 저장된 값은 0.006초로", reg("Drag") == 1 and reg("ClickMs") == 6, reg("Drag"), reg("ClickMs")
        )
        quit(p)
        clean()
        seedreg(Theme=2, GuideSeen=2)
        p, h = start()
        small = cr()
        base = wr()
        check(
            "작은 창: 여백 없이 조작 화면만",
            small == (968, 717) and (OX, OY) == (0, 35) and wr()[2] - wr()[0] == 968,
            small,
            (OX, OY, K),
        )
        a = shot(h, "small-home.png")
        for w, hh in ((300, 200), (1500, 900)):
            size(w, hh)
            check("크기를 바꿀 수 없음", cr() == small, (w, hh), cr())
        check(
            "  테두리를 끌 수 없음",
            not u.GetWindowLongW(h, -16) & 0x40000
            and all(
                u.SendMessageW(h, 0x84, 0, (y & 0xFFFF) << 16 | x & 0xFFFF) not in range(10, 18)
                for x, y in ((wr()[2] - 2, 300), (wr()[2] - 2, wr()[3] - 2), (300, wr()[3] - 2))
            ),
        )
        base = wr()
        click(h, 100, 533)
        click(h, 699, 200)
        check("작은 창에서 누른 곳이 맞음 (설정 > 라이트)", reg("Theme") == 1, reg("Theme"))
        time.sleep(0.4)
        shot(h, "small-light.png")
        click(h, 790, 200)
        key(h, 0x7A)
        key(h, 0x1B)
        check("F11 과 Esc 로는 창 크기가 바뀌지 않음", cr() == small)
        work = W.RECT()
        u.SystemParametersInfoW(0x30, 0, ctypes.byref(work), 0)
        area = (work.left, work.top, work.right, work.bottom)
        mon = (u.GetSystemMetrics(0), u.GetSystemMetrics(1))
        inner = lambda: (lambda q: (u.ClientToScreen(h, ctypes.byref(q)), (q.x, q.y, q.x + cr()[0], q.y + cr()[1]))[1])(
            W.POINT(0, 0)
        )
        big = lambda: u.IsZoomed(h) and inner() == area
        u.PostMessageW(h, 0xA3, 2, (wr()[1] + 12) << 16 | (wr()[0] + 400) & 0xFFFF)
        time.sleep(0.5)
        full = cr()
        check("맨 위를 두 번 누르면 작업 표시줄을 뺀 화면으로 최대화", big(), inner(), area, "화면", mon)
        v = zoom()
        time.sleep(0.6)
        say("배율", round(K, 2), "조작 화면", v, "위치", (OX, OY))
        check("최대화해도 조작 화면은 1.2배까지만", 1.1 <= K <= 1.2 and v[0] <= 1056, v)
        for i, n in enumerate(names):
            click(h, 100, Y[i])
            mouse(h, 0x200, 225, 300)
            if i < 2:
                roll([0] * 7 + [1] + [0] * 6 + [1] + [0] * 9, 0.035)
            time.sleep(0.3 if i else 0.05)
            shot(h, f"full-{n}.png")
        raw(260, 700)
        a = shot(h, "bg-left.png")
        dif = lambda p, q, box: sum(ImageChops.difference(p.crop(box), q.crop(box)).convert("L").histogram()[4:])
        side = (0, 0, OX - 40, full[1])

        def blocks(p, q):
            m = [
                [
                    ImageStat.Stat(
                        x.crop(
                            (side[2] * i // 3, side[3] * j // 10, side[2] * (i + 1) // 3, side[3] * (j + 1) // 10)
                        ).convert("L")
                    ).mean[0]
                    for i in range(3)
                    for j in range(10)
                ]
                for x in (p, q)
            ]
            return round(max(abs(a - b) for a, b in zip(*m)), 2)  # 넓은 칸 서른 개의 평균 밝기 차이 중 가장 큰 것

        def edges(im):
            c = im.crop(side).convert("L")
            return sum(
                ImageChops.difference(
                    c.crop((0, 0, c.width - 4, c.height - 4)), c.crop((4, 4, c.width, c.height))
                ).histogram()[7:]
            )  # 또렷한 선이나 점이 있으면 커진다

        check("배경에 선이나 점 무늬가 없음", edges(a) < 50, edges(a))
        l0 = light(a, 260, 700), light(a, full[0] - 260, 700)
        raw(full[0] - 260, 700)
        c = shot(h, "bg-right.png")
        l1 = light(c, 260, 700), light(c, full[0] - 260, 700)
        check("커서 쪽이 밝아짐", l0[0] > l0[1] + 5 and l1[1] > l1[0] + 5, l0, l1)
        d0 = dif(shot(h, None), c, (OX + 300, OY + 200, OX + 700, OY + 500))
        check("조작 화면 안은 흔들리지 않음", d0 < 400, d0)
        raw(300, 300)
        a = shot(h, None)
        u.PostMessageW(h, 0x201, 1, 300 << 16 | 300)
        u.PostMessageW(h, 0x202, 0, 300 << 16 | 300)
        time.sleep(0.3)
        b = shot(h, None)
        check("눌러도 배경이 출렁이지 않음", blocks(a, b) < 1, blocks(a, b))
        time.sleep(6)
        c = shot(h, None)
        check("배경이 천천히 움직임", 0.2 < blocks(a, c) < 6, blocks(a, c))
        say("전체 화면 그리기", reg("FrameUs"), "us, 일부만", reg("PartUs"), "us")
        click(h, 100, Y[7])
        click(h, 400, 500)
        time.sleep(0.3)
        shot(h, "full-license.png")
        key(h, 0x1B)
        time.sleep(0.3)
        check("Esc 는 글 읽는 창만 닫음", cr() == full, cr())
        u.PostMessageW(h, 0xA3, 2, 12 << 16 | 400)
        time.sleep(0.5)
        check("다시 두 번 누르면 돌아옴", wr() == base, wr())
        zoom()
        click(h, 800, -11)
        time.sleep(0.4)
        check("최대화 단추", big())
        place(h)
        shot(h, "full-bar.png")
        click(h, 800, -11)
        time.sleep(0.4)
        check("  다시 누르면 돌아옴", wr() == base, wr())
        place(h)
        click(h, 800, -11)
        time.sleep(0.4)
        u.PostMessageW(h, 0x10, 0, 0)
        time.sleep(0.4)
        subprocess.run([exe, FLAG], timeout=5)
        for _ in range(60):  # 다른 검사와 함께 돌면 늦게 열릴 수 있다
            if u.IsWindowVisible(h):
                break
            time.sleep(0.05)
        time.sleep(0.5)
        check("최대화한 채 닫았다 열어도 최대화", u.IsWindowVisible(h) and big(), inner(), u.IsWindowVisible(h))
        u.ShowWindow(h, 6)
        time.sleep(0.4)
        u.ShowWindow(h, 9)
        time.sleep(0.5)
        check("  내렸다 올려도 최대화", big(), inner())
        u.PostMessageW(h, 0x112, 0xF120, 0)
        time.sleep(0.5)
        check("  이전 크기로", wr() == base, wr())
        # 앱이 그린 창 단추와, 제목 줄 노릇을 하는 곳
        place(h)
        click(h, 100, Y[0])
        ht = lambda x, y: u.SendMessageW(
            h, 0x84, 0, (int(y * K + OY + wr()[1]) & 0xFFFF) << 16 | int(x * K + OX + wr()[0]) & 0xFFFF
        )
        spots = {"빈 곳": ((400, -16), (110, 41), (500, 40))}
        check(
            "단추 줄, 제목 둘레를 끌면 창이 움직임",
            all(ht(*q) == 2 for v in spots.values() for q in v),
            {k: [ht(*q) for q in v] for k, v in spots.items()},
        )
        check(
            "  단추와 본문은 그대로 눌림",
            all(ht(*q) == 1 for q in ((758, -11), (800, -11), (842, -11), (100, Y[1]), (500, 300), (800, 44))),
        )
        mouse(h, 0x200, 842, -11)
        time.sleep(0.3)
        shot(h, "bar-close.png")
        mouse(h, 0x200, 224, 612)
        [key(h, 9) for _ in range(8)]
        click(h, 758, -11)
        time.sleep(0.4)
        check("최소화 단추", u.IsIconic(h))
        u.ShowWindow(h, 9)
        time.sleep(0.4)
        check("  되돌리면 그대로", wr() == base, wr())
        click(h, 842, -11)
        time.sleep(0.4)
        check("닫기 단추는 트레이로", p.poll() is None and not u.IsWindowVisible(h))
        u.PostMessageW(h, 0x8002, 0, 0)
        time.sleep(0.5)
        cmd(h, 108)
        check("안내가 떠 있어도 창 단추가 눌림", ht(400, 300) == 1 and ht(400, -16) == 2)
        shot(h, "guide-bar.png")
        click(h, 842, -11)
        time.sleep(0.4)
        check("  닫기", not u.IsWindowVisible(h))
        u.PostMessageW(h, 0x8002, 0, 0)
        time.sleep(0.5)
        for n, f in (
            ("최대화 단추", lambda: u.PostMessageW(h, 0x112, 0xF030, 0)),
            ("제목 줄 두 번 누르기", lambda: u.PostMessageW(h, 0x112, 0xF032, 0)),
            ("바로 최대화", lambda: u.ShowWindow(h, 3)),
        ):
            f()
            time.sleep(0.6)
            check(n, big(), inner())
            u.PostMessageW(h, 0x112, 0xF120, 0)
            time.sleep(0.5)
            check("  돌아옴", wr() == base and cr() == small, wr())
        u.ShowWindow(h, 6)
        time.sleep(0.3)
        u.ShowWindow(h, 9)
        time.sleep(0.4)
        check("작업 표시줄로 내렸다 올려도 그대로", wr() == base, wr())
        u.PostMessageW(h, 0x10, 0, 0)
        time.sleep(0.3)
        quit(p)
        p, h = start("--tray")
        check("트레이로 시작", not u.IsWindowVisible(h))
        u.PostMessageW(h, 0x8002, 0, 0)
        time.sleep(0.5)
        check("위치를 기억함", u.IsWindowVisible(h) and wr() == base, wr())
        quit(p)
        # 예전 버전이 저장한 큰 창, 최대화, 화면 밖으로 걸친 위치
        with winreg.CreateKey(HK, "Software\\" + NEW) as k:
            winreg.SetValueEx(
                k,
                "Window",
                0,
                winreg.REG_BINARY,
                struct.pack("<11i", 44, 0, 3, -1, -1, -1, -1, 200, mon[1] - 500, 1700, mon[1] + 400),
            )
        p, h = start()
        r = wr()
        check(
            "예전에 저장한 크기와 최대화는 잊고 화면 안에 놓임",
            cr() == small and not u.IsZoomed(h) and r[0] == 200 and r[3] <= mon[1],
            r,
        )
        quit(p)
        clean()
        seedreg(Theme=2, GuideSeen=2)
        seedreg(AnySize=1)
        p, h = start()
        size(1152, 2048)
        u.SendMessageW(h, 5, 2, 2048 << 16 | 1152)
        time.sleep(0.4)
        place(h, full=True)
        raw(600, 1800)
        shot(h, "tall-home.png")
        click(h, 100, Y[4])
        shot(h, "tall-scroll.png")
        click(h, 100, Y[1])
        shot(h, "tall-wheel.png")
        quit(p)
        K = 1.0
        OX = OY = 0
        # 7. 다른 화면 배율
        for d in (120, 144, 192):
            clean()
            seedreg(Theme=2 if d != 144 else 1, GuideSeen=2)
            p, h = start(f"--dpi={d}")
            click(h, 100, Y[2] if d != 192 else Y[7])
            time.sleep(0.3)
            shot(h, f"dpi{d}.png")
            # 일부만 다시 그린 화면과 누를 때 전체를 다시 그린 화면이 같아야 누를 때 흔들려 보이지 않는다
            click(h, 100, Y[3])
            mouse(h, 0x200, 224, 612)
            time.sleep(0.3)
            for x, y in ((100, Y[0]), (100, Y[4]), (500, 130), (500, 270), (224, 612)):
                mouse(h, 0x200, x, y)
                time.sleep(0.15)
            time.sleep(0.2)
            a = shot(h, None)
            click(h, 224, 612)
            b = shot(h, None)
            n = sum(ImageChops.difference(panel(a), panel(b)).convert("L").histogram()[13:])
            check(f"누를 때 글자가 흔들리지 않음 ({d})", n < 20, n)
            quit(p)
            OX = OY = 0
    if PART in (None, "3"):
        # 8. 마우스 진단: 안내를 마친 뒤 네 가지를 모두 재고 맞는 설정을 고르는지
        at = lambda: (reg("DiagStep"), reg("DiagAt"))
        LAB = ("Strength", "Sens", "Click", "ClickAuto", "ClickMs", "Drag", "Still", "StillPx", "Spike")
        vals = lambda: tuple(map(reg, LAB))
        ups = []
        gaps = []  # 실제로 보낸 떨림 간격(ms). time.sleep(.02) 는 컴퓨터 상태에 따라 20~45ms 가 된다

        def btn(d, w):
            t = time.perf_counter() * 1000
            u.PostMessageW(hook(), 0x8009, 0, d)
            if d and ups and t - ups[-1] < 200:
                gaps.append(t - ups[-1])
            if not d:
                ups.append(t)
            time.sleep(w)

        mv = lambda x, y, w: (u.PostMessageW(hook(), 0x800A, x & 0xFFFFFFFF, y & 0xFFFFFFFF), time.sleep(w))

        def step(want, name, sec=9):
            t = time.time()
            while at() != want and time.time() - t < sec:
                time.sleep(0.03)
            check(name, at() == want, at(), want)

        def tap(n, twice=(), pic=None):
            for i in range(n):
                btn(1, 0.05)
                btn(0, 0.02 if i in twice else 0.33)
                if i in twice:
                    btn(1, 0.005)
                    btn(0, 0.33)
                if i == 12 and pic:
                    shot(h, pic)

        clean()
        seedreg(Theme=2)
        p, h = start()
        [click(h, 640, 514) for _ in range(5)]
        step((1, 0), "안내를 다 넘기면 진단이 열림")
        shot(h, "diag-choose.png")
        click(h, 640, 514)
        check("고르지 않으면 시작되지 않음", at() == (1, 0))
        u.PostMessageW(h, 0x10, 0, 0)
        time.sleep(0.4)
        subprocess.run([exe, FLAG], timeout=5)
        time.sleep(0.5)
        check("고르다가 창을 닫으면 다음에 다시 열림", at() == (1, 0) and u.IsWindowVisible(h), at())
        [click(h, 400, 192 + 64 * i) for i in range(4)]
        time.sleep(0.3)
        shot(h, "diag-chosen.png")
        click(h, 640, 514)
        step((2, 0), "휠부터 잼")
        roll([0] * 21 + [1] + [0] * 40 + [1] + [0] * 30, 0.012)
        time.sleep(0.1)
        shot(h, "diag-wheel.png")
        roll([0] * 8 + [1] + [0] * 40 + [1] * 2 + [0] * 5, 0.012)
        time.sleep(1.2)
        check("149칸에서는 넘어가지 않음", at() == (2, 0), at())
        roll([0], 0.01)
        step((2, 1), "150칸을 채우면 반대 방향")
        roll([0] * 16, 0.012)
        time.sleep(0.1)
        shot(h, "diag-wrong.png")
        roll([1] * 41 + [0] * 2 + [1] * 40 + [0] * 2 + [1] * 30 + [0] * 2 + [1] * 33, 0.012)
        step((2, 10), "더블 클릭")
        tap(14, (4, 13), "diag-click.png")
        time.sleep(0.35)
        shot(h, "diag-click-end.png")
        step((2, 20), "두 번 눌림이 2번 나오면 바로 드래그로")
        btn(1, 2)
        btn(0, 0.02)
        btn(1, 2.5)
        shot(h, "diag-drag.png")
        step((2, 30), "포인터 떨림")
        btn(0, 0)
        time.sleep(2.2)
        [mv(2 if i % 2 else -2, 0, 0.1) for i in range(12)]
        shot(h, "diag-still.png")
        step((2, 31), "포인터 튐")
        t = time.time()
        i = 0
        while at() == (2, 31) and time.time() - t < 14:
            i += 1
            mv(600 if i == 150 else 4, 1, 0.01)
            if i == 200:
                shot(h, "diag-spike.png")
        step((3, 0), "결과")
        time.sleep(0.2)
        shot(h, "diag-result.png")
        v = vals()
        ms = min(90, max(40, max(gaps) * 1.5 + 5.5))
        check(
            "재 본 대로 설정됨",
            v[:4] + v[5:] == (1, 100, 1, 0, 1, 1, 3, 1) and abs(v[4] - ms) <= 3,
            dict(zip(LAB, v)),
            "보낸 간격",
            [round(x) for x in gaps],
            "기준 시간 예상",
            round(ms),
        )
        check("마친 것으로 기록", (reg("DiagSeen"), reg("DiagDue")) == (1, 0))
        click(h, 200, 514)
        check("되돌리면 처음 설정", vals() == (1, 100, 1, 1, 50, 0, 0, 3, 0) and at() == (1, 0), vals())
        shot(h, "diag-undone.png")
        quit(p)
        # 고장이 없을 때, 건너뛰기, 그만두기, 라이트 테마
        clean()
        seedreg(Theme=1, GuideSeen=2, Enabled=0)
        p, h = start()
        time.sleep(0.2)
        check("안내를 이미 본 사람에게는 저절로 뜨지 않음", at() == (None, None), at())
        click(h, 800, 44)
        step((1, 0), "홈의 단추로 열기")
        click(h, 400, 192)
        click(h, 400, 256)
        click(h, 400, 384)
        time.sleep(0.3)
        shot(h, "diag-light-chosen.png")
        a = (1, 100, 1, 1, 50, 0, 0, 3, 0)
        click(h, 640, 514)
        roll([0] * 151, 0.012)
        step((2, 1), "꺼 두어도 잼")
        roll([1] * 90, 0.012)
        time.sleep(0.1)
        shot(h, "diag-light-wheel.png")
        roll([1] * 61, 0.012)
        step((2, 10), "더블 클릭으로")
        [(btn(1, 0.03), btn(0, 0.22)) for _ in range(59)]
        time.sleep(1.5)
        check("고장이 없으면 59번에서는 넘어가지 않음", at() == (2, 10), at())
        btn(1, 0.03)
        btn(0, 0.22)
        step((2, 30), "60번을 채우면 다음")
        click(h, 640, 514)
        step((3, 0), "마지막을 건너뛰면 결과")
        time.sleep(0.2)
        shot(h, "diag-light-none.png")
        check("고장이 없으면 그대로", vals() == a and reg("Enabled") == 0, vals())
        click(h, 640, 514)
        check("완료", at() == (0, 0), at())
        cmd(h, 163)
        click(h, 400, 192)
        click(h, 640, 514)
        roll([0] * 10 + [1] + [0] * 140, 0.012)
        step((2, 1), "다시 재기")
        click(h, 200, 514)
        check("도중에 그만두면 바뀌지 않음", vals() == a and at() == (0, 0), vals(), at())
        cmd(h, 163)
        click(h, 400, 192)
        key(h, 0x20)
        check("스페이스로 고르기와 풀기", at() == (1, 0))
        click(h, 400, 192)
        key(h, 9)
        [key(h, 9) for _ in range(5)]
        key(h, 0x0D)
        check("키보드로 시작", at() == (2, 0), at())
        roll([0] * 10 + [1] + [0] * 10 + [1] + [0] * 129, 0.012)
        step((2, 1), "반대 방향")
        roll([1] * 151, 0.012)
        step((3, 0), "하나만 골랐을 때")
        check("고장을 찾으면 꺼 둔 보정도 켬", reg("Enabled") == 1, reg("Enabled"))
        time.sleep(0.2)
        shot(h, "diag-light-one.png")
        cmd(h, 168)
        click(h, 400, 192)
        click(h, 400, 192)
        click(h, 640, 514)
        [
            (roll(([d] * 7 + [1 - d]) * 18 + [d] * 7, 0.012), step(w, n))
            for d, w, n in ((0, (2, 1), "심하게 튀는 휠"), (1, (3, 0), "  결과"))
        ]
        time.sleep(0.2)
        shot(h, "diag-severe.png")

        # 스크롤 속도: 초록 줄까지 굴려 맞춘다. 배율이 커지면 굴릴 칸이 줄어든다
        def speed(pic):
            n = 0
            t = time.time()
            time.sleep(0.2)
            while at() == (2, 40) and time.time() - t < 60:
                away, one = reg("SpeedAway") / 100 - 100, reg("SpeedSens") / 100
                k = min(6, max(1, round(abs(away) / one)))
                n += 1
                if abs(away) < 1.4:
                    time.sleep(0.1)
                    continue
                roll([0 if away > 0 else 1] * k, 0.025)
                time.sleep(0.22)
                if n == 3:
                    shot(h, pic)
            return round(time.time() - t, 1)

        cmd(h, 163)
        click(h, 400, 448)
        click(h, 640, 514)
        step((2, 40), "스크롤 속도")
        time.sleep(0.2)
        shot(h, "diag-speed-start.png")
        n = speed("diag-speed.png")
        step((3, 0), "  결과", 4)
        time.sleep(0.2)
        shot(h, "diag-speed-end.png")
        check("  감도를 올림", 150 <= reg("Sens") <= 320, reg("Sens"), n)
        click(h, 200, 514)
        check("  되돌리기", reg("Sens") == 100, reg("Sens"))
        cmd(h, 165)
        step((2, 40), "  다시 재기")
        click(h, 640, 514)
        step((3, 0), "  건너뛰기")
        check("  그대로", reg("Sens") == 100, reg("Sens"))
        cmd(h, 167)
        quit(p)
finally:
    if p and p.poll() is None:
        p.kill()
        check("강제로 끝냄", False)
    clean()
    say("ALL PASS" if all(ok) else "SOME FAILED", sum(ok), "/", len(ok))
    log.close()
