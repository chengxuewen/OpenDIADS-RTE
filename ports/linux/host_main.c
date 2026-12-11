/* OpenDIADS-RTE -- a Linux host program over the shim (Task 7).
 *
 * Reads a `.hex` image, decodes the two-hex-digits-per-byte form the assembler writes, runs it
 * through host_run_image, and prints the signal array as `signals: [..]` -- the same shape the
 * Rust CLI prints, so a comparison across the two is textual.
 *
 * This is a host persona, not a library: POSIX stdio is fine here (the core and the shim keep
 * their stricter rules).
 *
 * Usage: host <file.hex> [passes]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "opendiads_host.h"
#include "opendiads_plat.h"

/* The largest image this host accepts. The assembler's goldens are a few dozen bytes; 64 KiB
 * is far above anything v1 produces and keeps the buffer static (no malloc). */
#define ODI_HOST_MAX_IMAGE 65536

static odi_u8 g_image[ODI_HOST_MAX_IMAGE];

/* Decodes the `.hex` text into g_image. Returns the byte count, or -1.
 *
 * The form is whitespace-separated byte pairs with `;` comments, exactly what `tools/asm.c`
 * writes and what the Rust `decode_hex` reads. */
static long decode_hex(const char *text)
{
    long n;
    int hi;
    unsigned value;

    n = 0;
    hi = -1;
    value = 0u;
    while (*text != '\0') {
        char c;
        int digit;

        c = *text;
        if (c == ';') {
            while (*text != '\0' && *text != '\n') {
                text++;
            }
            continue;
        }
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            hi = -1;
            text++;
            continue;
        }
        if (c >= '0' && c <= '9') {
            digit = (int)(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            digit = (int)(c - 'a') + 10;
        } else if (c >= 'A' && c <= 'F') {
            digit = (int)(c - 'A') + 10;
        } else {
            return -1;
        }
        if (hi < 0) {
            value = (unsigned)digit << 4;
            hi = 1;
        } else {
            if (n >= ODI_HOST_MAX_IMAGE) {
                return -1;
            }
            g_image[n] = (odi_u8)(value | (unsigned)digit);
            n++;
            hi = -1;
        }
        text++;
    }
    if (hi >= 0) {
        return -1; /* an odd number of hex digits */
    }
    return n;
}

int main(int argc, char **argv)
{
    FILE *f;
    static char text[ODI_HOST_MAX_IMAGE * 4];
    size_t got;
    long len;
    unsigned long passes;
    int rc;
    odi_u32 i;
    odi_u32 count;

    if (argc < 2) {
        fprintf(stderr, "usage: host <file.hex> [passes]\n");
        return 2;
    }
    passes = 1ul;
    if (argc >= 3) {
        passes = strtoul(argv[2], NULL, 10);
        if (passes == 0ul) {
            fprintf(stderr, "host: passes must be at least 1\n");
            return 2;
        }
    }

    f = fopen(argv[1], "r");
    if (f == NULL) {
        fprintf(stderr, "host: cannot open %s\n", argv[1]);
        return 1;
    }
    got = fread(text, 1u, sizeof(text) - 1u, f);
    fclose(f);
    text[got] = '\0';

    len = decode_hex(text);
    if (len <= 0) {
        fprintf(stderr, "host: %s is not a .hex image\n", argv[1]);
        return 1;
    }

    rc = host_run_image(g_image, (odi_u32)len, (odi_u32)passes);
    if (rc != (int)ODI_BC_OK) {
        fprintf(stderr, "host: the image did not run (status 0x%02x)\n", (unsigned)rc);
        return 1;
    }

    count = plat_signal_count();
    printf("signals: [");
    for (i = 0u; i < count; i++) {
        printf("%s%d", (i == 0u) ? "" : ", ", (int)plat_signal_array()[i]);
    }
    printf("]\n");
    return 0;
}