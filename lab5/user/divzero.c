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
