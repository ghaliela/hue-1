#!/usr/bin/env python3
"""The song book: songs.txt -> hue1/songs.h, and your own songs -> hue1/my_songs.h (kept out of git).

  make.py                      build songs.h: the public songs only
  make.py --mine               your own songs too: never share what you build with them
  make.py --js FILE            also the lists of names, for the web page
  make.py --add SONG.mid "Title" ["who, when"] [--track N] [--bars N]
                               turn a MIDI file's melody into songs/private/TITLE.txt
  make.py --chords             the left hand it works out for each song, a bar between two |
  make.py --test               the checks

Your own songs: put files like songs.txt in songs/private/, or --add a MIDI file. They stay on this computer."""
import json, re, struct, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PRIVATE = ROOT / "songs" / "private"
LOW, HIGH = 53, 79                               # the FM-1's keys: F3 .. G5
PC = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
MAX_SONGS = 56                                   # ids 88..95 are the songs sent over USB (hue1/usong.h)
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
    songs, head, body, hand = [], None, [], []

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
        unit = bar if bar <= 16 else 8
        left = left_hand(notes, unit)
        if hand:
            left = told(hand, notes, unit, f"{where}, {title}")
        heard = [n for n, _ in notes if n]
        fast = sum(30000 / bpm * l < 260 for n, l in notes if n) / len(heard)
        black = sum(n % 12 in (1, 3, 6, 8, 10) for n in heard) / len(heard)
        wide = max(heard) - min(heard)
        points = (fast > .35) + (fast > .75) + (black > 0) + (black > .12) + (wide > 12) + (len(heard) > 70)
        songs.append(dict(title=title, by=by, bpm=bpm, bar=unit, left=left, drums=0 if beat == 3 else 2 if bar == 16 else 1, notes=notes, sound=SOUNDS.index(sound), level=1 if points <= 1 else 2 if points <= 3 else 3))

    for line in text.splitlines():
        if line.startswith("="):
            done()
            head, body, hand = line[1:], [], []
        elif line.startswith("@"):
            hand += [b.strip() for b in line[1:].split("|")]
        elif line.strip() and not line.startswith("#"):
            body.append(line)
    done()
    return songs


# ---------------------------------------------------------------- the left hand
MAJOR = [6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88]      # how much each step of a key is
MINOR = [6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17]      # used (Krumhansl and Kessler)
# the chords of a key: semitones over its first note, minor or not, how welcome
IN_MAJOR = [(0, 0, .5), (7, 0, .3), (5, 0, .3), (9, 1, 0), (2, 1, 0), (4, 1, -.6)]
IN_MINOR = [(0, 1, .5), (7, 0, .3), (5, 1, .2), (10, 0, 0), (8, 0, 0), (3, 0, 0)]


def find_key(notes):
    """(first note 0..11, minor) of the key these [(note, length)] are most likely in. web/songs-usb.js does the same"""
    use = [0.0] * 12
    for n, l in notes:
        if n:
            use[n % 12] += l
    last = [n for n, _ in notes if n][-1] % 12
    mean = sum(use) / 12

    def fits(k):
        tonic, minor = k
        p = MINOR if minor else MAJOR
        m = sum(p) / 12
        a = [use[(tonic + i) % 12] - mean for i in range(12)]
        b = [x - m for x in p]
        size = (sum(x * x for x in a) * sum(x * x for x in b)) ** .5 or 1
        return sum(x * y for x, y in zip(a, b)) / size + (.25 if last == tonic else 0)
    return max(((t, m) for m in (0, 1) for t in range(12)), key=fits)


