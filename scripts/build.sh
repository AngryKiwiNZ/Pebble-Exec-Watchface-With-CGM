#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
pebble sdk activate 4.44
pebble build
