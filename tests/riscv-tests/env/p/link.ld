OUTPUT_ARCH("riscv")
ENTRY(_start)

SECTIONS
{
  . = 0x00000000;

  .text.init : ALIGN(4)
  {
    *(.text.init)
  }

  . = ALIGN(0x100);
  .text :
  {
    *(.text)
    *(.text.*)
  }

  . = ALIGN(0x100);
  .tohost : ALIGN(8)
  {
    *(.tohost)
  }

  . = ALIGN(0x100);
  .rodata : ALIGN(16)
  {
    *(.rodata)
    *(.rodata.*)
  }

  .data : ALIGN(16)
  {
    *(.data)
    *(.data.*)
  }

  .bss : ALIGN(16)
  {
    *(.bss)
    *(.bss.*)
    *(COMMON)
  }

  _end = .;
}
