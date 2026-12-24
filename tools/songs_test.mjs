// The song sender's checks (web/songs-usb.js), and hue1/tests/usong.txt from it: node tools/songs_test.mjs
// The simulator then plays that script: the page's own messages into the firmware.
import { createRequire } from "node:module";
import { execFileSync } from "node:child_process";
import { readFileSync, writeFileSync, mkdtempSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import assert from "node:assert/strict";
const root = dirname(dirname(fileURLToPath(import.meta.url)));
const S = createRequire(import.meta.url)(join(root, "web/songs-usb.js"));

// ---- a MIDI file made here: a tune over chords, 4/4, 96 ticks a quarter
const num = (n) => { const b = [n & 127]; while (n >>= 7) b.unshift(n & 127 | 128); return b; };
const track = (events) => {
  let t = 0;
  const b = events.sort((x, y) => x[0] - y[0]).flatMap(([at, ...e]) => { const d = at - t; t = at; return [...num(d), ...e]; });
  b.push(0, 0xFF, 0x2F, 0);
  return [0x4D, 0x54, 0x72, 0x6B, b.length >> 24 & 255, b.length >> 16 & 255, b.length >> 8 & 255, b.length & 255, ...b];
};
const file = (...tracks) => Uint8Array.from([0x4D, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, 1, 0, tracks.length, 0, 96, ...tracks.flat()]).buffer;
const play = (ch, list) => list.flatMap(([n, s, l]) => [[s, 0x90 | ch, n, 90], [s + l - 1, 0x80 | ch, n, 0]]);
const TUNE = [72, 72, 79, 79, 81, 81, 79, 77, 77, 76, 76, 74, 74, 72];             // an octave over what the FM-1 has
const at = [0, 1, 2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 14];
const tune = play(0, TUNE.map((n, i) => [n, at[i] * 96, (i === 6 || i === 13 ? 2 : 1) * 96]));
const chords = play(1, [[48, 0], [52, 0], [55, 0], [48, 192], [52, 192], [55, 192], [53, 384], [57, 384], [60, 384], [48, 576], [52, 576], [55, 576],
  [53, 768], [57, 768], [60, 768], [48, 960], [52, 960], [55, 960], [55, 1152], [59, 1152], [62, 1152], [48, 1344], [52, 1344], [55, 1344]].map(([n, s]) => [n, s, 192]));
const mid = S.readMidi(file(track([[0, 0xFF, 0x51, 3, 0x07, 0xA1, 0x20], [0, 0xFF, 0x58, 4, 3, 2, 24, 8].with(4, 4), [0, 0xFF, 0x03, 4, 0x54, 0x75, 0x6E, 0x65], ...tune]), track(chords)));
assert.equal(mid.notes.length, 14 + 24);
const parts = S.parts(mid);
assert.deepEqual([parts[0].id, parts[0].name, parts[0].count], [0, "Tune", 14]);
const song = S.makeSong(mid, parts[0].id, { title: "Twinkle é test", by: "me", sound: "Bell" });
assert.deepEqual([song.title, song.bpm, song.bar, song.drums, song.sound], ["Twinkle e test", 120, 8, 1, 1]);
assert.deepEqual(song.notes.map(([n]) => n % 12), TUNE.map((n) => n % 12));
assert.ok(song.notes.every(([n]) => n >= 53 && n <= 79));
assert.deepEqual(song.left.map(([c, l]) => S.NAMES[(c - 1) % 12] + l), ["C8", "F4", "C4", "F4", "C4", "G4", "C4"]);

// ---- the left hand: the same as songs/make.py for every song in the book (those whose chords it works out)
const py = JSON.parse(execFileSync("python3", ["-c", `
import sys, json, re; sys.path.insert(0, "songs"); import make
t = re.sub(r"^@.*$", "", open("songs/songs.txt").read(), flags=re.M)
print(json.dumps([[s["title"], s["notes"], s["bar"], s["left"]] for s in make.parse(t, "t")]))`], { cwd: root }));
for (const [title, notes, bar, left] of py) assert.deepEqual(S.leftHand(notes, bar), left, title);

// ---- files that are no good: an error in words, never a hang
for (const bad of [[], [1, 2, 3], [...new Uint8Array(file(track([])))], [...new Uint8Array(file(track(tune)))].slice(0, 40)]) {
  try { const m = S.readMidi(Uint8Array.from(bad).buffer); S.makeSong(m, S.parts(m)[0].id, { title: "x" }); assert.ok(bad.length === 40); } catch (e) { assert.ok(e instanceof Error && e.message.length > 5, String(e)); }
}
const huge = [...num(0), 0x90, 60, 90, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x7F, 0x80, 60, 0];          // a note as long as a number can be: once a page that froze
const raw = (b) => file([0x4D, 0x54, 0x72, 0x6B, 0, 0, b.length >> 8, b.length & 255, ...b]);
assert.throws(() => S.readMidi(raw(huge)), /damaged/);
const legal = S.readMidi(file(track(tune), track([[0, 0x91, 48, 90], [0xFFFFFFF, 0x81, 48, 0]])));
assert.ok(S.makeSong(legal, 0, { title: "x" }).left.length);
const crowd = (n) => { const b = new Uint8Array(22 + n * 8 + 4), v = new DataView(b.buffer);     // (note on, note off, n times)
  b.set([0x4D, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, 1, 0, 1, 0, 96, 0x4D, 0x54, 0x72, 0x6B]); v.setUint32(18, n * 8 + 4);
  for (let i = 0; i < n; i++) b.set([0, 0x90, 60 + i % 12, 90, 48, 0x80, 60 + i % 12, 0], 22 + i * 8);
  b.set([0, 0xFF, 0x2F, 0], 22 + n * 8); return b.buffer; };
const t0 = Date.now(), many = S.readMidi(crowd(30000));
S.makeSong(many, S.parts(many)[0].id, { title: "x" });
assert.ok(Date.now() - t0 < 2000, "a crowded file is slow");
assert.throws(() => S.readMidi(crowd(30001)), /too many/);

// ---- an answer that comes late is not taken for the next question's: a Remove button never names another song
{ const input = new EventTarget(), hear = (...b) => { const e = new Event("midimessage"); e.data = [0xF0, 0x7D, 0x48, 0x55, ...b, 0xF7]; input.dispatchEvent(e); };
  let first = true;
  const fm1 = new S.Fm1(input, { send(m) {
    if (m[4] === 1) return void setTimeout(() => hear(0x41, 1, 8, 7, 0));
    const go = () => hear(0x42, m[5], 65 + m[5], 0);
    setTimeout(go, first ? 750 : 5); first = false;            // the first one is asked for twice, and answered twice
  } });
  assert.deepEqual(await fm1.list(), ["A", "B", "C", null, null, null, null, null]); }

let x = 1;
const rnd = (n) => (x = Math.imul(x, 1664525) + 1013904223 >>> 0) % n;
const good = [...new Uint8Array(file(track(tune), track(chords)))];
for (let i = 0; i < 3000; i++) {                               // damaged ones: refused, or a song that keeps the rules
  const b = good.slice();
  for (let k = 1 + rnd(6); k; k--) b[14 + rnd(b.length - 14)] = rnd(256);
  let s;
  try { const m = S.readMidi(Uint8Array.from(b).buffer); s = S.makeSong(m, S.parts(m)[0].id, { title: "x" }); } catch (e) { assert.ok(!(e instanceof TypeError) && !(e instanceof RangeError), e.stack); continue; }
  assert.ok(s.notes.length >= 4 && s.notes.length <= 250 && s.left.length <= 64 && s.bpm >= 40 && s.bpm <= 200 && s.bar >= 2 && s.bar <= 16);
  assert.ok(s.notes.every(([n, l]) => (!n || (n >= 53 && n <= 79)) && l >= 1 && l <= 64) && s.left.every(([c, l]) => c <= 24 && l >= 1 && l <= 64));
  assert.ok(S.pack(s).every((v) => Number.isInteger(v) && v >= 0 && v < 128));
}

// ---- the firmware's side: the script for the simulator
const hex = (m) => "sysex " + m.map((v) => v.toString(16).padStart(2, "0")).join(" ");
const answer = (cmd, ...b) => "wait 40\nexpect_sysex " + [0xF0, 0x7D, 0x48, 0x55, 0x40 + cmd, ...b, 0xF7].map((v) => v.toString(16).padStart(2, "0")).join(" ") + "\nsysex_out";
const send = (place, s) => S.messages(place, s).flatMap((m) => [hex(m), answer(m[4], 0)]);
const ask = (...b) => hex([0xF0, 0x7D, 0x48, 0x55, ...b, 0xF7]);
const name = (t, n = 22) => Array.from({ length: n }, (_, i) => t.charCodeAt(i) || 0);
const longest = { ...song, title: "ABCDEFGHIJKLMNOPQRSTU", by: "x".repeat(41), notes: Array.from({ length: 250 }, (_, i) => [53 + i % 27, 1]), left: Array.from({ length: 64 }, (_, i) => [1 + i % 24, 4]) };
const bent = S.messages(0, song);
bent[1] = bent[1].with(20, bent[1][20] ^ 1);
const badNote = S.messages(0, { ...song, notes: song.notes.with(2, [99, 2]) });
const lines = [
  "# Songs sent from the web page, by the page's own code: made by tools/songs_test.mjs, do not edit.",
  "wait 1500", "expect songs 0", ask(1), answer(1, 1, 8, 0, 0),
  "# a song arrives: the list shows it, it plays through like the others, and it is there after a restart",
  ...send(0, song), "expect songs 1", "expect screen 3", "expect lesson 88", ask(1), answer(1, 1, 8, 1, 0), ask(2, 0), answer(2, 0, ...name("Twinkle e test")),
  "finish 88", "expect stars88 3", "reboot", "wait 1500", "expect songs 1", "expect stars88 3",
  "# the longest song there can be, in the last place; the first is untouched", ...send(7, longest), "expect songs 2", "expect lesson 95", ask(1), answer(1, 1, 8, 1, 1),
  "goto 95", "wait 100", "tap PLAY", "wait 100", "expect notes 250", "turn K2 40", "wait 60", "expect part 16",
  "# another song in a place that is being played: no harm, and its stars start again", "goto 88", "wait 60", "tap PLAY", "wait 300", ...send(0, { ...song, title: "Second" }),
  "expect screen 3", "expect songs 2", "expect stars88 0", ask(2, 0), answer(2, 0, ...name("Second")),
  "# damaged on the way, a note the FM-1 does not have, a place that is not there: refused, and nothing changes",
  ...bent.flatMap((m) => [hex(m), answer(m[4], m[4] === 5 ? 1 : 0)]), ...badNote.flatMap((m) => [hex(m), answer(m[4], m[4] === 5 ? 1 : 0)]),
  ask(5, 9, 0, 0), answer(5, 1), ask(6, 100), answer(6, 1), ask(6, 3), answer(6, 1), ask(3, 0, 0), answer(3, 1), ask(3, 127, 127), answer(3, 1), ask(4, 0, 0, 1), answer(4, 1),
  ask(2, 0), answer(2, 0, ...name("Second")),
  "# the flash refuses: the old song stays", "flash_fail 1", ...S.messages(0, song).flatMap((m) => [hex(m), answer(m[4], m[4] === 5 ? 2 : 0)]), "flash_fail 0", ask(2, 0), answer(2, 0, ...name("Second")),
  "# taken out while its stars are on the screen, or it is open in the list", "goto 88", "wait 60", ask(6, 0), answer(6, 0), "expect songs 1", "expect screen 3", "expect lesson 32",
  "reboot", "wait 1500", "expect songs 1", ask(6, 7), answer(6, 0), "expect songs 0", "tap SEQ", "wait 100", "turn SELECT 80", "wait 100", "expect screen 3", "expect last 1",
  "# the last of the list, then the next: back to the first", ...send(2, song), "tap SEQ", "wait 60", "turn SELECT 80", "wait 60", "expect lesson 90", "expect last 1", "finish 90", "tap PLAY", "wait 200", "expect lesson 32", "expect screen 3",
  "# a left hand of rests only: its parts end by themselves", ...send(3, { ...song, left: song.left.map(([, l]) => [0, l]) }), "goto 91", "wait 60", "midi TRS 90 48 64", "wait 40", "midi TRS 80 48 00",
  "tap OCT+", "tap OCT+", "tap OCT+", "tap OCT+", "wait 60", "expect step 4", "wait 2000", "expect step 5",
];
writeFileSync(join(root, "hue1/tests/usong.txt"), lines.join("\n") + "\n");
console.log("ok   songs-usb.js: the MIDI reader, the chords (as make.py's), 3000 damaged files, usong.txt written");
