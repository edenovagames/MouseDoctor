"""번역 표 검사: 빠진 글, 쓰이지 않는 글, 자리(%d, %s) 어긋남, T() 없이 쓴 서식을 찾는다.  python tests/lang_check.py"""

import glob
import os
import re
import sys

sys.stdout.reconfigure(encoding='utf-8')
src = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src')
LIT = r'L"(?:[^"\\]|\\.)*"'
HANGUL = re.compile('[가-힣]')
SPEC = re.compile(r'%(?:%|[-+ 0#]*\d*(?:\.\d+)?[a-zA-Z])')
bad = 0


def fail(*a):
    global bad
    bad += 1
    print('FAIL', *a)


def read(f):
    s = open(f, encoding='utf-8').read()
    s = re.sub(r'#ifdef LANG_CHECK.*?#endif', '', s, flags=re.S)  # 개발용 검사 코드
    return re.sub(r'(?m)(?<!:)//(?![^"\n]*"[^"\n]*$).*$', '', re.sub(r'/\*.*?\*/', '', s, flags=re.S))


def join(s):  # 이어 쓴 문자열을 하나로
    return ''.join(x[2:-1] for x in re.findall(LIT, s))


used = {}
for f in glob.glob(src + '/**/*', recursive=True):
    n = os.path.relpath(f, src).replace('\\', '/')
    if n.startswith(('obj/', 'lang/')) or not f.endswith(('.h', '.cpp')):
        continue
    s = read(f)
    for m in re.finditer(LIT + r'(?:\s*' + LIT + ')*', s):
        k = join(m[0])
        if not HANGUL.search(k):
            continue
        used.setdefault(k, n + ':%d' % (s.count('\n', 0, m.start()) + 1))
        call = s[max(0, s.rfind(';', 0, m.start())) : m.start()]
        if SPEC.search(k.replace('%%', '')) and not re.search(r'\b(T|say)\([^;]*$', call):
            fail('T() 나 say() 로 감싸지 않은 서식', n, k)
        if re.search(r'(AppendMenuW|MessageBoxW|SetTitle|SetDescription|lstrcpynW)\([^;]*$', call) and not re.search(
            r'\b(T|say)\([^;]*$', call
        ):
            fail('T() 로 감싸지 않은 글', n, k)
print('원문', len(used))
for f in sorted(glob.glob(src + '/lang/*.h')):
    n = os.path.basename(f)
    if n == 'lang.h':
        continue
    s = read(f)
    pairs = re.findall(r'\{\s*(' + LIT + r'(?:\s*' + LIT + r')*)\s*,\s*(' + LIT + r'(?:\s*' + LIT + r')*)\s*\}', s)
    table = {}
    for a, b in pairs:
        a, b = join(a), join(b)
        if a in table:
            fail(n, '두 번 나옴', a)
        table[a] = b
        if (
            SPEC.findall(a) != SPEC.findall(b)
            and '%' in a + b
            and SPEC.findall(a.replace('100%가', '')) != SPEC.findall(b.replace('100% ', ''))
        ):
            fail(n, '자리가 다름', a, '|', b)
        if HANGUL.search(b):
            fail(n, '번역에 한글', b)
    for k in used:
        if k not in table:
            fail(n, '빠짐', used[k], k)
    for k in table:
        if k not in used:
            fail(n, '쓰이지 않음', k)
    print(n, len(table))
print('ALL PASS' if not bad else '%d FAILED' % bad)
sys.exit(bad > 0)
