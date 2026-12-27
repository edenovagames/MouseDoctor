# 아이콘 생성: python make_icon.py   (app.ico = 동작 중, off.ico = 꺼짐)
#  icon/large.svg 48픽셀 이상, small.svg 24~40픽셀, tiny.svg 16~20픽셀. 앱 안의 로고는 ui/draw.h 의 logo() 가 같은 모양으로 그린다
#  SVG 는 Edge 를 창 없이 실행해 그린다
from PIL import Image
import os, subprocess, tempfile

here = os.path.dirname(os.path.abspath(__file__))
EDGE = r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe"
tmp = tempfile.mkdtemp()
OFF = {
    "#A8FFD6": "#D9DFDC",
    "#2BF59A": "#A9B3AE",
    "#0FB46A": "#7D8883",
    "#F4FFFA": "#A3ADA8",
    "#9DB3AA": "#77827D",
    "#E9F6F0": "#97A19C",
    "#E6F2EC": "#87918C",
    "#2B3F38": "#3A403E",
    "#15211D": "#262B29",
    "#0A110E": "#1A1E1C",
    "#101916": "#1E2321",
    "#1C2B25": "#2C3230",
}  # 꺼짐: 색만 뺀다


def render(name, off):
    s = open(os.path.join(here, "icon", name + ".svg"), encoding="utf-8").read()
    if off:
        for a, b in OFF.items():
            s = s.replace(a, b)
    page, out = os.path.join(tmp, "p.html"), os.path.join(tmp, name + ".png")
    open(page, "w", encoding="utf-8").write('<body style="margin:0">' + s)
    subprocess.run(
        [
            EDGE,
            "--headless=new",
            "--disable-gpu",
            "--hide-scrollbars",
            "--no-first-run",
            "--user-data-dir=" + os.path.join(tmp, "edge"),
            "--window-size=1024,1024",
            "--default-background-color=00000000",
            "--screenshot=" + out,
            page,
        ],
        capture_output=True,
        timeout=60,
        check=True,
    )
    im = Image.open(out).convert("RGBA")
    assert im.size == (1024, 1024) and im.getpixel((0, 0))[3] == 0 and im.getpixel((512, 40))[3] == 255
    return im.copy()


for off, name in ((False, "app.ico"), (True, "off.ico")):
    src = {k: render(k, off) for k in ("large", "small", "tiny")}
    sizes = (16, 20, 24, 32, 40, 48, 64, 256)
    ims = [src["tiny" if n <= 20 else "small" if n <= 40 else "large"].resize((n, n), Image.LANCZOS) for n in sizes]
    ims[-1].save(os.path.join(here, name), sizes=[(n, n) for n in sizes], append_images=ims[:-1])
