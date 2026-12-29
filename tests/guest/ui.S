# Real-mode guest: echoes keys. ESC then a digit runs a test:
# 1 mode 13h  2 mode 12h  3 text mode  4 VESA 640x480x256  5 disk write+verify  6 hang with interrupts off
# 7 800x600x64K  8 mouse packets
.code16
.globl _start
_start: xorw %ax,%ax
    movw %ax,%ds
    movw %ax,%es
    movw %ax,%ss
    movw $0x7c00,%sp
    movw $0x0208,%ax            # load the rest
    movw $0x7e00,%bx
    movw $0x0002,%cx
    xorb %dh,%dh
    int $0x13
    movb %dl,drv                # after loading, or it would be overwritten
    jmp main
.org 510
.word 0xaa55
main: movw $3,%ax
    int $0x10
    movw $hello,%si
    call puts
loop: xorw %ax,%ax
    int $0x16
    cmpb $27,%al
    je cmd
    testb %al,%al
    jnz 1f
    movb %ah,%al                # extended key: print scan code as <xx>
    call hexb
    jmp loop
1:  call putc
    cmpb $13,%al
    jne loop
    movb $10,%al
    call putc
    jmp loop
cmd: xorw %ax,%ax
    int $0x16
    cmpb $'1',%al
    je m13
    cmpb $'2',%al
    je m12
    cmpb $'3',%al
    je main
    cmpb $'4',%al
    je vesa
    cmpb $'5',%al
    je disk
    cmpb $'6',%al
    je hang
    cmpb $'7',%al
    je hi
    jmp loop
m13: movw $0x13,%ax
    int $0x10
    movw $0xa000,%ax
    movw %ax,%es
    xorw %di,%di
    xorw %dx,%dx
2:  xorw %cx,%cx
3:  movb %cl,%al
    xorb %dl,%al
    stosb
    incw %cx
    cmpw $320,%cx
    jne 3b
    incw %dx
    cmpw $200,%dx
    jne 2b
    jmp back
m12: movw $0x12,%ax
    int $0x10
    xorw %dx,%dx                # diagonal lines and a box with BIOS pixels
4:  movw %dx,%cx
    movb %dl,%al
    shrb $4,%al
    orb $1,%al
    movb $0x0c,%ah
    xorb %bh,%bh
    int $0x10
    addw $100,%cx
    int $0x10
    incw %dx
    cmpw $480,%dx
    jne 4b
    movb $2,%ah
    movw $0x0a20,%dx
    xorw %bx,%bx
    int $0x10
    movw $gtext,%si
    movb $0x0e,%bl
    call puts
    jmp back
vesa: movw $0x4f02,%ax
    movw $0x101,%bx
    jmp 5f
hi: movw $0x4f02,%ax
    movw $0x114,%bx
5:  int $0x10
    cmpw $0x004f,%ax
    jne nov
    xorw %dx,%dx                # fill the first 7 banks
6:  movw $0x4f05,%ax
    xorw %bx,%bx
    int $0x10
    movw $0xa000,%ax
    movw %ax,%es
    xorw %di,%di
7:  movw %di,%ax
    shrw $4,%ax
    addw %dx,%ax
    stosw
    testw %di,%di
    jnz 7b
    incw %dx
    cmpw $7,%dx
    jne 6b
    jmp back
nov: movw $3,%ax
    int $0x10
    movw $novs,%si
    call puts
back: xorw %ax,%ax
    movw %ax,%es
    jmp loop
disk: movw $0x9000,%di          # pattern
    movw $256,%cx
    movw $0x1234,%ax
8:  stosw
    addw $0x3579,%ax
    loop 8b
    movw $0x0301,%ax
    call dop
    jc derr
    movw $0x9000,%di
    movw $256,%cx
    xorw %ax,%ax
    rep stosw
    movw $0x0201,%ax
    call dop
    jc derr
    movw $0x9000,%si
    movw $256,%cx
    movw $0x1234,%bx
9:  lodsw
    cmpw %bx,%ax
    jne derr
    addw $0x3579,%bx
    loop 9b
    movw $dok,%si
    call puts
    jmp loop
derr: movw $dbad,%si
    call puts
    jmp loop
dop: movw $0x9000,%bx           # track 40, head 1, sector 5
    movw $0x2805,%cx
    movb $1,%dh
    movb drv,%dl
    int $0x13
    ret
hang: movw $hung,%si
    call puts
    cli
1:  jmp 1b
putc: pushw %bx
    movb $0x0e,%ah
    movw $7,%bx
    int $0x10
    popw %bx
    ret
puts: lodsb
    testb %al,%al
    jz 1f
    movb $0x0e,%ah
    int $0x10
    jmp puts
1:  ret
hexb: pushw %ax
    shrb $4,%al
    call 1f
    popw %ax
1:  andb $15,%al
    addb $'0',%al
    cmpb $'9',%al
    jbe 2f
    addb $39,%al
2:  jmp putc
drv: .byte 0
hello: .asciz "UI TEST ready\r\n"
gtext: .asciz "Mode 12h text"
novs: .asciz "VESA mode failed\r\n"
dok: .asciz "disk write ok\r\n"
dbad: .asciz "disk write FAILED\r\n"
hung: .asciz "hanging now"
.org 4608-1
.byte 0
