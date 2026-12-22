// HUE-1, the Learn tab: eight interactive pictures, one per world. See ../DESIGN.md.
// Order of this file: colours, storage, sound, Hum, the keys, the frame around a scene, the eight scenes, tabs.
(() => {
"use strict";
const $ = (id) => document.getElementById(id);
const COLORS = ["FF4D4D", "FF7A45", "FF9F2E", "FFC233", "FFE14A", "6FE05A", "35D39A", "2ED3D9", "3FA3FF", "5B7CFF", "8E6BFF", "D264FF"];
const NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
const RGB = COLORS.map((h) => [0, 2, 4].map((i) => parseInt(h.slice(i, i + 2), 16)));
const MOON = [244, 242, 255], MUTED = [154, 160, 198], LINE = [43, 48, 82], INK = "#0B0D1A";
const TAU = Math.PI * 2;
const pc = (m) => ((m % 12) + 12) % 12;
const isBlack = (m) => [1, 3, 6, 8, 10].includes(pc(m));
const clamp = (v, a = 0, b = 1) => Math.min(b, Math.max(a, v));
const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * t);
const css = (c, a = 1) => `rgba(${c[0] | 0},${c[1] | 0},${c[2] | 0},${a})`;
const calm = matchMedia("(prefers-reduced-motion: reduce)");
/** the colour of a pitch between two notes, for a pitch that slides */
const colorOf = (p) => mix(RGB[pc(Math.floor(p))], RGB[pc(Math.floor(p) + 1)], p - Math.floor(p));

const WORLDS = ["Sound", "Beat", "Notes", "Songs", "Chords", "Jam", "Synth", "Track"];
const LESSONS = [
  ["Wiggle", "High and low", "Loud and soft", "Sound shapes"], ["The pulse", "Kick and snare", "The grid", "Your first beat"],
  ["Find C", "C D E", "F G A B", "Note hunt"], ["Long and short", "Mary's lamb", "Ode to Joy", "Twinkle"],
  ["Skip a key", "Bright or sad", "Four chords", "Chords in time"], ["Five safe notes", "Copy me", "Leave space", "Solo"],
  ["Bend the wave", "The ratio", "Shape in time", "Match the sound"], ["Lay the beat", "Add bass", "Add chords", "Add melody"]];
window.HUE = { WORLDS, LESSONS };                     // device.js lists the same lessons
const ICONS = [
  "M2 12c3-10 5-10 8 0s5 10 8 0 3-6 4-6", "M12 3a9 9 0 1 0 .01 0M12 7v5l4 2", "M5 4v16M12 4v16M19 4v16M8.500 4v8M15.500 4v8",
  "M5 3v7M12 8v8M19 13v7", "M12 4L4 18h16z", "M4 16v.01M8 9v.01M12 14v.01M16 6v.01M20 11v.01",
  "M8 4a5 5 0 1 0 .01 0M17 13a4 4 0 1 0 .01 0", "M4 6h16M4 12h16M4 18h16"];
const STAR = "M12 2.4l2.9 6 6.6.9-4.8 4.600 1.200 6.600L12 17.300l-5.900 3.200 1.200-6.600L2.500 9.300l6.600-.900z";
const SHAPES = { kick: '<circle cx="12" cy="12" r="10"/>', snare: '<rect x="3" y="3" width="18" height="18" rx="4"/>', hat: '<path d="M12 2.500L22 20.500H2z"/>' };
const shape = (k) => `<svg class="glyph" viewBox="0 0 24 24" aria-hidden="true">${SHAPES[k]}</svg>`;
const PLAY = '<svg class="glyph" viewBox="0 0 24 24" aria-hidden="true"><path d="M7 3.500v17l14-8.500z"/></svg>';
const STOP = '<svg class="glyph" viewBox="0 0 24 24" aria-hidden="true"><rect x="5" y="5" width="14" height="14" rx="2"/></svg>';

// ------------------------------------------------------------------ what is kept between visits
const SAVE = "hue1-learn";
const saved = (() => {
  let s = null;
  try { s = JSON.parse(localStorage.getItem(SAVE)); } catch { /* private window, or not ours */ }
  return { won: WORLDS.map((_, i) => !!(s && s.won && s.won[i])), world: clamp((s && s.world) | 0, 0, 7) };
})();
const keep = () => { try { localStorage.setItem(SAVE, JSON.stringify(saved)); } catch { /* this visit only */ } };

// ------------------------------------------------------------------ sound
let ac = null, master, bus, meter, meterData, noise;
/** the audio context; made by the first click or key press, never before */
function audio() {
  if (!ac) {
    const AC = window.AudioContext || window.webkitAudioContext;
    if (!AC) return null;
    ac = new AC({ latencyHint: "interactive" });
    master = ac.createGain();
    master.gain.value = 0.8;
    const limiter = ac.createDynamicsCompressor();
    limiter.threshold.value = -9; limiter.knee.value = 6; limiter.ratio.value = 20;
    limiter.attack.value = 0.002; limiter.release.value = 0.14;
    meter = ac.createAnalyser();
    meter.fftSize = 512;
    meterData = new Float32Array(512);
    master.connect(limiter).connect(meter).connect(ac.destination);
    noise = ac.createBuffer(1, ac.sampleRate, ac.sampleRate);
    const d = noise.getChannelData(0);
    for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
    bus = ac.createGain();
    bus.connect(master);
  }
  if (ac.state !== "running") ac.resume();
  return ac;
}
/** fade out everything that sounds or is scheduled, and start on a clean bus */
function hush() {
  if (!ac) return;
  const old = bus;
  old.gain.setTargetAtTime(0, ac.currentTime, 0.015);
  setTimeout(() => old.disconnect(), 160);
  bus = ac.createGain();
  bus.connect(master);
}
const hz = (m) => 440 * 2 ** ((m - 69) / 12);
const TONE = { amount: 1.1, ratio: 2, attack: 0.008, decay: 1.2, sustain: 0.25 };
/** one FM note: a sine whose phase is shaken by another sine. The same sum that the Synth scene draws. */
function voice(midi, opt = {}) {
  const c = audio();
  if (!c) return { stop() {} };
  const { amount, ratio, attack, decay, sustain, vol = 0.24, at = c.currentTime, hold } = { ...TONE, ...opt };
  const f = hz(midi), car = c.createOscillator(), mod = c.createOscillator();
  const depth = c.createGain(), env = c.createGain(), rel = c.createGain();
  car.frequency.value = f;
  mod.frequency.value = f * ratio;
  const dev = amount * f * ratio;
  depth.gain.setValueAtTime(dev, at);
  depth.gain.setTargetAtTime(dev * (0.25 + 0.75 * sustain), at + attack, decay / 2);
  env.gain.setValueAtTime(0, at);
  env.gain.linearRampToValueAtTime(vol, at + attack);
  env.gain.setTargetAtTime(vol * sustain, at + attack, decay / 3);
  mod.connect(depth).connect(car.frequency);
  car.connect(env).connect(rel).connect(bus);
  car.start(at); mod.start(at);
  let done = false;
  const stop = (t = c.currentTime) => {               // its own gain, so a release never jumps
    if (done) return;
    done = true;
    rel.gain.setValueAtTime(1, t);
    rel.gain.setTargetAtTime(0, t, 0.05);
    car.stop(t + 0.5); mod.stop(t + 0.5);
  };
  if (hold) stop(at + hold);
  else if (!sustain) { car.stop(at + attack + decay * 2.6); mod.stop(at + attack + decay * 2.6); }
  car.onended = () => rel.disconnect();
  return { stop: () => { if (sustain || !hold) stop(); } };
}
function drum(kind, at, vol = 1) {
  const c = audio();
  if (!c) return;
  const t = at ?? c.currentTime, g = c.createGain();
  g.connect(bus);
  const fall = (peak, len) => { g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(peak * vol, t + 0.002); g.gain.setTargetAtTime(0, t + 0.004, len / 4); };
  if (kind === "kick") {
    const o = c.createOscillator();
    o.frequency.setValueAtTime(170, t);
    o.frequency.exponentialRampToValueAtTime(48, t + 0.11);
    fall(0.85, 0.36);
    o.connect(g); o.start(t); o.stop(t + 0.6);
    return;
  }
  const n = c.createBufferSource(), f = c.createBiquadFilter();
  n.buffer = noise;
  f.type = kind === "hat" ? "highpass" : "bandpass";
  f.frequency.value = kind === "hat" ? 7800 : 1900;
  f.Q.value = 0.6;
  fall(kind === "hat" ? 0.2 : 0.6, kind === "hat" ? 0.07 : 0.2);
  n.connect(f).connect(g); n.start(t, Math.random() * 0.4); n.stop(t + 0.5);
  if (kind === "snare") {
    const o = c.createOscillator(), og = c.createGain();
    o.type = "triangle"; o.frequency.value = 190; og.gain.value = 0.5;
    o.connect(og).connect(g); o.start(t); o.stop(t + 0.3);
  }
}
/** a steady clock on the audio time. onStep(step, time, length); where() is the step now sounding, with its fraction */
const clocks = new Set();
function makeClock(bpm, perBeat, onStep) {
  let timer = 0, next = 0, step = 0, past = [];
  const tick = () => {
    if (next < ac.currentTime - 0.2) next = ac.currentTime + 0.05;       // the page was asleep
    while (next < ac.currentTime + 0.12) {
      const len = 60 / bpm() / perBeat;
      onStep(step, next, len);
      past.push({ step, t: next, len });
      if (past.length > 12) past.shift();
      next += len; step++;
    }
  };
  const clock = {
    get on() { return !!timer; },
    start() { if (timer || !audio()) return; step = 0; past = []; next = ac.currentTime + 0.07; timer = setInterval(tick, 25); tick(); },
    stop() { clearInterval(timer); timer = 0; past = []; },
    where() {
      for (let i = past.length - 1; i >= 0; i--) if (past[i].t <= ac.currentTime) return past[i].step + clamp((ac.currentTime - past[i].t) / past[i].len, 0, 0.999);
      return -1;
    } };
  clocks.add(clock);
  return clock;
}
/** 0 .. 1, how loud it is right now: opens Hum's mouth */
function loudness() {
  if (!ac || ac.state !== "running") return 0;
  meter.getFloatTimeDomainData(meterData);
  let s = 0;
  for (const v of meterData) s += v * v;
  return clamp(Math.sqrt(s / meterData.length) * 5);
}

// ------------------------------------------------------------------ Hum
const hum = (() => {
  $("hum").innerHTML = `<svg viewBox="0 0 120 120" aria-hidden="true">
    <defs><radialGradient id="humlight" cx=".34" cy=".24" r=".85"><stop offset="0" stop-color="#fff" stop-opacity=".62"/><stop offset=".42" stop-color="#fff" stop-opacity="0"/><stop offset="1" stop-color="#0B0D1A" stop-opacity=".42"/></radialGradient></defs>
    <ellipse cx="60" cy="113" rx="32" ry="4.500" fill="#0B0D1A" opacity=".5"/>
    <g id="h-all"><path id="h-curl" fill="none" stroke-width="7" stroke-linecap="round"/>
    <path id="h-foot" d="M44 106q-9 7-14 3M76 106q9 7 14 3" fill="none" stroke-width="8" stroke-linecap="round"/>
    <path id="h-body"/><path id="h-shade" fill="url(#humlight)"/>
    <g id="h-face"><g id="h-eyes"><circle cx="45" cy="58" r="9.500" fill="#fff"/><circle cx="75" cy="58" r="9.500" fill="#fff"/><g id="h-pupils" fill="#0B0D1A"><circle cx="45" cy="58" r="5.500"/><circle cx="75" cy="58" r="5.500"/></g></g>
    <path id="h-happy" d="M36 60q9-12 18 0M66 60q9-12 18 0" fill="none" stroke="#0B0D1A" stroke-width="4.500" stroke-linecap="round"/>
    <path id="h-smile" d="M51 76q9 8 18 0" fill="none" stroke="#0B0D1A" stroke-width="4" stroke-linecap="round"/>
    <g id="h-mouth"><ellipse cx="60" cy="79" rx="10" ry="10" fill="#0B0D1A"/><ellipse cx="60" cy="84" rx="6" ry="4" fill="#fff" opacity=".35"/></g></g></g></svg>`;
  const el = (n) => $("h-" + n), all = el("all"), body = el("body"), shade = el("shade"), curl = el("curl"), foot = el("foot");
  let color = MOON, want = mix(MOON, MUTED, 0.45), open = 0, look = [0, 0], aim = [0, 0], blink = 2, glad = 0, hop = 0;
  addEventListener("pointermove", (e) => {
    const r = $("hum").getBoundingClientRect(), dx = e.clientX - r.left - r.width / 2, dy = e.clientY - r.top - r.height / 2, d = Math.hypot(dx, dy) || 1;
    aim = [dx / d * 4, dy / d * 4];
  }, { passive: true });
  return {
    sing(pitch, delay = 0) { if (delay > 0.02) setTimeout(() => { want = colorOf(pitch); }, delay * 1000); else want = colorOf(pitch); },
    cheer() { glad = 2.6; hop = 1; },
    nod() { hop = Math.max(hop, 0.45); },
    draw(t, dt) {
      const still = calm.matches, loud = loudness();
      open += (loud - open) * Math.min(1, dt * 22);
      color = mix(color, want, Math.min(1, dt * 12));
      look = look.map((v, i) => v + (aim[i] - v) * Math.min(1, dt * 10));
      glad = Math.max(0, glad - dt); hop = Math.max(0, hop - dt * 0.8);
      blink -= dt; if (blink < -0.13) blink = 2 + Math.random() * 3;
      const pts = [], n = 10, wob = still ? 0 : 1;
      for (let i = 0; i < n; i++) {
        const a = i / n * TAU, r = 41 + wob * (Math.sin(a * 3 + t * 2) * 1.300 + Math.sin(a * 2 - t * 1.400) * 1.100) + open * 3 * Math.cos(a * 2 + t * 24 * wob);
        pts.push([60 + Math.cos(a) * r * (1.02 - open * 0.03), 68 + Math.sin(a) * r * (0.97 + open * 0.05)]);
      }
      let d = `M${pts[0].map((v) => v.toFixed(1))}`;
      for (let i = 0; i < n; i++) {
        const [p0, p1, p2, p3] = [-1, 0, 1, 2].map((k) => pts[(i + k + n) % n]);
        d += `C${[p1[0] + (p2[0] - p0[0]) / 6, p1[1] + (p2[1] - p0[1]) / 6, p2[0] - (p3[0] - p1[0]) / 6, p2[1] - (p3[1] - p1[1]) / 6, p2[0], p2[1]].map((v) => v.toFixed(1))}`;
      }
      body.setAttribute("d", d); shade.setAttribute("d", d);
      const c = css(color), sway = wob * Math.sin(t * 2.300) * 3 + open * 6;
      body.setAttribute("fill", c); curl.setAttribute("stroke", c); foot.setAttribute("stroke", css(mix(color, [11, 13, 26], 0.3)));
      curl.setAttribute("d", `M60 30C58 18 ${62 + sway} 8 ${72 + sway} 10S${84 + sway} 24 ${75 + sway} 23`);
      const up = still ? 0 : Math.abs(Math.sin(hop * Math.PI * 2.5)) * hop * 34;
      all.setAttribute("transform", `translate(0 ${(-up).toFixed(1)})`);
      el("pupils").setAttribute("transform", `translate(${look[0].toFixed(1)} ${look[1].toFixed(1)})`);
      const shut = blink < 0 && !still;
      el("eyes").setAttribute("transform", shut ? "translate(0 52.200) scale(1 .1)" : "");
      el("eyes").style.display = glad ? "none" : ""; el("happy").style.display = glad ? "" : "none";
      const sings = open > 0.05;
      el("mouth").style.display = sings ? "" : "none"; el("smile").style.display = sings ? "none" : "";
      el("mouth").setAttribute("transform", `translate(60 79) scale(${(0.55 + open * 0.5).toFixed(2)} ${(0.2 + open * 1.05).toFixed(2)}) translate(-60 -79)`);
    } };
})();

// ------------------------------------------------------------------ the frame around a scene
const canvas = $("canvas"), g = canvas.getContext("2d"), layer = $("layer"), tools = $("tools"), keysBox = $("keys");
let W = 0, H = 0, world = -1, scene = null, piano = null, won = false, hintAt = 0, sparks = [], later = new Set(), painters = [];
const held = new Map();                               // who holds it (a pointer, a computer key) -> { m, v }

function make(tag, props = {}, parent) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(props)) {
    if (k === "html") e.innerHTML = v; else if (k === "text") e.textContent = v; else if (k.startsWith("on")) e.addEventListener(k.slice(2), v); else e.setAttribute(k, v);
  }
  if (e.tagName === "BUTTON") e.type = "button";
  if (parent) parent.append(e);
  return e;
}
const press = (el, on) => el.setAttribute("aria-pressed", on ? "true" : "false");
/** a timer that dies with the scene */
function after(s, fn) { const id = setTimeout(() => { later.delete(id); fn(); }, s * 1000); later.add(id); return id; }
function hint(text) { if ($("hint").textContent !== text) { $("hint").textContent = text; hum.nod(); } }
function goal(text) { $("goal-text").textContent = text; }
/** n of total; up to 12 separate pips, or one bar */
function progress(n, total) {
  const pips = $("pips"), count = total <= 12 ? total : 1;
  while (pips.children.length < count) pips.append(document.createElement("i"));
  while (pips.children.length > count) pips.lastChild.remove();
  [...pips.children].forEach((p, i) => p.style.setProperty("--fill", count === 1 ? `${n / total * 100}%` : i < n ? "100%" : "0%"));
}
function burst(x, y, color, n = 14, speed = 220) {
  if (calm.matches) return;
  for (let i = 0; i < n; i++) {
    const a = Math.random() * TAU, v = speed * (0.35 + Math.random());
    sparks.push({ x, y, vx: Math.cos(a) * v, vy: Math.sin(a) * v - speed * 0.5, r: 3 + Math.random() * 6, c: color || RGB[i % 12], life: 1 });
  }
}
function win() {
  if (won) return;
  won = true;
  const first = !saved.won[world];
  saved.won[world] = true; keep();
  $("goal").classList.add("won");
  goal(first ? "You did it. The star is yours." : "Done again. You still have it.");
  progress(1, 1);
  hint("Keep playing here, or try it on the FM-1.");
  hum.cheer();
  if (audio()) [60, 64, 67, 72, 76, 79].forEach((m, i) => {
    voice(m, { at: ac.currentTime + 0.12 + i * 0.085, amount: 2.2, ratio: 3.5, attack: 0.003, decay: 1.6, sustain: 0, vol: 0.15 });
    hum.sing(m, 0.12 + i * 0.085);
  });
  burst(W / 2, H * 0.55, null, 110, 520);
  const star = $("bigstar"), node = $("map").children[world].firstChild;
  const land = () => { star.toggleAttribute("hidden", true); node.classList.add("won"); paintMap(); };
  if (calm.matches || !star.animate) { land(); return; }
  star.toggleAttribute("hidden", false);              // an SVG has no .hidden
  const from = $("picture").getBoundingClientRect(), to = node.querySelector(".got").getBoundingClientRect();
  const at = (x, y, s, r) => `translate(${x - 75}px, ${y - 75}px) scale(${s}) rotate(${r}deg)`;
  const cx = from.left + from.width / 2, cy = clamp(from.top + from.height * 0.45, 120, innerHeight - 120);
  star.animate([
    { transform: at(cx, cy, 0, -140), easing: "cubic-bezier(.2,1.6,.4,1)" }, { transform: at(cx, cy, 1.25, 0), offset: 0.34 },
    { transform: at(cx, cy, 1.1, 8), offset: 0.62, easing: "cubic-bezier(.6,0,.8,.4)" },
    { transform: at(to.left + to.width / 2, to.top + to.height / 2, 0.14, 72) }], { duration: 1700, fill: "both" }).onfinish = land;
}
function paintMap() {
  [...$("map").children].forEach((li, i) => {
    const b = li.firstChild;
    b.classList.toggle("won", saved.won[i]);
    b.setAttribute("aria-label", `${WORLDS[i]}, world ${i + 1} of 8${saved.won[i] ? ", star earned" : ""}`);
    if (i === world) b.setAttribute("aria-current", "step"); else b.removeAttribute("aria-current");
  });
}

