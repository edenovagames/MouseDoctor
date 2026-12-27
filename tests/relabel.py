"""사용자 기준 정답: 굴리던 중(앞뒤 800ms 이내) 반대로 2칸 이하만 나오고 되돌아온 것은 튐이다.  relabel.py 입력 출력"""

import sys

r = [l.split() for l in open(sys.argv[1])]
t = [float(x[0]) for x in r]
s = [int(x[1]) for x in r]
d = [int(x[2]) for x in r]
ch = 0
while True:
    runs = []
    i = 0
    while i < len(d):
        j = i
        while j < len(d) and d[j] == d[i]:
            j += 1
        runs.append((i, j))
        i = j
    c = [(b - a, a, b) for a, b in runs[1:-1] if b - a <= 2 and t[a] - t[a - 1] < 800 and t[b] - t[b - 1] < 800]
    if not c:
        break
    _, a, b = min(c)
    ch += b - a
    for k in range(a, b):
        d[k] = -d[k]
open(sys.argv[2], 'w').writelines("%.1f %d %d 1\n" % x for x in zip(t, s, d))
print(
    len(d),
    '칸, 튐으로 다시 본 칸',
    ch,
    ', 반대 신호 총',
    sum(a != b for a, b in zip(s, d)),
    ', 실제 방향 전환',
    sum(a != b for a, b in zip(d, d[1:])),
)
