OUTPUT_ARCH(riscv)
ENTRY(_start)

MEMORY
{
  IMEM (rx)  : ORIGIN = 0x00000000, LENGTH = 0x00010000
  DMEM (rwx) : ORIGIN = 0x00010000, LENGTH = 0x00030000
}

SECTIONS
{
  .text : ALIGN(4)
  {
    KEEP(*(.text.init))
    *(.text .text.*)
    *(.rodata .rodata.*)
  } > IMEM

  .data : ALIGN(4)
  {
    *(.data .data.*)
  } > DMEM

  .bss : ALIGN(4)
  {
    __bss_start = .;
    *(.bss .bss.*)
    *(COMMON)
    __bss_end = .;
  } > DMEM

  .tohost : ALIGN(4)
  {
    tohost = .;
    LONG(0)
    fromhost = .;
    LONG(0)
  } > DMEM

  __stack_top = ORIGIN(DMEM) + LENGTH(DMEM);
}
