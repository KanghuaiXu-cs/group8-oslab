#include <defs.h>
#include <stdio.h>
#include <intr.h>
#include <kmonitor.h>
#include <sbi.h>

static bool is_panic = 0;

/* *
 * __panic - __panic is called on unresolvable fatal errors. it prints
 * "panic: 'message'", and then enters the kernel monitor.
 * */
void __panic(const char *file, int line, const char *fmt, ...)
{
    if (is_panic)
    {
        goto panic_dead;
    }
    is_panic = 1;

    // print the 'message'
    va_list ap;
    va_start(ap, fmt);
    cprintf("kernel panic at %s:%d:\n    ", file, line);
    vcprintf(fmt, ap);
    cprintf("\n");
    va_end(ap);

panic_dead:
    // No debug monitor here
    sbi_shutdown();
    intr_disable();
    while (1)
    {
        kmonitor(NULL);
    }
}

/* __warn - like panic, but don't */
void __warn(const char *file, int line, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    cprintf("kernel warning at %s:%d:\n    ", file, line);
    vcprintf(fmt, ap);
    cprintf("\n");
    va_end(ap);
}

bool is_kernel_panic(void)
{
    return is_panic;
}

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 9 (4 lines)
// |/* *|
// | * __panic - __panic is called on unresolvable fatal errors. it prints|
// | * "panic: 'message'", and then enters the kernel monitor.|
// | * */|
// source line 21 (1 lines)
// |    // print the 'message'|
// source line 30 (1 lines)
// |    // No debug monitor here|
// source line 39 (1 lines)
// |/* __warn - like panic, but don't */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 9 (4 lines)
// |/* *|
// | * __panic - __panic is called on unresolvable fatal errors. it prints|
// | * "panic: 'message'", and then enters the kernel monitor.|
// | * */|
// source line 21 (1 lines)
// |    // print the 'message'|
// source line 30 (1 lines)
// |    // No debug monitor here|
// source line 39 (1 lines)
// |/* __warn - like panic, but don't */|
// END ARCHIVE COMMENTS lab5(2).zip
