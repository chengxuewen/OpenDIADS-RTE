/* OpenDIADS-RTE -- the C89 assembler (R-4: host-only; the STM32 runs the VM only).
 *
 * Reads a .asm source (grammar: contract 8a) and writes the ASCII-hex image to stdout
 * (format: contract 7) -- one header line, then one instruction per line, 4 bytes each.
 * By default the 12-byte header is included, so `asm case.asm > case.hex` is the regen
 * step the gate diffs. `-n` emits the code segment only (debugging aid).
 *
 * The assembler is deterministic: same source, same bytes, no timestamps, no locale.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "opendiads_bc.h"

#define ASM_LINE_MAX 256

static int asm_fail(const char *path, int line_no, const char *msg)
{
    fprintf(stderr, "asm: %s:%d: %s\n", path, line_no, msg);
    return 0;
}

/* Decimal, or hex with a 0x/0X prefix. Returns 1 on success and stores the value as a
 * signed long (the widest C89 integral type we are willing to assume). */
static int asm_parse_long(const char *s, long *out)
{
    char *end;
    long v;

    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        v = strtol(s, &end, 16);
    } else {
        v = strtol(s, &end, 10);
    }
    if (end == s || *end != '\0') {
        return 0;
    }
    *out = v;
    return 1;
}

/* r0..r15, lowercase, case-sensitive (contract 8a). */
static int asm_parse_reg(const char *s, odi_u8 *out)
{
    long v;

    if (s[0] != 'r' || s[1] == '\0') {
        return 0;
    }
    if (!asm_parse_long(s + 1, &v)) {
        return 0;
    }
    if (v < 0 || v >= ODI_BC_REG_COUNT) {
        return 0;
    }
    *out = (odi_u8)v;
    return 1;
}

/* i16 operand: sign-extended immediate, hex accepted for bit patterns (contract 8a/V3).
 * Accepts -32768..65535; anything else cannot be one 16-bit field. */
static int asm_parse_i16(const char *s, odi_i16 *out)
{
    long v;

    if (!asm_parse_long(s, &v)) {
        return 0;
    }
    if (v < -32768L || v > 65535L) {
        return 0;
    }
    /* Bit-pattern truncation then sign-extension: identical bytes in every base. */
    *out = (odi_i16)((odi_u16)((odi_u32)v & 0xFFFFu));
    return 1;
}

/* u16 field (jump target). */
static int asm_parse_u16(const char *s, odi_u16 *out)
{
    long v;

    if (!asm_parse_long(s, &v)) {
        return 0;
    }
    if (v < 0 || v > 65535L) {
        return 0;
    }
    *out = (odi_u16)v;
    return 1;
}

static int asm_ari_sub(const char *s, odi_u8 *out)
{
    if (strcmp(s, "ADD") == 0) { *out = ODI_BC_ARI_ADD; return 1; }
    if (strcmp(s, "SUB") == 0) { *out = ODI_BC_ARI_SUB; return 1; }
    if (strcmp(s, "MUL") == 0) { *out = ODI_BC_ARI_MUL; return 1; }
    if (strcmp(s, "DIV") == 0) { *out = ODI_BC_ARI_DIV; return 1; }
    return 0;
}

/* Splits on ',', trims spaces/tabs, writes up to max tokens. */
static int asm_split(char *s, char *tok[], int max)
{
    int n;
    char *p;

    n = 0;
    p = s;
    for (;;) {
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        if (n >= max) {
            return -1;
        }
        tok[n++] = p;
        while (*p != '\0' && *p != ',') {
            p++;
        }
        if (*p == ',') {
            *p = '\0';
            p++;
        }
        /* trim trailing blanks of this token */
        {
            char *q = tok[n - 1];
            char *last = q;
            while (*q != '\0') {
                if (*q != ' ' && *q != '\t') {
                    last = q + 1;
                }
                q++;
            }
            *last = '\0';
        }
        if (tok[n - 1][0] == '\0') {
            return -1;
        }
    }
    return n;
}

