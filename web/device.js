// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2026 Charles Vestal
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
//
// The FM-1 tab: the drawn panel, wired to the real firmware (app.wasm) in an AudioWorklet. Derived from fm1-base's
// web/emu/index.html (https://github.com/charlesvestal/fm1-base); changed for HUE-1: the course list, openLesson() and
// the tab, and without its spoken screen, session copy, latched keys and help.
//
// Beside this file: fm1panel.js, worklet.js, app.wasm. Without them the tab says so and the Learn tab still works.
const $ = (id) => document.getElementById(id);
const STORE_KEY = "hue1-emu-store";
const { WORLDS, LESSONS } = window.HUE;

// ---------------------------------------------------------------- state
let node = null, gain = null, ac = null, starting = null, panel = null, pending = null;
let btnMask = 0, keyMask = 0, master = 2800, touchVel = 90;
const btnHeldBy = new Map(), keyHeldBy = new Map();      // pointer or computer key -> bit
const send = (m) => { if (node) node.port.postMessage(m); };
const active = () => document.body.dataset.tab === "fm-1";
const say = (t) => { $("emu-status").textContent = t; };
const alertUser = (t) => { $("emu-alert").textContent = t; };

// ---------------------------------------------------------------- the course list, with the firmware's stars
const lessons = [];
const STAR = "M8 1l2.100 4.500 4.900.600-3.600 3.400.900 4.900L8 12l-4.300 2.400.900-4.900L1 6.100l4.900-.600z";
const BOOK = window.HUE_BOOK || { SONGS: [], MIXES: [] };          // songs/make.py wrote it, from the firmware's own list
/** a titled list; each entry is [name, id]: 0..31 the lessons, 32.. the songs, 96.. the mixes */
function group(place, title, entries) {
  const box = document.createElement("section"), h = document.createElement("h3");
  h.textContent = title;
  box.append(h);
  entries.forEach(([name, id]) => {
    const b = document.createElement("button");
    b.type = "button"; b.className = "lesson";
    b.innerHTML = `<span></span><svg viewBox="0 0 48 16" aria-hidden="true">${[0, 1, 2].map((i) => `<path transform="translate(${i * 16})" d="${STAR}"/>`).join("")}</svg>`;
    b.firstChild.textContent = name;
    b.setAttribute("aria-label", `${name}, no stars yet`);
    b.addEventListener("click", () => window.openLesson(id));
    box.append(b);
    lessons.push({ b, name, id });
  });
  $(place).append(box);
}
WORLDS.forEach((world, w) => group("course", world, LESSONS[w].map((name, n) => [name, w * 4 + n])));
["Easy songs", "Medium songs", "Hard songs"].forEach((title, l) => {
  const list = BOOK.SONGS.map(([name, , level], i) => [name, 32 + i, level]).filter((s) => s[2] === l + 1);
  if (list.length) group("songs", title, list);
});
group("songs", "Full mixes", BOOK.MIXES.map(([name, style], i) => [`${name}, ${style}`, 96 + i]));
function markLesson(i) {
  lessons.forEach(({ b, id }) => { if (id === i) b.setAttribute("aria-current", "true"); else b.removeAttribute("aria-current"); });
}
function showProgress(p) {
  if (Array.isArray(p.stars) || ArrayBuffer.isView(p.stars)) lessons.forEach(({ b, name, id }) => {
    const n = Math.max(0, Math.min(3, p.stars[id] | 0));
    b.querySelectorAll("path").forEach((s, k) => s.classList.toggle("lit", k < n));
    b.setAttribute("aria-label", `${name}, ${n ? `${n} of 3 stars` : "no stars yet"}`);
  });
  if (Number.isInteger(p.lesson)) markLesson(p.lesson);
}

