# 实验报告

## 实验基本信息

| 项目 | 内容 |
| --- | --- |
| 实验名称 | Lab 5：用户进程管理 |
| 小组成员 | 2510789 徐康怀、2514022 邓翔予、2510538 张铭瑞 |
| 完成日期 | 2026-12-05 |

### 小组分工

| 成员 | 负责的练习和模块 | 对应报告内容 |
| --- | --- | --- |
| 2510789 徐康怀 | 模块一、模块四 | 系统调用、退出与调度，以及合并验证和双 GDB 记录 |
| 2514022 邓翔予 | 模块二、Challenge 2 | 首个用户进程、ELF 装载、内嵌程序来源 |
| 2510538 张铭瑞 | 模块三、Challenge 1 | 进程复制、写时复制和状态转换 |

本报告按代码分工组织，由徐康怀汇总。模块二和 Challenge 2 以队友的进程代码、提示词和附带说明为基础。模块三和 Challenge 1 以张铭瑞的补丁和报告为基础。验证章节采用合并后的实测结果。接口补齐和跨模块修正记入对应模块；代码保留了课程的 lab 标记与分工学号。

## 一、实验目的

1. 走通用户程序经 RV64 异常入口调用内核服务，再从异常返回到用户态的路径。
2. 从内核线程启动第一个用户程序，验证 ELF 装载、用户页表、用户栈和特权级切换。
3. 实现用户进程的创建、复制、让出、终止、等待与回收，观察父子关系和页帧引用计数。
4. 用写时复制验证父子进程的内存隔离，用双 GDB 对照 guest 指令和 QEMU 的实现。

## 二、实验环境

| 项目 | 实际验证环境 |
| --- | --- |
| 宿主 | Windows 上的 WSL Ubuntu 26.04.1 LTS |
| 交叉编译 | riscv64-unknown-elf-gcc 14.2.0，RV64GC，LP64 |
| 模拟器与固件 | qemu-system-riscv64 4.1.1，virt 机器，OpenSBI 0.4 |
| 调试器 | gdb-multiarch 17.1；宿主侧调试使用同版本 QEMU 的带符号构建 |
| 构建与判分 | GNU Make、Python 3、课程注入与判分脚本 |

| 成员 | AI 编程工具 | 底层模型 | 备注 |
| --- | --- | --- | --- |
| 徐康怀 | Codex 桌面端 | GPT-6 | 模块一、模块四、合并修正、测试与调试 |
| 邓翔予 | 随附材料未记录 | 随附材料未记录 | 提供模块二提示词和 Challenge 2 说明 |
| 张铭瑞 | 随附材料未记录 | 随附材料未记录 | 提供模块三、COW 实现与说明 |

## 三、实验整体逻辑分析

### 3.1 本章节的逻辑主线

内核先在 S 态建立页表、异常向量、时钟和调度器。idle 创建 init，init 创建负责装载用户 ELF 的过渡线程。过渡线程把入口地址、栈顶和用户态返回状态写入 trapframe，由通用返回汇编第一次进入 U 态。之后，用户程序通过 ecall 请求 fork、wait、exit 等服务。内核从用户陷入时保存调用现场，在内核栈上处理请求，并从原现场或 exec 刚建立的现场恢复执行。

### 3.2 功能的逐步实现

1. 模块一先确定用户库和内核的寄存器 ABI、U/S 双向陷入约定和错误返回方式。
2. 模块二通过旧实验的内核线程与调度器，把内嵌的 ELF 变成第一个能执行 ecall 的进程。
3. 模块三复用线程创建通路构造用户子进程，并把首次返回值与地址空间权限复制正确。Challenge 1 把可写页的实际复制延迟到写缺页。
4. 模块四用退出码、僵尸态、父进程等待和孤儿托管完成资源回收。时钟抢占和主动 yield 共用调度器。

## 四、实验内容与实现

完整版提示词见 [prompt.md](./prompt.md)。下列各节列出了最终规格的关键约束和合并中实际观察到的问题。

### 4.1 功能模块一：用户态系统调用

