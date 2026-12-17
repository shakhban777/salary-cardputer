#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -f "$tmp/compare" "$tmp/rates"; rmdir "$tmp"' EXIT
cxx() {
    "${CXX:-c++}" -std=c++17 -ffp-contract=off -Wall -Wextra -pedantic -Isrc src/salary.cpp "$@"
}
cxx test/compare.cpp -o "$tmp/compare"
node test/parity.cjs "$tmp/compare"
cxx -I.pio/libdeps/cardputer-adv/ArduinoJson/src src/rates.cpp test/rates.cpp -o "$tmp/rates"
"$tmp/rates"
echo "API fixture and invalid response checks passed"