// ---------------------------------------------------------------- the panel
// The drawing takes no pointers. Each control has an invisible HTML target over it, which the keyboard and a screen
// reader use too: browsers honour touch-action on HTML elements but not on SVG ones.
let BTN, WHITE_K, BLACK_K, KEYMAP = {};
/** the computer's letters on the drawn keys, while they play */
function showLetters() { document.body.classList.toggle("noletters", !$("shortcuts").checked); }
$("shortcuts").addEventListener("change", showLetters);
showLetters();
function buildPanel(lib) {
  panel = lib.fm1Panel($("panel"));
  BTN = lib.PANEL_BTN; WHITE_K = lib.PANEL_WHITE_K; BLACK_K = lib.PANEL_BLACK_K;
  const controls = $("controls");
  const group = (label) => { const d = document.createElement("div"); d.setAttribute("role", "group"); d.setAttribute("aria-label", label); controls.append(d); return d; };
  const hit = (c, parent, attrs, cls = "") => {
    const b = c.g.getBBox(), d = document.createElement("div");
    d.className = "hit " + cls;
    Object.assign(d.style, { left: `${b.x / 10}%`, top: `${b.y / 6.4}%`, width: `${b.width / 10}%`, height: `${b.height / 6.4}%` });
    d.tabIndex = 0;
    for (const [k, v] of Object.entries(attrs)) d.setAttribute(k, v);
    d.addEventListener("touchstart", (e) => e.preventDefault(), { passive: false });
    d.addEventListener("contextmenu", (e) => e.preventDefault());
    d.addEventListener("pointerdown", () => d.focus({ preventScroll: true }));
    parent.append(d);
    c.hit = d;
  };
  const gKnobs = group("Knobs"), gButtons = group("Buttons"), gBlack = group("Black keys"), gWhite = group("White keys");
  for (const k of Object.values(panel.knobs)) {
    if (k.role === "master") hit(k, gKnobs, { role: "slider", "aria-label": "MASTER, volume", "aria-orientation": "vertical", "aria-valuemin": 0, "aria-valuemax": 100 }, "turnable");
    else hit(k, gKnobs, { role: "button", "aria-label": k.name, "aria-description": "Turn it with the arrow keys, Page Up and Page Down for big steps" }, "turnable");
    wireKnob(k);
  }
  for (const l of ["OCT-", "OCT+", ...lib.PANEL_ROW1, ...lib.PANEL_ROW2]) hit(panel.buttonsByLabel[l], gButtons, { role: "button", "aria-label": panel.buttonsByLabel[l].name, "aria-pressed": "false" });
  BLACK_K.forEach((n) => hit(panel.keys[n], gBlack, { role: "button", "aria-label": panel.keys[n].name, "aria-pressed": "false" }));
  WHITE_K.forEach((n) => hit(panel.keys[n], gWhite, { role: "button", "aria-label": panel.keys[n].name, "aria-pressed": "false" }));

  for (const b of Object.values(panel.buttonsByLabel)) {
    b.hit.addEventListener("pointerdown", (e) => {
      e.preventDefault();
      b.hit.setPointerCapture(e.pointerId);
      holdDown("p" + e.pointerId, "btn", b.bit);
    });
    wireKeyboard(b, "btn", b.bit);
  }
  panel.keys.forEach((k, i) => {
    k.hit.addEventListener("pointerdown", (e) => {
      e.preventDefault();
      k.hit.setPointerCapture(e.pointerId);
      const r = k.hit.getBoundingClientRect();              // near the top edge soft, near the bottom loud
      touchVel = Math.round(20 + 107 * Math.max(0, Math.min(1, (e.clientY - r.top) / r.height)));
      holdDown("p" + e.pointerId, "key", i);
    });
    // a finger that went down on a key moves the held key as it slides: the black keys first, since the white keys'
    // 40 px reach goes up among them
    k.hit.addEventListener("pointermove", (e) => {
      const id = "p" + e.pointerId;
      if (!keyHeldBy.has(id)) return;
      const over = (n, reach) => { const r = panel.keys[n].hit.getBoundingClientRect(); return e.clientX >= r.left && e.clientX < r.right && e.clientY >= r.top - reach && e.clientY < r.bottom + reach; };
      const n = BLACK_K.find((b) => over(b, 0)) ?? WHITE_K.find((w) => over(w, 40));
      if (n !== undefined && keyHeldBy.get(id) !== n) { keyHeldBy.set(id, n); syncKeys(); }
    });
    wireKeyboard(k, "key", i);
  });
  const up = (e) => letGo("p" + e.pointerId);
  for (const n of ["pointerup", "pointercancel", "lostpointercapture"]) $("device").addEventListener(n, up);

  "qwertyui".split("").forEach((c, i) => { KEYMAP["Key" + c.toUpperCase()] = { kind: "key", v: WHITE_K[i] }; });
  "asdfghjk".split("").forEach((c, i) => { KEYMAP["Key" + c.toUpperCase()] = { kind: "key", v: WHITE_K[8 + i] }; });
  "1234567890".split("").forEach((c, i) => { KEYMAP["Digit" + c] = { kind: "key", v: BLACK_K[i] }; });
  Object.assign(KEYMAP, { Minus: { kind: "key", v: BLACK_K[10] }, KeyP: { kind: "btn", v: BTN.PLAY }, KeyO: { kind: "btn", v: BTN.REC }, Escape: { kind: "btn", v: BTN.HOME },
                          KeyZ: { kind: "btn", v: BTN["OCT-"] }, KeyX: { kind: "btn", v: BTN["OCT+"] } });
  for (const [code, m] of Object.entries(KEYMAP)) if (m.kind === "key") {
    const s = document.createElement("span");
    s.className = "letter"; s.setAttribute("aria-hidden", "true");
    s.textContent = code === "Minus" ? "-" : code.replace(/Key|Digit/, "");
    panel.keys[m.v].hit.append(s);
  }
}
function syncButtons() {
  let m = 0;
  for (const b of btnHeldBy.values()) m |= 1 << b;
  if (m !== btnMask) { btnMask = m; send({ type: "buttons", mask: m }); }
  for (const b of Object.values(panel.buttonsByLabel)) { const on = !!(m & (1 << b.bit)); b.g.classList.toggle("held", on); b.hit.setAttribute("aria-pressed", on); }
}
function syncKeys() {
  let m = 0;
  for (const k of keyHeldBy.values()) m |= 1 << k;
  for (let i = 0, ch = m ^ keyMask; i < 27; i++) if (ch >> i & 1) send({ type: "app", cmd: "key", key: i, vel: m >> i & 1 ? touchVel : 0 });
  keyMask = m;
  panel.keys.forEach((k, i) => { const on = !!(m & (1 << i)); k.g.classList.toggle("held", on); k.hit.setAttribute("aria-pressed", on); });
}
function turn(k, n) {
  if (!n) return;
  if (k.role === "master") { master = Math.max(0, Math.min(4096, master + n * 64)); showMaster(k); send({ type: "master", value: master }); }
  else { k.angle = (k.angle + n * 18) % 360; send({ type: "enc", role: k.role, n }); }
  k.ind.setAttribute("transform", `rotate(${k.angle} ${k.x} ${k.y})`);
}
function showMaster(k) {
  k.angle = -135 + 270 * master / 4096;
  k.ind.setAttribute("transform", `rotate(${k.angle} ${k.x} ${k.y})`);
  k.hit.setAttribute("aria-valuenow", Math.round(master * 100 / 4096));
}
function wireKnob(k) {
  if (k.role === "master") showMaster(k);
  let drag = null, wheel = 0;
  k.hit.addEventListener("pointerdown", (e) => { e.preventDefault(); k.hit.setPointerCapture(e.pointerId); drag = { y: e.clientY, acc: 0 }; });
  k.hit.addEventListener("pointermove", (e) => {
    if (!drag) return;
    drag.acc += drag.y - e.clientY;
    drag.y = e.clientY;
    const step = k.role === "master" ? 3 : 7, n = Math.trunc(drag.acc / step);
    if (n) { drag.acc -= n * step; turn(k, n); }
  });
  for (const n of ["pointerup", "pointercancel"]) k.hit.addEventListener(n, () => { drag = null; });
  k.hit.addEventListener("wheel", (e) => {
    e.preventDefault();
    const dy = e.deltaMode === 1 ? e.deltaY * 33 : e.deltaY;
    if (Math.abs(dy) >= 50) { turn(k, dy < 0 ? 1 : -1); wheel = 0; return; }   // a mouse wheel's notch: one click of the knob
    wheel -= dy;                                                                   // a trackpad: by distance
    const n = Math.trunc(wheel / 25);
    if (n) { wheel -= n * 25; turn(k, n); }
  }, { passive: false });
  k.hit.addEventListener("keydown", (e) => {
    if (e.metaKey || e.ctrlKey || e.altKey) return;
    const big = k.role === "master" ? 8 : 5;
    const n = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1, PageUp: big, PageDown: -big }[e.key];
    if (!n) return;
    turn(k, n);
    e.preventDefault(); e.stopPropagation();
  });
}

