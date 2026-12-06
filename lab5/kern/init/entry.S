#include <mmu.h>
#include <memlayout.h>

    .section .text,"ax",%progbits
    .globl kern_entry
kern_entry:
    # a0: hartid
    # a1: dtb physical address
    # save hartid and dtb address
    la t0, boot_hartid
    sd a0, 0(t0)
    la t0, boot_dtb
    sd a1, 0(t0)

    # t0 := 三级页表的虚拟地址
    lui     t0, %hi(boot_page_table_sv39)
    # t1 := 0xffffffff40000000 即虚实映射偏移量
    li      t1, 0xffffffffc0000000 - 0x80000000
    # t0 减去虚实映射偏移量 0xffffffff40000000，变为三级页表的物理地址
    sub     t0, t0, t1
    # t0 >>= 12，变为三级页表的物理页号
    srli    t0, t0, 12

    # t1 := 8 << 60，设置 satp 的 MODE 字段为 Sv39
    li      t1, 8 << 60
    # 将刚才计算出的预设三级页表物理页号附加到 satp 中
    or      t0, t0, t1
    # 将算出的 t0(即新的MODE|页表基址物理页号) 覆盖到 satp 中
    csrw    satp, t0
    # 使用 sfence.vma 指令刷新 TLB
    sfence.vma
    # 从此，我们给内核搭建出了一个完美的虚拟内存空间！
    #nop # 可能映射的位置有些bug。。插入一个nop

    # 我们在虚拟内存空间中：随意将 sp 设置为虚拟地址！
    lui sp, %hi(bootstacktop)

    # 我们在虚拟内存空间中：随意跳转到虚拟地址！
    # 1. 使用临时寄存器 t1 计算栈顶的精确地址
    lui t1, %hi(bootstacktop)
    addi t1, t1, %lo(bootstacktop)
    # 2. 将精确地址一次性地、安全地传给 sp
    mv sp, t1
    # 现在栈指针已经完美设置，可以安全地调用任何C函数了
    # 然后跳转到 kern_init (不再返回)
    lui t0, %hi(kern_init)
    addi t0, t0, %lo(kern_init)
    jr t0

.section .data
    # .align 2^12
    .align PGSHIFT
    .global bootstack
bootstack:
    .space KSTACKSIZE
    .global bootstacktop
bootstacktop:

    # a page table for Sv39
    .align PGSHIFT
    .global boot_page_table_sv39
# 分配 4KiB 内存给预设的三级页表
boot_page_table_sv39:
    # 0xffffffff_c0000000 map to 0x80000000 (1G)
    # 项 0、1 留空
    .zero 8 * 2
    # 项 2：0x80000000 -> 0x80000000（1G 恒等映射）
    # satp 写入的瞬间 PC 还在物理地址段 0x8020xxxx，
    # 若这一段未映射，取指立刻缺页，跳到 stvec(=0) 再缺页，形成无输出的死循环。
    .quad (0x80000 << 10) | 0xcf # VRWXAD
    # 项 3..510 留空
    .zero 8 * 508
    # 项 511：0xffffffff_c0000000 -> 0x80000000
    # PPN=0x80000，标志位 VRWXAD 均为 1
    .quad (0x80000 << 10) | 0xcf # VRWXAD

    .global boot_hartid
boot_hartid:
    .quad 0
    .global boot_dtb
