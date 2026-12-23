#!/usr/bin/env python3
"""The song book: songs.txt -> hue1/songs.h, and your own songs -> hue1/my_songs.h (kept out of git).

  make.py                      build songs.h: the public songs only
  make.py --mine               your own songs too: never share what you build with them
  make.py --js FILE            also the lists of names, for the web page
  make.py --add SONG.mid "Title" ["who, when"] [--track N] [--bars N]
                               turn a MIDI file's melody into songs/private/TITLE.txt
  make.py --test               the checks

Your own songs: put files like songs.txt in songs/private/, or --add a MIDI file. They stay on this computer."""
import json, re, struct, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PRIVATE = ROOT / "songs" / "private"
LOW, HIGH = 53, 79                               # the FM-1's keys: F3 .. G5
PC = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
MAX_SONGS = 64
SOUNDS = ["Keys", "Bell", "Organ", "Bass", "Pluck", "Flute", "Pad", "Piano", "Harpsichord", "Marimba", "Music box", "Strings", "Brass", "Clarinet", "Guitar", "Lead"]   # engine.c PATCH_NAME


def note(tok, where):
    m = re.fullmatch(r"(?:([A-G])(#?)(\d)|r)(?::(\d+))?", tok)
    if not m:
        raise SystemExit(f"{where}: {tok!r} is not a note")
    n = 0 if tok[0] == "r" else 12 * (int(m[3]) + 1) + PC[m[1]] + (m[2] == "#")
    if n and not LOW <= n <= HIGH:
        raise SystemExit(f"{where}: {tok} is outside F3 .. G5")
    if not 1 <= int(m[4] or 1) <= 64:
        raise SystemExit(f"{where}: {tok} lasts 1 to 64")
    return n, int(m[4] or 1)


def parse(text, where):
    songs, head, body = [], None, []

    def done():
        if not head:
            return
        title, by, bpm, bar, beat, sound = ([x.strip() for x in head.split("|")] + ["Piano"])[:6]
        if sound not in SOUNDS:
            raise SystemExit(f"{where}, {title}: {sound!r} is not one of {', '.join(SOUNDS)}")
        bpm, bar, beat, notes = int(bpm), int(bar), int(beat), []
        bars = [b.split() for b in " ".join(body).split("|") if b.strip()]
        for i, b in enumerate(bars):
            part = [note(t, f"{where}, {title}, bar {i + 1}") for t in b]
            size = sum(l for _, l in part)
            if i == 0 and size < bar:
                notes.append((0, bar - size))            # notes before the first beat: rest up to them
            elif size != bar and i != len(bars) - 1:
                raise SystemExit(f"{where}, {title}: bar {i + 1} is {size} units long, not {bar}")
            notes += part
        while notes and not notes[-1][0]:
            notes.pop()
        if not (40 <= bpm <= 200 and 4 <= len(notes) <= 250 and len(title) <= 21 and title.isascii() and by.isascii() and len(by) <= 40):
            raise SystemExit(f"{where}, {title}: tempo 40..200, 4..250 notes (it has {len(notes)}), a plain title of up to 21 letters")
        heard = [n for n, _ in notes if n]
        fast = sum(30000 / bpm * l < 260 for n, l in notes if n) / len(heard)
        black = sum(n % 12 in (1, 3, 6, 8, 10) for n in heard) / len(heard)
        wide = max(heard) - min(heard)
        points = (fast > .35) + (fast > .75) + (black > 0) + (black > .12) + (wide > 12) + (len(heard) > 70)
        songs.append(dict(title=title, by=by, bpm=bpm, drums=0 if beat == 3 else 2 if bar == 16 else 1, notes=notes, sound=SOUNDS.index(sound), level=1 if points <= 1 else 2 if points <= 3 else 3))

    for line in text.splitlines():
        if line.startswith("="):
            done()
            head, body = line[1:], []
        elif line.strip() and not line.startswith("#"):
            body.append(line)
    done()
    return songs


