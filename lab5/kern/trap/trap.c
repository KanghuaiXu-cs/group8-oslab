#include <defs.h>
#include <mmu.h>
#include <memlayout.h>
#include <clock.h>
#include <trap.h>
#include <riscv.h>
#include <stdio.h>
#include <assert.h>
#include <console.h>
#include <vmm.h>
#include <kdebug.h>
#include <unistd.h>
#include <syscall.h>
#include <error.h>
#include <sched.h>
#include <sync.h>
#include <sbi.h>

#define TICK_NUM 100

void exception_handler(struct trapframe *tf);

static void print_ticks()
{
    cprintf("%d ticks\n", TICK_NUM);
#ifdef DEBUG_GRADE
    cprintf("End of Test.\n");
    panic("EOT: kernel seems ok.");
#endif
}

/* idt_init - initialize IDT to each of the entry points in kern/trap/vectors.S */
void idt_init(void)
{
    extern void __alltraps(void);
    /* Set sscratch register to 0, indicating to exception vector that we are
     * presently executing in the kernel */
    write_csr(sscratch, 0);
    /* Set the exception vector address */
    write_csr(stvec, &__alltraps);
    /* Allow kernel to access user memory */
    set_csr(sstatus, SSTATUS_SUM);
}

/* trap_in_kernel - test if trap happened in kernel */
bool trap_in_kernel(struct trapframe *tf)
{
    return (tf->status & SSTATUS_SPP) != 0;
}

void print_trapframe(struct trapframe *tf)
{
    cprintf("trapframe at %p\n", tf);
    // cprintf("trapframe at 0x%x\n", tf);
    print_regs(&tf->gpr);
    cprintf("  status   0x%08x\n", tf->status);
    cprintf("  epc      0x%08x\n", tf->epc);
    cprintf("  tval 0x%08x\n", tf->tval);
    cprintf("  cause    0x%08x\n", tf->cause);
}

void print_regs(struct pushregs *gpr)
{
    cprintf("  zero     0x%08x\n", gpr->zero);
    cprintf("  ra       0x%08x\n", gpr->ra);
    cprintf("  sp       0x%08x\n", gpr->sp);
    cprintf("  gp       0x%08x\n", gpr->gp);
    cprintf("  tp       0x%08x\n", gpr->tp);
    cprintf("  t0       0x%08x\n", gpr->t0);
    cprintf("  t1       0x%08x\n", gpr->t1);
    cprintf("  t2       0x%08x\n", gpr->t2);
    cprintf("  s0       0x%08x\n", gpr->s0);
    cprintf("  s1       0x%08x\n", gpr->s1);
    cprintf("  a0       0x%08x\n", gpr->a0);
    cprintf("  a1       0x%08x\n", gpr->a1);
    cprintf("  a2       0x%08x\n", gpr->a2);
    cprintf("  a3       0x%08x\n", gpr->a3);
    cprintf("  a4       0x%08x\n", gpr->a4);
    cprintf("  a5       0x%08x\n", gpr->a5);
    cprintf("  a6       0x%08x\n", gpr->a6);
    cprintf("  a7       0x%08x\n", gpr->a7);
    cprintf("  s2       0x%08x\n", gpr->s2);
    cprintf("  s3       0x%08x\n", gpr->s3);
    cprintf("  s4       0x%08x\n", gpr->s4);
    cprintf("  s5       0x%08x\n", gpr->s5);
    cprintf("  s6       0x%08x\n", gpr->s6);
    cprintf("  s7       0x%08x\n", gpr->s7);
    cprintf("  s8       0x%08x\n", gpr->s8);
    cprintf("  s9       0x%08x\n", gpr->s9);
    cprintf("  s10      0x%08x\n", gpr->s10);
    cprintf("  s11      0x%08x\n", gpr->s11);
    cprintf("  t3       0x%08x\n", gpr->t3);
    cprintf("  t4       0x%08x\n", gpr->t4);
    cprintf("  t5       0x%08x\n", gpr->t5);
    cprintf("  t6       0x%08x\n", gpr->t6);
}

