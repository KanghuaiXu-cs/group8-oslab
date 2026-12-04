#include <stdio.h>
#include <ulib.h>

#define PAGE_SIZE 4096

static volatile int resident[PAGE_SIZE / sizeof(int)]
    __attribute__((aligned(PAGE_SIZE)));
static volatile int untouched[PAGE_SIZE / sizeof(int)]
    __attribute__((aligned(PAGE_SIZE)));

int main(void)
{
    resident[0] = 17;
    resident[1] = 31;

    int child = fork();
    assert(child >= 0);
    if (child == 0)
    {
        assert(resident[0] == 17 && resident[1] == 31);
        resident[0] = 29;
        assert(resident[0] == 29 && resident[1] == 31);
        assert(untouched[0] == 0);
        untouched[0] = 43;
        exit(23);
    }

    int code = -1;
    assert(waitpid(child, &code) == 0 && code == 23);
    assert(resident[0] == 17 && resident[1] == 31);
    assert(untouched[0] == 0);
    resident[1] = 37;
    assert(resident[0] == 17 && resident[1] == 37);
    cprintf("cowtest pass: split write, lazy zero page, private write, wait status.\n");
    return 0;
}
