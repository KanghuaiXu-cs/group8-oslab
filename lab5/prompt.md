# Lab 5 提示词记录

本文件按课程模板记录合并后的可复用提示词。邓翔予随包提供了模块二规格，张铭瑞随包提供了模块三及 COW 的实现说明。相应段落依据这些材料和合并后的代码整理。验证和迭代记录见 [report.md](./report.md)。

## 1. 模块一：系统调用与 trap

负责人 2510789 徐康怀

### [PROMPT]

在 riscv64-ucore 的 Lab 5 中，完成 kern/trap/trap.c、kern/syscall/syscall.c 和 user/libs 的系统调用路径。阅读已有进程接口，补齐用户态到内核态再到用户态的控制流。保留 lab5 标记并写明学号 2510789。

### [RELY]

- libs/unistd.h 中的 SYS_*，kern/trap/trap.h 中的 trapframe 与 pushregs。
- riscv.h 提供 CAUSE_USER_ECALL、CAUSE_LOAD_PAGE_FAULT、CAUSE_STORE_PAGE_FAULT、SSTATUS_SPP。
- proc.h 提供 current、do_exit、do_fork、do_wait、do_execve、do_yield、do_kill。
- VMM 的 user_mem_check、copy_from_user、copy_to_user、do_pgfault。
- 控制台 cputchar、当前用户页表查询，以及队友的 U/S 双向 SAVE_ALL 与 RESTORE_ALL。

### [GUARANTEE]

实现 exception_handler、syscall，以及 sys_exit、sys_fork、sys_wait、sys_exec、sys_yield、sys_kill、sys_getpid、sys_putc、sys_pgdir。编译用户库并验证 ABI。用户页表显示当前进程可访问的范围与权限。

### [SPECIFICATION]

- 用户 ecall 只将 EPC 前移一次，子进程继承更新后的返回地址。保存的 a0 是调用编号，a1–a5 是 XLEN 宽度的参数，返回值写回 a0。
- 分发表先检查索引范围和空表项，无效号返回 -E_INVAL。用户 ABI 包装使用固定数量的参数和明确的输入输出约束。
- fork 交给 do_fork；wait 的退出码指针交给 do_wait 检查；exec 的参数交给 do_execve 复制与校验。putc 只取一个字符。页表查询不显示内核映射。
- 合法的用户缺页交给 VMM，成功后重试原指令。无效的用户访问退出当前进程。内核自身不可恢复的异常报告诊断。
- 使用课程注入测试核对 EPC、getpid 和非法号，再用真实用户程序和双 GDB 验证。

## 2. 模块二：首个用户进程与装载

负责人 2514022 邓翔予

### [PROMPT]

根据队友提交的 proc.c 与课程的首次进入用户态流程，完成 alloc_proc、proc_init、kernel_thread、init_main、user_main、kernel_execve、do_execve、load_icode、do_wait 的衔接。检查旧代码的页目录、栈、BSS 与退出码行为。

### [RELY]

- proc_struct、mm_struct、vma_struct、trapframe、elfhdr、proghdr。
- boot_pgdir、KSTACKSIZE、USTACKTOP、USTACKSIZE、SSTATUS_SPP、SSTATUS_SPIE。
- KERNEL_EXECVE、KERNEL_EXECVE2、kernel_thread_entry、forkrets。
- setup_pgdir、mm_map、pgdir_alloc_page、copy_from_user、copy_to_user、put_pgdir、exit_mmap。
- do_fork、PROC_ZOMBIE、WT_CHILD、schedule、进程树与哈希表摘除接口。

### [GUARANTEE]

idle 创建 init，init 建立 user_main。user_main 能加载选定 ELF 并从 S 态进入 U 态。成功时拥有正确的 mm 引用与用户页表，失败时沿分配顺序逆向回收。父进程能等待、读取退出码并摘除僵尸子进程。

### [SPECIFICATION]

- 内核线程继承有效的启动页表；合成的内核栈指针满足 RV64 ABI。向 trampoline 的 s0/s1 填写函数与参数。
- ELF 解析校验头格式、程序头数量和长度、段地址、文件范围和入口。映射权限来自 ELF 标记。文件字节先放入清零页；纯 BSS 和合法栈区可以按需分配；栈底守卫页不映射。
- 用户态 exec 先把 ELF 和名称复制到内核，再切走和释放旧地址空间。更新 mm 引用、SATP、trapframe 的 sp、epc 与 SPP/SPIE，最后通过既有 forkrets 返回。
- 等待 pid=0 表示任意直接子进程，pid>0 表示指定直接子进程。等待尚未退出的子进程时进入 WT_CHILD，唤醒后复查。成功返回 0。写回失败时保留僵尸，调用者可以传入合法指针重试。
- 测试 hello、testbss、exit、badarg。用临时用户程序验证从 U 态 exec 替换映像时的 PID 与错误返回。

## 3. 模块三：复制用户进程

负责人 2510538 张铭瑞

### [PROMPT]

合并模块三中的 do_fork、copy_mm、dup_mmap、copy_range 和 copy_thread，保留内核线程、CLONE_VM 和普通用户 fork 的三条路径。校对进程关系、引用计数、返回现场和失败清理。

### [RELY]

alloc_proc、setup_kstack、get_pid、hash_proc、set_links、wakeup_proc；mm_create、setup_pgdir、lock_mm、dup_mmap、exit_mmap；get_pte、pte2page、page_insert、page2kva、alloc_page、free_page、TLB 刷新。

### [GUARANTEE]

