#!/bin/sh
# Look for crashes. stress.sh [RUNS] [FILE.fwsc]: random hands on the simulator with memory checks (60 runs), then, with
# FM1_EMU=/path/to/fm1-live (fm1-emu), the real file in the strict emulator, Bluetooth on, on both flash chips.
cd "$(dirname "$0")" || exit 1
N=${1:-60}; F=$2; ROOT=$PWD; export ROOT F
D=$(mktemp -d); export D
trap 'rm -rf "$D"' EXIT
printf '#!/bin/sh\nexec cc -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=undefined -fno-omit-frame-pointer "$@"\n' > "$D/cc"
chmod +x "$D/cc"
rm -f hue1/build/host/hue1_host
(cd fm1-base && CC="$D/cc" .venv/bin/python tools/build.py ../hue1 --host) > "$D/build.log" 2>&1
[ -x hue1/build/host/hue1_host ] || { tail -20 "$D/build.log"; exit 1; }
mv hue1/build/host/hue1_host "$D/sim"

cat > "$D/sim.sh" <<'S'
d="$D/s$1"; mkdir -p "$d"
{ printf 'wait 1500\njunk %s\nreboot\nwait 1500\ntap GLO\ntap GLO\ntap PLAY\nusbh plug Keys\nwait 400\n' "$1"
  printf 'monkey %s 60000\nflash_fail 1\nusbh unplug\nmonkey 1%s 40000\nflash_fail 0\nreboot\nwait 1500\n' "$1" "$1"
  printf 'junk 0\nreboot\nwait 1500\ntap GLO\ntap GLO\nturn SELECT 1\ntap PLAY\nbta add Buds\nbta add B\377x~%%s\nwait 1500\n'
  printf 'ble connect\nturn SELECT 1\ntap PLAY\nmonkey 2%s 80000\nbta drop Buds\nble disconnect\nmonkey 3%s 60000\n' "$1" "$1"; } > "$d/t.txt"
ASAN_OPTIONS=detect_leaks=0 "$D/sim" "$d/t.txt" "$d" > "$d/log" 2>&1 && echo ok ||
    echo "BAD run $1: $(grep -m1 -E 'runtime error|ERROR|FAIL' "$d/log" | cut -c1-160)"
S
echo "simulator, $N runs:"
seq 1 "$N" | xargs -P 10 -I{} sh "$D/sim.sh" {} | sort | uniq -c | tee "$D/r1"
grep -q BAD "$D/r1" && exit 1
[ -n "$F" ] || { echo "no .fwsc given: the real file was NOT tested"; exit 0; }
[ -x "$FM1_EMU" ] || { echo "FM1_EMU is not set: the real file was NOT tested"; exit 1; }
F=$(cd "$(dirname "$F")" && pwd)/$(basename "$F")
echo "$(basename "$F") in the emulator, 40 runs:"
seq 1 40 | xargs -P 10 -I{} python3 "$ROOT/tools/emurun.py" "$F" {} | sort | uniq -c | tee "$D/r2"
! grep -qv ' ok$' "$D/r2"
