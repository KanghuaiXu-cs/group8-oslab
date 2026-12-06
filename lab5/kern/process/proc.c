#include <proc.h>
#include <kmalloc.h>
#include <string.h>
#include <sync.h>
#include <pmm.h>
#include <error.h>
#include <sched.h>
#include <elf.h>
#include <vmm.h>
#include <trap.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <unistd.h>
#include <sbi.h>

/* ------------- process/thread mechanism design&implementation -------------
(an simplified Linux process/thread mechanism )
introduction:
  ucore implements a simple process/thread mechanism. process contains the independent memory sapce, at least one threads
for execution, the kernel data(for management), processor state (for context switch), files(in lab6), etc. ucore needs to
manage all these details efficiently. In ucore, a thread is just a special kind of process(share process's memory).
------------------------------
process state       :     meaning               -- reason
    PROC_UNINIT     :   uninitialized           -- alloc_proc
    PROC_SLEEPING   :   sleeping                -- try_free_pages, do_wait, do_sleep
    PROC_RUNNABLE   :   runnable(maybe running) -- proc_init, wakeup_proc,
    PROC_ZOMBIE     :   almost dead             -- do_exit

-----------------------------
process state changing:

  alloc_proc                                 RUNNING
      +                                   +--<----<--+
      +                                   + proc_run +
      V                                   +-->---->--+
PROC_UNINIT -- proc_init/wakeup_proc --> PROC_RUNNABLE -- try_free_pages/do_wait/do_sleep --> PROC_SLEEPING --
                                           A      +                                                           +
                                           |      +--- do_exit --> PROC_ZOMBIE                                +
                                           +                                                                  +
                                           -----------------------wakeup_proc----------------------------------
-----------------------------
process relations
parent:           proc->parent  (proc is children)
children:         proc->cptr    (proc is parent)
older sibling:    proc->optr    (proc is younger sibling)
younger sibling:  proc->yptr    (proc is older sibling)
-----------------------------
related syscall for process:
SYS_exit        : process exit,                           -->do_exit
SYS_fork        : create child process, dup mm            -->do_fork-->wakeup_proc
SYS_wait        : wait process                            -->do_wait
SYS_exec        : after fork, process execute a program   -->load a program and refresh the mm
SYS_clone       : create child thread                     -->do_fork-->wakeup_proc
SYS_yield       : process flag itself need resecheduling, -- proc->need_sched=1, then scheduler will rescheule this process
SYS_sleep       : process sleep                           -->do_sleep
SYS_kill        : kill process                            -->do_kill-->proc->flags |= PF_EXITING
                                                                 -->wakeup_proc-->do_wait-->do_exit
SYS_getpid      : get the process's pid

*/

// the process set's list
list_entry_t proc_list;

#define HASH_SHIFT 10
#define HASH_LIST_SIZE (1 << HASH_SHIFT)
#define pid_hashfn(x) (hash32(x, HASH_SHIFT))

// has list for process set based on pid
static list_entry_t hash_list[HASH_LIST_SIZE];

// idle proc
struct proc_struct *idleproc = NULL;
// init proc
struct proc_struct *initproc = NULL;
// current proc
struct proc_struct *current = NULL;

static int nr_process = 0;

static struct proc_struct *alloc_proc(void);
static int init_main(void *arg);
static int user_main(void *arg);
static int load_icode(unsigned char *binary, size_t size);


void kernel_thread_entry(void);
void forkrets(struct trapframe *tf) __attribute__((noreturn));
void switch_to(struct context *from, struct context *to);

// lab4 PCB 初始化基础

//lab5 function2 2514022 update alloc_proc

/*
 * alloc_proc 分配并初始化进程控制块（PCB）。开机先为 idle、init 和
 * user_main 各分配一个 PCB，以后每次 fork 也走这里。分配后由创建流程
 * 填入 PID、接入链表，再由调度器运行。
 * PCB 记录进程的身份（pid/name）、状态（state/runs/need_resched/flags）、
 * 现场（kstack/context/tf）、地址空间（mm/pgdir）和退出信息（wait_state/exit_code）。
 * parent/cptr/optr/yptr 维护父子和兄弟关系。list_link 和 hash_link 分别将
 * PCB 挂到全局进程链表和按 PID 查找的哈希表。
 */
static struct proc_struct *
alloc_proc(void)
{
    struct proc_struct *proc = kmalloc(sizeof(struct proc_struct));
    if (proc != NULL)
    {
        // 逐字段清零/置默认值，避免未初始化字段被误用
        proc->state = PROC_UNINIT; // 初始状态：尚未初始化
        proc->pid = -1;            // -1 表示"尚未分配 pid"，真正的 pid 由 get_pid 分配
        proc->runs = 0;            // 运行次数
        proc->kstack = 0;          // 内核栈地址，setup_kstack 时填充
        proc->need_resched = 0;    // 是否需要重新调度
        proc->parent = NULL;       // 父进程，do_fork 时设置
        proc->mm = NULL;           // 用户地址空间；内核线程为 NULL
        memset(&(proc->context), 0, sizeof(struct context)); // 上下文（寄存器现场）
        proc->tf = NULL;           // 中断帧，copy_thread 时设置
        // 启动时内核线程的 mm 为 NULL，copy_mm 直接返回；给 pgdir 设好默认值，
        // 这样 proc_run 写 satp 时仍用有效的内核页表，首次切换时才能继续取指。
        proc->pgdir = boot_pgdir_pa; // 内核线程复用启动页表
        proc->flags = 0;           // 进程标志位（PF_EXITING 等）
        memset(proc->name, 0, PROC_NAME_LEN + 1); // 进程名清零
        proc->exit_code = 0;       // 退出码（lab5 从 lab4 迁移）
        proc->wait_state = 0;      // 等待状态（lab5 新增，WT_CHILD 等）
        // 进程树三兄弟指针（lab5 新增）：
        proc->cptr = proc->optr = proc->yptr = NULL; // 子/兄/弟 均初始为空
    }
    return proc;
}

// set_proc_name - set the name of proc
char *
set_proc_name(struct proc_struct *proc, const char *name)
{
    memset(proc->name, 0, sizeof(proc->name));
    size_t len = strlen(name);
    return memcpy(proc->name, name, len < PROC_NAME_LEN ? len : PROC_NAME_LEN);
}

// get_proc_name - get the name of proc
char *
get_proc_name(struct proc_struct *proc)
{
    static char name[PROC_NAME_LEN + 1];
    memset(name, 0, sizeof(name));
    return memcpy(name, proc->name, PROC_NAME_LEN);
}

// set_links - set the relation links of process
static void
set_links(struct proc_struct *proc)
{
    list_add(&proc_list, &(proc->list_link));
    proc->yptr = NULL;
    if ((proc->optr = proc->parent->cptr) != NULL)
    {
        proc->optr->yptr = proc;
    }
    proc->parent->cptr = proc;
    nr_process++;
}

// remove_links - clean the relation links of process
static void
remove_links(struct proc_struct *proc)
{
    list_del(&(proc->list_link));
    if (proc->optr != NULL)
    {
        proc->optr->yptr = proc->yptr;
    }
    if (proc->yptr != NULL)
    {
        proc->yptr->optr = proc->optr;
    }
    else
    {
        proc->parent->cptr = proc->optr;
    }
    nr_process--;
}

// get_pid - alloc a unique pid for process
static int
get_pid(void)
{
    static_assert(MAX_PID > MAX_PROCESS);
    struct proc_struct *proc;
    list_entry_t *list = &proc_list, *le;
    static int next_safe = MAX_PID, last_pid = MAX_PID;
    if (++last_pid >= MAX_PID)
    {
        last_pid = 1;
        goto inside;
    }
    if (last_pid >= next_safe)
    {
    inside:
        next_safe = MAX_PID;
    repeat:
        le = list;
        while ((le = list_next(le)) != list)
        {
            proc = le2proc(le, list_link);
            if (proc->pid == last_pid)
            {
                if (++last_pid >= next_safe)
                {
                    if (last_pid >= MAX_PID)
                    {
                        last_pid = 1;
                    }
                    next_safe = MAX_PID;
                    goto repeat;
                }
            }
            else if (proc->pid > last_pid && next_safe > proc->pid)
            {
                next_safe = proc->pid;
            }
        }
    }
    return last_pid;
}






// forkret -- the first kernel entry point of a new thread/process
// NOTE: the addr of forkret is setted in copy_thread function
//       after switch_to, the current proc will execute here.
static void
forkret(void)
{
    forkrets(current->tf);
}

// hash_proc - add proc into proc hash_list
static void
hash_proc(struct proc_struct *proc)
{
    list_add(hash_list + pid_hashfn(proc->pid), &(proc->hash_link));
}

// unhash_proc - delete proc from proc hash_list
static void
unhash_proc(struct proc_struct *proc)
{
    list_del(&(proc->hash_link));
}

// find_proc - find proc frome proc hash_list according to pid
struct proc_struct *
find_proc(int pid)
{
    if (0 < pid && pid < MAX_PID)
    {
        list_entry_t *list = hash_list + pid_hashfn(pid), *le = list;
        while ((le = list_next(le)) != list)
        {
            struct proc_struct *proc = le2proc(le, hash_link);
            if (proc->pid == pid)
            {
                return proc;
            }
        }
    }
    return NULL;
}

//lab5 function2 2514022 update kernel_thread

// kernel_thread 将函数 fn 和参数 arg 封装为可被调度的内核线程。
// 开机时 proc_init 用它创建 init，init_main 再用它创建 user_main。
// s0 保存 fn，s1 保存 arg；epc 指向 kernel_thread_entry，由入口汇编
// 将参数送到 a0 后调用 fn。SPP=1 让首次 sret 在 S 态继续执行。
// 内核线程和用户 fork 共用 do_fork 的 PCB、内核栈及进程关系初始化。
int
kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags)
{
    struct trapframe tf;
    memset(&tf, 0, sizeof(struct trapframe));

    // 内核线程的首次执行现场：
    // s0 存 fn 地址（entry.S 的 kernel_thread_entry 用 jalr s0 跳转），
    // s1 存 fn 参数（kernel_thread_entry 用 move a0, s1 传给 fn）
    tf.gpr.s0 = (uintptr_t)fn;
    tf.gpr.s1 = (uintptr_t)arg;

    // 内核态现场：sstatus 的 SPP 置 1（表示从 S 态返回），SPIE 置 1，SIE 置 0
    tf.status = SSTATUS_SPP | SSTATUS_SPIE;
    tf.epc = (uintptr_t)kernel_thread_entry;

    return do_fork(clone_flags | CLONE_VM, 0, &tf);
}

// setup_kstack - alloc pages with size KSTACKPAGE as process kernel stack
static int
setup_kstack(struct proc_struct *proc)
{
    struct Page *page = alloc_pages(KSTACKPAGE);
    if (page != NULL)
    {
        proc->kstack = (uintptr_t)page2kva(page);
        return 0;
    }
    return -E_NO_MEM;
}

// put_kstack - free the memory space of process kernel stack
static void
put_kstack(struct proc_struct *proc)
{
    free_pages(kva2page((void *)(proc->kstack)), KSTACKPAGE);
}

// setup_pgdir - alloc one page as PDT
static int
setup_pgdir(struct mm_struct *mm)
{
    struct Page *page;
    if ((page = alloc_page()) == NULL)
    {
        return -E_NO_MEM;
    }
    pde_t *pgdir = page2kva(page);
    memcpy(pgdir, boot_pgdir_va, PGSIZE);

    mm->pgdir = pgdir;
    return 0;
}

// put_pgdir - free the memory space of PDT
static void
put_pgdir(struct mm_struct *mm)
{
    free_page(kva2page(mm->pgdir));
}

//lab5 function3 2510538 update copy_mm

/*
 * copy_mm 根据 clone_flags 决定新进程的地址空间。
 *
 * 普通 fork 创建独立 mm 和根页表，复制 VMA，并通过 COW 共享已映射的页。
 * CLONE_VM 共享原 mm、页表和 VMA，写入可彼此看到，也只增加 mm_count。
 * 父进程的 mm 为 NULL 时直接返回，新进程沿用分配 PCB 时设置的启动页表。
 *
 * mm_count 统计引用同一个 mm 的进程数。Page.ref 统计物理页的映射引用。
 * 普通 fork 的子 mm 初始引用为 1，父子共享的物理页各多一条 PTE。
 * 同一进程把一页映射到两个虚拟地址时，这两条 PTE 也分别计入 Page.ref。
 */
