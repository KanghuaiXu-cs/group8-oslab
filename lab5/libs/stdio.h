#ifndef __LIBS_STDIO_H__
#define __LIBS_STDIO_H__

#include <defs.h>
#include <stdarg.h>

/* kern/libs/stdio.c */
int cprintf(const char *fmt, ...);
int vcprintf(const char *fmt, va_list ap);
void cputchar(int c);
int cputs(const char *str);
int getchar(void);

/* kern/libs/readline.c */
char *readline(const char *prompt);

/* libs/printfmt.c */
void printfmt(void (*putch)(int, void *), void *putdat, const char *fmt, ...);
void vprintfmt(void (*putch)(int, void *), void *putdat, const char *fmt, va_list ap);
int snprintf(char *str, size_t size, const char *fmt, ...);
int vsnprintf(char *str, size_t size, const char *fmt, va_list ap);

#endif /* !__LIBS_STDIO_H__ */

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 7 (1 lines)
// |/* kern/libs/stdio.c */|
// source line 14 (1 lines)
// |/* kern/libs/readline.c */|
// source line 17 (1 lines)
// |/* libs/printfmt.c */|
// source line 23 (1 lines)
// |/* !__LIBS_STDIO_H__ */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 7 (1 lines)
// |/* kern/libs/stdio.c */|
// source line 14 (1 lines)
// |/* kern/libs/readline.c */|
// source line 17 (1 lines)
// |/* libs/printfmt.c */|
// source line 23 (1 lines)
// |/* !__LIBS_STDIO_H__ */|
// END ARCHIVE COMMENTS lab5(2).zip
