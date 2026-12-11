#!/usr/bin/env bash
# build.sh -- build the firmware for a Cortex-M3 (Task 8, Task 9).
#
# Same strictness as the host build: -std=c89 -pedantic -Wall -Wextra -Werror. That is the
# point of the task -- one core, two targets, one standard.
#
# Usage: bash build.sh <name>        (name is a golden under tests/golden/, or a file path)
set -uo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." || exit 2

if [ $# -ne 1 ]; then
  echo "usage: build.sh <name>" >&2
  exit 2
fi
name="$1"
case "$name" in
  *.hex) hex="$name"; base="$(basename "$name" .hex)" ;;
  *)     hex="tests/golden/${name}.hex"; base="$name" ;;
esac
[ -f "$hex" ] || { echo "build.sh: no such image: $hex" >&2; exit 2; }

# The toolchain comes from the main repo's tools.py (D74). This script lives in the sub-repo,
# so the path is relative to it: two levels up to the sub-repo root, three more to the main repo.
# Resolved from this script's own location, so the caller's cwd does not matter.
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
tools_py="$here/../../../../../../scripts/tools/tools.py"
gcc=""
if [ -f "$tools_py" ]; then
  gcc="$(python3 "$tools_py" path arm-gcc 2>/dev/null)"
fi
# A caller may also point straight at a compiler, which is what a kit would do.
if [ -z "$gcc" ] && [ -n "${ARM_GCC:-}" ]; then
  gcc="$ARM_GCC"
fi
if [ -z "$gcc" ] || [ ! -x "$gcc" ]; then
  echo "build.sh: no ARM compiler. Run, from the main repo:" >&2
  echo "           bash scripts/provision-cross.sh" >&2
  echo "         or set ARM_GCC=/path/to/arm-none-eabi-gcc" >&2
  exit 2
fi
bindir="$(dirname "$gcc")"

out="build/steel"
mkdir -p "$out"

# The image as C, generated into the build tree, never the source tree.
gen="$out/${base}.image.c"
bash ports/arm-cm/none/gnu/hex2c.sh "$hex" > "$gen" || { echo "build.sh: hex2c failed" >&2; exit 1; }

# -ffreestanding: no libc (this toolchain has no libc.a anyway)
# -nostdlib: no start files; start.c is the entry
# -e reset_handler: the vector table's second word is the entry, so the linker must not add one
flags=(-mcpu=cortex-m3 -mthumb -Os -ffreestanding -nostdlib -nostartfiles
       -std=c89 -pedantic -Wall -Wextra -Werror
       -Iinclude -Iports/arm-cm/none/gnu)

"$gcc" "${flags[@]}" \
  src/vm.c src/sched.c src/hal.c src/ring.c \
  ports/arm-cm/none/gnu/plat.c ports/arm-cm/none/gnu/start.c ports/arm-cm/none/gnu/main.c \
  ports/linux/host.c \
  "$gen" \
  -T ports/arm-cm/none/gnu/stm32f103.ld -e reset_handler \
  -o "$out/${base}.elf" || { echo "build.sh: link failed" >&2; exit 1; }

"$bindir/arm-none-eabi-objcopy" -O binary "$out/${base}.elf" "$out/${base}.bin" \
  || { echo "build.sh: objcopy failed" >&2; exit 1; }

echo "ok   $out/${base}.elf"
"$bindir/arm-none-eabi-size" "$out/${base}.elf" | tail -1