#include <defs.h>
#include <stdio.h>
#include <string.h>
#include <console.h>
#include <kdebug.h>
#include <picirq.h>
#include <trap.h>
#include <clock.h>
#include <intr.h>
#include <pmm.h>
#include <vmm.h>
#include <proc.h>
#include <kmonitor.h>
#include <dtb.h>

int kern_init(void) __attribute__((noreturn));
void grade_backtrace(void);

int kern_init(void)
{
    extern char edata[], end[];
    memset(edata, 0, end - edata);
    dtb_init();
    cons_init(); // init the console

    const char *message = "(THU.CST) os is loading ...";
    cprintf("%s\n\n", message);

    print_kerninfo();

    // grade_backtrace();

    pmm_init(); // init physical memory management

    pic_init(); // init interrupt controller
    idt_init(); // init interrupt descriptor table

    vmm_init();  // init virtual memory management
    proc_init(); // init process table

    clock_init();  // init clock interrupt
    intr_enable(); // enable irq interrupt

    cpu_idle(); // run idle process
}

static void
lab1_print_cur_status(void)
{
    static int round = 0;
    round++;
}

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 24 (1 lines)
// |// init the console|
// source line 31 (1 lines)
// |    // grade_backtrace();|
// source line 33 (1 lines)
// |// init physical memory management|
// source line 35 (1 lines)
// |// init interrupt controller|
// source line 36 (1 lines)
// |// init interrupt descriptor table|
// source line 38 (1 lines)
// |// init virtual memory management|
// source line 39 (1 lines)
// |// init process table|
// source line 41 (1 lines)
// |// init clock interrupt|
// source line 42 (1 lines)
// |// enable irq interrupt|
// source line 44 (1 lines)
// |// run idle process|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 24 (1 lines)
// |// init the console|
// source line 31 (1 lines)
// |    // grade_backtrace();|
// source line 33 (1 lines)
// |// init physical memory management|
// source line 35 (1 lines)
// |// init interrupt controller|
// source line 36 (1 lines)
// |// init interrupt descriptor table|
// source line 38 (1 lines)
// |// init virtual memory management|
// source line 39 (1 lines)
// |// init process table|
// source line 41 (1 lines)
// |// init clock interrupt|
// source line 42 (1 lines)
// |// enable irq interrupt|
// source line 44 (1 lines)
// |// run idle process|
// END ARCHIVE COMMENTS lab5(2).zip
