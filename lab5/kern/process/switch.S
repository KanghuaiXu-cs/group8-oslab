#include <riscv.h>

    .text
    .globl switch_to
    .align(2)
//LAB4 function3 2510789
# ============================================================
# void switch_to(struct context *from, struct context *to)
#   a0 = from：当前（被换下）线程的 context 地址
#   a1 = to  ：下一个（要被换入）线程的 context 地址
#
# struct context 的字段顺序（见 kern/process/proc.h）：
#   ra, sp, s0, s1, s2, ..., s11   —— 共 14 个 uintptr_t，偏移 0 ~ 13*8
#
# 本函数只负责“把现场存进 from，把 to 的现场装回 CPU”，
# 不做任何“该选谁”的判断——那是 schedule() 的事。
# 所以它是调度器最底层的一块，和调度策略完全解耦。
#
# 和 trapentry.S 里 RESTORE_ALL 的一个重要区别：
#   这里所有存取都以 a0/a1（普通指针）为基址，sp 不是基址，
#   所以“sp 必须最后恢复”那条约束在这里不成立，顺序可以自由。
# ============================================================
switch_to:
    # ---------- 第一步：保存 from 的现场 ----------
    STORE ra,  0*REGBYTES(a0)     # 返回地址：switch_to 执行完该回到哪里
    STORE sp,  1*REGBYTES(a0)     # 栈指针：每个线程都有自己的内核栈
    STORE s0,  2*REGBYTES(a0)     # s0~s11 是“被调用者保存”寄存器，
    STORE s1,  3*REGBYTES(a0)     # C 编译器认为跨函数调用它们不变，
    STORE s2,  4*REGBYTES(a0)     # 所以这里必须由我们自己保存/恢复
    STORE s3,  5*REGBYTES(a0)
    STORE s4,  6*REGBYTES(a0)
    STORE s5,  7*REGBYTES(a0)
    STORE s6,  8*REGBYTES(a0)
    STORE s7,  9*REGBYTES(a0)
    STORE s8, 10*REGBYTES(a0)
    STORE s9, 11*REGBYTES(a0)
    STORE s10, 12*REGBYTES(a0)
    STORE s11, 13*REGBYTES(a0)

    # ---------- 第二步：恢复 to 的现场 ----------
    # 对“刚创建、还没运行过”的线程（如 initproc），
    # to->context.ra 在 copy_thread 里被设成 forkret，
    # to->context.sp 被设成该线程 trapframe 的地址；
    # 所以下面的 ret 一跳，就落到 forkret，开始它的第一次运行。
    LOAD ra,  0*REGBYTES(a1)
    LOAD sp,  1*REGBYTES(a1)
    LOAD s0,  2*REGBYTES(a1)
    LOAD s1,  3*REGBYTES(a1)
    LOAD s2,  4*REGBYTES(a1)
    LOAD s3,  5*REGBYTES(a1)
    LOAD s4,  6*REGBYTES(a1)
    LOAD s5,  7*REGBYTES(a1)
    LOAD s6,  8*REGBYTES(a1)
    LOAD s7,  9*REGBYTES(a1)
    LOAD s8, 10*REGBYTES(a1)
    LOAD s9, 11*REGBYTES(a1)
    LOAD s10, 12*REGBYTES(a1)
    LOAD s11, 13*REGBYTES(a1)

    # ---------- 第三步：真正的“切换” ----------
    # ret = jr ra：跳到刚恢复出来的返回地址。
    #   - 若是“运行过的线程”：回到它上次 switch_to 之后的位置（proc_run 里）
    #   - 若是“新线程”：ra = forkret，于是从 forkret 开始第一次运行
    ret

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 6 (1 lines)
// |//LAB4 function3 2510789|
// source line 7 (1 lines)
// |# ============================================================|
// source line 8 (1 lines)
// |# void switch_to(struct context *from, struct context *to)|
// source line 9 (1 lines)
// |#   a0 = from：当前（被换下）线程的 context 地址|
// source line 10 (1 lines)
// |#   a1 = to  ：下一个（要被换入）线程的 context 地址|
// source line 11 (1 lines)
// |#|
// source line 12 (1 lines)
// |# struct context 的字段顺序（见 kern/process/proc.h）：|
// source line 13 (1 lines)
// |#   ra, sp, s0, s1, s2, ..., s11   —— 共 14 个 uintptr_t，偏移 0 ~ 13*8|
// source line 14 (1 lines)
// |#|
// source line 15 (1 lines)
// |# 本函数只负责“把现场存进 from，把 to 的现场装回 CPU”，|
// source line 16 (1 lines)
// |# 不做任何“该选谁”的判断——那是 schedule() 的事。|
// source line 17 (1 lines)
// |# 所以它是调度器最底层的一块，和调度策略完全解耦。|
// source line 18 (1 lines)
// |#|
// source line 19 (1 lines)
// |# 和 trapentry.S 里 RESTORE_ALL 的一个重要区别：|
// source line 20 (1 lines)
// |#   这里所有存取都以 a0/a1（普通指针）为基址，sp 不是基址，|
// source line 21 (1 lines)
// |#   所以“sp 必须最后恢复”那条约束在这里不成立，顺序可以自由。|
// source line 22 (1 lines)
// |# ============================================================|
// source line 24 (1 lines)
// |    # ---------- 第一步：保存 from 的现场 ----------|
// source line 25 (1 lines)
// |# 返回地址：switch_to 执行完该回到哪里|
// source line 26 (1 lines)
// |# 栈指针：每个线程都有自己的内核栈|
// source line 27 (1 lines)
// |# s0~s11 是“被调用者保存”寄存器，|
// source line 28 (1 lines)
// |# C 编译器认为跨函数调用它们不变，|
// source line 29 (1 lines)
// |# 所以这里必须由我们自己保存/恢复|
// source line 40 (1 lines)
// |    # ---------- 第二步：恢复 to 的现场 ----------|
// source line 41 (1 lines)
// |    # 对“刚创建、还没运行过”的线程（如 initproc），|
// source line 42 (1 lines)
// |    # to->context.ra 在 copy_thread 里被设成 forkret，|
// source line 43 (1 lines)
// |    # to->context.sp 被设成该线程 trapframe 的地址；|
// source line 44 (1 lines)
// |    # 所以下面的 ret 一跳，就落到 forkret，开始它的第一次运行。|
// source line 60 (1 lines)
// |    # ---------- 第三步：真正的“切换” ----------|
// source line 61 (1 lines)
// |    # ret = jr ra：跳到刚恢复出来的返回地址。|
// source line 62 (1 lines)
// |    #   - 若是“运行过的线程”：回到它上次 switch_to 之后的位置（proc_run 里）|
// source line 63 (1 lines)
// |    #   - 若是“新线程”：ra = forkret，于是从 forkret 开始第一次运行|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 6 (1 lines)
// |//LAB4 function3 2510789|
// source line 7 (1 lines)
// |# ============================================================|
// source line 8 (1 lines)
// |# void switch_to(struct context *from, struct context *to)|
// source line 9 (1 lines)
// |#   a0 = from：当前（被换下）线程的 context 地址|
// source line 10 (1 lines)
// |#   a1 = to  ：下一个（要被换入）线程的 context 地址|
// source line 11 (1 lines)
// |#|
// source line 12 (1 lines)
// |# struct context 的字段顺序（见 kern/process/proc.h）：|
// source line 13 (1 lines)
// |#   ra, sp, s0, s1, s2, ..., s11   —— 共 14 个 uintptr_t，偏移 0 ~ 13*8|
// source line 14 (1 lines)
// |#|
// source line 15 (1 lines)
// |# 本函数只负责“把现场存进 from，把 to 的现场装回 CPU”，|
// source line 16 (1 lines)
// |# 不做任何“该选谁”的判断——那是 schedule() 的事。|
// source line 17 (1 lines)
// |# 所以它是调度器最底层的一块，和调度策略完全解耦。|
// source line 18 (1 lines)
// |#|
// source line 19 (1 lines)
// |# 和 trapentry.S 里 RESTORE_ALL 的一个重要区别：|
// source line 20 (1 lines)
// |#   这里所有存取都以 a0/a1（普通指针）为基址，sp 不是基址，|
// source line 21 (1 lines)
// |#   所以“sp 必须最后恢复”那条约束在这里不成立，顺序可以自由。|
// source line 22 (1 lines)
// |# ============================================================|
// source line 24 (1 lines)
// |    # ---------- 第一步：保存 from 的现场 ----------|
// source line 25 (1 lines)
// |# 返回地址：switch_to 执行完该回到哪里|
// source line 26 (1 lines)
// |# 栈指针：每个线程都有自己的内核栈|
// source line 27 (1 lines)
// |# s0~s11 是“被调用者保存”寄存器，|
// source line 28 (1 lines)
// |# C 编译器认为跨函数调用它们不变，|
// source line 29 (1 lines)
// |# 所以这里必须由我们自己保存/恢复|
// source line 40 (1 lines)
// |    # ---------- 第二步：恢复 to 的现场 ----------|
// source line 41 (1 lines)
// |    # 对“刚创建、还没运行过”的线程（如 initproc），|
// source line 42 (1 lines)
// |    # to->context.ra 在 copy_thread 里被设成 forkret，|
// source line 43 (1 lines)
// |    # to->context.sp 被设成该线程 trapframe 的地址；|
// source line 44 (1 lines)
// |    # 所以下面的 ret 一跳，就落到 forkret，开始它的第一次运行。|
// source line 60 (1 lines)
// |    # ---------- 第三步：真正的“切换” ----------|
// source line 61 (1 lines)
// |    # ret = jr ra：跳到刚恢复出来的返回地址。|
// source line 62 (1 lines)
// |    #   - 若是“运行过的线程”：回到它上次 switch_to 之后的位置（proc_run 里）|
// source line 63 (1 lines)
// |    #   - 若是“新线程”：ra = forkret，于是从 forkret 开始第一次运行|
// END ARCHIVE COMMENTS lab5(2).zip
