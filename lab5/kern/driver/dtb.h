#ifndef __KERN_DRIVER_DTB_H__
#define __KERN_DRIVER_DTB_H__

#include <defs.h>

// Defined in entry.S
extern uint64_t boot_hartid;
extern uint64_t boot_dtb;

void dtb_init(void);
uint64_t get_memory_base(void);
uint64_t get_memory_size(void);

#endif /* !__KERN_DRIVER_DTB_H__ */

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 6 (1 lines)
// |// Defined in entry.S|
// source line 14 (1 lines)
// |/* !__KERN_DRIVER_DTB_H__ */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 6 (1 lines)
// |// Defined in entry.S|
// source line 14 (1 lines)
// |/* !__KERN_DRIVER_DTB_H__ */|
// END ARCHIVE COMMENTS lab5(2).zip
