/* The recorded instruments, built into the plugin so there is no separate content to lose. */
#if defined(__linux__)
    .section .rodata
#else
    .section .rdata,"dr"
#endif
    .globl phenom_chords_content
    .globl phenom_chords_content_end
    .balign 16
phenom_chords_content:
    .incbin CONTENT_FILE
phenom_chords_content_end:
    .byte 0
#if defined(__linux__)
    .section .note.GNU-stack,"",%progbits
#endif
