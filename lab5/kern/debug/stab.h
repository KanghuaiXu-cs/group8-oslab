#ifndef __KERN_DEBUG_STAB_H__
#define __KERN_DEBUG_STAB_H__

#include <defs.h>

/* *
 * STABS debugging info
 *
 * The kernel debugger can understand some debugging information in
 * the STABS format.  For more information on this format, see
 * http://sources.redhat.com/gdb/onlinedocs/stabs_toc.html
 *
 * The constants below define some symbol types used by various debuggers
 * and compilers.  Kernel uses the N_SO, N_SOL, N_FUN, and N_SLINE types.
 * */

#define N_GSYM      0x20    // global symbol
#define N_FNAME     0x22    // F77 function name
#define N_FUN       0x24    // procedure name
#define N_STSYM     0x26    // data segment variable
#define N_LCSYM     0x28    // bss segment variable
#define N_MAIN      0x2a    // main function name
#define N_PC        0x30    // global Pascal symbol
#define N_RSYM      0x40    // register variable
#define N_SLINE     0x44    // text segment line number
#define N_DSLINE    0x46    // data segment line number
#define N_BSLINE    0x48    // bss segment line number
#define N_SSYM      0x60    // structure/union element
#define N_SO        0x64    // main source file name
#define N_LSYM      0x80    // stack variable
#define N_BINCL     0x82    // include file beginning
#define N_SOL       0x84    // included source file name
#define N_PSYM      0xa0    // parameter variable
#define N_EINCL     0xa2    // include file end
#define N_ENTRY     0xa4    // alternate entry point
#define N_LBRAC     0xc0    // left bracket
#define N_EXCL      0xc2    // deleted include file
#define N_RBRAC     0xe0    // right bracket
#define N_BCOMM     0xe2    // begin common
#define N_ECOMM     0xe4    // end common
#define N_ECOML     0xe8    // end common (local name)
#define N_LENG      0xfe    // length of preceding entry

/* Entries in the STABS table are formatted as follows. */
struct stab {
    uint32_t n_strx;        // index into string table of name
    uint8_t n_type;         // type of symbol
    uint8_t n_other;        // misc info (usually empty)
    uint16_t n_desc;        // description field
    uintptr_t n_value;      // value of symbol
};

#endif /* !__KERN_DEBUG_STAB_H__ */

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 6 (10 lines)
// |/* *|
// | * STABS debugging info|
// | *|
// | * The kernel debugger can understand some debugging information in|
// | * the STABS format.  For more information on this format, see|
// | * http://sources.redhat.com/gdb/onlinedocs/stabs_toc.html|
// | *|
// | * The constants below define some symbol types used by various debuggers|
// | * and compilers.  Kernel uses the N_SO, N_SOL, N_FUN, and N_SLINE types.|
// | * */|
// source line 17 (1 lines)
// |// global symbol|
// source line 18 (1 lines)
// |// F77 function name|
// source line 19 (1 lines)
// |// procedure name|
// source line 20 (1 lines)
// |// data segment variable|
// source line 21 (1 lines)
// |// bss segment variable|
// source line 22 (1 lines)
// |// main function name|
// source line 23 (1 lines)
// |// global Pascal symbol|
// source line 24 (1 lines)
// |// register variable|
// source line 25 (1 lines)
// |// text segment line number|
// source line 26 (1 lines)
// |// data segment line number|
// source line 27 (1 lines)
// |// bss segment line number|
// source line 28 (1 lines)
// |// structure/union element|
// source line 29 (1 lines)
// |// main source file name|
// source line 30 (1 lines)
// |// stack variable|
// source line 31 (1 lines)
// |// include file beginning|
// source line 32 (1 lines)
// |// included source file name|
// source line 33 (1 lines)
// |// parameter variable|
// source line 34 (1 lines)
// |// include file end|
// source line 35 (1 lines)
// |// alternate entry point|
// source line 36 (1 lines)
// |// left bracket|
// source line 37 (1 lines)
// |// deleted include file|
// source line 38 (1 lines)
// |// right bracket|
// source line 39 (1 lines)
// |// begin common|
// source line 40 (1 lines)
// |// end common|
// source line 41 (1 lines)
// |// end common (local name)|
// source line 42 (1 lines)
// |// length of preceding entry|
// source line 44 (1 lines)
// |/* Entries in the STABS table are formatted as follows. */|
// source line 46 (1 lines)
// |// index into string table of name|
// source line 47 (1 lines)
// |// type of symbol|
// source line 48 (1 lines)
// |// misc info (usually empty)|
// source line 49 (1 lines)
// |// description field|
// source line 50 (1 lines)
// |// value of symbol|
// source line 53 (1 lines)
// |/* !__KERN_DEBUG_STAB_H__ */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 6 (10 lines)
// |/* *|
// | * STABS debugging info|
// | *|
// | * The kernel debugger can understand some debugging information in|
// | * the STABS format.  For more information on this format, see|
// | * http://sources.redhat.com/gdb/onlinedocs/stabs_toc.html|
// | *|
// | * The constants below define some symbol types used by various debuggers|
// | * and compilers.  Kernel uses the N_SO, N_SOL, N_FUN, and N_SLINE types.|
// | * */|
// source line 17 (1 lines)
// |// global symbol|
// source line 18 (1 lines)
// |// F77 function name|
// source line 19 (1 lines)
// |// procedure name|
// source line 20 (1 lines)
// |// data segment variable|
// source line 21 (1 lines)
// |// bss segment variable|
// source line 22 (1 lines)
// |// main function name|
// source line 23 (1 lines)
// |// global Pascal symbol|
// source line 24 (1 lines)
// |// register variable|
// source line 25 (1 lines)
// |// text segment line number|
// source line 26 (1 lines)
// |// data segment line number|
// source line 27 (1 lines)
// |// bss segment line number|
// source line 28 (1 lines)
// |// structure/union element|
// source line 29 (1 lines)
// |// main source file name|
// source line 30 (1 lines)
// |// stack variable|
// source line 31 (1 lines)
// |// include file beginning|
// source line 32 (1 lines)
// |// included source file name|
// source line 33 (1 lines)
// |// parameter variable|
// source line 34 (1 lines)
// |// include file end|
// source line 35 (1 lines)
// |// alternate entry point|
// source line 36 (1 lines)
// |// left bracket|
// source line 37 (1 lines)
// |// deleted include file|
// source line 38 (1 lines)
// |// right bracket|
// source line 39 (1 lines)
// |// begin common|
// source line 40 (1 lines)
// |// end common|
// source line 41 (1 lines)
// |// end common (local name)|
// source line 42 (1 lines)
// |// length of preceding entry|
// source line 44 (1 lines)
// |/* Entries in the STABS table are formatted as follows. */|
// source line 46 (1 lines)
// |// index into string table of name|
// source line 47 (1 lines)
// |// type of symbol|
// source line 48 (1 lines)
// |// misc info (usually empty)|
// source line 49 (1 lines)
// |// description field|
// source line 50 (1 lines)
// |// value of symbol|
// source line 53 (1 lines)
// |/* !__KERN_DEBUG_STAB_H__ */|
// END ARCHIVE COMMENTS lab5(2).zip
