# Boot sector: loads the 32-bit test kernel from the floppy and jumps to it.
.code16
.globl _start
_start:
    cli
    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %ss
    movw $0x7c00, %sp
    ljmp $0, $1f
1:  sti
    movb %dl, drive
    movw $0x0e42, %ax           # print B
    int $0x10
    movw $0x1000, %ax           # load to 0x10000, one sector at a time
    movw %ax, %es
    movw $1, %si                # LBA
next:
    movw %si, %ax
    xorw %dx, %dx
    movw $18, %bx
    divw %bx                    # ax track, dx sector-1
    movb %dl, %cl
    incb %cl
    movb %al, %ch
    shrb $1, %ch
    movb %al, %dh
    andb $1, %dh
    movb drive, %dl
    xorw %bx, %bx
    movw $0x0201, %ax
    int $0x13
    jc bad
    movw %es, %ax
    addw $0x20, %ax
    movw %ax, %es
    incw %si
    cmpw $SECTORS, %si
    jbe next
    # A20 through the fast gate, then protected mode
    inb $0x92, %al
    orb $2, %al
    outb %al, $0x92
    cli
    lgdt gdtr
    movl %cr0, %eax
    orl $1, %eax
    movl %eax, %cr0
    ljmp $8, $pm
bad:
    movw $0x0e58, %ax           # print X
    int $0x10
    hlt
    jmp bad
.code32
pm: movw $16, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    movw %ax, %ss
    movl $0x90000, %esp
    movl $0x10000, %eax
    jmp *%eax
drive: .byte 0
.p2align 2
gdt: .quad 0
     .quad 0x00cf9b000000ffff
     .quad 0x00cf93000000ffff
gdtr: .word 23
     .long gdt
.org 510
.word 0xaa55