boot_dtb:
    .quad 0

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 7 (1 lines)
// |    # a0: hartid|
// source line 8 (1 lines)
// |    # a1: dtb physical address|
// source line 9 (1 lines)
// |    # save hartid and dtb address|
// source line 15 (1 lines)
// |    # t0 := 三级页表的虚拟地址|
// source line 17 (1 lines)
// |    # t1 := 0xffffffff40000000 即虚实映射偏移量|
// source line 19 (1 lines)
// |    # t0 减去虚实映射偏移量 0xffffffff40000000，变为三级页表的物理地址|
// source line 21 (1 lines)
// |    # t0 >>= 12，变为三级页表的物理页号|
// source line 24 (1 lines)
// |    # t1 := 8 << 60，设置 satp 的 MODE 字段为 Sv39|
// source line 26 (1 lines)
// |    # 将刚才计算出的预设三级页表物理页号附加到 satp 中|
// source line 28 (1 lines)
// |    # 将算出的 t0(即新的MODE|页表基址物理页号) 覆盖到 satp 中|
// source line 30 (1 lines)
// |    # 使用 sfence.vma 指令刷新 TLB|
// source line 32 (1 lines)
// |    # 从此，我们给内核搭建出了一个完美的虚拟内存空间！|
// source line 33 (1 lines)
// |    #nop # 可能映射的位置有些bug。。插入一个nop|
// source line 35 (1 lines)
// |    # 我们在虚拟内存空间中：随意将 sp 设置为虚拟地址！|
// source line 38 (1 lines)
// |    # 我们在虚拟内存空间中：随意跳转到虚拟地址！|
// source line 39 (1 lines)
// |    # 1. 使用临时寄存器 t1 计算栈顶的精确地址|
// source line 42 (1 lines)
// |    # 2. 将精确地址一次性地、安全地传给 sp|
// source line 44 (1 lines)
// |    # 现在栈指针已经完美设置，可以安全地调用任何C函数了|
// source line 45 (1 lines)
// |    # 然后跳转到 kern_init (不再返回)|
// source line 51 (1 lines)
// |    # .align 2^12|
// source line 59 (1 lines)
// |    # a page table for Sv39|
// source line 62 (1 lines)
// |# 分配 4KiB 内存给预设的三级页表|
// source line 64 (1 lines)
// |    # 0xffffffff_c0000000 map to 0x80000000 (1G)|
// source line 65 (1 lines)
// |    # 项 0、1 留空|
// source line 67 (1 lines)
// |    # 项 2：0x80000000 -> 0x80000000（1G 恒等映射）|
// source line 68 (1 lines)
// |    # satp 写入的瞬间 PC 还在物理地址段 0x8020xxxx，|
// source line 69 (1 lines)
// |    # 若这一段未映射，取指立刻缺页，跳到 stvec(=0) 再缺页，形成无输出的死循环。|
// source line 70 (1 lines)
// |# VRWXAD|
// source line 71 (1 lines)
// |    # 项 3..510 留空|
// source line 73 (1 lines)
// |    # 项 511：0xffffffff_c0000000 -> 0x80000000|
// source line 74 (1 lines)
// |    # PPN=0x80000，标志位 VRWXAD 均为 1|
// source line 75 (1 lines)
// |# VRWXAD|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 7 (1 lines)
// |    # a0: hartid|
// source line 8 (1 lines)
// |    # a1: dtb physical address|
// source line 9 (1 lines)
// |    # save hartid and dtb address|
// source line 15 (1 lines)
// |    # t0 := 三级页表的虚拟地址|
// source line 17 (1 lines)
// |    # t1 := 0xffffffff40000000 即虚实映射偏移量|
// source line 19 (1 lines)
// |    # t0 减去虚实映射偏移量 0xffffffff40000000，变为三级页表的物理地址|
// source line 21 (1 lines)
// |    # t0 >>= 12，变为三级页表的物理页号|
// source line 24 (1 lines)
// |    # t1 := 8 << 60，设置 satp 的 MODE 字段为 Sv39|
// source line 26 (1 lines)
// |    # 将刚才计算出的预设三级页表物理页号附加到 satp 中|
// source line 28 (1 lines)
// |    # 将算出的 t0(即新的MODE|页表基址物理页号) 覆盖到 satp 中|
// source line 30 (1 lines)
// |    # 使用 sfence.vma 指令刷新 TLB|
// source line 32 (1 lines)
// |    # 从此，我们给内核搭建出了一个完美的虚拟内存空间！|
// source line 33 (1 lines)
// |    #nop # 可能映射的位置有些bug。。插入一个nop|
// source line 35 (1 lines)
// |    # 我们在虚拟内存空间中：随意将 sp 设置为虚拟地址！|
// source line 38 (1 lines)
// |    # 我们在虚拟内存空间中：随意跳转到虚拟地址！|
// source line 39 (1 lines)
// |    # 1. 使用临时寄存器 t1 计算栈顶的精确地址|
// source line 42 (1 lines)
// |    # 2. 将精确地址一次性地、安全地传给 sp|
// source line 44 (1 lines)
// |    # 现在栈指针已经完美设置，可以安全地调用任何C函数了|
// source line 45 (1 lines)
// |    # 然后跳转到 kern_init (不再返回)|
// source line 51 (1 lines)
// |    # .align 2^12|
// source line 59 (1 lines)
// |    # a page table for Sv39|
// source line 62 (1 lines)
// |# 分配 4KiB 内存给预设的三级页表|
// source line 64 (1 lines)
// |    # 0xffffffff_c0000000 map to 0x80000000 (1G)|
// source line 65 (1 lines)
// |    # 项 0、1 留空|
// source line 67 (1 lines)
// |    # 项 2：0x80000000 -> 0x80000000（1G 恒等映射）|
// source line 68 (1 lines)
// |    # satp 写入的瞬间 PC 还在物理地址段 0x8020xxxx，|
// source line 69 (1 lines)
// |    # 若这一段未映射，取指立刻缺页，跳到 stvec(=0) 再缺页，形成无输出的死循环。|
// source line 70 (1 lines)
// |# VRWXAD|
// source line 71 (1 lines)
// |    # 项 3..510 留空|
// source line 73 (1 lines)
// |    # 项 511：0xffffffff_c0000000 -> 0x80000000|
// source line 74 (1 lines)
// |    # PPN=0x80000，标志位 VRWXAD 均为 1|
// source line 75 (1 lines)
// |# VRWXAD|
// END ARCHIVE COMMENTS lab5(2).zip
