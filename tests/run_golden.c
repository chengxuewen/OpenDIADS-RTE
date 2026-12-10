/* OpenDIADS-RTE -- the test runner (R-9: one add_test per golden, plus the negative set).
 *
 * Usage: run_golden <image.hex> <signal-in> <signal-expected> [--twice] [--breakpoint N]
 *
 * Loads the image through odi_vm_load, runs passes through odi_sched_run_pass, and
 * compares the resulting signal array line by line. Exit 0 = pass, 1 = mismatch,
 * 2 = load rejected, 3 = harness misuse.
 *
 * `--twice` runs two passes on the SAME ctx (g003's D32 persistence case).
 * `--breakpoint N` arms one breakpoint and asserts the D36 stop (pc == N, pause set).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "opendiads_bc.h"

#define MAX_SIGNALS 256
#define MAX_IMAGE   8192

static int is_hex(int c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static int hex_val(int c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    return c - 'A' + 10;
}

static int read_hex_image(const char *path, odi_u8 *buf, odi_u32 *len)
{
    char line[256];
    FILE *f;
    odi_u32 n;
    int line_no;

    f = fopen(path, "r");
    if (f == NULL) {
        fprintf(stderr, "run_golden: cannot open %s\n", path);
        return 0;
    }
    n = 0;
    line_no = 0;
    while (fgets(line, (int)sizeof(line), f) != NULL) {
        const char *p;

        line_no++;
        p = line;
        for (;;) {
            int hi;
            int lo;

            while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
                p++;
            }
            if (*p == '\0') {
                break;
            }
            if (!is_hex(*p) || !is_hex(p[1])) {
                fprintf(stderr, "run_golden: %s:%d: expected two hex digits\n", path, line_no);
                fclose(f);
                return 0;
            }
            hi = hex_val(p[0]);
            lo = hex_val(p[1]);
            if (n >= MAX_IMAGE) {
                fprintf(stderr, "run_golden: image too large\n");
                fclose(f);
                return 0;
            }
            buf[n++] = (odi_u8)((hi << 4) | lo);
            p += 2;
            if (*p != '\0' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
                fprintf(stderr, "run_golden: %s:%d: stray character\n", path, line_no);
                fclose(f);
                return 0;
            }
        }
    }
    fclose(f);
    if (n == 0) {
        fprintf(stderr, "run_golden: %s is empty\n", path);
        return 0;
    }
    *len = n;
    return 1;
}

static int read_signals(const char *path, odi_signal *sig, odi_u32 *count)
{
    char line[128];
    FILE *f;
    odi_u32 n;

    f = fopen(path, "r");
    if (f == NULL) {
        fprintf(stderr, "run_golden: cannot open %s\n", path);
        return 0;
    }
    n = 0;
    while (fgets(line, (int)sizeof(line), f) != NULL) {
        char *end;
        long v;

        v = strtol(line, &end, 10);
        if (end == line) {
            continue;   /* blank line */
        }
        if (n >= MAX_SIGNALS) {
            fprintf(stderr, "run_golden: too many signals in %s\n", path);
            fclose(f);
            return 0;
        }
        sig[n++] = (odi_i32)v;
    }
    fclose(f);
    *count = n;
    return 1;
}

static int compare_signals(const char *path, const odi_signal *sig, odi_u32 count)
{
    char line[128];
    FILE *f;
    odi_u32 i;
    int bad;

    f = fopen(path, "r");
    if (f == NULL) {
        fprintf(stderr, "run_golden: cannot open %s\n", path);
        return 0;
    }
    i = 0;
    bad = 0;
    while (fgets(line, (int)sizeof(line), f) != NULL) {
        char *end;
        long v;

        v = strtol(line, &end, 10);
        if (end == line) {
            continue;
        }
        if (i >= count) {
            fprintf(stderr, "run_golden: expected array longer than loaded signals\n");
            bad = 1;
            break;
        }
        if ((odi_i32)v != sig[i]) {
            fprintf(stderr, "run_golden: S[%u] = %ld, expected %ld\n",
                    (unsigned)i, (long)sig[i], v);
            bad = 1;
            break;
        }
        i++;
    }
    fclose(f);
    if (!bad && i != count) {
        fprintf(stderr, "run_golden: expected array has %u entries, signals %u\n",
                (unsigned)i, (unsigned)count);
        bad = 1;
    }
    return !bad;
}

