#ifndef __LIBS_STDARG_H__
#define __LIBS_STDARG_H__

/* compiler provides size of save area */
typedef __builtin_va_list va_list;

#define va_start(ap, last)              (__builtin_va_start(ap, last))
#define va_arg(ap, type)                (__builtin_va_arg(ap, type))
#define va_end(ap)                      /*nothing*/

#endif /* !__LIBS_STDARG_H__ */

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 4 (1 lines)
// |/* compiler provides size of save area */|
// source line 9 (1 lines)
// |/*nothing*/|
// source line 11 (1 lines)
// |/* !__LIBS_STDARG_H__ */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 4 (1 lines)
// |/* compiler provides size of save area */|
// source line 9 (1 lines)
// |/*nothing*/|
// source line 11 (1 lines)
// |/* !__LIBS_STDARG_H__ */|
// END ARCHIVE COMMENTS lab5(2).zip
