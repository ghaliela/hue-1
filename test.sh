#!/bin/sh
# Build the simulator and play every lesson, song and mix through (all scripts at once);
# fails if one cannot be finished or a save is lost.
cd "$(dirname "$0")/fm1-base" || exit 1
B=../hue1/build/host
rm -f $B/hue1_host
.venv/bin/python tools/build.py ../hue1 --host > ../hue1/build/host.log 2>&1
grep -E 'hue1/[a-z]*\.[ch]:.*(warning|error)' ../hue1/build/host.log
[ -x $B/hue1_host ] || { echo "the simulator did not build"; exit 1; }
if command -v node > /dev/null; then node ../tools/songs_test.mjs || exit 1; fi     # (it also writes tests/usong.txt)
pids=""
for t in ../hue1/tests/*.txt; do
    n=$(basename "$t" .txt)
    rm -rf "$B/t_$n"; mkdir -p "$B/t_$n"
    $B/hue1_host "$t" "$B/t_$n" > "$B/t_$n/log.txt" 2>&1 &
    pids="$pids $!:$n"
done
bad=0
for p in $pids; do
    n=${p#*:}
    if wait "${p%%:*}"; then echo "ok   $n: $(grep -cE '^  lesson' "$B/t_$n/log.txt") played"
    else echo "FAIL $n"; grep -E 'FAIL|STUCK|too long' "$B/t_$n/log.txt"; bad=1; fi
done
[ $bad = 0 ] && echo "all passed"
exit $bad