// a press lasts at least 50 ms: the firmware reads its buttons every 16 ms, and a quick tap must not
// fall between two reads
const downAt = new Map();
function holdDown(id, kind, v) {
  downAt.set(id, performance.now());
  if (kind === "btn") { btnHeldBy.set(id, v); syncButtons(); } else { keyHeldBy.set(id, v); syncKeys(); }
}
function letGo(id) {
  if (!btnHeldBy.has(id) && !keyHeldBy.has(id)) return;
  const at = downAt.get(id), go = () => {
    if (downAt.get(id) !== at) return;                // pressed again meanwhile
    downAt.delete(id);
    if (btnHeldBy.delete(id)) syncButtons();
    if (keyHeldBy.delete(id)) syncKeys();
  };
  const wait = 50 - (performance.now() - (at ?? 0));
  if (wait > 0) setTimeout(go, wait); else go();
}
function letGoAll() {
  if (!panel) return;
  btnHeldBy.clear(); keyHeldBy.clear();
  syncButtons(); syncKeys();
}
/** Space or Enter holds a focused control down; a screen reader's click, which has no pointer, is a short press */
function wireKeyboard(c, kind, v) {
  let pointerAt = -1e9;
  c.hit.addEventListener("pointerdown", () => { pointerAt = performance.now(); });
  c.hit.addEventListener("click", () => { if (!node || performance.now() - pointerAt < 2000) return; holdDown("t", kind, v); setTimeout(() => letGo("t"), 80); });
  c.hit.addEventListener("keydown", (e) => {
    if ((e.key !== " " && e.key !== "Enter") || e.metaKey || e.ctrlKey || e.altKey) return;
    e.preventDefault(); e.stopPropagation();
    touchVel = e.shiftKey ? 127 : 70;
    if (!e.repeat && node) holdDown("f" + e.key, kind, v);
  });
  c.hit.addEventListener("keyup", (e) => letGo("f" + e.key));
  c.hit.addEventListener("blur", () => { letGo("f "); letGo("fEnter"); });
}
addEventListener("keydown", (e) => {
  if (!active() || !node || !$("shortcuts").checked || e.metaKey || e.ctrlKey || e.altKey) return;
  if ((e.code === "ArrowUp" || e.code === "ArrowDown") && $("controls").contains(document.activeElement)) { turn(panel.knobs.SELECT, e.code === "ArrowUp" ? 1 : -1); e.preventDefault(); return; }
  const m = KEYMAP[e.code];
  if (!m) return;
  e.preventDefault();
  if (!e.repeat) { touchVel = e.shiftKey ? 127 : 70; holdDown("k" + e.code, m.kind, m.v); }
});
addEventListener("keyup", (e) => letGo("k" + e.code));
addEventListener("blur", letGoAll);

