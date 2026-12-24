// SPDX-License-Identifier: MPL-2.0
// Your own songs on your FM-1: a MIDI file's tune and chords, sent over USB. Nothing goes to a server. The messages and
// the song's bytes are hue1/usong.h's; the chords are found as songs/make.py does. Runs in the page and in node (tests).
(function (root) {
  const LOW = 53, HIGH = 79, PLACES = 8, MAX_NOTES = 250, MAX_LEFT = 64;
  const NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
  const SOUNDS = ["Keys", "Bell", "Organ", "Bass", "Pluck", "Flute", "Pad", "Piano", "Harpsichord", "Marimba", "Music box", "Strings", "Brass", "Clarinet", "Guitar", "Lead"];

  // ---------------------------------------------------------------- the MIDI file
  function readMidi(buffer) {
    const d = new Uint8Array(buffer), v = new DataView(d.buffer, d.byteOffset, d.length);
    const tag = (p) => String.fromCharCode(...d.subarray(p, p + 4));
    if (d.length < 14 || tag(0) !== "MThd") throw new Error("That is not a MIDI file.");
    const div = v.getUint16(12);
    if (!div || div & 0x8000) throw new Error("This MIDI file counts in film frames, which this page can't read.");
    const notes = [], names = {};
    let bpm = 0, beats = 4, beatUnit = 4, track = 0;
    for (let at = 8 + v.getUint32(4); at + 8 <= d.length; track++) {
      const kind = tag(at), size = v.getUint32(at + 4), end = Math.min(at + 8 + size, d.length);
      let p = at + 8, t = 0, status = 0;
      at += 8 + size;
      if (kind !== "MTrk") { track--; continue; }
      const on = new Map();
      const number = () => {
        for (let n = 0, i = 0; i < 4; i++) { const b = p < end ? d[p++] : 0; n = n * 128 + (b & 127); if (!(b & 128)) return n; }
        throw new Error("This MIDI file is damaged.");
      };
      while (p < end) {
        t += number();
        if (d[p] & 0x80) status = d[p++];
        if (status < 0x80) throw new Error("This MIDI file is damaged.");
        if (status === 0xFF) {
          const meta = d[p++], n = number();
          if (meta === 0x51 && !bpm && n >= 3) bpm = 60e6 / (d[p] << 16 | d[p + 1] << 8 | d[p + 2]);
          if (meta === 0x58 && t === 0 && n >= 2) { beats = d[p] || 4; beatUnit = 1 << Math.min(d[p + 1], 5); }
          if (meta === 0x03) names[track] = String.fromCharCode(...d.subarray(p, Math.min(p + n, end))).replace(/[^ -~]/g, "").trim();
          p += n;
        } else if (status === 0xF0 || status === 0xF7) {
          const n = number();
          p += n;
        } else {
          const two = status >> 4 !== 0xC && status >> 4 !== 0xD, a = d[p] & 127, b = two ? d[p + 1] & 127 : 0, ch = status & 15, key = ch * 128 + a;
          p += two ? 2 : 1;
          if ((status >> 4 === 8 || status >> 4 === 9) && on.has(key)) {
            const s = on.get(key);
            on.delete(key);
            if (t > s) notes.push({ part: track * 16 + ch, n: a, s, l: t - s });
            if (notes.length > 30000) throw new Error("There are too many notes in that file.");
          }
          if (status >> 4 === 9 && b) on.set(key, t);
        }
      }
    }
    const heard = notes.filter((x) => x.part % 16 !== 9);
    if (!heard.length) throw new Error("There are no notes in that file.");
    return { div, bpm: bpm || 120, beats, beatUnit, notes: heard, names };
  }

  /** the file's parts, the likeliest tune first: high, busy, one note at a time */
  function parts(mid) {
    const by = new Map();
    for (const x of mid.notes) { if (!by.has(x.part)) by.set(x.part, []); by.get(x.part).push(x); }
    return [...by].map(([id, p]) => {
      const starts = new Set(p.map((x) => x.s)).size;
      const score = p.reduce((a, x) => a + x.n, 0) / p.length + 25 * starts / p.length + Math.min(p.length, 100) / 10;
      return { id, count: p.length, score, name: mid.names[id >> 4] || `Part ${id % 16 + 1}` };
    }).sort((a, b) => b.score - a.score || a.id - b.id);
  }

  // ---------------------------------------------------------------- the left hand (songs/make.py: the same steps)
  const MAJOR = [6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88];
  const MINOR = [6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17];
  const IN_MAJOR = [[0, 0, .5], [7, 0, .3], [5, 0, .3], [9, 1, 0], [2, 1, 0], [4, 1, -.6]];
  const IN_MINOR = [[0, 1, .5], [7, 0, .3], [5, 1, .2], [10, 0, 0], [8, 0, 0], [3, 0, 0]];
  const sum = (a) => a.reduce((x, y) => x + y, 0);
  function findKey(notes) {
    const use = Array(12).fill(0);
    for (const [n, l] of notes) if (n) use[n % 12] += l;
    const last = notes.filter(([n]) => n).at(-1)[0] % 12, mean = sum(use) / 12;
    let best = null;
    for (let minor = 0; minor < 2; minor++) for (let tonic = 0; tonic < 12; tonic++) {
      const p = minor ? MINOR : MAJOR, m = sum(p) / 12, a = p.map((_, i) => use[(tonic + i) % 12] - mean), b = p.map((x) => x - m);
      const size = Math.sqrt(sum(a.map((x) => x * x)) * sum(b.map((x) => x * x))) || 1;
      const v = sum(a.map((x, i) => x * b[i])) / size + (last === tonic ? .25 : 0);
      if (!best || v > best.v) best = { v, tonic, minor };
    }
    return best;
  }
  /** a chord a bar, or two. more: notes of the other parts as [pitch class, start, length] in units, which know the harmony best */
  function leftHand(notes, bar, more = []) {
    const { tonic, minor } = findKey(notes);
    const chords = (minor ? IN_MINOR : IN_MAJOR).map(([s, m, w]) => [(tonic + s) % 12, m, w]);
    const size = bar <= 6 ? bar : bar >> 1, total = sum(notes.map(([, l]) => l)), N = Math.ceil(total / size);
    const seg = Array.from({ length: N }, () => []);
    let at = 0;
    const put = (n, s, l) => { for (let u = Math.max(0, s), e = Math.min(s + l, total); u < e; u++) seg[Math.floor(u / size)].push([n % 12, 1 + (u % size === 0)]); };
    for (const [n, l] of notes) { if (n) put(n, at, l); at += l; }
    for (const [n, s, l] of more) put(n, s, l);
    let best = null;
    seg.forEach((p, i) => {
      const full = sum(p.map(([, w]) => w)) || 1;
      best = chords.map(([root, m, like], j) => {
        const tones = [root, (root + 4 - m) % 12, (root + 7) % 12];
        let v = 3 * sum(p.map(([n, w]) => tones.includes(n) ? w : -.8 * w)) / full + like;
        if (j === 0 && (i === 0 || i === N - 1)) v += 1.5;
        if (!best) return [v, [j]];
        const step = i * size % bar ? .9 : .3, from = (k) => best[k][0] - (k !== j ? step : 0) + (k === 1 && j === 0 ? .4 : 0);
        let prev = 0;
        for (let k = 1; k < chords.length; k++) if (from(k) > from(prev)) prev = k;
        return [from(prev) + v, [...best[prev][1], j]];
      });
    });
    const way = best.reduce((a, b) => b[0] > a[0] ? b : a)[1], out = [];
    let heard = false;
    way.forEach((j, i) => {
      heard = heard || seg[i].length > 0;
      const code = heard ? 1 + chords[j][0] + 12 * chords[j][1] : 0, length = Math.min(size, total - i * size), before = out.at(-1);
      if (before && before[0] === code && i * size % bar) before[1] += length;
      else out.push([code, length]);
    });
    return out;
  }

  // ---------------------------------------------------------------- a song for the FM-1
  const plain = (s, size) => s.normalize("NFD").replace(/[^ -~]/g, "").trim().slice(0, size);
  function makeSong(mid, part, { title, by = "", sound = "Piano", bars = 24 }) {
    const top = new Map();
    for (const x of mid.notes) if (x.part === part && !(top.has(x.s) && top.get(x.s) >= x.n)) top.set(x.s, x.n);
    const line = [...top].sort((a, b) => a[0] - b[0]);
    const grid = (step) => sum(line.map(([s]) => Math.abs(s / step - Math.round(s / step)))) / line.length;
    const fine = grid(mid.div / 2) > .06, unit = mid.div / (fine ? 4 : 2);              // sixteenths, or eighths are enough
    let bar = Math.round(mid.beats * 4 / mid.beatUnit * (fine ? 4 : 2));
    if (bar < 2 || bar > 16) bar = fine ? 16 : 8;
    const at = new Map(line.map(([s, n]) => [Math.round(s / unit), n]));
    const first = Math.min(...at.keys()), from = first - first % bar;
    const starts = [...at.keys()].sort((a, b) => a - b).filter((s) => s < from + bars * bar).slice(0, 220);
    let best = null;
    for (let shift = -48; shift <= 48; shift++) {
      const got = starts.map((s) => at.get(s) + shift);
      const v = [got.filter((n) => n >= LOW && n <= HIGH).length, -got.filter((n) => [1, 3, 6, 8, 10].includes(n % 12)).length, shift % 12 ? 0 : 1, -Math.abs(shift)];   // (its own key if that is as easy)
      const k = best ? v.findIndex((x, i) => x !== best.v[i]) : 0;
      if (!best || (k >= 0 && v[k] > best.v[k])) best = { v, shift };
    }
    const notes = [];
    const push = (n, l) => { for (; l > 0; l -= 64) notes.push([n, Math.min(l, 64)]); };       // (only a rest is ever longer)
    let now = from;
    starts.forEach((s, i) => {
      if (s > now) push(0, s - now);
      let n = at.get(s) + best.shift;
      while (n < LOW) n += 12;
      while (n > HIGH) n -= 12;
      const length = Math.min((i + 1 < starts.length ? starts[i + 1] : s + 4) - s, 32);
      push(n, length);
      now = s + length;
    });
    while (notes.length > MAX_NOTES || !notes.at(-1)[0]) notes.pop();
    const heard = notes.filter(([n]) => n);
    if (heard.length < 4) throw new Error("That part has fewer than four notes. Pick another.");
    const bpm = Math.max(40, Math.min(200, Math.round(mid.bpm * (fine ? 2 : 1))));
    const more = mid.notes.map((x) => [x.n + best.shift + 120, Math.round(x.s / unit) - from, Math.max(1, Math.round(x.l / unit))]);
    let left = leftHand(notes, bar, more);
    if (left.length > MAX_LEFT) left = left.slice(0, MAX_LEFT);
    const share = (f) => heard.filter(f).length / heard.length, black = share(([n]) => [1, 3, 6, 8, 10].includes(n % 12));
    const fast = share(([, l]) => 30000 / bpm * l < 260), wide = Math.max(...heard.map(([n]) => n)) - Math.min(...heard.map(([n]) => n));
    const points = (fast > .35) + (fast > .75) + (black > 0) + (black > .12) + (wide > 12) + (heard.length > 70);
    return { title: plain(title, 21) || "My song", by: plain(by, 40), bpm, bar, drums: bar % 8 ? 0 : fine ? 2 : 1, level: points <= 1 ? 1 : points <= 3 ? 2 : 3,
      sound: Math.max(0, SOUNDS.indexOf(sound)), notes, left };
  }

  // ---------------------------------------------------------------- the messages
  function pack(song) {
    const b = [song.bpm % 128, song.bpm >> 7, song.bar, song.drums, song.level, song.sound, song.notes.length % 128, song.notes.length >> 7, song.left.length];
    const text = (s, size) => { for (let i = 0; i < size; i++) b.push(i < size - 1 && i < s.length ? s.charCodeAt(i) & 127 : 0); };
    text(song.title, 22);
    text(song.by, 42);
    for (const [n, l] of [...song.notes, ...song.left]) b.push(n, l);
    return b;
  }
  const frame = (...b) => [0xF0, 0x7D, 0x48, 0x55, ...b, 0xF7];
  const PIECE = 120;
  function messages(place, song) {
    const b = pack(song), out = [frame(3, b.length % 128, b.length >> 7)];
    for (let at = 0; at < b.length; at += PIECE) out.push(frame(4, at % 128, at >> 7, ...b.slice(at, at + PIECE)));
    const check = b.reduce((a, x) => (a * 3 + x) & 0x3FFF, 0);
    out.push(frame(5, place, check % 128, check >> 7));
    return out;
  }

  /** the FM-1 behind a pair of MIDI ports: ask(message) gives its answer's bytes. One at a time, asked again if lost */
  class Fm1 {
    constructor(input, output) {
      this.input = input; this.output = output; this.wait = null; this.got = [];
      input.addEventListener("midimessage", this.heard = (e) => {
        for (const x of e.data) {
          if (x === 0xF0) this.got = [];
          this.got.push(x);
          if (x === 0xF7 && this.wait && this.got[1] === 0x7D && this.got[2] === 0x48 && this.got[3] === 0x55 && this.got[4] === 0x40 + this.wait.cmd && (this.wait.cmd !== 2 || this.got[5] === this.wait.place)) {
            const { done } = this.wait;
            this.wait = null;
            done(this.got.slice(5, -1));
          }
          if (this.got.length > 200) this.got = [];
        }
      });
    }
    async ask(message, { ms = 700, tries = 3 } = {}) {
      for (let i = 0; i < tries; i++) {
        const answer = await new Promise((done) => {
          const mine = this.wait = { cmd: message[4], place: message[5], done };
          this.output.send(message);
          setTimeout(() => { if (this.wait === mine) { this.wait = null; done(null); } }, ms);
        });
        if (answer) return answer;
      }
      throw new Error("The FM-1 did not answer. Is it still plugged in and showing HUE-1?");
    }
    close() { this.input.removeEventListener("midimessage", this.heard); }
    /** the eight places: a title, or null when free */
    async list() {
      const [, places, a, b] = await this.ask(frame(1)), out = [];
      for (let i = 0; i < places; i++) {
        if (!((a | b << 7) >> i & 1)) { out.push(null); continue; }
        const t = (await this.ask(frame(2, i))).slice(1), end = t.indexOf(0);
        out.push(String.fromCharCode(...t.slice(0, end < 0 ? t.length : end)));
      }
      return out;
    }
    async send(place, song, step = () => {}) {
      const all = messages(place, song);
      for (let i = 0; i < all.length; i++) {
        const last = i === all.length - 1;                     // (kept in the flash: that takes a moment, and is not sent twice)
        const [why] = await this.ask(all[i], last ? { ms: 4000, tries: 1 } : {});
        if (why) throw new Error(why === 2 ? "The FM-1 could not save the song." : "The FM-1 refused the song.");
        step((i + 1) / all.length);
      }
    }
    async remove(place) {
      const [why] = await this.ask(frame(6, place), { ms: 4000, tries: 1 });
      if (why) throw new Error("The FM-1 could not take it out.");
    }
  }
  /** the FM-1 among the computer's MIDI ports: whoever answers. Port names can be old ones, so they are not trusted */
  async function find(access) {
    const outputs = [...access.outputs.values()];
    for (const input of access.inputs.values()) {
      const output = outputs.find((o) => o.name === input.name);
      if (!output) continue;
      await Promise.all([input.open(), output.open()]);
      const fm1 = new Fm1(input, output);
      try {
        await fm1.ask(frame(1), { ms: 400, tries: 2 });
        return fm1;
      } catch { fm1.close(); }
    }
    return null;
  }

  const api = { readMidi, parts, makeSong, leftHand, findKey, pack, messages, find, Fm1, SOUNDS, NAMES, PLACES };
  if (typeof module !== "undefined" && module.exports) module.exports = api;
  else root.HueSongs = api;
})(typeof window === "undefined" ? globalThis : window);
