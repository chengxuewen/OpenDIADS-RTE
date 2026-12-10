/* OpenDIADS-RTE -- the executor (T5).
 *
 * Switch dispatch with sectioned helpers (R-7): no function-pointer arrays (GJB 5369).
 * No file-scope mutable state (T-2): every function takes an odi_vm_ctx.
 *
 * Mechanism homes: load rules = contract 6 (six MUSTs, D33); pass-boundary resets = D32;
 * breakpoints = D36; arithmetic = D26 (unsigned intermediates, wrap bit-exact);
 * unknown opcode at execution = D47 0xA3.
 */
#include <stddef.h>

#include "opendiads_bc.h"

/* Little-endian readers. Host byte order is never consulted (R-5). */
static odi_u16 rd_u16(const odi_u8 *p)
{
    return (odi_u16)((odi_u16)p[0] | (odi_u16)((odi_u16)p[1] << 8));
}

static odi_u32 rd_u32(const odi_u8 *p)
{
    return (odi_u32)p[0]
         | ((odi_u32)p[1] << 8)
         | ((odi_u32)p[2] << 16)
         | ((odi_u32)p[3] << 24);
}

static odi_i16 rd_i16(const odi_u8 *p)
{
    return (odi_i16)((odi_u16)((odi_u16)p[0] | (odi_u16)((odi_u16)p[1] << 8)));
}

static odi_u32 fnv1a(const odi_u8 *p, odi_u32 len)
{
    odi_u32 h;
    odi_u32 i;

    h = ODI_BC_FNV_BASIS;
    for (i = 0; i < len; i++) {
        h = (h ^ (odi_u32)p[i]) * ODI_BC_FNV_PRIME;
    }
    return h;
}

/* ---------- load (contract 6) ---------- */

odi_u8 odi_vm_load(odi_vm_ctx *ctx, const odi_u8 *code, odi_u32 code_len,
                   odi_signal *signal, odi_u32 signal_count)
{
    const odi_u8 *seg;
    odi_u32 seg_len;
    odi_u32 pc;
    odi_u8 k;

    if (ctx == NULL || code == NULL || signal == NULL || ctx->reg == NULL) {
        return ODI_BC_ERR_LOAD_ARG;
    }

    /* Header (contract 3). */
    if (code_len < ODI_BC_HDR_LEN) {
        return ODI_BC_ERR_LOAD_LEN;
    }
    if (code[0] != ODI_BC_MAGIC0 || code[1] != ODI_BC_MAGIC1) {
        return ODI_BC_ERR_LOAD_MAGIC;
    }
    if (code[ODI_BC_OFF_VERSION] != ODI_BC_VERSION) {
        return ODI_BC_ERR_LOAD_VER;
    }
    if (code[ODI_BC_OFF_RESERVED] != 0) {
        return ODI_BC_ERR_LOAD_RES;
    }

    seg_len = rd_u32(code + ODI_BC_OFF_CODE_LEN);

    /* Rule 1: non-zero multiple of 4, and the image must hold exactly that segment. */
    if (seg_len == 0 || (seg_len % ODI_BC_INSN_LEN) != 0) {
        return ODI_BC_ERR_LOAD_LEN;
    }
    if (code_len != ODI_BC_HDR_LEN + seg_len) {
        return ODI_BC_ERR_LOAD_LEN;
    }

    seg = code + ODI_BC_OFF_CODE;

    /* Rule 6 first: a corrupted image should report corruption, not a decode symptom. */
    if (fnv1a(seg, seg_len) != rd_u32(code + ODI_BC_OFF_CODE_SUM)) {
        return ODI_BC_ERR_LOAD_SUM;
    }

    /* Rules 2-5 over every instruction. */
    for (pc = 0; pc < seg_len / ODI_BC_INSN_LEN; pc++) {
        const odi_u8 *ins;
        odi_u8 op;

        ins = seg + pc * ODI_BC_INSN_LEN;
        op = ins[0];

        if (op == ODI_BC_OP_LOAD || op == ODI_BC_OP_CMP) {
            /* rule 2: register operand */
            if (ins[1] >= ODI_BC_REG_COUNT) {
                return ODI_BC_ERR_LOAD_REG;
            }
        } else if (op == ODI_BC_OP_SIG) {
            /* rule 2 + rule 3 */
            if (ins[1] > 1) {
                return ODI_BC_ERR_LOAD_SIG;
            }
            if ((odi_u32)ins[2] >= signal_count) {
                return ODI_BC_ERR_LOAD_SIG;
            }
            if (ins[3] >= ODI_BC_REG_COUNT) {
                return ODI_BC_ERR_LOAD_REG;
            }
        } else if (op == ODI_BC_OP_ARI) {
            /* rule 2 + selector */
            if (ins[1] >= ODI_BC_REG_COUNT || ins[2] >= ODI_BC_REG_COUNT) {
                return ODI_BC_ERR_LOAD_REG;
            }
            if (ins[3] > ODI_BC_ARI_DIV) {
                return ODI_BC_ERR_LOAD_OP;
            }
        } else if (op == ODI_BC_OP_JMP || op == ODI_BC_OP_JZ) {
            /* rule 4 */
            if ((odi_u32)rd_u16(ins + 1) >= seg_len / ODI_BC_INSN_LEN) {
                return ODI_BC_ERR_LOAD_JMP;
            }
            if (ins[3] != 0) {
                return ODI_BC_ERR_LOAD_OP;
            }
        } else if (op == ODI_BC_OP_HALT) {
            /* HALT carries three zero padding bytes */
            if (ins[1] != 0 || ins[2] != 0 || ins[3] != 0) {
                return ODI_BC_ERR_LOAD_OP;
            }
        } else {
            /* rule 5: reserved (0x00-0x0F), unassigned, or unknown */
            return ODI_BC_ERR_LOAD_OP;
        }
    }

    /* Arm the ctx. D32: entry state is clean; err is cleared only here (the latch is
     * broken by a re-load, the cold-restart lifecycle action). */
    ctx->pc = 0;
    ctx->flags = 0;
    ctx->err = ODI_BC_OK;
    ctx->halted = 0;
    ctx->pause = 0;
    ctx->bp_count = 0;
    for (k = 0; k < ODI_BC_BP_SLOTS; k++) {
        ctx->bp[k] = 0;
    }
    ctx->signal = signal;
    ctx->code = seg;
    ctx->code_len = seg_len;
    return ODI_BC_OK;
}

