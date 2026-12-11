/* OpenDIADS-RTE -- the host that drives the core through a shim (Task 7, D24).
 *
 * Before this file nothing linked a shim to the core: the four `plat_*` functions were
 * defined, tested on their own, and called by no program. This is the missing link.
 *
 * The host is deliberately dumb. It does not schedule, knows nothing about plants, and never
 * reads time itself: it asks the shim for the clock and the signal array, hands both to the
 * core, and reports the core's status. A simulator with a virtual clock and a plant between
 * passes is a Rust host's business; this one exists so the C side can be run at all, and so
 * the ARM build has an entry point.
 *
 * Static storage, no allocation, no file I/O, C89: a bare-metal shim links this unchanged.
 */
/* stddef.h is the one standard header the core itself includes (for NULL); keeping to it
 * means this file links on a bare-metal shim too. */
#include <stddef.h>

#include "opendiads_host.h"
#include "opendiads_plat.h"

/* One pass's step budget, the D27 watchdog. Generous: this host exists to prove the wiring,
 * not to measure speed. A shim whose clock does not advance cannot fire the watchdog, which
 * is why the Linux shim's own test asserts that its clock does advance. */
#define ODI_HOST_PASS_BUDGET_US 1000000u

/* Returned when the shim's clock does not advance. Not a core error code: the core never
 * sees this, because the run is refused before it starts. */
#define ODI_HOST_ERR_CLOCK 0x7f

/* The context and register block live here so the public signature stays three arguments
 * (the plan's shape) and a bare-metal image needs no allocator. One host runs one image. */
static odi_vm_ctx g_ctx;
static odi_i32 g_regs[ODI_BC_REG_COUNT];

/* Runs `passes` passes over `image`, returning the core's status code.
 *
 * Results are read through `plat_signal_array()` afterwards; nothing is returned but status.
 * A non-zero return means the load failed or a pass faulted, and the code is the core's own.
 */
int host_run_image(const odi_u8 *image, odi_u32 image_len, odi_u32 passes)
{
    odi_u32 i;
    odi_u32 t;
    odi_u32 t_before;
    odi_u8 rc;

    if (image == NULL) {
        return (int)ODI_BC_ERR_LOAD_ARG;
    }
    if (plat_init() != 0) {
        return -1;
    }

    /* A shim whose clock never moves makes the D27 watchdog unable to fire, and the whole
     * reason a shim exists is that the core cannot read time itself. Refuse to pretend.
     *
     * Bounded, not a spin: an unbounded wait here would turn a broken shim into a hung
     * program, which is worse than the fault it was checking for. A microsecond clock needs
     * one loop iteration; a thousand is far beyond any honest clock and still terminates. */
    t_before = plat_now_us();
    for (i = 0u; i < 1000u && plat_now_us() == t_before; i++) {
        ;
    }
    if (plat_now_us() == t_before) {
        return ODI_HOST_ERR_CLOCK;
    }

    g_ctx.reg = g_regs;
    rc = odi_vm_load(&g_ctx, image, image_len, plat_signal_array(), plat_signal_count());
    if (rc != ODI_BC_OK) {
        return (int)rc;
    }

    for (i = 0; i < passes; i++) {
        /* Re-read the shim's clock each pass and pass it by pointer, so the watchdog sees a
         * clock that moves (D27). */
        t = plat_now_us();
        rc = odi_sched_run_pass(&g_ctx, &t, ODI_HOST_PASS_BUDGET_US);
        if (rc != ODI_BC_OK) {
            return (int)rc;
        }
    }
    return (int)ODI_BC_OK;
}