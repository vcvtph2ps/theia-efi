// SPDX-License-Identifier: BSD-1-Clause
// Copyright (c) 2026, vcvtph2ps

// WARNING: This file can expose you to Itanium assembly, which is known to the State of California to cause cancer.
// I tried my best to document this, because I'm not going to understand any of this in like, 5 hours
#include "entry-common.S"

.section .text
.psr abi64
.psr lsb
.lsb

.balign 0x1000
.globl _start_func


// Because of itanium plabels, gp is already loaded with the runtime value of __gp
// in0 = EFI_HANDLE ImageHandle
// in1 = EFI_SYSTEM_TABLE *SystemTable
.proc _start_func
_start_func:
    // IA-64 functions explicitly allocate a register frame, we reserve 2 incoming arguments, 4 local registers, 2 outgoing registers, 0 rotating registers
    alloc loc0 = ar.pfs, 2, 4, 2, 0

    // Save the return address and arguments into locals
    mov loc1 = rp
    mov loc2 = in0 // ImageHandle
    mov loc3 = in1 // SystemTable

    // just in case the loader didn't, we need to zero the gap between SizeOfRawData and VirtualSize
    // @gprel gives us the signed offset to the symbol from gp
    movl r16 = @gprel(__bss_start)
    movl r17 = @gprel(__bss_end)
    ;;
    // get the absolute address of the symbols
    add r16 = r16, gp
    add r17 = r17, gp
    ;;
    // Zero bss
1:
    cmp.eq p6, p0 = r16, r17
(p6) br.cond.sptk.few 2f
    st8 [r16] = r0
    add r16 = 8, r16
    br.cond.sptk.few 1b
2:

    // Relocate
    movl out0 = @gprel(__image_base)
    movl out1 = @gprel(_DYNAMIC)
    ;;
    add out0 = out0, gp
    add out1 = out1, gp

    br.call.sptk.few rp = theia_efi_relocate
    ;;

    // If relocate failed, return to efi firmware
    cmp.ne p6, p0 = r0, r8
(p6) br.cond.sptk.few .Lexit

    // Call our entry point
    mov out0 = loc2
    mov out1 = loc3
    br.call.sptk.few rp = efi_main

.Lexit:
    // Restore the caller's frame and return address, then return
    mov ar.pfs = loc0
    mov rp = loc1
    ;;
    br.ret.sptk.few rp
.endp _start_func


.section .plabel, "a", %progbits
.balign 16
.globl _start
_start:
    data8 _start_func
    data8 __gp

.section .dummy_reloc, "a", %progbits
.balign 4
reloc:
    data4 _start // Page RVA
    data4 12 // Block Size (2*4+2*2), must be aligned by 32 Bits
    data2 (10 << 12) + 0 // IMAGE_REL_BASED_DIR64, offset 0
    data2 (10 << 12) + 8 // IMAGE_REL_BASED_DIR64, offset 8

.section .note.GNU-stack, "", %progbits
