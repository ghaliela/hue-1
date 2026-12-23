#!/usr/bin/env python3
"""docs/map.png: every path through HUE-1, drawn with the firmware's own screens (needs ./test.sh first).
Run with fm1-base/.venv/bin/python tools/map.py"""
import pathlib, subprocess, tempfile
from PIL import Image, ImageDraw, ImageFont
root = pathlib.Path(__file__).resolve().parent.parent
GO, HOME, TEXT, MUTED, BG = (111, 224, 90), (255, 225, 74), (244, 242, 255), (154, 160, 198), (11, 13, 26)
MIX = ["goto 99", "wait 60", "wait 1500", "tap PLAY", "wait 50"]
ROWS = [
    ("Lessons", ["goto 6", "wait 60", "tap HOME", "wait 700"], [
        ("Look and listen", ["goto 5", "wait 60", "wait 900"]), ("Try it", ["tap PLAY", "bot 1", "wait 4000"]), ("In time", ["wait 14000"]),
        ("Your stars", ["finish 0", "bot 0", "goto 0", "wait 60", "bot 1", "tap PLAY", "wait 3300", "tap PLAY", "wait 1700", "bot 0"])]),
    ("Songs", ["tap HOME", "tap HOME", "wait 100", "turn SELECT 4", "wait 200"], [
        ("Listen", ["tap PLAY", "wait 2500"]), ("It waits for you", ["tap OCT+", "bot 1", "wait 2500"]), ("Slowly, in time", ["tap OCT+", "wait 5500"]),
        ("Full speed", ["tap OCT+", "wait 5000"]), ("Your stars", ["finish 36", "bot 0"])]),
    ("Mixes", ["tap HOME", "tap HOME", "wait 100", "turn SELECT 3", "wait 200"], [
        ("Hear the mix", ["tap PLAY", "wait 2500"]), ("Drums, then bass", ["tap OCT+", "bot 1", "wait 1200"]), ("Chords", ["bot 0", "tap OCT+", "tap OCT+", "bot 1", "wait 6000"]),
        ("The tune", ["tap OCT+", "tap OCT+", "wait 5000"]), ("Balance all four", ["bot 0", "tap OCT+", "turn K1 18", "turn K2 14", "turn K4 9", "wait 300"]), ("Your stars", ["finish 99"])]),
]
script, n = ["wait 800"], 0
for _, cmds, steps in ROWS:
    for c in [cmds] + [s[1] for s in steps]:
        script += c + [f"shot m{n}.png"]; n += 1
script += ["bot 0", "tap HOME", "wait 100", "tap GLO", "wait 200", "shot help.png"]
d = tempfile.mkdtemp(); (pathlib.Path(d) / "s.txt").write_text("\n".join(script) + "\n")
r = subprocess.run([root / "hue1/build/host/hue1_host", f"{d}/s.txt", d], capture_output=True, text=True)
assert r.returncode == 0, r.stdout[-600:]
Z, SZ, GAP, X0, RH = 2, 176, 40, 30, 268                # drawn at twice the size
W, H = X0 * 2 + 7 * SZ + 6 * GAP + 26, 96 + 3 * RH + 218
im = Image.new("RGB", (W * Z, H * Z), BG); dr = ImageDraw.Draw(im)
F = lambda s: ImageFont.load_default(s * Z)
def text(x, y, t, s, c, a="la"): dr.text((x * Z, y * Z), t, c, F(s), a)
def screen(name, x, y):
    s = Image.open(f"{d}/{name}.png").convert("RGB").resize((SZ * Z, SZ * Z), Image.LANCZOS)
    m = Image.new("L", s.size); ImageDraw.Draw(m).rounded_rectangle((0, 0, SZ * Z - 1, SZ * Z - 1), 14 * Z, 255); im.paste(s, (x * Z, y * Z), m)
    dr.rounded_rectangle((x * Z, y * Z, (x + SZ) * Z, (y + SZ) * Z), 14 * Z, outline=(60, 66, 110), width=Z)
def arrow(x0, y0, x1, y1, c, both=False):
    dr.line((x0 * Z, y0 * Z, x1 * Z, y1 * Z), c, 3 * Z)
    for (x, y, s) in [(x1, y1, 1)] + ([(x0, y0, -1)] if both else []):
        dx, dy = (s * 8, 0) if y0 == y1 else (0, s * 8 * (1 if y1 > y0 else -1))
        dr.polygon([((x + dx * .4) * Z, (y + dy * .4) * Z), ((x - dx - dy * .8) * Z, (y - dy - dx * .8) * Z), ((x - dx + dy * .8) * Z, (y - dy + dx * .8) * Z)], c)
text(X0, 22, "Every path through HUE-1", 27, TEXT)
x = X0 + 400
for c, t in ((GO, "PLAY goes on (parts you play move on by themselves)"), (HOME, "HOME goes back, or to the next tab")):
    dr.rounded_rectangle((x * Z, 32 * Z, (x + 26) * Z, 40 * Z), 4 * Z, c); text(x + 36, 25, t, 17, c); x += 490
n, X = 0, X0 + 26
for k, (name, _, steps) in enumerate(ROWS):
    y = 96 + k * RH
    for i in range(len(steps) + 1):
        x = X + i * (SZ + GAP); screen(f"m{n}", x, y); n += 1
        text(x + SZ / 2, y + SZ + 8, name if i == 0 else steps[i - 1][0], 19 if i == 0 else 16, TEXT if i == 0 else MUTED, "ma")
        if i: arrow(x - GAP + 6, y + SZ / 2, x - 8, y + SZ / 2, GO)
    if k < 2: arrow(X + SZ / 2, y + SZ + 36, X + SZ / 2, y + RH - 10, HOME); text(X + SZ / 2 + 12, y + SZ + 44, "HOME", 15, HOME)
yl, yr = 96 + SZ / 2, 96 + 2 * RH + SZ / 2                # from Mixes back up to Lessons
dr.line([(X * Z - 4 * Z, yr * Z), ((X - 22) * Z, yr * Z), ((X - 22) * Z, yl * Z), ((X - 14) * Z, yl * Z)], HOME, 3 * Z, joint="curve"); arrow(X - 22, yl, X - 6, yl, HOME)
y = 96 + 3 * RH; screen("help", X, y)
text(X + SZ + GAP, y + 2, "Anywhere", 21, TEXT)
for i, (a, b) in enumerate([("HOME", "in a lesson, song or mix: back to its list"), ("OCT - / OCT +", "in a lesson, song or mix: a part back, a part on"), ("REC", "hear it again; in a list: hear it before you pick it"),
        ("PRESETS", "another sound. SEL: the song's own. SAVE: make this one its own"), ("GLO", "this list of controls. So does any button with no job on that screen")]):
    text(X + SZ + GAP, y + 38 + i * 28, a, 17, HOME if i == 0 else TEXT); text(X + SZ + GAP + 150, y + 38 + i * 28, b, 17, MUTED)
im.quantize(200, dither=Image.Dither.NONE).save(root / "docs/map.png", optimize=True); print(im.size)
