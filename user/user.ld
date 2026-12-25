/* Link script for Qodora user programs: loaded at 32 MB virtual,
   inside the kernel's identity-mapped RAM, pages marked CPL3. */
ENTRY(_start)
SECTIONS
{
    . = 0x02000000;
    .text   : ALIGN(4K) { *(.text*) }
    .rodata : ALIGN(4K) { *(.rodata*) }
    .data   : ALIGN(4K) { *(.data*) }
    .bss    : ALIGN(4K) { *(COMMON) *(.bss*) }
    /DISCARD/ : { *(.note*) *(.eh_frame*) *(.comment*) }
}
