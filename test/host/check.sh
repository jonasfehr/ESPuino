#!/usr/bin/env bash
# Host-side syntax-check for the button-matrix/NeoTrellis modules.
#
# Compiles the feature-related sources with g++ against minimal Arduino/ESP32-stubs
# (test/host/stubs) in every relevant feature-combination. This catches syntax-errors,
# broken #ifdef-structures, missing declarations and new compiler-warnings WITHOUT the
# ESP32-toolchain - it does NOT replace a real `pio run` (no linking, no real libraries).
#
# Usage: ./test/host/check.sh

set -euo pipefail
cd "$(dirname "$0")/../.."

STUBS=test/host/stubs
SOURCES=(src/Port.cpp src/ButtonMatrix.cpp src/Trellis.cpp src/Button.cpp)
# The REAL (vendored) seesaw headers are used; only Arduino/Wire/BusIO/... are stubbed.
GPP=(g++ -std=c++17 -fsyntax-only -Wall -Wextra -Werror -Ilib/Adafruit_seesaw/src -I"$STUBS" -Isrc)

check() {
	echo "== $*"
	"${GPP[@]}" "$@" "${SOURCES[@]}"
}

# expect_error <grep-pattern> <source-file> <defines...>: the compile MUST fail with the given #error
expect_error() {
	local pattern=$1 file=$2 out
	shift 2
	echo "== (must fail: $pattern) $file $*"
	out=$("${GPP[@]}" "$@" "$file" 2>&1 || true)
	if grep -q "$pattern" <<< "$out"; then
		return 0
	fi
	echo "ERROR: expected #error \"$pattern\" did not trigger" >&2
	return 1
}

# HAL 6 = ESPuino complete (PORT_EXPANDER_ENABLE is enforced for HAL 6/7)
check -DHAL=6
check -DHAL=6 -DBUTTON_MATRIX_ENABLE
check -DHAL=6 -DBUTTON_MATRIX_ENABLE -DBUTTON_MATRIX_PCAL9555A
check -DHAL=6 -DNEOTRELLIS_ENABLE
check -DHAL=4 -DNEOTRELLIS_ENABLE # NeoTrellis works without the first port-expander

# The alternative behaviours behind #defines in settings.h have to keep compiling, too (breathing
# instead of random dips, and no ring-fallback for playback started outside the pad). Both are
# switched off in a patched copy of the sources, which exercises the corresponding #else branches.
TMPSRC=$(mktemp -d)
trap 'rm -rf "$TMPSRC"' EXIT
cp -R src "$TMPSRC/src"
sed -i.bak 's|^\([[:space:]]*\)#define NEOTRELLIS_IDLE_DIP|\1//#define NEOTRELLIS_IDLE_DIP|; s|^\([[:space:]]*\)#define NEOTRELLIS_RING_FALLBACK|\1//#define NEOTRELLIS_RING_FALLBACK|' "$TMPSRC/src/settings.h"
echo "== -DHAL=6 -DNEOTRELLIS_ENABLE (idle-pattern: breathing, no ring-fallback)"
g++ -std=c++17 -fsyntax-only -Wall -Wextra -Werror -Ilib/Adafruit_seesaw/src -I"$STUBS" -I"$TMPSRC/src" \
	-DHAL=6 -DNEOTRELLIS_ENABLE "$TMPSRC/src/Trellis.cpp"

# Invalid combinations must be rejected at compile-time
expect_error "mutually exclusive" src/Port.cpp -DHAL=6 -DBUTTON_MATRIX_ENABLE -DBM_INTERRUPT_PIN=5
expect_error "mutually exclusive" src/Trellis.cpp -DHAL=6 -DNEOTRELLIS_ENABLE -DBUTTON_MATRIX_ENABLE
expect_error "requires PORT_EXPANDER_ENABLE" src/Port.cpp -DHAL=4 -DBUTTON_MATRIX_ENABLE

echo
echo "All host syntax-checks passed."
