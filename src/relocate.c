// SPDX-License-Identifier: BSD-1-Clause
// Copyright (c) 2026, vcvtph2ps

#include <efi.h>
#include <efi/efi_errors.h>

#define DT_NULL 0
#define DT_RELA 7
#define DT_RELASZ 8
#define DT_RELAENT 9

typedef struct {
    int64_t d_tag;
    union {
        uint64_t d_val;
        uintptr_t d_ptr;
    } d_un;
} Elf64_Dyn;

typedef struct {
    uintptr_t r_offset;
    uint64_t r_info;
    int64_t r_addend;
} Elf64_Rela;

#define ELF64_R_TYPE(i) ((i) & 0xffffffff)

#define R_X86_64_NONE 0
#define R_RISCV_NONE 0
#define R_IA64_NONE 0

#define R_X86_64_RELATIVE 8
#define R_RISCV_RELATIVE 3
#define R_IA64_REL32LSB 109
#define R_IA64_REL64LSB 111
#define R_IA64_IPLTLSB 129

#if defined(__x86_64__)
#define RELOC_NONE R_X86_64_NONE
#define RELOC_RELATIVE R_X86_64_RELATIVE
#elif defined(__riscv) && __riscv_xlen == 64
#define RELOC_NONE R_RISCV_NONE
#define RELOC_RELATIVE R_RISCV_RELATIVE
#elif defined(__ia64__)
#define RELOC_NONE R_IA64_NONE
#define RELOC_RELATIVE_32 R_IA64_REL32LSB
#define RELOC_RELATIVE R_IA64_REL64LSB
#define RELOC_IPLT R_IA64_IPLTLSB
#endif

#if defined(__ia64__)
static inline uintptr_t ia64_read_gp(void) {
    uintptr_t gp;
    __asm__ volatile("mov %0 = r1" : "=r"(gp));
    return gp;
}
#endif

EFI_STATUS theia_efi_relocate(long load_base, Elf64_Dyn* dyn) {
    uintptr_t relocation_table = 0;
    size_t relocation_table_size = 0;
    size_t relocation_entry_size = 0;

    for(size_t i = 0; dyn[i].d_tag != DT_NULL; ++i) {
        switch(dyn[i].d_tag) {
            case DT_RELA:    relocation_table = dyn[i].d_un.d_ptr + load_base; break;
            case DT_RELASZ:  relocation_table_size = dyn[i].d_un.d_val; break;
            case DT_RELAENT: relocation_entry_size = dyn[i].d_un.d_val; break;
            default:         break;
        }
    }


    if(relocation_table == 0 && relocation_table_size == 0 && relocation_entry_size == 0) {
        // nothing to relocate
        return EFI_SUCCESS;
    }

    // DT_RELA requires DT_RELASZ and DT_RELAENT to also be present
    if(relocation_table == 0 || relocation_table_size == 0 || relocation_entry_size == 0) return EFI_LOAD_ERROR;

    for(size_t offset = 0; offset + relocation_entry_size <= relocation_table_size; offset += relocation_entry_size) {
        Elf64_Rela* relocation = (Elf64_Rela*) (relocation_table + offset);
        uint64_t type = ELF64_R_TYPE(relocation->r_info);

        switch(type) {
            case RELOC_NONE: break;
#ifdef RELOC_RELATIVE_32
            case RELOC_RELATIVE_32:
                if(relocation->r_offset < 0x1000) { return EFI_LOAD_ERROR; }
                uint32_t* target32 = (uint32_t*) (load_base + relocation->r_offset);
                *target32 = (uint32_t) (load_base + relocation->r_addend);
                break;
#endif
            case RELOC_RELATIVE:
                if(relocation->r_offset < 0x1000) { return EFI_LOAD_ERROR; }
                uintptr_t* target = (uintptr_t*) (load_base + relocation->r_offset);
                *target = load_base + relocation->r_addend;
                break;
#ifdef RELOC_IPLT
            case RELOC_IPLT: {
                if(relocation->r_offset < 0x1000) { return EFI_LOAD_ERROR; }
                uintptr_t* descriptor = (uintptr_t*) (load_base + relocation->r_offset);
                descriptor[0] = load_base + relocation->r_addend;
                descriptor[1] = ia64_read_gp();
                break;
            }
#endif
            default: return EFI_LOAD_ERROR;
        }
    }

    return EFI_SUCCESS;
}
