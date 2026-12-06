#ifndef __USER_LIBS_SYSCALL_H__
#define __USER_LIBS_SYSCALL_H__

int sys_exec(const char *name, size_t len, const void *binary, size_t size);
int sys_exit(int64_t error_code);
int sys_fork(void);
int sys_wait(int64_t pid, int *store);
int sys_yield(void);
int sys_kill(int64_t pid);
int sys_getpid(void);
int sys_putc(int64_t c);
int sys_pgdir(void);

#endif /* !__USER_LIBS_SYSCALL_H__ */

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 13 (1 lines)
// |/* !__USER_LIBS_SYSCALL_H__ */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 14 (1 lines)
// |/* !__USER_LIBS_SYSCALL_H__ */|
// END ARCHIVE COMMENTS lab5(2).zip
