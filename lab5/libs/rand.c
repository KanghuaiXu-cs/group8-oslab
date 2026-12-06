#include <riscv.h>
#include <stdlib.h>

static unsigned long long next = 1;

/* *
 * rand - returns a pseudo-random integer
 *
 * The rand() function return a value in the range [0, RAND_MAX].
 * */
int
rand(void) {
    next = (next * 0x5DEECE66DLL + 0xBLL) & ((1LL << 48) - 1);
    unsigned long long result = (next >> 12);
    return (int)do_div(result, RAND_MAX + 1);
}

/* *
 * srand - seed the random number generator with the given number
 * @seed:   the required seed number
 * */
void
srand(unsigned int seed) {
    next = seed;
}

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 6 (5 lines)
// |/* *|
// | * rand - returns a pseudo-random integer|
// | *|
// | * The rand() function return a value in the range [0, RAND_MAX].|
// | * */|
// source line 18 (4 lines)
// |/* *|
// | * srand - seed the random number generator with the given number|
// | * @seed:   the required seed number|
// | * */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 6 (5 lines)
// |/* *|
// | * rand - returns a pseudo-random integer|
// | *|
// | * The rand() function return a value in the range [0, RAND_MAX].|
// | * */|
// source line 18 (4 lines)
// |/* *|
// | * srand - seed the random number generator with the given number|
// | * @seed:   the required seed number|
// | * */|
// END ARCHIVE COMMENTS lab5(2).zip
