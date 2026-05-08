OUTPUT_ARCH("riscv")
ENTRY(rvtest_entry_point)

SECTIONS
{
  . = 0x00000000;

  .text.init : ALIGN(4)
  {
    *(.text.init)
  }

  . = ALIGN(0x100);
  .text.rvtest :
  {
    *(.text.rvtest)
    *(.text.rvtest.*)
  }

  . = ALIGN(0x100);
  .data :
  {
    *(.data)
    *(.data.*)
  }

  . = ALIGN(0x100);
  .tohost :
  {
    *(.tohost)
  }

  . = ALIGN(0x100);
  .text.rvmodel :
  {
    *(.text.rvmodel)
    *(.text.rvmodel.*)
    *(.text)
    *(.text.*)
  }

  . = ALIGN(0x100);
  _end = .;
}
