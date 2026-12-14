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

say "== leg 5b: linux platform shim (D24)"
if [ -f ports/linux/plat.c ] && [ -f ports/linux/test_plat.c ]; then
  if "$cc_bin" -std=c89 -pedantic -Wall -Wextra -Werror -Iinclude \
       ports/linux/plat.c ports/linux/test_plat.c -o "$build/test_plat" \
     && "$build/test_plat" > "$build/plat.log" 2>&1; then
    leg_ok "linux shim (see $build/plat.log)"
  else
    say "      $(tail -3 "$build/plat.log" 2>/dev/null)"
    leg_red "linux shim"
  fi
else
  say "skip leg 5b (linux shim not landed yet)"
fi

say "== leg 5c: the host over the shim (Task 7; D24)"
if [ -f ports/linux/host.c ] && [ -f ports/linux/host_main.c ] && [ -f include/opendiads_plat.h ]; then
  if "$cc_bin" -std=c89 -pedantic -Wall -Wextra -Werror -Iinclude \
       src/vm.c src/sched.c src/hal.c src/ring.c ports/linux/plat.c \
       ports/linux/host.c ports/linux/host_main.c -o "$build/host" \
     > "$build/host.log" 2>&1; then
    # The assertion is behavioural: run a golden and compare the signals line.
    if [ -f tests/golden/g001_if_while.hex ]; then
      # The shim declares a full 256-slot array (the contract's 8-bit index ceiling), so the
      # assertion is on the LEADING slots the golden actually writes, not on one line.
      if "$build/host" tests/golden/g001_if_while.hex > "$build/host.out" 2>&1 \
         && grep -q '^signals: \[0, 0, 0, 0, 0, 0, 0, 0,' "$build/host.out"; then
        # g003 is the multi-pass proof: 5 after one pass, 10 after two (its own .expected).
        if "$build/host" tests/golden/g003_multi_pass.hex 2 > "$build/host2.out" 2>&1 \
           && grep -q '^signals: \[10,' "$build/host2.out"; then
          leg_ok "host over the shim runs g001 and accumulates g003 over two passes"
        else
          say "      $(tail -2 "$build/host2.out" 2>/dev/null)"
          leg_red "host over the shim (g003 did not accumulate over two passes)"
        fi
      else
        say "      $(tail -2 "$build/host.out" 2>/dev/null)"
        leg_red "host over the shim (wrong signals from g001)"
      fi
      # The corrupt image must be refused with the core's own rule-6 code, which proves the
      # host really goes through odi_vm_load rather than executing bytes blindly.
      if "$build/host" tests/golden/gneg_checksum.hex > "$build/hostneg.out" 2>&1; then
        leg_red "host over the shim (a corrupt image was accepted)"
      elif grep -q '0x86' "$build/hostneg.out"; then
        leg_ok "host over the shim refuses a corrupt image for rule 6"
      else
        say "      $(tail -1 "$build/hostneg.out")"
        leg_red "host over the shim (wrong refusal for a corrupt image)"
      fi
    else
      say "skip leg 5c behaviour (g001 golden missing)"
      leg_ok "host over the shim compiles"
    fi
  else
    say "      $(tail -3 "$build/host.log")"
    leg_red "host over the shim (compile)"
  fi
else
  say "skip leg 5c (host or shim contract not landed yet)"
fi

say "== leg 5: D35 ring (monotonic seq, overwrite counting, tear discard)"
if [ -f src/ring.c ] && [ -f tests/test_ring.c ]; then
  if "$cc_bin" -std=c89 -pedantic -Wall -Wextra -Werror -Iinclude \
       src/ring.c tests/test_ring.c -o "$build/test_ring" && "$build/test_ring" > "$build/ring.log" 2>&1; then
    leg_ok "ring (see $build/ring.log)"
  else
    say "      $(tail -3 "$build/ring.log" 2>/dev/null)"
    leg_red "ring"
  fi
else
  say "skip leg 5 (ring not landed yet)"
fi

# D38's extern "C" promise: the header must actually compile as C++. A C++ compiler is
# not part of the default toolchain; the pixi cxx-spike environment (or any host CXX)
# supplies one. Absent compiler = a LOUD skip with the command that fixes it, never a
# silent green -- an unverified promise that looks verified is the failure mode to avoid.
say "== leg 6: the bare-metal clock does not depend on read frequency (D127)"
if [ -x "ports/arm-cm/none/gnu/run_clock.sh" ]; then
  out="$(bash ports/arm-cm/none/gnu/run_clock.sh 2>&1 | tail -1)"
  case "$out" in
    ok*)   leg_ok "clock (D127): $out" ;;
    skip*) say "skip leg 6: $out" ;;
    *)     leg_red "clock (D127): $out" ;;
  esac
else
  say "skip leg 6 (run_clock.sh not landed yet)"
fi

say "== leg 4: the header compiles as C++ (D38 extern C promise)"
cxx=""
if [ -n "${CXX:-}" ] && command -v "$CXX" > /dev/null 2>&1; then
  cxx="$CXX"
else
  for candidate in x86_64-conda-linux-gnu-g++ g++ c++ clang++; do
    if command -v "$candidate" > /dev/null 2>&1; then
      cxx="$candidate"
      break
    fi
  done
fi
if [ -z "$cxx" ]; then
  say "skip leg 4: no C++ compiler found"
  say "      fix: pixi run -e cxx-spike bash check.sh"
else
  printf '#include "opendiads_bc.h"\nint main(void) { return 0; }\n' > "$build/cxx_probe.cpp"
  for std in c++98 c++17; do
    if "$cxx" -std="$std" -Wall -Wextra -Werror -pedantic -Iinclude \
         -c "$build/cxx_probe.cpp" -o "$build/cxx_probe.o" > "$build/cxx.log" 2>&1; then
      leg_ok "header as $std ($cxx)"
    else
      say "      $(tail -3 "$build/cxx.log")"
      leg_red "header as $std ($cxx)"
    fi
  done
fi

say ""
say "check.sh: ok=$ok fail=$fail"
[ "$fail" -eq 0 ]