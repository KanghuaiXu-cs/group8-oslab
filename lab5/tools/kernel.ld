/* Simple linker script for the ucore kernel.
   See the GNU ld 'info' manual ("info ld") to learn the syntax. */

OUTPUT_ARCH(riscv)
ENTRY(kern_entry)

BASE_ADDRESS = 0xFFFFFFFFC0200000;

SECTIONS
{
    /* Load the kernel at this address: "." means the current address */
    . = BASE_ADDRESS;

    .text : {
        *(.text.kern_entry .text .stub .text.* .gnu.linkonce.t.*)
    }

    PROVIDE(etext = .); /* Define the 'etext' symbol to this value */

    .rodata : {
        *(.rodata .rodata.* .gnu.linkonce.r.*)
    }

    /* Adjust the address for the data segment to the next page */
    . = ALIGN(0x1000);

    /* The data segment */
    .data : {
        *(.data)
        *(.data.*)
    }

    .sdata : {
        *(.sdata)
        *(.sdata.*)
    }

    PROVIDE(edata = .);

    .bss : {
        *(.bss)
        *(.bss.*)
        *(.sbss*)
    }

    PROVIDE(end = .);

    /DISCARD/ : {
        *(.eh_frame .note.GNU-stack)
    }
}

/* 以下为三份代码合并时保留的版本注释。原始行号和历史说明以其标注的来源版本为准。 */
/* BEGIN ARCHIVE COMMENTS lab5_new(2).zip */
/* source line 1 (2 lines) */
/* Simple linker script for the ucore kernel.
   See the GNU ld 'info' manual ("info ld") to learn the syntax. */
/* source line 11 (1 lines) */
    /* Load the kernel at this address: "." means the current address */
/* source line 18 (1 lines) */
/* Define the 'etext' symbol to this value */
/* source line 24 (1 lines) */
    /* Adjust the address for the data segment to the next page */
/* source line 27 (1 lines) */
    /* The data segment */
/* END ARCHIVE COMMENTS lab5_new(2).zip */
/* BEGIN ARCHIVE COMMENTS lab5(2).zip */
/* source line 1 (2 lines) */
/* Simple linker script for the ucore kernel.
   See the GNU ld 'info' manual ("info ld") to learn the syntax. */
/* source line 11 (1 lines) */
    /* Load the kernel at this address: "." means the current address */
/* source line 18 (1 lines) */
/* Define the 'etext' symbol to this value */
/* source line 24 (1 lines) */
    /* Adjust the address for the data segment to the next page */
/* source line 27 (1 lines) */
    /* The data segment */
/* END ARCHIVE COMMENTS lab5(2).zip */
