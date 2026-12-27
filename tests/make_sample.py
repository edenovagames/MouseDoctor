"""검사에 쓰는 가상 휠 기록을 만든다. 사람의 기록이 아니라 아래 규칙과 정해진 난수로만 만든다.  make_sample.py 출력파일

한 줄 = 시각(ms) 신호(±1) 실제방향(±1) 1
"""

import random
import sys

TICKS = 3000
rnd = random.Random(20260101)
rows = []
t = 0.0
way = 1
bad = 0  # 튐이 이어질 칸 수


def tick(gap, start):
    global t, bad
    t += gap
    if start and not bad and rnd.random() < 0.15:  # 튐은 손가락을 옮겨 다시 굴리기 시작할 때 잘 생긴다
        bad = 1 if rnd.random() < 0.7 else 2
    elif not bad and rnd.random() < 0.01:
        bad = 1
    rows.append((t, -way if bad else way, way))
    bad = max(0, bad - 1)


while len(rows) < TICKS:
    first = rnd.uniform(1000, 8000)  # 쉬었다가 새로 굴린다
    for flick in range(rnd.randint(2, 9)):
        if flick and rnd.random() < 0.25:
            way = -way  # 굴리던 중 진짜로 방향을 바꾼다
            bad = 0
        speed = rnd.lognormvariate(3.3, 0.5)  # 이번 손놀림의 칸 간격
        for i in range(rnd.randint(3, 8)):
            gap = speed * rnd.lognormvariate(0, 0.3) if i else first if not flick else rnd.uniform(150, 450)
            tick(max(2, gap), i == 0 and flick > 0)
    bad = 0
    if rnd.random() < 0.4:
        way = -way

with open(sys.argv[1], 'w', newline='\n') as f:
    f.writelines('%.1f %d %d 1\n' % r for r in rows)
wrong = sum(a != b for _, a, b in rows)
turns = sum(a[2] != b[2] for a, b in zip(rows, rows[1:]))
print(len(rows), '칸, 튐', wrong, ', 방향 전환', turns)
