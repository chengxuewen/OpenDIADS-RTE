/* OpenDIADS-RTE -- start-up code for an STM32F103 (Task 8, D67).
 *
 * The vector table, the reset entry, and nothing else. `main` lives in `main.c` so this file
 * never names any one test image (D67: start-up is board support, separate from the shim).
 *
 * The Cortex-M3 reads two words from address 0 on reset: the initial stack pointer, then the
 * reset handler's address. Both are placed here explicitly, and the section is named `.vectors`
 * so a linker script can put it first if the default placement is not good enough.
 *
 * No libc: this toolchain has no libc.a, so there is no `_start` and no `.bss` zeroing loop
 * beyond what is written here.
 */
#include "opendiads_host.h"

/* The end of SRAM on an STM32F103xB: 20 KiB starting at 0x20000000. The stack grows down from
 * the top. Taken from the board's own map, not guessed: the binary is expected to fit well
 * below this. */
#define SRAM_TOP 0x20005000u

extern int main(void);

/* The reset handler is the only thing the hardware calls. A forward declaration keeps it
 * visible to the table below. */
void reset_handler(void);

/* The vector table. Only the first two entries matter to a program that never takes an
 * interrupt: the stack pointer and the reset entry. The rest point at a loop that stops.
 *
 * `used` keeps the compiler from dropping it, `section` puts it where the linker expects a
 * vector table to start. */
__attribute__((section(".vectors"), used))
void (*const g_vectors[])(void) = {
    (void (*)(void))SRAM_TOP,
    reset_handler,
};

/* A handler for anything that fires without meaning to. A program that reaches it has a bug;
 * stopping where a debugger can see it beats running on into undefined state. */
static void fault_loop(void)
{
    for (;;) {
        /* stop here; Renode's console shows the PC */
    }
}

void reset_handler(void)
{
    /* Nothing to copy: there is no .data initialiser in flash because this image has none.
     * If a future image gains one, a copy loop belongs here. */
    (void)main();
    fault_loop();
}