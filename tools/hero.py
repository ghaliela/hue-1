#!/usr/bin/env python3
"""docs/hero.gif: four things HUE-1 does, side by side, from the firmware's own screens (needs ./test.sh first).
Run with fm1-base/.venv/bin/python tools/hero.py"""
import pathlib, subprocess, tempfile
from PIL import Image, ImageDraw, ImageFont
root = pathlib.Path(__file__).resolve().parent.parent
N, MS = 110, 60                          # frames, and the time between two
SCENES = {
    "A lesson": ["goto 5", "wait 60", "tap PLAY", "bot 1", "wait 2500"],
    "A song": ["goto 36", "wait 60", "tap PLAY", "bot 1", "wait 1500", "bot 1"],
    "A mix": ["goto 99", "wait 60", "wait 3000"],
    "Your stars": ["finish 99", "goto 0", "wait 60", "bot 1", "tap PLAY", "wait 3300", "tap PLAY", "bot 0", "wait 300"],
}
SIZE, GAP, TOP = 240, 20, 16
W, H = GAP + (SIZE + GAP) * len(SCENES), TOP + SIZE + 44
frames = [Image.new("RGB", (W, H), (11, 13, 24)) for _ in range(N)]
mask = Image.new("L", (SIZE * 4, SIZE * 4)); ImageDraw.Draw(mask).rounded_rectangle((0, 0, SIZE * 4 - 1, SIZE * 4 - 1), 56, 255)
mask = mask.resize((SIZE, SIZE), Image.LANCZOS)
font = ImageFont.load_default(18)
def run(cmds, d):
    s = pathlib.Path(d) / "s.txt"
    s.write_text("wait 800\n" + "\n".join(cmds) + "\n" + "".join(f"shot f{i:03}.png\nwait {MS}\n" for i in range(N)))
    return subprocess.Popen([root / "hue1/build/host/hue1_host", s, d], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
dirs = [tempfile.TemporaryDirectory() for _ in SCENES]
for p in [run(c, d.name) for c, d in zip(SCENES.values(), dirs)]: assert p.wait() == 0
for n, (name, d) in enumerate(zip(SCENES, dirs)):
    x = GAP + n * (SIZE + GAP)
    for i, f in enumerate(frames):
        f.paste(Image.open(f"{d.name}/f{i:03}.png").convert("RGB"), (x, TOP), mask)
        ImageDraw.Draw(f).text((x + SIZE / 2, TOP + SIZE + 12), name, (240, 240, 250), font, "ma")
pal = Image.new("RGB", (W, H * 4))
for k in range(4): pal.paste(frames[k * (N - 1) // 3], (0, H * k))
pal = pal.quantize(128, dither=Image.Dither.NONE)
q = [f.quantize(palette=pal, dither=Image.Dither.NONE) for f in frames]
(root / "docs").mkdir(exist_ok=True)
q[0].save(root / "docs/hero.gif", save_all=True, append_images=q[1:], duration=MS, loop=0, optimize=True)
frames[N // 2].save(root / "hue1/build/hero.png")
