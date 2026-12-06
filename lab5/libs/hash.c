#include <stdlib.h>

/* 2^31 + 2^29 - 2^25 + 2^22 - 2^19 - 2^16 + 1 */
#define GOLDEN_RATIO_PRIME_32       0x9e370001UL

/* *
 * hash32 - generate a hash value in the range [0, 2^@bits - 1]
 * @val:    the input value
 * @bits:   the number of bits in a return value
 *
 * High bits are more random, so we use them.
 * */
uint32_t
hash32(uint32_t val, unsigned int bits) {
    uint32_t hash = val * GOLDEN_RATIO_PRIME_32;
    return (hash >> (32 - bits));
}

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 3 (1 lines)
// |/* 2^31 + 2^29 - 2^25 + 2^22 - 2^19 - 2^16 + 1 */|
// source line 6 (7 lines)
// |/* *|
// | * hash32 - generate a hash value in the range [0, 2^@bits - 1]|
// | * @val:    the input value|
// | * @bits:   the number of bits in a return value|
// | *|
// | * High bits are more random, so we use them.|
// | * */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 3 (1 lines)
// |/* 2^31 + 2^29 - 2^25 + 2^22 - 2^19 - 2^16 + 1 */|
// source line 6 (7 lines)
// |/* *|
// | * hash32 - generate a hash value in the range [0, 2^@bits - 1]|
// | * @val:    the input value|
// | * @bits:   the number of bits in a return value|
// | *|
// | * High bits are more random, so we use them.|
// | * */|
// END ARCHIVE COMMENTS lab5(2).zip
