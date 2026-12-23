#!/usr/bin/env python3
"""Draws the icon: res/calc32.svg and PNG files (needs rsvg-convert from librsvg2-bin)"""
import os, subprocess
res = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'res')
DEFS = '''<defs>
<linearGradient id="body" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#4a5568"/><stop offset="1" stop-color="#262c38"/></linearGradient>
<linearGradient id="lcd" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#d3efdc"/><stop offset="1" stop-color="#a5d6b8"/></linearGradient>
<linearGradient id="key" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ffffff"/><stop offset="1" stop-color="#d5dae3"/></linearGradient>
<linearGradient id="op" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#6fa8ff"/><stop offset="1" stop-color="#3a74d8"/></linearGradient>
<linearGradient id="eq" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ffb054"/><stop offset="1" stop-color="#ee7f1d"/></linearGradient>
</defs>'''
def rect(x, y, w, h, r, fill, extra=''): return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{fill}" {extra}/>'
def line(x1, y1, x2, y2, w, c='#fff'): return f'<path d="M{x1} {y1}L{x2} {y2}" stroke="{c}" stroke-width="{w}" stroke-linecap="round"/>'

def big():
    s = [DEFS, rect(22, 8, 84, 114, 12, '#000', 'opacity="0.18"'), rect(22, 5, 84, 114, 12, 'url(#body)'),
         rect(23, 6, 82, 112, 11, 'none', 'stroke="#fff" stroke-opacity="0.18" stroke-width="2"'),
         rect(31, 14, 66, 26, 5, 'url(#lcd)')]
    # the number on the display: plain strokes and zeros
    ink = '#22543d'
    for x in (62, 76): s.append(rect(x, 20, 9, 14, 3.5, 'none', f'stroke="{ink}" stroke-width="3"'))
    s += [line(54, 20.5, 54, 33.5, 3.2, ink), line(50.5, 23, 54, 20.5, 3.2, ink)]
    for r in range(4):
        for c in range(4):
            x, y = 31 + c * 17.2, 47 + r * 16.6
            if c == 3 and r == 3: continue
            if c == 3 and r == 2:
                s.append(rect(x, y, 14.4, 30.2, 3.5, 'url(#eq)'))
                s += [line(x + 4, y + 12.6, x + 10.4, y + 12.6, 2.4), line(x + 4, y + 17.8, x + 10.4, y + 17.8, 2.4)]
                continue
            s.append(rect(x, y, 14.4, 13.6, 3.5, 'url(#op)' if c == 3 else 'url(#key)'))
            if c == 3:
                s.append(line(x + 4, y + 6.8, x + 10.4, y + 6.8, 2.4))
                if r == 0: s.append(line(x + 7.2, y + 3.6, x + 7.2, y + 10, 2.4))
    return svg(128, s)

def small():   # 16-24 px: six large keys
    s = [DEFS, rect(2, 0.5, 12, 15, 2, 'url(#body)'), rect(3.5, 2, 9, 4, 0.8, 'url(#lcd)')]
    for r in range(2):
        for c in range(3):
            s.append(rect(3.5 + c * 3.25, 7.3 + r * 3.4, 2.5, 2.7, 0.6, ('url(#op)', 'url(#eq)')[r] if c == 2 else 'url(#key)'))
    return svg(16, s)

def svg(n, parts): return f'<svg xmlns="http://www.w3.org/2000/svg" width="{n}" height="{n}" viewBox="0 0 {n} {n}">\n' + '\n'.join(parts) + '\n</svg>\n'
open(res + '/calc32.svg', 'w').write(big()); open(res + '/calc32-small.svg', 'w').write(small())
for n in (16, 22, 24, 32, 48, 64, 128, 256):
    src = 'calc32-small.svg' if n <= 24 else 'calc32.svg'
    subprocess.run(['rsvg-convert', '-w', str(n), '-h', str(n), '-o', f'{res}/icon-{n}.png', f'{res}/{src}'], check=True)
