ENTRY(captureBanks)
SECTIONS {
 .text 0x80134000 : { *(.text .text.*) }
 .calibration 0x80226ad4 : { *(.calibration) }
 .unused : { *(.data* .bss* .rodata*) }
 /DISCARD/ : { *(.MIPS.abiflags .reginfo .got .pdr .mdebug.*) }
 ASSERT(SIZEOF(.text) <= 0x3000, "model code exceeds test area")
 ASSERT(SIZEOF(.calibration) == 4, "expected one instruction")
 ASSERT(SIZEOF(.unused) == 0, "unmodeled data")
}
