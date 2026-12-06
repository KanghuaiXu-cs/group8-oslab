.text
.globl _start
_start:
    # call user-program function
    call umain
1:  j 1b

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 4 (1 lines)
// |    # call user-program function|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 4 (1 lines)
// |    # call user-program function|
// END ARCHIVE COMMENTS lab5(2).zip
