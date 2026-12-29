/* cg: the exception table the OS world runs under while an add-in runs from RAM (V101TLB).
   codemap.c copies this block (cg_codemap_blob, 2 KiB) to RAM aligned on 1 KiB, fills its data words
   and makes it the OS world's VBR (gint saves and restores the OS world's VBR at every world switch).
   It is run from its uncached P2 copy, so it never goes through the TLB.

     VBR+0x100  every exception: on to the OS's own (D_OSVBR + 0x100).
     VBR+0x400  TLB miss: an address in the add-in's pages is mapped from the page table (one PTEL
                per 4 KiB page from 0x00300000) into a round robin over UTLB entries 0..53 that only
                replaces a free entry or one of the add-in's own pages (the OS's entries, e.g. the
                user RAM and the stack, are kept: a miss on them with SR.BL = 1 resets the CPU).
                This is the Casio Unlocked loader's flash-mode handler (cu-loader src/calc/vbr.S),
                with its variables in this block. Anything else: on to the OS's (D_OSVBR + 0x400).
     VBR+0x600  interrupts: on to the OS's (D_OSVBR + 0x600).
     +0x640     cg_codemap_leave(blob): run at exit (codemap.c), see there.
     +0x7C0     the data words (D_*).

   Exception context: SR.MD = SR.BL = SR.RB = 1. Only bank-1 r0..r7 are used (the OS's handlers
   treat bank 1 as scratch and save the interrupted context themselves), no stack. */

    .set D_OFF,    0x7C0
    .set D_OSVBR,  0        /* the OS's own VBR */
    .set D_TABLE,  4        /* the page table (P1) */
    .set D_PAGES,  8        /* its number of 4 KiB pages */
    .set D_URC,    12       /* the round robin's next slot */
    .set D_MISSES, 16       /* pages mapped here (diagnostics) */
    .set D_PTEL64, 20       /* leave: PTEL of the first 64 KiB page */
    .set D_N64,    24       /* leave: number of 64 KiB pages */
    .set D_SR,     28       /* leave: saved SR */
    .set D_PR,     32       /* leave: saved PR */

    .section .rodata.cg_codemap, "a"
    .balign 4
    .global _cg_codemap_blob
_cg_codemap_blob:

    .org 0x100
    stc     vbr, r0
    mov.w   1f, r1
    add     r1, r0
    mov.l   @r0, r0             /* D_OSVBR */
    mov.w   2f, r1
    add     r1, r0
    jmp     @r0
    nop
1:  .word   D_OFF
2:  .word   0x100

    .org 0x400
    stc     vbr, r7
    mov.w   .Ld4, r0
    add     r0, r7              /* r7 = data */
    mov.l   .Ltea, r1
    mov.l   @r1, r1             /* r1 = TEA */
    mov.l   .Lbase, r2
    mov     r1, r3
    sub     r2, r3              /* TEA - 0x00300000 (huge if below) */
    shlr8   r3
    shlr2   r3
    shlr2   r3                  /* r3 = page index */
    mov.l   @(D_PAGES, r7), r2
    cmp/hs  r2, r3
    bt      .Lfwd400            /* not one of the add-in's pages */
    mov.l   @(D_TABLE, r7), r0
    shll2   r3
    mov.l   @(r0, r3), r5       /* r5 = PTEL of the page */
    mov.l   .Lmask, r4
    and     r1, r4              /* r4 = PTEH: TEA's page, ASID 0 */
    mov.l   @(D_MISSES, r7), r0
    add     #1, r0
    mov.l   r0, @(D_MISSES, r7)
    /* slot = the first of urc, urc + 1, ... (0..53, wrapping) that is free or one of the add-in's
       pages; then urc = slot + 1 */
    mov.l   @(D_URC, r7), r3
    mov     #55, r1             /* looks left */
.Lpick:
    mov     #54, r6
    cmp/hs  r6, r3
    bf      3f
    mov     #0, r3