def header(songs, name, about):
    q = lambda s: json.dumps(s)
    out = [f"/* {about}, made by songs/make.py: edit the text, not this. */", "#pragma once"]
    for i, s in enumerate(songs):
        out.append(f"static const tnote_t {name}_{i}[] = {{" + ", ".join(f"{{{n}, {l}}}" for n, l in s["notes"]) + "};")
    rows = ", \\\n    ".join(f"{{{q(s['title'])}, {q(s['by'])}, {{{len(s['notes'])}, {s['bpm']}, {name}_{i}}}, {s['drums']}, {s['level']}, {s['sound']}}}" for i, s in enumerate(songs))
    out.append(f"#define {name}_ROWS \\\n    {rows}{',' if rows else ''}")
    return "\n".join(out) + "\n"


# ---------------------------------------------------------------- a MIDI file's melody
def midi_notes(data):
    """[(track, channel, note, start, length)] in ticks, ticks a quarter, tempo in quarters a minute"""
    if data[:4] != b"MThd":
        raise SystemExit("that is not a MIDI file")
    div = struct.unpack(">H", data[12:14])[0]
    if div & 0x8000:
        raise SystemExit("this MIDI file counts in film frames, which make.py does not read")
    at, track, notes, bpm = 14, 0, [], None
    while at + 8 <= len(data):
        kind, size = data[at:at + 4], struct.unpack(">I", data[at + 4:at + 8])[0]
        p, end, at = at + 8, min(at + 8 + size, len(data)), at + 8 + size
        if kind != b"MTrk":
            continue
        t, status, on = 0, 0, {}

        def number(p):
            v = 0
            while True:
                v = v << 7 | data[p] & 127
                p += 1
                if data[p - 1] < 128:
                    return v, p
        while p < end:
            d, p = number(p)
            t += d
            if data[p] & 0x80:
                status = data[p]
                p += 1
            if status == 0xFF:
                meta = data[p]
                n, p = number(p + 1)
                if meta == 0x51 and bpm is None:
                    bpm = 60e6 / int.from_bytes(data[p:p + n], "big")
                p += n
            elif status in (0xF0, 0xF7):
                n, p = number(p)
                p += n
            else:
                two = status >> 4 not in (0xC, 0xD)
                a, b = data[p], data[p + 1] if two else 0
                p += 1 + two
                key = (status & 15, a)
                if status >> 4 in (8, 9) and key in on:
                    s = on.pop(key)
                    if t > s:
                        notes.append((track, status & 15, a, s, t - s))
                if status >> 4 == 9 and b:
                    on[key] = t
        track += 1
    return notes, div, bpm or 120


def melody(notes, div, want):
    """the top line of one track: the one asked for, else the likeliest tune (high, busy, one note at a time)"""
    parts = {}
    for tr, ch, n, s, l in notes:
        if ch != 9:
            parts.setdefault(tr, []).append((s, n, l))
    if not parts:
        raise SystemExit("no notes in that MIDI file")

    def score(k):
        p = parts[k]
        return sum(n for _, n, _ in p) / len(p) + 25 * len({s for s, _, _ in p}) / len(p) + min(len(p), 100) / 10
    for k in sorted(parts):
        print(f"  track {k}: {len(parts[k])} notes")
    pick = want if want is not None else max(parts, key=score)
    if pick not in parts:
        raise SystemExit(f"track {pick} has no notes")
    print(f"  using track {pick} (another: --track N)")
    top = {}
    for s, n, l in parts[pick]:
        if s not in top or n > top[s][0]:
            top[s] = (n, l)
    return [(s, *top[s]) for s in sorted(top)]


def add(path, title, by, want, bars):
    notes, div, bpm = midi_notes(Path(path).read_bytes())
    line = melody(notes, div, want)
    grid = lambda step: sum(abs(s / step - round(s / step)) for s, _, _ in line) / len(line)
    fine = grid(div / 2) > .06                           # eighths are enough, or sixteenths
    unit = div / 4 if fine else div / 2
    q = {}
    for s, n, l in line:
        q[round(s / unit)] = n
    starts = sorted(q)
    first = starts[0] - starts[0] % (16 if fine else 8)
    limit = first + bars * (16 if fine else 8)
    starts = [s for s in starts if s < limit][:220]

    def fits(shift):
        got = [q[s] + shift for s in starts]
        return (sum(LOW <= n <= HIGH for n in got), -sum(n % 12 in (1, 3, 6, 8, 10) for n in got), -abs(shift))
    shift = max(range(-48, 49), key=fits)
    at, out = first, []
    for i, s in enumerate(starts):
        if s > at:
            out.append(("r", s - at))
        n = q[s] + shift
        while n < LOW:
            n += 12
        while n > HIGH:
            n -= 12
        ends = starts[i + 1] if i + 1 < len(starts) else s + 4
        out.append((f"{NAMES[n % 12]}{n // 12 - 1}", min(ends - s, 32)))
        at = s + out[-1][1]
    tempo = max(40, min(200, round(bpm * (2 if fine else 1))))
    size = sum(l for _, l in out)
    PRIVATE.mkdir(exist_ok=True)
    name = re.sub(r"[^a-z0-9]+", "-", title.lower()).strip("-") or "song"
    text = f"= {title} | {by} | {tempo} | {size} | 4\n" + " ".join(n + (f":{l}" if l > 1 else "") for n, l in out) + "\n"
    parse(text, title)
    (PRIVATE / f"{name}.txt").write_text(text)
    print(f"  {len(starts)} notes, moved by {shift} semitones -> songs/private/{name}.txt")


