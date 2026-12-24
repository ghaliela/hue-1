// SPDX-License-Identifier: MPL-2.0
// "Your own songs" on the FM-1 tab: pick a MIDI file, choose its tune, hear it, send it. songs-usb.js does the work.
(function () {
  const S = window.HueSongs, $ = (id) => document.getElementById(id);
  let mid = null, song = null, fm1 = null, busy = false, ac = null, voices = [];
  const say = (t) => { $("send-status").textContent = t; };
  S.SOUNDS.forEach((s) => $("send-sound").add(new Option(s, s, s === "Piano", s === "Piano")));

  function make() {
    stop();
    song = null;
    if (mid) try {
      song = S.makeSong(mid, +$("send-part").value, { title: $("send-title").value, by: $("send-by").value, sound: $("send-sound").value, bars: +$("send-bars").value });
      $("send-about").textContent = `${song.notes.filter(([n]) => n).length} notes, ${["easy", "medium", "hard"][song.level - 1]}. Left hand: ${song.left.slice(0, 8).map(([c]) => c ? S.NAMES[(c - 1) % 12] + (c > 12 ? "m" : "") : "rest").join(" ")}${song.left.length > 8 ? " ..." : ""}`;
    } catch (e) { $("send-about").textContent = e.message; }
    show();
  }
  function show() {
    $("send-hear").disabled = !song || busy;
    $("send-go").disabled = !song || busy || !fm1;
    $("send-connect").disabled = busy;
    $("send-list").querySelectorAll("button").forEach((b) => { b.disabled = busy; });
  }
  $("send-file").addEventListener("change", async () => {
    const f = $("send-file").files[0];
    if (!f) return;
    mid = null;
    try {
      if (f.size > 4e6) throw new Error("That file is too big for a MIDI file.");
      mid = S.readMidi(await f.arrayBuffer());
      $("send-part").replaceChildren(...S.parts(mid).map((p, i) => new Option(`${p.name}, ${p.count} notes${i ? "" : " (most likely the tune)"}`, p.id)));
      $("send-title").value = f.name.replace(/\.midi?$/i, "").replace(/[_-]+/g, " ").trim().slice(0, 21);
      $("send-form").hidden = false;
      say("");
    } catch (e) { $("send-form").hidden = true; say(e instanceof Error && !(e instanceof TypeError || e instanceof RangeError) ? e.message : "This MIDI file is damaged."); }
    make();
  });
  ["send-part", "send-sound", "send-bars"].forEach((id) => $(id).addEventListener("change", make));
  ["send-title", "send-by"].forEach((id) => $(id).addEventListener("input", make));

  // ---- hear it here: the tune, and its chords under it
  function stop() {
    voices.forEach((v) => { try { v.stop(); } catch { /* it had ended */ } });
    voices = [];
    $("send-hear").textContent = "Hear it";
  }
  $("send-hear").addEventListener("click", () => {
    if (voices.length) { stop(); return; }
    ac = ac || new AudioContext();
    ac.resume();
    const unit = 30 / song.bpm, t0 = ac.currentTime + .08;
    const tone = (n, at, l, loud) => {
      const o = ac.createOscillator(), g = ac.createGain(), t = t0 + at * unit, e = t + l * unit;
      o.type = "triangle";
      o.frequency.value = 440 * 2 ** ((n - 69) / 12);
      g.gain.setValueAtTime(0, t);
      g.gain.linearRampToValueAtTime(loud, t + .01);
      g.gain.exponentialRampToValueAtTime(.001, Math.max(e, t + .1));
      o.connect(g).connect(ac.destination);
      o.start(t);
      o.stop(Math.max(e, t + .1));
      voices.push(o);
      return o;
    };
    let at = 0, last = null;
    for (const [n, l] of song.notes) { if (n) last = tone(n, at, l, .22); at += l; }
    at = 0;
    for (const [c, l] of song.left) { if (c) [0, 4 - (c > 12), 7].forEach((k) => tone(48 + (c - 1) % 12 + k, at, l, .05)); at += l; }
    last.onended = () => { if (voices.includes(last)) stop(); };
    $("send-hear").textContent = "Stop";
  });

  // ---- the FM-1
  async function work(what) {
    busy = true;
    show();
    try { await what(); } catch (e) { say(e.message); }
    busy = false;
    show();
  }
  async function places() {
    const names = await fm1.list(), free = names.indexOf(null);
    $("send-list").replaceChildren(...names.flatMap((name, i) => {
      if (name === null) return [];
      const li = document.createElement("li"), t = document.createElement("span");
      t.textContent = name;
      const b = document.createElement("button");
      b.type = "button"; b.className = "btn"; b.textContent = "Remove";
      b.setAttribute("aria-label", `Remove ${name} from the FM-1`);
      b.addEventListener("click", () => {
        if (confirm(`Remove "${name}" from the FM-1? Its stars go too.`)) work(async () => { await fm1.remove(i); say(`"${name}" is off the FM-1.`); await places(); });
      });
      li.append(t, b);
      return [li];
    }));
    const left = names.filter((n) => n === null).length;
    $("send-free").textContent = `${left} of ${names.length} places free`;
    return free;
  }
  $("send-connect").addEventListener("click", () => work(async () => {
    if (!navigator.requestMIDIAccess) throw new Error("This browser can't reach MIDI devices. Use Chrome or Edge on a computer.");
    say("Looking for your FM-1...");
    let access;
    try { access = await navigator.requestMIDIAccess({ sysex: true }); } catch { throw new Error("The browser needs your permission to talk to MIDI devices."); }
    if (fm1) fm1.close();
    fm1 = await S.find(access);
    if (!fm1) throw new Error("No FM-1 with HUE-1 0.5 or newer answered. Plug it in with a USB data cable, and close other music apps.");
    $("send-connect").textContent = "Look again";
    await places();
    say("Your FM-1 is connected.");
  }));
  $("send-go").addEventListener("click", () => work(async () => {
    const it = song, free = await places();
    if (free < 0) throw new Error("All eight places are taken. Remove a song first.");
    await fm1.send(free, it, (p) => say(`Sending "${it.title}": ${Math.round(p * 100)} %`));
    await places();
    say(`"${it.title}" is on your FM-1, at the end of the song list.`);
  }));
  show();
})();
