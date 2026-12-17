#!/bin/sh
set -eu
cd "$(dirname "$0")"
(cd dist && shasum -a 256 -c Kopeika.sha256)
if [ ! -x .venv/bin/python ]; then
    python3 -m venv .venv
fi
if ! .venv/bin/python -c 'from serial.tools import list_ports' 2>/dev/null; then
    .venv/bin/python -m pip install pyserial==3.5
fi
exec .venv/bin/python install_usb.py "$@"
