# Versions

Each version is a tag and a [release](https://github.com/ghaliela/hue-1/releases) with its own firmware file. Old ones stay available.

## 0.5.0 (test version, not released)

- **Your own songs over USB.** On [the page](https://ghaliela.github.io/hue-1/#own), pick a MIDI file: it finds the tune, works out chords for the left hand, and sends both. Up to eight songs, each up to 250 notes. No new firmware to build. The file never leaves your computer.
- **Real notes.** KNOB4 in a song swaps the falling notes for a staff. The notes keep their colours. The key's light waits until you are stuck or press a wrong one, so you really read.
- **Both hands**, on a MIDI keyboard: every song gets three more parts. The left hand alone, both hands waiting for you, then both slowly in time. KNOB3 swaps whole chords for one note.
- Songs sent over USB are kept in a part of the flash HUE-1 did not use before (0xD8000 to 0xDBFFF). Nothing is written there until you send one.

## 0.4.0 (test version, not released: Bluetooth has not been tried on a real FM-1 with HUE-1)

- **A Connect screen**: press GLO twice. The USB keyboard switch moved there from the help screen.
- **Bluetooth MIDI with a computer**, both ways: its notes play HUE-1, and the FM-1's keys play it. The keys go out over the USB cable too.
- **Bluetooth headphones and speakers**, for listening. They play late; the picture and the timing of the lessons wait for them.
- Bluetooth is off until you turn it on.
- **Practise a song your way**: KNOB1 sets the speed, 40 to 120 %, and KNOB2 picks one part, which comes again until you go on. Practice is not scored.
- Some earbuds (a Soundcore Liberty 5) connected and stayed silent: they take only the smallest Bluetooth packets. The fix is in
  `patches/fm1-base-dm1.patch`, not tried on a real FM-1 yet and not applied by the build: `git -C fm1-base apply ../patches/fm1-base-dm1.patch`.
- `./stress.sh` looks for crashes, and `./release.sh` builds nothing if a test fails.

## 0.3.2 (not released yet: being tried on a real FM-1)

- **Simpler controls.** Lessons, Songs and Mixes are three tabs, and HOME steps through them. OCT jumps to another part of
  a song. A button with no job shows the list of controls. SELECT works wherever KNOB1 picks something.
- **16 sounds** on the PRESETS knob. Every song starts with its own; SEL goes back to it, SAVE changes it.
- **MIDI keyboards**, at the MIDI IN jack or on the USB port.
- **The battery level**, at the top of the lists and of the help screen.
- **Fixed: a crash.** A button pressed while a list was being drawn could restart the FM-1. 0.2.0 and 0.2.1 have it too.
- Fixed: a track edit, the last note of a melody or a sound picked on the lesson map could be lost when the power went off soon after.
- Fixed: notes from a MIDI keyboard could stay stuck after a cable was pulled or a burst of notes. The highest notes had a wrong pitch.
- The flash is written only when something changed.
- 0.3.0 and 0.3.1 were never released.
- Stars and tracks from older versions are kept. Going back to an older version loses them.

## 0.2.1 (2026-12-22)

- New package identity, `FM-1_36`: the old one was inside the range of another firmware on The Firmware Hub.
- The page is [online](https://ghaliela.github.io/hue-1/).

## 0.2.0 (2026-12-22)

- Lessons, songs, mixes and sounds are the same as in 0.9 beta; the version number and the build are what changed.
- Your own songs are now opt-in: only `./release.sh VERSION --mine` puts them in a firmware file. Every other build,
  the page included, leaves them out.
- `release.sh` builds the firmware file.

## 0.9 beta (2026-12-22)

The first public file, numbered before the version scheme was settled. **0.2.0 is newer and replaces it.**

- 32 lessons in 8 worlds, 31 songs to learn (SEQ) and 8 full mixes to build (ARP).