static int
copy_mm(uint32_t clone_flags, struct proc_struct *proc)
{
    struct mm_struct *mm, *oldmm = current->mm;

    // 内核线程没有用户地址空间（mm==NULL），无需复制，直接返回
    if (oldmm == NULL)
    {
        return 0;
    }

    // clone 线程（CLONE_VM）：与父进程共享同一个 mm，只是增加引用计数
    if (clone_flags & CLONE_VM)
    {
        mm = oldmm;
        goto good_mm;
    }

    // 普通 fork：新建 mm、新建页目录、再逐 vma 复制映射
    int ret = -E_NO_MEM;
    // mm_create 的返回值赋给 mm，为 NULL 时按分配失败处理。
    if ((mm = mm_create()) == NULL)
    {
        goto bad_mm;
    }
    // 新根页表继承启动页表的内核映射，用户进程进内核后仍能访问内核空间。
    if (setup_pgdir(mm) != 0)
    {
        goto bad_pgdir_cleanup_mm;
    }

    // 在锁保护下复制父进程的虚拟内存区域（防止复制期间父进程修改映射）
    lock_mm(oldmm);
    {
        ret = dup_mmap(mm, oldmm);
    }
    unlock_mm(oldmm);

    if (ret != 0)
    {
        goto bad_dup_cleanup_mmap;
    }

good_mm:
    // 增加 mm 引用计数，并把 mm 及其页目录挂到子进程 PCB 上
    mm_count_inc(mm);
    proc->mm = mm;
    proc->pgdir = PADDR(mm->pgdir); // 存页目录的物理地址（proc_run 切 satp 用）
    return 0;

bad_dup_cleanup_mmap:
    exit_mmap(mm);
    put_pgdir(mm);
bad_pgdir_cleanup_mm:
    mm_destroy(mm);
bad_mm:
    return ret;
}

/*
 * copy_thread 为从未运行过的进程准备第一次调度所需的两份现场。
 * trapframe 放在新进程的内核栈高端，复制父进程的寄存器和 CSR，或复制
 * kernel_thread 合成的现场。普通 fork 把子现场的 a0 设为 0，并从传入的
 * 用户栈地址恢复 sp；内核线程的 esp 为 0，sp 取新内核栈上的 trapframe 地址。
 * context 保存内核切换用的最小现场。ra 指向 forkret，sp 指向新 trapframe，
 * 因此 switch_to 选中子进程后，由 forkret 经异常返回路径开始执行。
 */
static void
copy_thread(struct proc_struct *proc, uintptr_t esp, struct trapframe *tf)
{
    proc->tf = (struct trapframe *)(proc->kstack + KSTACKSIZE) - 1;
    *(proc->tf) = *tf;

    // 子进程 fork 返回 0
    proc->tf->gpr.a0 = 0;

    // 用户进程使用传入的用户栈；内核线程用内核栈顶
    proc->tf->gpr.sp = (esp == 0) ? (uintptr_t)proc->tf : esp;

    proc->context.ra = (uintptr_t)forkret;
    proc->context.sp = (uintptr_t)(proc->tf);
}



//lab5 function3 2510538

/*
 * do_fork 依次准备 PCB、内核栈、地址空间和首次运行现场，再发布 PID 与进程关系。
 * clone_flags 控制地址空间的共享方式。stack 指定子进程的用户栈，内核线程传 0。
 * tf 来自父进程的当前陷入现场，或由 kernel_thread 构造。
 * 内核栈分配失败时释放 PCB，copy_mm 失败时还要释放已分配的内核栈。
 * 所有资源准备完成后才登记并唤醒新进程，让调度器看到的是完整的 PCB。
 */
int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf)
{
    int ret = -E_NO_FREE_PROC;
    struct proc_struct *proc;

    // 进程数已达上限，直接失败（-E_NO_FREE_PROC）
    if (nr_process >= MAX_PROCESS)
    {
        goto fork_out;
    }

    ret = -E_NO_MEM;

    // 1. 分配 PCB（proc_struct），失败则返回 -E_NO_MEM
    if ((proc = alloc_proc()) == NULL)
    {
        goto fork_out;
    }

    // 2. 建立父子关系；父进程此时必须不在等待状态（wait_state==0），
    //    否则说明父进程正在 do_wait 里睡眠，语义上不允许再 fork
    proc->parent = current;
    assert(current->wait_state == 0);

    // 3. 分配内核栈（KSTACKPAGE 页），失败则回收 PCB
    if (setup_kstack(proc) != 0)
    {
        goto bad_fork_cleanup_proc;
    }

    // 4. 复制或共享用户地址空间（copy_mm 依据 clone_flags 决定）
    //    内核线程 mm==NULL 直接通过；用户进程走 dup_mmap 复制
    if (copy_mm(clone_flags, proc) != 0)
    {
        goto bad_fork_cleanup_kstack;
    }

    // 5. 设置子进程首次被调度时的现场：
    //    tf 复制父进程的 trapframe、epc 指向入口、sp 指向用户栈/内核栈
    copy_thread(proc, stack, tf);

    // 6. 在关中断临界区内一次性完成 pid 分配、hash 挂接、进程树/链表挂接，
    //    避免并发/中断打断导致进程状态半更新
    bool intr_flag;
    local_intr_save(intr_flag);
    {
        // get_pid 分配正的子 PID。父进程的 fork 返回这个 PID，子进程的 a0 返回 0。
        proc->pid = get_pid();
        hash_proc(proc);
        set_links(proc);
    }
    local_intr_restore(intr_flag);

    // 7. 子进程设为就绪（PROC_RUNNABLE），返回子进程 pid 给父进程
    wakeup_proc(proc);
    ret = proc->pid;

fork_out:
    return ret;

bad_fork_cleanup_kstack:
    put_kstack(proc);
bad_fork_cleanup_proc:
    kfree(proc);
    goto fork_out;
}


// LAB4 legacy: idle 线程主体和进程切换入口
void
cpu_idle(void)
{
    while (1)
    {
        if (current->need_resched)
        {
            schedule();
        }
    }
}

void
proc_run(struct proc_struct *proc)
{
    if (proc != current)
    {
        bool intr_flag;
        struct proc_struct *prev = current;

        local_intr_save(intr_flag);
        {
            current = proc;

            // Sv39: satp = MODE(8) << 60 | (页目录物理地址 >> 12)
            write_csr(satp, ((uintptr_t)SATP_MODE_SV39 << 60) |
                                (proc->pgdir >> RISCV_PGSHIFT));
            flush_tlb();

            switch_to(&(prev->context), &(proc->context));
        }
        local_intr_restore(intr_flag);
    }
}

// lab5 function4 2510789
// 退出和 exec 共用地址空间拆除路径。内核线程没有自己的用户页表。
static void release_current_mm(void)
{
    struct mm_struct *mm = current->mm;
    if (mm == NULL)
    {
        return;
    }
    // 先把硬件与 PCB 都切到启动页表，并清除旧的 TLB 缓存，再释放原页表。
    current->pgdir = boot_pgdir_pa;
    write_csr(satp, ((uintptr_t)SATP_MODE_SV39 << 60) |
                    (boot_pgdir_pa >> RISCV_PGSHIFT));
    flush_tlb();
    current->mm = NULL;
    // CLONE_VM 创建的任务可继续使用这个 mm，最后一个引用才负责销毁。
    if (mm_count_dec(mm) == 0)
    {
        exit_mmap(mm);
        put_pgdir(mm);
        mm_destroy(mm);
    }
}

// exit 释放用户资源并发布退出状态，父进程在 wait 中回收 PCB 和内核栈。
int do_exit(int error_code)
{
    if (current == idleproc || current == initproc)
    {
        panic("idle/init cannot exit");
    }
    release_current_mm();

    bool intr_flag;
    local_intr_save(intr_flag);
    // 关中断后依次写入退出码、发布僵尸状态并唤醒父进程，保证它醒来就能收集结果。
    current->exit_code = error_code;
    current->state = PROC_ZOMBIE;
    if (current->parent->wait_state == WT_CHILD)
    {
        wakeup_proc(current->parent);
    }

    // cptr 指向最年轻的子进程。逐个摘下链头，挂到 init 的子进程链头。
    while (current->cptr != NULL)
    {
        struct proc_struct *child = current->cptr;
        current->cptr = child->optr;
        child->parent = initproc;
        child->yptr = NULL;
        child->optr = initproc->cptr;
        if (child->optr != NULL)
        {
            child->optr->yptr = child;
        }
        initproc->cptr = child;
        // 子进程可能在被收养前就已退出，立即通知正在 wait 的 init。
        if (child->state == PROC_ZOMBIE && initproc->wait_state == WT_CHILD)
        {
            wakeup_proc(initproc);
        }
    }
    // 当前仍在自己的内核栈上运行。先切走，父进程随后才能安全释放该栈。
    schedule();
    local_intr_restore(intr_flag);
    panic("zombie process resumed");
}

// yield 复用 trap 返回处的统一调度入口。
int do_yield(void)
{
    current->need_resched = 1;
    return 0;
}

// kill 提交退出请求。目标在返回用户态或从 wait 醒来时进入退出流程。
int do_kill(int pid)
{
    bool intr_flag;
    int ret = -E_INVAL;
    // 将 PID 查询、标志更新和唤醒放在同一个临界区。
    local_intr_save(intr_flag);
    struct proc_struct *proc = find_proc(pid);
    if (proc != NULL && proc != initproc && proc->state != PROC_ZOMBIE)
    {
        if (proc->flags & PF_EXITING)
        {
            ret = -E_KILLED;
        }
        else
        {
            proc->flags |= PF_EXITING;
            // 只唤醒允许被中断的睡眠，目标恢复后会重新检查退出标志。
            if (proc->state == PROC_SLEEPING && (proc->wait_state & WT_INTERRUPTED))
            {
                wakeup_proc(proc);
            }
            ret = 0;
        }
    }
    local_intr_restore(intr_flag);
    return ret;
}

// lab5 function2 2514022. 首个内核线程复用通用的 trap 返回路径。
static int kernel_execve(const char *name, unsigned char *binary, size_t size)
{
    bool intr_flag;
    local_intr_save(intr_flag);
    int ret = do_execve(name, strlen(name), binary, size);
    if (ret == 0)
    {
        forkrets(current->tf);
    }
    local_intr_restore(intr_flag);
    return ret;
}


/*
 * Challenge 2（2514022）用户程序何时加载
 *
 * 构建时，各用户程序先单独链接成 ELF。Makefile 把这些 ELF 当作二进制
 * 数据链接进内核，并生成 _binary_obj___user_*_out_start 和 _size。
 * QEMU 把内核镜像载入 0x80200000 时，这些 ELF 字节已进入物理内存。
 * 运行时 user_main 用这些符号找到 ELF，load_icode 建立进程自己的用户
 * 映射，填充程序段和 trapframe，随后由 sret 进入用户态。
 * Lab 5 用内嵌 ELF 在没有文件系统的阶段演示装载。Linux 通常通过 VFS
 * 读取文件的 ELF 元数据、建立文件映射，并通过页缓存按需调入页面。
 */
#define __KERNEL_EXECVE(name, binary, size) ({           \
    cprintf("kernel_execve: pid = %d, name = \"%s\".\n", \
            current->pid, name);                         \
    kernel_execve(name, binary, (size_t)(size));         \
})

#define KERNEL_EXECVE(x) ({                                    \
    extern unsigned char _binary_obj___user_##x##_out_start[], \
        _binary_obj___user_##x##_out_size[];                   \
    __KERNEL_EXECVE(#x, _binary_obj___user_##x##_out_start,    \
                    _binary_obj___user_##x##_out_size);        \
})

#define __KERNEL_EXECVE2(x, xstart, xsize) ({   \
    extern unsigned char xstart[], xsize[];     \
    __KERNEL_EXECVE(#x, xstart, (size_t)xsize); \
})

#define KERNEL_EXECVE2(x, xstart, xsize) __KERNEL_EXECVE2(x, xstart, xsize)


//lab5 function2 2514022

/*
 * 模块二的开机运行顺序
 * kern_init 先初始化内存和 trap，再调用 proc_init 创建 idle（PID 0）和 init（PID 1）。
 * cpu_idle 首次调度 init_main。它创建 PID 2 的 user_main 后进入 do_wait。
 * user_main 选中 ELF 并调用 kernel_execve，随后经 do_execve、load_icode
 * 和 forkrets 进入用户态。默认运行 hello，评分时使用指定的用户程序。
 * PID 2 退出后唤醒 init，init 回收子进程、核对内存基线并关机。
 */
