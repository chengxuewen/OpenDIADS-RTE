/* OpenDIADS-RTE -- the Linux shim's own checks (D24).
 *
 * A shim is small but not trivial: the clock must be monotonic and the wrap-safe difference
 * rule (D27) must hold on the real timer. This is the only place those two facts can be
 * checked against a real clock rather than a fake one.
 *
 * Sabotage that reddens this: return a constant from plat_now_us, or hand out a NULL signal
 * array.
 */
#include <stdio.h>

#include "opendiads_bc.h"

/* The shim's declarations live in the shim, not in the public header: the core does not
 * depend on a platform, so these prototypes are the shim's contract with its host. */
int plat_init(void);
odi_u32 plat_now_us(void);
odi_signal *plat_signal_array(void);
odi_u32 plat_signal_count(void);

static int failures;

static void check(int cond, const char *what)
{
    if (!cond) {
        printf("FAIL %s\n", what);
        failures++;
    } else {
        printf("pass %s\n", what);
    }
}

int main(void)
{
    odi_u32 t0;
    odi_u32 t1;
    odi_u32 spin;
    odi_signal *sig;

    check(plat_init() == 0, "plat_init succeeds on a Linux host");

    /* Monotonic AND advancing: a constant clock is monotonic but useless, and the guard
     * `(i32)(t1 - t0) >= 0` alone passes on it. The loop spins long enough for real
     * microseconds to elapse; if the difference stays zero the clock is not a clock. */
    t0 = plat_now_us();
    t1 = t0;
    spin = 0;
    /* Spin until the microsecond counter moves, up to a bounded number of rounds so a
     * genuinely stuck clock fails rather than hangs. */
    while (t1 == t0 && spin < 1000u) {
        odi_u32 k;
        for (k = 0; k < 20000u; k++) {
            /* busy so the timer advances */
        }
        t1 = plat_now_us();
        spin++;
    }
    check((odi_i32)(t1 - t0) >= 0, "the clock does not appear to run backwards");
    check(t1 != t0, "the clock actually advances (a constant clock would pass the test above)");

    /* The signal backend hands out real storage with a non-zero count. */
    sig = plat_signal_array();
    check(sig != NULL, "the signal backend returns storage");
    check(plat_signal_count() > 0, "the signal count is positive");
    check(plat_signal_count() <= 256, "the default capacity matches the shim's array");

    if (sig != NULL) {
        sig[0] = -12345;
        check(sig[0] == -12345, "the storage is writable");
        sig[0] = 0;
    }

    printf("\nlinux shim tests: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}