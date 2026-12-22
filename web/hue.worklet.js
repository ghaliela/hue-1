// HUE-1's part of the emulator's worklet: build.sh puts it in front of fm1-base's worklet.js.
// The page can jump to a lesson and play a key softly or loudly; the page hears the stars, the lesson and the screen.
let sent = "";
globalThis.fm1App = {
  message(fm1, m) {
    if (m.cmd === "goto") fm1.ex.web_goto(m.lesson | 0);
    if (m.cmd === "key") fm1.ex.web_key(m.key >>> 0, m.vel >>> 0, 0);
  },
  process(fm1) {
    const { ex } = fm1, stars = [...new Uint8Array(ex.memory.buffer, ex.web_stars(), 32), ...new Uint8Array(ex.memory.buffer, ex.web_book(), 96)];
    const progress = { stars, lesson: ex.web_lesson(), screen: ex.web_screen() }, now = JSON.stringify(progress);
    if (now !== sent) { sent = now; fm1.port.postMessage({ type: "progress", progress }); }
  },
};