**负责人**　2510789 徐康怀

**实现接口**　trap.c 的 exception_handler、syscall.c 的 syscall 及九个 sys_* 包装、user/libs 的 RV64 ABI 包装。页表查询只打印当前进程的用户页映射与权限。

U 态 ecall 的异常号为 8。入口把 sepc 加 4，syscall 从保存的 a0 取编号、从 a1–a5 取参数，并把符号扩展后的返回值写回 a0。非法编号返回 -E_INVAL。fork 以推进过的 trapframe 建立子进程。wait 把用户指针留给进程层校验和回填，exec 先复制用户提供的 ELF 字节。有效的读写缺页可进入 VMM；无效用户访问结束当前进程。定时器的抢占请求在返回用户态前处理。

**最终提示词摘要**

```text
[PROMPT]
完成 trap.c、syscall.c 与用户库 ABI，接上已有进程和 COW 接口。
[RELY]
使用 trapframe、current、SYS_*、do_*、do_pgfault、user_mem_check 与用户复制函数。
[GUARANTEE]
实现异常入口、九个包装和统一分发，覆盖合法调用、非法编号和安全的指针传递。
[SPECIFICATION]
a0 为编号及返回值，a1–a5 为参数。U 态 ecall 只推进一次 EPC。
写回前检查 VMA 和叶 PTE。写时复制与返回用户态的上下文必须保持一致。
```

**实现迭代**　原用户库可变参数函数固定读取五项，即使调用者没有传满，且汇编把 64 位 a0 写到 32 位 C 对象。改用固定参数和绑寄存器约束，所有未用参数由包装传 0。首次链接还暴露了 print_pgdir 只有声明，补上用户页表范围输出。最后用课程注入测试验证了合法编号、编号 0 的错误结果和 EPC 推进，并用 GDB 观察了一次真实 putc。

### 4.2 功能模块二：创建与加载首个用户进程

**负责人**　2514022 邓翔予

**实现接口**　alloc_proc、proc_init、kernel_thread、init_main、user_main、kernel_execve、do_execve、load_icode、do_wait。

idle 使用启动页表，init 和 user_main 通过通用 fork 通路建立内核栈和首次现场。在 user_main 中选中内嵌程序后，load_icode 校验 ELF64/RISC-V 头、程序头、段范围和入口，建立 PT_LOAD 与栈 VMA。含文件数据的页面先清零再填充，纯 BSS 页在首次访问时清零，栈底保留守卫页。成功后增加 mm 引用、切换 satp，并设置 sp、sepc 和 sstatus。kernel_execve 通过 forkrets 跳入通用 trap 返回路径。用户态 exec 先暂存用户 ELF 字节，再释放原地址空间。正常结束后，init 等待用户进程回收并核对内存基线。

**最终提示词摘要**

```text
[PROMPT]
保留 init 与 user_main 的启动链，补齐内核线程到第一条用户指令所需的步骤。
[RELY]
使用 boot_pgdir、KSTACKSIZE、USTACKTOP、mm_map、pgdir_alloc_page、forkrets 和 ELF 结构。
[GUARANTEE]
成功时 user_main 经 sret 进入程序入口；错误路径回收局部分配；等待与退出匹配。
[SPECIFICATION]
先验证 ELF 偏移、长度和入口，再建立映射。BSS 保证为零，栈有守卫页。
pte、satp、mm 引用和 trapframe 一起提交；wait 成功返回 0，输出退出码前验证目的区间。
```

**实现迭代**　队友版本的内核线程初始 pgdir 为 0，且 kernel_execve 只有声明。合并时复用启动页表和 forkrets。仅复制 p_filesz 的页面会遗漏纯 BSS 的区域，所以保留 p_memsz 的 VMA 并按需分配清零页。用户缓冲区不能在释放旧 mm 后继续读，exec 因此先复制；一项单独的临时 smoke 用例验证非法名称和映像指针返回 -E_INVAL，以及换映像后 PID 仍为 2。

### 4.3 功能模块三：复制用户进程

**负责人**　2510538 张铭瑞

