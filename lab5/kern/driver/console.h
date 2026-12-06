#ifndef __KERN_DRIVER_CONSOLE_H__
#define __KERN_DRIVER_CONSOLE_H__

void cons_init(void);
void cons_putc(int c);
int cons_getc(void);
void serial_intr(void);
void kbd_intr(void);

#endif /* !__KERN_DRIVER_CONSOLE_H__ */

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 10 (1 lines)
// |/* !__KERN_DRIVER_CONSOLE_H__ */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 10 (1 lines)
// |/* !__KERN_DRIVER_CONSOLE_H__ */|
// END ARCHIVE COMMENTS lab5(2).zip