创建正常用户子进程并返回约定值。父进程获得子 PID，子进程从推进后的用户 EPC 返回 0。按序回收失败途中分配的资源。保持队友的 VMA 遍历和父子进程关系。

### [SPECIFICATION]

- 分配 PCB、内核栈、mm 与首次 trapframe；关中断后建立 PID、哈希和亲缘关系，最后就绪。
- 内核线程 mm 为 NULL；CLONE_VM 共用 mm 并增加引用；普通 fork 保持独立 VMA 和独立页表。
- copy_range 遍历实际有效映射。深拷贝时复制内容与权限。COW 路径在子映射成功后降低原父页权限，原来已标记的 COW 页继续共享。
- 退出时先撤销叶映射；页表项全部失效后再释放下一级。用 forktest 验证批量创建、等待及内存基线。

## 4. 模块四：退出、让出与终止

负责人 2510789 徐康怀

### [PROMPT]

实现 do_exit、do_yield、do_kill，配合现有 do_wait、唤醒和调度逻辑闭合用户进程生命周期。将实验三时钟处理接入 Lab 5 的抢占调度。

### [RELY]

current、idleproc、initproc、PF_EXITING、WT_CHILD、WT_INTERRUPTED、PROC_SLEEPING、PROC_ZOMBIE；boot_pgdir、mm_count_dec、exit_mmap、put_pgdir、mm_destroy；中断保存、wakeup_proc、schedule、父子兄弟链。

### [GUARANTEE]

正常退出和被请求终止的进程都能回收。调度时可主动让出与到时抢占。孤儿交给 init。进程退出前后用户内存和 PCB 分别由正确的责任方清理。

### [SPECIFICATION]

- do_exit 保护 idle 和 init；切换到启动页表再释放退出进程的 mm，只有最后一个引用执行销毁。
- 在关中断的区间内保存退出码、标记 ZOMBIE、唤醒等待的父进程、移交孤儿。转入调度后不回到退出函数。保留内核栈和 PCB 给 wait。
- do_yield 设置 need_resched 后返回 0。do_kill 对无效目标或保护目标返回错误，设置 PF_EXITING 后按 WT_INTERRUPTED 决定是否提前唤醒。目标在 trap 返回或从 wait 醒来后检查该标志。
- 定时器以固定 tick 周期请求抢占。清除继承的计数关机逻辑，init 在回收完成后检查进程与内存基线再关机。
- 用 exit、yield、spin、forktest 验证。将唤醒和等待作为成对规格检查。

## 5. Challenge 1：写时复制

负责人 2510538 张铭瑞

### [PROMPT]

在模块三的页复制路径中实现单 hart COW。在用户写缺页和内核向用户缓冲区回填时保持相同的写入权限要求。给出状态表和可重复运行的回归测试。

### [RELY]

页表的 R/W/U/V 权限位、Sv39 软件保留位、VM_WRITE、page_ref、alloc_page、page_insert、do_pgfault、copy_to_user、TLB 刷新。

### [GUARANTEE]

父子能共享原可写物理页，写入后彼此不可见。只读映射保持只读。每个页帧的引用及页表引用在正常退出后正确回收，并提交 user/cowtest.c。

### [SPECIFICATION]

- fork 对原可写页清 W 并置 COW，一般只读页不置 COW。多方共享写缺页时分配新页、复制、安装可写的新映射并减少旧页引用。
- 只有 VMA 原本授权写入且 PTE 标记 COW 时，独占映射才能清 COW、恢复 W。页表权限更新后刷新 TLB。
- 未分配的合法页按需清零，守卫页与非法范围返回错误。内核写回也通过同样的映射权限检查。
- 用父子值对照、惰性零页、退出码和空闲页基线验证。结合 Dirty COW 的历史教训说明写授权和映射状态的一致性要求。

## 6. Challenge 2：内嵌用户 ELF

负责人 2514022 邓翔予

### [PROMPT]

追踪用户程序从构建、嵌入、进入物理内存到真正开始执行的时间顺序。对照 Linux 的 VFS、文件映射和动态装载过程，解释课程设计原因。

### [RELY]

Makefile 的 USER_BINS 和 --format=binary、tools/user.ld、QEMU loader、KERNEL_EXECVE 宏、load_icode。

### [GUARANTEE]

报告准确区分 ELF 的构建、QEMU 装入内存与建立用户地址空间三个时点，并给出代码索引。

### [SPECIFICATION]

定位内嵌 ELF 的 start/size 符号。说明 QEMU 加载镜像时字节已驻留，第一次进入 U 态前还要解析 ELF 并建立进程页表。解释教学版无文件系统和动态链接器，纯 BSS 与栈仍可按需分配。

## 7. 分支任务：双 GDB

### [PROMPT]

同时调试 guest uCore 和带符号的 QEMU 4.1.1。追踪 hello 打印首字符时的 putc，留下可相互印证的宿主与 guest 证据。

### [RELY]

gdb-multiarch、bin/kernel、obj/__user_hello.out、objdump、QEMU 的 trans_ecall、trans_sret、riscv_cpu_do_interrupt、helper_sret。

### [GUARANTEE]

记录用户 ecall 的 PC 与参数、客体 trap 的 scause/sepc、宿主异常与 SRET helper、客体恢复执行的 PC。报告说明 TCG 翻译与执行的对应关系。

### [SPECIFICATION]

连接前载入 ELF 并指定 riscv:rv64。在 guest 入口、用户 ecall、返回 SRET 与预期下一条用户指令设置必要的临时断点。宿主断点按异常号和返回 PC 限定。将所有地址从本次 objdump 获取，并保留成功输出。