**实现接口**　do_fork、copy_mm、dup_mmap、copy_range，及为首次切换准备现场的 copy_thread。

do_fork 分配 PCB 和内核栈、复制或共享 mm、建立首次现场。在关中断的区间内分配 PID、接入哈希表和进程树，然后唤醒子进程。父进程收到子 PID，子进程收到 0。内核线程没有用户 mm，CLONE_VM 共用同一个 mm 并增加其引用；普通 fork 建立独立页表与 VMA，通过叶 PTE 共享物理页。进程释放路径先撤销叶映射，再回收空的下级页表。

**最终提示词摘要**

```text
[PROMPT]
复用模块三代码，合并 PCB、子 trapframe、VMA 和物理页复制路径。
[RELY]
使用 alloc_proc、setup_kstack、copy_thread、set_links、get_pte、page_insert 和引用计数。
[GUARANTEE]
父子返回值、PID、VMA 权限、失败清理和内核线程启动均符合原接口。
[SPECIFICATION]
共享 mm 与独立 mm 分开处理，COW 只标记原来可写的用户页。
完全清空的页表才回收，当前仍有其他映射的上级表继续保留。
```

**实现迭代**　合并包的 copy_thread 给内核栈减了 4 字节，使栈破坏 RV64 所需的对齐。改用已经对齐的 trapframe 起点。已有页表回收会按部分范围猜测下级目录是否为空，改为核对实际有效条目。forktest 的所有子进程退出后，起初还触发了内存基线断言。SLOB 原实现把整个空闲小对象页留在缓存中，并且 kallocated 固定返回 0。合并版维护有效分配单元，完整空页返回 PMM。forktest 随后通过了实际进程数与内存基线检查。

### 4.4 功能模块四：退出、让出与终止

**负责人**　2510789 徐康怀

**实现接口**　do_exit、do_yield、do_kill；与模块二的 do_wait 和调度器配合。

do_exit 先切回启动页表，最后一个 mm 引用释放时销毁用户映射和页表。随后在临界区中保存退出码、进入 ZOMBIE、唤醒等待者，并把子进程移交 init。PCB 和内核栈由 wait 回收，因为退出函数此时还在使用该内核栈。do_yield 只设置 need_resched。do_kill 保护系统的 idle/init，给目标设置 PF_EXITING，并唤醒可中断的等待。目标在用户 trap 返回边界或等待唤醒后响应退出请求。时钟每五个 tick 请求一次重新调度，因此持续执行用户指令的进程也会返回调度器。

**最终提示词摘要**

```text
[PROMPT]
实现 do_exit、do_yield、do_kill，让用户程序退出或被结束后可由父进程回收。
[RELY]
使用 boot_pgdir、mm 引用、WT_CHILD、WT_INTERRUPTED、PF_EXITING、wakeup_proc 与 schedule。
[GUARANTEE]
支持正常退出、可中断等待和孤儿托管，保留课程返回码。
[SPECIFICATION]
释放 mm 之前切走旧 satp。EXITING 在安全调度边界生效。
父子关系变更和状态发布处于同一临界区。只有 wait 释放子 PCB 和内核栈。
```

**实现迭代**　Lab 3 定时中断会数到固定次数后关机，继承该行为可能提前结束测试，而且 spin 中的子进程不会主动交还 CPU。现在由时钟请求抢占，由 init 在正常清理完成后关闭 QEMU。wait 回填原来直接解引用用户指针，合并版先按 VMA 和 PTE 校验页面，并在 COW 页上先建立可写私有映射。

### 4.5 Challenge 1：Copy on Write

**负责人**　2510538 张铭瑞

| 原状态 | 事件与条件 | 后继状态 |
| --- | --- | --- |
| 独占可写 | fork | 父子叶 PTE 同指旧页，清 W，置软件位 PTE_COW，映射引用加一 |
| 共享 COW | 合法读 | 继续共享 |
| 共享 COW | 已标记且 VMA 允许写，引用数大于 1 | 写入者映射新页并获得写权限，旧页引用减一 |
| 独占 COW | 已标记且 VMA 允许写，引用数为 1 | 原 PTE 清 COW、恢复 W，并刷新对应 TLB |
| 真正只读 | 发生写访问 | 权限检查失败，保持只读 |
| 合法区域尚未映射 | 首次读写 | 新建清零页，按 VMA 授予权限 |
| 任意已映射状态 | 进程退出或解除映射 | 叶映射引用减一，引用归零则归还帧 |

