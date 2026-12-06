#ifndef __KERN_DEBUG_KDEBUG_H__
#define __KERN_DEBUG_KDEBUG_H__

#include <defs.h>
#include <trap.h>

void print_kerninfo(void);
void print_stackframe(void);
void print_debuginfo(uintptr_t eip);

#endif /* !__KERN_DEBUG_KDEBUG_H__ */

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 11 (1 lines)
// |/* !__KERN_DEBUG_KDEBUG_H__ */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 11 (1 lines)
// |/* !__KERN_DEBUG_KDEBUG_H__ */|
// END ARCHIVE COMMENTS lab5(2).zip
