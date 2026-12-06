#include <stdio.h>

#define BUFSIZE 1024
static char buf[BUFSIZE];

/* *
 * readline - get a line from stdin
 * @prompt:     the string to be written to stdout
 *
 * The readline() function will write the input string @prompt to
 * stdout first. If the @prompt is NULL or the empty string,
 * no prompt is issued.
 *
 * This function will keep on reading characters and saving them to buffer
 * 'buf' until '\n' or '\r' is encountered.
 *
 * Note that, if the length of string that will be read is longer than
 * buffer size, the end of string will be discarded.
 *
 * The readline() function returns the text of the line read. If some errors
 * are happened, NULL is returned. The return value is a global variable,
 * thus it should be copied before it is used.
 * */
char *
readline(const char *prompt) {
    if (prompt != NULL) {
        cprintf("%s", prompt);
    }
    int i = 0, c;
    while (1) {
        c = getchar();
        if (c < 0) {
            return NULL;
        }
        else if (c >= ' ' && i < BUFSIZE - 1) {
            cputchar(c);
            buf[i ++] = c;
        }
        else if (c == '\b' && i > 0) {
            cputchar(c);
            i --;
        }
        else if (c == '\n' || c == '\r') {
            cputchar(c);
            buf[i] = '\0';
            return buf;
        }
    }
}

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 6 (18 lines)
// |/* *|
// | * readline - get a line from stdin|
// | * @prompt:     the string to be written to stdout|
// | *|
// | * The readline() function will write the input string @prompt to|
// | * stdout first. If the @prompt is NULL or the empty string,|
// | * no prompt is issued.|
// | *|
// | * This function will keep on reading characters and saving them to buffer|
// | * 'buf' until '\n' or '\r' is encountered.|
// | *|
// | * Note that, if the length of string that will be read is longer than|
// | * buffer size, the end of string will be discarded.|
// | *|
// | * The readline() function returns the text of the line read. If some errors|
// | * are happened, NULL is returned. The return value is a global variable,|
// | * thus it should be copied before it is used.|
// | * */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 6 (18 lines)
// |/* *|
// | * readline - get a line from stdin|
// | * @prompt:     the string to be written to stdout|
// | *|
// | * The readline() function will write the input string @prompt to|
// | * stdout first. If the @prompt is NULL or the empty string,|
// | * no prompt is issued.|
// | *|
// | * This function will keep on reading characters and saving them to buffer|
// | * 'buf' until '\n' or '\r' is encountered.|
// | *|
// | * Note that, if the length of string that will be read is longer than|
// | * buffer size, the end of string will be discarded.|
// | *|
// | * The readline() function returns the text of the line read. If some errors|
// | * are happened, NULL is returned. The return value is a global variable,|
// | * thus it should be copied before it is used.|
// | * */|
// END ARCHIVE COMMENTS lab5(2).zip
