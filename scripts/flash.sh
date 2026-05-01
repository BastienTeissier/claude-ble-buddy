#!/usr/bin/env bash
# Auto-detect the ESP32 serial port and flash. Honours $SERIAL_PORT if set.
# Picks the first matching device — if you have multiple boards plugged in,
# set SERIAL_PORT explicitly.
set -euo pipefail

cd "$(dirname "$0")/.."

PORT="${SERIAL_PORT:-}"
if [[ -z "${PORT}" ]]; then
  for candidate in /dev/cu.usbserial-* /dev/cu.usbmodem* /dev/cu.SLAB_USBtoUART; do
    [[ -e "${candidate}" ]] || continue
    PORT="${candidate}"
    break
  done
fi

if [[ -z "${PORT}" ]]; then
  echo "flash.sh: no ESP32 serial device found." >&2
  echo "Plug in the board, or set SERIAL_PORT=/dev/cu.usbserial-XXXX." >&2
  exit 1
fi

echo "flash.sh: flashing via ${PORT}"
cd firmware
exec uv run pio run -e esp32-1732s019 -t upload --upload-port "${PORT}"
