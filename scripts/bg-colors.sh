#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
mkdir -p captures/bg
pebble install --emulator gabbro --vnc build/*.pbw
trap 'pebble emu-set-time --emulator gabbro "$(date +%s)"' EXIT
for hour in 12 23; do
  epoch=$(date -u -d "today $hour:00" +%s)
  pebble emu-set-time --emulator gabbro "$epoch"
  values="39 40 100 101 140 141"
  if [ "$hour" = 23 ]; then values=60; fi
  for bg in $values; do
    echo "$hour-$bg"
    pebble send-app-message --emulator gabbro --uint 1=1 "2=$((epoch-120))" 3=4 6=72 7=118 8=2 --bytes "4=$(printf '0000%02x00' "$bg")"
    pebble screenshot --emulator gabbro --no-open "captures/bg/$hour-$bg.png"
  done
done
python3 - <<'PY'
from PIL import Image
for key, expected in [('12-39','red'),('12-40','green'),('12-100','green'),
                      ('12-101','yellow'),('12-140','yellow'),('12-141','red'),
                      ('23-60','red')]:
    digits = Image.open('captures/bg/'+key+'.png').convert('RGB').crop((14,114,96,148))
    n,(r,g,b) = max((n,c) for n,c in digits.getcolors() if max(c)>100)
    assert n>250
    actual = 'red' if r>180 and g<130 else 'green' if g>max(r,b)+45 else 'yellow' if min(r,g)>b+40 and abs(r-g)<40 else 'other'
    assert actual==expected,(key,expected,r,g,b)
    print(key,actual)
PY
