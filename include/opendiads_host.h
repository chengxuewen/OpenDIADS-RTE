/* OpenDIADS-RTE -- the host's contract with its callers.
 *
 * Separate from `opendiads_plat.h` on purpose: the shim contract is what a PLATFORM supplies,
 * this is what a HOST supplies. A bare-metal `main` includes this; a Linux `main` includes this;
 * the shims never do.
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