3:  dt      r1
    bt      .Ltake              /* all 54 hold other mappings: this one anyway */
    mov     r3, r6
    shll8   r6
    mov.l   .Lutlba, r0
    or      r0, r6
    mov.l   @r6, r6             /* UTLB address array: VPN | D | V | ASID */
    mov     r6, r0
    shlr8   r0
    tst     #1, r0
    bt      .Ltake              /* V = 0: free */
    mov.l   .Lmask, r0
    and     r0, r6
    mov.l   .Lbase, r0
    sub     r0, r6
    shlr8   r6
    shlr2   r6
    shlr2   r6                  /* (VPN - 0x00300000) / 4 KiB */
    mov.l   @(D_PAGES, r7), r0
    cmp/hs  r0, r6
    bf      .Ltake              /* one of the add-in's pages: ours to replace */
    bra     .Lpick
    add     #1, r3              /* someone else's mapping: keep it, look at the next */
.Ltake:
    mov     r3, r6
    add     #1, r6
    mov.l   r6, @(D_URC, r7)
    mov.l   .Lmmucr, r2
    mov.l   @r2, r6
    mov.l   .Lurcmask, r0
    and     r0, r6
    shll8   r3
    shll2   r3                  /* slot << 10 */
    or      r3, r6
    mov.l   r6, @r2             /* MMUCR.URC = slot */
    mov.l   .Lp2, r2
    icbi    @r2                 /* barrier after an MMUCR write */
    mov.l   .Lpteh, r2
    mov.l   r4, @r2             /* PTEH */
    mov.l   r5, @(4, r2)        /* PTEL */
    ldtlb
    nop
    rte
    nop
.Lfwd400:
    mov.l   @(D_OSVBR, r7), r0
    mov.w   .Lo400, r1
    add     r1, r0
    jmp     @r0
    nop
.Ld4:      .word D_OFF
.Lo400:    .word 0x400
    .balign 4
.Ltea:     .long 0xFF00000C
.Lbase:    .long 0x00300000
.Lmask:    .long 0xFFFFF000
.Lmmucr:   .long 0xFF000010
.Lurcmask: .long ~(0x3F << 10)
.Lp2:      .long 0xA0000000
.Lpteh:    .long 0xFF000000
.Lutlba:   .long 0xF6000000

    .org 0x600
    stc     vbr, r0
    mov.w   1f, r1
    add     r1, r0
    mov.l   @r0, r0             /* D_OSVBR */
    mov.w   2f, r1
    add     r1, r0
    jmp     @r0
    nop
1:  .word   D_OFF
2:  .word   0x600

/* void leave(void *blob) at +0x640, called from the blob's P2 copy with interrupts allowed, in
   gint's world: every UTLB and ITLB entry that maps one of the add-in's pages made invalid, then
   the first D_N64 64 KiB pages loaded into UTLB entries 0.. as the loader maps them at launch,
   and MMUCR.URC set after them. Interrupts are masked meanwhile, and nothing here goes through
   the TLB (P2 code, data and registers only), so the UTLB never holds two entries for one page. */
    .org 0x640
    mov.w   .Lld, r0
    add     r4, r0
    mov     r0, r6              /* r6 = data */
    sts     pr, r1
    mov.l   r1, @(D_PR, r6)
    stc     sr, r1
    mov.l   r1, @(D_SR, r6)
    mov     r1, r0
    or      #0xF0, r0
    ldc     r0, sr              /* IMASK = 15 */
    mov.l   .Llbase, r2         /* r2 = first address */
    mov.l   @(D_PAGES, r6), r3
    shll8   r3
    shll2   r3
    shll2   r3
    add     r2, r3              /* r3 = end */
    mov.l   .Llutlba, r1
    bsr     .Ldrop
    mov     #64, r5
    mov.l   .Llitlba, r1
    bsr     .Ldrop
    mov     #4, r5
    mov.l   @(D_N64, r6), r5
    mov     #0, r3              /* r3 = slot */
    mov.l   @(D_PTEL64, r6), r1 /* r1 = PTEL, r2 = VPN */
.Lload:
    tst     r5, r5
    bt      .Lloaded
    mov.l   .Llmmucr, r4
    mov.l   @r4, r0
    mov.l   .Llurcmask, r7
    and     r7, r0
    mov     r3, r7
    shll8   r7
    shll2   r7
    or      r7, r0
    mov.l   r0, @r4             /* MMUCR.URC = slot */
    mov.l   .Llp2, r4
    icbi    @r4
    mov.l   .Llpteh, r4
    mov.l   r2, @r4
    mov.l   r1, @(4, r4)
    ldtlb
    nop
    mov.l   .Ll64k, r7
    add     r7, r2
    add     r7, r1
    add     #1, r3
    bra     .Lload
    add     #-1, r5
