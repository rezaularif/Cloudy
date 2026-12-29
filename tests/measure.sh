#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
bin="${1:-build/Cloudy.app/Contents/MacOS/Cloudy}"
tag="${2:-current}"
case "$tag" in ""|*[!a-zA-Z0-9_-]*) exit 2;; esac
mkdir -p build/profiling
xcrun clang -fobjc-arc tests/WindowProbe.m -framework AppKit -framework ApplicationServices -o build/profiling/window-probe
"$bin" --preview >"build/profiling/$tag.log" 2>&1 &
pid=$!
trap 'kill -TERM "$pid" 2>/dev/null || true' EXIT
sleep 2
build/profiling/window-probe "$pid"
sleep 6
build/profiling/window-probe "$pid" --visible
ps -p "$pid" -o pid,rss,time,etime
vmmap -summary "$pid" > "build/profiling/$tag-vm.txt"
grep 'Physical footprint' "build/profiling/$tag-vm.txt"
sample "$pid" 2 10 -file "build/profiling/$tag-sample.txt" 2>&1 | tail -1
grep -m1 'mach_msg2_trap' "build/profiling/$tag-sample.txt" || true
sleep 4
build/profiling/window-probe "$pid" --visible
ps -p "$pid" -o pid,rss,time,etime
vmmap -summary "$pid" | grep 'Physical footprint'
if [ "${NAVIGATE:-0}" = 1 ]; then
    for button in 'All metrics' Dashboard 'Activity history' Dashboard Paid; do
        build/profiling/window-probe "$pid"
        echo "$button"
        build/profiling/window-probe "$pid" "$button"
        sleep .5
        build/profiling/window-probe "$pid" --visible
        vmmap -summary "$pid" | grep 'Physical footprint'
    done
    sleep 7
    build/profiling/window-probe "$pid" --visible
    printf 'Settled after navigation\n'
    vmmap -summary "$pid" | grep 'Physical footprint'
    build/profiling/window-probe "$pid" --dismiss
    printf 'Panel closed, menu bar still running\n'
    for delay in 3 5; do
        sleep "$delay"
        build/profiling/window-probe "$pid" --hidden
        ps -p "$pid" -o pid,rss,time,etime
        vmmap -summary "$pid" | grep 'Physical footprint'
    done
fi
