/* OpenDIADS-RTE -- the public bytecode interface.
 *
 * D38: the ONE include header. asm.c, vm.c and every FFI binding include exactly this
 * file; there is no second header (the former types.h content is folded in here).
 *
 * Transcribed from the normative contract (main repo:
 * docs/contracts/opendiads-bc.md). Contract sections are cited per block. T-3 discipline:
 * this file is a transcription, never a second hand-written copy -- and once it lands the
 * contract becomes the pointer, this header becomes the authority.
 *
 * ABI discipline (D38): append-only. New ctx fields land at the TAIL; a reorder or a
 * removal needs a minted decision plus a version bump.
 *
 * C89 baseline: no stdint.h, no //-comments, declarations before statements.
 */
#ifndef OPENDIADS_BC_H
#define OPENDIADS_BC_H

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------------------
 * Fixed-width set (contract 2; whitepaper 4.3). Widths are ASSERTED, not assumed:
 * a negative array size is a compile-time error on any drift.
 * ------------------------------------------------------------------------- */
typedef signed char   odi_i8;
typedef unsigned char odi_u8;
typedef signed short  odi_i16;
typedef unsigned short odi_u16;
typedef signed int    odi_i32;
typedef unsigned int  odi_u32;

typedef char odi_assert_i8 [((sizeof(odi_i8)  == 1) ? 1 : -1)];
typedef char odi_assert_u8 [((sizeof(odi_u8)  == 1) ? 1 : -1)];
typedef char odi_assert_i16[((sizeof(odi_i16) == 2) ? 1 : -1)];
typedef char odi_assert_u16[((sizeof(odi_u16) == 2) ? 1 : -1)];
typedef char odi_assert_i32[((sizeof(odi_i32) == 4) ? 1 : -1)];
typedef char odi_assert_u32[((sizeof(odi_u32) == 4) ? 1 : -1)];

/* Core tick (D27): microseconds, u32, monotonic, injected by the platform shim.
 * Wrap-safe comparisons are differences cast through the i32 window. */
typedef odi_u32 odi_ts;

/* One signal slot: i32 engineering units (v1 carries x10 fixed point, V6 value plane). */
typedef odi_i32 odi_signal;

/* ---------------------------------------------------------------------------
 * Image layout (contract 3). All multi-byte integers are little-endian; host byte
 * order is never consulted (R-5).
 * ------------------------------------------------------------------------- */
#define ODI_BC_MAGIC0        0x4F    /* 'O' */
#define ODI_BC_MAGIC1        0x44    /* 'D' */
#define ODI_BC_VERSION       0x01    /* the only version this contract defines */
#define ODI_BC_HDR_LEN       12      /* header byte count */
#define ODI_BC_OFF_VERSION   2
#define ODI_BC_OFF_RESERVED  3
#define ODI_BC_OFF_CODE_LEN  4
#define ODI_BC_OFF_CODE_SUM  8
#define ODI_BC_OFF_CODE      12

/* code_len MUST be a non-zero multiple of this (contract 3, rule 1). */
#define ODI_BC_INSN_LEN      4

/* FNV-1a 32 over the code segment (contract 3; D33 rule 6). */
#define ODI_BC_FNV_BASIS     2166136261u
#define ODI_BC_FNV_PRIME     16777619u

/* ---------------------------------------------------------------------------
 * Machine constants (contract 4).
 * ------------------------------------------------------------------------- */
#define ODI_BC_REG_COUNT     16     /* r0..r15, each i32 */
#define ODI_BC_BP_SLOTS      8      /* fixed breakpoint table (D36; hardware norm) */

/* ctx->flags bits. Z is written by CMP only (contract 4). */
#define ODI_BC_FLAG_Z        0x01

/* ARI sub-selector (contract 5). */
#define ODI_BC_ARI_ADD       0
#define ODI_BC_ARI_SUB       1
#define ODI_BC_ARI_MUL       2
#define ODI_BC_ARI_DIV       3

/* ---------------------------------------------------------------------------
 * Opcode table (contract 5, v1 base set, family-segmented per D30).
 * The gate's leg 3 counts these seven identifiers.
 * ------------------------------------------------------------------------- */
#define ODI_BC_OP_LOAD       0x10   /* r[dest] <- sign_extend(imm:i16) */
#define ODI_BC_OP_SIG        0x11   /* dir=0 r <- S[sig]; dir=1 S[sig] <- r */
#define ODI_BC_OP_ARI        0x30   /* r[ra] <- r[ra] <sub> r[rb] */
#define ODI_BC_OP_CMP        0x31   /* Z <- (r[ra] == imm) */
#define ODI_BC_OP_JMP        0x50   /* pc <- target */
#define ODI_BC_OP_JZ         0x51   /* if Z then pc <- target */
#define ODI_BC_OP_HALT       0x70   /* halt, mark halted */

/* ---------------------------------------------------------------------------
 * Error codes (D47 normative table; numbers live in their own enum space, separate
 * from the opcode map). Load errors: one slot per contract 6 rule, the ctx never
 * enters run state. Runtime faults: the first fault latches the ctx (D32).
 * ------------------------------------------------------------------------- */
#define ODI_BC_OK            0x00

