#!/bin/sh
# Kills a running OwnPlayer as real crashes do, and checks that the next start has a report of it, and that
# one that is asked to stop has none. Say which program: package/crash_test.sh ./ownplayer
# It opens windows, so on Linux without a screen: xvfb-run -a package/crash_test.sh ./ownplayer
set -eu
program=$1
work=$(mktemp -d)
running=
trap '[ -z "$running" ] || kill -9 $running 2>/dev/null || true; rm -rf "$work"' EXIT

# Waits until the app in $1 has started, which its log says $2 times.
started() {
    for _ in $(seq 60); do
        [ "$(grep -c 'start: OwnPlayer' "$1/logs/ownplayer.log" 2>/dev/null)" = "$2" ] && sleep 2 && return
        sleep 0.5
    done
    echo "It didn't start"; cat "$1/said.txt"; exit 1
}

# What is to be found in the report, or nothing if there must be none, after ending the app with signal $1.
ends() {
    data=$work/$1; mkdir -p "$data"
    if [ "$1" = trap ]; then export OWNPLAYER_CRASH_TEST=trap; fi
    "$program" --data "$data" --silent >"$data/said.txt" 2>&1 & running=$!
    unset OWNPLAYER_CRASH_TEST
    started "$data" 1
    [ "$1" = trap ] || kill -s "$1" $running
    wait $running 2>/dev/null || true
    "$program" --data "$data" --silent >"$data/said.txt" 2>&1 & running=$!
    started "$data" 2
    kill -9 $running; wait $running 2>/dev/null || true; running=
    found=$(cat "$data"/crashes/[0-9]*.txt 2>/dev/null || true)
    echo "== $1"; echo "$found"
    if [ -z "$2" ]; then [ -z "$found" ] || { echo "$1 must leave no report"; exit 1; }
    else case $found in *"$2"*) ;; *) echo "No report that says $2"; exit 1 ;; esac; fi
}

ends trap crash_on_purpose
for signal in SEGV BUS ILL ABRT; do ends $signal "SIG$signal"; done
ends TERM ""
echo "Every crash was reported"
