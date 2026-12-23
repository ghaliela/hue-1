#!/usr/bin/env python3
"""A contact sheet of the firmware's screens: sheet.py OUT.png, from a simulator script written here."""
import subprocess, sys, pathlib
from PIL import Image
root = pathlib.Path(__file__).resolve().parent
out = root / "hue1/build/host"
S = []
def shot(name, *cmds): S.append((name, cmds))
shot("map", "wait 900", "key 7 down", "wait 120"); shot("hum", "key 7 up", "goto 0", "wait 60", "wait 700")
shot("wave", "tap PLAY", "wait 100", "key 7 down", "wait 150"); shot("hilo", "key 7 up", "goto 1", "wait 60", "wait 500")
shot("ear", "bot 1", "tap PLAY", "wait 5000", "bot 0", "wait 3500"); shot("loud", "goto 2", "wait 60", "wait 500")
shot("shapes", "goto 3", "wait 60", "tap PLAY", "turn K1 1", "key 11 down", "wait 200"); shot("pulse", "key 11 up", "goto 4", "wait 60", "wait 900")
shot("tap2", "goto 5", "wait 60", "tap PLAY", "bot 1", "wait 9000", "wait 6000"); shot("ring", "bot 0", "goto 6", "wait 60", "wait 900")
shot("grid", "tap PLAY", "wait 100", "tapkey 0", "wait 80", "tapkey 4", "wait 300"); shot("pairs", "goto 8", "wait 60", "wait 400")
shot("pairsC", "tap PLAY", "wait 400"); shot("findC", "tap PLAY", "wait 400"); shot("climb", "goto 10", "wait 60", "wait 2200")
shot("hunt", "goto 11", "wait 60", "wait 400", "tapkey 9", "wait 200"); shot("listen", "goto 13", "wait 60", "wait 3000")
shot("song", "tap PLAY", "bot 1", "wait 1500", "bot 0", "wait 200"); shot("wheel", "goto 16", "wait 60", "wait 3200")
shot("minor", "goto 17", "wait 60", "tap PLAY", "bot 1", "wait 500", "bot 0", "wait 50"); shot("jam", "bot 0", "goto 20", "wait 60", "tap PLAY", "wait 6000", "key 11 down", "wait 80")
shot("fm", "key 11 up", "goto 24", "wait 60", "tap PLAY", "wait 1700"); shot("match", "goto 27", "wait 60", "tap PLAY", "wait 1800"); shot("env", "goto 26", "wait 60", "tap PLAY", "wait 1700")
shot("beat", "goto 28", "wait 60", "tap PLAY", "bot 1", "wait 3500", "bot 0"); shot("bass", "goto 29", "wait 60", "tap PLAY", "bot 1", "wait 2500", "bot 0"); shot("chords", "goto 30", "wait 60", "tap PLAY", "wait 1500")
shot("melody", "goto 31", "wait 60", "tap PLAY", "wait 400", "key 11 down", "wait 150"); shot("stars", "key 11 up", "finish 0", "tap PLAY", "goto 0", "wait 60", "wait 100", "bot 1", "tap PLAY", "wait 3300", "tap PLAY", "wait 1700")
shot("map2", "bot 0", "tap HOME", "wait 600")
shot("songs", "tap SEQ", "wait 300"); shot("songs2", *["tap OCT+", "wait 60"] * 3, "tap REC", "wait 1500"); shot("songSay", "goto 45", "wait 60", "wait 2500")
shot("songPlay", "tap PLAY", "wait 300", "tap PLAY", "bot 1", "wait 4000"); shot("mixes", "bot 0", "tap HOME", "wait 100", "tap ARP", "wait 300"); shot("mixSay", "goto 99", "wait 60", "wait 3000")
shot("mixDrums", "tap PLAY", "bot 1", "wait 1200"); shot("mixBass", "wait 5000"); shot("mixChord", "wait 8000"); shot("mixTune", "wait 14000"); shot("mixFade", "wait 40000", "bot 0", "tapkey 9", "wait 200"); shot("mixDone", "finish 99")
shot("help", "tap HOME", "wait 100", "goto 36", "wait 60", "wait 2500", "tap GLO", "wait 200"); shot("connect", "bta add Buds", "tap GLO", "turn SELECT 1", "tap PLAY", "wait 2500", "turn SELECT 1", "tap PLAY", "wait 3000"); shot("btoff", "turn SELECT -5", "turn SELECT 1", "tap PLAY", "wait 2000"); shot("preset", "tap HOME", "wait 200", "turn PRESET 1", "wait 200")
shot("midi", "tap OCT+", "wait 60", "midi TRS 90 40 64", "wait 20", "midi TRS 80 40 00", "wait 1900"); shot("midiMap", "tap HOME", "wait 100", "tap HOME", "tap HOME", "wait 1900", "midi TRS 90 30 64", "midi TRS 90 34 64", "wait 100")
shot("songs3", "midi TRS 80 30 00", "midi TRS 80 34 00", "tap SEQ", "wait 100", *["tap OCT+"] * 9, "wait 200"); shot("midiJam", "goto 20", "wait 60", "tap PLAY", "wait 2500", "midi TRS 90 3c 64", "wait 60")
script = "wait 800\n" + "".join("\n".join(c) + f"\nshot s_{n}.png\n" for n, c in S)
(out / "sheet.txt").write_text(script)
r = subprocess.run([out / "hue1_host", out / "sheet.txt", out], capture_output=True, text=True)
if r.returncode: print(r.stdout[-800:], r.stderr[-400:])
cols = 6
im = Image.new("RGB", (cols * 250, -(-len(S) // cols) * 250), (90, 90, 90))
for i, (n, _) in enumerate(S): im.paste(Image.open(out / f"s_{n}.png").convert("RGB"), (i % cols * 250 + 5, i // cols * 250 + 5))
im.save(sys.argv[1]); print(len(S), "screens")