static int asm_build_line(const char *path, int line_no, char *body, int index,
                          odi_u8 out[4])
{
    char *tok[8];
    int n;
    odi_u8 r, ra, rb, dir, sub;
    odi_i16 imm;
    odi_u16 target;
    char *p;

    /* Optional leading instruction index: whitespace-separated from the mnemonic
     * (contract 8a), so it is peeled before the comma split. */
    p = body;
    if (*p >= '0' && *p <= '9') {
        long v;
        char *start = p;
        while (*p != '\0' && *p != ' ' && *p != '\t') {
            p++;
        }
        if (*p != '\0') {
            *p = '\0';
            p++;
        }
        if (!asm_parse_long(start, &v)) {
            return asm_fail(path, line_no, "bad instruction index");
        }
        if (v != (long)index) {
            return asm_fail(path, line_no, "index does not match file order");
        }
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (*p == '\0') {
            return asm_fail(path, line_no, "index without a mnemonic");
        }
        body = p;
    }

    /* Mnemonic is whitespace-separated from the operand list; operands are
     * comma-separated (contract 8a). */
    {
        char *mn = body;
        char *rest = body;
        while (*rest != '\0' && *rest != ' ' && *rest != '\t') {
            rest++;
        }
        if (*rest != '\0') {
            *rest = '\0';
            rest++;
        }
        while (*rest == ' ' || *rest == '\t') {
            rest++;
        }
        tok[0] = mn;
        n = asm_split(rest, tok + 1, 7);
        if (n < 0) {
            return asm_fail(path, line_no, "malformed operand list");
        }
        n += 1;
    }

    /* Optional leading instruction index; when present it MUST equal the real one. */

    out[0] = 0; out[1] = 0; out[2] = 0; out[3] = 0;

    if (strcmp(tok[0], "LOAD") == 0) {
        if (n != 3) {
            return asm_fail(path, line_no, "LOAD expects: r, imm");
        }
        if (!asm_parse_reg(tok[1], &r)) {
            return asm_fail(path, line_no, "bad destination register");
        }
        if (!asm_parse_i16(tok[2], &imm)) {
            return asm_fail(path, line_no, "bad immediate");
        }
        out[0] = ODI_BC_OP_LOAD;
        out[1] = r;
        out[2] = (odi_u8)((odi_u16)imm & 0xFFu);
        out[3] = (odi_u8)(((odi_u16)imm >> 8) & 0xFFu);
        return 1;
    }
    if (strcmp(tok[0], "SIG") == 0) {
        odi_u16 sig;

        if (n != 4) {
            return asm_fail(path, line_no, "SIG expects: dir, sig, r");
        }
        if (!asm_parse_u16(tok[1], &target) || target > 1) {
            return asm_fail(path, line_no, "SIG direction must be 0 or 1");
        }
        if (!asm_parse_u16(tok[2], &sig) || sig > 255) {
            return asm_fail(path, line_no, "signal index must fit in 8 bits");
        }
        if (!asm_parse_reg(tok[3], &r)) {
            return asm_fail(path, line_no, "bad register");
        }
        dir = (odi_u8)target;
        out[0] = ODI_BC_OP_SIG;
        out[1] = dir;
        out[2] = (odi_u8)sig;
        out[3] = r;
        return 1;
    }
    if (strcmp(tok[0], "ARI") == 0) {
        if (n != 4) {
            return asm_fail(path, line_no, "ARI expects: ra, rb, ADD|SUB|MUL|DIV");
        }
        if (!asm_parse_reg(tok[1], &ra) || !asm_parse_reg(tok[2], &rb)) {
            return asm_fail(path, line_no, "bad register");
        }
        if (!asm_ari_sub(tok[3], &sub)) {
            return asm_fail(path, line_no, "bad arithmetic selector");
        }
        out[0] = ODI_BC_OP_ARI;
        out[1] = ra;
        out[2] = rb;
        out[3] = sub;
        return 1;
    }
    if (strcmp(tok[0], "CMP") == 0) {
        if (n != 3) {
            return asm_fail(path, line_no, "CMP expects: ra, imm");
        }
        if (!asm_parse_reg(tok[1], &ra)) {
            return asm_fail(path, line_no, "bad register");
        }
        if (!asm_parse_i16(tok[2], &imm)) {
            return asm_fail(path, line_no, "bad immediate");
        }
        out[0] = ODI_BC_OP_CMP;
        out[1] = ra;
        out[2] = (odi_u8)((odi_u16)imm & 0xFFu);
        out[3] = (odi_u8)(((odi_u16)imm >> 8) & 0xFFu);
        return 1;
    }
    if (strcmp(tok[0], "JMP") == 0 || strcmp(tok[0], "JZ") == 0) {
        if (n != 2) {
            return asm_fail(path, line_no, "jump expects one target");
        }
        if (!asm_parse_u16(tok[1], &target)) {
            return asm_fail(path, line_no, "bad jump target");
        }
        out[0] = (tok[0][0] == 'J' && tok[0][1] == 'M') ? ODI_BC_OP_JMP : ODI_BC_OP_JZ;
        out[1] = (odi_u8)(target & 0xFFu);
        out[2] = (odi_u8)((target >> 8) & 0xFFu);
        out[3] = 0;
        return 1;
    }
    if (strcmp(tok[0], "HALT") == 0) {
        if (n != 1) {
            return asm_fail(path, line_no, "HALT takes no operands");
        }
        out[0] = ODI_BC_OP_HALT;
        return 1;
    }
    return asm_fail(path, line_no, "unknown mnemonic");
}

