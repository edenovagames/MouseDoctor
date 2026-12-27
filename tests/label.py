"""휠 기록(시각,신호,출력)의 앞뒤를 모두 보고 칸마다 실제 방향을 어림한다 (은닉 마르코프 모형).  label.py 입력 출력"""

import math, re, sys

# 앱이 저장한 wheel-log.csv 에서 '시각,신호,출력' 줄만 읽는다
row = re.compile(r'-?[\d.]+,-?\d+,-?\d+')
r = [
    tuple(map(float, l.split(','))) for l in open(sys.argv[1], encoding='utf-8').read().split('\n') if row.fullmatch(l)
]
raw = [(t, int(s)) for t, s, o in r if s]
n = len(raw)
gaps = [1e6] + [b[0] - a[0] for a, b in zip(raw, raw[1:])]
nxt = gaps[1:] + [1e6]


def ctx(i):  # 0 mid-stroke, 1 stroke start, 2 stroke end / isolated
    a, b = gaps[i], nxt[i]
    return 0 if a < 100 and b < 100 else 1 if b < 100 else 2


B = [0, 60, 100, 150, 200, 260, 350, 500, 800, 2000, 1e9]


def bin(g):
    return next(k for k in range(len(B) - 1) if g < B[k + 1])


h = [0.002, 0.005, 0.01, 0.03, 0.08, 0.2, 0.3, 0.35, 0.4, 0.45]
e = [0.02, 0.06, 0.1]
for it in range(40):
    f = []
    p = [0.5, 0.5]
    for i, (t, s) in enumerate(raw):
        H = h[bin(gaps[i])] if i else 0.5
        q = [p[0] * (1 - H) + p[1] * H, p[1] * (1 - H) + p[0] * H]
        E = e[ctx(i)]
        q = [q[0] * (1 - E if s > 0 else E), q[1] * (1 - E if s < 0 else E)]
        z = sum(q)
        p = [x / z for x in q]
        f.append(p)
    b = [1, 1]
    g = [None] * n
    hs = [[1.0, 2.0] for _ in h]
    es = [[1.0, 12.0] for _ in e]
    for i in range(n - 1, -1, -1):
        w = [f[i][0] * b[0], f[i][1] * b[1]]
        z = sum(w)
        g[i] = [x / z for x in w]
        s = raw[i][1]
        E = e[ctx(i)]
        es[ctx(i)][0] += g[i][1 if s > 0 else 0]
        es[ctx(i)][1] += 1
        if i:
            H = h[bin(gaps[i])]
            o = [(1 - E if s > 0 else E) * b[0], (1 - E if s < 0 else E) * b[1]]
            xs = f[i - 1][0] * H * o[1] + f[i - 1][1] * H * o[0]
            xn = f[i - 1][0] * (1 - H) * o[0] + f[i - 1][1] * (1 - H) * o[1]
            hs[bin(gaps[i])][0] += xs / (xs + xn)
            hs[bin(gaps[i])][1] += 1
            b = [(1 - H) * o[0] + H * o[1], (1 - H) * o[1] + H * o[0]]
            z = sum(b)
            b = [x / z for x in b]
    # physical prior: reversal faster than half a 6 Hz cycle (~83ms) is not possible
    h = [a / c for a, c in hs]
    h[0] = min(h[0], 0.003)
    h[1] = min(h[1], 0.01)
    e = [a / c for a, c in es]
print('ticks', n)
print('switch prob by gap', [(B[k], round(h[k], 3), round(hs[k][1] - 2)) for k in range(len(h))])
print('error prob mid/start/end-isolated', [round(x, 3) for x in e], [round(x[1] - 12) for x in es])
truth = [1 if a[0] > 0.5 else -1 for a in g]
conf = [max(a) for a in g]
bad = [i for i in range(n) if raw[i][1] != truth[i]]
print('raw wrong ticks', len(bad), 'ambiguous(<.9)', sum(c < 0.9 for c in conf))
with open(sys.argv[2], 'w') as fo:
    for i in range(n):
        fo.write("%.1f %d %d %.3f\n" % (raw[i][0], raw[i][1], truth[i], conf[i]))
# recorded v1 output: compare each emitted tick with the intended direction at that time
w = 0
tot = 0
k = -1
lst = []
for t, s, o in r:
    while k + 1 < n and raw[k + 1][0] <= t + 0.01:
        k += 1
    if o:
        tot += abs(o)
        if (o > 0) != (truth[k] > 0):
            w += abs(o)
            lst.append((k, int(s), int(o)))
print('v1 emitted', tot, 'wrong', w, lst)
for i in bad:
    print(
        i,
        'conf %.2f' % conf[i],
        ' '.join(
            ('+' if raw[j][1] > 0 else '-') + ('!' if raw[j][1] != truth[j] else '') + '(%d)' % gaps[j]
            for j in range(max(0, i - 3), min(n, i + 4))
        ),
    )
