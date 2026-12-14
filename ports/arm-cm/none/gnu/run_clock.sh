#!/usr/bin/env bash
# run_clock.sh -- prove the bare-metal clock does not depend on how often it is read (D127).
#
# Builds clock_main.c, runs it under Renode for long enough to pass the old 233 ms limit many
# times over, and checks the elapsed time the firmware reports. The old clock reported a loss
# on any gap over 233 ms; the new one must report the true elapsed time within a tolerance.
#
# Usage: bash ports/arm-cm/none/gnu/run_clock.sh
set -uo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
sub_repo="$(cd "$here/../../../.." && pwd)"
cd "$sub_repo" || exit 2

renode="$(python3 "$here/../../../../../../scripts/tools/tools.py" path renode 2>/dev/null)"
if [ -z "$renode" ] || [ ! -x "$renode" ]; then
  echo "skip clock (Renode is not installed; run: bash scripts/provision-cross.sh)"
  exit 0
fi
gcc="$(python3 "$here/../../../../../../scripts/tools/tools.py" path arm-gcc 2>/dev/null)"
if [ -z "$gcc" ] || [ ! -x "$gcc" ]; then
  echo "skip clock (no ARM compiler; run: bash scripts/provision-cross.sh)"
  exit 0
fi
bindir="$(dirname "$gcc")"
out="build/steel"
mkdir -p "$out"

flags=(-mcpu=cortex-m3 -mthumb -Os -ffreestanding -nostdlib -nostartfiles
       -std=c89 -pedantic -Wall -Wextra -Werror -Iinclude -Iports/arm-cm/none/gnu)
"$gcc" "${flags[@]}" ports/arm-cm/none/gnu/plat.c ports/arm-cm/none/gnu/start.c \
  ports/arm-cm/none/gnu/clock_main.c -T ports/arm-cm/none/gnu/stm32f103.ld -e reset_handler \
  -o "$out/clock.elf" || { echo "FAIL clock: build failed"; exit 1; }

log="$(mktemp)"; resc="$(mktemp --suffix=.resc)"
trap 'rm -f "$log" "$resc"' EXIT
cat > "$resc" <<EOF
using sysbus
mach create
machine LoadPlatformDescription @platforms/cpus/stm32f103.repl
sysbus LoadELF @$sub_repo/$out/clock.elf
emulation RunFor "2"
echo "RESULT"
sysbus ReadDoubleWord 0x20004F00
sysbus ReadDoubleWord 0x20004F04
sysbus ReadDoubleWord 0x20004F08
sysbus ReadDoubleWord 0x20004F0C
echo "DONE"
quit
EOF

if ! ( cd "$(dirname "$renode")" && timeout 540 ./renode --disable-gui --console "$resc" ) > "$log" 2>&1; then
  echo "FAIL clock: renode exited non-zero"; tail -8 "$log"; exit 1
fi
mapfile -t got < <(tr -d '\r' < "$log" | awk '/^RESULT$/{on=1;next} /^DONE$/{on=0} on && /^0x[0-9a-fA-F]+$/{print}')
if [ "${#got[@]}" -lt 4 ]; then
  echo "FAIL clock: the result window has ${#got[@]} words, expected 4"; tail -10 "$log"; exit 1
fi
elapsed=$((got[0])); marker=$((got[1])); ticks=$((got[2])); bad=$((got[3]))
if [ "$marker" -ne $((0xA5A5A5A5)) ]; then
  echo "FAIL clock: the firmware did not reach its end (marker 0x$(printf '%x' "$marker"))"; exit 1

fi
# 1500 handler ticks of 1 ms = 1500000 us. The clock is read a few instructions after the last tick, so
# the elapsed time is 1500000 plus a sub-millisecond fraction; allow 2 ms. Renode's ReadWord is 16 bits
# on this platform, so the script reads ReadDoubleWord, which is Renode's name for a 32-bit word.
if [ "$ticks" -ne 1500 ] || [ "$bad" -ne 0 ]; then
  echo "FAIL clock: ${ticks} ticks counted, ${bad} invariant violations (D127)"; exit 1
fi
if [ "$elapsed" -lt 1500000 ] || [ "$elapsed" -gt 1502000 ]; then
  echo "FAIL clock: ${elapsed} us elapsed for 1500 ticks, expected 1500000 (D127)"; exit 1
fi
echo "ok   clock: ${elapsed} us elapsed for 1500 ticks, 0 invariant violations (D127)"
