/* OpenDIADS-RTE -- the bare-metal shim for an STM32F103 (Task 8, D24, D67).
 *
 * Supplies the same four functions as `ports/linux/plat.c`, for a Cortex-M3 with no operating
 * system: the clock comes from SysTick, the signal array is a static array, and there is
 * nothing to initialise beyond the timer.
 *
 * D67 keeps this file to exactly that. No serial port, no vendor library, no RTOS. Results are
 * read from the signal array in RAM (Renode does this through sysbus ReadWord).
 *
 * MEMORY, measured from the platform description Renode ships (`platforms/cpus/stm32f103.repl`):
 *   flash at 0x00000000, SRAM at 0x20000000, SysTick driven at 72 MHz.
 *
 * C89, no libc: the toolchain here has no libc.a, so this file uses nothing from one.
 */
#include "opendiads_plat.h"

/* --- registers, addressed directly (no vendor header: D67 forbids a vendor library) ------ */

#define REG32(addr) (*(volatile odi_u32 *)(addr))

#define SYST_CSR REG32(0xE000E010u) /* control and status */
#define SYST_RVR REG32(0xE000E014u) /* reload value      */
#define SYST_CVR REG32(0xE000E018u) /* current value     */

#define SYST_CSR_ENABLE (1u << 0)
#define SYST_CSR_CLKSOURCE (1u << 2) /* 1 = processor clock */

/* 72 MHz divided down to a 1 MHz counter, so the counter ticks in microseconds directly.
 * The reload value is 24 bits by hardware; 72 - 1 fits with room to spare. */
#define SYST_TICKS_PER_US 72u
#define SYST_RELOAD (SYST_TICKS_PER_US - 1u)

/* The counter is 24 bits, so it reloads every 72 * 2^24 / 72e6 s -- about 233 ms. The shim
 * accumulates wraps into a 32-bit microsecond count (D27: u32, wrap-safe by difference). */
#define SYST_MAX ((odi_u32)0x01000000u)

/* How many slots the signal array holds. The contract's index is 8 bits, so 256 is the whole
 * addressable range and costs 1 KiB of SRAM. */
#define PLAT_SIGNAL_CAPACITY 256u

static odi_signal plat_signals[PLAT_SIGNAL_CAPACITY];
static odi_u32 plat_us;
static odi_u32 plat_last_count;

int plat_init(void)
{
    plat_us = 0u;
    plat_last_count = 0u;

    SYST_RVR = SYST_RELOAD;
    SYST_CVR = 0u;
    SYST_CSR = SYST_CSR_ENABLE | SYST_CSR_CLKSOURCE;
    return 0;
}

/* Microseconds since plat_init, accumulated across the counter's 24-bit wraps.
 *
 * The counter counts DOWN from the reload value, so elapsed ticks are (RELOAD - CVR). A larger
 * reading than the previous one means the counter wrapped between calls.
 */
odi_u32 plat_now_us(void)
{
    odi_u32 count;

    count = SYST_RELOAD - (SYST_CVR & 0x00FFFFFFu);
    if (count < plat_last_count) {
        /* the counter wrapped and started again from the top */
        plat_us += (SYST_MAX + count - plat_last_count) / SYST_TICKS_PER_US;
    } else {
        plat_us += (count - plat_last_count) / SYST_TICKS_PER_US;
    }
    plat_last_count = count;
    return plat_us;
}

odi_signal *plat_signal_array(void)
{
    return plat_signals;
}

odi_u32 plat_signal_count(void)
{
    return PLAT_SIGNAL_CAPACITY;
}
