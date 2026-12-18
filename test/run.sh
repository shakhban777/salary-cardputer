#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -f "$tmp/compare" "$tmp/rates" "$tmp/settings" "$tmp/scan"; rmdir "$tmp"' EXIT
cxx() {
    "${CXX:-c++}" -std=c++17 -ffp-contract=off -Wall -Wextra -pedantic -Isrc src/salary.cpp "$@"
}
cxx test/compare.cpp -o "$tmp/compare"
node test/parity.cjs "$tmp/compare"
cxx -I.pio/libdeps/cardputer-adv/ArduinoJson/src src/rates.cpp test/rates.cpp -o "$tmp/rates"
"$tmp/rates"
echo "API fixture and invalid response checks passed"
cxx -Itest/scan src/scan.cpp test/scan.cpp -o "$tmp/scan"
"$tmp/scan"
echo "Wi-Fi scan and retry checks passed"
if [ -n "${MBEDTLS_DIR:-}" ]; then
    cxx -I"$MBEDTLS_DIR/include" test/settings.cpp "$MBEDTLS_DIR/library/libmbedcrypto.a" -o "$tmp/settings"
    "$tmp/settings"
    echo "Encrypted settings and migration checks passed"
else
    echo "Settings checks skipped. Set MBEDTLS_DIR to a built Mbed TLS 2.28 source tree."
fi
