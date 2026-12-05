#include <unistd.h>
#include <proc.h>
#include <syscall.h>
#include <stdio.h>
#include <pmm.h>
#include <error.h>

// lab5 function1 2510789
// 包装层把寄存器参数转换为进程接口所需的类型，资源管理留给各个 do_* 函数。
static int sys_exit(uint64_t arg[]) { return do_exit((int)arg[0]); }
// fork 复制已经推进 EPC 的陷入现场。父进程收到子 PID，子进程从 0 返回。
static int sys_fork(uint64_t arg[]) { return do_fork(0, current->tf->gpr.sp, current->tf); }
// 退出码地址来自用户态，由 do_wait 校验并通过 copy_to_user 写回。
static int sys_wait(uint64_t arg[]) { return do_wait((int)arg[0], (int *)arg[1]); }

// 名称和 ELF 数据仍在旧地址空间。do_execve 先复制它们，再切换页表。
static int sys_exec(uint64_t arg[])
{
    return do_execve((const char *)arg[0], (size_t)arg[1],
                     (unsigned char *)arg[2], (size_t)arg[3]);
}

static int sys_yield(uint64_t arg[]) { return do_yield(); }
static int sys_kill(uint64_t arg[]) { return do_kill((int)arg[0]); }
static int sys_getpid(uint64_t arg[]) { return current->pid; }

static int sys_putc(uint64_t arg[])
{
    cputchar((unsigned char)arg[0]);
    return 0;
}

static int sys_pgdir(uint64_t arg[])
{
    print_pgdir();
    return 0;
}

// 按 SYS_* 的编号直接索引。未定义的编号在表中留下空项。
static int (*const syscalls[])(uint64_t arg[]) = {
    [SYS_exit] = sys_exit,
    [SYS_fork] = sys_fork,
    [SYS_wait] = sys_wait,
    [SYS_exec] = sys_exec,
    [SYS_yield] = sys_yield,
    [SYS_kill] = sys_kill,
    [SYS_getpid] = sys_getpid,
    [SYS_putc] = sys_putc,
    [SYS_pgdir] = sys_pgdir,
};

void syscall(void)
{
    // trap 已将这次异常的现场挂到 current，分发完成后也要写回同一现场。
    struct trapframe *tf = current->tf;
    uint64_t number = tf->gpr.a0;
    uint64_t args[] = {tf->gpr.a1, tf->gpr.a2, tf->gpr.a3,
                       tf->gpr.a4, tf->gpr.a5};
    int result = -E_INVAL;

    if (number < sizeof(syscalls) / sizeof(syscalls[0]) && syscalls[number] != NULL)
    {
        result = syscalls[number](args);
    }
    // a0 复用为返回值。先转成与寄存器同宽的有符号类型，保留负错误码。
    tf->gpr.a0 = (intptr_t)result;
}
