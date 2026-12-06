#include <unistd.h>
#include <proc.h>
#include <syscall.h>
#include <stdio.h>
#include <pmm.h>
#include <error.h>

// lab5 function1 2510789
// syscall 将 a1 到 a5 存入参数数组。各 sys_* 取出需要的参数，再调用内核服务。
//
// fork 创建可独立调度的子进程。sys_fork 为用户调用准备参数，用户 fork 和
// kernel_thread 共用 do_fork。trapframe 提供子进程的起始 PC 和寄存器现场。
// 单独传入的栈参数决定子进程首次运行时的 sp。用户 fork 传原用户 sp，
// 内核线程传 0，由内核为新线程设置自己的内核栈。

// SYS_exit（a0 = 1）结束当前进程。a1 是退出码，通常 0 表示成功。
// 例如 exit(23) 会留下退出码 23，父进程可以用 waitpid(pid, &code) 取到它。
// waitpid 的返回值为 0 表示回收成功，code 存放的是子进程的退出码。
static int sys_exit(uint64_t arg[])
{
    int exit_code = (int)arg[0];
    return do_exit(exit_code);
}

// SYS_fork（a0 = 2）创建子进程。父进程得到子进程 PID，子进程得到 0。
static int sys_fork(uint64_t arg[])
{
    // 复用已推进 EPC 的陷入现场，给普通 fork 传递标志 0。
    struct trapframe *tf = current->tf;
    uintptr_t user_sp = tf->gpr.sp;
    return do_fork(0, user_sp, tf);
}

// SYS_wait（a0 = 3）等待并回收子进程。a1 为子 PID，传 0 表示任意直接子进程。
// a2 是可选的退出码存放地址。
static int sys_wait(uint64_t arg[])
{
    // 退出码地址可为 NULL。实际写回前由 do_wait 校验用户地址。
    int pid = (int)arg[0];
    int *code_store = (int *)(uintptr_t)arg[1];
    return do_wait(pid, code_store);
}

// SYS_exec（a0 = 4）用传入的 ELF 替换当前进程运行的程序，保留当前 PID。
static int sys_exec(uint64_t arg[])
{
    // 名称和 ELF 来自当前地址空间，由 do_execve 校验并在切换页表前取出。
    const char *name = (const char *)(uintptr_t)arg[0];
    size_t name_len = (size_t)arg[1];
    unsigned char *binary = (unsigned char *)(uintptr_t)arg[2];
    size_t binary_size = (size_t)arg[3];
    return do_execve(name, name_len, binary, binary_size);
}

// SYS_yield（a0 = 10）主动请求重新调度，内核在返回用户态前决定接下来运行哪个进程。
static int sys_yield(uint64_t arg[])
{
    return do_yield();
}

// SYS_kill（a0 = 12）向 a1 指定的进程登记退出请求，并在需要时唤醒它。
static int sys_kill(uint64_t arg[])
{
    int pid = (int)arg[0];
    return do_kill(pid);
}

// SYS_getpid（a0 = 18）返回调用进程自己的 PID。
static int sys_getpid(uint64_t arg[])
{
    return current->pid;
}

// SYS_putc（a0 = 30）把 a1 的低 8 位作为字符输出到控制台，成功返回 0。
static int sys_putc(uint64_t arg[])
{
    unsigned char ch = (unsigned char)arg[0];
    cputchar(ch);
    return 0;
}

// SYS_pgdir（a0 = 31）打印当前进程已映射的用户虚拟地址区间及其页表权限。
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

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 24 (1 lines)
// |//lab5 function1 YOUR CODE|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 8 (1 lines)
// |// lab5 function1 2510789|
// END ARCHIVE COMMENTS lab5(2).zip
