# HUE-1: learn music from zero on the FM-1

A firmware for the M-VAVE FM-1 that teaches music to someone who has never played, knows no theory and doesn't know
what a synth is. **Every note has its own colour**, on the screen and in every lesson. Follow the colours and you are
playing.

![A lesson, a song, a mix and the stars at the end, from the firmware's own screens](docs/hero.gif)

> **Beta.** 0.2.1 runs on a real FM-1, installed over the stock V15 firmware: screen, sound, keys, knobs and saved stars
> all work. Installing another firmware over it, and HUE-1 over another firmware, work too. That is one unit so far. Any
> firmware install can, in the worst case, leave an FM-1 that doesn't start. Make a full backup first and read [INSTALL.md](INSTALL.md).

**[Try it in your browser](https://ghaliela.github.io/hue-1/)**: the full course and this firmware on a drawn FM-1. No FM-1 needed.

## What's in it

**32 lessons in 8 worlds.** Sound, Beat, Notes, Songs, Chords, Jam, Synth, Track. The last one ends with a loop of your
own. Each takes a minute or two and gives up to three stars. Nothing is locked, and a wrong note never ends a lesson.

**31 songs to learn.** Each starts with a sound that suits it. Listen, play it with the tune waiting for you, then slowly in time, then at full speed.

| Level | Songs |
| --- | --- |
| Easy | Mary's Lamb, Frère Jacques, Au clair de la lune, Twinkle, Ode to Joy, Jingle Bells, Happy Birthday, When the Saints, Amazing Grace, Silent Night, Auld Lang Syne, Aura Lee, Brahms' Lullaby, Canon, Largo, Morning Mood, Spring, William Tell, Swan Lake, Scarborough Fair, Sakura, Carol of the Bells |
| Medium | Minuet in G, Night Music, Can-Can, Greensleeves, Korobeiniki, Bella ciao |
| Hard | Mountain King, The Entertainer, Für Elise |

**8 full mixes to build.** Copy the drums, copy the bass, play the chords, play the tune, then balance the
four with the knobs: *Ode to Joy* as house, *Largo* as lo-fi, *Sakura* as chill, *Swan Lake* as boom bap, *Korobeiniki*
as techno, *Für Elise* as trap, *Mountain King* as drum & bass, and *Night Bus*, an original eurodance tune.

![48 screens of the firmware](docs/screens.png)

## Install

This page describes 0.4.0, a test version. 0.3.2, without Bluetooth, is being tried on a real FM-1 before its release. The released version is 0.2.1: it has
the same lessons, songs and mixes, but no presets, MIDI keyboard, tabs, help or battery level, and SEQ and ARP open the songs and mixes.

> **Known problem in 0.2.1:** changing screens with a button can crash it, at random. It shows a red screen and restarts by itself. Fixed in 0.3.2.

Download `hue1-0.2.1.fwsc` from the [releases](https://github.com/ghaliela/hue-1/releases) and follow
[INSTALL.md](INSTALL.md). What changed in each version is in [CHANGELOG.md](CHANGELOG.md). The guide covers the backup, the install and the way back to the original firmware.

HUE-1 replaces the firmware on the FM-1 and doesn't read other firmwares' projects or sounds.

## The map

[![Every path through HUE-1: HOME steps from Lessons to Songs to Mixes; PLAY goes into one and through its parts to the stars; HOME goes back](docs/map.png)](docs/map.png)

Three controls do nearly everything:

| Control | What it does, on every screen |
| --- | --- |
| **SELECT** | move |
| **PLAY** | go |
| **HOME** | back. On a list, the next tab: Lessons, Songs, Mixes |

The rest is there when you want it:

| Control | What it does |
| --- | --- |
| REC | hear it again. In a list, hear a song or mix before you pick it |
| OCT− / OCT+ | jump: a world on the lesson map, five songs in a list, a part inside a lesson, song or mix |
| PRESETS | change the sound: 16 of them, from piano to brass |
| SEL | back to the song's own sound |
| SAVE | make the sound you hear the song's own |
| KNOB1 to KNOB4 | whatever the screen labels them. In a song: KNOB1 the speed, KNOB2 one part to repeat (practice like this is not scored), KNOB4 falling notes or real ones on a staff |
| GLO | the list of controls. Any button with no job on a screen shows it too. GLO again: the Connect screen |

SEQ and ARP are shortcuts to Songs and Mixes. The battery is at the top of the three lists and of the GLO screen: one to three
bars, red when nearly empty, a bolt on USB power.

## Play on a full-size keyboard

Connect a MIDI keyboard and every lesson and song works from it. The screen then shows a piano with the next key lit, and
the right note counts in any octave.

- **MIDI IN jack** (3.5 mm): always on. Plug it in and play.
- **USB keyboard:** press GLO twice, then PLAY on *USB keyboard*. The FM-1's USB port gives no power, so the keyboard needs a
  powered USB hub or adapter. While this is on, the FM-1 doesn't talk to a computer. Switching it off and on again undoes it.

Play one key on it and every song gets three more parts, for **both hands**: the left hand's chords alone, both hands
waiting for you, then both slowly in time. KNOB3 makes the left hand one note instead of a chord. The chords are worked out from the tune.

## Bluetooth

Not tried on a real FM-1 yet. It is off until you turn it on: press GLO twice, SELECT *Bluetooth*, PLAY.

- **A computer (MIDI):** it finds the FM-1 under the name "FM-1". On a Mac: Audio MIDI Setup, Window, Show MIDI Studio, the
  Bluetooth button, Connect. Notes from the computer play HUE-1 and its lessons, and the FM-1's keys play the computer.
- **Headphones or a speaker:** put them in pairing mode, press REC to look, SELECT them, PLAY. The FM-1's own sound goes silent.
  Every Bluetooth headphone plays late (0.1 to 0.35 s), so this is for listening. For playing, use a cable. While they
  play, the Connect screen has a beat: turn KNOB1 until the dot is on it, and the picture and the scoring wait for the sound.

## Add your own songs

The built-in tunes are all in the public domain. For any other song, use a MIDI file you have. With 0.5.0 or newer, plug the FM-1
in and open **[the page](https://ghaliela.github.io/hue-1/#own)** in Chrome or Edge: pick the file, hear it, send it. Eight songs fit.

Or build them into your own firmware file:

```bash
python3 songs/make.py --add song.mid "Song title" "Who, when"
```

Then `./release.sh 0.2.1 --mine` builds `hue1/build/hue1-private.fwsc`, with your song in the list and the same four steps.
That file is for your own FM-1: don't share it if a song is under copyright. Your songs stay in `songs/private/`, which
git ignores, and every other build leaves them out.

## The page

The same course runs in a browser: a Learn tab with one big picture for each world, and an FM-1 tab with this firmware,
compiled to WebAssembly, on a drawn FM-1.

| Learn | FM-1 |
| --- | --- |
| ![The Songs world: coloured notes fall onto a keyboard](docs/learn.jpg) | ![A mix on the drawn FM-1](docs/fm1-tab.jpg) |

## Build it

```bash
git clone --recursive https://github.com/ghaliela/hue-1
```

Set up [fm1-base](https://github.com/charlesvestal/fm1-base)'s tools as its README says (inside `fm1-base/`), then:

| Command | Result |
| --- | --- |
| `./test.sh` | builds the simulator, plays every lesson, song and mix through, then presses everything at random over damaged saves |
| `./stress.sh 60 FILE.fwsc` | looks for crashes: random hands with memory checks, then the real file in the strict emulator (`FM1_EMU`: the path of fm1-emu's `fm1-live`) |
| `./web/build.sh` | the page, in `dist/` (needs Docker, for Emscripten) |
| `./release.sh 0.2.1` | the firmware, `hue1/build/hue1-0.2.1.fwsc` |
| `python3 songs/make.py` | `hue1/songs.h` from `songs/songs.txt` |

The lessons are data in [`hue1/course.h`](hue1/course.h), the mixes in [`hue1/mixes.h`](hue1/mixes.h). [DESIGN.md](DESIGN.md) explains the choices.

## Thanks

HUE-1 stands on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal and its contributors. Parts and
licences are in [NOTICE.md](NOTICE.md). HUE-1 is MPL-2.0, and is not made or approved by M-VAVE.
