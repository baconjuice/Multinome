#!/usr/bin/env python3
"""Generates Resources/icon.svg: Multinome's icon in the app's look.

An 8x8 monome grid on a dark tile, its amber pads lit at varibright levels:
a drum pattern along the bottom rows, a rising melody above, and the
playhead column glowing.
Render with: rsvg-convert -w 1024 -h 1024 Resources/icon.svg > Resources/icon.png
"""
import pathlib

PAD_OFF, AMBER = "#272420", "#ffa630"

def mix(a, b, t):
    ca = [int(a[i:i + 2], 16) for i in (1, 3, 5)]
    cb = [int(b[i:i + 2], 16) for i in (1, 3, 5)]
    return "#" + "".join(f"{round(x + (y - x) * t):02x}" for x, y in zip(ca, cb))

def pad_colour(level):
    if level == 0:
        return PAD_OFF
    t = (level / 15) ** 0.8
    return mix(PAD_OFF, AMBER, 0.12 + 0.88 * t)

# levels[row][col], row 0 = top
levels = [[0] * 8 for _ in range(8)]
PLAYHEAD = 5
melody = {0: 4, 1: 3, 2: 4, 3: 2, 4: 1, 6: 0, 7: 1}       # col -> row
for c, r in melody.items():
    levels[r][c] = 9 if c % 2 else 13
for c in (0, 4):
    levels[7][c] = 13                                     # kick
levels[6][2] = 9; levels[6][6] = 13                        # snare
for c in range(1, 8, 2):
    levels[5][c] = 5                                      # hats
for r in range(8):
    levels[r][PLAYHEAD] = 15 if levels[r][PLAYHEAD] else 3

out = ['<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1024" viewBox="0 0 1024 1024">',
       '<defs>',
       '<linearGradient id="bg" x1="0" y1="0" x2="0" y2="1">'
       '<stop offset="0" stop-color="#22201c"/><stop offset="1" stop-color="#0e0d0c"/></linearGradient>',
       '<filter id="glow" x="-80%" y="-80%" width="260%" height="260%">'
       '<feGaussianBlur stdDeviation="16"/></filter>',
       '</defs>',
       '<rect x="100" y="100" width="824" height="824" rx="185" fill="url(#bg)"/>',
       '<rect x="101" y="101" width="822" height="822" rx="184" fill="none" stroke="#3a3631" stroke-width="2"/>']

N, PAD, GAP = 8, 70, 18
size = N * PAD + (N - 1) * GAP
x0 = y0 = 512 - size / 2

glows, pads = [], []
for r in range(N):
    for c in range(N):
        x, y = x0 + c * (PAD + GAP), y0 + r * (PAD + GAP)
        lv = levels[r][c]
        col = pad_colour(lv)
        if lv >= 9:
            glows.append(f'<rect x="{x - 6:.1f}" y="{y - 6:.1f}" width="{PAD + 12}" height="{PAD + 12}" rx="18" '
                         f'fill="{AMBER}" opacity="{0.25 + 0.4 * (lv - 9) / 6:.2f}" filter="url(#glow)"/>')
        pads.append(f'<rect x="{x:.1f}" y="{y:.1f}" width="{PAD}" height="{PAD}" rx="12" fill="{col}"/>')
        pads.append(f'<rect x="{x + 9:.1f}" y="{y + 4:.1f}" width="{PAD - 18}" height="{PAD * 0.3:.1f}" rx="7" '
                    f'fill="#ffffff" opacity="{0.10 if lv else 0.035}"/>')

out += glows + pads + ['</svg>']
path = pathlib.Path(__file__).resolve().parent.parent / "Resources" / "icon.svg"
path.parent.mkdir(exist_ok=True)
path.write_text("\n".join(out))
print(path)
