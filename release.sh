#!/bin/sh
# The firmware file. release.sh 0.2.1: the public one. release.sh 0.2.1 --mine: with your own songs, for your own FM-1 only.
set -e
[ -n "$1" ] || { sed -n 2p "$0"; exit 1; }
cd "$(dirname "$0")"
f=hue1/build/hue1-$1.fwsc
trap 'python3 songs/make.py > /dev/null' EXIT      # your own songs never stay in the sources
python3 songs/make.py $2
./test.sh || { echo "a test failed: no firmware file"; exit 1; }      # (CLAUDE.md: crashes are unacceptable)
rm -f "$f"
for i in 1 2 3 4 5 6 7 8 9 10; do                             # (JieLi's compiler sometimes crashes in the container)
    (cd fm1-base && .venv/bin/python tools/build.py ../hue1 --release "$1") && [ -f "$f" ] && break
done
[ -f "$f" ]
if [ "$2" = --mine ]; then mv "$f" hue1/build/hue1-private.fwsc; f=hue1/build/hue1-private.fwsc; fi
shasum -a 256 "$f"
echo "Now ./stress.sh 60 $f, before anyone gets it."
