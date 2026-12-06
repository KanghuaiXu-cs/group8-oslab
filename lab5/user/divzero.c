#include <stdio.h>
#include <ulib.h>

int main(void)
{
    // C division by zero is undefined. Exercise the RISC-V DIVW instruction.
    int result;
    asm volatile("divw %0, %1, zero" : "=r"(result) : "r"(1));
    cprintf("value is %d.\n", result);
    assert(result == -1);
    return 0;
}

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 6 (1 lines)
// |    // C division by zero is undefined. Exercise the RISC-V DIVW instruction.|
// END ARCHIVE COMMENTS lab5(2).zip