软件位区分两种只读状态。页帧独占只能说明共享已经结束，是否允许写由原有授权决定。内核回填同样遵守这条约束。Dirty COW 的历史问题说明了一个原则：只读来源的授权和映射状态必须一起判断，涉及并发的实现还要确保验证与提交之间的状态保持一致。本实验是单 hart 的教学内核，使用正常访问、权限隔离和引用计数回收来验证设计。

[cowtest.c](./user/cowtest.c) 先写父页，再 fork。子进程把自己的值从 17 改为 29，并写入此前未映射的第二页。父进程等待后仍看见原值 17 和新页初值 0，随后验证独占映射可写。退出码 23 由 wait 回填，最后 init 的空闲页基线回到初始值。

### 4.6 Challenge 2：用户程序何时预加载

**负责人**　2514022 邓翔予

Makefile 先把各个用户程序和用户库链接成独立 ELF，内核链接阶段用 --format=binary 将这些 ELF 字节嵌入内核。QEMU 把 uCore 镜像载入 0x80200000 时，内嵌字节已随镜像进入物理内存。用户进程在运行阶段通过 _binary_obj___user_*_out_start 和 _size 取得对应 ELF，再用 load_icode 建立自己的用户页表。嵌入、进入物理内存和成为进程可执行映射是三个时点。

常用 Linux 的 execve 查找可执行文件，经 VFS 读取 ELF 元数据并建立文件映射，页面可在访问时通过页缓存调入，动态链接程序还会由解释器装载共享库。Lab 5 还没有可用的文件系统和动态链接器，因此镜像自带 ELF 字节。uCore 仍会对纯 BSS、用户栈等区域按需分配匿名页。

### 4.7 分支任务：双 GDB 观察 ecall 与 sret

客体 GDB 先加载 bin/kernel，再 add-symbol-file obj/__user_hello.out。用反汇编找到 sys_putc 的 ecall 地址，设置硬件断点。宿主 GDB 调试带符号的 QEMU 4.1.1，在 riscv_cpu_do_interrupt 的用户 ecall 路径和 helper_sret 的目标返回 PC 上设置条件断点。宿主断点打印状态后继续运行，便于客体 GDB 完成同一次调用的观察。

| 观察点 | 实测值 |
| --- | --- |
| 用户 ecall | PC 0x8000a8，a0=30（putc），a1=72（字符 H） |
| trap 入口 | PC 0xffffffffc0200d40，scause=8，sepc=0x8000a8 |
| 内核 syscall | PC 0xffffffffc020576e |
| 执行 sret 前 | PC 0xffffffffc0200e06，a0=0，宿主 helper 看到 privilege=1 |
| 返回 U 态 | PC 0x8000ac，等于 ecall 地址加 4 |

