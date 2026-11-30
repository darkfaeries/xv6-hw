# Two decimal numbers, separated by a space.
# Allow 63 input bytes plus the newline and the terminating NUL.
.equ MAX_LINE, 63

.section .bss
buffer:       .space MAX_LINE + 2

.section .rodata
line_fmt:     .asciz "|%s|\n"
sum_fmt:      .asciz "sum is %d\n"
buffer_fail:  .asciz "failed to parse: buffer overflow\n"
parse_fail:   .asciz "failed to parse\n"
number_fail:  .asciz "failed to convert\n"

.text
.globl main
main:
        la a0, buffer
        li a1, MAX_LINE + 2
        call gets
        call strlen
        beqz a0, .Lshow_line
        la t0, buffer
        add t0, t0, a0
        lbu t1, -1(t0)
        li t2, '\n'
        beq t1, t2, .Ltrim
        li t2, '\r'
        beq t1, t2, .Ltrim
        li t2, MAX_LINE
        bgtu a0, t2, .Lbuffer_error
        j .Lshow_line           # EOF after line without newline
.Ltrim:
        sb zero, -1(t0)
.Lshow_line:
        la a0, line_fmt
        la a1, buffer
        call printf

        la a0, buffer
        li a1, ' '
        call strchr
        beqz a0, .Lparse_error
        la t0, buffer
        beq a0, t0, .Lparse_error
        lbu t1, 1(a0)
        beqz t1, .Lparse_error
        li t2, 9
.Lcheck_digit:
        lbu t1, 0(t0)
        beqz t1, .Lconvert
        beq t0, a0, .Lnext
        addi t1, t1, -'0'
        bgtu t1, t2, .Lnumber_error
.Lnext:
        addi t0, t0, 1
        j .Lcheck_digit

.Lconvert:
        sb zero, 0(a0)
        addi s1, a0, 1          # start second number
        la a0, buffer
        call atoi
        mv s2, a0               # keep first int across next call
        mv a0, s1
        call atoi

        addw a1, s2, a0
        la a0, sum_fmt
        call printf
        li a0, 0
        call exit

.Lbuffer_error:
        la a0, buffer_fail
        li s1, 2
        j .Lerror
.Lparse_error:
        la a0, parse_fail
        li s1, 3
        j .Lerror
.Lnumber_error:
        la a0, number_fail
        li s1, 4
.Lerror:
        call printf
        mv a0, s1
        call exit
