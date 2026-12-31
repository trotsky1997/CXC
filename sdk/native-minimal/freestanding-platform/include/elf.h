// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__ || !defined(__linux__) || !defined(__x86_64__) || !defined(__CX_NATIVE_SYSTEM_ABI__)
#error "requires explicit Native Linux x86-64 system ABI"
#endif
#define ELFMAG "\177ELF"
#define SELFMAG 4
#define EI_CLASS 4
#define EI_DATA 5
#define ELFCLASS64 2
#define ELFDATA2LSB 1
#define EM_X86_64 62
#define ET_EXEC 2
#define ET_DYN 3
#define PT_LOAD 1
#define PF_X 1
struct Elf64_Ehdr {
    unsigned char e_ident[16];
    unsigned short e_type,e_machine;
    unsigned e_version;
    unsigned long e_entry,e_phoff,e_shoff;
    unsigned e_flags;
    unsigned short e_ehsize,e_phentsize,e_phnum,e_shentsize,e_shnum,e_shstrndx;
};
struct Elf64_Phdr {
    unsigned p_type,p_flags;
    unsigned long p_offset,p_vaddr,p_paddr,p_filesz,p_memsz,p_align;
};
static_assert(sizeof(Elf64_Ehdr)==64 && __builtin_offsetof(Elf64_Ehdr,e_phoff)==32);
static_assert(sizeof(Elf64_Phdr)==56 && __builtin_offsetof(Elf64_Phdr,p_filesz)==32);