extern struct mm_struct *check_mm_struct;

// lab3 时钟与异常分派基础

// lab5 function4 2510789。每五个时钟 tick 请求一次重新调度。
#define TIME_SLICE_TICKS 5

/* 中断处理：时钟中断、软件中断、外部中断、未知中断。
 * 这是 lab3 的遗留代码；lab5 的 exception_handler 由模块一负责。 */
void interrupt_handler(struct trapframe *tf)
{
    uintptr_t cause = tf->cause & ~((uintptr_t)1 << 63);

    switch (cause)
    {
    case IRQ_S_TIMER:
        // 先安排下一次时钟中断。这里只登记调度请求，由用户态返回路径处理。
        clock_set_next_event();
        ticks++;
        if (current != NULL && ticks % TIME_SLICE_TICKS == 0)
        {
            current->need_resched = 1;
        }
        if (ticks % TICK_NUM == 0)
        {
            print_ticks();
        }
        break;

    case IRQ_S_SOFT:
        cprintf("Supervisor software interrupt\n");
        break;

    case IRQ_S_EXT:
        cprintf("Supervisor external interrupt\n");
        break;

    default:
        cprintf("Unknown interrupt: cause %ld\n", (intptr_t)cause);
        print_trapframe(tf);
        break;
    }
}

// lab5 function1 2510789 update exception_handler
void exception_handler(struct trapframe *tf)
{
    // tf 保存本次陷入的现场。cause 是异常原因，epc 是触发异常的指令地址。
    // trap_in_kernel() 根据保存的 SPP 判断陷入前是否处于 S 态。
    if (tf->cause == CAUSE_USER_ECALL && !trap_in_kernel(tf) && current != NULL)
    {
        // ecall 占 4 字节。先推进 epc，普通系统调用返回后就从下一条指令继续。
        tf->epc += 4;
        // syscall() 从当前陷入帧取参数，并把结果写回该陷入帧的 a0。
        syscall();
        return;
    }

    // 从用户态陷入时，按当前进程的地址空间处理读写缺页。
    if (!trap_in_kernel(tf) && current != NULL && current->mm != NULL)
    {
        if (tf->cause == CAUSE_LOAD_PAGE_FAULT || tf->cause == CAUSE_STORE_PAGE_FAULT)
        {
            // VMM 约定写缺页置位 bit 1（传 2），读缺页传 0。tval 保存访存失败的地址。
            uint32_t write = tf->cause == CAUSE_STORE_PAGE_FAULT ? 2 : 0;
            if (do_pgfault(current->mm, write, tf->tval) == 0)
            {
                // 映射修复后，保留 epc，让 CPU 重试原来的读写指令。
                return;
            }
        }
        // 无法恢复的用户异常以 -E_FAULT 结束当前进程，父进程可通过 wait 取退出码。
        do_exit(-E_FAULT);
    }
    // 内核异常等无法按用户异常处理的情况，先打印现场，再报告致命错误。
    print_trapframe(tf);
    panic("unexpected exception in supervisor mode");
}


static inline void trap_dispatch(struct trapframe *tf)
{
    if ((intptr_t)tf->cause < 0)
    {
        // interrupts
        interrupt_handler(tf);
    }
    else
    {
        // exceptions
        exception_handler(tf);
    }
}

/* *
 * trap - handles or dispatches an exception/interrupt. if and when trap() returns,
 * the code in kern/trap/trapentry.S restores the old CPU state saved in the
 * trapframe and then uses the sret instruction to return from the exception.
 * */