/** notes, from the drawn keys, the computer keyboard or a picture: one path for all of them */
function noteOn(id, m) {
  noteOff(id);
  if (!scene || !audio()) return;
  const v = scene.play ? scene.play(m) : voice(m);
  held.set(id, { m, v });
  if (piano && !scene.ownLights) piano.light(m, true);
  hum.sing(m);
}
function noteOff(id) {
  const h = held.get(id);
  if (!h) return;
  held.delete(id);
  if (h.v) h.v.stop();
  if (![...held.values()].some((o) => o.m === h.m)) { if (piano && !(scene && scene.ownLights)) piano.light(h.m, false); if (scene && scene.release) scene.release(h.m); }
}
const letGo = () => { for (const id of [...held.keys()]) noteOff(id); };

/** the keys: FM-1's two rows of pills. split: in two lines when narrow, so each key stays finger-wide */
function makePiano(from, to, { split = false, groups = false } = {}) {
  const el = make("div", { class: "piano", role: "group", "aria-label": "Keys" }, keysBox), keys = new Map(), whites = [];
  for (let m = from; m <= to; m++) if (!isBlack(m)) whites.push(m);
  const bands = [];
  if (groups) for (let c = 48; c <= to; c += 12) for (const [a, b, cls] of [[c + 1, c + 3, "duo"], [c + 6, c + 10, ""]])
    if (a >= from && b <= to) bands.push({ a, b, el: make("div", { class: "grp " + cls }, el) });
  for (let m = from; m <= to; m++) {
    const k = make("button", { class: "k " + (isBlack(m) ? "b" : "w"), "aria-label": `${NAMES[pc(m)].replace("#", " sharp")}${Math.floor(m / 12) - 1}`, html: `<i>${NAMES[pc(m)]}</i>` }, el);
    k.style.setProperty("--c", "#" + COLORS[pc(m)]);
    k.dataset.m = m;
    k.addEventListener("keydown", (e) => { if ((e.key === " " || e.key === "Enter") && !e.metaKey && !e.ctrlKey) { e.preventDefault(); if (!e.repeat) noteOn("f" + m, m); } });
    k.addEventListener("keyup", (e) => { if (e.key === " " || e.key === "Enter") noteOff("f" + m); });
    k.addEventListener("blur", () => noteOff("f" + m));
    k.addEventListener("click", (e) => { if (e.detail === 0 && !held.has("f" + m)) { noteOn("s" + m, m); after(0.4, () => noteOff("s" + m)); } });   // a screen reader's press
    keys.set(m, k);
  }
  // one finger may slide from key to key
  const under = (e) => { const k = document.elementFromPoint(e.clientX, e.clientY); return k && k.closest && el.contains(k) && k.closest(".k"); };
  el.addEventListener("pointerdown", (e) => {
    const k = under(e);
    if (!k || e.button) return;
    if (e.target.hasPointerCapture && e.target.hasPointerCapture(e.pointerId)) e.target.releasePointerCapture(e.pointerId);
    noteOn("p" + e.pointerId, +k.dataset.m);
  });
  el.addEventListener("pointermove", (e) => {
    const h = held.get("p" + e.pointerId), k = h && under(e);
    if (k && +k.dataset.m !== h.m) noteOn("p" + e.pointerId, +k.dataset.m);
  });
  el.addEventListener("contextmenu", (e) => e.preventDefault());
  let spot = null, shape = null;
  const place = (e, x, y, w, h) => { e.style.left = x + "%"; e.style.width = w + "%"; e.style.top = y + "px"; e.style.height = h + "px"; };
  return {
    el, keys,
    fit() {
      const two = split && el.clientWidth < 700, per = two ? 8 : whites.length, u = 100 / per;
      el.classList.toggle("two", two);
      spot = (m) => {                            // the middle of a key, in white keys, and its line
        const i = whites.indexOf(isBlack(m) ? m - 1 : m), row = two ? Math.floor(i / per) : 0;
        return [isBlack(m) ? Math.min(i - row * per + 1, per - 0.45) : i - row * per + 0.5, row];
      };
      for (const [m, k] of keys) {
        const [c, row] = spot(m), wide = isBlack(m) ? 0.8 : 0.9;
        place(k, (c - wide / 2) * u, row * 156 + (isBlack(m) ? 7 : 68), wide * u, isBlack(m) ? 52 : 70);
      }
      for (const b of bands) {
        const [x1, row] = spot(b.a), [x2, row2] = spot(b.b);
        b.el.hidden = row !== row2 || x2 <= x1;
        place(b.el, (x1 - 0.48) * u, row * 156 + 1, (x2 - x1 + 0.96) * u, 64);
      }
    },
    /** an outline from one key to another: a chord's shape, which slides */
    outline(a, b) {
      if (!spot) return;
      if (!shape) { shape = make("div", { class: "shape" }); el.prepend(shape); }
      const u = 100 / whites.length;
      place(shape, (spot(a)[0] - 0.5) * u, 1, (spot(b)[0] - spot(a)[0] + 1) * u, 144);
    },
    light(m, on) { const k = keys.get(m); if (k) k.classList.toggle("on", on); },
    mark(m, cls, on) { const k = keys.get(m); if (k) k.classList.toggle(cls, on); },
    /** the middle and width of a key, in the picture's pixels */
    lane(m) { const a = keys.get(m).getBoundingClientRect(), b = canvas.getBoundingClientRect(); return [a.left + a.width / 2 - b.left, a.width]; } };
}
function glow(x, y, r, c, a) {
  const s = g.createRadialGradient(x, y, 0, x, y, r);
  s.addColorStop(0, css(c, a)); s.addColorStop(1, css(c, 0));
  g.fillStyle = s;
  g.fillRect(x - r, y - r, r * 2, r * 2);
}
/** the big soft light behind a picture: an ellipse as tall as the picture, so it never shows an edge */
function wash(x, rx, c, a) { g.save(); g.translate(x, H / 2); g.scale(rx / (H / 2), 1); glow(0, 0, H / 2, c, a); g.restore(); }
function pill(x, y, w, h, r = Math.min(w, h) / 2) { g.beginPath(); g.roundRect(x, y, w, h, Math.min(r, w / 2, h / 2)); }
function disc(x, y, r) { g.beginPath(); g.arc(x, y, r, 0, TAU); }
function word(s, x, y, size = 15, color = css(MUTED), align = "center") {
  g.font = `800 ${size}px "M PLUS Rounded 1c", sans-serif`;
  g.textAlign = align; g.textBaseline = "middle"; g.fillStyle = color;
  g.fillText(s, x, y);
}
function playButton(clock, label, parent = tools, onStart) {
  const b = make("button", { class: "btn main" }, parent);
  b.paint = () => { b.innerHTML = (clock.on ? STOP : PLAY) + (clock.on ? "Stop" : label); };
  b.addEventListener("click", () => { if (clock.on) { clock.stop(); hush(); } else { clock.start(); if (onStart) onStart(); } b.paint(); });
  b.paint(); painters.push(b.paint);
  return b;
}