def left_hand(notes, bar):
    """a chord a bar, or two: [(code, length)], code 1 + root + 12 when minor, 0 nothing yet. The likeliest way through
    the key's chords: the tune's notes in them, few changes, home at both ends"""
    tonic, minor = find_key(notes)
    chords = [((tonic + s) % 12, m, w) for s, m, w in (IN_MINOR if minor else IN_MAJOR)]
    size = bar if bar <= 6 else bar // 2
    total = sum(l for _, l in notes)
    parts = [[] for _ in range(-(-total // size))]
    at = 0
    for n, l in notes:
        for u in range(at, at + l):
            if n:
                parts[u // size].append((n % 12, 1 + (u % size == 0)))
        at += l
    N = len(parts)
    best = None
    for i, p in enumerate(parts):
        full = sum(w for _, w in p) or 1
        row = []
        for j, (root, m, like) in enumerate(chords):
            tones = {root, (root + 4 - m) % 12, (root + 7) % 12}
            v = 3 * sum(w if n in tones else -.8 * w for n, w in p) / full + like
            if j == 0 and i in (0, N - 1):
                v += 1.5
            if best is None:
                row.append((v, [j]))
                continue
            step = .9 if i * size % bar else .3
            prev = max(range(len(chords)), key=lambda k: best[k][0] - (step if k != j else 0) + (.4 if k == 1 and j == 0 else 0))
            row.append((best[prev][0] - (step if prev != j else 0) + (.4 if prev == 1 and j == 0 else 0) + v, best[prev][1] + [j]))
        best = row
    out, heard = [], False
    for i, j in enumerate(max(best, key=lambda x: x[0])[1]):
        heard = heard or bool(parts[i])
        code = 1 + chords[j][0] + 12 * chords[j][1] if heard else 0
        length = min(size, total - i * size)
        if out and out[-1][0] == code and i * size % bar:
            out[-1] = (code, out[-1][1] + length)
        else:
            out.append((code, length))
    return out


def told(hand, notes, bar, where):
    """the chords a song gives itself (its @ line): one a bar, or two with a / between"""
    total, out = sum(l for _, l in notes), []
    if len(hand) != -(-total // bar):
        raise SystemExit(f"{where}: {len(hand)} bars of chords for {-(-total // bar)} bars of tune")
    for i, b in enumerate(hand):
        two = b.split("/")
        left = min(bar, total - i * bar)
        for k, c in enumerate(two):
            m = re.fullmatch(r"(?:([A-G]#?)(m?)|-)", c)
            if not m or len(two) > 2 or bar % len(two):
                raise SystemExit(f"{where}: {b!r} is not a chord")
            length = min(left, bar // len(two))
            left -= length
            if length:
                out.append((0 if c == "-" else 1 + NAMES.index(m[1]) + 12 * bool(m[2]), length))
    return out


def chord_name(c):
    return NAMES[(c - 1) % 12] + ("m" if c > 12 else "") if c else "-"


def header(songs, name, about):
    q = lambda s: json.dumps(s)
    out = [f"/* {about}, made by songs/make.py: edit the text, not this. */", "#pragma once"]
    for i, s in enumerate(songs):
        out.append(f"static const tnote_t {name}_{i}[] = {{" + ", ".join(f"{{{n}, {l}}}" for n, l in s["notes"]) + "};")
        out.append(f"static const tnote_t {name}_L{i}[] = {{" + ", ".join(f"{{{n}, {l}}}" for n, l in s["left"]) + "};")
    rows = ", \\\n    ".join(f"{{{q(s['title'])}, {q(s['by'])}, {{{len(s['notes'])}, {s['bpm']}, {name}_{i}}}, {s['drums']}, {s['level']}, {s['sound']}, {s['bar']}, {{{len(s['left'])}, {s['bpm']}, {name}_L{i}}}}}" for i, s in enumerate(songs))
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
        return (sum(LOW <= n <= HIGH for n in got), -sum(n % 12 in (1, 3, 6, 8, 10) for n in got), shift % 12 == 0, -abs(shift))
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
    assert left_hand([(60, 8), (64, 8), (67, 8), (65, 8), (62, 8), (59, 8), (60, 8)], 8)[0] == (1, 8)      # home first
    assert find_key([(69, 4), (72, 4), (76, 4), (68, 2), (69, 8)]) == (9, 1)
    s = parse("= A | b | 100 | 4 | 4\n@ - | C/Gm | F#\nC4 | D4:2 r E4 | F#4:3\n", "t")[0]
    assert s["left"] == [(0, 4), (1, 2), (20, 2), (7, 3)], s["left"]
    assert all(sum(l for _, l in x["left"]) == sum(l for _, l in x["notes"]) for x in parse((ROOT / "songs/songs.txt").read_text(), "songs.txt"))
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
    if "--chords" in opt:
        for s in parse((ROOT / "songs/songs.txt").read_text(), "songs.txt"):
            at, line = 0, ""
            for c, l in s["left"]:
                line += (" | " if at % s["bar"] == 0 and at else " ") + chord_name(c)
                at += l
            print(f"{s['title']:22}{line}")
        sys.exit()
    if "--test" in opt:
        test()
        sys.exit()
    if "--add" in opt:
        if len(args) < 2:
            raise SystemExit(__doc__)
        add(args[0], args[1], args[2] if len(args) > 2 else "my own copy", int(opt["--track"]) if "--track" in opt else None, int(opt.get("--bars", 24)))
    build(opt.get("--js"), "--mine" in opt)
