# HUE-1: learn music from zero on the M-VAVE FM-1

For someone who has never played, knows no theory, and does not know what a synth is.
By the end they can play tunes, jam, and build their own loop.

## Two parts, one course

| Part | Job | Where |
| --- | --- | --- |
| Learn tab (web) | **Understand.** One big interactive picture per world | `web/` |
| FM-1 tab (web) | **Do.** The real firmware, compiled to WebAssembly, on a drawn FM-1 | `web/` + `hue1/` |
| Firmware | The same lessons on the device. Complete without the web page | `hue1/` |

The emulator is not a mock-up. It runs the same `hue1/*.c` as the device.

## The visual language (never broken, on both surfaces)

- **Colour = which note.** The letter is always printed too, so colour is never the only cue.
- **Height = how high** the note is. **Length = how long.** **Outline = what kind of sound.**

| C | C# | D | D# | E | F | F# | G | G# | A | A# | B |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| FF4D4D | FF7A45 | FF9F2E | FFC233 | FFE14A | 6FE05A | 35D39A | 2ED3D9 | 3FA3FF | 5B7CFF | 8E6BFF | D264FF |

Ground `0B0D1A`, raised `171A2E`, line `2B3052`, text `F4F2FF`, muted `9AA0C6`.
The guide is **Hum**: a round blob with two eyes and a mouth. Hum takes the colour of the last note and sings
(mouth opens) while a note sounds.

## Course: 8 worlds, 4 lessons each (index = world * 4 + n; ids are fixed)

| World | Lessons |
| --- | --- |
| 0 Sound | Wiggle, High and low, Loud and soft, Sound shapes |
| 1 Beat | The pulse, Kick and snare, The grid, Your first beat |
| 2 Notes | Find C, C D E, F G A B, Note hunt |
| 3 Songs | Long and short, Mary's lamb, Ode to Joy, Twinkle |
| 4 Chords | Skip a key, Bright or sad, Four chords, Chords in time |
| 5 Jam | Five safe notes, Copy me, Leave space, Solo |
| 6 Synth | Bend the wave, The ratio, Shape in time, Match the sound |
| 7 Track | Lay the beat, Add bass, Add chords, Add melody |

Stars: finish = 1, 80 % = 2, 95 % = 3. Nothing is locked. The next lesson is marked. No streaks to lose, no timers
that punish a beginner: a wrong note never moves the lesson on and never ends it.

Beside the course: 31 songs (ids 32 and up: listen, waits for you, 60 %, full speed) and 8 mixes (ids 96 and up: drums,
bass, chords, tune, tune with the band, faders). They keep their own stars, so the course's 96 stay reachable. A save
from before them still opens.

## Controls on the FM-1

SELECT moves, PLAY goes, HOME goes back (on a list: the next tab). REC hears it again, OCT jumps. A press always answers: a
button with no job on a screen shows the list of controls. The README has the map (`tools/map.py` draws it).

White keys are also the 16 steps of the beat grid: the FM-1 has exactly 16.

## Interface between page and firmware

The worklet takes `{type:"app", cmd:"goto", lesson:N}` and reports `{progress:{stars:[128], lesson, screen}}` in frame
messages when it changes. Saved objects go to localStorage under `hue1-emu-store`.

## Safety for the device build

- No WiFi code. Bluetooth is off until the player turns it on, and stays off for one start after a crash. Updates go through fm1-base's own loader, unmodified.
- Saves accept both flash chips (Puya `856014`, UC25HQ80 `B36014`). fm1-base refuses to write to any other part.
- Package identity `FM-1_36` + version, free in The Firmware Hub's own checker on 2026-12-22 (`FM-1_17` was in another firmware's range).