/* ---------- arithmetic (D26) ---------- */

/* Two's-complement wrap via unsigned intermediates: bit-exact on every C89 host. */
static odi_i32 ari_wrap(odi_u32 u)
{
    return (odi_i32)u;
}

static odi_i32 ari_add(odi_i32 a, odi_i32 b)
{
    return ari_wrap((odi_u32)a + (odi_u32)b);
}

static odi_i32 ari_sub(odi_i32 a, odi_i32 b)
{
    return ari_wrap((odi_u32)a - (odi_u32)b);
}

static odi_i32 ari_mul(odi_i32 a, odi_i32 b)
{
    return ari_wrap((odi_u32)a * (odi_u32)b);
}

/* Truncating division without relying on the host's rounding (C89 leaves it
 * implementation-defined). INT_MIN / -1 wraps to INT_MIN instead of trapping. */
static odi_i32 ari_div(odi_i32 a, odi_i32 b)
{
    odi_u32 ua;
    odi_u32 ub;
    odi_u32 q;
    int neg;

    if (b == 0) {
        return 0;   /* caller faults first */
    }
    if (b == -1) {
        return (a == (-2147483647 - 1)) ? a : (odi_i32)(0u - (odi_u32)a);
    }
    neg = 0;
    if (a < 0) {
        a = (odi_i32)(0u - (odi_u32)a);
        neg = !neg;
    }
    if (b < 0) {
        b = (odi_i32)(0u - (odi_u32)b);
        neg = !neg;
    }
    ua = (odi_u32)a;
    ub = (odi_u32)b;
    q = ua / ub;
    return neg ? (odi_i32)(0u - q) : (odi_i32)q;
}

/* ---------- dispatch (R-7) ---------- */

static odi_u8 op_data(odi_vm_ctx *ctx, odi_u8 op, const odi_u8 *ins)
{
    if (op == ODI_BC_OP_LOAD) {
        ctx->reg[ins[1]] = (odi_i32)rd_i16(ins + 2);
    } else {
        /* SIG */
        if (ins[1] == 0) {
            ctx->reg[ins[3]] = ctx->signal[ins[2]];
        } else {
            ctx->signal[ins[2]] = ctx->reg[ins[3]];
        }
    }
    return ODI_BC_OK;
}

