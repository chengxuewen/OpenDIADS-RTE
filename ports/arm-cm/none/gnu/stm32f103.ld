/* OpenDIADS-RTE -- the memory layout for an STM32F103xB under Renode (Task 8, Task 9).
 *
 * Written because the toolchain's default layout puts code at 0x8000 and .bss at 0x18610,
 * which matches neither this chip's map nor the platform description Renode ships:
 *
 *   flash  0x00000000 .. 128 KiB   (the platform file maps it at 0, not at 0x08000000)
 *   SRAM   0x20000000 ..  20 KiB
 *
 * The vector table MUST be the first thing in flash: the Cortex-M3 reads the stack pointer and
 * the reset entry from address 0. That is what `KEEP(*(.vectors))` first in the script buys.
 */
ENTRY(reset_handler)

MEMORY
{
  FLASH (rx)  : ORIGIN = 0x00000000, LENGTH = 128K
  RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 20K
}

/* The stack top: the highest SRAM address, which the vector table's first word carries. */
_stack_top = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS
{
  .text :
  {
    KEEP(*(.vectors))   /* must be at address 0 */
    *(.text*)
    *(.rodata*)
    . = ALIGN(4);
  } > FLASH

  /* .data would be copied from flash at start-up; this image has none, but the section exists
   * so a future image that gains one does not silently land in the wrong place. */
  .data :
  {
    *(.data*)
    . = ALIGN(4);
  } > RAM AT > FLASH

  .bss :
  {
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
  } > RAM

  /* Everything left over from the heap: unused, declared so `_end` exists. */
  ._user_heap_stack :
  {
    . = ALIGN(8);
    PROVIDE(end = .);
    PROVIDE(_end = .);
  } > RAM
}