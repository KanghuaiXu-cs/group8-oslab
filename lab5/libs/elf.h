#ifndef __LIBS_ELF_H__
#define __LIBS_ELF_H__

#include <defs.h>

#define ELF_MAGIC   0x464C457FU         // "\x7FELF" in little endian

/* file header */
struct elfhdr {
    uint32_t e_magic;     // must equal ELF_MAGIC
    uint8_t e_elf[12];
    uint16_t e_type;      // 1=relocatable, 2=executable, 3=shared object, 4=core image
    uint16_t e_machine;   // 3=x86, 4=68K, etc.
    uint32_t e_version;   // file version, always 1
    uint64_t e_entry;     // entry point if executable
    uint64_t e_phoff;     // file position of program header or 0
    uint64_t e_shoff;     // file position of section header or 0
    uint32_t e_flags;     // architecture-specific flags, usually 0
    uint16_t e_ehsize;    // size of this elf header
    uint16_t e_phentsize; // size of an entry in program header
    uint16_t e_phnum;     // number of entries in program header or 0
    uint16_t e_shentsize; // size of an entry in section header
    uint16_t e_shnum;     // number of entries in section header or 0
    uint16_t e_shstrndx;  // section number that contains section name strings
};

/* program section header */
struct proghdr {
    uint32_t p_type;   // loadable code or data, dynamic linking info,etc.
    uint32_t p_flags;  // read/write/execute bits
    uint64_t p_offset; // file offset of segment
    uint64_t p_va;     // virtual address to map segment
    uint64_t p_pa;     // physical address, not used
    uint64_t p_filesz; // size of segment in file
    uint64_t p_memsz;  // size of segment in memory (bigger if contains bss）
    uint64_t p_align;  // required alignment, invariably hardware page size
};

/* values for Proghdr::p_type */
#define ELF_PT_LOAD                     1

/* flag bits for Proghdr::p_flags */
#define ELF_PF_X                        1
#define ELF_PF_W                        2
#define ELF_PF_R                        4

#endif /* !__LIBS_ELF_H__ */

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 6 (1 lines)
// |// "\x7FELF" in little endian|
// source line 8 (1 lines)
// |/* file header */|
// source line 10 (1 lines)
// |// must equal ELF_MAGIC|
// source line 12 (1 lines)
// |// 1=relocatable, 2=executable, 3=shared object, 4=core image|
// source line 13 (1 lines)
// |// 3=x86, 4=68K, etc.|
// source line 14 (1 lines)
// |// file version, always 1|
// source line 15 (1 lines)
// |// entry point if executable|
// source line 16 (1 lines)
// |// file position of program header or 0|
// source line 17 (1 lines)
// |// file position of section header or 0|
// source line 18 (1 lines)
// |// architecture-specific flags, usually 0|
// source line 19 (1 lines)
// |// size of this elf header|
// source line 20 (1 lines)
// |// size of an entry in program header|
// source line 21 (1 lines)
// |// number of entries in program header or 0|
// source line 22 (1 lines)
// |// size of an entry in section header|
// source line 23 (1 lines)
// |// number of entries in section header or 0|
// source line 24 (1 lines)
// |// section number that contains section name strings|
// source line 27 (1 lines)
// |/* program section header */|
// source line 29 (1 lines)
// |// loadable code or data, dynamic linking info,etc.|
// source line 30 (1 lines)
// |// read/write/execute bits|
// source line 31 (1 lines)
// |// file offset of segment|
// source line 32 (1 lines)
// |// virtual address to map segment|
// source line 33 (1 lines)
// |// physical address, not used|
// source line 34 (1 lines)
// |// size of segment in file|
// source line 35 (1 lines)
// |// size of segment in memory (bigger if contains bss）|
// source line 36 (1 lines)
// |// required alignment, invariably hardware page size|
// source line 39 (1 lines)
// |/* values for Proghdr::p_type */|
// source line 42 (1 lines)
// |/* flag bits for Proghdr::p_flags */|
// source line 47 (1 lines)
// |/* !__LIBS_ELF_H__ */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 6 (1 lines)
// |// "\x7FELF" in little endian|
// source line 8 (1 lines)
// |/* file header */|
// source line 10 (1 lines)
// |// must equal ELF_MAGIC|
// source line 12 (1 lines)
// |// 1=relocatable, 2=executable, 3=shared object, 4=core image|
// source line 13 (1 lines)
// |// 3=x86, 4=68K, etc.|
// source line 14 (1 lines)
// |// file version, always 1|
// source line 15 (1 lines)
// |// entry point if executable|
// source line 16 (1 lines)
// |// file position of program header or 0|
// source line 17 (1 lines)
// |// file position of section header or 0|
// source line 18 (1 lines)
// |// architecture-specific flags, usually 0|
// source line 19 (1 lines)
// |// size of this elf header|
// source line 20 (1 lines)
// |// size of an entry in program header|
// source line 21 (1 lines)
// |// number of entries in program header or 0|
// source line 22 (1 lines)
// |// size of an entry in section header|
// source line 23 (1 lines)
// |// number of entries in section header or 0|
// source line 24 (1 lines)
// |// section number that contains section name strings|
// source line 27 (1 lines)
// |/* program section header */|
// source line 29 (1 lines)
// |// loadable code or data, dynamic linking info,etc.|
// source line 30 (1 lines)
// |// read/write/execute bits|
// source line 31 (1 lines)
// |// file offset of segment|
// source line 32 (1 lines)
// |// virtual address to map segment|
// source line 33 (1 lines)
// |// physical address, not used|
// source line 34 (1 lines)
// |// size of segment in file|
// source line 35 (1 lines)
// |// size of segment in memory (bigger if contains bss）|
// source line 36 (1 lines)
// |// required alignment, invariably hardware page size|
// source line 39 (1 lines)
// |/* values for Proghdr::p_type */|
// source line 42 (1 lines)
// |/* flag bits for Proghdr::p_flags */|
// source line 47 (1 lines)
// |/* !__LIBS_ELF_H__ */|
// END ARCHIVE COMMENTS lab5(2).zip