.Lloaded:
    mov     #54, r7
    cmp/hs  r7, r3
    bf      4f
    mov     #0, r3
4:  mov.l   .Llmmucr, r4
    mov.l   @r4, r0
    mov.l   .Llurcmask, r7
    and     r7, r0
    shll8   r3
    shll2   r3
    or      r3, r0
    mov.l   r0, @r4             /* MMUCR.URC = after the loaded pages */
    mov.l   .Llp2, r4
    icbi    @r4
    mov.l   @(D_PR, r6), r1
    lds     r1, pr
    mov.l   @(D_SR, r6), r1
    ldc     r1, sr
    rts
    nop
/* r1 = an address array, r5 = its entries, r2..r3 = the add-in's addresses; uses r0, r4 */
.Ldrop:
    mov.l   @r1, r0
    mov.l   .Llmask, r4
    and     r4, r0              /* VPN */
    cmp/hs  r2, r0
    bf      5f                  /* below the add-in */
    cmp/hs  r3, r0
    bt      5f                  /* above it */
    mov     #0, r0
    mov.l   r0, @r1             /* V = 0 */
5:  mov.w   .Llstep, r4
    add     r4, r1
    dt      r5
    bf      .Ldrop
    rts
    nop
.Lld:      .word D_OFF
.Llstep:   .word 0x100
    .balign 4
.Llbase:   .long 0x00300000
.Llmask:   .long 0xFFFFF000
.Llutlba:  .long 0xF6000000
.Llitlba:  .long 0xF2000000
.Llmmucr:  .long 0xFF000010
.Llurcmask: .long ~(0x3F << 10)
.Llp2:     .long 0xA0000000
.Llpteh:   .long 0xFF000000
.Ll64k:    .long 0x00010000

    .org D_OFF
    .fill 64, 1, 0
    .global _cg_codemap_blob_end
_cg_codemap_blob_end:

/* void cg_codemap_drop(first, end), run from its P2 alias: every UTLB and ITLB entry that maps [first, end) made
   invalid. V200CORE: for a part whose pages come or go (cg_codemap_part). And with CG_CODEMAP_TEST=1 for all of the
   code, so the next access to it is a TLB miss that codemap's handlers must serve (tests/v101tlbtest.py). */
    .text
    .balign 256                 /* (never across two pages: in flash they are not side by side) */
    .global _cg_codemap_drop
_cg_codemap_drop:
    stc     sr, r7
    mov     r7, r0
    or      #0xF0, r0
    ldc     r0, sr
    mov     r4, r2
    mov     r5, r3
    mov.l   .Ltutlba, r1
    mov     #64, r5
1:  mov.l   @r1, r0
    mov.l   .Ltmask, r4
    and     r4, r0
    cmp/hs  r2, r0
    bf      2f
    cmp/hs  r3, r0
    bt      2f
    mov     #0, r0
    mov.l   r0, @r1
2:  mov.w   .Ltstep, r4
    add     r4, r1
    dt      r5
    bf      1b
    mov.l   .Ltitlba, r1
    mov     #4, r5
3:  mov.l   @r1, r0
    mov.l   .Ltmask, r4
    and     r4, r0
    cmp/hs  r2, r0
    bf      4f
    cmp/hs  r3, r0
    bt      4f
    mov     #0, r0
    mov.l   r0, @r1
4:  mov.w   .Ltstep, r4
    add     r4, r1
    dt      r5
    bf      3b
    mov.l   .Ltp2, r4
    icbi    @r4                 /* V210PACK: the SH-4A's rule: after a write to the TLB's arrays an icbi (or rte) before the next address that goes through it */
    ldc     r7, sr
    rts
    nop
.Ltstep:   .word 0x100
    .balign 4
.Ltmask:   .long 0xFFFFF000
.Ltutlba:  .long 0xF6000000
.Ltitlba:  .long 0xF2000000
.Ltp2:     .long 0xA0000000