def build(js, own_too):
    songs = parse((ROOT / "songs/songs.txt").read_text(), "songs.txt")
    mine = [s for f in sorted(PRIVATE.glob("*.txt")) for s in parse(f.read_text(), f.name)] if own_too else []
    if len(songs) + len(mine) > MAX_SONGS:
        raise SystemExit(f"the song book holds {MAX_SONGS} songs")
    songs.sort(key=lambda s: s["level"])
    (ROOT / "hue1/songs.h").write_text(header(songs, "SONG", "The song book"))
    own = ROOT / "hue1/my_songs.h"
    if mine:
        own.write_text(header(mine, "MY_SONG", "Your own songs"))
    else:
        own.unlink(missing_ok=True)
    if js:
        mixes = re.findall(r'^\s*\{"([^"]+)", "([^"]+)",', (ROOT / "hue1/mixes.h").read_text(), re.M)
        data = {"SONGS": [[s["title"], s["by"], s["level"]] for s in songs + mine], "MIXES": mixes}
        Path(js).write_text("// made by songs/make.py\nwindow.HUE_BOOK = " + json.dumps(data) + ";\n")
    print(f"{len(songs)} songs, {len(mine)} of your own")


def test():
    # two quarters, an eighth pair and a chord whose top note counts, in a one-track file
    ev = b"".join(bytes(x) for x in ([0, 0x90, 60, 90], [0x60, 0x80, 60, 0], [0, 0x90, 64, 90], [0x60, 64, 0], [0, 0x90, 67, 90], [0x30, 67, 0],
                                     [0, 0x90, 69, 90], [0x30, 69, 0], [0, 0x90, 60, 90], [0, 72, 90], [0x60, 60, 0], [0, 72, 0], [0, 0xFF, 0x2F, 0]))
    data = b"MThd" + struct.pack(">IHHH", 6, 0, 1, 0x60) + b"MTrk" + struct.pack(">I", len(ev)) + ev
    notes, div, bpm = midi_notes(data)
    assert (div, bpm) == (96, 120)
    assert [(s, n) for s, n, _ in melody(notes, div, None)] == [(0, 60), (96, 64), (192, 67), (240, 69), (288, 72)]
    s = parse("= A | b | 100 | 4 | 4\nC4 | D4:2 r E4 | F#4:3\n", "t")[0]
    assert s["notes"] == [(0, 3), (60, 1), (62, 2), (0, 1), (64, 1), (66, 3)]
    for bad in ("= A | b | 100 | 4 | 4\nC4:4 | D4:3 | E4:4\n", "= A | b | 100 | 4 | 4\nC2:4 | D4:4\n"):
        try:
            parse(bad, "t")
        except SystemExit:
            continue
        raise AssertionError(bad)
    print("ok")


if __name__ == "__main__":
    args, opt = [], {}
    it = iter(sys.argv[1:])
    for a in it:
        if a in ("--js", "--track", "--bars"):
            opt[a] = next(it)
        elif a.startswith("--"):
            opt[a] = 1
        else:
            args.append(a)
    if "--test" in opt:
        test()
        sys.exit()
    if "--add" in opt:
        if len(args) < 2:
            raise SystemExit(__doc__)
        add(args[0], args[1], args[2] if len(args) > 2 else "my own copy", int(opt["--track"]) if "--track" in opt else None, int(opt.get("--bars", 24)))
    build(opt.get("--js"), "--mine" in opt)
