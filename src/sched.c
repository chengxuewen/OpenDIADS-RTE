/* OpenDIADS-RTE -- the cycle scheduler skeleton (T6).
 *
 * One pass = one scan (D28 atomic observation window). The host owns the outer loop;
 * this file only provides the pass boundary (D32 resets) and the single-pass watchdog
 * (D27). No file-scope mutable state (T-2).
 */
#include <stddef.h>

#include "opendiads_bc.h"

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