function open(i, focus) {
  close();
  world = saved.world = i; keep();
  const def = SCENES[i];
  won = false; hintAt = 0; sparks = [];
  $("scene").className = "scene s" + i;
  $("title").textContent = WORLDS[i]; $("say").textContent = def.say;
  $("goal").classList.remove("won"); $("goal-start").hidden = true;
  goal(def.goal); progress(0, 1);
  canvas.removeAttribute("tabindex"); canvas.removeAttribute("aria-label"); canvas.setAttribute("aria-hidden", "true");
  $("hint").textContent = def.hints[0];
  $("lessons").replaceChildren(...LESSONS[i].map((n, k) => make("button", { class: "btn", text: n, onclick: () => { if (window.openLesson) window.openLesson(i * 4 + k); } })));
  $("prev").textContent = i ? "Back: " + WORLDS[i - 1] : ""; $("prev").style.visibility = i ? "" : "hidden";
  $("next").textContent = i < 7 ? "Next: " + WORLDS[i + 1] : "Go to the FM-1";
  scene = def.build();
  paintMap(); fit();
  if (focus) { $("title").focus({ preventScroll: true }); $("scene").scrollIntoView({ block: "nearest" }); if (scrollY > 90) scrollTo(0, 0); }
}
function close() {
  letGo();
  for (const c of clocks) c.stop();
  clocks.clear();
  for (const id of later) clearTimeout(id);
  later.clear();
  if (scene && scene.leave) scene.leave();
  hush();
  scene = piano = null; painters = [];
  layer.replaceChildren(); tools.replaceChildren(); keysBox.replaceChildren();
}
function fit() {
  if (!scene) return;
  const r = $("picture").getBoundingClientRect(), dpr = Math.min(2, devicePixelRatio || 1);
  W = r.width; H = r.height;
  if (!W) return;
  canvas.width = Math.round(W * dpr); canvas.height = Math.round(H * dpr);
  g.setTransform(dpr, 0, 0, dpr, 0, 0);
  if (piano) piano.fit();
  if (scene.fit) scene.fit();
}
let last = 0;
function frame(ms) {
  requestAnimationFrame(frame);
  const t = ms / 1000, dt = Math.min(0.15, t - last);
  last = t;
  if (document.body.dataset.tab !== "learn" || !scene || !W) return;
  g.clearRect(0, 0, W, H);
  scene.draw(t, dt);
  sparks = sparks.filter((s) => (s.life -= dt * 0.85) > 0);
  for (const s of sparks) {
    s.vy += 620 * dt; s.x += s.vx * dt; s.y += s.vy * dt;
    g.fillStyle = css(s.c, Math.min(1, s.life * 2)); disc(s.x, s.y, s.r); g.fill();
  }
  hum.draw(t, dt);
}

// ------------------------------------------------------------------ the scenes
const rootKey = (p) => (p < 5 ? 60 : 48) + p;                                                   // F3 .. E4: every chord fits F3 .. B4
const chordNotes = (root, sad) => [0, sad ? 3 : 4, 7].map((d) => rootKey(root) + d);            // never folded: one shape that slides
const FOUR = [[0, false], [7, false], [9, true], [5, false]];                                  // C G Am F
const chordName = ([r, sad]) => NAMES[r] + (sad ? "m" : "");
function strum(root, sad, opt = {}) {
  const vs = chordNotes(root, sad).map((m) => voice(m, { amount: 0.7, ratio: 1, attack: 0.02, decay: 2, sustain: 0.4, vol: 0.12, ...opt }));
  vs.push(voice(36 + root, { amount: 0.5, ratio: 1, attack: 0.02, decay: 2, sustain: 0.4, ...opt, vol: (opt.vol || 0.12) * 1.3 }));
  return { stop() { vs.forEach((v) => v.stop()); } };
}

/** the loop you build in Track, kept between visits */
const SONG = "hue1-song", TUNE = [69, 67, 64, 62, 60];                                         // the melody's rows, high to low
const song = { on: { Melody: false, Chords: false, Bass: false, Beat: false }, beat: ["kick", "hat", "snare", "hat", "kick", "hat", "snare", "hat"], bass: [1, 0, 0, 1, 1, 0, 1, 0].map(Boolean), chords: [0, 1, 2, 3], melody: Array.from({ length: 8 }, () => new Set()) };

try {
  const s = JSON.parse(localStorage.getItem(SONG)), eight = (a) => Array.isArray(a) && a.length === 8;
  if (s && s.on) for (const n in song.on) song.on[n] = s.on[n] === true;
  if (s && eight(s.beat) && s.beat.every((v) => ["", "kick", "snare", "hat"].includes(v))) song.beat = s.beat;
  if (s && eight(s.bass)) song.bass = s.bass.map(Boolean);
  if (s && Array.isArray(s.chords) && s.chords.length === 4 && s.chords.every((v) => Number.isInteger(v) && v >= 0 && v < 6)) song.chords = s.chords;
  if (s && eight(s.melody) && s.melody.every(Array.isArray)) song.melody = s.melody.map((a) => new Set(a.filter((m) => TUNE.includes(m))));
} catch { /* nothing kept, or not ours */ }
const keepSong = () => { try { localStorage.setItem(SONG, JSON.stringify({ ...song, melody: song.melody.map((s) => [...s]) })); } catch { /* this visit only */ } };