QEMU 的 trans_ecall 在 TCG 翻译层发出异常处理所需操作，运行时陷入 riscv_cpu_do_interrupt，根据当前特权级和委托状态写入客体 CSR 并转入异常入口。trans_sret 生成调用 helper_sret 的 TCG 操作，helper 从 sepc 取出目标地址，按 SPP/SPIE 恢复特权级与中断状态。Lab 2 的地址翻译观测也发生在 TCG 执行环境；其中访存使用软件 TLB 并可能触发页表遍历，这次跟踪的是显式特权指令与异常控制流。见 [QEMU 4.1.1 特权指令翻译](https://github.com/qemu/qemu/blob/v4.1.1/target/riscv/insn_trans/trans_privileged.inc.c)、[异常分发](https://github.com/qemu/qemu/blob/v4.1.1/target/riscv/cpu_helper.c#L503)、[SRET helper](https://github.com/qemu/qemu/blob/v4.1.1/target/riscv/op_helper.c#L74)。

调试先遇到旧 QEMU 与 gdb-multiarch 自动选架构失败，看到 Truncated register 37 in remote 'g' packet。连接前显式加载 RV64 ELF 并 set architecture riscv:rv64 即可。另一处是普通单步 sret 时，模拟器可能继续运行直到本次测试关机。用预期用户 PC 的临时硬件断点捕获返回，比依赖单步停止更稳定。原始调试命令要根据本次编译的 objdump 结果更新，不应复用表里的固定地址。

## 五、测试与验证

| 验证项 | 实际结果 |
| --- | --- |
| make -j8，make qemu | hello pass.，用户进程退出，init check memory pass. |
| make grade | 13 个用例行为检查与内核输出检查全部通过，130/130 |
| make build-cowtest，make qemu | 共享页拆分、独占页恢复写权限、惰性零页隔离、wait 退出码检查通过 |
| 另建临时 exec smoke | 非法指针被拒绝，成功换映像后原 PID 继续执行 hello |
| 双 GDB | 同一调用观察到 U 态 ecall、S 态处理和回到 U 态的指令地址 |

课程脚本仍执行原用例、分值和行为检查。合并版让 GDB 连接前显式指定 RV64，并按实际继承的 Best-Fit 分配器检查启动标识。divzero 用例直接执行 RV64 的 DIVW，避免新版 GCC 利用 C 整数除零的未定义行为。原课程 testbss 的故意越界表达式会触发编译器警告，评分和实际启动均完成。下列图片从实际 WSL 串口和调试输出生成，保留相应命令和关键结果。

![默认用户程序启动验证](./images/qemu-hello.png)

![课程评分结果](./images/grade.png)

![COW 和 exec 验证](./images/cow-exec.png)

![双 GDB 跟踪 ecall 和 sret](./images/gdb-ecall.png)

## 六、实验总结与收获

| Lab 5 中的现象 | 对应的 OS 原理 | 关系与边界 |
| --- | --- | --- |
| ecall、trapframe、sscratch、sret | 特权级、同步异常、系统调用 ABI | 硬件改变特权级和关键 CSR，汇编保存通用寄存器并切栈 |
| 双地址空间与 COW | 虚拟内存、保护位、引用计数、按需复制 | VMA 决定访问权限，PTE 表示当前映射，权限改变需要同步 TLB |
| exec、PT_LOAD、BSS 和用户栈 | 程序装载、地址空间布局 | Lab 5 由内嵌 ELF 启动，装载文件数据并对匿名区域按需分配 |
| ZOMBIE、WT_CHILD、孤儿收养 | 进程生命周期、睡眠和唤醒 | exit 分阶段清理，以便父进程获取退出码并释放剩余对象 |
| need_resched、时钟与 yield | 抢占调度和主动让出 | 同一个轮转调度器根据就绪状态选择下一进程 |

在本实验中尚未展开的重点包括文件系统路径查找和页缓存、ELF 动态链接、多核调度与跨核 TLB 刷新、交换和页面置换、完整信号权限与用户身份体系。

AI 协作中应把跨模块约束写成可以检查的条件。比如 sret 的返回地址必须与 ecall 的长度一致，wait 写回必须经过 COW 权限处理，回收不仅要观察进程数量还要比较内存基线。先保留编译诊断、串口输出和断点证据，再修改对应提示词。把宿主调试器适配和内核本身的行为分开检验，可以避免把连接失败当成进程管理故障。

课程资料：[练习与分工依据](http://oslab.mobisys.top/lab2026/_book/lab5/lab5_2_1_exercises.html) · [首次进入用户态](http://oslab.mobisys.top/lab2026/_book/lab5/lab5_3_4_first_user.html) · [双 GDB 分支任务](http://oslab.mobisys.top/lab2026/_book/lab5/lab5_4_gdb_ecall.html) · [实验报告要求](http://oslab.mobisys.top/lab2026/_book/lab5/lab5_5_lab_requirement.html)
