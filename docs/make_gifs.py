"""README 의 GIF 를 실제 앱을 움직여 다시 만든다. 화면에 뜨지 않도록 run_hidden.py 로 실행한다:
python -I run_hidden.py -- python docs/make_gifs.py <en|ko> [demo wheel manual diagnosis tour]
실행 파일은 환경 변수 MM_EXE(처음 값 MouseDoctor.exe)로 정한다. Pillow 와 ffmpeg 가 필요하다. 언어 둘은 1초 간격으로 함께 돌려도 된다.
마우스 신호는 모두 여기서 지어낸 것이다. demo 는 그 신호를 받은 앱이 실제로 내보낸 값으로 그린다."""

import ctypes, os, random, shutil, struct, subprocess, sys, tempfile, threading, time, winreg
from ctypes import wintypes as W
from PIL import Image, ImageDraw, ImageFont

u, g = ctypes.WinDLL("user32"), ctypes.WinDLL("gdi32")
u.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
u.FindWindowW.restype = u.FindWindowExW.restype = u.GetDC.restype = W.HWND
u.FindWindowExW.argtypes = [W.HWND, W.HWND, W.LPCWSTR, W.LPCWSTR]
u.PostMessageW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM]
u.ReleaseDC.argtypes = [W.HWND, W.HANDLE]
u.PrintWindow.argtypes = [W.HWND, ctypes.c_void_p, W.UINT]
for f in (g.CreateCompatibleDC, g.CreateCompatibleBitmap, g.SelectObject):
    f.restype = ctypes.c_void_p
g.CreateCompatibleDC.argtypes = [ctypes.c_void_p]
g.CreateCompatibleBitmap.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int]
g.SelectObject.argtypes = [ctypes.c_void_p] * 2
g.GetDIBits.argtypes = [ctypes.c_void_p, ctypes.c_void_p, W.UINT, W.UINT, ctypes.c_void_p, ctypes.c_void_p, W.UINT]
g.DeleteObject.argtypes = g.DeleteDC.argtypes = [ctypes.c_void_p]

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
exe = os.path.join(root, os.environ.get("MM_EXE", "MouseDoctor.exe"))
lang = sys.argv[1]
want = sys.argv[2:] or ["demo", "wheel", "manual", "diagnosis", "tour"]
FLAG = {"en": "--test2", "ko": "--test3"}[lang]
NAME = "MouseDoctor-Test" + FLAG[6:]
HK = winreg.HKEY_CURRENT_USER
data = os.path.join(os.environ["LOCALAPPDATA"], NAME)
FPS = 15


def reg(n):
    try:
        with winreg.OpenKey(HK, "Software\\" + NAME) as k:
            return winreg.QueryValueEx(k, n)[0]
    except OSError:
        return None


def clean():
    subprocess.run(["reg", "delete", "HKCU\\Software\\" + NAME, "/f"], capture_output=True)
    run = r"HKCU\Software\Microsoft\Windows\CurrentVersion\Run"
    subprocess.run(["reg", "delete", run, "/v", NAME, "/f"], capture_output=True)
    shutil.rmtree(data, ignore_errors=True)


def grab(h):
    r = W.RECT()
    u.GetClientRect(h, ctypes.byref(r))
    menu = h != main
    if menu:
        u.GetWindowRect(h, ctypes.byref(r))
    w, hh = r.right - r.left, r.bottom - r.top
    dc, s = g.CreateCompatibleDC(None), u.GetDC(None)
    bm = g.CreateCompatibleBitmap(s, w, hh)
    o = g.SelectObject(dc, bm)
    u.PrintWindow(h, dc, 2 if menu else 3)
    bi = (ctypes.c_uint32 * 10)(40, w, (-hh) & 0xFFFFFFFF, 1 | 32 << 16)
    buf = ctypes.create_string_buffer(w * hh * 4)
    g.GetDIBits(dc, bm, 0, hh, buf, bi, 0)
    im = Image.frombuffer("RGB", (w, hh), buf, "raw", "BGRX", 0, 1).copy()
    g.SelectObject(dc, o)
    g.DeleteObject(bm)
    g.DeleteDC(dc)
    u.ReleaseDC(None, s)
    return im


ARROW = [(0, 0), (0, 17), (4, 13), (7, 20), (10, 19), (7, 12), (12, 12)]


