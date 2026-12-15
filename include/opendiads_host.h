/* OpenDIADS-RTE -- the host's contract with its callers.
 *
 * Separate from `opendiads_plat.h` on purpose: the shim contract is what a PLATFORM supplies,
 * this is what a HOST supplies. A bare-metal `main` includes this; a Linux `main` includes this;
 * the shims never do.
 *
 * WHAT A HOST MUST DO (D125). The duties the rulings give the host, in one place, so a new port
 * does not have to collect them from six ledger entries:
 *   1. load        hand the image to `odi_vm_load` with a zeroed signal array and a zeroed
 *                  register block (D87, D99 item 4)
 *   2. every tick  copy the signal array into the input snapshot before the tick runs, and
 *                  keep ONE snapshot per tick (D93 item 3, D117)
 *   3. every tick  pace the ticks: keep a scheduled start, advance it by one tick length per
 *                  tick, and count a late tick (D109)
 *   4. every tick  apply the force marks before the tick: a marked signal holds its forced
 *                  value (D118 item 2)
 *   5. never       write a task's EXECUTION STATE between a load and the end of its pass:
 *                  pc, flags, reg, halted, err and the code and signal pointers are the
 *                  task's. The host's own CONTROL FACE is not under this rule: pause and
 *                  the breakpoint table are written by the host, by design, while a pass is
 *                  unfinished (D36, D95 item 4, D118 item 2)
 *   6. on a stop   hold every output WITHOUT a force mark at zero; a forced signal keeps its
 *                  forced value through the stop and the reload; the hold time is the port's
 *                  (D86, D119 item 6, D130)
 *   7. on a stop   never restart the runtime; reload only on an explicit request (D120)
 *   8. at power-up load the boot image (the last image loaded successfully) and start it; the
 *                  storage is the port's and is owed with the first real hardware port (D138)
 * The core never does any of these. A host that skips one gets no error: a skipped snapshot
 * copy, for example, shows up only as a program that reads a changing input twice.
 *
 * C89 baseline: no stdint.h, no //-comments, declarations before statements.
 */
#ifndef OPENDIADS_HOST_H
#define OPENDIADS_HOST_H

#include "opendiads_bc.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Runs `passes` passes of `image` through the shim linked into this program.
 *
 * Returns the core's own status code (`ODI_BC_OK` on success, an `ODI_BC_ERR_*` otherwise), or
 * -1 when the platform would not initialise. Results are read afterwards through the shim's
 * `plat_signal_array()`.
 */
int host_run_image(const odi_u8 *image, odi_u32 image_len, odi_u32 passes);

#ifdef __cplusplus
}
#endif

#endif /* OPENDIADS_HOST_H */
