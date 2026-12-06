#ifndef __KERN_TRAP_TRAP_H__
#define __KERN_TRAP_TRAP_H__

#include <defs.h>

struct pushregs
{
    uintptr_t zero; // Hard-wired zero
    uintptr_t ra;   // Return address
    uintptr_t sp;   // Stack pointer
    uintptr_t gp;   // Global pointer
    uintptr_t tp;   // Thread pointer
    uintptr_t t0;   // Temporary
    uintptr_t t1;   // Temporary
    uintptr_t t2;   // Temporary
    uintptr_t s0;   // Saved register/frame pointer
    uintptr_t s1;   // Saved register
    uintptr_t a0;   // Function argument/return value
    uintptr_t a1;   // Function argument/return value
    uintptr_t a2;   // Function argument
    uintptr_t a3;   // Function argument
    uintptr_t a4;   // Function argument
    uintptr_t a5;   // Function argument
    uintptr_t a6;   // Function argument
    uintptr_t a7;   // Function argument
    uintptr_t s2;   // Saved register
    uintptr_t s3;   // Saved register
    uintptr_t s4;   // Saved register
    uintptr_t s5;   // Saved register
    uintptr_t s6;   // Saved register
    uintptr_t s7;   // Saved register
    uintptr_t s8;   // Saved register
    uintptr_t s9;   // Saved register
    uintptr_t s10;  // Saved register
    uintptr_t s11;  // Saved register
    uintptr_t t3;   // Temporary
    uintptr_t t4;   // Temporary
    uintptr_t t5;   // Temporary
    uintptr_t t6;   // Temporary
};

struct trapframe
{
    struct pushregs gpr;
    uintptr_t status;
    uintptr_t epc;
    uintptr_t tval;
    uintptr_t cause;
};

void trap(struct trapframe *tf);
void idt_init(void);
void print_trapframe(struct trapframe *tf);
void print_regs(struct pushregs *gpr);
bool trap_in_kernel(struct trapframe *tf);

#endif /* !__KERN_TRAP_TRAP_H__ */

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 8 (1 lines)
// |// Hard-wired zero|
// source line 9 (1 lines)
// |// Return address|
// source line 10 (1 lines)
// |// Stack pointer|
// source line 11 (1 lines)
// |// Global pointer|
// source line 12 (1 lines)
// |// Thread pointer|
// source line 13 (1 lines)
// |// Temporary|
// source line 14 (1 lines)
// |// Temporary|
// source line 15 (1 lines)
// |// Temporary|
// source line 16 (1 lines)
// |// Saved register/frame pointer|
// source line 17 (1 lines)
// |// Saved register|
// source line 18 (1 lines)
// |// Function argument/return value|
// source line 19 (1 lines)
// |// Function argument/return value|
// source line 20 (1 lines)
// |// Function argument|
// source line 21 (1 lines)
// |// Function argument|
// source line 22 (1 lines)
// |// Function argument|
// source line 23 (1 lines)
// |// Function argument|
// source line 24 (1 lines)
// |// Function argument|
// source line 25 (1 lines)
// |// Function argument|
// source line 26 (1 lines)
// |// Saved register|
// source line 27 (1 lines)
// |// Saved register|
// source line 28 (1 lines)
// |// Saved register|
// source line 29 (1 lines)
// |// Saved register|
// source line 30 (1 lines)
// |// Saved register|
// source line 31 (1 lines)
// |// Saved register|
// source line 32 (1 lines)
// |// Saved register|
// source line 33 (1 lines)
// |// Saved register|
// source line 34 (1 lines)
// |// Saved register|
// source line 35 (1 lines)
// |// Saved register|
// source line 36 (1 lines)
// |// Temporary|
// source line 37 (1 lines)
// |// Temporary|
// source line 38 (1 lines)
// |// Temporary|
// source line 39 (1 lines)
// |// Temporary|
// source line 57 (1 lines)
// |/* !__KERN_TRAP_TRAP_H__ */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 8 (1 lines)
// |// Hard-wired zero|
// source line 9 (1 lines)
// |// Return address|
// source line 10 (1 lines)
// |// Stack pointer|
// source line 11 (1 lines)
// |// Global pointer|
// source line 12 (1 lines)
// |// Thread pointer|
// source line 13 (1 lines)
// |// Temporary|
// source line 14 (1 lines)
// |// Temporary|
// source line 15 (1 lines)
// |// Temporary|
// source line 16 (1 lines)
// |// Saved register/frame pointer|
// source line 17 (1 lines)
// |// Saved register|
// source line 18 (1 lines)
// |// Function argument/return value|
// source line 19 (1 lines)
// |// Function argument/return value|
// source line 20 (1 lines)
// |// Function argument|
// source line 21 (1 lines)
// |// Function argument|
// source line 22 (1 lines)
// |// Function argument|
// source line 23 (1 lines)
// |// Function argument|
// source line 24 (1 lines)
// |// Function argument|
// source line 25 (1 lines)
// |// Function argument|
// source line 26 (1 lines)
// |// Saved register|
// source line 27 (1 lines)
// |// Saved register|
// source line 28 (1 lines)
// |// Saved register|
// source line 29 (1 lines)
// |// Saved register|
// source line 30 (1 lines)
// |// Saved register|
// source line 31 (1 lines)
// |// Saved register|
// source line 32 (1 lines)
// |// Saved register|
// source line 33 (1 lines)
// |// Saved register|
// source line 34 (1 lines)
// |// Saved register|
// source line 35 (1 lines)
// |// Saved register|
// source line 36 (1 lines)
// |// Temporary|
// source line 37 (1 lines)
// |// Temporary|
// source line 38 (1 lines)
// |// Temporary|
// source line 39 (1 lines)
// |// Temporary|
// source line 57 (1 lines)
// |/* !__KERN_TRAP_TRAP_H__ */|
// END ARCHIVE COMMENTS lab5(2).zip
