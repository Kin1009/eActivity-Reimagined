! V200SIZE: int unlz(uint8_t *out, uint8_t const *z, int n): unpacks a part (parts.c). lib/host/lzpack.c packed it and says how; coldlink.py
! has tried that it unpacks to the same bytes, and parts.c's sum() says that it is that one: so nothing is checked here. The packed bytes may
! lie behind the room for the unpacked ones, as far as coldlink.py's ROOM: no byte is written past what is unpacked. In assembler because
! opening Solve a Question unpacks two million bytes here.
!
! r4 where the next byte goes, r5 the packed bytes, r6 their end, r7 the distance, r3 the token, r1 a match's source, r8 out, r9 to r11: 63, 127, 191.
! Copies of a few bytes jump into a row of moves, as many before its end as there are bytes; those go to @(16 - bytes .. 15, 16 before the end)
    .text
    .balign 32
    .global _unlz
_unlz:
    mov.l r8, @-r15
    mov.l r9, @-r15
    mov.l r10, @-r15
    mov.l r11, @-r15
    mov r4, r8
    add r5, r6
    mov #63, r9
    mov #127, r10
    mov #-65, r11
    extu.b r11, r11
    bra next
    mov #0, r7

literals_many:                  ! three and more
    mov #3, r2
1:  mov.b @r5+, r0
    cmp/eq #-1, r0
    extu.b r0, r0
    bt.s 1b
    add r0, r2
    mov r2, r1
    shlr2 r1
    shlr r1
    tst r1, r1
    bt 3f
2:
    mov.b @r5+, r0
    mov.b r0, @(0, r4)
    mov.b @r5+, r0
    mov.b r0, @(1, r4)
    mov.b @r5+, r0
    mov.b r0, @(2, r4)
    mov.b @r5+, r0
    mov.b r0, @(3, r4)
    mov.b @r5+, r0
    mov.b r0, @(4, r4)
    mov.b @r5+, r0
    mov.b r0, @(5, r4)
    mov.b @r5+, r0
    mov.b r0, @(6, r4)
    mov.b @r5+, r0
    mov.b r0, @(7, r4)
    dt r1
    bf.s 2b
    add #8, r4
3:  mov r2, r0
    and #7, r0
    add r0, r4
    shll2 r0
    neg r0, r0
    add #(5f - 4f), r0
    mov r4, r1
    braf r0
    add #-16, r1
4:
    mov.b @r5+, r0
    mov.b r0, @(9, r1)
    mov.b @r5+, r0
    mov.b r0, @(10, r1)
    mov.b @r5+, r0
    mov.b r0, @(11, r1)
    mov.b @r5+, r0
    mov.b r0, @(12, r1)
    mov.b @r5+, r0
    mov.b r0, @(13, r1)
    mov.b @r5+, r0
    mov.b r0, @(14, r1)
    mov.b @r5+, r0
    mov.b r0, @(15, r1)
5:  bra literals_done
    nop

end:
    mov r4, r0
    sub r8, r0
    mov.l @r15+, r11
    mov.l @r15+, r10
    mov.l @r15+, r9
    rts
    mov.l @r15+, r8

    .balign 32
next:
    mov.b @r5+, r3
    extu.b r3, r3
    cmp/gt r9, r3
    bf literals_done
    cmp/gt r11, r3
    bt literals_many
    mov.b @r5+, r0
    cmp/gt r10, r3
    mov.b r0, @r4
    bf.s literals_done
    add #1, r4
    mov.b @r5+, r0
    mov.b r0, @r4
    add #1, r4
literals_done:
    cmp/hs r6, r5
    bt end
    mov r3, r0
    tst #4, r0
    bf far
    and #3, r0
    tst r0, r0
    bt near                     ! (the distance before)
    add #-1, r0
    mov.b @r5+, r7
    shll8 r0
    extu.b r7, r7
    add r0, r7
    add #1, r7
