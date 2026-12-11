/* OpenDIADS-RTE -- the platform shim contract.
 *
 * D24: a port is a shim, never a core fork. The core calls nothing here; the HOST does.
 * This header exists so every shim states the same four functions and a host can be written
 * once against them (Task 7 of the plant-and-steel plan, main repo
 * docs/plans/sim-plant-steel/PLAN.md).
 *
 * Before this file the four prototypes lived inside `ports/linux/test_plat.c` with a comment
 * saying the declarations belong to the shim -- true, but it left nothing shared, so a second
 * shim could drift from the first without any check noticing.
 *
 * WHAT A SHIM MUST SUPPLY
 *   plat_init          prepare the platform; 0 on success, non-zero on failure
 *   plat_now_us        the D27 microsecond clock: monotonic, u32, wrap-safe by difference
 *   plat_signal_array  the host-owned signal array the VM reads and writes
 *   plat_signal_count  how many slots that array has
 *
 * Everything here is platform-specific by design: that is the shim's whole job. The CORE
 * (src/vm.c, src/sched.c, src/hal.c) must never include this header.
 *
 * C89 baseline: no stdint.h, no //-comments, declarations before statements.
 */
#ifndef OPENDIADS_PLAT_H
#define OPENDIADS_PLAT_H

#include "opendiads_bc.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Prepares the platform. Returns 0 on success. */
int plat_init(void);

/* The microsecond clock (D27): monotonic, u32, compared by wrap-safe difference. */
odi_u32 plat_now_us(void);

/* The host-owned signal array. The caller must have called plat_init first. */
odi_signal *plat_signal_array(void);

/* How many slots plat_signal_array returns. */
odi_u32 plat_signal_count(void);

#ifdef __cplusplus
}
#endif

#endif /* OPENDIADS_PLAT_H */
