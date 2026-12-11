#!/usr/bin/env bash
# run_steel.sh -- run a firmware under Renode and check its result window (Task 8, Task 10).
#
# Reads the window `ports/arm-cm/none/gnu/main.c` writes: signals 0..7 then a status word. The
# expected signals come on the command line, so one script serves any golden.
#
# Renode's robot test runner is NOT used: it needs robotframework, psutil, telnetlib3 and
# pyyaml, and this check needs eight words of RAM. Plain monitor commands do that.
#
# Usage: bash ports/arm-cm/none/gnu/run_steel.sh <name> <s0> [<s1> ...]
#        e.g. bash ports/arm-cm/none/gnu/run_steel.sh g003_multi_pass 10 0 0 0
set -uo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
sub_repo="$(cd "$here/../../../.." && pwd)"
cd "$sub_repo" || exit 2

if [ $# -lt 2 ]; then
  echo "usage: run_steel.sh <name> <expected s0> [<expected s1> ...]" >&2
  exit 2
fi
name="$1"; shift

renode="$(python3 "$here/../../../../../../scripts/tools/tools.py" path renode 2>/dev/null)"
if [ -z "$renode" ] || [ ! -x "$renode" ]; then
  echo "skip steel (Renode is not installed; run: bash scripts/provision-cross.sh)"
  exit 0
fi

elf="$sub_repo/build/steel/${name}.elf"
[ -f "$elf" ] || { echo "FAIL steel ${name}: no build; run: bash ports/arm-cm/none/gnu/build.sh ${name}" >&2; exit 1; }

log="$(mktemp)"; resc="$(mktemp --suffix=.resc)"
trap 'rm -f "$log" "$resc"' EXIT

# The resc takes the ELF as a variable; a one-line prepend is clearer than editing the script.
# The resc carries the placeholder @ELF_PATH@; substitute it with plain text replacement, so
# no shell or Renode variable syntax is involved (both mangled the path in earlier attempts).
sed "s|@ELF_PATH@|@${elf}|" "$here/renode/steel_run.resc" > "$resc"

if ! ( cd "$(dirname "$renode")" && timeout 180 ./renode --disable-gui --console "$resc" ) > "$log" 2>&1; then
  echo "FAIL steel ${name}: renode exited non-zero"
  tail -8 "$log"
  exit 1
fi

# The window: the hex words between RESULT and DONE.
# Renode writes CRLF line endings (measured: CR CR LF), so a trailing CR
# would defeat every anchored match. Strip it rather than teach every
# pattern about it.
mapfile -t got < <(tr -d '\r' < "$log" \
  | awk '/^RESULT$/{on=1;next} /^DONE$/{on=0} on && /^0x[0-9a-fA-F]+$/{print}')

if [ "${#got[@]}" -lt 9 ]; then
  echo "FAIL steel ${name}: the result window has ${#got[@]} words, expected 9"
  tail -10 "$log"
  exit 1
fi

status=$((got[8]))
if [ "$status" -ne 0 ]; then
  echo "FAIL steel ${name}: host_run_image returned status 0x$(printf '%x' "$status")"
  exit 1
fi

rc=0; i=0
for want in "$@"; do
  have=$((got[i]))
  if [ "$have" -ne "$want" ]; then
    echo "FAIL steel ${name}: signal ${i} is ${have}, expected ${want}"
    rc=1
  fi
  i=$((i + 1))
done

[ "$rc" -eq 0 ] && echo "ok   steel ${name}: ${i} signals agree on x86 and arm"
exit "$rc"