const SCENES = [
// ---- 0 Sound: a wave you drag, in a field of air
{ say: "Sound is air shaking. A synth is a machine that draws the shake.",
  goal: "Cover the dotted wave with yours. Twice.",
  hints: ["Press anywhere in the dark, and drag.", "Left is low, right is high.", "Up is loud, down is soft.", "The dots are air. Watch them bunch up.", "Same note, new outline: a new instrument."],
  build() {
    // each instrument is a recipe of whole-number wiggles: heard by the oscillator, and summed for the drawing
    const KINDS = { Flute: [1, 0.18, 0.04], Clarinet: [1, 0, 0.42, 0, 0.26, 0, 0.12], Violin: [1, 0.5, 0.34, 0.25, 0.2, 0.16, 0.13, 0.11], Organ: [1, 0.75, 0, 0.55, 0, 0, 0, 0.35] };
    const LO = 48, HI = 72, targets = [{ p: 67, a: 0.38 }, { p: 52, a: 0.85 }];
    let kind = "Flute", pitch = 58, amp = 0.6, shown = 0, down = false, osc = null, vol = null, at = 0, good = 0, idle = 0, told = 0;
    const peak = {};
    const sum = (k, x) => { let y = 0; KINDS[k].forEach((v, n) => { y += v * Math.sin((n + 1) * x); }); return y; };
    for (const k in KINDS) { let m = 0; for (let i = 0; i < 200; i++) m = Math.max(m, Math.abs(sum(k, i / 200 * TAU))); peak[k] = m; }
    const y = (k, x) => sum(k, x) / peak[k];
    const waves = (p) => (W < 700 ? 2 : 3.5) * 2 ** ((p - LO) / 12);
    function sound() {
      if (!audio()) return;
      if (!osc) {
        osc = ac.createOscillator(); vol = ac.createGain(); vol.gain.value = 0;
        osc.connect(vol).connect(bus); osc.start();
      }
      const h = KINDS[kind], im = new Float32Array(h.length + 1);
      h.forEach((v, i) => { im[i + 1] = v; });
      osc.setPeriodicWave(ac.createPeriodicWave(new Float32Array(im.length), im));
      tune();
    }
    function tune() {
      if (osc) { osc.frequency.setTargetAtTime(hz(pitch), ac.currentTime, 0.012); vol.gain.setTargetAtTime(down ? 0.03 + amp * amp * 0.45 : 0, ac.currentTime, down ? 0.02 : 0.07); }
      if (down) hum.sing(pitch);
    }
    const begin = () => { down = true; sound(); }, end = () => { down = false; tune(); };
    /** sound for a moment: for the arrow keys and the four outlines */
    const touch = (s) => { begin(); clearTimeout(idle); idle = after(s, end); };
    const point = (e) => {
      const r = canvas.getBoundingClientRect();
      pitch = LO + (HI - LO) * clamp((e.clientX - r.left - 16) / (r.width - 32));
      amp = clamp((r.bottom - 24 - e.clientY + 0) / (r.height - 48), 0.04, 1);
      tune();
    };
    canvas.removeAttribute("aria-hidden");
    canvas.tabIndex = 0;
    canvas.setAttribute("role", "application");
    canvas.setAttribute("aria-label", "The wave. Left and right arrows change how high, up and down how loud");
    let finger = null;
    const on = { pointerdown(e) { if (e.button || finger !== null) return; finger = e.pointerId; clearTimeout(idle); canvas.setPointerCapture(finger); begin(); point(e); },
      pointermove(e) { if (e.pointerId === finger) point(e); },
      pointerup(e) { if (e.pointerId === finger) { finger = null; end(); if (!won && !at) hint("Now make it match the dotted wave."); } },
      pointercancel(e) { if (e.pointerId === finger) { finger = null; end(); } },
      keydown(e) {
        const d = { ArrowLeft: [-0.5, 0], ArrowRight: [0.5, 0], ArrowUp: [0, 0.04], ArrowDown: [0, -0.04] }[e.key];
        if (!d) return;
        e.preventDefault();
        pitch = clamp(pitch + d[0], LO, HI); amp = clamp(amp + d[1], 0.04, 1);
        touch(0.9);
      } };
    for (const k in on) canvas.addEventListener(k, on[k]);
    const chips = Object.keys(KINDS).map((k) => {
      let d = "";
      for (let i = 0; i <= 60; i++) d += `${i ? "L" : "M"}${(1 + i * 0.73).toFixed(1)} ${(12 - y(k, i / 60 * TAU * 2) * 9).toFixed(1)}`;
      const b = make("button", { class: "btn", "aria-pressed": String(k === kind), html: `<svg viewBox="0 0 46 24" aria-hidden="true"><path d="${d}"/></svg>${k}` }, tools);
      b.addEventListener("click", () => { kind = k; chips.forEach((c) => press(c, c === b)); hint("Same note, new outline: a new instrument."); touch(1.3); });
      return b;
    });
    progress(0, 2);
    const trace = (p, a, k) => {
      g.beginPath();
      for (let x = -4; x <= W + 4; x += 2) g.lineTo(x, H * 0.5 - y(k, x / W * waves(p) * TAU) * a * H * 0.37);
    };
    return {
      play(m) { pitch = clamp(m, LO, HI); amp = Math.max(amp, 0.5); clearTimeout(idle); begin(); return { stop: () => { if (finger === null) end(); } }; },
      /** hush() makes a new bus, so an oscillator left on the old one would never be heard again */
      quiet() { down = false; finger = null; clearTimeout(idle); if (osc) { osc.stop(ac.currentTime + 0.15); osc = null; } },
      leave() { this.quiet(); canvas.removeAttribute("role"); for (const k in on) canvas.removeEventListener(k, on[k]); },
      draw(t, dt) {
        shown += ((down ? amp : 0.03) - shown) * Math.min(1, dt * (down ? 18 : 5));
        const c = colorOf(pitch), n = waves(pitch), gap = W < 700 ? 22 : 27, move = calm.matches ? 0 : t * 5;
        wash(W / 2, W * 0.6, c, 0.05 + shown * 0.2);
        // air: every dot swings sideways around its place, so they crowd together and spread out
        for (let x = -gap; x < W + gap; x += gap) {
          const a = x / W * n * TAU - move, dx = Math.sin(a) * shown * W / n / TAU * 0.86, crowd = clamp(0.5 - Math.cos(a) * 0.5 * Math.min(1, shown * 2.5));
          g.fillStyle = css(mix(LINE, c, clamp(shown * 1.5) * crowd), 0.55 + crowd * 0.35);
          for (let r = gap / 2; r < H; r += gap) { disc(x + dx + (Math.round(r / gap) % 2) * gap / 2, r, 2.1 + crowd * shown * 2.2); g.fill(); }
        }
        const goalWave = targets[at];
        if (goalWave && !won) { trace(goalWave.p, goalWave.a, kind); g.setLineDash([2, 11]); g.lineCap = "round"; g.lineWidth = 6; g.strokeStyle = css(MOON, 0.9); g.stroke(); g.setLineDash([]); }
        // the shaking string: where it is, and faintly everywhere it has just been
        for (const [k, a] of [[-1, 0.12], [-0.6, 0.1], [0.6, 0.14]]) { trace(pitch, shown * k, kind); g.lineWidth = 5; g.strokeStyle = css(c, a * (0.3 + shown)); g.stroke(); }
        trace(pitch, shown, kind);
        g.lineJoin = "round"; g.lineWidth = 22; g.strokeStyle = css(c, 0.16); g.stroke();
        g.lineWidth = 8; g.strokeStyle = css(c); g.stroke();
        const edge = css(MOON, 0.75);
        word("low", 18, H - 16, 16, edge, "left"); word("high", W - 18, H - 16, 16, edge, "right");
        word("loud", 18, 18, 16, edge, "left"); word("soft", 18, H - 42, 16, edge, "left");
        if (goalWave && down && !won) {
          const near = Math.abs(pitch - goalWave.p) < 0.9 && Math.abs(amp - goalWave.a) < 0.1;
          good = near ? good + dt : 0;
          if (good > 0.3) {
            good = 0; at++; progress(at, 2);
            burst(W / 2, H / 2, c, 26, 320);
            told = t + 2.5;
            if (at === 2) { end(); win(); } else hint("That is a high, soft one. Now a low, loud one.");
          } else if (!near && t > told) {                 // one piece of advice at a time
            told = t + 1.6;
            if (Math.abs(pitch - goalWave.p) >= 0.9) hint(pitch < goalWave.p ? "Your bumps are too wide. Go right, higher." : "Your bumps are too narrow. Go left, lower.");
            else hint(amp < goalWave.a ? "Right pitch. Now taller: move up." : "Right pitch. Now flatter: move down.");
          }
        }
      } };
  } },

// ---- 1 Beat: one bar as a clock
{ say: "Music goes round like a clock, in 16 steps. Your claps 1 2 3 4 are steps 1, 5, 9 and 13.",
  goal: "Kick on claps 1 and 3, snare on 2 and 4. Then one full turn.",
  hints: ["Press the middle to set it going.", "The dashed shapes show where to tap.", "Kick is the thump, snare is the crack, hat is the tick.", "Drums have no note, so they have no colour."],
  build() {
    const KIT = ["kick", "snare", "hat"], on = KIT.map(() => new Set()), WANT = [[0, 8], [4, 12], []];
    on[2] = new Set([2, 6, 10, 14]);
    let bpm = 96, right = -1, was = -1, rings = [], cx = 0, cy = 0, R = 0;
    const fits = () => WANT[0].every((s) => on[0].has(s)) && ![4, 12].some((s) => on[0].has(s)) && on[1].size === 2 && WANT[1].every((s) => on[1].has(s));
    const placed = () => WANT.flatMap((w, r) => w.filter((x) => on[r].has(x))).length;
    /** the one next thing to do */
    const advise = () => { if (!won) hint(placed() < 4 ? (clock.on ? "Now tap the dashed shapes." : "The dashed shapes show where to tap.") : !fits() ? "Take away the extra kick or snare." : clock.on ? "That is it. Listen to one full turn." : "Now press the middle."); };
    const clock = makeClock(() => bpm, 4, (step, t) => {
      const s = step % 16;
      KIT.forEach((k, i) => { if (on[i].has(s)) drum(k, t); });
      if (s === 0) { if (right >= 0 && fits() && step - right >= 16) after(t - ac.currentTime, win); if (fits() && right < 0) right = step; }
    });
    const mid = make("button", { class: "round", "aria-label": "Start or stop the beat" }, layer);
    const paint = () => { mid.innerHTML = clock.on ? STOP : PLAY; };
    mid.addEventListener("click", () => { if (clock.on) clock.stop(); else { right = -1; clock.start(); advise(); } paint(); });
    paint(); painters.push(paint);
    const dots = KIT.map((k, i) => Array.from({ length: 16 }, (_, s) => {
      const b = make("button", { class: "step" + (WANT[i].includes(s) ? " want" : ""), "aria-pressed": String(on[i].has(s)), "aria-label": `${k}, step ${s + 1}`, tabindex: i || s ? "-1" : "0", html: shape(k) }, layer);
      b.addEventListener("click", () => {
        if (on[i].has(s)) on[i].delete(s); else { on[i].add(s); if (!clock.on) drum(k); }
        press(b, on[i].has(s));
        if (won) return;
        progress(placed(), 4); right = -1;
        if (placed() === 4) advise();
      });
      b.addEventListener("keydown", (e) => {            // arrows walk round the clock
        const d = { ArrowRight: [0, 1], ArrowLeft: [0, 15], ArrowUp: [1, 0], ArrowDown: [2, 0] }[e.key];
        if (!d) return;
        e.preventDefault();
        const to = dots[(i + d[0]) % 3][(s + d[1]) % 16];
        b.tabIndex = -1; to.tabIndex = 0; to.focus();
      });
      return b;
    }));
    KIT.forEach((k) => make("button", { class: "btn", html: shape(k) + k[0].toUpperCase() + k.slice(1), onclick: () => drum(k) }, tools));
    const speed = make("label", { class: "slide", html: `<span>Speed <output>${bpm}</output> claps a minute</span><input type="range" min="60" max="160" value="${bpm}" aria-label="Speed, claps a minute">` }, tools);
    speed.querySelector("input").addEventListener("input", (e) => { bpm = +e.target.value; speed.querySelector("output").textContent = bpm; });
    progress(0, 4);
    return {
      play(m) { drum(KIT[pc(m) % 3]); return null; },
      fit() {
        cx = W / 2; cy = H / 2; R = Math.min(W / 2 - 14, H / 2 - 12) / 1.2;
        rings = [0.51, 0.74, 0.97].map((f) => R * f);
        mid.style.left = cx + "px"; mid.style.top = cy + "px";
        dots.forEach((row, i) => row.forEach((b, s) => {
          const a = s / 16 * TAU - Math.PI / 2, size = Math.min(48, rings[i] * TAU / 16 * 0.98, R * 0.235);
          b.style.left = cx + Math.cos(a) * rings[i] + "px"; b.style.top = cy + Math.sin(a) * rings[i] + "px"; b.style.width = b.style.height = size + "px";
        }));
      },
      draw() {
        const pos = clock.on ? clock.where() : -1, s = pos < 0 ? -1 : Math.floor(pos) % 16;
        if (s !== was) { dots.forEach((row) => { if (was >= 0) row[was].classList.remove("now"); if (s >= 0) row[s].classList.add("now"); }); was = s; }
        const thump = s >= 0 ? [0, 1, 2, 3].reduce((m, b) => { const q = (s - b + 16) % 16; return on[0].has(q) ? Math.max(m, 1 - (b + pos % 1) / 3.5) : m; }, 0) : 0;
        wash(cx, R * (1.9 + thump * 0.4), [96, 106, 170], 0.34 + thump * 0.3);
        g.fillStyle = css([23, 26, 46], 0.85); disc(cx, cy, R * 1.12); g.fill();
        for (let q = 0; q < 4; q++) {                    // the four claps: lighter quarters
          const a = q * TAU / 4 - Math.PI / 2 - TAU / 32;
          g.beginPath(); g.moveTo(cx, cy); g.arc(cx, cy, R * 1.12, a, a + TAU / 16); g.closePath(); g.fillStyle = css(MUTED, 0.13); g.fill();
        }
        if (pos >= 0) {                                   // the hand, with a tail of light
          const a = pos / 16 * TAU - Math.PI / 2;
          for (let i = 0; i < 26; i++) { g.beginPath(); g.moveTo(cx, cy); g.arc(cx, cy, R * 1.12, a - (i + 1) * 0.042, a - i * 0.042 + 0.004); g.closePath(); g.fillStyle = css(MOON, 0.24 * (1 - i / 26) ** 2); g.fill(); }
          g.beginPath(); g.moveTo(cx, cy); g.lineTo(cx + Math.cos(a) * R * 1.12, cy + Math.sin(a) * R * 1.12); g.lineWidth = 4; g.lineCap = "round"; g.strokeStyle = css(MOON); g.stroke();
        }
        if (thump) { disc(cx, cy, 42 + (1 - thump) * 46); g.lineWidth = 5 * thump; g.strokeStyle = css(MOON, thump * 0.7); g.stroke(); }
        [1, 2, 3, 4].forEach((n, i) => { const a = i * TAU / 4 - Math.PI / 2; word(n, cx + Math.cos(a) * R * 1.19 - (i === 1 ? -4 : i === 3 ? 4 : 0), cy + Math.sin(a) * R * 1.185, 21, css(MOON, s >= 0 && Math.floor(s / 4) === i ? 1 : 0.65)); });
      } };
  } },

// ---- 2 Notes: a spiral over the keys. One turn is one octave
{ say: "There are only 12 notes. After the twelfth they start again, higher, in the same colours.",
  goal: "Hide the names, then find 5 notes.",
  hints: ["Play some keys, low to high.", "Find two black keys together. C sits just left of them.", "The same note, 12 keys higher, is called an octave.", "White keys go A B C D E F G, then A again."],
  build() {
    const FROM = 53, TO = 79, flash = new Map();
    piano = makePiano(FROM, TO, { split: true, groups: true });
    let hunt = null, at = 0, cx = 0, cy = 0, r0 = 0, r1 = 0, sung = null;
    const spot = (m) => { const a = m / 12 * TAU - Math.PI / 2, r = r0 + (r1 - r0) * (m - FROM) / (TO - FROM); return [cx + Math.cos(a) * r, cy + Math.sin(a) * r]; };
    const start = $("goal-start");
    const ask = () => { sung = hunt[at]; goal(`Find ${NAMES[sung]}.`); };
    start.hidden = false; start.textContent = "Start"; progress(0, 5);
    start.onclick = () => {
      const rest = [2, 4, 5, 7, 9, 11].sort(() => Math.random() - 0.5).slice(0, 4);
      hunt = [0, ...rest]; at = 0; start.hidden = true; progress(0, 5);
      piano.el.classList.add("blind");
      ask(); hint("C sits just left of two black keys.");
    };
    const pick = (e) => {
      const r = canvas.getBoundingClientRect(), x = e.clientX - r.left, y = e.clientY - r.top;
      let best = null, d = 26;
      for (let m = FROM; m <= TO; m++) { const [a, b] = spot(m), q = Math.hypot(a - x, b - y); if (q < d) { d = q; best = m; } }
      if (best !== null) noteOn("p" + e.pointerId, best);
    };
    canvas.addEventListener("pointerdown", pick);
    return {
      leave() { canvas.removeEventListener("pointerdown", pick); start.onclick = null; },
      fit() { cx = W / 2; cy = H / 2; r1 = Math.min(W, H) / 2 - 38; r0 = r1 * 0.34; },
      play(m) {
        flash.set(m, 1);
        if (hunt && !won) {
          const k = piano.keys.get(m);
          if (pc(m) === hunt[at]) {
            burst(...spot(m), RGB[pc(m)], 18);
            at++; progress(at, 5); k.classList.add("told");
            if (at === 5) { hunt = null; sung = null; piano.el.classList.remove("blind"); win(); } else { ask(); hint("Yes. The next one."); after(1.4, () => k.classList.remove("told")); }
          } else {
            k.classList.add("told"); after(1.6, () => k.classList.remove("told"));
            const d = hunt[at] - pc(m);
            hint(`That is ${NAMES[pc(m)]}. ${NAMES[hunt[at]]} is ${d > 0 ? "to its right" : "to its left"}.`);
          }
        } else if (!hunt && !won) hint(pc(m) === 0 ? "C. Look: just left of two black keys." : `${NAMES[pc(m)]}. The same letter comes back 12 keys along.`);
        return voice(m);
      },
      draw(t, dt) {
        const live = [...held.values()].map((h) => h.m), hot = new Set(live.map(pc));
        for (const [m, v] of flash) { const n = live.includes(m) ? 1 : v - dt * 1.4; if (n <= 0) flash.delete(m); else flash.set(m, n); }
        const lead = live.length ? RGB[pc(live[live.length - 1])] : [70, 78, 130];
        wash(cx, r1 * 2.6, lead, 0.24);
        for (let p = 0; p < 12; p++) {                   // twelve spokes, one per letter
          const a = p / 12 * TAU - Math.PI / 2, lit = hot.has(p), c = RGB[p];
          g.beginPath(); g.moveTo(cx + Math.cos(a) * r0 * 0.75, cy + Math.sin(a) * r0 * 0.75); g.lineTo(cx + Math.cos(a) * r1 * 1.03, cy + Math.sin(a) * r1 * 1.03);
          g.lineWidth = lit ? 9 : 2; g.lineCap = "round"; g.strokeStyle = css(c, lit ? 0.75 : 0.22); g.stroke();
          if (!hunt) word(NAMES[p], cx + Math.cos(a) * (r1 + 22), cy + Math.sin(a) * (r1 + 22), lit ? 24 : 17, css(lit ? c : isBlack(p) ? MUTED : MOON));
        }
        g.beginPath();
        for (let m = FROM; m <= TO; m += 0.25) g.lineTo(...spot(m));
        g.lineWidth = 3; g.strokeStyle = css(MUTED, 0.45); g.stroke();
        for (let m = FROM; m <= TO; m++) {
          const [x, y] = spot(m), v = flash.get(m) || 0, twin = hot.has(pc(m)), c = RGB[pc(m)], size = (isBlack(m) ? 7 : 11) * (0.75 + 0.4 * (m - FROM) / (TO - FROM));
          if (v) glow(x, y, 58, c, v * 0.8);
          g.fillStyle = hunt && !v ? css([74, 82, 134]) : css(c); disc(x, y, size + v * 9 + (twin && !v ? 4 : 0)); g.fill();
          if (v > 0.5) { g.lineWidth = 3; g.strokeStyle = css(MOON, v); g.stroke(); }
        }
        if (sung !== null) word(NAMES[sung], cx, cy, 42, css(MOON));
      } };
  } },

// ---- 3 Songs: notes fall on the keys and wait
{ say: "Colour says which key, length says how long. The tune waits for you.",
  goal: "Play any tune to the end.",
  hints: ["Press the key with the ring round it.", "A long bar is a long note. Hold it.", "On a computer, the keys A S D F G H J K play too.", "Not sure how it goes? Press Hear it."],
  build() {
    const parse = (s) => { let t = 0; return s.trim().split(/\s+/).map((w) => { const [, n, d] = w.match(/([A-G])([\d.]*)/), len = +d || 1, o = { m: 60 + NAMES.indexOf(n), t, len, hit: 0 }; t += len; return o; }); };
    const TUNES = {
      "Mary's lamb": [112, "E D C D E E E2 D D D2 E G G2 E D C D E E E E D D E D C4"],
      "Ode to Joy": [112, "E E F G G F E D C C D E E1.5 D.5 D2 E E F G G F E D C C D E D1.5 C.5 C2"],
      Twinkle: [104, "C C G G A A G2 F F E E D D C2 G G F F E E D2 G G F F E E D2 C C G G A A G2 F F E E D D C2"] };
    piano = makePiano(60, 72);
    let notes = [], bpm = 100, at = 0, now = 0, began = 0, auto = false, ring = null;
    const mark = () => { if (ring !== null) piano.mark(ring, "next", false); ring = !auto && notes[at] ? notes[at].m : null; if (ring !== null) piano.mark(ring, "next", true); };
    const rewind = () => { notes.forEach((n) => { n.hit = 0; }); at = 0; now = -2.5; mark(); if (!won) progress(0, notes.length); };
    const chips = Object.keys(TUNES).map((name) => make("button", { class: "btn", text: name, onclick: () => choose(name) }, tools));
    const ear = make("button", { class: "btn main" }, tools);
    const paint = () => { ear.innerHTML = auto ? STOP + "Stop" : PLAY + "Hear it"; };
    function choose(name) { auto = false; paint(); bpm = TUNES[name][0]; notes = parse(TUNES[name][1]); chips.forEach((c) => press(c, c.textContent === name)); rewind(); }
    ear.addEventListener("click", () => { auto = !auto && !!audio(); if (auto) began = ac.currentTime; else hush(); rewind(); paint(); });
    painters.push(() => { if (auto) { auto = false; rewind(); paint(); } });
    choose("Mary's lamb");
    const strike = (n, c) => { n.hit = 1; at++; const [x] = piano.lane(n.m); burst(x, H - 14, c, 12, 200); mark(); };
    return {
      play(m) {
        const n = notes[at];
        if (auto || !n) return voice(m);
        if (n.m !== m) { hint(`That is ${NAMES[pc(m)]}. We need ${NAMES[pc(n.m)]}, ${n.m > m ? "to the right" : "to the left"}.`); return voice(m, { vol: 0.1 }); }
        strike(n, RGB[pc(m)]);
        if (!won) progress(at, notes.length);
        if (at === 4) hint("Good. Follow the ring.");
        if (at === notes.length) { if (!won) after(0.5, win); after(3, () => { if (at === notes.length && !auto) { rewind(); hint("Try another tune."); } }); }
        return voice(m);
      },
      draw(t, dt) {
        const beat = dt * bpm / 60, n = notes[at], unit = H / (W < 700 ? 4.6 : 5.2), floor = H - 6;
        if (auto) {
          now = (ac.currentTime - began) * bpm / 60 - 2.5;   // by the audio clock: steady even when drawing is not
          if (n && now >= n.t) {
            strike(n, RGB[pc(n.m)]); voice(n.m, { hold: n.len * 60 / bpm * 0.9 }); hum.sing(n.m); piano.light(n.m, true);
            after(n.len * 60 / bpm * 0.8, () => { if (piano) piano.light(n.m, false); });
          }
          if (!n && now > notes[notes.length - 1].t + 5) { auto = false; paint(); rewind(); hint("Your turn."); }
        } else {                                          // walk to the next note and stop there; run if you were early
          const goalT = n ? n.t : notes[notes.length - 1].t + 4, behind = at ? notes[at - 1].t - now : 0;
          now = Math.min(goalT, now + beat * (behind > 0 ? 7 : 1.25));
        }
        for (const [m, k] of piano.keys) {               // a lane of light above each key
          const [x, w] = piano.lane(m), c = RGB[pc(m)], lit = k.classList.contains("on"), s = g.createLinearGradient(0, 0, 0, H);
          if (isBlack(m)) continue;
          s.addColorStop(0, css(c, 0)); s.addColorStop(1, css(c, lit ? 0.5 : 0.14));
          g.fillStyle = s; g.fillRect(x - w / 2, 0, w, H);
        }
        for (const o of notes) {
          const y = floor - (o.t - now) * unit, h = o.len * unit - 7, [x, w] = piano.lane(o.m), c = RGB[pc(o.m)], bw = Math.min(w * 0.8, 76);
          if (y - h > H + 10 || y < -10) continue;
          const wait = o === n && !auto && now >= o.t - 0.01, gone = o.hit;
          if (wait) glow(x, y - 30, 90, c, 0.4 + (calm.matches ? 0 : 0.16 * Math.sin(t * 5)));
          pill(x - bw / 2, y - h, bw, h, 20);
          const s = g.createLinearGradient(x - bw / 2, 0, x + bw / 2, 0);
          s.addColorStop(0, css(mix(c, MOON, 0.35), gone ? 0.35 : 1)); s.addColorStop(0.5, css(c, gone ? 0.35 : 1));
          g.fillStyle = s; g.fill();
          word(NAMES[pc(o.m)], x, y - Math.min(24, h / 2), 21, INK);
        }
        g.fillStyle = css(MOON, 0.9); pill(0, H - 4, W, 4); g.fill();
      } };
  } },

// ---- 4 Chords: a triangle on the wheel of twelve
{ say: "A chord is three notes at once. Press a white key, skip one, press one, skip one, press one.",
  goal: "Build a C chord, key by key: C, E, G.",
  hints: ["Press the white key with the ring round it.", "Flip bright and sad. Watch the middle corner.", "These four chords are under hundreds of songs.", "The keys below show the same three notes."],
  build() {
    let root = 0, sad = false, corner = [0, 4, 7], from = [0, 4, 7], ringing = null, fade = 0, at = 0, cx = 0, cy = 0, R = 0, flip = 0;
    const got = new Set(), C = chordNotes(0, false);    // the first chord is built by hand, one key at a time
    let built = false;
    piano = makePiano(53, 71);
    const spokes = NAMES.map((n, p) => {
      const b = make("button", { class: "spoke", text: n, "aria-label": `Chord on ${n.replace("#", " sharp")}` }, layer);
      b.style.setProperty("--c", "#" + COLORS[p]);
      b.addEventListener("click", (e) => { if (e.detail === 0) touch(p); });
      return b;
    });
    const name = make("div", { class: "chordname", role: "status" }, tools);
    const two = make("div", { class: "pair" }, tools);
    const mood = [false, true].map((s) => make("button", { class: "btn", text: s ? "Sad" : "Bright", onclick: () => { if (s !== sad) flip = 1; sad = s; const was = at; sound(root); if (!won && at === was && at !== 3) hint(s ? "The middle note went down one step. That is all." : "The middle note went up one step."); } }, two));
    const loop = makeClock(() => 96, 1, (step, t, len) => {
      if (step % 2) return;
      const [r, s] = FOUR[step / 2 % 4];
      strum(r, s, { at: t, hold: len * 1.9 });
      after(t - ac.currentTime, () => { root = r; sad = s; show(); hum.sing(r + 60); });
    });
    const play = playButton(loop, "Play the four", tools, () => hint("C, G, A sad, F. Round and round."));
    function show() {
      const target = [root, root + (sad ? 3 : 4), root + 7];
      from = corner.map((v, i) => { const d = ((target[i] - v) % 12 + 18) % 12 - 6; return target[i] - d; });      // the short way round
      corner = from.slice();
      const notes = built ? chordNotes(root, sad) : [...got], ps = notes.map(pc), next = C.find((m) => !got.has(m));
      spokes.forEach((b, p) => b.classList.toggle("in", ps.includes(p)));
      for (const m of piano.keys.keys()) { piano.light(m, notes.includes(m)); piano.mark(m, "next", !built && m === next); }
      if (built) piano.outline(notes[0], notes[2]);
      for (const b of [two, play, name]) b.hidden = !built;
      mood.forEach((b, i) => press(b, !!i === sad));
      name.innerHTML = `${NAMES[root]} <small>${sad ? "minor, sad" : "major, bright"}</small>`;
      fade = 1;
    }
    /** a colour on the wheel, or the key of that letter */
    function touch(p, m = p + 60) {
      if (built) { sound(p); return; }
      const next = C.find((k) => !got.has(k));
      if (!next) return;                                  // all three found: the chord is about to sound
      voice(m, { hold: 0.5 }); hum.sing(m);
      if (C.includes(m)) {
        got.add(m); progress(got.size, 6); show();
        if (got.size === 1) hint("C. Skip the next white key, then press E.");
        if (got.size === 2) hint("Skip one more white key, then press the last one.");
        if (got.size === 3) after(0.5, () => {
          built = true; at = 1; root = 0; sad = false;
          show(); strum(0, false, { hold: 1.4 }); burst(cx, cy, null, 40, 320); hum.cheer();
          goal("Now one press plays all three: G, A sad, F."); hint("You built a chord. Press G: the same shape slides.");
        });
      } else hint(`That is ${NAMES[pc(m)]}. Press ${NAMES[pc(next)]}, the one with the ring.`);
    }
    function sound(p) {
      if (loop.on) { loop.stop(); hush(); play.paint(); }
      root = p; show(); hum.sing(60 + p);
      if (ringing) ringing.stop();
      const mine = ringing = strum(root, sad);
      after(1.5, () => mine.stop());
      if (won || at > 3) return;
      const [r, s] = FOUR[at];
      if (r === root && s === sad) {
        at++; progress(at + 2, 6); burst(cx, cy, RGB[root], 20, 260);
        if (at === 4) after(0.8, () => { win(); after(2.200, () => { loop.start(); play.paint(); }); });
        else hint(at === 2 ? "Now press A, then make it sad." : "The middle note went down one step. Last one: F, bright.");
      } else if (at === 2 && r === root) hint("That is A bright. Press Sad.");
      else if (at === 3 && r === root) hint("That is F sad. Press Bright.");
    }
    let finger = null;                                    // drag round the wheel to turn the triangle
    const down = (e) => { const i = spokes.indexOf(e.target); if (i < 0 || e.button) return; if (e.target.hasPointerCapture(e.pointerId)) e.target.releasePointerCapture(e.pointerId); finger = e.pointerId; if (audio()) touch(i); };
    const move = (e) => { if (e.pointerId !== finger) return; const i = spokes.indexOf(document.elementFromPoint(e.clientX, e.clientY)); if (built && i >= 0 && i !== root) sound(i); };
    const up = (e) => { if (e.pointerId === finger) finger = null; };
    layer.addEventListener("pointerdown", down); addEventListener("pointermove", move); addEventListener("pointerup", up);
    show(); fade = 0.4; progress(0, 6);
    return {
      ownLights: true,
      leave() { layer.removeEventListener("pointerdown", down); removeEventListener("pointermove", move); removeEventListener("pointerup", up); },
      play(m) { touch(pc(m), m); return null; },
      release() { show(); fade = 0.6; },
      fit() { cx = W / 2; cy = H / 2; R = Math.min(W, H) / 2 - 34; spokes.forEach((b, p) => { const a = p / 12 * TAU - Math.PI / 2; b.style.left = cx + Math.cos(a) * R + "px"; b.style.top = cy + Math.sin(a) * R + "px"; }); if (built) { const n = chordNotes(root, sad); piano.outline(n[0], n[2]); } },
      draw(t, dt) {
        const target = [root, root + (sad ? 3 : 4), root + 7];
        corner = corner.map((v, i) => v + (target[i] - v) * Math.min(1, dt * 9));
        fade = Math.max(0.35, fade - dt * 0.35); flip = Math.max(0, flip - dt * 0.45);
        const xy = (p, r = R) => { const a = p / 12 * TAU - Math.PI / 2; return [cx + Math.cos(a) * r, cy + Math.sin(a) * r]; };
        disc(cx, cy, R); g.lineWidth = 3; g.strokeStyle = css(LINE); g.stroke();
        for (let p = 0; p < 12; p++) { const [x, y] = xy(p); glow(x, y, 60, RGB[p], 0.1); }
        if (!built) {                                     // one corner for each key found
          const own = [...got].map((m) => [...xy(m - 60, R - 8), RGB[m - 60]]);
          g.beginPath(); own.forEach(([x, y]) => g.lineTo(x, y)); g.closePath(); g.lineWidth = 7; g.lineJoin = "round"; g.strokeStyle = css(MOON, 0.8); g.stroke();
          own.forEach(([x, y, c]) => glow(x, y, 90, c, 0.5));
          return;
        }
        const pts = corner.map((p) => xy(p, R - 8)), cols = corner.map((p) => colorOf(((p % 12) + 12) % 12));
        g.save();
        g.beginPath(); pts.forEach((p) => g.lineTo(...p)); g.closePath(); g.clip();
        g.globalCompositeOperation = "lighter";
        pts.forEach((p, i) => glow(p[0], p[1], R * 1.75, cols[i], 0.35 + fade * 0.5));
        g.restore();
        pts.forEach((p, i) => {                           // the sides, each fading from one colour to the next
          const q = pts[(i + 1) % 3], s = g.createLinearGradient(...p, ...q);
          s.addColorStop(0, css(cols[i])); s.addColorStop(1, css(cols[(i + 1) % 3]));
          g.beginPath(); g.moveTo(...p); g.lineTo(...q); g.lineWidth = 7; g.lineCap = "round"; g.strokeStyle = s; g.stroke();
        });
        if (flip > 0) {                                    // where the middle note came from: one step away
          const a = (root + 3) / 12 * TAU - Math.PI / 2, b = (root + 4) / 12 * TAU - Math.PI / 2;
          g.beginPath(); g.arc(cx, cy, R - 40, a, b); g.lineWidth = 6; g.strokeStyle = css(MOON, Math.min(1, flip * 2)); g.stroke();
          const mid = (a + b) / 2; word("one step", cx + Math.cos(mid) * (R - 84), cy + Math.sin(mid) * (R - 66), 17, css(MOON, Math.min(1, flip * 2)));
        }
      } };
  } },

// ---- 5 Jam: five safe notes over a band
{ say: "The five glowing notes all fit this band. None of them is wrong.",
  goal: "Play 8 glowing notes, then stay quiet for 4 claps.",
  hints: ["Any glowing key. The band starts with you.", "Try the same two notes over and over.", "Leave a gap, as if you were talking.", "Dim keys are allowed. They sound tense."],
  build() {
    const SAFE = [0, 2, 4, 7, 9], marks = [], trail = [];
    piano = makePiano(60, 72);
    for (const m of piano.keys.keys()) piano.mark(m, SAFE.includes(pc(m)) ? "safe" : "off", true);
    let count = 0, quiet = 0, lastAt = 0;
    const clock = makeClock(() => 92, 2, (step, t, len) => {
      const s = step % 8, c = FOUR[Math.floor(step / 8) % 4];
      if (s % 4 === 0) drum("kick", t, 0.6);
      if (s % 4 === 2) drum("snare", t, 0.3);
      drum("hat", t, s % 2 ? 0.7 : 0.35);
      if (s === 0) { strum(c[0], c[1], { at: t, hold: len * 7.6, vol: 0.05 }); marks.push({ t, c, len: len * 8 }); }
      if ([0, 3, 4, 6].includes(s)) voice(36 + c[0], { at: t, hold: len * 0.8, amount: 1.4, ratio: 1, decay: 0.5, vol: 0.2 });
    });
    const play = playButton(clock, "Start the band", tools, () => { lastAt = ac.currentTime; });
    const yOf = (m) => H * (0.84 - 0.68 * (m - 60) / 12);
    progress(0, 12);
    return {
      play(m) {
        if (!clock.on) { clock.start(); play.paint(); }
        const ok = SAFE.includes(pc(m)), o = { m, t: ac.currentTime, end: 0, ok, v: voice(m, { amount: 1.6, ratio: 1, decay: 1.4, sustain: 0.35, vol: 0.24 }) };
        trail.push(o);
        if (trail.length > 80) trail.shift();
        burst(W * 0.8, yOf(m), RGB[pc(m)], 7, 130);
        if (ok && count < 8) { count++; if (count === 3) hint("Lovely. Repeat a bit you like."); if (count === 8) { hint("Now stop. Let the band breathe."); if (!won) goal("Now stay quiet for 4 claps."); } }
        if (!ok) hint("That one is tense. Slide to a glowing key.");
        quiet = 0; lastAt = ac.currentTime;
        return { stop() { o.end = ac.currentTime; lastAt = o.end; o.v.stop(); } };
      },
      draw(t) {
        const now = ac ? ac.currentTime : 0, head = W * 0.8, v = W < 700 ? 80 : 150, x = (at) => head - (now - at) * v;
        const cur = marks.filter((o) => o.t <= now).pop();
        if (clock.on && cur) wash(W / 2, W * 0.6, RGB[cur.c[0]], 0.2);
        for (const p of [60, 62, 64, 67, 69, 72]) {       // the five notes as strings, low at the bottom
          g.beginPath(); g.moveTo(0, yOf(p)); g.lineTo(W, yOf(p)); g.lineWidth = 2; g.strokeStyle = css(RGB[pc(p)], 0.3); g.stroke();
          word(NAMES[pc(p)], W - 20, yOf(p), 17, css(RGB[pc(p)]));
        }
        while (marks.length && x(marks[0].t + marks[0].len) < 0) marks.shift();
        for (const o of marks) {                          // the band's chords, passing along the ground
          const a = x(o.t), b = Math.min(head, a + o.len * v);
          if (a > head) continue;
          g.fillStyle = css(RGB[o.c[0]], 0.8); pill(a + 2, H - 14, Math.max(4, b - a - 4), 9); g.fill();
          for (let q = 0; q < 4; q++) { const bx = a + q * o.len / 4 * v; if (bx < head) { g.fillStyle = css(MOON, q ? 0.07 : 0.16); g.fillRect(bx, 0, 2, H - 18); } }
          if (a > 0 && b - a > 50) word(o.c[1] ? NAMES[o.c[0]] + " sad" : NAMES[o.c[0]], a + 12, H - 27, 15, css(MOON, 0.85), "left");
        }
        for (const o of trail) {
          const a = x(o.t), b = x(o.end || now), c = RGB[pc(o.m)], y = yOf(o.m);
          if (b < -20) continue;
          const fade = clamp(a / (W * 0.35) + 0.25);
          g.lineCap = "round"; g.beginPath();
          for (let q = a; q <= Math.max(b, a + 1); q += 4) g.lineTo(q, y + Math.sin((q - a) * 0.09 - (calm.matches ? 0 : t * 3)) * 4.5);
          g.lineWidth = 26; g.strokeStyle = css(c, 0.2 * fade); g.stroke(); g.lineWidth = o.ok ? 13 : 5; g.strokeStyle = css(c, fade); g.stroke();
          if (!o.end) { glow(head, y, 80, c, 0.6); g.fillStyle = css(MOON); disc(head, y, 10); g.fill(); }
        }
        g.fillStyle = css(MOON, 0.75); pill(head - 1.5, 0, 3, H - 16); g.fill();
        if (!won && clock.on) {
          if (count >= 8 && !held.size) quiet = clamp((now - lastAt) / (60 / 92), 0, 4); else quiet = 0;
          progress(count + Math.floor(quiet), 12);
          if (quiet >= 4) win();
        }
      } };
  } },

// ---- 6 Synth: one wheel shakes another, a pen draws the wave
{ say: "The small wheel shakes the big one, and a pen draws the sound. This is FM, as in FM-1.",
  goal: "Turn each knob to its white mark to build a bell.",
  hints: ["Turn a knob: drag it up or down.", "Play a key to hear what you drew.", "More bumps in the wave, more bite in the sound.", "The hill at the bottom is how the note starts and fades."],
  build() {
    const KNOBS = [
      { n: "Amount", v: 0.06, want: [0.42, 0.62], to: (v) => v * 8, show: (v) => (v * 8).toFixed(1), tip: "Amount: how hard the small wheel shakes. More is brighter." },
      { n: "Ratio", v: 1 / 15, want: [0.39, 0.41], steps: 15, to: (v) => 0.5 + Math.round(v * 15) / 2, show: (v) => (0.5 + Math.round(v * 15) / 2).toFixed(1), tip: "Ratio: how fast it shakes. Halves like 3.5 sound like metal." },
      { n: "Attack", v: 0.7, want: [0, 0.24], to: (v) => 0.003 * 300 ** v, show: (v) => `${Math.round(3 * 300 ** v)} ms`, tip: "Attack: how slowly the note starts. Bells start at once." },
      { n: "Decay", v: 0.25, want: [0.72, 1], to: (v) => 0.12 * 33 ** v, show: (v) => `${(0.12 * 33 ** v).toFixed(1)} s`, tip: "Decay: how long the note takes to fade away." }];
    const PRESETS = { Bell: [0.52, 0.4, 0.05, 0.9, 0, 0], Bass: [0.3, 1 / 15, 0.08, 0.4, 0.3, -24], Organ: [0.16, 0.2, 0.4, 0.5, 1, 0], Pluck: [0.6, 1 / 15, 0, 0.32, 0, 0] };
    let sustain = 0, shift = 0, color = MUTED, sung = null, end = 0, heard = 0, turn = 0;
    const byHand = [false, false, false, false];
    piano = makePiano(60, 72);
    const sound = () => ({ amount: KNOBS[0].to(KNOBS[0].v), ratio: KNOBS[1].to(KNOBS[1].v), attack: KNOBS[2].to(KNOBS[2].v), decay: KNOBS[3].to(KNOBS[3].v), sustain, vol: 0.22 });
    const row = make("div", { class: "knobs" }, tools), ang = (v) => (-135 + 270 * v) * Math.PI / 180;
    const arc = (a, b, r) => { const p = (v) => `${(34 + Math.sin(ang(v)) * r).toFixed(1)} ${(34 - Math.cos(ang(v)) * r).toFixed(1)}`; return `M${p(a)}A${r} ${r} 0 ${(b - a) * 270 > 180 ? 1 : 0} 1 ${p(b)}`; };
    KNOBS.forEach((k, i) => {
      const e = k.el = make("div", { class: "knob", role: "slider", tabindex: "0", "aria-label": k.n, "aria-valuemin": "0", "aria-valuemax": "100", "aria-orientation": "vertical" }, row);
      const [a, b] = [Math.max(0, k.want[0] - (k.steps ? 0.02 : 0)), Math.min(1, k.want[1] + (k.steps ? 0.02 : 0))];
      e.innerHTML = `<svg viewBox="0 0 68 68" aria-hidden="true"><path d="${arc(0, 1, 30)}" fill="none" stroke="#2B3052" stroke-width="4" stroke-linecap="round"/><path d="${arc(a, b, 30)}" fill="none" stroke="#F4F2FF" stroke-width="6" stroke-linecap="round"/><circle cx="34" cy="34" r="22" fill="#2B3052"/><circle cx="34" cy="34" r="22" fill="none" stroke="#4a5188" stroke-width="2"/><path class="hand" d="M34 24V15" stroke="#F4F2FF" stroke-width="5" stroke-linecap="round"/></svg><span>${k.n}</span><span class="val"></span>`;
      let y = null, raw = 0;
      const set = (v) => { raw = clamp(v); k.v = k.steps ? Math.round(raw * k.steps) / k.steps : raw; byHand[i] = true; hint(k.tip); paint(); check(); taste(); };
      e.addEventListener("pointerdown", (ev) => { e.setPointerCapture(ev.pointerId); y = ev.clientY; raw = k.v; audio(); });
      e.addEventListener("pointermove", (ev) => { if (y === null || ev.clientY === y) return; set(raw + (y - ev.clientY) / 170); y = ev.clientY; });
      for (const n of ["pointerup", "pointercancel"]) e.addEventListener(n, () => { y = null; });
      e.addEventListener("keydown", (ev) => { const s = 1 / (k.steps || 25), d = { ArrowUp: s, ArrowRight: s, ArrowDown: -s, ArrowLeft: -s, PageUp: s * 4, PageDown: -s * 4 }[ev.key]; if (d) { ev.preventDefault(); set(k.v + d); } });
    });
    const ok = (k, i) => byHand[i] && k.v >= k.want[0] - 1e-6 && k.v <= k.want[1] + 1e-6;
    function paint() {
      KNOBS.forEach((k, i) => {
        k.el.querySelector(".hand").setAttribute("transform", `rotate(${-135 + 270 * k.v} 34 34)`);
        k.el.querySelector(".val").textContent = k.show(k.v);
        k.el.setAttribute("aria-valuenow", Math.round(k.v * 100)); k.el.setAttribute("aria-valuetext", k.show(k.v) + (ok(k, i) ? ", on the mark" : ""));
        k.el.classList.toggle("ok", ok(k, i));
      });
    }
    function check() {
      if (won) return;
      const n = KNOBS.filter(ok).length;
      progress(n, 4);
      if (n === 4) after(0.7, () => { if (!won && KNOBS.every(ok)) { sustain = shift = 0; start(72); hint("Hear that? You drew a bell."); after(1.1, win); } });
    }
    function start(m, hold) { sung = { m, t: ac.currentTime }; end = 0; color = RGB[pc(m)]; hum.sing(m); return voice(m + shift, { ...sound(), ...(hold ? { hold } : {}) }); }
    /** hear a knob while it turns, without a key */
    function taste() { if (held.size || !audio() || ac.currentTime - heard < 0.45) return; heard = ac.currentTime; start(60, 0.4); end = heard + 0.4; }
    const shelf = make("div", { class: "presets", role: "group", "aria-label": "Ready-made sounds" });
    for (const [n, p] of Object.entries(PRESETS)) make("button", { class: "btn", text: n, onclick: () => {
      p.slice(0, 4).forEach((v, i) => { KNOBS[i].v = v; byHand[i] = false; });
      [sustain, shift] = p.slice(4); paint();
      if (!won) { progress(0, 4); if (n === "Bell") hint("That is a bell. Now build it by hand."); }
      if (audio()) { start(60, 1.4); end = ac.currentTime + 1.4; }
    } }, shelf);
    paint(); progress(0, 4);
    const settle = () => { const home = innerWidth < 900 ? tools : layer; if (shelf.parentNode !== home) home.append(shelf); };   // under the wheels when there is room
    const level = (s, o) => (s < 0 ? 0 : s < o.attack ? s / o.attack : o.sustain + (1 - o.sustain) * Math.exp(-(s - o.attack) * 3 / o.decay));
    return {
      fit: settle,
      play(m) { const v = start(m); return { stop() { end = ac.currentTime; v.stop(); } }; },
      draw(t, dt) {
        const o = sound(), now = ac ? ac.currentTime : 0;
        let e = 0;
        if (sung) { e = level(now - sung.t, o); if (end && now > end) e *= Math.exp(-(now - end) / 0.08); }
        turn += calm.matches ? 0 : dt * 2.1;
        const w0 = calm.matches ? 0.9 : turn, c = mix(MUTED, color, clamp(0.35 + e * 2)), small = W < 700, cy = H * 0.42;
        const r2 = Math.min(H * 0.3, W * 0.14), r1 = r2 * (0.34 + 0.3 * o.amount / 8), x1 = small ? W * 0.13 : W * 0.5 - Math.min(W * 0.42, 470), x2 = x1 + r2 * 2.15 + (small ? 6 : 40), px = x2 + r2 + (small ? 16 : 44), end2 = W + 6;
        const phase = (a) => a + o.amount * Math.sin(o.ratio * a), big = phase(w0), size = sung && e > 0.01 ? 0.35 + 0.65 * e : 0.6;
        wash(x2, r2 * 4, c, 0.2 + e * 0.3);
        // the hill: how the note starts and fades, over 3 seconds
        const base = H - 10, tall = H * 0.2, hx = (s) => px + s / 3 * (W - px - 14);
        g.beginPath(); g.moveTo(px, base);
        for (let s = 0; s <= 3; s += 0.012) g.lineTo(hx(s), base - level(s, o) * tall);
        g.lineTo(hx(3), base); g.closePath(); g.fillStyle = css(c, 0.26); g.fill();
        if (sung && now - sung.t < 3 && e > 0.005) { g.fillStyle = css(MOON); disc(hx(now - sung.t), base - e * tall, 7); g.fill(); }
        // the small wheel, turning ratio times for each turn of the big one
        const a1 = o.ratio * w0, dot1 = [x1 + Math.cos(a1) * r1, cy - Math.sin(a1) * r1];
        const dot2 = [x2 + Math.cos(big) * r2, cy - Math.sin(big) * r2], even = [x2 + Math.cos(w0) * r2, cy - Math.sin(w0) * r2];
        g.lineCap = "round";
        g.beginPath(); g.moveTo(...dot1); g.lineTo(x2 - r2 * 0.0, cy); g.lineWidth = 3 + o.amount * 0.9; g.strokeStyle = css(MUTED, 0.7); g.stroke();
        for (const [x, r, f] of [[x1, r1, LINE], [x2, r2, [30, 34, 62]]]) { g.fillStyle = css(f, 0.92); disc(x, cy, r); g.fill(); g.lineWidth = 4; g.strokeStyle = css(x === x2 ? c : MUTED); g.stroke(); }
        g.beginPath(); g.moveTo(x1, cy); g.lineTo(...dot1); g.lineWidth = 4; g.strokeStyle = css(MOON); g.stroke();
        g.fillStyle = css(MOON); disc(...dot1, 7); g.fill();
        // the big wheel: a faint hand turns evenly, the bright one is pushed ahead and back by the shake
        const off = big - w0, n = Math.max(2, Math.ceil(Math.abs(off) * 8));
        g.beginPath(); g.moveTo(x2, cy);
        for (let i = 0; i <= n; i++) g.lineTo(x2 + Math.cos(w0 + off * i / n) * r2 * 0.62, cy - Math.sin(w0 + off * i / n) * r2 * 0.62);
        g.closePath(); g.fillStyle = css(c, 0.28); g.fill();
        g.beginPath(); g.moveTo(x2, cy); g.lineTo(...even); g.lineWidth = 2; g.strokeStyle = css(MUTED, 0.6); g.stroke();
        g.beginPath(); g.moveTo(x2, cy); g.lineTo(...dot2); g.lineWidth = 5; g.strokeStyle = css(c); g.stroke();
        // the pen and what it has drawn: newest at the pen
        const y = (a) => cy - Math.sin(phase(a)) * r2 * size;
        g.setLineDash([3, 8]); g.beginPath(); g.moveTo(...dot2); g.lineTo(px, dot2[1]); g.lineTo(px, y(w0)); g.lineWidth = 2; g.strokeStyle = css(MOON, 0.6); g.stroke(); g.setLineDash([]);
        g.beginPath();
        for (let x = px; x <= end2; x += 1.5) g.lineTo(x, y(w0 - (x - px) / (small ? 17 : 34)));
        g.lineJoin = "round"; g.lineWidth = 18; g.strokeStyle = css(c, 0.15); g.stroke(); g.lineWidth = 5; g.strokeStyle = css(c); g.stroke();
        g.fillStyle = css(MOON); disc(px, y(w0), 8); g.fill(); disc(...dot2, 8); g.fill();
      } };
  } },

// ---- 7 Track: four layers
{ say: "A track is a few short layers, repeating together.",
  goal: "Switch on all four layers, and write 3 melody notes.",
  hints: ["Start at the bottom: switch on Beat.", "Tap any square to change it.", "Tap a chord to swap it. The bass follows.", "In the melody, higher squares are higher notes."],
  build() {
    const box = make("div", { class: "track" }, layer), ROWS = TUNE, CHOICE = [[0, false], [7, false], [9, true], [5, false], [2, true], [4, true]];
    layer.style.position = "relative";
    const { on, beat, bass, chords, melody } = song;
    const lanes = {}, cols = Array.from({ length: 8 }, () => []);
    let was = -1, hits = [], bar = 0;
    const clock = makeClock(() => 104, 2, (step, t, len) => {
      const s = step % 8, b = Math.floor(step / 8) % 4, [root, sad] = CHOICE[chords[b]];
      if (on.Beat && beat[s]) { drum(beat[s], t, 0.9); hits.push({ t, el: cells.beat[s], c: MOON }); }
      if (on.Bass && bass[s]) { voice(36 + root, { at: t, hold: len * 0.85, amount: 1.8, ratio: 1, decay: 0.5, vol: 0.26 }); hits.push({ t, el: cells.bass[s], c: RGB[root] }); }
      if (on.Chords && s === 0) { strum(root, sad, { at: t, hold: len * 7.6, vol: 0.075 }); hits.push({ t, el: cells.chord[b], c: RGB[root] }); }
      if (on.Melody) for (const m of melody[s]) { voice(m + 12, { at: t, hold: len * 0.95, amount: 1.5, ratio: 2, decay: 0.8, vol: 0.15 }); hum.sing(m, t - ac.currentTime); hits.push({ t, el: cells.mel[ROWS.indexOf(m)][s], c: RGB[pc(m)] }); }
      if (s === 0 && step >= 8 && ready()) after(t - ac.currentTime, win);
    });
    const written = () => melody.reduce((n, s) => n + s.size, 0);
    const ready = () => Object.values(on).every(Boolean) && written() >= 3;
    const tally = () => { if (!won) progress(Object.values(on).filter(Boolean).length + Math.min(3, written()), 7); };
    const cells = { beat: [], bass: [], chord: [], mel: ROWS.map(() => []) };
    const start = () => { if (!clock.on) { clock.start(); play.paint(); } };
    function flip(n, v = !on[n]) {
      if (on[n] === v) return;
      on[n] = v; keepSong(); press(lanes[n].btn, v); lanes[n].el.classList.toggle("quiet", !v);
      if (v) start();
      tally();
      if (won) return;
      if (v) hint({ Beat: "That is the heartbeat. Add Bass.", Bass: "Low notes, glued to the kick. Add Chords.", Chords: "Now it has a mood. Add Melody.", Melody: written() ? "All yours. Move things around." : "Empty! Tap 3 squares of your own." }[n]);
    }
    for (const n of ["Melody", "Chords", "Bass", "Beat"]) {
      const el = make("div", { class: "lane" + (on[n] ? "" : " quiet") + (n === "Melody" ? " mel" : "") }, box);
      const btn = make("button", { class: "btn", "aria-pressed": String(on[n]), text: n, onclick: () => flip(n) }, el);
      lanes[n] = { el, btn, cells: make("div", { class: "cells" + (n === "Chords" ? " four" : "") }, el) };
    }
    const cell = (lane, label, fn) => make("button", { class: "cell", "aria-label": label, onclick: () => { audio(); fn(); keepSong(); flip(lane, true); tally(); } }, lanes[lane].cells);
    const tint = (b, m, set) => { b.classList.toggle("set", set); if (m !== null) b.style.setProperty("--c", "#" + COLORS[pc(m)]); };
    ROWS.forEach((m, r) => { for (let s = 0; s < 8; s++) {
      const b = cells.mel[r][s] = cell("Melody", `Melody ${NAMES[pc(m)]}, step ${s + 1}`, () => {
        const set = !melody[s].has(m);
        if (set) { melody[s].add(m); voice(m + 12, { hold: 0.25, vol: 0.14 }); hum.sing(m); } else melody[s].delete(m);
        tint(b, m, set); b.textContent = set ? NAMES[pc(m)] : ""; press(b, set);
        if (!won && written() === 3) hint(Object.values(on).every(Boolean) ? "Listen. That is your track." : "Good. Now switch on the other layers.");
      });
      { const set = melody[s].has(m); tint(b, m, set); press(b, set); if (set) b.textContent = NAMES[pc(m)]; }
      cols[s].push(b);
    } });
    const dressChord = (i) => { const c = CHOICE[chords[i]], b = cells.chord[i]; tint(b, c[0], true); b.textContent = chordName(c); b.setAttribute("aria-label", `Chord ${i + 1}: ${NAMES[c[0]]} ${c[1] ? "minor" : "major"}. Press to swap`); };
    chords.forEach((_, i) => { cells.chord[i] = cell("Chords", "", () => { chords[i] = (chords[i] + 1) % CHOICE.length; dressChord(i); if (!clock.on) strum(...CHOICE[chords[i]], { hold: 0.6 }); }); dressChord(i); });
    bass.forEach((v, s) => { const b = cells.bass[s] = cell("Bass", `Bass, step ${s + 1}`, () => { bass[s] = !bass[s]; press(b, bass[s]); paintBass(); }); press(b, v); cols[s].push(b); });
    const paintBass = () => { const root = CHOICE[chords[bar]][0]; bass.forEach((v, s) => { tint(cells.bass[s], root, v); cells.bass[s].textContent = v ? NAMES[root] : ""; }); };
    beat.forEach((_, s) => {
      const b = cells.beat[s] = cell("Beat", "", () => { const c = ["", "kick", "snare", "hat"]; beat[s] = c[(c.indexOf(beat[s]) + 1) % 4]; dress(); if (beat[s] && !clock.on) drum(beat[s]); });
      const dress = () => { b.innerHTML = beat[s] ? shape(beat[s]) : ""; b.setAttribute("aria-label", `Beat, step ${s + 1}: ${beat[s] || "empty"}`); };
      dress(); cols[s].push(b);
    });
    paintBass();
    const play = playButton(clock, "Play", tools, () => { if (!Object.values(on).some(Boolean)) flip("Beat", true); });
    make("button", { class: "btn", text: "Clear the melody", onclick: () => { melody.forEach((s) => s.clear()); cells.mel.flat().forEach((b) => { b.classList.remove("set"); b.textContent = ""; press(b, false); }); keepSong(); tally(); } }, tools);
    tally();
    if (Object.values(on).some(Boolean)) hint("Your track is still here. Press Play.");
    return {
      leave() { layer.style.position = ""; },
      play: (m) => voice(m + 12, { vol: 0.16 }),
      draw() {
        const pos = clock.on ? clock.where() : -1, s = pos < 0 ? -1 : Math.floor(pos) % 8, r = canvas.getBoundingClientRect(), now = ac ? ac.currentTime : 0;
        if (pos >= 0) {
          const b = Math.floor(pos / 8) % 4;
          if (b !== bar) { bar = b; paintBass(); }
          cells.chord.forEach((e, i) => e.classList.toggle("now", i === b && on.Chords));
          const q = cells.beat[s].getBoundingClientRect();
          const sweep = g.createLinearGradient(0, 0, 0, H);
          sweep.addColorStop(0, css(MOON, 0.02)); sweep.addColorStop(1, css(MOON, 0.16));
          g.fillStyle = sweep; pill(q.left - r.left - 3, 0, q.width + 6, H, 18); g.fill();
        }
        if (s !== was) { if (was >= 0) cols[was].forEach((e) => e.classList.remove("now")); if (s >= 0) cols[s].forEach((e) => e.classList.add("now")); else cells.chord.forEach((e) => e.classList.remove("now")); was = s; }
        hits = hits.filter((h) => now - h.t < 0.5 && clock.on);
        for (const h of hits) if (now >= h.t) { const e = h.el.getBoundingClientRect(), a = 1 - (now - h.t) * 2; glow(e.left + e.width / 2 - r.left, e.top + e.height / 2 - r.top, Math.min(150, e.width * 0.9 + 40), h.c, a * 0.55); }
      } };
  } },
];

