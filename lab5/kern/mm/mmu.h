#ifndef __KERN_MM_MMU_H__
#define __KERN_MM_MMU_H__

#ifndef __ASSEMBLER__
#include <defs.h>
#endif

// A linear address 'la' has a three-part structure as follows:
//
// +--------10------+-------10-------+---------12----------+
// | Page Directory |   Page Table   | Offset within Page  |
// |      Index     |     Index      |                     |
// +----------------+----------------+---------------------+
//  \--- PDX(la) --/ \--- PTX(la) --/ \---- PGOFF(la) ----/
//  \----------- PPN(la) -----------/
//
// The PDX, PTX, PGOFF, and PPN macros decompose linear addresses as shown.
// To construct a linear address la from PDX(la), PTX(la), and PGOFF(la),
// use PGADDR(PDX(la), PTX(la), PGOFF(la)).

// RISC-V uses 32-bit virtual address to access 34-bit physical address!
// Sv32 page table entry:
// +---------12----------+--------10-------+---2----+-------8-------+
// |       PPN[1]        |      PPN[0]     |Reserved|D|A|G|U|X|W|R|V|
// +---------12----------+-----------------+--------+---------------+

/*
 * RV32Sv32 page table entry:
 * | 31 10 | 9             7 | 6 | 5 | 4  1 | 0
 *    PFN    reserved for SW   D   R   TYPE   V
 *
 * RV64Sv39 / RV64Sv48 page table entry:
 * | 63           48 | 47 10 | 9             7 | 6 | 5 | 4  1 | 0
 *   reserved for HW    PFN    reserved for SW   D   R   TYPE   V
 */

// page directory index
#define PDX1(la) ((((uintptr_t)(la)) >> PDX1SHIFT) & 0x1FF)
#define PDX0(la) ((((uintptr_t)(la)) >> PDX0SHIFT) & 0x1FF)

// page table index
#define PTX(la) ((((uintptr_t)(la)) >> PTXSHIFT) & 0x1FF)

// page number field of address
#define PPN(la) (((uintptr_t)(la)) >> PTXSHIFT)

// offset in page
#define PGOFF(la) (((uintptr_t)(la)) & 0xFFF)

// construct linear address from indexes and offset
#define PGADDR(d1, d0, t, o) ((uintptr_t)((d1) << PDX1SHIFT | (d0) << PDX0SHIFT | (t) << PTXSHIFT | (o)))

// address in page table or page directory entry
#define PTE_ADDR(pte) (((uintptr_t)(pte) & ~0x3FF) << (PTXSHIFT - PTE_PPN_SHIFT))
#define PDE_ADDR(pde) PTE_ADDR(pde)

/* page directory and page table constants */
#define NPDEENTRY 512 // page directory entries per page directory
#define NPTEENTRY 512 // page table entries per page table

#define PGSIZE 4096                 // bytes mapped by a page
#define PGSHIFT 12                  // log2(PGSIZE)
#define PTSIZE (PGSIZE * NPTEENTRY) // bytes mapped by a page directory entry
#define PTSHIFT 21                  // log2(PTSIZE)
#define PDSIZE (PTSIZE * NPDEENTRY) // bytes mapped by a page directory

#define PTXSHIFT 12  // offset of PTX in a linear address
#define PDX0SHIFT 21 // offset of PDX in a linear address
#define PDX1SHIFT 30
#define PTE_PPN_SHIFT 10 // offset of PPN in a physical address

// page table entry (PTE) fields
#define PTE_V 0x001    // Valid
#define PTE_R 0x002    // Read
#define PTE_W 0x004    // Write
#define PTE_X 0x008    // Execute
#define PTE_U 0x010    // User
#define PTE_G 0x020    // Global
#define PTE_A 0x040    // Accessed
#define PTE_D 0x080    // Dirty
#define PTE_SOFT 0x300 // Reserved for Software
#define PTE_COW  0x100 // Originally writable page shared by fork

#define PAGE_TABLE_DIR (PTE_V)
#define READ_ONLY (PTE_R | PTE_V)
#define READ_WRITE (PTE_R | PTE_W | PTE_V)
#define EXEC_ONLY (PTE_X | PTE_V)
#define READ_EXEC (PTE_R | PTE_X | PTE_V)
#define READ_WRITE_EXEC (PTE_R | PTE_W | PTE_X | PTE_V)

