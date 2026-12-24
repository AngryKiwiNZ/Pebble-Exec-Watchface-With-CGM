#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
sdk=${PEBBLE_SDK_ROOT:-$HOME/.local/share/pebble-sdk/SDKs/4.44}
export PATH="$sdk/toolchain/arm-none-eabi/bin:$PATH" NODE_PATH="$sdk/node_modules" NOCLIMB=1
for action in configure build; do
  "$sdk/.venv/bin/python" "$sdk/sdk-core/pebble/waf" "$action"
done
