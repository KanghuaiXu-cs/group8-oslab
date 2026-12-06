#include <clock.h>
#include <defs.h>
#include <sbi.h>
#include <stdio.h>
#include <riscv.h>

volatile size_t ticks;

static inline uint64_t get_cycles(void) {
#if __riscv_xlen == 64
    uint64_t n;
    __asm__ __volatile__("rdtime %0" : "=r"(n));
    return n;
#else
    uint32_t lo, hi, tmp;
    __asm__ __volatile__(
        "1:\n"
        "rdtimeh %0\n"
        "rdtime %1\n"
        "rdtimeh %2\n"
        "bne %0, %2, 1b"
        : "=&r"(hi), "=&r"(lo), "=&r"(tmp));
    return ((uint64_t)hi << 32) | lo;
#endif
}

static uint64_t timebase;

/* *
 * clock_init - initialize 8253 clock to interrupt 100 times per second,
 * and then enable IRQ_TIMER.
 * */
void clock_init(void) {
    // divided by 500 when using Spike(2MHz)
    // divided by 100 when using QEMU(10MHz)
    timebase = 1e7 / 100;
    clock_set_next_event();
    set_csr(sie, MIP_STIP);

    // initialize time counter 'ticks' to zero
    ticks = 0;

    cprintf("++ setup timer interrupts\n");
}

void clock_set_next_event(void) { sbi_set_timer(get_cycles() + timebase); }

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 29 (4 lines)
// |/* *|
// | * clock_init - initialize 8253 clock to interrupt 100 times per second,|
// | * and then enable IRQ_TIMER.|
// | * */|
// source line 34 (1 lines)
// |    // divided by 500 when using Spike(2MHz)|
// source line 35 (1 lines)
// |    // divided by 100 when using QEMU(10MHz)|
// source line 40 (1 lines)
// |    // initialize time counter 'ticks' to zero|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 29 (4 lines)
// |/* *|
// | * clock_init - initialize 8253 clock to interrupt 100 times per second,|
// | * and then enable IRQ_TIMER.|
// | * */|
// source line 34 (1 lines)
// |    // divided by 500 when using Spike(2MHz)|
// source line 35 (1 lines)
// |    // divided by 100 when using QEMU(10MHz)|
// source line 40 (1 lines)
// |    // initialize time counter 'ticks' to zero|
// END ARCHIVE COMMENTS lab5(2).zip
