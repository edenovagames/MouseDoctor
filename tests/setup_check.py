"""설치 프로그램 검사와 캡처. 화면에 뜨지 않도록 run_hidden.py 로 실행한다:
python run_hidden.py --timeout 170 -- python tests/setup_check.py <출력폴더>      이름 끝에 -Test4 가 붙은 자리만 쓰므로 실제 설치와 설정은 건드리지 않는다
"""

import re, ctypes, os, shutil, subprocess, sys, threading, time, winreg
from ctypes import wintypes as W
from PIL import Image

u = ctypes.WinDLL("user32")
g = ctypes.WinDLL("gdi32")
u.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
HK = winreg.HKEY_CURRENT_USER
u.FindWindowW.restype = u.GetDC.restype = W.HWND
u.PostMessageW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM]
for f in ("CreateCompatibleDC", "CreateCompatibleBitmap", "SelectObject"):
    getattr(g, f).restype = ctypes.c_void_p
g.CreateCompatibleDC.argtypes = [ctypes.c_void_p]
g.CreateCompatibleBitmap.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int]
g.SelectObject.argtypes = [ctypes.c_void_p] * 2
g.DeleteObject.argtypes = g.DeleteDC.argtypes = [ctypes.c_void_p]
u.PrintWindow.argtypes = [W.HWND, ctypes.c_void_p, W.UINT]
g.GetDIBits.argtypes = [ctypes.c_void_p, ctypes.c_void_p, W.UINT, W.UINT, ctypes.c_void_p, ctypes.c_void_p, W.UINT]
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
setup = os.path.join(root, "dist", "MouseDoctor-Setup.exe")
out = os.path.abspath(sys.argv[1])
os.makedirs(out, exist_ok=True)
NAME = "MouseDoctor-Test4"
UN = r"Software\Microsoft\Windows\CurrentVersion\Uninstall" + "\\" + NAME
RUN = r"Software\Microsoft\Windows\CurrentVersion\Run"
LOCAL = os.environ["LOCALAPPDATA"]
home = os.path.join(LOCAL, "Programs", NAME)
data = os.path.join(LOCAL, NAME)
other = os.path.join(out, "다른 폴더 & 100%", NAME)


def folder(csidl):
    b = ctypes.create_unicode_buffer(260)
    ctypes.windll.shell32.SHGetFolderPathW(None, csidl, None, 0, b)
    return b.value


LANG = os.environ.get("MM_LANG", "ko")
TITLE, FOLDER = {
    "ko": ("마우스닥터 Test", "설치할 폴더를 고르세요"),
    "en": ("MouseDoctor Test", "Choose where to install"),
}[LANG]
VERSION = re.search(r'APP_VERSION "([^"]+)"', open(os.path.join(root, "src", "version.h"), encoding="utf-8").read())[1]
desk, menu = (os.path.join(folder(c), TITLE + ".lnk") for c in (0x10, 0x2))
links = lambda t: [os.path.join(folder(c), t + ".lnk") for c in (0x10, 0x2)]
log = open(os.path.join(out, "setup.log"), "w", encoding="utf-8")
ok = []


def say(*a):
    print(*a, file=log, flush=True)


def check(n, good, *i):
    ok.append(bool(good))
    say("PASS" if good else "FAIL", n, *i)


def reg(k, n):
    try:
        with winreg.OpenKey(HK, k) as h:
            return winreg.QueryValueEx(h, n)[0]
    except OSError:
        return None


def put(k, n, v, t=winreg.REG_DWORD):
    with winreg.CreateKey(HK, k) as h:
        winreg.SetValueEx(h, n, 0, t, v)


def clean():
    for k in (
        UN,
        "Software\\" + NAME,
        r"Software\MouseDoctor-SetupTest",
        r"Software\WheelFix-Test4",
        r"Software\MouseMend-Test4",
    ):
        subprocess.run(["reg", "delete", "HKCU\\" + k, "/f"], capture_output=True)
    subprocess.run(["reg", "delete", "HKCU\\" + RUN, "/v", NAME, "/f"], capture_output=True)
    for f in links("마우스닥터 Test") + links("MouseDoctor Test"):
        os.path.exists(f) and os.remove(f)
    for d in (home, data, os.path.dirname(other)):
        shutil.rmtree(d, ignore_errors=True)


step = lambda: reg(r"Software\MouseDoctor-SetupTest", "Step")
app = lambda: u.FindWindowW("MouseDoctorMain", "마우스닥터 Test") or u.FindWindowW(
    "MouseDoctorMain", "MouseDoctor Test"
)
win = lambda: u.FindWindowW("MouseDoctorSetup", None)
K = 1.1


