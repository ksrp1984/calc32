#!/usr/bin/env python3
"""Runs oracle.in through the reference under Wine; if the original crashes, writes CRASH and goes on."""
import os, subprocess, sys
def run(d, lines):
    p = lambda n: os.path.join(d, n)
    open(p('oracle.in'), 'w').write('\n'.join(lines) + '\n')
    open(p('oracle.out'), 'w').close()
    while True:
        done = open(p('oracle.out'), encoding='utf-8').read().split('\n')
        full, tail = done[:-1], done[-1]
        if len(full) >= len(lines): return full[:len(lines)]
        open(p('oracle.skip'), 'w').write(str(len(full)))
        env = {'HOME': os.environ['HOME'], 'PATH': '/usr/bin:/bin', 'DISPLAY': os.environ.get('DISPLAY', ':0'),
               'WINEDEBUG': '-all', 'LC_ALL': 'C.UTF-8'}
        if os.path.isdir(p('prefix')): env['WINEPREFIX'] = os.path.abspath(p('prefix'))
        subprocess.run(['./oracle.exe'], cwd=d, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        now = open(p('oracle.out'), encoding='utf-8').read().split('\n')
        if len(now) - 1 < len(lines):          # the process crashed on line len(now)-1
            with open(p('oracle.out'), 'a') as f: f.write('CRASH\n')
