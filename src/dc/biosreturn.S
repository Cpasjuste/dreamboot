! code to come back to dreamboot from a stock bios, see biosboot.c
! runs uncached at RETURN_ADDRESS (position independent)

    .section .rodata
    .align 5
    .globl _biosReturn
_biosReturn:
    bra     .Lframe
    nop
    .long   0                   ! size
    bra     .Lleave             ! "play" button
    nop
    .long   0                   ! sum
    .long   0                   ! menu function

! called by the main loop of the menu, in place of its function (r0 to r7 can be used)
.Lframe:
    mov.l   .Lmdstar,r1         ! controllers commands list
    mov.l   @r1,r1
    mov.l   .Lrammask,r2
    mov.l   .Lrambase,r3
    mov     r1,r0               ! not set yet ?
    shlr16  r0
    shlr8   r0
    cmp/eq  #0x0c,r0
    bf      .Ldone
    and     r2,r1
    or      r3,r1
    mov     #8,r6
.Lnext:
    mov.l   @r1+,r4             ! header: length, pattern, port, last
    mov.l   @r1+,r5             ! response address
    mov     r4,r0
    shlr8   r0
    tst     #0xff,r0
    bf      .Ldone
    and     r2,r5
    or      r3,r5
    mov.l   @r5+,r0             ! response: data transfer (8)
    extu.b  r0,r0
    cmp/eq  #8,r0
    bf      .Lskip
    mov.l   @r5+,r0             ! from a controller
    shlr16  r0
    shlr8   r0
    cmp/eq  #1,r0
    bf      .Lskip
    mov.l   @(4,r5),r0          ! analog sticks, never 0: the answer was received
    tst     r0,r0
    bt      .Lskip
    mov.w   @r5,r0              ! buttons, 0 if pressed
    mov.w   .Lbuttons,r5
    tst     r5,r0
    bt      .Lleave
.Lskip:
    extu.b  r4,r0
    add     #1,r0
    shll2   r0
    add     r0,r1
    cmp/pz  r4
    bf      .Ldone
    dt      r6
    bf      .Lnext
.Ldone:
    mov.l   .Lheader,r1
    mov.l   @(16,r1),r0
    jmp     @r0
    nop
.Lbuttons:
    .word   0x060e              ! a, b, x, y, start
    .align  2
.Lmdstar:
    .long   0xa05f6c04
.Lrammask:
    .long   0x00ffffe0
.Lrambase:
    .long   0xac000000

! stop everything, then start dreamboot
.Lleave:
    mov.l   .Lsr,r0             ! no interrupts
    ldc     r0,sr
    mov.l   .Lccr,r0            ! cache: off, discarded
    mov.w   .Lccrval,r1
    mov.l   r1,@r0
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    mova    .Lregs,r0           ! interrupts, dma, timers, then the gpu
    mov     #0,r2
.Lreg:
    mov.l   @r0+,r1
    tst     r1,r1
    bf/s    .Lreg
    mov.l   r2,@r1              ! last one: rom (ignored)
    mov.l   .Lmaple,r1
    mov.l   .Lwait,r3
.Lbusy:
    mov.l   @r1,r0
    tst     #1,r0
    bt      .Lidle
    dt      r3
    bf      .Lbusy
.Lidle:
    mov.l   .Lpvr,r1
    mov     #7,r0
    mov.l   r0,@r1
    mov.l   r2,@r1
    mov.l   .Lsrc,r4            ! is the copy still good ?
    mov.l   .Lheader,r3
    mov.l   @(4,r3),r5
    shlr2   r5
    mov     r5,r6
    mov     #0,r0
.Lcheck:
    mov.l   @r4+,r1
    dt      r6
    bf/s    .Lcheck
    add     r1,r0
    mov.l   @(12,r3),r1
    cmp/eq  r0,r1
    bf      .Lreset
    mov.l   .Lsrc,r4
    mov.l   .Ldst,r3
.Lcopy:
    mov.l   @r4+,r1
    mov.l   r1,@r3
    dt      r5
    bf/s    .Lcopy
    add     #4,r3
    mov.l   .Ldst,r3
    jmp     @r3
    nop
.Lreset:
    mov.l   .Lrom,r3
    jmp     @r3
    nop
.Lccrval:
    .word   0x0808
    .align  2
.Lsr:
    .long   0x400000f0
.Lccr:
    .long   0xff00001c
.Lmaple:
    .long   0xa05f6c18
.Lwait:
    .long   0x00080000
.Lpvr:
    .long   0xa05f8008
.Lheader:
    .long   0xace10000
.Lsrc:
    .long   0xace10200
.Ldst:
    .long   0xac010000
.Lrom:
    .long   0xa0000000
.Lregs:
    .long   0xa05f6910, 0xa05f6914, 0xa05f6918, 0xa05f6920, 0xa05f6924, 0xa05f6928
    .long   0xa05f6930, 0xa05f6934, 0xa05f6938, 0xa05f6c14, 0xa05f7414, 0xa05f7814
    .long   0xa05f7834, 0xa05f7854, 0xa05f7874, 0xa05f7c14
    .long   0xffa0000c, 0xffa0001c, 0xffa0002c, 0xffa0003c, 0
    .globl _biosReturnEnd
_biosReturnEnd:
    .previous