// proc_init - 建立 idleproc 和 initproc，把系统推进到"有内核线程可调度"的状态。
// 这是模块二启动链的总入口，init.c 的 kern_init 在 vmm_init 之后调用它。
// 步骤：
//   1. 初始化进程链表和 pid 哈希表；
//   2. alloc_proc 得到 idleproc，把它的 pgdir 指向 boot_pgdir（复用启动现场）；
//   3. idleproc 不接入 proc_list，而是直接设成 current；
//   4. 用 kernel_thread 创建 initproc（入口 init_main，名 "init"）。
void
proc_init(void)
{
    list_init(&proc_list);
    for (int i = 0; i < HASH_LIST_SIZE; i++)
    {
        list_init(hash_list + i);
    }

    if ((idleproc = alloc_proc()) == NULL)
    {
        panic("cannot alloc idleproc.\n");
    }
    idleproc->pid = 0;
    idleproc->state = PROC_RUNNABLE;
    idleproc->kstack = (uintptr_t)bootstack;
    idleproc->need_resched = 1;
    set_proc_name(idleproc, "idle");
    nr_process++;

    current = idleproc;

    // 创建 initproc，它是系统里第一个真正的进程，也是后续所有用户进程的祖先
    int pid = kernel_thread(init_main, "hello world", 0);
    if (pid <= 0)
    {
        panic("create init_main failed.\n");
    }

    initproc = find_proc(pid);
    set_proc_name(initproc, "init");

    assert(idleproc->pid == 0);
    assert(idleproc->state == PROC_RUNNABLE);
}

// init_main - initproc 的内核线程主体，是系统启动后的收尾控制点。
// 它创建 user_main 线程，然后进入 do_wait 死循环等待所有用户进程退出，
// 保证第一个用户进程及其后代全部结束后，内核状态仍然稳定、启动链路逻辑闭合。
static int
init_main(void *arg)
{
    cprintf("this initproc, pid = %d, name = \"%s\"\n", current->pid, get_proc_name(current));
    cprintf("To U: \"%s\".\n", (const char *)arg);
    cprintf("To U: \"en.., Bye, Bye. :)\"\n");

    size_t free_pages_before = nr_free_pages();
    size_t allocated_before = kallocated();
    int pid = kernel_thread(user_main, NULL, 0);
    if (pid <= 0)
    {
        panic("create user_main failed.\n");
    }

    while (do_wait(0, NULL) == 0)
    {
        schedule();
    }

    cprintf("all user-mode processes have quit.\n");
    assert(current == initproc && initproc->cptr == NULL && nr_process == 2);
    assert(nr_free_pages() == free_pages_before && kallocated() == allocated_before);
    cprintf("init check memory pass.\n");
    sbi_shutdown();
    while (1)
    {
        schedule();
    }
}

// user_main - 过渡内核线程：把自己从内核线程转换成第一个用户进程。
// 默认通过 KERNEL_EXECVE 选择 hello，指定 TEST 时用 KERNEL_EXECVE2 的
// start/size 符号选择用户 ELF。转换成功后还是同一个 PID，从用户入口继续执行。
// 这里的宏实现见上文 KERNEL_EXECVE/KERNEL_EXECVE2 定义。
static int
user_main(void *arg)
{
#ifdef TEST
    KERNEL_EXECVE2(TEST, TESTSTART, TESTSIZE);
#else
    KERNEL_EXECVE(hello);
#endif
    panic("user_main execve failed.\n");
    return 0;
}

// do_execve - 用新程序替换当前进程的映像。
// 先检查名称和 ELF 范围，保留后续装载需要的字节，再释放旧 mm 并调用 load_icode。
// 首次从 user_main 启动时旧 mm 为 NULL，直接进入装载。用户进程再次 exec 时，
// 旧用户地址空间会被拆除，因此传入的名称和 ELF 要先复制到内核。
int
do_execve(const char *name, size_t len, unsigned char *binary, size_t size)
{
    struct mm_struct *mm = current->mm;
    char local_name[PROC_NAME_LEN + 1] = {0};
    if (len > PROC_NAME_LEN)
    {
        len = PROC_NAME_LEN;
    }
    if (len != 0 && !copy_from_user(mm, local_name, name, len, 0))
    {
        return -E_INVAL;
    }
    if (size < sizeof(struct elfhdr) ||
        !user_mem_check(mm, (uintptr_t)binary, size, 0))
    {
        return -E_INVAL;
    }

    // 用户态提供的 ELF 字节属于旧地址空间，先复制到内核再释放旧 mm。
    unsigned char *owned_binary = NULL;
    if (mm != NULL)
    {
        owned_binary = kmalloc(size);
        if (owned_binary == NULL)
        {
            return -E_NO_MEM;
        }
        if (!copy_from_user(mm, owned_binary, binary, size, 0))
        {
            kfree(owned_binary);
            return -E_INVAL;
        }
        binary = owned_binary;
    }

    release_current_mm();
    int ret = load_icode(binary, size);
    if (owned_binary != NULL)
    {
        kfree(owned_binary);
    }
    if (ret != 0)
    {
        return do_exit(ret);
    }
    set_proc_name(current, local_name);
    return 0;
}

// load_icode - 解析 ELF，建立新进程的用户地址空间并设置首次进入用户态的现场。
// 步骤：
//   1. 新建 mm 和页目录；
//   2. 校验 ELF 头，遍历 PT_LOAD 段，逐段 mm_map 建立 VMA；
//   3. 逐页分配物理页、拷贝段内容、建立页表映射（权限按段的 p_flags 转换）；
//   4. 登记带守卫页的用户栈区域，访问时按需分配；
//   6. 设置 trapframe：epc=ELF 入口、sp=USTACKTOP、sstatus 清 SPP/置 SPIE（U 态返回）；
//   7. 切换 satp 到新页目录。
// 关键点：入口地址、用户栈指针、sstatus 特权位必须设对，否则 sret 无法回到用户态。
static int
load_icode(unsigned char *binary, size_t size)
{
    if (current->mm != NULL)
    {
        panic("load_icode: current->mm must be empty.\n");
    }

    int ret = -E_NO_MEM;
    struct mm_struct *mm;
    // 新建空 mm 结构（mmap_list 等链表初始化）
    if ((mm = mm_create()) == NULL)
    {
        goto bad_mm;
    }
    // 新建页目录：先复制 boot_pgdir（内核映射部分），保证内核地址仍可用
    if (setup_pgdir(mm) != 0)
    {
        goto bad_pgdir_cleanup_mm;
    }

    struct elfhdr *elf = (struct elfhdr *)binary;
    if (size < sizeof(*elf) || elf->e_magic != ELF_MAGIC ||
        elf->e_elf[0] != 2 || elf->e_elf[1] != 1 || elf->e_type != 2 ||
        elf->e_machine != 243 || elf->e_phentsize != sizeof(struct proghdr) ||
        elf->e_phoff > size ||
        elf->e_phnum > (size - elf->e_phoff) / sizeof(struct proghdr))
    {
        ret = -E_INVAL_ELF;
        goto bad_elf_cleanup_pgdir;
    }

    struct proghdr *ph = (struct proghdr *)(binary + elf->e_phoff);
    bool entry_valid = 0;
    for (unsigned int segment = 0; segment < elf->e_phnum; ++segment, ++ph)
    {
        if (ph->p_type != ELF_PT_LOAD || ph->p_memsz == 0)
        {
            continue;
        }
        if (ph->p_filesz > ph->p_memsz || ph->p_offset > size ||
            ph->p_filesz > size - ph->p_offset || ph->p_va < USERBASE ||
            ph->p_va >= USTACKTOP - USTACKSIZE ||
            ph->p_memsz > USTACKTOP - USTACKSIZE - ph->p_va)
        {
            ret = -E_INVAL_ELF;
            goto bad_cleanup_mmap;
        }
        uint32_t vm_flags = 0, perm = PTE_U;
        if (ph->p_flags & ELF_PF_R) { vm_flags |= VM_READ; perm |= PTE_R; }
        if (ph->p_flags & ELF_PF_W) { vm_flags |= VM_WRITE; perm |= PTE_R | PTE_W; }
        if (ph->p_flags & ELF_PF_X) { vm_flags |= VM_EXEC; perm |= PTE_X; }
        if (vm_flags == 0)
        {
            ret = -E_INVAL_ELF;
            goto bad_cleanup_mmap;
        }
        if ((vm_flags & VM_EXEC) && elf->e_entry >= ph->p_va &&
            elf->e_entry < ph->p_va + ph->p_memsz)
        {
            entry_valid = 1;
        }
        ret = mm_map(mm, ph->p_va, ph->p_memsz, vm_flags, NULL);
        if (ret != 0)
        {
            goto bad_cleanup_mmap;
        }

        // 含文件数据的页先装载。纯 BSS 页由缺页处理器按需分配并清零。
        uintptr_t start = ph->p_va, end = start + ph->p_filesz;
        for (uintptr_t at = start; at < end;)
        {
            uintptr_t va = ROUNDDOWN(at, PGSIZE);
            struct Page *page = pgdir_alloc_page(mm->pgdir, va, perm);
            if (page == NULL)
            {
                ret = -E_NO_MEM;
                goto bad_cleanup_mmap;
            }
            size_t off = at - va;
            size_t count = end - at < PGSIZE - off ? end - at : PGSIZE - off;
            memset(page2kva(page), 0, PGSIZE);
            memcpy((char *)page2kva(page) + off, binary + ph->p_offset + (at - start), count);
            at += count;
        }
    }
    if (!entry_valid)
    {
        ret = -E_INVAL_ELF;
        goto bad_cleanup_mmap;
    }
    ret = mm_map(mm, USTACKTOP - USTACKSIZE, USTACKSIZE,
                 VM_READ | VM_WRITE | VM_STACK, NULL);
    if (ret != 0)
    {
        goto bad_cleanup_mmap;
    }

    // 5. 切换页表到新地址空间，并设置首次进入用户态的 trapframe
    mm_count_inc(mm);
    current->mm = mm;
    current->pgdir = PADDR(mm->pgdir);
    write_csr(satp, ((uintptr_t)PADDR(mm->pgdir) >> RISCV_PGSHIFT) | ((uintptr_t)SATP_MODE_SV39 << 60));
    flush_tlb();

    // 清空并重设 trapframe，这是该进程第一次被调度、从 sret 进入用户态的现场：
    struct trapframe *tf = current->tf;
    memset(tf, 0, sizeof(struct trapframe));
    // 用户栈指针：从 USTACKTOP 向下生长
    tf->gpr.sp = USTACKTOP;
    // 入口地址：ELF 头里的 e_entry（用户程序的 _start）
    tf->epc = elf->e_entry;
    // sstatus：SPP=0（sret 返回到用户态 U），SPIE=1（返回后开启中断）
    tf->status = SSTATUS_SPIE;

    ret = 0;
out:
    return ret;

bad_cleanup_mmap:
    exit_mmap(mm);
bad_elf_cleanup_pgdir:
    put_pgdir(mm);
bad_pgdir_cleanup_mm:
    mm_destroy(mm);
bad_mm:
    goto out;
}

