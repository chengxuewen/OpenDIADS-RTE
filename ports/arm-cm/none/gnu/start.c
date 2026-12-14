/* OpenDIADS-RTE -- start-up code for an STM32F103 (Task 8, D67; vector table per D127).
 *
 * The vector table, the reset entry, and nothing else. `main` lives in `main.c` so this file
 * never names any one test image (D67: start-up is board support, separate from the shim).
 *
 * The Cortex-M3 reads two words from address 0 on reset: the initial stack pointer, then the
 * reset handler's address. The rest of the table is the exceptions and the interrupts. This
 * table carries the sixteen Cortex-M3 exceptions (D127): SysTick is entry 15, and the handler in
 * `plat.c` is reached only through that entry. Every other exception lands in `fault_loop`.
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

/* The SysTick handler lives in `plat.c` (D127). */
void SysTick_Handler(void);

/* A handler for anything that fires without meaning to. A program that reaches it has a bug;
 * stopping where a debugger can see it beats running on into undefined state. */
static void fault_loop(void)
{
    for (;;) {
        /* stop here; Renode's console shows the PC */
    }
}

/* The vector table. `used` keeps the compiler from dropping it, `section` puts it where the
 * linker expects a vector table to start. The entries are fixed by the Cortex-M3 architecture:
 * 0 stack pointer, 1 reset, 2 NMI, 3 HardFault, 4 MemManage, 5 BusFault, 6 UsageFault,
 * 7-10 reserved, 11 SVCall, 12 DebugMonitor, 13 reserved, 14 PendSV, 15 SysTick. */
__attribute__((section(".vectors"), used))
void (*const g_vectors[])(void) = {
    (void (*)(void))SRAM_TOP,  /*  0: initial stack pointer */
    reset_handler,             /*  1: reset                 */
    fault_loop,                /*  2: NMI                   */
    fault_loop,                /*  3: HardFault             */
    fault_loop,                /*  4: MemManage             */
    fault_loop,                /*  5: BusFault              */
    fault_loop,                /*  6: UsageFault            */
    0, 0, 0, 0,                /*  7-10: reserved           */
    fault_loop,                /* 11: SVCall                */
    fault_loop,                /* 12: DebugMonitor          */
    0,                         /* 13: reserved              */
    fault_loop,                /* 14: PendSV                */
    SysTick_Handler,           /* 15: SysTick               */
};

void reset_handler(void)
{
    /* Nothing to copy: there is no .data initialiser in flash because this image has none.
     * If a future image gains one, a copy loop belongs here. */
    (void)main();
    fault_loop();
}
