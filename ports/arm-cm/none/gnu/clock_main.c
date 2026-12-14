/* OpenDIADS-RTE -- the bare-metal clock proof (D127).
 *
 * One firmware, one claim: the clock is the handler's tick count, and it advances whether or not
 * anything reads it. The old clock accumulated the counter on every read and could see only one
 * wrap per read, so a read later than 233 ms after the previous one lost time (D83 item 4).
 *
 * The firmware reads the clock once, waits until the SysTick handler has counted 1500 more
 * milliseconds (six times the old limit) WITHOUT reading the clock, reads the clock again, and
 * writes three words: the elapsed microseconds, the handler's count, and a marker. At every one
 * of a thousand reads in between it also checks the invariant that the clock lies inside the
 * current tick's millisecond; a violation is written to the fourth word.
 */
#include "opendiads_host.h"
#include "opendiads_plat.h"

#define WAITS_MS 1500u
#define RESULT_BASE 0x20004F00u

/* The handler's millisecond count: the object the SysTick handler in plat.c increments. */
extern volatile odi_u32 plat_ms;

int main(void)
{
    odi_u32 a;
    odi_u32 b;
    odi_u32 target;
    odi_u32 now;
    odi_u32 bad = 0u;
    volatile odi_u32 *out;

    (void)plat_init();
    a = plat_now_us();
    target = plat_ms + WAITS_MS;
    while (plat_ms < target) {
        now = plat_now_us();
        if (now < plat_ms * 1000u || now > plat_ms * 1000u + 999u) {
            bad++;
        }
    }
    b = plat_now_us();
    out = (volatile odi_u32 *)RESULT_BASE;
    out[0] = b - a;
    out[1] = 0xA5A5A5A5u;   /* a marker, so a window of zeros is not mistaken for a run */
    out[2] = plat_ms;
    out[3] = bad;
    return 0;
}