/* 0x81-0x8F -- load errors (rule index per contract 6). */
#define ODI_BC_ERR_LOAD_ARG   0x80  /* host misuse (null ctx/array); not a rule */
#define ODI_BC_ERR_LOAD_LEN   0x81  /* rule 1: code_len zero or not a multiple of 4 */
#define ODI_BC_ERR_LOAD_REG   0x82  /* rule 2: register operand >= 16 */
#define ODI_BC_ERR_LOAD_SIG   0x83  /* rule 3: SIG dir not 0/1, or index >= count */
#define ODI_BC_ERR_LOAD_JMP   0x84  /* rule 4: jump target >= code_len / 4 */
#define ODI_BC_ERR_LOAD_OP    0x85  /* rule 5: reserved/unknown opcode or selector */
#define ODI_BC_ERR_LOAD_SUM   0x86  /* rule 6: FNV-1a checksum mismatch (D33) */
#define ODI_BC_ERR_LOAD_MAGIC 0x87  /* header: magic != "OD" */
#define ODI_BC_ERR_LOAD_VER   0x88  /* header: version not implemented */
#define ODI_BC_ERR_LOAD_RES   0x89  /* header: reserved byte non-zero */

/* 0xA1-0xA3 -- runtime faults (D26/D27, contract 6). */
#define ODI_BC_ERR_DIV_ZERO   0xA1
#define ODI_BC_ERR_WATCHDOG   0xA2
#define ODI_BC_ERR_OP_UNKNOWN 0xA3

/* 0xA4 -- host debug API error (D36: a 9th breakpoint is explicit, never silent). */
#define ODI_BC_ERR_BP_FULL    0xA4

/* ---------------------------------------------------------------------------
 * The frozen-layout ABI (contract 4 and D38). Field order is the ABI the debug
 * primitives read directly; evolution appends at the tail only.
 * ------------------------------------------------------------------------- */
typedef struct odi_vm_ctx {
    odi_i32 *reg;          /* caller-provided 16-entry register block (D23)       */
    odi_u16  pc;           /* instruction index, not a byte offset               */
    odi_u8   flags;        /* Z and future flags (ODI_BC_FLAG_*)                 */
    odi_u8   err;          /* single-value error enum; latch (D32)               */
    odi_u8   halted;       /* set by HALT or by pc leaving range; per-pass (D32) */
    odi_u16  bp[ODI_BC_BP_SLOTS]; /* host-written breakpoint table (D36)         */
    odi_u8   bp_count;     /* entries in use; 9th add is an explicit error       */
    odi_u8   pause;        /* host-set stop request; stops at a step boundary    */
    odi_signal *signal;    /* host-owned signal array; no table in the image     */
    const odi_u8 *code;    /* code SEGMENT start (image + ODI_BC_OFF_CODE)       */
    odi_u32  code_len;     /* code SEGMENT length in bytes (multiple of 4)       */
} odi_vm_ctx;

/* ---------------------------------------------------------------------------
 * API (D33 load parameter discipline; D36 debug primitives).
 * ------------------------------------------------------------------------- */

/* Load and validate an image (contract 6's six MUSTs + header checks).
 *
 * `code` points at the IMAGE: the 12-byte header followed by the code segment, and
 * `code_len` is the image's byte length. The header's own code_len field carries the
 * segment length. `signal` is the host-owned array and `signal_count` is host-passed
 * (the binding layer owns it, V5) -- never an image field.
 *
 * The host sets ctx->reg to a 16-entry i32 array BEFORE calling. On return OK the ctx
 * is armed (pc/flags/err/halted/breakpoints reset, signal/code/code_len bound); on any
 * error code the ctx is left un-armed and MUST NOT be run.
 */
odi_u8 odi_vm_load(odi_vm_ctx *ctx, const odi_u8 *code, odi_u32 code_len,
                   odi_signal *signal, odi_u32 signal_count);

/* Execute exactly one instruction. Returns ODI_BC_OK, the latched fault, or the fault
 * that just occurred. GJB 5369: no recursion. A paused or halted ctx executes nothing.
 */
odi_u8 odi_vm_step(odi_vm_ctx *ctx);

/* D36: add a breakpoint (pc equality). A full table returns ODI_BC_ERR_BP_FULL --
 * never a silent ignore.
 */
odi_u8 odi_vm_breakpoint_add(odi_vm_ctx *ctx, odi_u16 pc);

/* ---------------------------------------------------------------------------
 * Scheduler skeleton (D27/D32; src/sched.c).
 * ------------------------------------------------------------------------- */

/* Per-pass boundary resets (D32): pc -> 0, Z -> 0, halted -> 0. Registers and the
 * signal array persist; err is a latch and blocks the reset. */
void odi_sched_pass_begin(odi_vm_ctx *ctx);

/* Run one pass to halt/pause/fault, with the single-pass watchdog.
 * `now_us` points at the shim-injected u32 microsecond clock (re-read per instruction,
 * so the caller can advance it from a tick source); NULL disables the watchdog.
 * `budget_us` is the pass budget. Comparison is the wrap-safe i32 difference (D27).
 */
odi_u8 odi_sched_run_pass(odi_vm_ctx *ctx, const odi_u32 *now_us, odi_u32 budget_us);

/* ---------------------------------------------------------------------------
 * In-process signal array backend (src/hal.c). The array is host-owned; these are the
 * persona-side helpers (bare-metal const table, simulator UI, edge deploy artifact).
 * ------------------------------------------------------------------------- */
void    odi_hal_signal_init(odi_signal *signal, odi_u32 count, odi_i32 fill);
odi_i32 odi_hal_signal_get(const odi_signal *signal, odi_u32 count, odi_u32 idx);
odi_u8  odi_hal_signal_set(odi_signal *signal, odi_u32 count, odi_u32 idx, odi_i32 value);

#ifdef __cplusplus
}
#endif

#endif /* OPENDIADS_BC_H */