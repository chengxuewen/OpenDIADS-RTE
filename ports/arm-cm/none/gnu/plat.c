/* OpenDIADS-RTE -- the bare-metal shim for an STM32F103 (Task 8, D24, D67, D127).
 *
 * Supplies the same four functions as `ports/linux/plat.c`, for a Cortex-M3 with no operating
 * system: the clock comes from a SysTick interrupt that fires every millisecond, the signal array
 * is a static array, and there is nothing to initialise beyond the timer.
 *
 * D67 keeps this file to exactly that. No serial port, no vendor library, no RTOS. Results are
 * read from the signal array in RAM (Renode does this through sysbus ReadWord).
 *
 * THE CLOCK (D127): SysTick counts 72 MHz down to a 1 ms reload and raises its interrupt on every
 * reload. The handler adds the elapsed milliseconds to a 32-bit microsecond counter, so the clock
 * advances whether or not anything reads it. The old design accumulated the 24-bit counter in
 * `plat_now_us` on every read and could see only one wrap per read: a read later than 233 ms
 * after the previous one lost time. That limit is gone; what remains is a resolution of 1 ms and
 * a latency equal to the interrupt's, which D127 records.
 *
 * MEMORY, measured from the platform description Renode ships (`platforms/cpus/stm32f103.repl`):
 *   flash at 0x00000000, SRAM at 0x20000000, SysTick driven at 72 MHz.
 *
 * C89, no libc: the toolchain here has no libc.a, so this file uses nothing from one.
 */
#include "opendiads_plat.h"

/* --- registers, addressed directly (no vendor header: D67 forbids a vendor library) ------ */

#define REG32(addr) (*(volatile odi_u32 *)(addr))

#define SYST_CSR REG32(0xE000E010u) /* control and status          */
#define SYST_RVR REG32(0xE000E014u) /* reload value                */
#define SYST_CVR REG32(0xE000E018u) /* current value               */

#define SYST_CSR_ENABLE (1u << 0)
#define SYST_CSR_TICKINT (1u << 1)    /* 1 = count to zero raises the exception */
#define SYST_CSR_CLKSOURCE (1u << 2)  /* 1 = processor clock                   */

/* The Cortex-M3 exception numbers: SysTick is exception 15, which is IRQ -1. */
#define IRQ_SYSTICK (-1)

/* 72 MHz divided down to a 1 kHz counter: one interrupt per millisecond. */
#define SYST_RELOAD (72000u - 1u)

/* 1 ms in microseconds; the handler adds this to the microsecond counter. */
#define US_PER_TICK 1000u
#define SYST_TICKS_PER_US 72u

/* How many slots the signal array holds. The contract's index is 8 bits, so 256 is the whole
 * addressable range and costs 1 KiB of SRAM. */
#define PLAT_SIGNAL_CAPACITY 256u

static odi_signal plat_signals[PLAT_SIGNAL_CAPACITY];
volatile odi_u32 plat_ms;      /* milliseconds since plat_init; written by the handler */

/* --- the interrupt enable and pending registers, addressed directly (Cortex-M3 core) ------- */

#define SCB_ICSR REG32(0xE000ED04u)  /* interrupt control and state: PRIMASK is separate */
#define SCB_SHPR3 REG32(0xE000ED1Cu) /* system handler priority: SysTick lives in its low byte */

void SysTick_Handler(void)
{
    plat_ms = plat_ms + 1u;
}

int plat_init(void)
{
    plat_ms = 0u;

    SYST_RVR = SYST_RELOAD;
    SYST_CVR = 0u;
    /* Lowest priority, so a handler can never delay anything the runtime does; the runtime is
     * single-threaded and nothing else interrupts it. */
    SCB_SHPR3 = (SCB_SHPR3 & 0xFFFFFF00u) | 0xFFu;
    SYST_CSR = SYST_CSR_ENABLE | SYST_CSR_TICKINT | SYST_CSR_CLKSOURCE;
    return 0;
}

odi_signal *plat_signal_array(void)
{
    return plat_signals;
}

odi_u32 plat_signal_count(void)
{
    return PLAT_SIGNAL_CAPACITY;
}

/* Microseconds since plat_init: the milliseconds the SysTick handler has counted, plus the
 * fraction of the current millisecond read from the counter itself. The counter is reloaded
 * every millisecond, so a wrap between two reads costs at most one millisecond and the handler's
 * count has already absorbed it; the clock therefore does not depend on how often it is read
 * (D127). Resolution is one microsecond. */
odi_u32 plat_now_us(void)
{
    odi_u32 ms;
    odi_u32 now;
    odi_u32 again;

    /* Read the counter twice around the millisecond count: if an interrupt landed between the
     * two reads, the second pair is consistent and the first was not. */
    do {
        ms = plat_ms;
        now = SYST_RELOAD - (SYST_CVR & 0x00FFFFFFu);
        again = plat_ms;
    } while (ms != again);

    return ms * US_PER_TICK + now / SYST_TICKS_PER_US;
}
