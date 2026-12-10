/* OpenDIADS-RTE -- the load-rule negative set (contract 6, one assertion per rule).
 *
 * Every case is a tiny hand-built image; the only thing asserted is the exact load
 * error code. A case that loads is a failing test, and vice versa -- this file is the
 * red-first half of the six MUSTs (D33).
 */
#include <stdio.h>
#include <string.h>

#include "opendiads_bc.h"

static odi_signal signals[8];
static odi_i32 regs[ODI_BC_REG_COUNT];

/* Builds a 12-byte header + segment, fixing the checksum so ONLY the intended rule
 * can fail (except in the checksum case itself). */
static odi_u32 build(odi_u8 *img, const odi_u8 *seg, odi_u32 seg_len)
{
    odi_u32 i;
    odi_u32 h;

    img[0] = ODI_BC_MAGIC0;
    img[1] = ODI_BC_MAGIC1;
    img[2] = ODI_BC_VERSION;
    img[3] = 0;
    img[4] = (odi_u8)(seg_len & 0xFFu);
    img[5] = (odi_u8)((seg_len >> 8) & 0xFFu);
    img[6] = (odi_u8)((seg_len >> 16) & 0xFFu);
    img[7] = (odi_u8)((seg_len >> 24) & 0xFFu);
    h = ODI_BC_FNV_BASIS;
    for (i = 0; i < seg_len; i++) {
        h = (h ^ (odi_u32)seg[i]) * ODI_BC_FNV_PRIME;
    }
    img[8] = (odi_u8)(h & 0xFFu);
    img[9] = (odi_u8)((h >> 8) & 0xFFu);
    img[10] = (odi_u8)((h >> 16) & 0xFFu);
    img[11] = (odi_u8)((h >> 24) & 0xFFu);
    memcpy(img + ODI_BC_HDR_LEN, seg, seg_len);
    return ODI_BC_HDR_LEN + seg_len;
}

static int failures;

static void expect(const char *what, odi_u8 got, odi_u8 want)
{
    if (got != want) {
        fprintf(stderr, "FAIL %-22s got 0x%02x want 0x%02x\n",
                what, (unsigned)got, (unsigned)want);
        failures++;
    } else {
        printf("pass %-22s 0x%02x\n", what, (unsigned)got);
    }
}

static odi_u8 load_seg(const odi_u8 *seg, odi_u32 seg_len, odi_u32 sig_count)
{
    odi_u8 img[64];
    odi_u32 n;
    odi_vm_ctx ctx;

    n = build(img, seg, seg_len);
    memset(&ctx, 0, sizeof(ctx));
    ctx.reg = regs;
    return odi_vm_load(&ctx, img, n, signals, sig_count);
}

int main(void)
{
    /* rule 1: code_len not a multiple of 4 (header says 6, image carries 6) */
    {
        odi_u8 seg[6];
        memset(seg, 0, sizeof(seg));
        seg[0] = ODI_BC_OP_HALT;
        expect("rule1 len % 4", load_seg(seg, 6, 8), ODI_BC_ERR_LOAD_LEN);
    }
    /* rule 2: register operand >= 16 */
    {
        odi_u8 seg[4];
        seg[0] = ODI_BC_OP_LOAD; seg[1] = 16; seg[2] = 0; seg[3] = 0;
        expect("rule2 register", load_seg(seg, 4, 8), ODI_BC_ERR_LOAD_REG);
    }
    /* rule 3a: SIG direction byte = 2 */
    {
        odi_u8 seg[4];
        seg[0] = ODI_BC_OP_SIG; seg[1] = 2; seg[2] = 0; seg[3] = 0;
        expect("rule3 direction", load_seg(seg, 4, 8), ODI_BC_ERR_LOAD_SIG);
    }
    /* rule 3b: signal index >= signal count */
    {
        odi_u8 seg[4];
        seg[0] = ODI_BC_OP_SIG; seg[1] = 0; seg[2] = 8; seg[3] = 0;
        expect("rule3 index", load_seg(seg, 4, 8), ODI_BC_ERR_LOAD_SIG);
    }
    /* rule 4: jump target >= code_len / 4 */
    {
        odi_u8 seg[4];
        seg[0] = ODI_BC_OP_JMP; seg[1] = 1; seg[2] = 0; seg[3] = 0;
        expect("rule4 target", load_seg(seg, 4, 8), ODI_BC_ERR_LOAD_JMP);
    }
    /* rule 5: reserved/unknown opcode (the 0x0X moat) */
    {
        odi_u8 seg[4];
        seg[0] = 0x00; seg[1] = 0; seg[2] = 0; seg[3] = 0;
        expect("rule5 opcode", load_seg(seg, 4, 8), ODI_BC_ERR_LOAD_OP);
    }
    /* rule 6: checksum mismatch -- flip one code byte AFTER the header is fixed */
    {
        odi_u8 img[64];
        odi_u8 seg[4];
        odi_u32 n;
        odi_vm_ctx ctx;

        seg[0] = ODI_BC_OP_HALT; seg[1] = 0; seg[2] = 0; seg[3] = 0;
        n = build(img, seg, 4);
        img[ODI_BC_HDR_LEN] = 0x71;   /* HALT -> unknown, and the sum no longer matches */
        memset(&ctx, 0, sizeof(ctx));
        ctx.reg = regs;
        expect("rule6 checksum", odi_vm_load(&ctx, img, n, signals, 8), ODI_BC_ERR_LOAD_SUM);
    }
    /* header guards */
    {
        odi_u8 img[64];
        odi_u8 seg[4];
        odi_u32 n;
        odi_vm_ctx ctx;

        seg[0] = ODI_BC_OP_HALT; seg[1] = 0; seg[2] = 0; seg[3] = 0;
        n = build(img, seg, 4);

        memset(&ctx, 0, sizeof(ctx));
        ctx.reg = regs;
        img[0] = 0x00;
        expect("header magic", odi_vm_load(&ctx, img, n, signals, 8), ODI_BC_ERR_LOAD_MAGIC);
        img[0] = ODI_BC_MAGIC0;

        img[ODI_BC_OFF_VERSION] = 0x02;
        memset(&ctx, 0, sizeof(ctx));
        ctx.reg = regs;
        expect("header version", odi_vm_load(&ctx, img, n, signals, 8), ODI_BC_ERR_LOAD_VER);
        img[ODI_BC_OFF_VERSION] = ODI_BC_VERSION;

        img[ODI_BC_OFF_RESERVED] = 0x01;
        memset(&ctx, 0, sizeof(ctx));
        ctx.reg = regs;
        expect("header reserved", odi_vm_load(&ctx, img, n, signals, 8), ODI_BC_ERR_LOAD_RES);
    }
    /* the positive control: a valid image MUST load, or every negative above is vacuous */
    {
        odi_u8 seg[4];
        seg[0] = ODI_BC_OP_HALT; seg[1] = 0; seg[2] = 0; seg[3] = 0;
        expect("control valid image", load_seg(seg, 4, 8), ODI_BC_OK);
    }

    return failures == 0 ? 0 : 1;
}