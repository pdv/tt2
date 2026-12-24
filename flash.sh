#!/usr/bin/env bash
#
# Flash a firmware image to the AT32UC3B0512 over USB DFU.
#
# Runs on the HOST (needs `dfu-programmer`; Docker has no USB passthrough).
# Put the module in bootloader mode first: hold the front button during power-on.
#
# Usage: ./flash.sh [path-to-hex]   (defaults to build/tt2.hex)
set -euo pipefail

HEX="${1:-build/tt2.hex}"
PART=at32uc3b0512

if [[ ! -f "$HEX" ]]; then
    echo "error: $HEX not found — run './firmware.sh' first" >&2
    exit 1
fi

dfu-programmer "$PART" erase
dfu-programmer "$PART" flash "$HEX" --suppress-bootloader-mem
dfu-programmer "$PART" start