void trap(struct trapframe *tf)
{
    // 启动早期可能还没有 PCB，仍可通过当前陷入帧完成分派。
    if (current == NULL)
    {
        trap_dispatch(tf);
    }
    else
    {
        // 分发期间让 syscall 与 fork 能访问本次现场。分发后恢复此前的指针，以兼容嵌套陷入。
        struct trapframe *otf = current->tf;
        current->tf = tf;

        bool in_kernel = trap_in_kernel(tf);

        trap_dispatch(tf);

        current->tf = otf;
        if (!in_kernel)
        {
            // 返回用户态前，先响应 kill，再处理 yield 或时钟提出的调度请求。
            if (current->flags & PF_EXITING)
            {
                do_exit(-E_KILLED);
            }
            if (current->need_resched)
            {
                schedule();
            }
        }
    }
}

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 32 (1 lines)
// |/* idt_init - initialize IDT to each of the entry points in kern/trap/vectors.S */|
// source line 36 (2 lines)
// |    /* Set sscratch register to 0, indicating to exception vector that we are|
// |     * presently executing in the kernel */|
// source line 39 (1 lines)
// |    /* Set the exception vector address */|
// source line 41 (1 lines)
// |    /* Allow kernel to access user memory */|
// source line 45 (1 lines)
// |/* trap_in_kernel - test if trap happened in kernel */|
// source line 54 (1 lines)
// |    // cprintf("trapframe at 0x%x\n", tf);|
// source line 100 (1 lines)
// |//lab3 请补充你在lab3中的代码|
// source line 106 (2 lines)
// |/* 中断处理：时钟中断、软件中断、外部中断、未知中断。|
// | * 这是 lab3 的遗留代码；lab5 的 exception_handler 由模块一负责。 */|
// source line 142 (1 lines)
// |//lab5 function1 YOUR CODE update exception_handler|
// source line 149 (1 lines)
// |        // interrupts|
// source line 154 (1 lines)
// |        // exceptions|
// source line 159 (5 lines)
// |/* *|
// | * trap - handles or dispatches an exception/interrupt. if and when trap() returns,|
// | * the code in kern/trap/trapentry.S restores the old CPU state saved in the|
// | * trapframe and then uses the iret instruction to return from the exception.|
// | * */|
// source line 166 (1 lines)
// |    // dispatch based on what type of trap occurred|
// source line 167 (1 lines)
// |    //    cputs("some trap");|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 32 (1 lines)
// |/* idt_init - initialize IDT to each of the entry points in kern/trap/vectors.S */|
// source line 36 (2 lines)
// |    /* Set sscratch register to 0, indicating to exception vector that we are|
// |     * presently executing in the kernel */|
// source line 39 (1 lines)
// |    /* Set the exception vector address */|
// source line 41 (1 lines)
// |    /* Allow kernel to access user memory */|
// source line 45 (1 lines)
// |/* trap_in_kernel - test if trap happened in kernel */|
// source line 54 (1 lines)
// |    // cprintf("trapframe at 0x%x\n", tf);|
// source line 100 (1 lines)
// |// lab3 时钟与异常分派基础|
// source line 104 (2 lines)
// |/* 中断处理：时钟中断、软件中断、外部中断、未知中断。|
// | * 这是 lab3 的遗留代码；lab5 的 exception_handler 由模块一负责。 */|
// source line 140 (1 lines)
// |// lab5 function1 2510789 update exception_handler|
// source line 171 (1 lines)
// |        // interrupts|
// source line 176 (1 lines)
// |        // exceptions|
// source line 181 (5 lines)
// |/* *|
// | * trap - handles or dispatches an exception/interrupt. if and when trap() returns,|
// | * the code in kern/trap/trapentry.S restores the old CPU state saved in the|
// | * trapframe and then uses the sret instruction to return from the exception.|
// | * */|
// source line 188 (1 lines)
// |    // dispatch based on what type of trap occurred|
// source line 189 (1 lines)
// |    //    cputs("some trap");|
// END ARCHIVE COMMENTS lab5(2).zip