// ---------------------------------------------------------------- the screen
// The 240 x 240 picture goes into a hidden canvas, then into the visible one enlarged by a whole number with no
// blending, just past its size in device pixels: every LCD pixel comes out the same size.
const screenEl = $("screen"), ctx = screenEl.getContext("2d"), lcd = document.createElement("canvas");
lcd.width = lcd.height = 240;
const lctx = lcd.getContext("2d"), img = lctx.createImageData(240, 240);
function blitScreen() { ctx.imageSmoothingEnabled = false; ctx.drawImage(lcd, 0, 0, screenEl.width, screenEl.height); }
new ResizeObserver(() => {
  const px = screenEl.getBoundingClientRect().width * (window.devicePixelRatio || 1), n = 240 * Math.max(1, Math.ceil(px / 240 - 0.001));
  if (screenEl.width !== n) { screenEl.width = screenEl.height = n; blitScreen(); }
}).observe(screenEl);
function drawScreen(fb) {                               // RGB565, high byte first
  const d = img.data;
  for (let i = 0; i < 240 * 240; i++) {
    const v = fb[i], p = ((v >> 8) | (v << 8)) & 0xFFFF;
    d[i * 4] = ((p >> 11) & 31) * 255 / 31;
    d[i * 4 + 1] = ((p >> 5) & 63) * 255 / 63;
    d[i * 4 + 2] = (p & 31) * 255 / 31;
    d[i * 4 + 3] = 255;
  }
  lctx.putImageData(img, 0, 0);
  blitScreen();
}