near:
    mov r3, r0
    and #0x38, r0               ! 8 for each byte over 2
    mov r4, r1
    cmp/eq #0x38, r0
    bt.s near_long
    sub r7, r1
    shlr r0
    mov r0, r2
    shlr2 r2
    add r2, r4
    mov #(2f - 1f - 8), r2
    sub r0, r2
    add #2, r4
    mov r4, r3
    braf r2
    add #-16, r3
1:
    mov.b @r1+, r0
    mov.b r0, @(8, r3)
    mov.b @r1+, r0
    mov.b r0, @(9, r3)
    mov.b @r1+, r0
    mov.b r0, @(10, r3)
    mov.b @r1+, r0
    mov.b r0, @(11, r3)
    mov.b @r1+, r0
    mov.b r0, @(12, r3)
    mov.b @r1+, r0
    mov.b r0, @(13, r3)
    mov.b @r1+, r0
    mov.b r0, @(14, r3)
    mov.b @r1+, r0
    mov.b r0, @(15, r3)
2:  bra next
    nop

far:
    and #3, r0
    mov.b @r5+, r7
    mov.b @r5+, r1
    extu.b r7, r7
    extu.b r1, r1
    shll8 r1
    shll16 r0
    add r1, r7
    add r0, r7
    add #1, r7
    mov r3, r0
    and #0x38, r0               ! 8 for each byte over 3
    mov r4, r1
    cmp/eq #0x38, r0
    bt.s far_long
    sub r7, r1
    shlr r0
    mov r0, r2
    shlr2 r2
    add r2, r4
    mov #(2f - 1f - 12), r2
    sub r0, r2
    add #3, r4
    mov r4, r3
    braf r2
    add #-16, r3
1:
    mov.b @r1+, r0
    mov.b r0, @(7, r3)
    mov.b @r1+, r0
    mov.b r0, @(8, r3)
    mov.b @r1+, r0
    mov.b r0, @(9, r3)
    mov.b @r1+, r0
    mov.b r0, @(10, r3)
    mov.b @r1+, r0
    mov.b r0, @(11, r3)
    mov.b @r1+, r0
    mov.b r0, @(12, r3)
    mov.b @r1+, r0
    mov.b r0, @(13, r3)
    mov.b @r1+, r0
    mov.b r0, @(14, r3)
    mov.b @r1+, r0
    mov.b r0, @(15, r3)
2:  bra next
    nop

near_long:
    bra 1f
    mov #9, r2
far_long:
    mov #10, r2
1:  mov.b @r5+, r0
    cmp/eq #-1, r0
    extu.b r0, r0
    bt.s 1b
    add r0, r2
    mov r2, r3
    shlr2 r3
    shlr r3
2:
    mov.b @r1+, r0
    mov.b r0, @(0, r4)
    mov.b @r1+, r0
    mov.b r0, @(1, r4)
    mov.b @r1+, r0
    mov.b r0, @(2, r4)
    mov.b @r1+, r0
    mov.b r0, @(3, r4)
    mov.b @r1+, r0
    mov.b r0, @(4, r4)
    mov.b @r1+, r0
    mov.b r0, @(5, r4)
    mov.b @r1+, r0
    mov.b r0, @(6, r4)
    mov.b @r1+, r0
    mov.b r0, @(7, r4)
    dt r3
    bf.s 2b
    add #8, r4
    mov r2, r0
    and #7, r0
    add r0, r4
    shll2 r0
    neg r0, r0
    add #(5f - 4f), r0
    mov r4, r3
    braf r0
    add #-16, r3
4:
    mov.b @r1+, r0
    mov.b r0, @(9, r3)
    mov.b @r1+, r0
    mov.b r0, @(10, r3)
    mov.b @r1+, r0
    mov.b r0, @(11, r3)
    mov.b @r1+, r0
    mov.b r0, @(12, r3)
    mov.b @r1+, r0
    mov.b r0, @(13, r3)
    mov.b @r1+, r0
    mov.b r0, @(14, r3)
    mov.b @r1+, r0
    mov.b r0, @(15, r3)
5:  bra next
    nop
