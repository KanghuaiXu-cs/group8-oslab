#ifndef __LIBS_STDLIB_H__
#define __LIBS_STDLIB_H__

#include <defs.h>

/* the largest number rand will return */
#define RAND_MAX    2147483647UL

/* libs/rand.c */
int rand(void);
void srand(unsigned int seed);

/* libs/hash.c */
uint32_t hash32(uint32_t val, unsigned int bits);

#endif /* !__LIBS_RAND_H__ */

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 6 (1 lines)
// |/* the largest number rand will return */|
// source line 9 (1 lines)
// |/* libs/rand.c */|
// source line 13 (1 lines)
// |/* libs/hash.c */|
// source line 16 (1 lines)
// |/* !__LIBS_RAND_H__ */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 6 (1 lines)
// |/* the largest number rand will return */|
// source line 9 (1 lines)
// |/* libs/rand.c */|
// source line 13 (1 lines)
// |/* libs/hash.c */|
// source line 16 (1 lines)
// |/* !__LIBS_RAND_H__ */|
// END ARCHIVE COMMENTS lab5(2).zip
