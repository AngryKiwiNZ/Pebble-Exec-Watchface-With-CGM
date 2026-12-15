#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p captures
pebble install --emulator gabbro --vnc
for theme in day night; do
  mode=1
  [ "$theme" = day ] || mode=2
  for state in missing fresh stale invalid; do
    case "$state" in missing) id=0;; fresh) id=1;; stale) id=2;; invalid) id=3;; esac
    pebble send-app-message --emulator gabbro --uint "1=$id" "2=$mode" "3=0"
    sleep 1
    pebble screenshot --emulator gabbro --no-open "captures/$theme-$state.png"
  done
done
