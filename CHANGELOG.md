# Versions

Each version is a tag and a [release](https://github.com/ghaliela/hue-1/releases) with its own firmware file. Old ones stay available.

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