// ------------------------------------------------------------------ the page
$("logo").innerHTML = COLORS.map((c, i) => { const a = i / 12 * TAU - Math.PI / 2; return `<circle cx="${(20 + Math.cos(a) * 15).toFixed(1)}" cy="${(20 + Math.sin(a) * 15).toFixed(1)}" r="3.600" fill="#${c}"/>`; }).join("");
WORLDS.forEach((n, i) => {
  const li = make("li", {}, $("map"));
  make("button", { html: `<span class="dot"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="${ICONS[i]}"/></svg></span>${n}<svg class="got" viewBox="0 0 24 24" aria-hidden="true"><path d="${STAR}"/></svg>`, onclick: () => open(i) }, li);
});
$("prev").addEventListener("click", () => { if (world) open(world - 1, true); });
$("next").addEventListener("click", () => { if (world < 7) open(world + 1, true); else window.showTab("fm-1"); });
$("hum").addEventListener("click", () => {
  const h = SCENES[world].hints;
  hintAt = (hintAt + 1) % h.length;
  hint(h[hintAt]);
  if (audio()) { const m = [60, 64, 67, 69][Math.floor(Math.random() * 4)]; voice(m, { hold: 0.22, amount: 0.8, ratio: 1 }); hum.sing(m); }
});

const CODES = { KeyA: 60, KeyW: 61, KeyS: 62, KeyE: 63, KeyD: 64, KeyF: 65, KeyT: 66, KeyG: 67, KeyY: 68, KeyH: 69, KeyU: 70, KeyJ: 71, KeyK: 72 };
addEventListener("keydown", (e) => {
  if (document.body.dataset.tab !== "learn" || e.metaKey || e.ctrlKey || e.altKey || !(e.code in CODES)) return;
  e.preventDefault();
  if (!e.repeat) noteOn(e.code, CODES[e.code]);
});
addEventListener("keyup", (e) => noteOff(e.code));
for (const n of ["pointerup", "pointercancel"]) addEventListener(n, (e) => noteOff("p" + e.pointerId));
addEventListener("blur", letGo);
new ResizeObserver(() => fit()).observe($("picture"));
// on a narrow screen the challenge and the hint sit above the picture, not on the hill
const slim = matchMedia("(max-width: 899px)"), ask = document.querySelector(".ask");
const placeAsk = () => { if (slim.matches) document.querySelector(".head").after(ask); else document.querySelector(".hill").prepend(ask); };
if (slim.addEventListener) slim.addEventListener("change", placeAsk);
placeAsk();