def cursor(im, x, y, down):
    big = Image.new("RGBA", (240, 240))
    d = ImageDraw.Draw(big)
    if down:
        d.ellipse((30, 30, 170, 170), fill=(39, 245, 152, 90))
    d.polygon([(100 + a * 5, 100 + b * 5) for a, b in ARROW], fill="white", outline="black", width=5)
    s = big.resize((60, 60), Image.LANCZOS)
    im.paste(s, (int(x) - 25, int(y) - 25), s)


keycap = [0]  # 0 숨김, 1 그냥, 2 누름


def draw_key(im):
    on, k = keycap[0] == 2, 3
    big = Image.new("RGB", (76 * k, 76 * k), im.getpixel((120, 545)))
    d, y = ImageDraw.Draw(big), 8 * k if on else 0
    edge, face = ((39, 245, 152), (24, 92, 62)) if on else ((86, 104, 96), (30, 40, 36))
    d.rounded_rectangle((3, 11 * k, 76 * k - 4, 76 * k - 4), 14 * k, fill=(16, 22, 19), outline=edge, width=k)
    d.rounded_rectangle((3, y + 3, 76 * k - 4, y + 62 * k), 14 * k, fill=face, outline=edge, width=2 * k)
    font = ImageFont.truetype("C:/Windows/Fonts/seguisb.ttf", 26 * k)
    d.text((38 * k, y + 31 * k), "F1", font=font, fill="white", anchor="mm")
    im.paste(big.resize((76, 76), Image.LANCZOS), (82, 482))


def paste_turn(im):
    """방향이 바뀔 때 앱이 포인터 옆에 띄우는 화살표"""
    w = u.FindWindowW("MouseDoctorTurn", None)
    if not w or not u.IsWindowVisible(w):
        return
    a = grab(w)
    n = a.width
    mask = Image.new("L", (n * 4, n * 4), 0)
    ImageDraw.Draw(mask).ellipse((n * 0.2, n * 0.2, n * 3.8, n * 3.8), fill=255)
    im.paste(a, (int(pos[0]) + 18, int(pos[1]) + 18), mask.resize((n, n), Image.LANCZOS))


class Clip:
    """화면을 일정한 간격으로 찍는다. 앱은 마우스 포인터를 그리지 않으므로 누르는 곳에 직접 그린다"""

    def __init__(self):
        self.frames, self.on = [], True
        self.t = threading.Thread(target=self.loop)
        self.t.start()

    def loop(self):
        t0, n = time.perf_counter(), 0
        while self.on:
            im = grab(main)
            m = u.FindWindowW("#32768", None)
            if m and u.IsWindowVisible(m):
                r, q = W.RECT(), W.POINT(0, 0)
                u.GetWindowRect(m, ctypes.byref(r))
                u.ClientToScreen(main, ctypes.byref(q))
                im.paste(grab(m), (r.left - q.x, r.top - q.y))
            if keycap[0]:
                draw_key(im)
                paste_turn(im)
            if pos[2]:
                cursor(im, pos[0], pos[1], pos[3])
            self.frames.append(im)
            n += 1
            time.sleep(max(0, t0 + n / FPS - time.perf_counter()))
        self.late = time.perf_counter() - t0 - n / FPS

    def save(self, name, width=800, colors=256):
        self.on = False
        self.t.join()
        print(name, len(self.frames), "장, 밀린 시간 %.2f초" % self.late)
        write(self.frames, name, FPS, width, colors=colors)