static void asm_emit_byte(odi_u8 b)
{
    printf("%02x ", (unsigned)b);
}

int main(int argc, char **argv)
{
    const char *path;
    FILE *f;
    char line[ASM_LINE_MAX];
    int line_no;
    int index;
    odi_u8 code[4096];
    odi_u32 code_len;
    odi_u32 sum;
    odi_u32 i;
    int with_header;

    path = NULL;
    with_header = 1;
    {
        int k;
        for (k = 1; k < argc; k++) {
            if (strcmp(argv[k], "-n") == 0) {
                with_header = 0;
            } else if (path == NULL) {
                path = argv[k];
            } else {
                path = NULL;
                break;
            }
        }
    }
    if (path == NULL) {
        fprintf(stderr, "usage: asm [-n] <file.asm>\n");
        return 2;
    }

    f = fopen(path, "r");
    if (f == NULL) {
        fprintf(stderr, "asm: cannot open %s\n", path);
        return 2;
    }

    code_len = 0;
    index = 0;
    line_no = 0;
    while (fgets(line, (int)sizeof(line), f) != NULL) {
        char *semi;
        char *p;
        char *end;

        line_no++;
        semi = strchr(line, ';');
        if (semi != NULL) {
            *semi = '\0';
        }
        /* trim leading blanks */
        p = line;
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        /* trim trailing newline/blanks */
        end = p + strlen(p);
        while (end > p && (end[-1] == '\n' || end[-1] == '\r' ||
                           end[-1] == ' ' || end[-1] == '\t')) {
            end--;
        }
        *end = '\0';
        if (*p == '\0') {
            continue;   /* blank / comment-only: consumes no index */
        }
        if (code_len + ODI_BC_INSN_LEN > (odi_u32)sizeof(code)) {
            fprintf(stderr, "asm: %s: code segment too large\n", path);
            fclose(f);
            return 2;
        }
        if (!asm_build_line(path, line_no, p, index, code + code_len)) {
            fclose(f);
            return 1;
        }
        code_len += ODI_BC_INSN_LEN;
        index++;
    }
    fclose(f);

    if (code_len == 0) {
        fprintf(stderr, "asm: %s: no instructions\n", path);
        return 1;
    }

    sum = ODI_BC_FNV_BASIS;
    for (i = 0; i < code_len; i++) {
        sum = (sum ^ (odi_u32)code[i]) * ODI_BC_FNV_PRIME;
    }

    if (with_header) {
        asm_emit_byte(ODI_BC_MAGIC0);
        asm_emit_byte(ODI_BC_MAGIC1);
        asm_emit_byte((odi_u8)ODI_BC_VERSION);
        asm_emit_byte(0);
        asm_emit_byte((odi_u8)(code_len & 0xFFu));
        asm_emit_byte((odi_u8)((code_len >> 8) & 0xFFu));
        asm_emit_byte((odi_u8)((code_len >> 16) & 0xFFu));
        asm_emit_byte((odi_u8)((code_len >> 24) & 0xFFu));
        asm_emit_byte((odi_u8)(sum & 0xFFu));
        asm_emit_byte((odi_u8)((sum >> 8) & 0xFFu));
        asm_emit_byte((odi_u8)((sum >> 16) & 0xFFu));
        asm_emit_byte((odi_u8)((sum >> 24) & 0xFFu));
        printf("\n");
    }
    for (i = 0; i < code_len; i += ODI_BC_INSN_LEN) {
        odi_u32 k;
        for (k = 0; k < ODI_BC_INSN_LEN; k++) {
            asm_emit_byte(code[i + k]);
        }
        printf("\n");
    }
    return 0;
}