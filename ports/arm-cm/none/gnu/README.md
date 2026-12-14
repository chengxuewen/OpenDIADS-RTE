# ports/arm-cm/none/gnu

The bare-metal port for an STM32F103: the four shim functions, start-up code, and a firmware
build that runs under Renode.

## What each path level means (D75)

The depth of a port directory is not decoration. It follows one rule:

> A port is as deep as the number of things nothing else decides for it.

Read from QP/C's own tree (`.refinfo/qpc/ports/`, 16 directories):

- `freertos/` is ONE level, because it calls FreeRTOS's API (32 call sites in its
  `qf_port.c`), so FreeRTOS's board support has already chosen the architecture and the
  compiler.
- `arm-cm/` is THREE levels, because a bare-metal port has nothing standing behind it: the
  architecture, the kernel and the compiler are all ours to pick.

Hence this path:

| Level | Value | Why |
|---|---|---|
| architecture | `arm-cm` | ARM Cortex-M. A RISC-V bare-metal port would be a sibling: `ports/riscv/...` |
| kernel | `none` | There is NO scheduler in the port. The pass scheduler lives in the core's `sched.c`, which is not portable. QP/C's ports carry a kernel, so they name it (`qv`, `qk`); ours carries none, and `none` says so |
| compiler | `gnu` | A real choice: a second toolchain is a sibling directory, not a redesign |

`linux/`, `freertos/`, `win32/` and `macos/` stay at the top level, one each, for the reason
above: the operating system decides their architecture and compiler.

## What is here

| File | Purpose |
|---|---|
| `plat.c` | The four shim functions (D24). The clock is a SysTick interrupt every millisecond (D127): the handler counts milliseconds and `plat_now_us` adds the counter's fraction, so the clock does not depend on how often it is read. Resolution 1 us; latency, one interrupt |
| `start.c` | The reset entry and the sixteen-entry Cortex-M3 vector table (D127): SysTick is entry 15; every other exception lands in a loop a debugger can see |
| `main.c` | The entry point: how many passes, then write the result window. The only file that names the built image |
| `stm32f103.ld` | Memory layout: flash at 0x0 (the platform file maps it there, not at 0x08000000), SRAM at 0x20000000 |
| `hex2c.sh` | Turns a `.hex` into a C array |
| `build.sh` | Builds the firmware. Same strictness as the host: `-std=c89 -pedantic -Wall -Wextra -Werror` |
| `run_steel.sh` | Runs a firmware under Renode and checks the result window |
| `renode/steel_run.resc` | The monitor script. No robot framework: it would need robotframework, psutil, telnetlib3 and pyyaml to read eight words of RAM |

## Reproduce

```bash
# from 3rdparty/OpenDIADS-RTE
bash ports/arm-cm/none/gnu/build.sh g003_multi_pass
bash ports/arm-cm/none/gnu/run_steel.sh g003_multi_pass 10 0 0 0 0 0 0 0
```

Both need the tools from the main repo: `bash scripts/provision-cross.sh`.

The expected `10` is what the x86 side computes for the same image over two passes, which is
the point of this target: one `.hex`, two machines, the same numbers.

## Measured

| | |
|---|---|
| Firmware size | 1552 bytes text, 1136 bytes bss (the 256-slot signal array), 2688 total |
| Boot | Renode reads PC = 0x505, SP = 0x20005000 from the vector table |
| g003, 2 passes | `S[0]` = 10 |
| g003, 1 pass | `S[0]` = 5 (the value follows the pass count, so the count is real) |
| A corrupt image | refused with status 0x86, the core's rule-6 code |

## Known limits

- No serial output (D67): results are read from RAM. A debugger or Renode does that.
- No floating point, no timing claims. Renode proves the RESULT is the same; it says nothing
  about how fast the real chip runs.
- The reset entry does not copy a `.data` initialiser: this image has none. A future image
  that gains one needs that loop added here.
| `clock_main.c`, `run_clock.sh` | The D127 clock proof: a firmware waits 1500 SysTick ticks without reading the clock, then reports the elapsed time; the script runs it under Renode and checks 1500 ms. The sub-repo gate runs it as leg 6 |
