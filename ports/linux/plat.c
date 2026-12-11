/* OpenDIADS-RTE -- the Linux platform shim (D24).
 *
 * Supplies the 4-6 entry points every shim provides (source-layout.md §8): init, a
 * microsecond clock, and the signal-backend hooks. The core never sees a platform branch;
 * the build picks this file at compile time, which is the QP/C lesson D24 adopted.
 *
 * No POSIX types leak into the core headers: the clock reads the monotonic timer through
 * `clock_gettime` here and hands the core a plain `odi_u32` microsecond count (D27).
 *
 * C89 note: `clock_gettime` is POSIX, not C89. The shim is allowed to be platform-specific
 * -- that is its whole job -- but it still compiles under `-std=c89 -pedantic` with the
 * POSIX feature macro declared, which is what the gate checks.
 */
#define _POSIX_C_SOURCE 200809L

#include <time.h>

#include "opendiads_plat.h"

/* --- init ------------------------------------------------------------------ */

/* Prepares the platform. On Linux there is nothing to allocate or configure: the clock is
 * the kernel's, the signal backend is the host's own array. Returns 0 on success. */
int plat_init(void)
{
    struct timespec ts;
    /* A clock read here is a cheap startup check: a platform with no monotonic timer cannot
     * satisfy D27, and failing at init beats failing inside a scan. */
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return -1;
    }
    return 0;
}

/* A 64-bit intermediate keeps the seconds->microseconds multiply from overflowing u32
 * before the truncation. C89 has no stdint here, so the shim uses the widest unsigned type
 * a POSIX host guarantees; the alias is local to this file by design. */
typedef unsigned long odi_u64_hint;

/* --- clock (D27: microseconds, u32, monotonic, wrap-safe by difference) ----- */

odi_u32 plat_now_us(void)
{
    struct timespec ts;

    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    /* Truncating to u32 is deliberate: the contract's tick is u32 and the comparison rule
     * is wrap-safe by construction (D27: (i32)(now - start) >= dt). A 64-bit host clock
     * wraps into the u32 window every ~71 minutes, which the arithmetic tolerates. */
    return (odi_u32)(((odi_u64_hint)ts.tv_sec) * 1000000u + ((odi_u64_hint)ts.tv_nsec) / 1000u);
}

/* --- signal backend hooks --------------------------------------------------- */

/* The signal array is host-owned (contract 4: the image carries no signal table), so the
 * Linux shim's job is only to say how large it is and to hand out the storage. A real host
 * wires these to its I/O layer (Modbus, EtherCAT, a file replay); the default here is a
 * static array, which is enough for the simulator persona (D24) and keeps the shim
 * allocation-free on the RT path. */
#define PLAT_SIGNAL_CAPACITY 256

static odi_signal plat_signals[PLAT_SIGNAL_CAPACITY];

odi_signal *plat_signal_array(void)
{
    return plat_signals;
}

odi_u32 plat_signal_count(void)
{
    return PLAT_SIGNAL_CAPACITY;
}