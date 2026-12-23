#!/usr/bin/env python3
"""emurun.py FILE.fwsc SEED [MS]: one run of the real file in the strict emulator ($FM1_EMU: fm1-live). Bluetooth is switched
on and seen to be on in the flash, then random hands from that flash. Says ok only if the chip's crash record is empty."""
import os, random, struct, subprocess, sys, tempfile
fw, seed, ms = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]) if len(sys.argv) > 3 else 15000
R, calm = random.Random(seed), seed % 2
B = "FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT- OCT+".split()
W = [1, 2, 1, 1, 1, 4, 6, 2, 5, 6, 14, 4, 2, 8] if calm else [2, 3, 2, 2, 2, 8, 12, 4, 10, 12, 8, 5, 4, 5]
K = "F3 F#3 G3 G#3 A3 A#3 B3 C4 C#4 D4 D#4 E4 F4 F#4 G4 G#4 A4 A#4 B4 C5 C#5 D5 D#5 E5 F5 F#5 G5".split()
def hands():
    t, out = 1300, []
    while t < ms - 900:
        x = R.random()
        if x < .5: b = R.choices(B, W)[0]; out += [(t, b), (t + R.choice([8, 20, 40, 90, 300]), b + "^")]
        elif x < .75: k = R.choice(K); out += [(t, f"{k}@{R.randint(1, 127)}"), (t + R.randint(5, 400), k + "^")]
        elif x < .87: out.append((t, f"e{R.randint(0, 6)}:{R.choice('+-')}{R.randint(1, 9)}"))
        elif x < .98: out.append((t, "m%02X%02X%02X" % (R.choice([0x90, 0x90, 0x80, 0xB0, 0x9F]), R.randint(0, 127), R.randint(0, 127))))
        else: out.append((t, f"pot:{R.randint(0, 4096)}"))
        t += R.choice([20, 60, 150, 400, 900] if calm else [3, 7, 15, 30, 60, 120, 250])
    return ",".join(f"{a}:{b}" for a, b in sorted(out, key=lambda q: q[0]))
with tempfile.TemporaryDirectory() as d:
    os.mkdir(d + "/work")
    def run(keys, n):
        r = subprocess.run([os.environ["FM1_EMU"], "--fwsc", fw, "--flash-chip", ("uc25hq80", "p25q80")[seed // 2 % 2], "--flash", "f.bin",
                            "--shot", str(n), "--lcd-only"], cwd=d, capture_output=True, env={**os.environ, "FM1_STRICT": "1", "FM1_DUMPRAM": "ram.bin", "FM1_BENCH_KEYS": keys})
        if r.returncode: sys.exit(print(f"BAD run {seed}: the emulator stopped ({r.returncode})"))
        w = struct.unpack("<12I", open(d + "/ram.bin", "rb").read()[0x7C000:0x7C030])
        if w[0] == 0x43525348 and w[1]: sys.exit(print(f"BAD run {seed}: CRASH, PC {w[3]:#x}"))
    run("1500:GLO,1560:GLO^,1700:GLO,1760:GLO^,2000:e0:+1,2300:PLAY,2360:PLAY^", 6000)
    f = open(d + "/f.bin", "rb").read()
    if f[0xDE000:0xDE010] == b"\xff" * 16: sys.exit(print(f"BAD run {seed}: Bluetooth never came on, nothing was tested"))
    run(hands(), ms)
print("ok")
