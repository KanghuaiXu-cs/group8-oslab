#include <stdio.h>
#include <ulib.h>

/* try to load the kernel's TSS selector into the DS register */

int
main(void) {
	// There is no such thing as TSS in RISC-V
    // asm volatile("movw $0x28,%ax; movw %ax,%ds");
    panic("FAIL: T.T\n");
}

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 4 (1 lines)
// |/* try to load the kernel's TSS selector into the DS register */|
// source line 8 (1 lines)
// |	// There is no such thing as TSS in RISC-V|
// source line 9 (1 lines)
// |    // asm volatile("movw $0x28,%ax; movw %ax,%ds");|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 4 (1 lines)
// |/* try to load the kernel's TSS selector into the DS register */|
// source line 8 (1 lines)
// |	// There is no such thing as TSS in RISC-V|
// source line 9 (1 lines)
// |    // asm volatile("movw $0x28,%ax; movw %ax,%ds");|
// END ARCHIVE COMMENTS lab5(2).zip
