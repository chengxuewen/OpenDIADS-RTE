/* OpenDIADS-RTE -- the bare-metal entry point (Task 8, D67).
 *
 * The only file that names the built image. `start.c` provides the reset entry and the vector
 * table; this program decides how many passes to run, then writes the result where a simulator
 * or a debugger can read it.
 *
 * WHERE THE RESULT GOES
 *   The signal array lives at a known address (the shim's static array), and this file also
 *   copies the first few signals to a fixed "result window" at the top of SRAM so that Renode
 *   can read a stable address without knowing this build's layout:
 *
 *       RESULT_BASE + 4 * i  ->  signal i, as a 32-bit word
 *
 *   That is the whole output channel: D67 ruled out a serial port, so the result is memory.
 *
 * The image itself is compiled in by the build (`hex2c.sh` turns the .hex into a C array).
 */
#include "opendiads_host.h"
#include "opendiads_plat.h"

/* How many passes this firmware runs. A build-time choice: a bigger number is a longer run,
 * and the number is small enough that the whole thing finishes in milliseconds under Renode. */
#define STEEL_PASSES 2u

/* How many signals are published to the result window. Eight is what the Rust side prints by
 * default, so the two outputs are comparable line for line. */
#define STEEL_RESULT_SLOTS 8u

/* Below the stack top (0x20005000) and above this program's own data: the last 256 bytes of
 * SRAM. Nine words are used; the rest of the window stays zero. */
#define STEEL_RESULT_BASE 0x20004F00u

/* Written by `hex2c.sh`: the image bytes and their length. */
extern const odi_u8 image[];
extern const odi_u32 image_len;

int main(void)
{
    int rc;
    odi_u32 i;
    volatile odi_u32 *out;
    odi_signal *signals;

    rc = host_run_image(image, image_len, STEEL_PASSES);

    out = (volatile odi_u32 *)STEEL_RESULT_BASE;
    signals = plat_signal_array();

    /* Slot 0 of the window carries the status, so a zero signal array cannot be mistaken for a
     * run that failed before writing anything. */
    out[STEEL_RESULT_SLOTS] = (odi_u32)rc;
    for (i = 0u; i < STEEL_RESULT_SLOTS; i++) {
        out[i] = (odi_u32)signals[i];
    }
    return 0;
}