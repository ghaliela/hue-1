#!/bin/sh
# The page with the firmware inside, ready to serve or publish: ../dist (public songs only)
set -e
cd "$(dirname "$0")/.."
mkdir -p dist
python3 songs/make.py --js dist/songs.js          # first: it also takes your own songs out of the sources
cd fm1-base
PATH="$PWD/../tools:$PATH" .venv/bin/python tools/build.py ../hue1 --web > ../hue1/build/web.log 2>&1 || { tail -20 ../hue1/build/web.log; exit 1; }
cd ..
cp web/index.html web/learn.js web/device.js web/songs-usb.js web/send.js fm1-base/web/fm1panel.js hue1/build/emu/app.wasm dist/
cat web/hue.worklet.js hue1/build/emu/worklet.js > dist/worklet.js
ls -l dist
