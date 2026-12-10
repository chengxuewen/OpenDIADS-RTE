/* OpenDIADS-RTE -- the cycle scheduler skeleton (T6).
 *
 * One pass = one scan (D28 atomic observation window). The host owns the outer loop;
 * this file only provides the pass boundary (D32 resets) and the single-pass watchdog
 * (D27). No file-scope mutable state (T-2).
 */
#include <stddef.h>

#include "opendiads_bc.h"
#include "opendiads_ring.h"

void odi_sched_pass_begin(odi_vm_ctx *ctx)
{
    if (ctx == NULL) {
        return;
    }
    if (ctx->err != ODI_BC_OK) {
        return;             /* the latch: a faulted ctx runs no further pass */
    }
    ctx->pc = 0;
    ctx->flags = 0;
    ctx->halted = 0;
    ctx->pause = 0;
    /* registers and the signal array persist (D32) */
}

odi_u8 odi_sched_run_pass(odi_vm_ctx *ctx, const odi_u32 *now_us, odi_u32 budget_us)
{
    odi_u32 start;

    if (ctx == NULL) {
        return ODI_BC_ERR_LOAD_ARG;
    }
    if (ctx->err != ODI_BC_OK) {
        return ctx->err;
    }

    odi_sched_pass_begin(ctx);

    start = (now_us != NULL) ? *now_us : 0u;

    for (;;) {
        if (ctx->err != ODI_BC_OK) {
            return ctx->err;
        }
        if (ctx->halted || ctx->pause) {
            return ODI_BC_OK;
        }
        /* D27: wrap-safe difference in the i32 window; correct across u32 epoch wrap. */
        if (now_us != NULL && (odi_i32)(*now_us - start) >= (odi_i32)budget_us) {
            ctx->err = ODI_BC_ERR_WATCHDOG;
            ctx->halted = 1;
            return ctx->err;
        }
        (void)odi_vm_step(ctx);
    }
}

/* A pass that also records its boundaries in the D35 ring.
 *
 * Pass begin/end are recorded, plus any fault the pass produced. `ring` may be NULL: a run
 * without observability costs nothing extra, which is the shape a debug-instrumented build
 * needs when the host asks for it and a production scan needs when it does not.
 */
odi_u8 odi_sched_run_pass_traced(odi_vm_ctx *ctx, odi_u32 *now_us, odi_u32 budget_us,
                                 odi_ring *ring, odi_u32 pass_index)
{
    odi_u8 rc;

    if (ring != NULL) {
        odi_ring_write(ring, ODI_RING_PASS_BEGIN, pass_index, (odi_u32)ctx->pc);
    }
    rc = odi_sched_run_pass(ctx, (const odi_u32 *)now_us, budget_us);
    if (ring != NULL) {
        if (rc != ODI_BC_OK) {
            odi_ring_write(ring, ODI_RING_FAULT, (odi_u32)ctx->pc, (odi_u32)rc);
        }
        odi_ring_write(ring, ODI_RING_PASS_END, pass_index, (odi_u32)ctx->pc);
    }
    return rc;
}
