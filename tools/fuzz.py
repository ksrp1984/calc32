#!/usr/bin/env python3
"""Compares the port with the original on random key presses: fuzz.py <count> [seed] [--save file]"""
import os, random, re, subprocess, sys
here = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, here); import oracle
ids = {m[1]: m[2] for m in re.finditer(r'#define IDC_(\w+)\s+(\d+)', open(here + '/../shared/core/resource.h').read())}
names = {v: k.replace('BUTTON_', '') for k, v in ids.items()}
B = lambda s: [ids['BUTTON_' + x] for x in s.split()]
digits = B('0 1 2 3 4 5 6 7 8 9')
std = [(digits, 50), (B('DOT'), 4), (B('ADD SUB MULT DIV'), 18), (B('EQU'), 10), (B('PERCENT SQRT RX'), 5),
       (B('SIGN BACK'), 6), (B('CE CANC'), 3), (B('MC MR MS MP'), 6), (['G'], 1)]
sci = [(digits, 45), (B('DOT'), 3), (B('A B C D E F'), 8), (B('ADD SUB MULT DIV MOD AND OR XOR LSH XeY'), 20), (B('EQU'), 8),
       (B('SIGN BACK EXP FE'), 6), (B('LEFTPAR RIGHTPAR'), 7), (B('CE CANC'), 2), (B('MC MR MS MP'), 5),
       (B('SIN COS TAN INT RX NOT PI Xe2 Xe3 LN LOG NF DMS'), 12), ([ids['CHECK_INV'], ids['CHECK_HYP']], 5),
       ([ids['RADIO_' + x] for x in 'HEX DEC OCT BIN'.split()], 4),
       ([ids['RADIO_' + x] for x in 'DEG RAD GRAD QWORD DWORD WORD BYTE'.split()], 3), (['G'], 1)]
units = [len(re.findall(r'^\s*DECLARE_CONV_UNIT', b, re.M)) for b in
         [re.search(r'conv_%s\[\] = \{(.*?)DECLARE_CONV_END' % c, open(here + '/../shared/core/conv_table.c').read(), re.S)[1]
          for c in re.findall(r'^\s*DECLARE_CONV_CAT\((\w+)\)', open(here + '/../shared/core/conv_table.c').read(), re.M)]]
def case(r):
    lay = r.choice([0, 0, 0, 1, 1, 2]); out = []
    if lay == 0 and r.random() < .15: out.append('S')
    for _ in range(r.randint(4, 24)):
        t = sci if lay == 0 else std
        if out and out[0] == 'S': t = t + [(B('DAT AVE SUM S'), 15)]
        if lay == 2 and r.random() < .15:
            c = r.randrange(len(units)); out.append('K%d,%d,%d' % (c, r.randrange(units[c]), r.randrange(units[c]))); continue
        out.append(r.choice(r.choices([x[0] for x in t], [x[1] for x in t])[0]))
    return '%d;%s' % (lay, ' '.join(out))
def port(lines, exe):
    p = subprocess.run([exe, '--compat'], input='\n'.join(lines) + '\n', capture_output=True, text=True)
    if p.returncode: print('THE PORT CRASHED', p.returncode)
    return re.sub(r'-?nan', 'nan', p.stdout).split('\n')
if __name__ == '__main__':
    n = int(sys.argv[1]); seed = int(sys.argv[2]) if len(sys.argv) > 2 else 1
    r = random.Random(seed); L = [case(r) for _ in range(n)]
    O = oracle.run(os.environ.get('ORACLE_DIR', here + '/oracle-build'), L)
    O = [re.sub(r'-?nan(\((ind|snan)\))?', 'nan', o) for o in O]   # C runtimes print NaN differently
    P = port(L, os.environ.get('RUNNER', here + '/../build/runner-reactos')); bad = crash = steps = 0
    for l, o, p in zip(L, O, P):
        if o == 'CRASH': crash += 1; continue
        steps += o.count('\t')
        if o != p:
            bad += 1
            if bad <= 12:
                a, b = o.split('\t'), p.split('\t'); t = l.split(';')[1].split()
                i = next(i for i in range(len(a)) if a[i] != b[i])
                print(l[0], ' '.join(names.get(x, x) for x in t[:i+1]), '\n   ReactOS:', a[max(0,i-1):i+1], '\n   port:   ', b[max(0,i-1):i+1])
    print(f'sequences {n}, key presses {steps}, mismatches {bad}, crashes of the original {crash}')
    if '--save' in sys.argv:
        with open(sys.argv[sys.argv.index('--save') + 1], 'w') as f:
            for l, o in zip(L, O):
                if o != 'CRASH': f.write(l + '\n' + o + '\n')
    sys.exit(bad > 0)