// 开机时 init 等待 PID 2。子进程仍运行时，init 在此次 do_wait 内睡眠并主动调度。
// 被唤醒后，同一次调用重新查找并回收僵尸子进程，返回 0。
// init 再调用 do_wait，发现子进程已全部回收时收到 -E_BAD_PROC，进入正常收尾。
// do_wait - 让当前进程等待 pid 指定的子进程退出并回收其资源。
// pid==0 表示等待任意一个子进程；pid>0 等待指定子进程。
// 找到满足条件的 ZOMBIE 子进程后：记录退出码、从进程树和哈希表摘除、释放其
// 内核栈和 PCB，返回 0。若子进程未退出，则当前进程进入睡眠
// （WT_CHILD），等待子进程 do_exit 时唤醒，与 do_exit 的父子关系/唤醒逻辑配对。
int
do_wait(int pid, int *code_store)
{
    struct mm_struct *mm = current->mm;
    // 若调用方要拿退出码，先校验 code_store 指针可写（可写=1）
    if (code_store != NULL)
    {
        if (!user_mem_check(mm, (uintptr_t)code_store, sizeof(int), 1))
        {
            return -E_INVAL;
        }
    }

    struct proc_struct *proc;
    bool intr_flag, haskid;
repeat:
    haskid = 0;
    if (pid != 0)
    {
        // 指定 pid：只在目标是当前进程的子进程时才视为"有自己的孩子"
        proc = find_proc(pid);
        if (proc != NULL && proc->parent == current)
        {
            haskid = 1;
            // 目标已是僵尸态，直接去回收
            if (proc->state == PROC_ZOMBIE)
            {
                goto found;
            }
        }
    }
    else
    {
        // pid==0：遍历当前进程的子进程链表（cptr/optr 兄弟链）
        proc = current->cptr;
        for (; proc != NULL; proc = proc->optr)
        {
            haskid = 1;
            // 任一子进程已是僵尸态即回收
            if (proc->state == PROC_ZOMBIE)
            {
                goto found;
            }
        }
    }

    if (haskid)
    {
        // 有子进程但都还没退出：自己睡下去（WT_CHILD），等 do_exit 唤醒
        current->state = PROC_SLEEPING;
        current->wait_state = WT_CHILD;
        schedule();
        // 被唤醒后若自己被标记要退出（比如被 kill），则直接退出
        if (current->flags & PF_EXITING)
        {
            do_exit(-E_KILLED);
        }
        // 重新检查是否有可回收的僵尸子进程
        goto repeat;
    }
    // 连一个子进程都没有（或指定 pid 不是自己孩子）：返回错误
    return -E_BAD_PROC;

found:
    // idleproc/initproc 永远不能被回收，否则系统失去启动根基
    if (proc == idleproc || proc == initproc)
    {
        panic("wait a idle/init proc.\n");
    }
    // 回填子进程退出码
    if (code_store != NULL)
    {
        if (!copy_to_user(mm, code_store, &proc->exit_code, sizeof(proc->exit_code)))
        {
            return -E_INVAL;
        }
    }
    // 在关中断临界区内从哈希表和进程树/链表摘除，保证状态一致
    local_intr_save(intr_flag);
    {
        unhash_proc(proc);
        remove_links(proc);
    }
    local_intr_restore(intr_flag);
    // 释放子进程内核栈和 PCB
    put_kstack(proc);
    kfree(proc);
    return 0;
}

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 16 (45 lines)
// |/* ------------- process/thread mechanism design&implementation -------------|
// |(an simplified Linux process/thread mechanism )|
// |introduction:|
// |  ucore implements a simple process/thread mechanism. process contains the independent memory sapce, at least one threads|
// |for execution, the kernel data(for management), processor state (for context switch), files(in lab6), etc. ucore needs to|
// |manage all these details efficiently. In ucore, a thread is just a special kind of process(share process's memory).|
// |------------------------------|
// |process state       :     meaning               -- reason|
// |    PROC_UNINIT     :   uninitialized           -- alloc_proc|
// |    PROC_SLEEPING   :   sleeping                -- try_free_pages, do_wait, do_sleep|
// |    PROC_RUNNABLE   :   runnable(maybe running) -- proc_init, wakeup_proc,|
// |    PROC_ZOMBIE     :   almost dead             -- do_exit|
// ||
// |-----------------------------|
// |process state changing:|
// ||
// |  alloc_proc                                 RUNNING|
// |      +                                   +--<----<--+|
// |      +                                   + proc_run +|
// |      V                                   +-->---->--+|
// |PROC_UNINIT -- proc_init/wakeup_proc --> PROC_RUNNABLE -- try_free_pages/do_wait/do_sleep --> PROC_SLEEPING --|
// |                                           A      +                                                           +|
// |                                           |      +--- do_exit --> PROC_ZOMBIE                                +|
// |                                           +                                                                  +|
// |                                           -----------------------wakeup_proc----------------------------------|
// |-----------------------------|
// |process relations|
// |parent:           proc->parent  (proc is children)|
// |children:         proc->cptr    (proc is parent)|
// |older sibling:    proc->optr    (proc is younger sibling)|
// |younger sibling:  proc->yptr    (proc is older sibling)|
// |-----------------------------|
// |related syscall for process:|
// |SYS_exit        : process exit,                           -->do_exit|
// |SYS_fork        : create child process, dup mm            -->do_fork-->wakeup_proc|
// |SYS_wait        : wait process                            -->do_wait|
// |SYS_exec        : after fork, process execute a program   -->load a program and refresh the mm|
// |SYS_clone       : create child thread                     -->do_fork-->wakeup_proc|
// |SYS_yield       : process flag itself need resecheduling, -- proc->need_sched=1, then scheduler will rescheule this process|
// |SYS_sleep       : process sleep                           -->do_sleep|
// |SYS_kill        : kill process                            -->do_kill-->proc->flags |= PF_EXITING|
// |                                                                 -->wakeup_proc-->do_wait-->do_exit|
// |SYS_getpid      : get the process's pid|
// ||
// |*/|
// source line 62 (38 lines)
// |/* ===========================================================================|
// | * 开机后进程启动链：模块二各函数的执行顺序总览|
// | * ===========================================================================|
// | * 总顺序：|
// | *   proc_init -> alloc_proc -> kernel_thread -> init_main -> kernel_thread|
// | *   -> do_wait -> user_main -> do_execve -> load_icode|
// | *|
// | * 阶段一：开机初始化（proc_init 被 kern_init 调用一次）|
// | *   1. proc_init (proc.c:627) — 发起者，第一个执行。建进程链表和哈希表 ->|
// | *      手工造 0 号 idleproc 并设为 current -> 调 kernel_thread(init_main)|
// | *      造 1 号进程。返回后 cpu_idle() 开始调度。|
// | *   2. alloc_proc (proc.c:148) — 被 proc_init 调用（635 行）造 idleproc：|
// | *      向内存要一张空白 PCB 并全清零，手工设 pid=0、借用 bootstack。|
// | *      它只造档案，不让进程跑。|
// | *   3. kernel_thread (proc.c:337) — proc_init 接着调它造 1 号进程：造|
// | *      trapframe，入口 fn 放 s0、参数 arg 放 s1，交给 do_fork 创建；|
// | *      do_fork 内部又调一次 alloc_proc 造 1 号的 PCB（alloc_proc 第二次出场）。|
// | *|
// | * 阶段二：1 号进程出场|
// | *   1. init_main (proc.c:670) — 先跑起来，1 号进程的线程主体、启动链收尾|
// | *      指挥。第一件事：调 kernel_thread(user_main) 造 2 号进程。|
// | *   2. kernel_thread (proc.c:337) — 被 init_main 再调一次（第三次出场），|
// | *      造 2 号进程（user_main），同样经 do_fork 创建。|
// | *   3. do_wait (proc.c:969) — init_main 造完 2 号后进入|
// | *      while (do_wait(0,NULL)==0) schedule()：没孩子退出就返回 0、让出 CPU；|
// | *      等所有用户进程都退了才返回非 0，走到 panic 停机。|
// | *|
// | * 阶段三：2 号进程变身（用户程序诞生）|
// | *   1. user_main (proc.c:701) — 先跑，2 号进程的线程主体、纯跳板。唯一动作|
// | *      KERNEL_EXECVE(hello) 触发 execve，成功就不返回。|
// | *   2. do_execve (proc.c:722) — 被调用，"换程序"总调度：校验参数、回收旧 mm|
// | *      （2 号是内核线程，mm=NULL，此步为空），再调 load_icode。|
// | *      成功后 2 号改名 hello。|
// | *   3. load_icode (proc.c:792) — 最后执行、真正干活：解析 ELF -> 每段建 VMA、|
// | *      逐页分配拷贝 -> 建用户栈 -> 设 trapframe（sp=USTACKTOP、epc=e_entry、|
// | *      status=SSTATUS_SPIE）。sret 一执行，hello 就在用户态跑起来，|
// | *      退出后由 do_wait 收尾。|
// | * =========================================================================== */|
// source line 101 (1 lines)
// |// the process set's list|
// source line 108 (1 lines)
// |// has list for process set based on pid|
// source line 111 (1 lines)
// |// idle proc|
// source line 113 (1 lines)
// |// init proc|
// source line 115 (1 lines)
// |// current proc|
// source line 125 (1 lines)
// |// kernel_execve 由模块四（徐）实现，这里只声明，供 user_main 调用。|
// source line 126 (1 lines)
// |// 它的职责：从内核态搭出回用户态的上下文并进入 trap 返回路径。|
// source line 133 (1 lines)
// |//lab4 请补充你在lab4中的代码|
// source line 135 (1 lines)
// |//lab5 function2 YOUR CODE update alloc_proc|
// source line 137 (1 lines)
// |// 【开机流程中的作用】它只做一件事：向内存要一块空档案卡，把所有字段归零。|
// source line 138 (1 lines)
// |// 它不负责让进程跑起来，只负责"造档案"。开机时它被调用三次，分别造出|
// source line 139 (1 lines)
// |// idleproc（0 号空转进程）、initproc（1 号进程）、以及跑 user_main 的那个 2 号进程。|
// source line 140 (1 lines)
// |// 之后每 fork 一个用户进程，也都要再来要一张新卡。|
// source line 141 (1 lines)
// |//|
// source line 142 (1 lines)
// |// alloc_proc - 分配一个 proc_struct 并清零初始化所有字段。|
// source line 143 (1 lines)
// |// 与 lab4 相比，lab5 新增了用户态相关的字段：wait_state、cptr/yptr/optr、|
// source line 144 (1 lines)
// |// 以及（从 lab4 迁移过来的）exit_code。其余字段（state、pid、runs、kstack、|
// source line 145 (1 lines)
// |// need_resched、parent、mm、context、tf、pgdir、flags、name、list_link、|
// source line 146 (1 lines)
// |// hash_link）与 lab4 一致。这里全部初始化为 0/NULL，避免未初始化字段被误用。|
// source line 153 (1 lines)
// |        // 先把整块 PCB 清零，避免任何未显式赋值的字段带垃圾值|
// source line 156 (1 lines)
// |        // 逐字段置默认值（memset 之后这里主要是"写明语义"，便于阅读）|
// source line 157 (1 lines)
// |// 初始状态：尚未初始化|
// source line 158 (1 lines)
// |// -1 表示"尚未分配 pid"，真正的 pid 由 get_pid 分配|
// source line 159 (1 lines)
// |// 运行次数|
// source line 160 (1 lines)
// |// 内核栈地址，setup_kstack 时填充|
// source line 161 (1 lines)
// |// 是否需要重新调度|
// source line 162 (1 lines)
// |// 父进程，do_fork 时设置|
// source line 163 (1 lines)
// |// 用户地址空间；内核线程为 NULL|
// source line 164 (1 lines)
// |// 中断帧，copy_thread 时设置|
// source line 165 (1 lines)
// |        // 页目录的物理地址：内核线程没有 mm，必须共享内核页目录。|
// source line 166 (1 lines)
// |        // proc_run 切进程时直接用 proc->pgdir 写 satp，所以这里绝不能留 0，|
// source line 167 (1 lines)
// |        // 否则第一次切到 initproc 就会让 satp.PPN = 0，取指立刻异常。|
// source line 169 (1 lines)
// |// 进程标志位（PF_EXITING 等）|
// source line 170 (1 lines)
// |// 进程名清零|
// source line 171 (1 lines)
// |// 退出码（lab5 从 lab4 迁移）|
// source line 172 (1 lines)
// |// 等待状态（lab5 新增，WT_CHILD 等）|
// source line 173 (1 lines)
// |        // 进程树三兄弟指针（lab5 新增）：|
// source line 174 (1 lines)
// |// 子/兄/弟 均初始为空|
// source line 176 (1 lines)
// |        // 链表节点先初始化，之后 list_add / hash_proc 才能安全使用|
// source line 183 (1 lines)
// |// set_proc_name - set the name of proc|
// source line 191 (1 lines)
// |// get_proc_name - get the name of proc|
// source line 200 (1 lines)
// |// set_links - set the relation links of process|
// source line 214 (1 lines)
// |// remove_links - clean the relation links of process|
// source line 234 (1 lines)
// |// get_pid - alloc a unique pid for process|
// source line 282 (1 lines)
// |// forkret -- the first kernel entry point of a new thread/process|
// source line 283 (1 lines)
// |// NOTE: the addr of forkret is setted in copy_thread function|
// source line 284 (1 lines)
// |//       after switch_to, the current proc will execute here.|
// source line 291 (1 lines)
// |// hash_proc - add proc into proc hash_list|
// source line 298 (1 lines)
// |// unhash_proc - delete proc from proc hash_list|
// source line 305 (1 lines)
// |// find_proc - find proc frome proc hash_list according to pid|
// source line 324 (1 lines)
// |//lab5 function2 YOUR CODE update kernel_thread|
// source line 326 (1 lines)
// |// 【开机流程中的作用】它把"要跑哪个函数、带什么参数"变成"一个能被调度器接管的线程"。|
// source line 327 (1 lines)
// |// 它不关心那个函数是干什么的，只负责把首次运行的准备做好，然后交给创建流程。|
// source line 328 (1 lines)
// |// 开机时出场两次：第一次造 initproc（1 号进程，主体是 init_main），|
// source line 329 (1 lines)
// |// 第二次造 2 号进程（主体是 user_main）。|
// source line 330 (1 lines)
// |//|
// source line 331 (1 lines)
// |// kernel_thread - 创建一个内核线程，入口为 fn，参数为 arg。|
// source line 332 (1 lines)
// |// 内核线程没有用户地址空间（mm 为 NULL），所以构造一个空的 trapframe，|
// source line 333 (1 lines)
// |// 把 fn 的地址写进 epc、sstatus 置为内核态（SPP=1），再复用 do_fork 完成创建。|
// source line 334 (1 lines)
// |// 之所以走 do_fork 而不是直接 alloc_proc + 手动挂链，是为了让内核线程和|
// source line 335 (1 lines)
// |// 用户进程共用同一套"PCB + 内核栈 + 首次现场 + 进程树"的创建框架。|
// source line 342 (1 lines)
// |    // 内核线程的首次执行现场：|
// source line 343 (1 lines)
// |    // s0 存 fn 地址（entry.S 的 kernel_thread_entry 用 jalr s0 跳转），|
// source line 344 (1 lines)
// |    // s1 存 fn 参数（kernel_thread_entry 用 move a0, s1 传给 fn）|
// source line 348 (1 lines)
// |    // 内核态现场：sstatus 的 SPP 置 1（表示从 S 态返回），SPIE 置 1，SIE 置 0|
// source line 355 (1 lines)
// |// setup_kstack - alloc pages with size KSTACKPAGE as process kernel stack|
// source line 368 (1 lines)
// |// put_kstack - free the memory space of process kernel stack|
// source line 375 (1 lines)
// |// setup_pgdir - alloc one page as PDT|
// source line 391 (1 lines)
// |// put_pgdir - free the memory space of PDT|
// source line 398 (1 lines)
// |//lab5 function3 YOUR CODE update copy_mm|
// source line 400 (2 lines)
// |/* copy_mm - 根据 clone_flags 决定共享还是复制当前进程的 mm。|
// | * 内核线程 current->mm 为 NULL，直接返回；用户进程 fork 时复制 mm。 */|
// source line 407 (1 lines)
// |    // 内核线程没有用户地址空间（mm==NULL），无需复制，直接返回|
// source line 413 (1 lines)
// |    // clone 线程（CLONE_VM）：与父进程共享同一个 mm，只是增加引用计数|
// source line 420 (1 lines)
// |    // 普通 fork：新建 mm、新建页目录、再逐 vma 复制映射|
// source line 431 (1 lines)
// |    // 在锁保护下复制父进程的虚拟内存区域（防止复制期间父进程修改映射）|
// source line 444 (1 lines)
// |    // 增加 mm 引用计数，并把 mm 及其页目录挂到子进程 PCB 上|
// source line 447 (1 lines)
// |// 存页目录的物理地址（proc_run 切 satp 用）|
// source line 459 (1 lines)
// |// copy_thread - 为子进程/线程准备首次运行的内核栈现场|
// source line 466 (1 lines)
// |    // 子进程 fork 返回 0|
// source line 469 (1 lines)
// |    // 用户进程使用传入的用户栈；内核线程用内核栈顶|
// source line 478 (1 lines)
// |//lab5 function2 YOUR CODE|
// source line 481 (1 lines)
// |//lab5 function3 YOUR CODE|
// source line 483 (1 lines)
// |/* do_fork - 创建子进程/线程：PCB、内核栈、用户 mm、首次运行现场、pid、进程树。 */|
// source line 489 (1 lines)
// |    // 进程数已达上限，直接失败（-E_NO_FREE_PROC）|
// source line 497 (1 lines)
// |    // 1. 分配 PCB（proc_struct），失败则返回 -E_NO_MEM|
// source line 503 (1 lines)
// |    // 2. 建立父子关系；父进程此时必须不在等待状态（wait_state==0），|
// source line 504 (1 lines)
// |    //    否则说明父进程正在 do_wait 里睡眠，语义上不允许再 fork|
// source line 508 (1 lines)
// |    // 3. 分配内核栈（KSTACKPAGE 页），失败则回收 PCB|
// source line 514 (1 lines)
// |    // 4. 复制或共享用户地址空间（copy_mm 依据 clone_flags 决定）|
// source line 515 (1 lines)
// |    //    内核线程 mm==NULL 直接通过；用户进程走 dup_mmap 复制|
// source line 521 (1 lines)
// |    // 5. 设置子进程首次被调度时的现场：|
// source line 522 (1 lines)
// |    //    tf 复制父进程的 trapframe、epc 指向入口、sp 指向用户栈/内核栈|
// source line 525 (1 lines)
// |    // 6. 在关中断临界区内一次性完成 pid 分配、hash 挂接、进程树/链表挂接，|
// source line 526 (1 lines)
// |    //    避免并发/中断打断导致进程状态半更新|
// source line 536 (1 lines)
// |    // 7. 子进程设为就绪（PROC_RUNNABLE），返回子进程 pid 给父进程|
// source line 551 (1 lines)
// |// LAB4 legacy: idle 线程主体和进程切换入口|
// source line 576 (1 lines)
// |            // Sv39: satp = MODE(8) << 60 | (页目录物理地址 >> 12)|
// source line 587 (1 lines)
// |//lab5 function4 YOUR CODE|
// source line 611 (1 lines)
// |//lab5 function2 YOUR CODE|
// source line 613 (1 lines)
// |// 【开机流程中的作用】它是整条启动链的总开关，开机初始化走到最后一步时调用它。|
// source line 614 (1 lines)
// |// 此刻系统一个进程都没有，连"当前进程"都是空的。它先建好两张登记表，|
// source line 615 (1 lines)
// |// 再手工造出 idleproc（0 号空转进程），然后调用 kernel_thread 造出|
// source line 616 (1 lines)
// |// initproc（1 号进程，主体是 init_main）。它把系统从"空"推进到"能跑东西"，|
// source line 617 (1 lines)
// |// 是整条启动链的起点。|
// source line 618 (1 lines)
// |//|
// source line 619 (1 lines)
// |// proc_init - 建立 idleproc 和 initproc，把系统推进到"有内核线程可调度"的状态。|
// source line 620 (1 lines)
// |// 这是模块二启动链的总入口，init.c 的 kern_init 在 vmm_init 之后调用它。|
// source line 621 (1 lines)
// |// 步骤：|
// source line 622 (1 lines)
// |//   1. 初始化进程链表和 pid 哈希表；|
// source line 623 (1 lines)
// |//   2. alloc_proc 得到 idleproc，把它的 pgdir 指向 boot_pgdir（复用启动现场）；|
// source line 624 (1 lines)
// |//   3. idleproc 不接入 proc_list，而是直接设成 current；|
// source line 625 (1 lines)
// |//   4. 用 kernel_thread 创建 initproc（入口 init_main，名 "init"）。|
// source line 648 (1 lines)
// |    // 创建 initproc，它是系统里第一个真正的进程，也是后续所有用户进程的祖先|
// source line 662 (1 lines)
// |// 【开机流程中的作用】它是 initproc（1 号进程）的线程主体，也是启动链的收尾指挥。|
// source line 663 (1 lines)
// |// 干两件事：再造 2 号进程（跳板，主体是 user_main），然后一直在那儿等所有孩子进程退出。|
// source line 664 (1 lines)
// |// 它自己不做业务，只负责把启动推到最后一步、再守住场面直到全部收尾。|
// source line 665 (1 lines)
// |//|
// source line 666 (1 lines)
// |// init_main - initproc 的内核线程主体，是系统启动后的收尾控制点。|
// source line 667 (1 lines)
// |// 它创建 user_main 线程，然后进入 do_wait 死循环等待所有用户进程退出，|
// source line 668 (1 lines)
// |// 保证第一个用户进程及其后代全部结束后，内核状态仍然稳定、启动链路逻辑闭合。|
// source line 692 (1 lines)
// |// 【开机流程中的作用】它是 2 号进程的线程主体，是个过渡跳板，唯一任务就是|
// source line 693 (1 lines)
// |// "把这个进程替换掉"。它找到早就躺在内核镜像里的用户程序（hello），触发替换。|
// source line 694 (1 lines)
// |// 替换成功后它再也不返回——因为 2 号进程已经变成 hello 用户进程，PID 仍是 2。|
// source line 695 (1 lines)
// |//|
// source line 696 (1 lines)
// |// user_main - 过渡内核线程：把自己从内核线程转换成第一个用户进程。|
// source line 697 (1 lines)
// |// 它通过 KERNEL_EXECVE2 宏引用"链接进内核镜像的用户程序二进制"符号|
// source line 698 (1 lines)
// |// （start/size 由编译期 -DTEST 注入），调用 kernel_execve 完成真正的转换。|
// source line 699 (1 lines)
// |// 这里的宏实现见上文 KERNEL_EXECVE/KERNEL_EXECVE2 定义。|
// source line 712 (1 lines)
// |// 【开机流程中的作用】它是"换程序"的总调度，负责"清旧"和"触发装新"，|
// source line 713 (1 lines)
// |// 这次的执行者是 2 号进程（原来的 user_main 内核线程）。开机时它还没有地址空间，|
// source line 714 (1 lines)
// |// 所以"清旧"这步是空的，直接去装新程序；只有用户进程之后再 exec，|
// source line 715 (1 lines)
// |// 才有旧地址空间要回收。成功后 2 号进程改名为 "hello"，成为第一个用户进程。|
// source line 716 (1 lines)
// |//|
// source line 717 (1 lines)
// |// do_execve - 用新程序替换当前进程的映像。|
// source line 718 (1 lines)
// |// 先释放当前进程的旧地址空间（mm + 页目录），再调用 load_icode 装载新程序。|
// source line 719 (1 lines)
// |// 注意：必须先回收旧 mm，再装载新程序，否则旧地址空间会残留，造成页表和|
// source line 720 (1 lines)
// |// 物理页泄漏。name/len 目前仅作记录，真正决定装载内容的是 binary/size。|
// source line 725 (1 lines)
// |    // 校验 name 指向的内存是否合法可读（mm==NULL 时走内核地址检查，恒真）|
// source line 731 (1 lines)
// |    // 程序名长度截断到 PROC_NAME_LEN，避免 local_name 越界|
// source line 737 (1 lines)
// |    // 把程序名拷到内核栈上的临时缓冲区（后续 set_proc_name 用它改进程名）|
// source line 744 (1 lines)
// |        // 先把执行流切回内核页表（boot_pgdir），再释放旧用户地址空间，|
// source line 745 (1 lines)
// |        // 否则在仍指向旧页表时释放其物理页会导致访问非法|
// source line 749 (1 lines)
// |        // 引用计数减一；只有归零（无其他线程共享）才真正释放 mm 的|
// source line 750 (1 lines)
// |        // 虚拟内存映射、页目录页和 mm 结构体|
// source line 760 (1 lines)
// |    // 装载新程序：解析 ELF、建立新地址空间、设置首次用户态现场|
// source line 770 (1 lines)
// |    // 装载失败：进程以 ret 错误码退出|
// source line 775 (1 lines)
// |// 【开机流程中的作用】全场最重的一步，执行者是 2 号进程（即将成为 hello）。|
// source line 776 (1 lines)
// |// 它把用户程序的二进制，从"内核镜像里的一堆字节"变成"有自己地址空间、能真正|
// source line 777 (1 lines)
// |// 运行"的进程映像：铺好内存布局、把代码数据搬进去、准备好用户栈，最后把"从哪里|
// source line 778 (1 lines)
// |// 开始执行、用哪个栈、回到哪个特权级"这三件事设好。设对了，返回时 2 号进程才能|
// source line 779 (1 lines)
// |// 真正落到用户态、变成 hello；错一个，装得再好也跑不起来。|
// source line 780 (1 lines)
// |//|
// source line 781 (1 lines)
// |// load_icode - 解析 ELF，建立新进程的用户地址空间并设置首次进入用户态的现场。|
// source line 782 (1 lines)
// |// 步骤：|
// source line 783 (1 lines)
// |//   1. 新建 mm 和页目录；|
// source line 784 (1 lines)
// |//   2. 校验 ELF 头，遍历 PT_LOAD 段，逐段 mm_map 建立 VMA；|
// source line 785 (1 lines)
// |//   3. 逐页分配物理页、拷贝段内容、建立页表映射（权限按段的 p_flags 转换）；|
// source line 786 (1 lines)
// |//   4. 建立用户栈（USTACKTOP 往下 USTACKSIZE 的 VM_STACK 区），并按需映射一页；|
// source line 787 (1 lines)
// |//   5. 用 mm_map 把 BSS 之后到用户栈之间的堆区登记为可读写；|
// source line 788 (1 lines)
// |//   6. 设置 trapframe：epc=ELF 入口、sp=USTACKTOP、sstatus 清 SPP/置 SPIE（U 态返回）；|
// source line 789 (1 lines)
// |//   7. 切换 satp 到新页目录。|
// source line 790 (1 lines)
// |// 关键点：入口地址、用户栈指针、sstatus 特权位必须设对，否则 sret 无法回到用户态。|
// source line 801 (1 lines)
// |    // 新建空 mm 结构（mmap_list 等链表初始化）|
// source line 806 (1 lines)
// |    // 新建页目录：先复制 boot_pgdir（内核映射部分），保证内核地址仍可用|
// source line 812 (1 lines)
// |    // 校验 ELF 魔数，非法则报 -E_INVAL_ELF|
// source line 820 (1 lines)
// |    // 定位程序头表（e_phoff 偏移处，共 e_phnum 个程序头）|
// source line 825 (1 lines)
// |    // 1. 按 PT_LOAD 段建立 VMA|
// source line 844 (1 lines)
// |        // 把 ELF 段的 p_flags 翻译成两套权限位：|
// source line 845 (1 lines)
// |        //   vm_flags（VM_EXEC/VM_WRITE/VM_READ）用于 VMA 的访问控制；|
// source line 846 (1 lines)
// |        //   perm（PTE_X/PTE_W/PTE_R）用于页表项，并叠加 PTE_U（用户可访问）+PTE_V（有效）|
// source line 864 (1 lines)
// |        // 用 p_memsz（内存尺寸，含 BSS 的零填充部分）建立 VMA|
// source line 870 (1 lines)
// |        // 2. 逐页装载段内容并建立映射：|
// source line 871 (1 lines)
// |        //    p_filesz 是文件里实际有内容的部分，p_memsz 里超出 p_filesz 的|
// source line 872 (1 lines)
// |        //    尾部（BSS）保持为 0（新分配的物理页本身就是零页，无需显式清零）|
// source line 878 (1 lines)
// |            // 在 la 处分配一页物理页并建立到用户页表的映射|
// source line 883 (1 lines)
// |            // off：段起始未页对齐时，本页内的有效起始偏移|
// source line 885 (1 lines)
// |            // size_pg：本页要拷贝的字节数——最后一页只拷到段尾 end，|
// source line 886 (1 lines)
// |            //          避免从 binary 越界读取 p_filesz 之外的数据|
// source line 888 (1 lines)
// |            // srcoff：binary 中本页内容的源地址（p_offset + 段内偏移）|
// source line 890 (1 lines)
// |            // 把段内容拷进该物理页（通过内核虚拟地址 page2kva 访问）|
// source line 893 (1 lines)
// |            // 推进到下一页|
// source line 899 (1 lines)
// |    // 3. 建立用户栈（USTACKTOP 向下）|
// source line 906 (1 lines)
// |    // 4. 登记用户堆区：加载段之后到用户栈之间，供后续 sbrk/mmap 使用。|
// source line 907 (1 lines)
// |    //    取 mmap_list 里地址最高的那个 vma（列表按 vm_start 升序），|
// source line 908 (1 lines)
// |    //    它的 vm_end 就是已映射区域的末尾，作为堆的起点。|
// source line 915 (1 lines)
// |        // 只有堆起点确实低于用户栈顶时才登记，避免 mm_map 收到空区间|
// source line 926 (1 lines)
// |    // 5. 切换页表到新地址空间，并设置首次进入用户态的 trapframe|
// source line 932 (1 lines)
// |    // 清空并重设 trapframe，这是该进程第一次被调度、从 sret 进入用户态的现场：|
// source line 935 (1 lines)
// |    // 用户栈指针：从 USTACKTOP 向下生长|
// source line 937 (1 lines)
// |    // 入口地址：ELF 头里的 e_entry（用户程序的 _start）|
// source line 939 (1 lines)
// |    // sstatus：SPP=0（sret 返回到用户态 U），SPIE=1（返回后开启中断）|
// source line 956 (1 lines)
// |// 【开机流程中的作用】它是"等待与收尸"，开机时执行者是 initproc（1 号进程），|
// source line 957 (1 lines)
// |// 出场三次，每次作用不同：|
// source line 958 (1 lines)
// |//   第一次：发现孩子（2 号进程，即将变成 hello）还活着，就把自己标记为"等孩子退出"|
// source line 959 (1 lines)
// |//           并主动让出 CPU——这一步让出很关键，否则跳板永远没机会跑。|
// source line 960 (1 lines)
// |//   第二次：孩子（hello）已经退出变成僵尸，把它从各种登记表里摘掉、释放资源，返回成功。|
// source line 961 (1 lines)
// |//   第三次：发现一个孩子都没有了，返回失败，initproc 收到失败就知道该收场了。|
// source line 962 (1 lines)
// |//|
// source line 963 (1 lines)
// |// do_wait - 让当前进程等待 pid 指定的子进程退出并回收其资源。|
// source line 964 (1 lines)
// |// pid==0 表示等待任意一个子进程；pid>0 等待指定子进程。|
// source line 965 (1 lines)
// |// 找到满足条件的 ZOMBIE 子进程后：记录退出码、从进程树和哈希表摘除、释放其|
// source line 966 (1 lines)
// |// 内核栈和 PCB，返回子进程 pid。若子进程未退出，则当前进程进入睡眠|
// source line 967 (1 lines)
// |// （WT_CHILD），等待子进程 do_exit 时唤醒，与 do_exit 的父子关系/唤醒逻辑配对。|
// source line 972 (1 lines)
// |    // 若调用方要拿退出码，先校验 code_store 指针可写（可写=1）|
// source line 987 (1 lines)
// |        // 指定 pid：只在目标是当前进程的子进程时才视为"有自己的孩子"|
// source line 992 (1 lines)
// |            // 目标已是僵尸态，直接去回收|
// source line 1001 (1 lines)
// |        // pid==0：遍历当前进程的子进程链表（cptr/optr 兄弟链）|
// source line 1006 (1 lines)
// |            // 任一子进程已是僵尸态即回收|
// source line 1016 (1 lines)
// |        // 有子进程但都还没退出：自己睡下去（WT_CHILD），等 do_exit 唤醒|
// source line 1020 (1 lines)
// |        // 被唤醒后若自己被标记要退出（比如被 kill），则直接退出|
// source line 1025 (1 lines)
// |        // 重新检查是否有可回收的僵尸子进程|
// source line 1028 (1 lines)
// |    // 连一个子进程都没有（或指定 pid 不是自己孩子）：返回错误|
// source line 1032 (1 lines)
// |    // idleproc/initproc 永远不能被回收，否则系统失去启动根基|
// source line 1037 (1 lines)
// |    // 回填子进程退出码|
// source line 1042 (1 lines)
// |    // 在关中断临界区内从哈希表和进程树/链表摘除，保证状态一致|
// source line 1049 (1 lines)
// |    // 释放子进程内核栈和 PCB|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 17 (45 lines)
// |/* ------------- process/thread mechanism design&implementation -------------|
// |(an simplified Linux process/thread mechanism )|
// |introduction:|
// |  ucore implements a simple process/thread mechanism. process contains the independent memory sapce, at least one threads|
// |for execution, the kernel data(for management), processor state (for context switch), files(in lab6), etc. ucore needs to|
// |manage all these details efficiently. In ucore, a thread is just a special kind of process(share process's memory).|
// |------------------------------|
// |process state       :     meaning               -- reason|
// |    PROC_UNINIT     :   uninitialized           -- alloc_proc|
// |    PROC_SLEEPING   :   sleeping                -- try_free_pages, do_wait, do_sleep|
// |    PROC_RUNNABLE   :   runnable(maybe running) -- proc_init, wakeup_proc,|
// |    PROC_ZOMBIE     :   almost dead             -- do_exit|
// ||
// |-----------------------------|
// |process state changing:|
// ||
// |  alloc_proc                                 RUNNING|
// |      +                                   +--<----<--+|
// |      +                                   + proc_run +|
// |      V                                   +-->---->--+|
// |PROC_UNINIT -- proc_init/wakeup_proc --> PROC_RUNNABLE -- try_free_pages/do_wait/do_sleep --> PROC_SLEEPING --|
// |                                           A      +                                                           +|
// |                                           |      +--- do_exit --> PROC_ZOMBIE                                +|
// |                                           +                                                                  +|
// |                                           -----------------------wakeup_proc----------------------------------|
// |-----------------------------|
// |process relations|
// |parent:           proc->parent  (proc is children)|
// |children:         proc->cptr    (proc is parent)|
// |older sibling:    proc->optr    (proc is younger sibling)|
// |younger sibling:  proc->yptr    (proc is older sibling)|
// |-----------------------------|
// |related syscall for process:|
// |SYS_exit        : process exit,                           -->do_exit|
// |SYS_fork        : create child process, dup mm            -->do_fork-->wakeup_proc|
// |SYS_wait        : wait process                            -->do_wait|
// |SYS_exec        : after fork, process execute a program   -->load a program and refresh the mm|
// |SYS_clone       : create child thread                     -->do_fork-->wakeup_proc|
// |SYS_yield       : process flag itself need resecheduling, -- proc->need_sched=1, then scheduler will rescheule this process|
// |SYS_sleep       : process sleep                           -->do_sleep|
// |SYS_kill        : kill process                            -->do_kill-->proc->flags |= PF_EXITING|
// |                                                                 -->wakeup_proc-->do_wait-->do_exit|
// |SYS_getpid      : get the process's pid|
// ||
// |*/|
// source line 63 (1 lines)
// |// the process set's list|
// source line 70 (1 lines)
// |// has list for process set based on pid|
// source line 73 (1 lines)
// |// idle proc|
// source line 75 (1 lines)
// |// init proc|
// source line 77 (1 lines)
// |// current proc|
// source line 92 (1 lines)
// |// lab4 PCB 初始化基础|
// source line 94 (1 lines)
// |//lab5 function2 2514022 update alloc_proc|
// source line 96 (1 lines)
// |// alloc_proc - 分配一个 proc_struct 并清零初始化所有字段。|
// source line 97 (1 lines)
// |// 与 lab4 相比，lab5 新增了用户态相关的字段：wait_state、cptr/yptr/optr、|
// source line 98 (1 lines)
// |// 以及（从 lab4 迁移过来的）exit_code。其余字段（state、pid、runs、kstack、|
// source line 99 (1 lines)
// |// need_resched、parent、mm、context、tf、pgdir、flags、name、list_link、|
// source line 100 (1 lines)
// |// hash_link）与 lab4 一致。这里全部初始化为 0/NULL，避免未初始化字段被误用。|
// source line 107 (1 lines)
// |        // 逐字段清零/置默认值，避免未初始化字段被误用|
// source line 108 (1 lines)
// |// 初始状态：尚未初始化|
// source line 109 (1 lines)
// |// -1 表示"尚未分配 pid"，真正的 pid 由 get_pid 分配|
// source line 110 (1 lines)
// |// 运行次数|
// source line 111 (1 lines)
// |// 内核栈地址，setup_kstack 时填充|
// source line 112 (1 lines)
// |// 是否需要重新调度|
// source line 113 (1 lines)
// |// 父进程，do_fork 时设置|
// source line 114 (1 lines)
// |// 用户地址空间；内核线程为 NULL|
// source line 115 (1 lines)
// |// 上下文（寄存器现场）|
// source line 116 (1 lines)
// |// 中断帧，copy_thread 时设置|
// source line 117 (1 lines)
// |// 内核线程复用启动页表|
// source line 118 (1 lines)
// |// 进程标志位（PF_EXITING 等）|
// source line 119 (1 lines)
// |// 进程名清零|
// source line 120 (1 lines)
// |// 退出码（lab5 从 lab4 迁移）|
// source line 121 (1 lines)
// |// 等待状态（lab5 新增，WT_CHILD 等）|
// source line 122 (1 lines)
// |        // 进程树三兄弟指针（lab5 新增）：|
// source line 123 (1 lines)
// |// 子/兄/弟 均初始为空|
// source line 128 (1 lines)
// |// set_proc_name - set the name of proc|
// source line 137 (1 lines)
// |// get_proc_name - get the name of proc|
// source line 146 (1 lines)
// |// set_links - set the relation links of process|
// source line 160 (1 lines)
// |// remove_links - clean the relation links of process|
// source line 180 (1 lines)
// |// get_pid - alloc a unique pid for process|
// source line 228 (1 lines)
// |// forkret -- the first kernel entry point of a new thread/process|
// source line 229 (1 lines)
// |// NOTE: the addr of forkret is setted in copy_thread function|
// source line 230 (1 lines)
// |//       after switch_to, the current proc will execute here.|
// source line 237 (1 lines)
// |// hash_proc - add proc into proc hash_list|
// source line 244 (1 lines)
// |// unhash_proc - delete proc from proc hash_list|
// source line 251 (1 lines)
// |// find_proc - find proc frome proc hash_list according to pid|
// source line 270 (1 lines)
// |//lab5 function2 2514022 update kernel_thread|
// source line 272 (1 lines)
// |// kernel_thread - 创建一个内核线程，入口为 fn，参数为 arg。|
// source line 273 (1 lines)
// |// 内核线程没有用户地址空间（mm 为 NULL），所以构造一个空的 trapframe，|
// source line 274 (1 lines)
// |// 把 fn 的地址写进 epc、sstatus 置为内核态（SPP=1），再复用 do_fork 完成创建。|
// source line 275 (1 lines)
// |// 之所以走 do_fork 而不是直接 alloc_proc + 手动挂链，是为了让内核线程和|
// source line 276 (1 lines)
// |// 用户进程共用同一套"PCB + 内核栈 + 首次现场 + 进程树"的创建框架。|
// source line 283 (1 lines)
// |    // 内核线程的首次执行现场：|
// source line 284 (1 lines)
// |    // s0 存 fn 地址（entry.S 的 kernel_thread_entry 用 jalr s0 跳转），|
// source line 285 (1 lines)
// |    // s1 存 fn 参数（kernel_thread_entry 用 move a0, s1 传给 fn）|
// source line 289 (1 lines)
// |    // 内核态现场：sstatus 的 SPP 置 1（表示从 S 态返回），SPIE 置 1，SIE 置 0|
// source line 296 (1 lines)
// |// setup_kstack - alloc pages with size KSTACKPAGE as process kernel stack|
// source line 309 (1 lines)
// |// put_kstack - free the memory space of process kernel stack|
// source line 316 (1 lines)
// |// setup_pgdir - alloc one page as PDT|
// source line 332 (1 lines)
// |// put_pgdir - free the memory space of PDT|
// source line 339 (1 lines)
// |//lab5 function3 2510538 update copy_mm|
// source line 341 (9 lines)
// |/*PCB是什么？|
// |struct proc_struct 里的字段可以分成几组：|
// |身份：pid 是进程号，name 是进程名；|
// |状态：state 是 PROC_UNINIT/PROC_RUNNABLE/PROC_SLEEPING/PROC_ZOMBIE，runs 是运行次数，need_resched 表示是否需要让出 CPU，flags 是 PF_EXITING 之类的标志；|
// |执行资源：kstack 是内核栈，context 是线程切换保存的 ra/sp/s0~s11，tf 是 Trap 保存的完整现场；|
// |地址空间：mm 指向用户地址空间，内核线程的 mm 是 NULL；pgdir 是根页表的物理地址，proc_run 用它设置 satp；|
// |关系：parent 指向父进程，cptr 指向最年轻的孩子，optr 指向更年长的兄弟，yptr 指向更年轻的兄弟；|
// |组织：list_link 把 PCB 挂到全局 proc_list，hash_link 把 PCB 挂到 pid 哈希桶；|
// |退出/等待：exit_code 保存退出码，wait_state 保存等待状态。*/|
// source line 351 (1 lines)
// |//current 是一个全局指针，指向当前正在运行的 PCB。idleproc 是第 0 个 PCB，initproc 是第 1 个 PCB。|
// source line 353 (35 lines)
// |/*|
// |声明定义：Page.ref，引用计数。数的是这个物理页当前被多少条 PTE 指向。一个进程可以把同一个物理页映射到两个不同的虚拟地址，这时 ref 也会是 2。|
// |父进程页表：|
// |  VPN 3  ──►  PTE  ──►  Frame 7|
// |子进程页表：|
// |  VPN 3  ──►  PTE  ──►  Frame 7|
// |此时有Page[7].ref = 2|
// ||
// |mm_count 是 mm_struct 里的计数，它数的是有多少个进程共享这同一个 mm。|
// |普通 fork 后，父子各有一个 mm，所以两个 mm_count 都是 1；但某个数据页被父子两条 PTE 映射，所以那个页的 Page.ref 是 2。|
// |pid 是进程号。子进程的 pid 是 get_pid() 分配的正数，不是 0。fork 在子进程里返回 0，这个 0 不是子进程的 pid，只是系统调用返回值，表示“我是子进程”。|
// ||
// |mm_struct里都有什么？mm全程memory management是一个用户地址空间的管理结构，不是页表本身，也不是数据，它存的有VMA链表，表示哪些区间合法；根页表指针，指向根页表；VMA数量、锁|
// |在lab5里：mm_map：创建一个 VMA；mm_unmap：删除一个 VMA；do_pgfault：真正建立 PTE，把虚拟页映射到物理页。|
// |所以“map”在不同层有不同含义：VMA 层：登记“这段地址合法”；PTE 层：建立“这个虚拟页到物理页”的映射。|
// ||
// |mmap_cache 到底怎么加速？|
// |mmap_list:|
// |  VMA1 [0x1000, 0x2000) 代码|
// |  VMA2 [0x3000, 0x5000) 数据|
// |  VMA3 [0x7000, 0x9000) 栈|
// |第一次 find_vma(0x3100)：缓存为空，从头遍历，命中 VMA2，缓存=VMA2。|
// |第二次 find_vma(0x3200)：缓存 VMA2 包含 0x3200，直接命中，不用遍历。|
// |如果下一次 find_vma(0x7100)：缓存 VMA2 不包含，仍然要从头遍历到 VMA3。|
// ||
// ||
// |为什么需要 PTE_COW？|
// |如果只看 PTE_W=0，无法区分：|
// |代码页，真正只读，写它应该报错；|
// |COW 数据页，原本可写，只是暂时只读，写它应该复制。|
// |PTE_COW 就是软件给第二种页打的标记。|
// ||
// |PTE_W = 0     不能写，写会缺页|
// |PTE_COW = 1   这是 COW 共享页，不是真正只读|
// |*/|
// source line 389 (4 lines)
// |/*怎么证明代码是对的：三句话|
// |fork 后看不变量：子进程有独立 mm/页表，VMA 区间和权限与父进程一致且有序不重叠，COW 页父子 PTE 指向同一物理页、都无 W 且 Page.ref 等于映射条数。|
// |写缺页后看状态：写者拿到新页且 PTE 可写，另一方仍指向旧页且内容不变，旧页 ref 减一、新页 ref 正确，TLB 已刷新并且返回后重试原写指令。|
// |用测试验证行为：forktest 看 32 个子进程的创建/等待数量，exit 看退出码，forktree 看多层 fork，COW 用例看父子写隔离、多子进程和引用计数；最终以合并版的 make grade/QEMU 结果为准。*/|
// source line 394 (2 lines)
// |/* copy_mm - 根据 clone_flags 决定共享还是复制当前进程的 mm。|
// | * 内核线程 current->mm 为 NULL，直接返回；用户进程 fork 时复制 mm。 */|
// source line 401 (1 lines)
// |    // 内核线程没有用户地址空间（mm==NULL），无需复制，直接返回|
// source line 402 (1 lines)
// |    //如果 current->mm == NULL，说明当前是内核线程，它没有用户地址空间，copy_mm 直接返回，子进程也没有用户 mm。|
// source line 408 (1 lines)
// |    // clone 线程（CLONE_VM）：与父进程共享同一个 mm，只是增加引用计数|
// source line 409 (1 lines)
// |    //如果 clone_flags & CLONE_VM 为真，说明调用者要求共享虚拟内存，copy_mm 把 mm 设为 oldmm，不新建页表，成功后把 mm_count 加一|
// source line 410 (1 lines)
// |//copy_mm 检查 clone_flags 里这一位是不是 1。如果是 1，它就执行共享分支；如果是 0，就走普通 fork 的复制分支。copy_mm 检查 clone_flags 里这一位是不是 1。如果是 1，它就执行共享分支；如果是 0，就走普通 fork 的复制分支。|
// source line 416 (1 lines)
// |    // 普通 fork：新建 mm、新建页目录、再逐 vma 复制映射|
// source line 417 (1 lines)
// |    //否则是普通 fork，copy_mm 调 mm_create 新建 mm，调 setup_pgdir 新建根页表，调 dup_mmap 复制 VMA 和数据页，最后把 proc->mm 和 proc->pgdir 填好。|
// source line 419 (1 lines)
// |//调用 mm_create()；把返回的指针赋给变量 mm；判断赋值后的 mm 是否等于 NULL；|
// source line 420 (1 lines)
// |        //如果等于 NULL，说明内存分配失败，执行 goto bad_mm；如果不等于 NULL，mm 就是新地址空间，继续执行 setup_pgdir(mm)。|
// source line 424 (1 lines)
// |//setup_pgdir 为子进程分配一页作为根页表，并把内核启动页表 boot_pgdir_va 的内容复制进去；|
// source line 425 (1 lines)
// |        //这样用户进程进内核后仍然能访问内核空间，同时子进程拥有自己的根页表，不会和父进程共享页目录。|
// source line 429 (8 lines)
// |    /*|
// |            mm      页表      VMA      数据页                  mm_count      Page.ref|
// |普通 fork    新建     新建      复制     COW 共享，写时复制      各 1          数据页 +1|
// |CLONE_VM   共享     共享      共享     直接共享，写立即可见     加 1          不变（没有新增 PTE）|
// |    对于写立即可见的定义：|
// |    在 CLONE_VM 下，父子共享的是同一张页表和同一个物理页，所以一方写进去的内容，另一方马上就能看到。|
// |    普通 fork 的 COW 则相反：fork 后父子 PTE 都不可写，谁写谁触发缺页，复制出自己的一页，之后双方各写各的，互相看不见。   |
// |   */|
// source line 439 (1 lines)
// |    // 在锁保护下复制父进程的虚拟内存区域（防止复制期间父进程修改映射）|
// source line 452 (1 lines)
// |    // 增加 mm 引用计数，并把 mm 及其页目录挂到子进程 PCB 上|
// source line 455 (1 lines)
// |// 存页目录的物理地址（proc_run 切 satp 用）|
// source line 456 (1 lines)
// |    //mm_count 数的是“有多少个进程共享这个 mm”，不是物理页被多少条 PTE 映射；|
// source line 457 (1 lines)
// |    // 普通 fork 时子进程新建 mm，所以子 mm_count 从 0 加到 1，父进程自己的 mm_count 仍然是 1。|
// source line 458 (1 lines)
// |    // Page.ref 是后面 copy_range 里按 PTE 条数增加的，两者不是同一个计数。|
// source line 470 (1 lines)
// |// copy_thread - 为子进程/线程准备首次运行的内核栈现场|
// source line 471 (1 lines)
// |// 为什么叫“首次”？首次：这个新创建出来的子进程，第一次被调度器选中、第一次开始执行的那一刻。|
// source line 472 (1 lines)
// |//每次调用 fork，do_fork 都会创建一个新的 PCB。这个新 PCB 从来没有运行过，它的 context 和 tf 都是空的，|
// source line 473 (1 lines)
// |// 所以内核必须给它准备一套“第一次被调度时从哪里开始、用哪个栈、寄存器是什么”的现场。这个准备工作就是 copy_thread。|
// source line 477 (9 lines)
// |    /*proc：子进程 PCB；esp：用户栈指针，如果是内核线程传 0；tf：父进程的 trapframe，或者内核线程的模板|
// |   |
// |   * 对于内核线程传0：kernel_thread 主动把整数 0 作为 do_fork 的第二个参数传进去；do_fork 又把这个 0 作为 copy_thread 的 esp 参数传进去；|
// |    copy_thread 收到 esp == 0，于是选择使用内核栈顶，而不是用户栈。|
// |    |
// |    * proc->kstack：子进程内核栈基址；KSTACKSIZE：内核栈大小；struct trapframe：Trap 现场，包含 32 个通用寄存器、status、epc、tval、cause；|
// |    * proc->tf：子进程的 trapframe 指针；gpr.a0：通用寄存器 a0，函数参数/返回值；gpr.sp：栈指针；context.ra：切换后返回地址；context.sp：切换后栈指针|
// |    forkret：子进程第一次被调度时进入的内核函数。|
// |    */|
// source line 487 (1 lines)
// |    //在子进程内核栈的最顶端，放一份父进程 trapframe 的拷贝。|
// source line 491 (1 lines)
// |    // 子进程 fork 返回 0|
// source line 492 (1 lines)
// |//a0 是 RISC-V 的函数参数/返回值寄存器。子进程从 fork 返回时，用户态看到 a0=0，这就是“我是子进程”的约定。|
// source line 494 (1 lines)
// |    // 用户进程使用传入的用户栈；内核线程用内核栈顶|
// source line 495 (1 lines)
// |    //用户进程 fork：esp 是父进程传进来的用户栈指针，子进程继续用这个用户栈；|
// source line 496 (1 lines)
// |    //内核线程：esp=0，子进程用内核栈顶。|
// source line 499 (1 lines)
// |    //context 是线程切换保存的最小现场：|
// source line 500 (1 lines)
// |//ra：切换后从哪个函数继续；|
// source line 501 (1 lines)
// |//sp：用哪个栈。|
// source line 506 (1 lines)
// |//lab5 function3 2510538|
// source line 508 (1 lines)
// |/* do_fork - 创建子进程/线程：PCB、内核栈、用户 mm、首次运行现场、pid、进程树。 */|
// source line 513 (3 lines)
// |    /*|
// |    clone_flags：克隆标志位，决定共享还是复制；stack：子进程的用户栈指针；内核线程传 0；tf：trapframe 模板，父进程的当前现场，或者 kernel_thread 构造的现场。|
// |    */|
// source line 518 (1 lines)
// |    // 进程数已达上限，直接失败（-E_NO_FREE_PROC）|
// source line 519 (1 lines)
// |//nr_process：当前进程总数；|
// source line 526 (1 lines)
// |    // 1. 分配 PCB（proc_struct），失败则返回 -E_NO_MEM|
// source line 532 (1 lines)
// |    // 2. 建立父子关系；父进程此时必须不在等待状态（wait_state==0），|
// source line 533 (1 lines)
// |    //    否则说明父进程正在 do_wait 里睡眠，语义上不允许再 fork|
// source line 537 (1 lines)
// |    // 3. 分配内核栈（KSTACKPAGE 页），失败则回收 PCB|
// source line 538 (1 lines)
// |//setup_kstack(proc)：分配子进程内核栈；|
// source line 543 (1 lines)
// |    // 4. 复制或共享用户地址空间（copy_mm 依据 clone_flags 决定）|
// source line 544 (1 lines)
// |    //    内核线程 mm==NULL 直接通过；用户进程走 dup_mmap 复制|
// source line 545 (1 lines)
// |//copy_mm(clone_flags, proc)：处理地址空间；|
// source line 550 (1 lines)
// |    // 5. 设置子进程首次被调度时的现场：|
// source line 551 (1 lines)
// |    //    tf 复制父进程的 trapframe、epc 指向入口、sp 指向用户栈/内核栈|
// source line 552 (1 lines)
// |//copy_thread(proc, stack, tf)：准备首次执行现场；|
// source line 554 (1 lines)
// |    // 6. 在关中断临界区内一次性完成 pid 分配、hash 挂接、进程树/链表挂接，|
// source line 555 (1 lines)
// |    //    避免并发/中断打断导致进程状态半更新|
// source line 559 (1 lines)
// |//这里给子进程分配真实的、唯一的 pid。父进程的 fork 返回这个 pid，而子进程的 fork 返回 0|
// source line 560 (1 lines)
// |        //0 不是子进程的 pid，只是 copy_thread 写入子进程 a0 的返回值，表示“我是子进程”。|
// source line 561 (1 lines)
// |//把 PCB 挂到 pid 哈希桶；|
// source line 562 (1 lines)
// |//挂到全局进程链表和父子/兄弟树；|
// source line 564 (1 lines)
// |//关/开中断，保护 pid、hash、链表更新。|
// source line 566 (1 lines)
// |    // 7. 子进程设为就绪（PROC_RUNNABLE），返回子进程 pid 给父进程|
// source line 567 (1 lines)
// |//把状态改成 RUNNABLE；|
// source line 579 (5 lines)
// |/*失败路径：|
// |setup_kstack 失败：释放 PCB；|
// |copy_mm 失败：释放内核栈 + PCB；|
// |不能让半成品被调度器看到。|
// |*/|
// source line 587 (1 lines)
// |// LAB4 legacy: idle 线程主体和进程切换入口|
// source line 612 (1 lines)
// |            // Sv39: satp = MODE(8) << 60 | (页目录物理地址 >> 12)|
// source line 623 (1 lines)
// |// lab5 function4 2510789|
// source line 715 (1 lines)
// |// lab5 function2 2514022. 首个内核线程复用通用的 trap 返回路径。|
// source line 751 (1 lines)
// |//lab5 function2 2514022|
// source line 753 (1 lines)
// |// proc_init - 建立 idleproc 和 initproc，把系统推进到"有内核线程可调度"的状态。|
// source line 754 (1 lines)
// |// 这是模块二启动链的总入口，init.c 的 kern_init 在 vmm_init 之后调用它。|
// source line 755 (1 lines)
// |// 步骤：|
// source line 756 (1 lines)
// |//   1. 初始化进程链表和 pid 哈希表；|
// source line 757 (1 lines)
// |//   2. alloc_proc 得到 idleproc，把它的 pgdir 指向 boot_pgdir（复用启动现场）；|
// source line 758 (1 lines)
// |//   3. idleproc 不接入 proc_list，而是直接设成 current；|
// source line 759 (1 lines)
// |//   4. 用 kernel_thread 创建 initproc（入口 init_main，名 "init"）。|
// source line 782 (1 lines)
// |    // 创建 initproc，它是系统里第一个真正的进程，也是后续所有用户进程的祖先|
// source line 796 (1 lines)
// |// init_main - initproc 的内核线程主体，是系统启动后的收尾控制点。|
// source line 797 (1 lines)
// |// 它创建 user_main 线程，然后进入 do_wait 死循环等待所有用户进程退出，|
// source line 798 (1 lines)
// |// 保证第一个用户进程及其后代全部结束后，内核状态仍然稳定、启动链路逻辑闭合。|
// source line 830 (1 lines)
// |// user_main - 过渡内核线程：把自己从内核线程转换成第一个用户进程。|
// source line 831 (1 lines)
// |// 它通过 KERNEL_EXECVE2 宏引用"链接进内核镜像的用户程序二进制"符号|
// source line 832 (1 lines)
// |// （start/size 由编译期 -DTEST 注入），调用 kernel_execve 完成真正的转换。|
// source line 833 (1 lines)
// |// 这里的宏实现见上文 KERNEL_EXECVE/KERNEL_EXECVE2 定义。|
// source line 846 (1 lines)
// |// do_execve - 用新程序替换当前进程的映像。|
// source line 847 (1 lines)
// |// 先释放当前进程的旧地址空间（mm + 页目录），再调用 load_icode 装载新程序。|
// source line 848 (1 lines)
// |// 注意：必须先回收旧 mm，再装载新程序，否则旧地址空间会残留，造成页表和|
// source line 849 (1 lines)
// |// 物理页泄漏。name/len 目前仅作记录，真正决定装载内容的是 binary/size。|
// source line 869 (1 lines)
// |    // 用户态提供的 ELF 字节属于旧地址空间，先复制到内核再释放旧 mm。|
// source line 900 (1 lines)
// |// load_icode - 解析 ELF，建立新进程的用户地址空间并设置首次进入用户态的现场。|
// source line 901 (1 lines)
// |// 步骤：|
// source line 902 (1 lines)
// |//   1. 新建 mm 和页目录；|
// source line 903 (1 lines)
// |//   2. 校验 ELF 头，遍历 PT_LOAD 段，逐段 mm_map 建立 VMA；|
// source line 904 (1 lines)
// |//   3. 逐页分配物理页、拷贝段内容、建立页表映射（权限按段的 p_flags 转换）；|
// source line 905 (1 lines)
// |//   4. 登记带守卫页的用户栈区域，访问时按需分配；|
// source line 906 (1 lines)
// |//   6. 设置 trapframe：epc=ELF 入口、sp=USTACKTOP、sstatus 清 SPP/置 SPIE（U 态返回）；|
// source line 907 (1 lines)
// |//   7. 切换 satp 到新页目录。|
// source line 908 (1 lines)
// |// 关键点：入口地址、用户栈指针、sstatus 特权位必须设对，否则 sret 无法回到用户态。|
// source line 919 (1 lines)
// |    // 新建空 mm 结构（mmap_list 等链表初始化）|
// source line 924 (1 lines)
// |    // 新建页目录：先复制 boot_pgdir（内核映射部分），保证内核地址仍可用|
// source line 977 (1 lines)
// |        // 含文件数据的页先装载。纯 BSS 页由缺页处理器按需分配并清零。|
// source line 1007 (1 lines)
// |    // 5. 切换页表到新地址空间，并设置首次进入用户态的 trapframe|
// source line 1014 (1 lines)
// |    // 清空并重设 trapframe，这是该进程第一次被调度、从 sret 进入用户态的现场：|
// source line 1017 (1 lines)
// |    // 用户栈指针：从 USTACKTOP 向下生长|
// source line 1019 (1 lines)
// |    // 入口地址：ELF 头里的 e_entry（用户程序的 _start）|
// source line 1021 (1 lines)
// |    // sstatus：SPP=0（sret 返回到用户态 U），SPIE=1（返回后开启中断）|
// source line 1038 (1 lines)
// |// do_wait - 让当前进程等待 pid 指定的子进程退出并回收其资源。|
// source line 1039 (1 lines)
// |// pid==0 表示等待任意一个子进程；pid>0 等待指定子进程。|
// source line 1040 (1 lines)
// |// 找到满足条件的 ZOMBIE 子进程后：记录退出码、从进程树和哈希表摘除、释放其|
// source line 1041 (1 lines)
// |// 内核栈和 PCB，返回 0。若子进程未退出，则当前进程进入睡眠|
// source line 1042 (1 lines)
// |// （WT_CHILD），等待子进程 do_exit 时唤醒，与 do_exit 的父子关系/唤醒逻辑配对。|
// source line 1047 (1 lines)
// |    // 若调用方要拿退出码，先校验 code_store 指针可写（可写=1）|
// source line 1062 (1 lines)
// |        // 指定 pid：只在目标是当前进程的子进程时才视为"有自己的孩子"|
// source line 1067 (1 lines)
// |            // 目标已是僵尸态，直接去回收|
// source line 1076 (1 lines)
// |        // pid==0：遍历当前进程的子进程链表（cptr/optr 兄弟链）|
// source line 1081 (1 lines)
// |            // 任一子进程已是僵尸态即回收|
// source line 1091 (1 lines)
// |        // 有子进程但都还没退出：自己睡下去（WT_CHILD），等 do_exit 唤醒|
// source line 1095 (1 lines)
// |        // 被唤醒后若自己被标记要退出（比如被 kill），则直接退出|
// source line 1100 (1 lines)
// |        // 重新检查是否有可回收的僵尸子进程|
// source line 1103 (1 lines)
// |    // 连一个子进程都没有（或指定 pid 不是自己孩子）：返回错误|
// source line 1107 (1 lines)
// |    // idleproc/initproc 永远不能被回收，否则系统失去启动根基|
// source line 1112 (1 lines)
// |    // 回填子进程退出码|
// source line 1120 (1 lines)
// |    // 在关中断临界区内从哈希表和进程树/链表摘除，保证状态一致|
// source line 1127 (1 lines)
// |    // 释放子进程内核栈和 PCB|
// END ARCHIVE COMMENTS lab5(2).zip
// BEGIN ARCHIVE COMMENTS 本地前版 8cb8348 补回注释
// source line 96 (1 lines)
// |// alloc_proc - 分配一个 proc_struct 并清零初始化所有字段。|
// source line 97 (1 lines)
// |// 与 lab4 相比，lab5 新增了用户态相关的字段：wait_state、cptr/yptr/optr、|
// source line 98 (1 lines)
// |// 以及（从 lab4 迁移过来的）exit_code。其余字段（state、pid、runs、kstack、|
// source line 99 (1 lines)
// |// need_resched、parent、mm、context、tf、pgdir、flags、name、list_link、|
// source line 100 (1 lines)
// |// hash_link）与 lab4 一致。这里全部初始化为 0/NULL，避免未初始化字段被误用。|
// source line 272 (1 lines)
// |// kernel_thread - 创建一个内核线程，入口为 fn，参数为 arg。|
// source line 273 (1 lines)
// |// 内核线程没有用户地址空间（mm 为 NULL），所以构造一个空的 trapframe，|
// source line 274 (1 lines)
// |// 把 fn 的地址写进 epc、sstatus 置为内核态（SPP=1），再复用 do_fork 完成创建。|
// source line 275 (1 lines)
// |// 之所以走 do_fork 而不是直接 alloc_proc + 手动挂链，是为了让内核线程和|
// source line 276 (1 lines)
// |// 用户进程共用同一套"PCB + 内核栈 + 首次现场 + 进程树"的创建框架。|
// source line 341 (2 lines)
// |/* copy_mm - 根据 clone_flags 决定共享还是复制当前进程的 mm。|
// | * 内核线程 current->mm 为 NULL，直接返回；用户进程 fork 时复制 mm。 */|
// source line 400 (1 lines)
// |// copy_thread - 为子进程/线程准备首次运行的内核栈现场|
// source line 421 (1 lines)
// |/* do_fork - 创建子进程/线程：PCB、内核栈、用户 mm、首次运行现场、pid、进程树。 */|
// source line 745 (1 lines)
// |// 它通过 KERNEL_EXECVE2 宏引用"链接进内核镜像的用户程序二进制"符号|
// source line 746 (1 lines)
// |// （start/size 由编译期 -DTEST 注入），调用 kernel_execve 完成真正的转换。|
// source line 761 (1 lines)
// |// 先释放当前进程的旧地址空间（mm + 页目录），再调用 load_icode 装载新程序。|
// source line 762 (1 lines)
// |// 注意：必须先回收旧 mm，再装载新程序，否则旧地址空间会残留，造成页表和|
// source line 763 (1 lines)
// |// 物理页泄漏。name/len 目前仅作记录，真正决定装载内容的是 binary/size。|
// END ARCHIVE COMMENTS 本地前版 8cb8348 补回注释
