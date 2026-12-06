#ifndef __KERN_DEBUG_ASSERT_H__
#define __KERN_DEBUG_ASSERT_H__

#include <defs.h>

void __warn(const char *file, int line, const char *fmt, ...);
void __noreturn __panic(const char *file, int line, const char *fmt, ...);

#define warn(...)                                       \
    __warn(__FILE__, __LINE__, __VA_ARGS__)

#define panic(...)                                      \
    __panic(__FILE__, __LINE__, __VA_ARGS__)

#define assert(x)                                       \
    do {                                                \
        if (!(x)) {                                     \
            panic("assertion failed: %s", #x);          \
        }                                               \
    } while (0)

// static_assert(x) will generate a compile-time error if 'x' is false.
#define static_assert(x)                                \
    switch (x) { case 0: case (x): ; }

#endif /* !__KERN_DEBUG_ASSERT_H__ */

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 22 (1 lines)
// |// static_assert(x) will generate a compile-time error if 'x' is false.|
// source line 26 (1 lines)
// |/* !__KERN_DEBUG_ASSERT_H__ */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 22 (1 lines)
// |// static_assert(x) will generate a compile-time error if 'x' is false.|
// source line 26 (1 lines)
// |/* !__KERN_DEBUG_ASSERT_H__ */|
// END ARCHIVE COMMENTS lab5(2).zip
