#include <defs.h>
#include <stdio.h>
#include <syscall.h>

/* *
 * cputch - writes a single character @c to stdout, and it will
 * increace the value of counter pointed by @cnt.
 * */
static void
cputch(int c, int *cnt) {
    sys_putc(c);
    (*cnt) ++;
}

/* *
 * vcprintf - format a string and writes it to stdout
 *
 * The return value is the number of characters which would be
 * written to stdout.
 *
 * Call this function if you are already dealing with a va_list.
 * Or you probably want cprintf() instead.
 * */
int
vcprintf(const char *fmt, va_list ap) {
    int cnt = 0;
    vprintfmt((void*)cputch, &cnt, fmt, ap);
    return cnt;
}

/* *
 * cprintf - formats a string and writes it to stdout
 *
 * The return value is the number of characters which would be
 * written to stdout.
 * */
int
cprintf(const char *fmt, ...) {
    va_list ap;

    va_start(ap, fmt);
    int cnt = vcprintf(fmt, ap);
    va_end(ap);

    return cnt;
}

/* *
 * cputs- writes the string pointed by @str to stdout and
 * appends a newline character.
 * */
int
cputs(const char *str) {
    int cnt = 0;
    char c;
    while ((c = *str ++) != '\0') {
        cputch(c, &cnt);
    }
    cputch('\n', &cnt);
    return cnt;
}

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 5 (4 lines)
// |/* *|
// | * cputch - writes a single character @c to stdout, and it will|
// | * increace the value of counter pointed by @cnt.|
// | * */|
// source line 15 (9 lines)
// |/* *|
// | * vcprintf - format a string and writes it to stdout|
// | *|
// | * The return value is the number of characters which would be|
// | * written to stdout.|
// | *|
// | * Call this function if you are already dealing with a va_list.|
// | * Or you probably want cprintf() instead.|
// | * */|
// source line 31 (6 lines)
// |/* *|
// | * cprintf - formats a string and writes it to stdout|
// | *|
// | * The return value is the number of characters which would be|
// | * written to stdout.|
// | * */|
// source line 48 (4 lines)
// |/* *|
// | * cputs- writes the string pointed by @str to stdout and|
// | * appends a newline character.|
// | * */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 5 (4 lines)
// |/* *|
// | * cputch - writes a single character @c to stdout, and it will|
// | * increace the value of counter pointed by @cnt.|
// | * */|
// source line 15 (9 lines)
// |/* *|
// | * vcprintf - format a string and writes it to stdout|
// | *|
// | * The return value is the number of characters which would be|
// | * written to stdout.|
// | *|
// | * Call this function if you are already dealing with a va_list.|
// | * Or you probably want cprintf() instead.|
// | * */|
// source line 31 (6 lines)
// |/* *|
// | * cprintf - formats a string and writes it to stdout|
// | *|
// | * The return value is the number of characters which would be|
// | * written to stdout.|
// | * */|
// source line 48 (4 lines)
// |/* *|
// | * cputs- writes the string pointed by @str to stdout and|
// | * appends a newline character.|
// | * */|
// END ARCHIVE COMMENTS lab5(2).zip
