ENTRY(_start);
OUTPUT_FORMAT("elf32-littlearm")
OUTPUT_ARCH(arm)
SECTIONS
{
 . = 0x22000000;
 __image_start = .;
 .text : {
  KEEP(*(.text.header))
  KEEP(*(.text.start))
  *(.text)
  *(.text.*)
 }
 .rodata ALIGN(4) : {
  *(.rodata)
  *(.rodata.*)
 }
 .uniloader_drivers ALIGN(4) : {
  __drivers_start = .;
  KEEP(*(.uniloader_drivers))
  __drivers_end = .;
 }
 .data ALIGN(4) : {
  *(.data)
  *(.data.*)
 }
 .bss ALIGN(4) : {
  __bss_start = .;
  *(.bss)
  *(.bss.*)
  *(COMMON)
  __bss_end = .;
 }
 .stack ALIGN(0x1000) : {
  __stack_top = .;
  . += 0x10000;
  __stack_bottom = .;
 }
 __image_end = .;
 .payload ALIGN(0x1000) : {
  __payload_start = .;
  KEEP(*(.payload))
  __payload_end = .;
 }
 _end = .;
 /DISCARD/ : {
  *(.eh_frame)
  *(.eh_frame.*)
  *(.note.gnu.property)
  *(.note.gnu.build-id)
  *(.comment)
  *(.ARM.attributes)
 }
}