/** the two tabs. Tells device.js with a "tabchange" event on window */
window.showTab = (name) => {
  if (name === document.body.dataset.tab && scene) return;
  const learn = name !== "fm-1";
  document.body.dataset.tab = learn ? "learn" : "fm-1";
  $("tab-learn").hidden = !learn; $("tab-fm1").hidden = learn;
  document.querySelectorAll(".tabs a").forEach((a) => { if (a.dataset.tab === document.body.dataset.tab) a.setAttribute("aria-current", "page"); else a.removeAttribute("aria-current"); });
  if (learn) open(world < 0 ? saved.world : world); else close();
  try { if (location.hash !== "#" + document.body.dataset.tab) location.hash = document.body.dataset.tab; } catch { /* a frame without its own address */ }
  scrollTo(0, 0);
  dispatchEvent(new Event("tabchange"));
};
document.querySelectorAll(".tabs a").forEach((a) => a.addEventListener("click", (e) => { e.preventDefault(); window.showTab(a.dataset.tab); }));
addEventListener("hashchange", () => { const h = location.hash.slice(1); if (h === "learn" || h === "fm-1") window.showTab(h); });
document.addEventListener("visibilitychange", () => { if (!document.hidden || !scene) return;               // out of sight: quiet, but nothing you made is lost
  letGo();
  for (const c of clocks) c.stop();
  if (scene.quiet) scene.quiet();
  hush();
  painters.forEach((p) => p());
});
window.showTab(location.hash === "#fm-1" ? "fm-1" : "learn");
requestAnimationFrame(frame);
})();
