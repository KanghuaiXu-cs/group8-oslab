/* Simple linker script for ucore user-level programs.
   See the GNU ld 'info' manual ("info ld") to learn the syntax. */

OUTPUT_ARCH(riscv)
ENTRY(_start)

SECTIONS {
    /* Load programs at this address: "." means the current address */
    . = 0x800020;

    .text : {
        *(.text .stub .text.* .gnu.linkonce.t.*)
    }

    PROVIDE(etext = .); /* Define the 'etext' symbol to this value */

    .rodata : {
        *(.rodata .rodata.* .gnu.linkonce.r.*)
    }

    /* Adjust the address for the data segment to the next page */
    . = ALIGN(0x1000);

    .data : {
        *(.data)
    }

    PROVIDE(edata = .);

    .bss : {
        *(.bss)
    }

    PROVIDE(end = .);

    /DISCARD/ : {
        *(.eh_frame .note.GNU-stack .comment)
    }
}

/* 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。 */
/* BEGIN ARCHIVE COMMENTS lab5_new(2).zip */
/* source line 1 (2 lines) */
/* Simple linker script for ucore user-level programs.
   See the GNU ld 'info' manual ("info ld") to learn the syntax. */
/* source line 8 (1 lines) */
    /* Load programs at this address: "." means the current address */
/* source line 15 (1 lines) */
/* Define the 'etext' symbol to this value */
/* source line 21 (1 lines) */
    /* Adjust the address for the data segment to the next page */
/* END ARCHIVE COMMENTS lab5_new(2).zip */
/* BEGIN ARCHIVE COMMENTS lab5(2).zip */
/* source line 1 (2 lines) */
/* Simple linker script for ucore user-level programs.
   See the GNU ld 'info' manual ("info ld") to learn the syntax. */
/* source line 8 (1 lines) */
    /* Load programs at this address: "." means the current address */
/* source line 15 (1 lines) */
/* Define the 'etext' symbol to this value */
/* source line 21 (1 lines) */
    /* Adjust the address for the data segment to the next page */
/* END ARCHIVE COMMENTS lab5(2).zip */