#define PTE_USER (PTE_R | PTE_W | PTE_X | PTE_U | PTE_V)

#endif /* !__KERN_MM_MMU_H__ */

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 8 (1 lines)
// |// A linear address 'la' has a three-part structure as follows:|
// source line 9 (1 lines)
// |//|
// source line 10 (1 lines)
// |// +--------10------+-------10-------+---------12----------+|
// source line 11 (1 lines)
// |// | Page Directory |   Page Table   | Offset within Page  ||
// source line 12 (1 lines)
// |// |      Index     |     Index      |                     ||
// source line 13 (1 lines)
// |// +----------------+----------------+---------------------+|
// source line 14 (1 lines)
// |//  \--- PDX(la) --/ \--- PTX(la) --/ \---- PGOFF(la) ----/|
// source line 15 (1 lines)
// |//  \----------- PPN(la) -----------/|
// source line 16 (1 lines)
// |//|
// source line 17 (1 lines)
// |// The PDX, PTX, PGOFF, and PPN macros decompose linear addresses as shown.|
// source line 18 (1 lines)
// |// To construct a linear address la from PDX(la), PTX(la), and PGOFF(la),|
// source line 19 (1 lines)
// |// use PGADDR(PDX(la), PTX(la), PGOFF(la)).|
// source line 21 (1 lines)
// |// RISC-V uses 32-bit virtual address to access 34-bit physical address!|
// source line 22 (1 lines)
// |// Sv32 page table entry:|
// source line 23 (1 lines)
// |// +---------12----------+--------10-------+---2----+-------8-------+|
// source line 24 (1 lines)
// |// |       PPN[1]        |      PPN[0]     |Reserved|D|A|G|U|X|W|R|V||
// source line 25 (1 lines)
// |// +---------12----------+-----------------+--------+---------------+|
// source line 27 (9 lines)
// |/*|
// | * RV32Sv32 page table entry:|
// | * | 31 10 | 9             7 | 6 | 5 | 4  1 | 0|
// | *    PFN    reserved for SW   D   R   TYPE   V|
// | *|
// | * RV64Sv39 / RV64Sv48 page table entry:|
// | * | 63           48 | 47 10 | 9             7 | 6 | 5 | 4  1 | 0|
// | *   reserved for HW    PFN    reserved for SW   D   R   TYPE   V|
// | */|
// source line 37 (1 lines)
// |// page directory index|
// source line 41 (1 lines)
// |// page table index|
// source line 44 (1 lines)
// |// page number field of address|
// source line 47 (1 lines)
// |// offset in page|
// source line 50 (1 lines)
// |// construct linear address from indexes and offset|
// source line 53 (1 lines)
// |// address in page table or page directory entry|
// source line 57 (1 lines)
// |/* page directory and page table constants */|
// source line 58 (1 lines)
// |// page directory entries per page directory|
// source line 59 (1 lines)
// |// page table entries per page table|
// source line 61 (1 lines)
// |// bytes mapped by a page|
// source line 62 (1 lines)
// |// log2(PGSIZE)|
// source line 63 (1 lines)
// |// bytes mapped by a page directory entry|
// source line 64 (1 lines)
// |// log2(PTSIZE)|
// source line 65 (1 lines)
// |// bytes mapped by a page directory|
// source line 67 (1 lines)
// |// offset of PTX in a linear address|
// source line 68 (1 lines)
// |// offset of PDX in a linear address|
// source line 70 (1 lines)
// |// offset of PPN in a physical address|
// source line 72 (1 lines)
// |// page table entry (PTE) fields|
// source line 73 (1 lines)
// |// Valid|
// source line 74 (1 lines)
// |// Read|
// source line 75 (1 lines)
// |// Write|
// source line 76 (1 lines)
// |// Execute|
// source line 77 (1 lines)
// |// User|
// source line 78 (1 lines)
// |// Global|
// source line 79 (1 lines)
// |// Accessed|
// source line 80 (1 lines)
// |// Dirty|
// source line 81 (1 lines)
// |// Reserved for Software|
// source line 92 (1 lines)
// |/* !__KERN_MM_MMU_H__ */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 8 (1 lines)
// |// A linear address 'la' has a three-part structure as follows:|
// source line 9 (1 lines)
// |//|
// source line 10 (1 lines)
// |// +--------10------+-------10-------+---------12----------+|
// source line 11 (1 lines)
// |// | Page Directory |   Page Table   | Offset within Page  ||
// source line 12 (1 lines)
// |// |      Index     |     Index      |                     ||
// source line 13 (1 lines)
// |// +----------------+----------------+---------------------+|
// source line 14 (1 lines)
// |//  \--- PDX(la) --/ \--- PTX(la) --/ \---- PGOFF(la) ----/|
// source line 15 (1 lines)
// |//  \----------- PPN(la) -----------/|
// source line 16 (1 lines)
// |//|
// source line 17 (1 lines)
// |// The PDX, PTX, PGOFF, and PPN macros decompose linear addresses as shown.|
// source line 18 (1 lines)
// |// To construct a linear address la from PDX(la), PTX(la), and PGOFF(la),|
// source line 19 (1 lines)
// |// use PGADDR(PDX(la), PTX(la), PGOFF(la)).|
// source line 21 (1 lines)
// |// RISC-V uses 32-bit virtual address to access 34-bit physical address!|
// source line 22 (1 lines)
// |// Sv32 page table entry:|
// source line 23 (1 lines)
// |// +---------12----------+--------10-------+---2----+-------8-------+|
// source line 24 (1 lines)
// |// |       PPN[1]        |      PPN[0]     |Reserved|D|A|G|U|X|W|R|V||
// source line 25 (1 lines)
// |// +---------12----------+-----------------+--------+---------------+|
// source line 27 (9 lines)
// |/*|
// | * RV32Sv32 page table entry:|
// | * | 31 10 | 9             7 | 6 | 5 | 4  1 | 0|
// | *    PFN    reserved for SW   D   R   TYPE   V|
// | *|
// | * RV64Sv39 / RV64Sv48 page table entry:|
// | * | 63           48 | 47 10 | 9             7 | 6 | 5 | 4  1 | 0|
// | *   reserved for HW    PFN    reserved for SW   D   R   TYPE   V|
// | */|
// source line 37 (1 lines)
// |// page directory index|
// source line 41 (1 lines)
// |// page table index|
// source line 44 (1 lines)
// |// page number field of address|
// source line 47 (1 lines)
// |// offset in page|
// source line 50 (1 lines)
// |// construct linear address from indexes and offset|
// source line 53 (1 lines)
// |// address in page table or page directory entry|
// source line 57 (1 lines)
// |/* page directory and page table constants */|
// source line 58 (1 lines)
// |// page directory entries per page directory|
// source line 59 (1 lines)
// |// page table entries per page table|
// source line 61 (1 lines)
// |// bytes mapped by a page|
// source line 62 (1 lines)
// |// log2(PGSIZE)|
// source line 63 (1 lines)
// |// bytes mapped by a page directory entry|
// source line 64 (1 lines)
// |// log2(PTSIZE)|
// source line 65 (1 lines)
// |// bytes mapped by a page directory|
// source line 67 (1 lines)
// |// offset of PTX in a linear address|
// source line 68 (1 lines)
// |// offset of PDX in a linear address|
// source line 70 (1 lines)
// |// offset of PPN in a physical address|
// source line 72 (1 lines)
// |// page table entry (PTE) fields|
// source line 73 (1 lines)
// |// Valid|
// source line 74 (1 lines)
// |// Read|
// source line 75 (1 lines)
// |// Write|
// source line 76 (1 lines)
// |// Execute|
// source line 77 (1 lines)
// |// User|
// source line 78 (1 lines)
// |// Global|
// source line 79 (1 lines)
// |// Accessed|
// source line 80 (1 lines)
// |// Dirty|
// source line 81 (1 lines)
// |// Reserved for Software|
// source line 82 (1 lines)
// |// Originally writable page shared by fork|
// source line 93 (1 lines)
// |/* !__KERN_MM_MMU_H__ */|
// END ARCHIVE COMMENTS lab5(2).zip
