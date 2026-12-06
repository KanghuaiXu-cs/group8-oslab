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
