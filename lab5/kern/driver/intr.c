#include <intr.h>
#include <riscv.h>

/* intr_enable - enable irq interrupt */
void intr_enable(void) { set_csr(sstatus, SSTATUS_SIE); }

/* intr_disable - disable irq interrupt */
void intr_disable(void) { clear_csr(sstatus, SSTATUS_SIE); }

// 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。
// BEGIN ARCHIVE COMMENTS lab5_new(2).zip
// source line 4 (1 lines)
// |/* intr_enable - enable irq interrupt */|
// source line 7 (1 lines)
// |/* intr_disable - disable irq interrupt */|
// END ARCHIVE COMMENTS lab5_new(2).zip
// BEGIN ARCHIVE COMMENTS lab5(2).zip
// source line 4 (1 lines)
// |/* intr_enable - enable irq interrupt */|
// source line 7 (1 lines)
// |/* intr_disable - disable irq interrupt */|
// END ARCHIVE COMMENTS lab5(2).zip
