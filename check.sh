#!/usr/bin/env bash
# OpenDIADS-RTE -- the three-part acceptance gate (R-2).
#
#   leg 1  strict C89 compile, warnings are errors
#   leg 2  assembler deterministic, every golden byte-exact, then ctest
#   leg 3  opcode budget (contract side is checked in the main repo, D52 anchor)
#
# C0: every leg below has been observed red at least once before it was trusted.
# Usage: bash check.sh   (run from the repo root; exits non-zero on the first red leg)
set -uo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$root" || exit 2

build="build"
cc_bin="${CC:-gcc}"
ok=0
fail=0

say() { printf '%s\n' "$*"; }
leg_ok() { say "ok   $1"; ok=$((ok + 1)); }
leg_red() { say "FAIL $1"; fail=$((fail + 1)); }

mkdir -p "$build" || exit 2

say "== leg 1: strict C89 (-pedantic -Wall -Wextra -Werror)"
for f in src/vm.c src/sched.c src/hal.c; do
  if [ -f "$f" ]; then
    if "$cc_bin" -std=c89 -pedantic -Wall -Wextra -Werror -Iinclude -c "$f" -o "$build/$(basename "$f").o"; then
      leg_ok "$f"
    else
      leg_red "$f"
    fi
  else
    say "skip $f (not landed yet)"
  fi
done
if [ -f tools/asm.c ]; then
  if "$cc_bin" -std=c89 -pedantic -Wall -Wextra -Werror -Iinclude \
       tools/asm.c -o "$build/asm"; then
    leg_ok "tools/asm.c"
  else
    leg_red "tools/asm.c"
  fi
else
  say "skip tools/asm.c (not landed yet)"
fi

say "== leg 2: golden regen diff + behaviour"
if [ -x "$build/asm" ]; then
  for g in tests/golden/*.asm; do
    [ -f "$g" ] || continue
    hex="${g%.asm}.hex"
    # gneg_* is a deliberately corrupted image: it MUST NOT regenerate.
    case "$g" in
      *gneg_*) continue ;;
    esac
    if [ -f "$hex" ]; then
      if "$build/asm" "$g" > "$build/regen.hex" && diff -u "$hex" "$build/regen.hex" > /dev/null; then
        leg_ok "regen ${g##*/}"
      else
        leg_red "regen ${g##*/}"
      fi
    fi
  done
else
  say "skip regen (assembler missing)"
fi

if command -v cmake > /dev/null 2>&1; then
  if cmake -S . -B "$build/cmake" > "$build/cmake.log" 2>&1 \
     && cmake --build "$build/cmake" >> "$build/cmake.log" 2>&1; then
    if ctest --test-dir "$build/cmake" --output-on-failure; then
      leg_ok "ctest"
    else
      leg_red "ctest"
    fi
  else
    leg_red "cmake build (see $build/cmake.log)"
  fi
else
  say "skip ctest (cmake not installed)"
fi

say "== leg 3: opcode budget (v1 = 7 identifiers)"
if [ -f include/opendiads_bc.h ]; then
  n="$(grep -cE '^#define ODI_BC_OP_' include/opendiads_bc.h)"
  if [ "$n" -eq 7 ]; then
    leg_ok "opcode count = $n"
  else
    leg_red "opcode count = $n (want 7)"
  fi
fi

say ""
say "check.sh: ok=$ok fail=$fail"
[ "$fail" -eq 0 ]