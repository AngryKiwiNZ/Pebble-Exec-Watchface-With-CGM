#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
mkdir -p captures
pebble install --emulator gabbro --vnc build/*.pbw
for theme in day night; do
  hour=12
  [ "$theme" = day ] || hour=23
  epoch=$(date -u -d "2026-12-24 $hour:00" +%s)
  pebble emu-set-time --emulator gabbro "$epoch"
  count=2481
  packet=1
  if [ "$theme" = night ]; then count=12345; packet=8; fi
  pebble emu-steps --emulator gabbro "$count"
  read -ra status <<< "$(node scripts/status-test.js "$packet")"
  mapfile -t packets < <(node scripts/test.js build/pebble-js-app.js "$epoch")
  for state in fresh stale missing invalid; do
    case "$state" in
      fresh) args=${packets[0]};;
      stale) args=${packets[1]};;
      missing) args='--uint 1=0';;
      invalid) args='--uint 1=1 2=1798113600 3=1 --bytes 4=00000000';;
    esac
    echo "$theme-$state"
    read -ra fields <<< "$args"
    pebble send-app-message --emulator gabbro "${fields[@]}"
    if [ "$state" = fresh ]; then
      pebble send-app-message --emulator gabbro --uint "${status[@]}"
    fi
    sleep 1
    pebble screenshot --emulator gabbro --no-open "captures/$theme-$state.png"
  done
done
pebble emu-set-time --emulator gabbro "$(date +%s)"
