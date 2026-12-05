#include <unistd.h>
#include <proc.h>
#include <syscall.h>
#include <stdio.h>
#include <pmm.h>
#include <error.h>

// lab5 function1 2510789
// arg[0] 到 arg[4] 对应用户寄存器 a1 到 a5。各入口解包参数，再调用对应内核服务。

static int sys_exit(uint64_t arg[])
{
    int exit_code = (int)arg[0];
    return do_exit(exit_code);
}

static int sys_fork(uint64_t arg[])
{
    // fork 复用已经推进 EPC 的现场。普通 fork 使用标志 0，子进程从 0 返回。
    struct trapframe *tf = current->tf;
    uintptr_t user_sp = tf->gpr.sp;
    return do_fork(0, user_sp, tf);
}

static int sys_wait(uint64_t arg[])
{
    // 退出码地址可为 NULL。实际写回前由 do_wait 校验用户地址。
    int pid = (int)arg[0];
    int *code_store = (int *)(uintptr_t)arg[1];
    return do_wait(pid, code_store);
}

static int sys_exec(uint64_t arg[])
{
    // 名称和 ELF 来自当前地址空间，由 do_execve 校验并在切换页表前取出。
    const char *name = (const char *)(uintptr_t)arg[0];
    size_t name_len = (size_t)arg[1];
    unsigned char *binary = (unsigned char *)(uintptr_t)arg[2];
    size_t binary_size = (size_t)arg[3];
    return do_execve(name, name_len, binary, binary_size);
}

static int sys_yield(uint64_t arg[])
{
    // do_yield 设置调度标志，trap 返回用户态前处理调度请求。
    return do_yield();
}

static int sys_kill(uint64_t arg[])
{
    // do_kill 给目标进程登记退出请求，并按需唤醒它。
    int pid = (int)arg[0];
    return do_kill(pid);
}

static int sys_getpid(uint64_t arg[])
{
    return current->pid;
}

static int sys_putc(uint64_t arg[])
{
    unsigned char ch = (unsigned char)arg[0];
    cputchar(ch);
    return 0;
}

static int sys_pgdir(uint64_t arg[])
{
    // 输出当前进程的用户虚拟地址区间和页表权限。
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
    // trap() 已把本次陷入的寄存器现场挂到 current->tf。
    struct trapframe *tf = current->tf;

    // 用户态 ABI 用 a0 传系统调用号，用 a1 到 a5 传参数。
    uint64_t number = tf->gpr.a0;
    uint64_t args[] = {tf->gpr.a1, tf->gpr.a2, tf->gpr.a3,
                       tf->gpr.a4, tf->gpr.a5};

    // 越界或未实现的编号都返回 E_INVAL 对应的负错误码。
    int result = -E_INVAL;

    // && 会先检查表的边界，再读表项。表内预留的编号也可能是 NULL。
    if (number < sizeof(syscalls) / sizeof(syscalls[0]) && syscalls[number] != NULL)
    {
        // 通过函数指针调用对应的 sys_*，例如 SYS_putc 对应 sys_putc。
        result = syscalls[number](args);
    }

    // int 转为寄存器宽度时保留符号。异常返回汇编会从这里恢复用户态的 a0。
    tf->gpr.a0 = (intptr_t)result;
}