static odi_u8 op_ari(odi_vm_ctx *ctx, const odi_u8 *ins)
{
    odi_i32 *a;
    odi_i32 b;

    a = &ctx->reg[ins[1]];
    b = ctx->reg[ins[2]];

    switch (ins[3]) {
    case ODI_BC_ARI_ADD:
        *a = ari_add(*a, b);
        break;
    case ODI_BC_ARI_SUB:
        *a = ari_sub(*a, b);
        break;
    case ODI_BC_ARI_MUL:
        *a = ari_mul(*a, b);
        break;
    case ODI_BC_ARI_DIV:
        if (b == 0) {
            return ODI_BC_ERR_DIV_ZERO;
        }
        *a = ari_div(*a, b);
        break;
    default:
        return ODI_BC_ERR_OP_UNKNOWN;
    }
    return ODI_BC_OK;
}

static odi_u8 op_cmp(odi_vm_ctx *ctx, const odi_u8 *ins)
{
    if (ctx->reg[ins[1]] == (odi_i32)rd_i16(ins + 2)) {
        ctx->flags = (odi_u8)(ctx->flags | ODI_BC_FLAG_Z);
    } else {
        ctx->flags = (odi_u8)(ctx->flags & (odi_u8)~ODI_BC_FLAG_Z);
    }
    return ODI_BC_OK;
}

odi_u8 odi_vm_step(odi_vm_ctx *ctx)
{
    const odi_u8 *ins;
    odi_u8 op;
    odi_u8 rc;

    if (ctx == NULL) {
        return ODI_BC_ERR_LOAD_ARG;
    }
    if (ctx->err != ODI_BC_OK) {
        return ctx->err;    /* the latch: a faulted ctx executes nothing */
    }
    if (ctx->halted || ctx->pause) {
        return ODI_BC_OK;
    }
    if ((odi_u32)ctx->pc >= ctx->code_len / ODI_BC_INSN_LEN) {
        ctx->halted = 1;    /* safety net for a missing HALT (contract 4) */
        return ODI_BC_OK;
    }

    /* D36: pc-equality breakpoint stop, no callback. */
    {
        odi_u8 i;
        for (i = 0; i < ctx->bp_count; i++) {
            if (ctx->bp[i] == ctx->pc) {
                ctx->pause = 1;
                return ODI_BC_OK;
            }
        }
    }

    ins = ctx->code + (odi_u32)ctx->pc * ODI_BC_INSN_LEN;
    op = ins[0];
    rc = ODI_BC_OK;
    ctx->pc = (odi_u16)(ctx->pc + 1);

    switch (op) {
    case ODI_BC_OP_LOAD:
    case ODI_BC_OP_SIG:
        rc = op_data(ctx, op, ins);
        break;
    case ODI_BC_OP_ARI:
        rc = op_ari(ctx, ins);
        break;
    case ODI_BC_OP_CMP:
        rc = op_cmp(ctx, ins);
        break;
    case ODI_BC_OP_JMP:
        ctx->pc = rd_u16(ins + 1);
        break;
    case ODI_BC_OP_JZ:
        if ((ctx->flags & ODI_BC_FLAG_Z) != 0) {
            ctx->pc = rd_u16(ins + 1);
        }
        break;
    case ODI_BC_OP_HALT:
        ctx->halted = 1;
        break;
    default:
        rc = ODI_BC_ERR_OP_UNKNOWN;
        break;
    }

    if (rc != ODI_BC_OK) {
        ctx->err = rc;      /* first fault latches (D32) */
        ctx->halted = 1;
    }
    return rc;
}

/* ---------- debug primitive (D36) ---------- */

odi_u8 odi_vm_breakpoint_add(odi_vm_ctx *ctx, odi_u16 pc)
{
    if (ctx == NULL) {
        return ODI_BC_ERR_LOAD_ARG;
    }
    if (ctx->bp_count >= ODI_BC_BP_SLOTS) {
        return ODI_BC_ERR_BP_FULL;   /* explicit, never a silent ignore */
    }
    ctx->bp[ctx->bp_count] = pc;
    ctx->bp_count = (odi_u8)(ctx->bp_count + 1);
    return ODI_BC_OK;
}