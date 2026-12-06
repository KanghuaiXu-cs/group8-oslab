#ifndef __LIBS_ERROR_H__
#define __LIBS_ERROR_H__

/* kernel error codes -- keep in sync with list in lib/printfmt.c */
#define E_UNSPECIFIED       1   // Unspecified or unknown problem
#define E_BAD_PROC          2   // Process doesn't exist or otherwise
#define E_INVAL             3   // Invalid parameter
#define E_NO_MEM            4   // Request failed due to memory shortage
#define E_NO_FREE_PROC      5   // Attempt to create a new process beyond
#define E_FAULT             6   // Memory fault
#define E_SWAP_FAULT        7   // SWAP READ/WRITE fault
#define E_INVAL_ELF         8   // Invalid elf file
#define E_KILLED            9   // Process is killed
#define E_PANIC             10  // Panic Failure
#define E_TIMEOUT           11  // Timeout
#define E_TOO_BIG           12  // Argument is Too Big
#define E_NO_DEV            13  // No such Device
#define E_NA_DEV            14  // Device Not Available
#define E_BUSY              15  // Device/File is Busy
#define E_NOENT             16  // No Such File or Directory
#define E_ISDIR             17  // Is a Directory
#define E_NOTDIR            18  // Not a Directory
#define E_XDEV              19  // Cross Device-Link
#define E_UNIMP             20  // Unimplemented Feature
#define E_SEEK              21  // Illegal Seek
#define E_MAX_OPEN          22  // Too Many Files are Open
#define E_EXISTS            23  // File/Directory Already Exists
#define E_NOTEMPTY          24  // Directory is Not Empty
/* the maximum allowed */
#define MAXERROR            24

#endif /* !__LIBS_ERROR_H__ */

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 4 (1 lines)
// |/* kernel error codes -- keep in sync with list in lib/printfmt.c */|
// source line 5 (1 lines)
// |// Unspecified or unknown problem|
// source line 6 (1 lines)
// |// Process doesn't exist or otherwise|
// source line 7 (1 lines)
// |// Invalid parameter|
// source line 8 (1 lines)
// |// Request failed due to memory shortage|
// source line 9 (1 lines)
// |// Attempt to create a new process beyond|
// source line 10 (1 lines)
// |// Memory fault|
// source line 11 (1 lines)
// |// SWAP READ/WRITE fault|
// source line 12 (1 lines)
// |// Invalid elf file|
// source line 13 (1 lines)
// |// Process is killed|
// source line 14 (1 lines)
// |// Panic Failure|
// source line 15 (1 lines)
// |// Timeout|
// source line 16 (1 lines)
// |// Argument is Too Big|
// source line 17 (1 lines)
// |// No such Device|
// source line 18 (1 lines)
// |// Device Not Available|
// source line 19 (1 lines)
// |// Device/File is Busy|
// source line 20 (1 lines)
// |// No Such File or Directory|
// source line 21 (1 lines)
// |// Is a Directory|
// source line 22 (1 lines)
// |// Not a Directory|
// source line 23 (1 lines)
// |// Cross Device-Link|
// source line 24 (1 lines)
// |// Unimplemented Feature|
// source line 25 (1 lines)
// |// Illegal Seek|
// source line 26 (1 lines)
// |// Too Many Files are Open|
// source line 27 (1 lines)
// |// File/Directory Already Exists|
// source line 28 (1 lines)
// |// Directory is Not Empty|
// source line 29 (1 lines)
// |/* the maximum allowed */|
// source line 32 (1 lines)
// |/* !__LIBS_ERROR_H__ */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 4 (1 lines)
// |/* kernel error codes -- keep in sync with list in lib/printfmt.c */|
// source line 5 (1 lines)
// |// Unspecified or unknown problem|
// source line 6 (1 lines)
// |// Process doesn't exist or otherwise|
// source line 7 (1 lines)
// |// Invalid parameter|
// source line 8 (1 lines)
// |// Request failed due to memory shortage|
// source line 9 (1 lines)
// |// Attempt to create a new process beyond|
// source line 10 (1 lines)
// |// Memory fault|
// source line 11 (1 lines)
// |// SWAP READ/WRITE fault|
// source line 12 (1 lines)
// |// Invalid elf file|
// source line 13 (1 lines)
// |// Process is killed|
// source line 14 (1 lines)
// |// Panic Failure|
// source line 15 (1 lines)
// |// Timeout|
// source line 16 (1 lines)
// |// Argument is Too Big|
// source line 17 (1 lines)
// |// No such Device|
// source line 18 (1 lines)
// |// Device Not Available|
// source line 19 (1 lines)
// |// Device/File is Busy|
// source line 20 (1 lines)
// |// No Such File or Directory|
// source line 21 (1 lines)
// |// Is a Directory|
// source line 22 (1 lines)
// |// Not a Directory|
// source line 23 (1 lines)
// |// Cross Device-Link|
// source line 24 (1 lines)
// |// Unimplemented Feature|
// source line 25 (1 lines)
// |// Illegal Seek|
// source line 26 (1 lines)
// |// Too Many Files are Open|
// source line 27 (1 lines)
// |// File/Directory Already Exists|
// source line 28 (1 lines)
// |// Directory is Not Empty|
// source line 29 (1 lines)
// |/* the maximum allowed */|
// source line 32 (1 lines)
// |/* !__LIBS_ERROR_H__ */|
// END ARCHIVE COMMENTS lab5(2).zip
