/* Small windows at the STM32U585 flash and SRAM1 aliases for this link test. */
ENTRY(Reset_Handler)

MEMORY
{
  FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 64K
  SRAM1 (rw) : ORIGIN = 0x20000000, LENGTH = 64K
}

_estack = ORIGIN(SRAM1) + LENGTH(SRAM1);

SECTIONS
{
  .isr_vector ORIGIN(FLASH) :
  {
    KEEP(*(.isr_vector))
  } > FLASH

  .text :
  {
    *(.text .text.*)
    *(.rodata .rodata.*)
    . = ALIGN(4);
  } > FLASH

  .constructors :
  {
    KEEP(*(.preinit_array* .init_array* .fini_array* .ctors* .dtors* .init .fini))
  } > FLASH

  .data :
  {
    . = ALIGN(4);
    _sdata = .;
    *(.data .data.*)
    . = ALIGN(4);
    _edata = .;
  } > SRAM1 AT > FLASH
  _sidata = LOADADDR(.data);

  .bss (NOLOAD) :
  {
    . = ALIGN(4);
    _sbss = .;
    *(.bss .bss.* COMMON)
    . = ALIGN(4);
    _ebss = .;
  } > SRAM1
}

ASSERT(SIZEOF(.isr_vector) >= 8, "STM32U585 vector table missing")
ASSERT(SIZEOF(.constructors) == 0, "Reference runtime supports no constructors")
ASSERT(_ebss + 1024 <= _estack, "Reference startup stack has less than 1 KiB")