int main(int argc, char **argv)
{
    static odi_u8 image[MAX_IMAGE];
    static odi_signal signal[MAX_SIGNALS];
    static odi_i32 reg[ODI_BC_REG_COUNT];
    odi_u32 image_len;
    odi_u32 count;
    odi_vm_ctx ctx;
    odi_u8 rc;
    int twice;
    int bp_pc;
    const char *image_path;
    const char *in_path;
    const char *expected_path;

    if (argc < 4) {
        fprintf(stderr, "usage: run_golden <image.hex> <in> <expected> "
                        "[--twice] [--breakpoint N]\n");
        return 3;
    }
    image_path = NULL;
    in_path = NULL;
    expected_path = NULL;
    twice = 0;
    bp_pc = -1;
    {
        int k;
        for (k = 1; k < argc; k++) {
            if (strcmp(argv[k], "--twice") == 0) {
                twice = 1;
            } else if (strcmp(argv[k], "--breakpoint") == 0 && k + 1 < argc) {
                bp_pc = atoi(argv[k + 1]);
                k++;
            } else if (image_path == NULL) {
                image_path = argv[k];
            } else if (in_path == NULL) {
                in_path = argv[k];
            } else if (expected_path == NULL) {
                expected_path = argv[k];
            }
        }
    }
    if (image_path == NULL || in_path == NULL || expected_path == NULL) {
        fprintf(stderr, "run_golden: missing paths\n");
        return 3;
    }

    if (!read_hex_image(image_path, image, &image_len)) {
        return 3;
    }
    if (!read_signals(in_path, signal, &count)) {
        return 3;
    }

    ctx.reg = reg;
    rc = odi_vm_load(&ctx, image, image_len, signal, count);
    if (rc != ODI_BC_OK) {
        fprintf(stderr, "run_golden: load rejected: 0x%02x\n", (unsigned)rc);
        return 2;
    }

    if (bp_pc >= 0) {
        rc = odi_vm_breakpoint_add(&ctx, (odi_u16)bp_pc);
        if (rc != ODI_BC_OK) {
            fprintf(stderr, "run_golden: breakpoint add failed: 0x%02x\n", (unsigned)rc);
            return 3;
        }
    }

    rc = odi_sched_run_pass(&ctx, NULL, 0u);
    if (rc != ODI_BC_OK) {
        fprintf(stderr, "run_golden: pass 1 fault: 0x%02x\n", (unsigned)rc);
        return 2;
    }
    if (bp_pc >= 0) {
        if (!ctx.pause || (int)ctx.pc != bp_pc) {
            fprintf(stderr, "run_golden: breakpoint miss: pause=%u pc=%u want %d\n",
                    (unsigned)ctx.pause, (unsigned)ctx.pc, bp_pc);
            return 1;
        }
        /* Resume is host-side (D36): clear the host-owned table via the ctx write
         * primitive, then step to halt. */
        ctx.bp_count = 0;
        ctx.pause = 0;
        while (!ctx.halted && ctx.err == ODI_BC_OK) {
            (void)odi_vm_step(&ctx);
        }
        if (ctx.err != ODI_BC_OK) {
            fprintf(stderr, "run_golden: post-breakpoint fault: 0x%02x\n", (unsigned)ctx.err);
            return 2;
        }
    }
    if (twice) {
        /* D32: registers persist across the pass boundary. pass_begin is idempotent, so
         * invoking it here is exactly what pass 2 will do -- compare the file around it. */
        odi_i32 snap[ODI_BC_REG_COUNT];
        int i;

        for (i = 0; i < ODI_BC_REG_COUNT; i++) {
            snap[i] = reg[i];
        }
        odi_sched_pass_begin(&ctx);
        for (i = 0; i < ODI_BC_REG_COUNT; i++) {
            if (snap[i] != reg[i]) {
                fprintf(stderr, "run_golden: D32 violated: r%d changed at pass boundary "
                                "(%ld -> %ld)\n", i, (long)snap[i], (long)reg[i]);
                return 1;
            }
        }
        if (ctx.pc != 0 || ctx.flags != 0 || ctx.halted != 0) {
            fprintf(stderr, "run_golden: D32 violated: pc/flags/halted not reset\n");
            return 1;
        }
        rc = odi_sched_run_pass(&ctx, NULL, 0u);
        if (rc != ODI_BC_OK) {
            fprintf(stderr, "run_golden: pass 2 fault: 0x%02x\n", (unsigned)rc);
            return 2;
        }
    }

    if (!compare_signals(expected_path, signal, count)) {
        return 1;
    }
    printf("PASS %s\n", image_path);
    return 0;
}