def write(frames, name, fps, width, dither="none", colors=256):
    out = os.path.join(root, "docs", "images", f"{name}.{lang}.gif")
    with tempfile.TemporaryDirectory() as d:
        for i, im in enumerate(frames):
            im.save(os.path.join(d, "%04d.png" % i), compress_level=1)
        f = (
            f"scale={width}:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors={colors}:stats_mode=full[p];"
            f"[b][p]paletteuse=dither={dither}:diff_mode=rectangle"
        )
        src = os.path.join(d, "%04d.png")
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-framerate", str(fps), "-i", src, "-lavfi", f, out], check=True)
    print(" ", os.path.basename(out), os.path.getsize(out) // 1024, "KB")


main = p = None
K, OY = 1.1, 35
pos = [700.0, 500.0, True, False]  # 포인터 위치, 보임, 누름
hook = lambda: u.FindWindowExW(W.HWND(-3), None, "MouseDoctorHook", None)


def start(**v):
    global main, p, K, OY
    clean()
    v = {"Lang": {"en": 9, "ko": 0x12}[lang], "Theme": 2, "GuideSeen": 2, **v}
    with winreg.CreateKey(HK, "Software\\" + NAME) as k:
        for n, x in v.items():
            if isinstance(x, bytes):
                winreg.SetValueEx(k, n, 0, winreg.REG_BINARY, x)
            else:
                winreg.SetValueEx(k, n, 0, winreg.REG_QWORD if n in ("Fixed", "PtrFixed") else winreg.REG_DWORD, x)
    p = subprocess.Popen([exe, FLAG])
    time.sleep(1.6)
    main = u.FindWindowW("MouseDoctorMain", {"en": "MouseDoctor Test", "ko": "마우스닥터 Test"}[lang])
    r = W.RECT()
    u.GetClientRect(main, ctypes.byref(r))
    K = r.right / 880
    OY = round(32 * K)


def stop():
    u.PostMessageW(main, 0x111, 107, 0)
    p.wait(6)


def post(msg):
    u.PostMessageW(main, msg, 1 if msg == 0x201 else 0, int(pos[1]) << 16 | int(pos[0]))


def move(x, y, sec=0.5):
    x, y = x * K, y * K + OY
    a, b = pos[:2]
    t0 = time.perf_counter()
    while (t := (time.perf_counter() - t0) / sec) < 1:
        e = t * t * (3 - 2 * t)
        pos[0], pos[1] = a + (x - a) * e, b + (y - b) * e
        post(0x200)
        time.sleep(0.012)
    pos[0], pos[1] = x, y
    post(0x200)


def click(x, y, sec=0.5):
    move(x, y, sec)
    time.sleep(0.1)
    pos[3] = True
    post(0x201)
    time.sleep(0.14)
    post(0x202)
    pos[3] = False
    time.sleep(0.15)


def roll(seq, gap):
    for d in seq:
        u.PostMessageW(hook(), 0x8006, d, 0)
        time.sleep(gap() if callable(gap) else gap)


def btn(d, w):
    u.PostMessageW(hook(), 0x8009, 0, d)
    time.sleep(w)


def upto(step, sec=8):
    t = time.time()
    while (reg("DiagStep"), reg("DiagAt")) != step and time.time() - t < sec:
        time.sleep(0.03)
    assert (reg("DiagStep"), reg("DiagAt")) == step, (reg("DiagStep"), reg("DiagAt"), step)


def noisy(n, d, rate, rnd):  # 한쪽으로 굴리는데 가끔 반대 신호가 섞인 휠
    s, last = [], -9
    for i in range(n):
        bad = i > 3 and i - last > 3 and rnd.random() < rate
        last = i if bad else last
        s.append(1 - d if bad else d)
    return s


def wheel():
    start()
    rnd = random.Random(5)
    gap = lambda: rnd.uniform(0.045, 0.075)
    click(100, 97, 0.05)
    c = Clip()
    time.sleep(0.4)
    click(100, 169)
    move(545, 330, 0.5)
    for d in (0, 1, 0):
        roll(noisy(24, d, 0.24, rnd), gap)
        time.sleep(0.35)
    time.sleep(1.2)
    c.save("wheel", colors=128)
    stop()


def diagnosis():
    start()
    c = Clip()
    time.sleep(0.5)
    click(800, 44)
    upto((1, 0))
    time.sleep(0.3)
    click(400, 192, 0.6)
    click(400, 256, 0.35)
    time.sleep(0.25)
    click(640, 514)
    upto((2, 0))
    rnd = random.Random(8)
    move(560, 440, 0.3)
    roll(noisy(158, 0, 0.05, rnd), 0.012)
    upto((2, 1))
    roll(noisy(158, 1, 0.05, rnd), 0.012)
    upto((2, 10))
    for i in range(12):
        btn(1, 0.05)
        btn(0, 0.02 if i in (4, 11) else 0.33)
        if i in (4, 11):
            btn(1, 0.005)
            btn(0, 0.33)
    upto((3, 0))
    move(640, 470, 0.4)
    time.sleep(2.6)
    c.save("diagnosis")
    stop()


def manual():
    """직접 전환. F1 을 누른 순간은 왼쪽 빈 곳의 키 그림으로, 포인터 옆에 뜨는 화살표는 앱이 띄운 창 그대로 보여 준다"""
    # F1 은 한 앱만 쓸 수 있으므로 다른 언어를 찍는 중이면 끝나기를 기다린다
    k32 = ctypes.WinDLL("kernel32")
    k32.CreateMutexW.restype = ctypes.c_void_p
    lock = ctypes.c_void_p(k32.CreateMutexW(None, False, "MouseDoctorGifKey"))
    k32.WaitForSingleObject(lock, 90000)
    start()
    click(100, 97, 0.05)
    c = Clip()
    rnd = random.Random(12)
    gap = lambda: rnd.uniform(0.05, 0.08)
    time.sleep(0.3)
    click(100, 169)
    time.sleep(0.2)
    click(773, 129)
    move(600, 480, 0.4)
    keycap[0] = 1
    time.sleep(0.5)
    for d in (0, 1, 0):
        roll(noisy(22, d, 0.35, rnd), gap)
        time.sleep(0.5)
        keycap[0] = 2
        u.PostMessageW(hook(), 0x312, 1, 0)
        time.sleep(0.25)
        keycap[0] = 1
        time.sleep(0.65)
    time.sleep(0.8)
    c.save("manual")
    keycap[0] = 0
    assert reg("Manual") == 1 and reg("TurnShown") == 1, (reg("Manual"), reg("TurnShown"))
    stop()
    k32.ReleaseMutex(lock)


def tour():
    start(Fixed=1284, PtrFixed=36, Still=1, Buttons=struct.pack("<15I", 0, 0, 0, 0, 0, 212, 0, 0, 0, 0, 0, 0, 0, 0, 0))
    move(545, 300, 0.05)
    c = Clip()
    rnd = random.Random(3)
    roll(noisy(34, 0, 0.1, rnd), lambda: rnd.uniform(0.03, 0.05))
    for y in (360, 456, 552):
        move(520, y, 0.3)
        time.sleep(0.2)
    click(100, 323)
    time.sleep(0.5)
    click(256 + 189, 156, 0.4)  # 감도
    time.sleep(0.5)
    click(256 + 420, 274, 0.4)  # 빠르게 굴릴 때
    time.sleep(0.9)
    click(100, 363)
    time.sleep(0.5)
    click(742, 273, 0.45)  # 앞으로 버튼을 휠 클릭으로
    time.sleep(0.4)
    for v in [0x28] * 4 + [0x0D]:
        u.PostMessageW(main, 0x100, v, 1)
        time.sleep(0.25)
    time.sleep(0.9)
    click(100, 97)
    time.sleep(1.4)
    c.save("tour")
    print("  앞으로 버튼의 역할", struct.unpack("<15I", reg("Buttons"))[4])
    stop()


def demo():
    start()
    pos[2] = False
    rnd = random.Random(21)
    time.sleep(1)
    seq = noisy(66, 0, 0.2, rnd)
    roll(seq, lambda: rnd.uniform(0.06, 0.085))
    time.sleep(0.6)
    u.PostMessageW(main, 0x111, 106, 0)
    time.sleep(0.5)
    log = os.path.join(data, "wheel-log.csv")
    if not os.path.exists(log):
        click(100, 533, 0.05)
        click(790, 413, 0.05)
        time.sleep(0.5)
    rows = []
    for l in open(log, encoding="utf-8"):
        v = l.strip().split(",")
        try:
            rows.append(tuple(float(x) for x in v[:3]))
        except ValueError:
            pass
    stop()
    draw_demo(rows)


WORD = {
    "en": ("Worn-out wheel", "With MouseDoctor", "Wrong-way jumps", "Wheel signals", "Same finger, same scroll down"),
    "ko": ("낡은 휠", "마우스닥터를 켰을 때", "거꾸로 튄 횟수", "휠 신호", "똑같이 아래로 굴린 휠"),
}[lang]


def draw_demo(rows):
    f = lambda s, b=True: ImageFont.truetype(
        "C:/Windows/Fonts/"
        + (("malgunbd.ttf" if b else "malgun.ttf") if lang == "ko" else ("seguisb.ttf" if b else "segoeui.ttf")),
        s,
    )
    big, mid, small = f(38), f(27), f(24, False)
    t0 = rows[0][0]
    rows = [((t - t0) / 1000, a, b) for t, a, b in rows]
    end = rows[-1][0] + 0.25
    fps, Wd, Ht, pw, ph, py = 20, 1600, 940, 720, 640, 130
    unit = 100.0  # 한 칸에 100픽셀
    red, green, dim, line = (255, 86, 104), (39, 245, 152), (150, 165, 158), (38, 52, 46)
    # 긴 글이 있는 페이지. 끝과 처음이 이어지게 total 마다 되풀이한다
    sign = 1 if sum(r[1] for r in rows) > 0 else -1
    total_out = sum(r[2] for r in rows) * sign
    total_raw = sum(r[1] for r in rows) * sign
    rnd = random.Random(4)
    H = 2600
    page = Image.new("RGB", (pw, H), (244, 247, 245))
    d = ImageDraw.Draw(page)
    y, k = 40, 0
    tint = [(120, 170, 210), (232, 170, 110), (130, 190, 150), (190, 150, 210)]
    while y < H - 560:
        d.rounded_rectangle((48, y, 48 + rnd.randint(330, 520), y + 34), 8, fill=(40, 52, 47))
        y += 66
        d.rounded_rectangle((48, y, pw - 48, y + 220), 16, fill=tint[k % 4])
        d.polygon([(48, y + 220), (230, y + 90), (380, y + 220)], fill=tuple(int(c * 0.8) for c in tint[k % 4]))
        d.polygon([(280, y + 220), (470, y + 50), (pw - 48, y + 220)], fill=tuple(int(c * 0.68) for c in tint[k % 4]))
        y += 250
        for _ in range(5):
            d.rounded_rectangle((48, y, rnd.randint(pw - 260, pw - 48), y + 15), 7, fill=(196, 206, 201))
            y += 34
        y += 40
        k += 1
    page = page.crop((0, 0, pw, y))
    H = y
    double = Image.new("RGB", (pw, H * 2))
    double.paste(page, (0, 0))
    double.paste(page, (0, H))
    mask = Image.new("L", (pw, ph), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, pw - 1, ph - 1), 22, fill=255)
    frames, at = [], [0.0, 0.0]
    n = int(end * fps)
    per = 1  # 앱이 기록하는 출력은 칸 단위다
    for i in range(n + 14):
        t = i / fps
        im = Image.new("RGB", (Wd, Ht), (9, 14, 12))
        d = ImageDraw.Draw(im)
        goal = [
            sum(r[1] for r in rows if r[0] <= t) * sign,
            sum(r[2] for r in rows if r[0] <= t) * sign,
        ]
        for s in range(2):
            goal[s] *= unit / (1 if s == 0 else per)
            at[s] += (goal[s] - at[s]) * 0.62
        jumps = [
            sum(1 for r in rows if r[1] * sign < 0 and r[0] <= t),
            sum(1 for r in rows if r[2] * sign < 0 and r[0] <= t),
        ]
        hit = any(r[1] * sign < 0 and 0 <= t - r[0] < 0.17 for r in rows)
        for s in range(2):
            x = 50 + s * (pw + 60)
            c = (red, green)[s]
            d.ellipse((x + 4, 62, x + 24, 82), fill=c)
            d.text((x + 40, 72), WORD[s], font=big, fill="white", anchor="lm")
            v = "%s  %d" % (WORD[2], jumps[s])
            d.text((x + pw, 72), v, font=mid, fill=c if jumps[s] or s else dim, anchor="rm")
            o = int(at[s]) % H
            im.paste(double.crop((0, o, pw, o + ph)), (x, py), mask)
            w = 9 if s == 0 and hit else 3
            col = red if s == 0 and hit else line if s == 0 else green
            d.rounded_rectangle((x - 3, py - 3, x + pw + 2, py + ph + 2), 25, outline=col, width=w)
            # 화살표: 지금 화면이 움직이는 쪽
            if s == 0 and hit:
                cx, cy = x + pw // 2, py + ph // 2
                d.ellipse((cx - 74, cy - 74, cx + 74, cy + 74), fill=red)
                d.line((cx, cy + 36, cx, cy - 30), fill="white", width=13)
                d.line((cx - 30, cy - 4, cx, cy - 36, cx + 30, cy - 4), fill="white", width=13, joint="curve")
            # 신호 줄
            by = py + ph + 84
            d.line((x, by, x + pw, by), fill=line, width=3)
            for r in rows:
                v = r[1] if s == 0 else r[2] / per
                if not v or r[0] > t:
                    continue
                px = x + 6 + r[0] / end * (pw - 14)
                good = v * sign > 0
                hgt = 40 * min(1, abs(v))
                box = (px, by + 4, px + 5, by + 4 + hgt) if good else (px, by - 4 - hgt, px + 5, by - 4)
                d.rectangle(box, fill=(green if s else (176, 190, 183)) if good else red)
        frames.append(im)
    print("demo 거꾸로 간 신호", jumps, "움직인 양", total_raw, total_out / per)
    write(frames, "demo", fps, 800)


try:
    for w in want:
        pos[:] = [700.0, 500.0, True, False]
        {"demo": demo, "wheel": wheel, "manual": manual, "diagnosis": diagnosis, "tour": tour}[w]()
finally:
    if p and p.poll() is None:
        p.kill()
        p.wait(5)
        print("강제로 끝냄")
    clean()
