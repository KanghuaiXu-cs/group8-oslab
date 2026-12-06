.text
.globl kernel_thread_entry

# ---------------------------------------------------------------------------
# kernel_thread_entry —— 内核线程的首次运行入口
# ---------------------------------------------------------------------------
# 作用：
#   内核线程不是由 trap 返回进入的，而是由调度器 switch_to 切换上下文后，
#   从这里开始执行。它是 kernel_thread() 创建的所有内核线程（如 init_main、
#   user_main）第一次被调度时真正跳进来的统一入口。
#
# 运行现场约定（与 proc.c 的 kernel_thread() 配合）：
#   kernel_thread() 在构造 trapframe 时，把 fn 地址写进 s0、fn 的参数写进 s1，
#   并让 epc 指向本符号。因此内核线程被调度恢复现场时，CPU 会从这条
#   "move a0, s1" 开始，即：
#     s1 = fn 的参数  ->  move a0, s1 把参数放进 a0（C 调用约定的第 1 个参数）
#     s0 = fn 的地址  ->  jalr s0 跳转并链接到 fn，正式开始执行线程主体
#   fn 返回后，控制流回到下一条 "jal do_exit"，让线程以正常退出方式结束，
#   走 do_exit 完成资源回收（do_exit 由功能模块四实现）。
#
# 为什么不在 kernel_thread() 里直接调 fn？
#   因为 fn 是"另一个执行流"，必须借调度器的上下文切换来启动，而不能在当前
#   执行流里普通调用。这里相当于给新线程搭了一个"启动蹦床"：先补齐参数、
#   再跳入线程函数、返回后自动转入退出流程。
# ---------------------------------------------------------------------------
kernel_thread_entry:        # void kernel_thread(void)
	move a0, s1             # a0 = s1（fn 的参数），满足 C 调用约定
	jalr s0                 # 跳转到 s0（fn 的地址）执行线程主体

	jal do_exit             # fn 返回后调用 do_exit 正常退出

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 4 (1 lines)
// |# ---------------------------------------------------------------------------|
// source line 5 (1 lines)
// |# kernel_thread_entry —— 内核线程的首次运行入口|
// source line 6 (1 lines)
// |# ---------------------------------------------------------------------------|
// source line 7 (1 lines)
// |# 作用：|
// source line 8 (1 lines)
// |#   内核线程不是由 trap 返回进入的，而是由调度器 switch_to 切换上下文后，|
// source line 9 (1 lines)
// |#   从这里开始执行。它是 kernel_thread() 创建的所有内核线程（如 init_main、|
// source line 10 (1 lines)
// |#   user_main）第一次被调度时真正跳进来的统一入口。|
// source line 11 (1 lines)
// |#|
// source line 12 (1 lines)
// |# 运行现场约定（与 proc.c 的 kernel_thread() 配合）：|
// source line 13 (1 lines)
// |#   kernel_thread() 在构造 trapframe 时，把 fn 地址写进 s0、fn 的参数写进 s1，|
// source line 14 (1 lines)
// |#   并让 epc 指向本符号。因此内核线程被调度恢复现场时，CPU 会从这条|
// source line 15 (1 lines)
// |#   "move a0, s1" 开始，即：|
// source line 16 (1 lines)
// |#     s1 = fn 的参数  ->  move a0, s1 把参数放进 a0（C 调用约定的第 1 个参数）|
// source line 17 (1 lines)
// |#     s0 = fn 的地址  ->  jalr s0 跳转并链接到 fn，正式开始执行线程主体|
// source line 18 (1 lines)
// |#   fn 返回后，控制流回到下一条 "jal do_exit"，让线程以正常退出方式结束，|
// source line 19 (1 lines)
// |#   走 do_exit 完成资源回收（do_exit 由功能模块四实现）。|
// source line 20 (1 lines)
// |#|
// source line 21 (1 lines)
// |# 为什么不在 kernel_thread() 里直接调 fn？|
// source line 22 (1 lines)
// |#   因为 fn 是"另一个执行流"，必须借调度器的上下文切换来启动，而不能在当前|
// source line 23 (1 lines)
// |#   执行流里普通调用。这里相当于给新线程搭了一个"启动蹦床"：先补齐参数、|
// source line 24 (1 lines)
// |#   再跳入线程函数、返回后自动转入退出流程。|
// source line 25 (1 lines)
// |# ---------------------------------------------------------------------------|
// source line 26 (1 lines)
// |# void kernel_thread(void)|
// source line 27 (1 lines)
// |# a0 = s1（fn 的参数），满足 C 调用约定|
// source line 28 (1 lines)
// |# 跳转到 s0（fn 的地址）执行线程主体|
// source line 30 (1 lines)
// |# fn 返回后调用 do_exit 正常退出|
// source line 33 (1 lines)
// |# ===========================================================================|
// source line 34 (1 lines)
// |# Challenge 2 —— 用户程序是何时被"预先加载"进内存的？|
// source line 35 (1 lines)
// |# ===========================================================================|
// source line 36 (1 lines)
// |# 结论：用户程序在【编译链接期】就被内嵌进内核镜像，随内核一起被加载进物理|
// source line 37 (1 lines)
// |#       内存；真正"执行"它，则要等到 user_main 经 kernel_execve -> do_execve|
// source line 38 (1 lines)
// |#       -> load_icode 把这段 ELF 从内核镜像地址搬迁到新进程的用户地址空间之后。|
// source line 39 (1 lines)
// |#|
// source line 40 (1 lines)
// |# 一、何时被预加载（编译链接期，而非运行期从磁盘读）|
// source line 41 (1 lines)
// |#   1. Makefile 把每个 user/*.c 编译链接成 obj/__user_<name>.out（一个独立的|
// source line 42 (1 lines)
// |#      ELF 可执行文件），例如 user/hello.c -> obj/__user_hello.out。|
// source line 43 (1 lines)
// |#   2. 在链接内核镜像那一步（Makefile 第 172 行左右）：|
// source line 44 (1 lines)
// |#          $(LD) ... $(KOBJS) --format=binary $(USER_BINS) --format=default ...|
// source line 45 (1 lines)
// |#      这里用 --format=binary 把上面的 .out 文件当作【裸二进制段】直接拼进|
// source line 46 (1 lines)
// |#      内核 ELF，链接器据此生成一对符号：|
// source line 47 (1 lines)
// |#          _binary_obj___user_<name>_out_start  （该用户程序在内核镜像中的起始地址）|
// source line 48 (1 lines)
// |#          _binary_obj___user_<name>_out_size   （它的字节长度）|
// source line 49 (1 lines)
// |#   3. 于是，只要内核镜像被 QEMU 加载到内存（0x80200000），这些用户程序的机器码|
// source line 50 (1 lines)
// |#      就已经作为内核镜像的一部分躺在内存里了，根本不存在"运行时从磁盘读文件"。|
// source line 51 (1 lines)
// |#|
// source line 52 (1 lines)
// |# 二、真正"执行"用户程序的时机（内核启动后才发生）|
// source line 53 (1 lines)
// |#   proc_init -> init_main -> user_main（内核线程）|
// source line 54 (1 lines)
// |#     -> kernel_execve（引用 _binary_obj___user_*_start/_size 符号）|
// source line 55 (1 lines)
// |#     -> do_execve（回收旧地址空间）|
// source line 56 (1 lines)
// |#     -> load_icode（解析 ELF、建 VMA、逐页搬迁代码/数据、建用户栈、设 trapframe）|
// source line 57 (1 lines)
// |#   load_icode 只是把这段"本来就已在内核镜像里"的字节搬进新进程的用户地址空间|
// source line 58 (1 lines)
// |#   并建立映射，最后 sret 切到用户态执行。整个过程没有任何文件系统 I/O。|
// source line 59 (1 lines)
// |#|
// source line 60 (1 lines)
// |# 三、与常用操作系统（以 Linux 为例）的加载差异|
// source line 61 (1 lines)
// |#   uCore Lab5：|
// source line 62 (1 lines)
// |#     - 程序二进制在编译期就内嵌进内核镜像，随内核一起预加载；|
// source line 63 (1 lines)
// |#     - exec 时由 load_icode 一次性把内嵌字节搬迁、建映射，全量装载；|
// source line 64 (1 lines)
// |#     - 不依赖文件系统。|
// source line 65 (1 lines)
// |#   Linux：|
// source line 66 (1 lines)
// |#     - execve 系统调用触发 load_elf_binary，从磁盘按需读取 ELF 文件；|
// source line 67 (1 lines)
// |#     - 采用按需调页（demand paging），代码/数据页在真正被访问时才从磁盘加载；|
// source line 68 (1 lines)
// |#     - 依赖 VFS（虚拟文件系统）与页缓存。|
// source line 69 (1 lines)
// |#|
// source line 70 (1 lines)
// |# 四、产生差异的根本原因|
// source line 71 (1 lines)
// |#   1. lab5 尚未实现文件系统（SFS 要到 lab8 才引入），没有"从磁盘读文件"的能力，|
// source line 72 (1 lines)
// |#      因此只能走"编译期内嵌 + 内存搬迁"这条无文件系统的路径。|
// source line 73 (1 lines)
// |#   2. 教学重点：lab5 的核心目标是"从内核线程过渡到第一个用户进程"，希望把注意力|
// source line 74 (1 lines)
// |#      集中在进程创建、地址空间建立、trapframe 设置与 sret 切回用户态这条主线上，|
// source line 75 (1 lines)
// |#      而不是被文件系统和磁盘 I/O 的复杂度分散。|
// source line 76 (1 lines)
// |#   3. 验证便利：内嵌方式让 make qemu / make grade 无需准备磁盘镜像、无需挂载文件|
// source line 77 (1 lines)
// |#      系统即可直接看到用户程序运行，简化了实验的验证流程。|
// source line 78 (1 lines)
// |# ===========================================================================|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 4 (1 lines)
// |# ---------------------------------------------------------------------------|
// source line 5 (1 lines)
// |# kernel_thread_entry —— 内核线程的首次运行入口|
// source line 6 (1 lines)
// |# ---------------------------------------------------------------------------|
// source line 7 (1 lines)
// |# 作用：|
// source line 8 (1 lines)
// |#   内核线程不是由 trap 返回进入的，而是由调度器 switch_to 切换上下文后，|
// source line 9 (1 lines)
// |#   从这里开始执行。它是 kernel_thread() 创建的所有内核线程（如 init_main、|
// source line 10 (1 lines)
// |#   user_main）第一次被调度时真正跳进来的统一入口。|
// source line 11 (1 lines)
// |#|
// source line 12 (1 lines)
// |# 运行现场约定（与 proc.c 的 kernel_thread() 配合）：|
// source line 13 (1 lines)
// |#   kernel_thread() 在构造 trapframe 时，把 fn 地址写进 s0、fn 的参数写进 s1，|
// source line 14 (1 lines)
// |#   并让 epc 指向本符号。因此内核线程被调度恢复现场时，CPU 会从这条|
// source line 15 (1 lines)
// |#   "move a0, s1" 开始，即：|
// source line 16 (1 lines)
// |#     s1 = fn 的参数  ->  move a0, s1 把参数放进 a0（C 调用约定的第 1 个参数）|
// source line 17 (1 lines)
// |#     s0 = fn 的地址  ->  jalr s0 跳转并链接到 fn，正式开始执行线程主体|
// source line 18 (1 lines)
// |#   fn 返回后，控制流回到下一条 "jal do_exit"，让线程以正常退出方式结束，|
// source line 19 (1 lines)
// |#   走 do_exit 完成资源回收（do_exit 由功能模块四实现）。|
// source line 20 (1 lines)
// |#|
// source line 21 (1 lines)
// |# 为什么不在 kernel_thread() 里直接调 fn？|
// source line 22 (1 lines)
// |#   因为 fn 是"另一个执行流"，必须借调度器的上下文切换来启动，而不能在当前|
// source line 23 (1 lines)
// |#   执行流里普通调用。这里相当于给新线程搭了一个"启动蹦床"：先补齐参数、|
// source line 24 (1 lines)
// |#   再跳入线程函数、返回后自动转入退出流程。|
// source line 25 (1 lines)
// |# ---------------------------------------------------------------------------|
// source line 26 (1 lines)
// |# void kernel_thread(void)|
// source line 27 (1 lines)
// |# a0 = s1（fn 的参数），满足 C 调用约定|
// source line 28 (1 lines)
// |# 跳转到 s0（fn 的地址）执行线程主体|
// source line 30 (1 lines)
// |# fn 返回后调用 do_exit 正常退出|
// END ARCHIVE COMMENTS lab5(2).zip
