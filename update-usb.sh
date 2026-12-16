#!/bin/sh
# Update papers3-robot over USB without touching the Matcha slot.
#
# Matcha lives in app0 (0x10000) and papers3-robot in app1 (0x650000),
# so writing only the app image at the app1 offset updates the robot
# in place; otadata keeps pointing at app1 and Matcha stays intact.
# Override ROBOT_OFFSET if the robot ever moves to the other slot.
#
# Usage: ./update-usb.sh [port]   (default /dev/ttyACM0)
# Put the PaperS3 in download mode first (USB connected, hold the power
# button until the rear LED blinks red, then release).
set -eu
cd "$(dirname "$0")"

PORT="${1:-/dev/ttyACM0}"
OFFSET="${ROBOT_OFFSET:-0x650000}"

pio run

if command -v esptool.py >/dev/null 2>&1; then
  ESPTOOL="esptool.py"
elif command -v esptool >/dev/null 2>&1; then
  ESPTOOL="esptool"
elif [ -x "$HOME/.platformio/penv/bin/esptool.py" ]; then
  ESPTOOL="$HOME/.platformio/penv/bin/esptool.py"
else
  ESPTOOL="python3 -m esptool"
fi

# shellcheck disable=SC2086
$ESPTOOL --chip esp32s3 --port "$PORT" --baud 115200 --no-stub \
  --before no_reset --after hard_reset \
  write_flash "$OFFSET" .pio/build/PaperS3/firmware.bin