def wait(f, sec=12):
    t = time.time()
    while not f() and time.time() - t < sec:
        time.sleep(0.03)
    return f()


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
    im.save(os.path.join(out, name))
    return im


def click(h, x, y):
    for m in (0x200, 0x201, 0x202):
        u.PostMessageW(h, m, 0, int((y + 32) * K) << 16 | int(x * K))
        time.sleep(0.05)
    time.sleep(0.2)


def opened(exe=setup, *a):
    global K
    subprocess.run(["reg", "delete", r"HKCU\Software\MouseDoctor-SetupTest", "/f"], capture_output=True)
    p = subprocess.Popen(
        [exe, "--test", *([] if exe != setup or any(x.startswith("--lang") for x in a) else ["--lang=" + LANG]), *a]
    )
    h = wait(win)
    time.sleep(0.5)
    r = W.RECT()
    u.GetClientRect(h, ctypes.byref(r))
    K = r.right / 760
    return p, h


def closeapp():
    h = app()
    h and u.PostMessageW(h, 0x111, 107, 0)
    return wait(lambda: not app())


GO, CANCEL = (670, 400), (284, 400)
files = lambda d: sorted(os.listdir(d)) if os.path.isdir(d) else None
same = (
    lambda: open(os.path.join(home, "MouseDoctor.exe"), "rb").read()
    == open(os.path.join(root, "src", "obj", "payload.exe"), "rb").read()
)
p = None
clean()
block = os.path.join(out, "file")
open(block, "w").close()
blocked = os.path.join(block, NAME)  # 파일 아래에는 관리자라도 폴더를 만들 수 없다
try:
    # 1. 처음 설치
    p, h = opened()
    shot(h, "1-choose.png")
    say("배율", K)
    click(h, *CANCEL)
    check(
        "취소하면 아무것도 남지 않음",
        wait(lambda: p.poll() is not None) and files(home) is None and reg(UN, "DisplayName") is None,
    )
    p, h = opened()
    q = subprocess.Popen([setup, "--test"])
    check("두 번 켜면 하나만 남음", q.wait(5) == 1 and p.poll() is None)
    click(h, *GO)
    time.sleep(0.25)
    shot(h, "2-work.png")
    check("설치가 끝남", wait(lambda: step() == 2), step())
    time.sleep(0.4)
    shot(h, "3-done.png")
    check("  파일", files(home) == ["MouseDoctor.exe", "Uninstall.exe"] and same(), files(home))
    check("  시작 메뉴와 바탕 화면 바로 가기", os.path.exists(menu) and os.path.exists(desk))
    check("  자동 실행", reg(RUN, NAME) == f'"{home}\\MouseDoctor.exe" --tray', reg(RUN, NAME))
    check(
        "  Windows 앱 목록에 등록",
        (reg(UN, "DisplayName"), reg(UN, "DisplayVersion"), reg(UN, "InstallLocation"), reg(UN, "UninstallString"))
        == (TITLE, VERSION, home, f'"{home}\\Uninstall.exe" --test')
        and reg(UN, "EstimatedSize") > 500,
        reg(UN, "EstimatedSize"),
    )
    click(h, *GO)
    check("완료하면 앱이 열림", wait(app) and wait(lambda: p.poll() is not None))
    time.sleep(1)
    check("  창이 보임", u.IsWindowVisible(app()))
    put("Software\\" + NAME, "Sens", 175)
    # 2. 켜진 채로 다시 설치, 이전 버전에서 업데이트
    p, h = opened()
    shot(h, "4-again.png")
    click(h, 760 - 50, -11)
    check("닫기 단추", wait(lambda: p.poll() is not None))
    put(UN, "DisplayVersion", "0.9.0", winreg.REG_SZ)
    open(os.path.join(home, "MouseDoctor.exe.old"), "w").close()
    os.remove(os.path.join(home, "MouseDoctor.exe.old"))
    closeapp()
    q = subprocess.Popen([os.path.join(home, "MouseDoctor.exe"), "--test4", "--tray"])
    wait(app)
    put("Software\\" + NAME, "Sens", 175)
    u.PostMessageW(app(), 0x111, 107, 0)
    q.wait(5)
    put("Software\\" + NAME, "Sens", 175)
    q = subprocess.Popen([os.path.join(home, "MouseDoctor.exe"), "--test4", "--tray"])
    wait(app)
    p, h = opened()
    shot(h, "5-update.png")
    click(h, 500, 215)
    click(h, 500, 297)
    click(h, *GO)
    check("켜진 앱을 끝내고 업데이트", wait(lambda: step() == 2) and q.poll() == 0, step(), q.poll())
    time.sleep(0.4)
    shot(h, "6-updated.png")
    check("  설정이 그대로", reg("Software\\" + NAME, "Sens") == 175 and reg(UN, "DisplayVersion") == VERSION)
    check("  끈 항목이 반영됨", not os.path.exists(desk) and os.path.exists(menu) and reg(RUN, NAME) is None)
    click(h, 500, 325)
    click(h, *GO)
    check("  바로 열기를 끄면 열리지 않음", wait(lambda: p.poll() is not None) and not app())
    time.sleep(0.5)
    check("  ", not app())
    # 3. 제거: 설정 남기기 -> 다시 설치 -> 모두 지우기
    un = os.path.join(home, "Uninstall.exe")
    os.makedirs(data, exist_ok=True)
    open(os.path.join(data, "wheel-log.csv"), "wb").write(b"x" * 100)
    q = subprocess.Popen([os.path.join(home, "MouseDoctor.exe"), "--test4", "--tray"])
    wait(app)
    keep = os.path.join(home, "내 메모.txt")
    open(keep, "w").close()
    p, h = opened(un)
    shot(h, "7-remove.png")
    click(h, *GO)
    check("제거가 끝남", wait(lambda: step() == 2) and q.poll() == 0, step())
    time.sleep(0.4)
    shot(h, "8-removed.png")
    check("  프로그램이 지워지고 남의 파일은 그대로", files(home) == ["내 메모.txt"], files(home))
    check(
        "  바로 가기, 자동 실행, 앱 목록",
        not os.path.exists(menu)
        and not os.path.exists(desk)
        and reg(RUN, NAME) is None
        and reg(UN, "DisplayName") is None,
    )
    check(
        "  설정과 기록은 남음",
        reg("Software\\" + NAME, "Sens") == 175 and os.path.exists(os.path.join(data, "wheel-log.csv")),
    )
    click(h, *GO)
    check("  끝냄", wait(lambda: p.poll() is not None))
    tmp = lambda: [f for f in os.listdir(os.environ["TEMP"]) if f.startswith("MouseDoctor-Uninstall-")]
    check("  옮겨 둔 제거 프로그램도 지워짐", wait(lambda: not tmp(), 8), tmp())
    os.remove(keep)
    r = subprocess.run([setup, "--test", "--lang=" + LANG, "--silent", "--no-desktop"], timeout=30)
    check(
        "조용히 설치",
        r.returncode == 0
        and same()
        and not os.path.exists(desk)
        and reg("Software\\" + NAME, "Sens") == 175
        and not app(),
        r.returncode,
    )
    p, h = opened(un)
    click(h, 500, 215)
    shot(h, "9-wipe.png")
    click(h, *GO)
    check("모두 지우기", wait(lambda: step() == 2))
    click(h, *GO)
    check(
        "  폴더, 설정, 기록까지 없어짐",
        wait(lambda: files(home) is None, 8) and files(data) is None and reg("Software\\" + NAME, "Sens") is None,
        files(home),
        files(data),
    )
    # 4. 다른 폴더, 쓸 수 없는 폴더, 예전 이름에서 이어받기
    put(r"Software\WheelFix-Test4", "Strength", 2)
    r = subprocess.run([setup, "--test", "--lang=" + LANG, "--silent", "--dir=" + other], timeout=30)
    check(
        "다른 폴더(한글, 빈칸, &, %)에 설치",
        r.returncode == 0 and files(other) == ["MouseDoctor.exe", "Uninstall.exe"],
        files(other),
    )
    check(
        "  예전 앱의 설정을 이어받음", reg("Software\\" + NAME, "Strength") == 2, reg("Software\\" + NAME, "Strength")
    )
    r = subprocess.run([os.path.join(other, "Uninstall.exe"), "--test", "--silent", "--wipe"], timeout=30)
    check("  조용히 제거", r.returncode == 0 and wait(lambda: files(other) is None, 8), files(other))
    clean()
    p, h = opened(setup, "--dir=" + blocked)
    click(h, *GO)
    check("쓸 수 없는 폴더면 까닭을 알림", wait(lambda: step() == 3), step())
    time.sleep(0.3)
    shot(h, "10-failed.png")
    check("  흔적이 남지 않음", reg(UN, "DisplayName") is None and not os.path.exists(menu) and os.path.isfile(block))
    click(h, *CANCEL)
    check("  뒤로", step() == 0)
    u.PostMessageW(h, 0x100, 0x1B, 1)
    check("  Esc 로 닫기", wait(lambda: p.poll() is not None))
    # 5. 키보드와 라이트 테마
    p, h = opened(setup, "--light")
    shot(h, "12-light.png")
    click(h, 670, 133)
    dlg = wait(lambda: u.FindWindowW("#32770", FOLDER), 5)
    check("폴더 고르기 창", dlg)
    u.PostMessageW(dlg, 0x111, 2, 0) if dlg else None
    check("  취소하면 돌아옴", wait(lambda: not u.FindWindowW("#32770", FOLDER), 5) and p.poll() is None)
    time.sleep(0.3)
    click(h, *CANCEL)
    check("  닫기", wait(lambda: p.poll() is not None))
    # 6. 언어: 설치 창에서 바꾸면 앱에도 이어지고, 바로 가기 이름이 바뀌어도 하나만 남는다
    clean()
    there = lambda t: [os.path.exists(f) for f in links(t)]
    r = subprocess.run([setup, "--test", "--silent", "--lang=en"], timeout=30)
    check(
        "영어로 설치",
        r.returncode == 0
        and there("MouseDoctor Test") == [True, True]
        and there("마우스닥터 Test") == [False, False]
        and (reg("Software\\" + NAME, "Lang"), reg(UN, "DisplayName")) == (9, "MouseDoctor Test"),
        reg(UN, "DisplayName"),
    )
    # Windows 가 바로 가기를 잠깐 열어 둔 때에도 옛 이름이 남지 않는다 (0: 읽지도 못함, 1: 읽을 수만 있음)
    k32 = ctypes.WinDLL("kernel32")
    k32.CreateFileW.restype, k32.CloseHandle.argtypes = W.HANDLE, [W.HANDLE]
    for share in (0, 1):
        subprocess.run([setup, "--test", "--silent", "--lang=en"], timeout=30)
        held = k32.CreateFileW(links("MouseDoctor Test")[1], 0x80000000, share, None, 3, 0, None)
        free = threading.Timer(1, lambda: k32.CloseHandle(held))
        free.start()
        r = subprocess.run([setup, "--test", "--silent", "--lang=ko"], timeout=30)
        free.join()
        check(
            "  바로 가기가 잠겨 있어도 옛 이름은 지움",
            held not in (None, W.HANDLE(-1).value)
            and r.returncode == 0
            and there("마우스닥터 Test") == [True, True]
            and there("MouseDoctor Test") == [False, False],
            share,
        )
    subprocess.run([setup, "--test", "--silent", "--lang=en"], timeout=30)
    p, h = opened(setup, "--lang")
    name = lambda: (lambda b: (u.GetWindowTextW(h, b, 80), b.value)[1])(ctypes.create_unicode_buffer(80))
    check("  다시 열면 쓰던 언어로 보임", name() == "MouseDoctor Test Setup", name())
    shot(h, "13-english.png")
    click(h, 90, 352)
    time.sleep(0.4)
    [(u.PostMessageW(h, 0x100, v, 1), time.sleep(0.15)) for v in (0x28, 0x0D)]
    time.sleep(0.3)
    check("  한국어로 바꾸기", name() == "마우스닥터 Test 설치", name())
    click(h, *GO)
    check("  업데이트", wait(lambda: step() == 2), step())
    check(
        "  바로 가기는 새 이름 하나씩",
        there("마우스닥터 Test") == [True, True] and there("MouseDoctor Test") == [False, False],
        there("마우스닥터 Test"),
        there("MouseDoctor Test"),
    )
    check("  앱 언어도 바뀜", reg("Software\\" + NAME, "Lang") == 0x12, reg("Software\\" + NAME, "Lang"))
    click(h, 500, 325)
    click(h, *GO)
    wait(lambda: p.poll() is not None)
    r = subprocess.run([os.path.join(home, "Uninstall.exe"), "--test", "--silent", "--wipe"], timeout=30)
    check("  제거", r.returncode == 0 and there("마우스닥터 Test") == [False, False])
    p, h = opened()
    [(u.PostMessageW(h, 0x100, 9, 1), time.sleep(0.1)) for _ in range(2)]
    time.sleep(0.2)
    shot(h, "11-key.png")
    u.PostMessageW(h, 0x10, 0, 0)
    check("닫기", wait(lambda: p.poll() is not None))
finally:
    if p and p.poll() is None:
        p.kill()
        check("강제로 끝냄", False)
    closeapp()
    clean()
    say("ALL PASS" if all(ok) else "SOME FAILED", sum(ok), "/", len(ok))
    log.close()