// ---------------------------------------------------------------- what the FM-1 saves
function loadStore() {
  try {
    const out = {};
    for (const [o, b64] of Object.entries(JSON.parse(localStorage.getItem(STORE_KEY) || "{}"))) out[o] = Uint8Array.from(atob(b64), (c) => c.charCodeAt(0)).buffer;
    return out;
  } catch { return {}; }
}
function saveStore(store) {
  try {
    const raw = {};
    for (const [o, u8] of Object.entries(store)) { let s = ""; for (const c of u8) s += String.fromCharCode(c); raw[o] = btoa(s); }
    localStorage.setItem(STORE_KEY, JSON.stringify(raw));
  } catch { /* storage unavailable: this visit only */ }
}

/** the stars in the firmware's own save (object 0: "HUE1", then one byte for each lesson; the songs' and mixes' at 136), before it is switched on */
(() => {
  const o = loadStore()[0], b = o && new Uint8Array(o);
  if (b && b.length >= 36 && String.fromCharCode(...b.subarray(0, 4)) === "HUE1") showProgress({ stars: [...b.slice(4, 36), ...b.slice(136, 232)] });
})();

// ---------------------------------------------------------------- switching on
async function getFile(name) {
  let r;
  try { r = await fetch("./" + name); } catch { throw new Error(`${name} could not be loaded`); }
  if (!r.ok) throw new Error(`${name} is not beside this page yet`);
  return r;
}
async function addWorklet() {
  try { await ac.audioWorklet.addModule("./worklet.js"); } catch {
    // some sandboxed frames refuse a worklet by address; the same text as a blob is allowed there
    const url = URL.createObjectURL(new Blob([await (await getFile("worklet.js")).text()], { type: "text/javascript" }));
    try { await ac.audioWorklet.addModule(url); } finally { URL.revokeObjectURL(url); }
  }
}
function onMessage(m, ready) {
  if (m.type === "ready") return ready();
  if (m.progress) showProgress(m.progress);
  if (m.type !== "frame") return;
  if (m.fb) drawScreen(m.fb);
  panel.lights(m.buttons, m.keys, m.dimButtons, m.dimKeys);
  if (m.backlight !== undefined) {
    const f = m.backlight >= 16 ? "" : `brightness(${(m.backlight / 16).toFixed(3)})`;
    if (screenEl.style.filter !== f) screenEl.style.filter = f;
  }
  if (m.dimOp !== undefined) document.documentElement.style.setProperty("--dimop", m.dimOp);
  if (m.store) saveStore(m.store);
}
async function start() {
  const go = $("go");
  go.disabled = true; go.textContent = "Starting"; say("Starting."); alertUser("");
  try {
    if (!window.AudioContext || !window.AudioWorkletNode) throw new Error("this browser has no AudioWorklet");
    ac = new AudioContext({ sampleRate: 44100, latencyHint: "interactive" });       // now, while the click still counts
    await panelReady;
    if (!panel) throw new Error("fm1panel.js is not beside this page yet");
    const wasm = await (await getFile("app.wasm")).arrayBuffer();
    await addWorklet();
    const n = new AudioWorkletNode(ac, "fm1", { numberOfInputs: 0, numberOfOutputs: 1, outputChannelCount: [2] });
    gain = ac.createGain();
    gain.gain.value = $("mute").getAttribute("aria-pressed") === "true" ? 0 : 1;
    n.connect(gain).connect(ac.destination);
    await new Promise((res, rej) => {
      n.port.onmessage = (e) => onMessage(e.data, res);
      n.onprocessorerror = () => { rej(new Error("the firmware stopped")); alertUser("The firmware stopped. Reload the page to switch it on again."); };
      setTimeout(() => rej(new Error("the firmware did not answer")), 15000);
      n.port.postMessage({ type: "load", wasm, store: loadStore(), master }, [wasm]);
      ac.resume();
    });
    node = n;
    $("start").hidden = true;
    $("controls").inert = false;
    say("On.");
    if (!active()) ac.suspend();
  } catch (err) {
    if (ac) ac.close().catch(() => {});
    ac = node = null;
    go.disabled = false; go.textContent = "Switch on"; say("Off.");
    alertUser(`The FM-1 could not switch on: ${(err && err.message) || err}. The Learn tab works without it.`);
  }
}
function switchOn() {
  if (node) return Promise.resolve();
  if (!starting) starting = start().finally(() => { starting = null; });
  return starting;
}
/** show the FM-1, switch it on if it is off, and jump to a lesson (0 .. 31), a song (32 ..) or a mix (96 ..) */
window.openLesson = async (i) => {
  window.showTab("fm-1");
  $("device").scrollIntoView({ block: "nearest" });
  pending = i;
  markLesson(i);
  await switchOn();
  if (node && pending !== null) { send({ type: "app", cmd: "goto", lesson: pending }); pending = null; }
};
$("go").addEventListener("click", () => { if (pending !== null) window.openLesson(pending); else switchOn(); });
$("mute").addEventListener("click", () => {
  const on = $("mute").getAttribute("aria-pressed") !== "true";
  $("mute").setAttribute("aria-pressed", String(on));
  $("mute").textContent = on ? "Unmute" : "Mute";
  if (gain) gain.gain.setTargetAtTime(on ? 0 : 1, ac.currentTime, 0.01);
});
// the firmware pauses while the Learn tab is open
addEventListener("tabchange", () => {
  if (!active()) letGoAll();
  if (node) { if (active()) ac.resume(); else ac.suspend(); }
  if (active()) drawPanel();
});

// the drawing measures itself, so it is made the first time the tab is on screen
let drawing = false, drawn = null;
const panelReady = new Promise((res) => { drawn = res; });
async function drawPanel() {
  if (drawing || panel) return;
  drawing = true;
  try { buildPanel(await import("./fm1panel.js")); } catch (err) { alertUser("The FM-1's picture (fm1panel.js) is not beside this page yet. The Learn tab works without it."); console.warn(err); }
  drawing = false;
  const box = $("device").parentNode;                    // narrow: start with the screen in the middle
  box.scrollLeft = screenEl.offsetLeft + screenEl.offsetWidth / 2 - box.clientWidth / 2;
  drawn();
}
if (active()) drawPanel();
