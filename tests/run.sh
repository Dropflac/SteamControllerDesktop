#!/usr/bin/env bash
# Linux, GCC and awk. Run from any directory. Set SANITIZE=1 for ASan + UBSan.
set -euo pipefail
cd "$(dirname "$0")"
src=../src
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
flags=(-std=c11 -O2 -Wall -Wextra -Werror -pedantic -I"$src")
if [[ ${SANITIZE:-0} == 1 ]]; then
    flags+=(-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie)
    # LeakSanitizer cannot inspect processes under some sandbox tracers.
    export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0}
fi
core=("$src/core.c" "$src/gamepad.c" "$src/keys.c" "$src/quick.c")
for suite in quick status updates; do
    gcc "${flags[@]}" "test_$suite.c" "$src/quick.c" -o "$tmp/$suite"
    "$tmp/$suite"
done
for suite in core gamepad; do
    gcc "${flags[@]}" "$src/test_$suite.c" "${core[@]}" -lm -o "$tmp/$suite"
    "$tmp/$suite"
done

# Select three unchanged blocks from the current reader.c. Fail on marker drift.
awk '
  /^#define MAX_SLOTS / || /^static bool send_mouse\(/ || /^static bool suppress\(/ { on=1; starts++ }
  /^static SRWLOCK / || /^static void close_all\(/ || /^static DWORD WINAPI run_reader\(/ { on=0; ends++ }
  on { print }
  END { if (starts!=3 || ends!=3 || on) exit 1 }
' "$src/reader.c" > "$tmp/reader.inc"
gcc "${flags[@]}" -Ireader -I"$tmp" reader/test.c "${core[@]}" -lm -o "$tmp/reader"
"$tmp/reader"

# Real xbus.c and SDK definitions, mocked Win32 calls.
gcc "${flags[@]}" -Wno-unknown-pragmas -Wno-old-style-declaration \
    -Ixcheck -I"$src/vendor" xcheck/test.c "$src/xbus.c" -o "$tmp/xcheck"
"$tmp/xcheck"
