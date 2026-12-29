/* V200KINFIX: after a USB session, before anything that runs from flash runs again (lib/usbflash.c).

   An add-in the loader runs from flash (one over 3.4 MiB) is still executing its file's own flash blocks while the computer
   has the storage. If CGOS.g3a was replaced, deleted or moved meanwhile, the next instruction fetched would be from
   whatever is there now. So the OS's popup is called from this small routine, copied to RAM and run uncached: when the
   popup returns it asks the OS for the file's blocks again, as the loader did (BFile_Block, a page at a time), compares
   them with the loader's page table, and a sample of every page with what it was. Anything different: the OS's own
   restart, never back into the add-in.

   Position-independent; calls nothing but the OS, by the addresses in the struct. GCC's output for this C
   (sh-elf-gcc -m4-nofpu -Os), kept as assembly so that no build option can put a call to the add-in's own code in it:

    typedef struct {
        int (*call)(int); int arg; int pages; uint32_t const *table; uint16_t const *path;
        int (*open)(uint16_t const *, int); int (*close)(int); int (*block)(int, int, void **); void (*restart)(void);
        uint32_t sum;
    } guard_t;
    static inline uint32_t sum(guard_t const *g)        // 16 words of every 4 KiB page, read past the cache
    {
        uint32_t h = 0;
        for(int i = 0; i < g->pages; i++) {
            uint32_t const volatile *p = (void *)((g->table[i] & 0x1FFFF000) | 0xA0000000);
            for(int k = 0; k < 1024; k += 64) h = rotl(h, 1) + p[k];
        }
        return h;
    }
    int cg_usbguard(guard_t *g)
    {
        if(!g->call) { g->sum = sum(g); return 0; }     // before the session
        int r = g->call(g->arg);
        int fd = g->open(g->path, 1), ok = fd >= 0;
        for(int i = 0; ok && i < g->pages; i++) {
            void *p;                                    // (the code starts at 0x7000 in a .g3a)
            if(g->block(fd, 0x7000 + (i << 12), &p) < 0 || ((p ^ g->table[i]) & 0x1FFFF000)) ok = 0;
        }
        if(fd >= 0) g->close(fd);
        if(!ok || sum(g) != g->sum) {
            *(uint32_t volatile *)0xFD8017C4 = 1;       // "a restart": without it the OS opens on its first-use setup
            g->restart();
        }
        return r;
    } */

	.section .rodata.cg_usbguard, "a"
	.balign 4
	.global _cg_usbguard_code
	.global _cg_usbguard_end
_cg_usbguard_code:
	mov.l	r8,@-r15
	mov	r4,r8
	mov.l	r9,@-r15
	mov.l	r10,@-r15
	mov.l	r11,@-r15
	mov.l	r12,@-r15
	sts.l	pr,@-r15
	mov.l	@r4,r0
	tst	r0,r0
	bf.s	.L2
	add	#-4,r15
	mov.l	@(8,r4),r1
	mov	#0,r7
	mov.l	.L36,r5
	mov	#0,r2
	cmp/pz	r1
	mov	r1,r3
	mov.l	.L37,r4
	bt.s	.L3
	add	#1,r3
	bra	.L3
	mov	#1,r3
.L5:
	mov.l	@(12,r8),r1
	mov	r7,r0
	shll2	r0
	mov.l	@(r0,r1),r1
	mov	#16,r6
	and	r5,r1
	or	r4,r1
.L4:
	mov.l	@r1,r0
	rotl	r2
	dt	r6
	add	r0,r2
	mov.w	.L38,r0
	bf.s	.L4
	add	r0,r1
	add	#1,r7
.L3:
	dt	r3
	bf.s	.L5
	mov	#0,r9
	bra	.L1
	mov.l	r2,@(36,r8)
.L2:
	mov.l	@(4,r4),r4
	jsr	@r0
	mov	#0,r11
	mov	r0,r9
	mov.l	@(20,r8),r0
	mov.l	@(16,r8),r4
	jsr	@r0
	mov	#1,r5
	cmp/pz	r0
	mov	r0,r10
	bra	.L7
	movt	r12
.L10:
	mov.l	@(28,r8),r0
	mov	#12,r1
	mov.w	.L34,r2
	shld	r1,r5
	mov	r15,r6
	add	r2,r5
	jsr	@r0
	mov	r10,r4
	cmp/pz	r0
	bf.s	.L9
	mov	r11,r0
	mov.l	@(12,r8),r2
	shll2	r0
	mov.l	@r15,r1
	mov.l	@(r0,r2),r2
	add	#1,r11
	mov.l	.L36,r6
	xor	r2,r1
	tst	r6,r1
	movt	r12
.L7:
	bf	.L9
	mov.l	@(8,r8),r1
	cmp/gt	r11,r1
	bt.s	.L10
	mov	r11,r5
	bra	.L30
	cmp/pz	r10
.L17:
	mov.l	@(24,r8),r0
	jsr	@r0
	mov	r10,r4
	tst	r12,r12
	bt	.L12
	mov.l	@(8,r8),r1
.L42:
	mov	#0,r7
	mov.l	.L36,r5
	mov	#0,r2
	cmp/pz	r1
	mov	r1,r3
	mov.l	.L37,r4
	bt.s	.L13
	add	#1,r3
	bra	.L13
	mov	#1,r3
.L15:
	mov.l	@(12,r8),r1
	mov	r7,r0
	shll2	r0
	mov.l	@(r0,r1),r1
	mov	#16,r6
	and	r5,r1
	or	r4,r1
.L14:
	mov.l	@r1,r0
	rotl	r2
	dt	r6
	add	r0,r2
	mov.w	.L38,r0
	bf.s	.L14
	add	r0,r1
	add	#1,r7
.L13:
	dt	r3
	bf	.L15
	mov.l	@(36,r8),r1
	cmp/eq	r2,r1
	bt	.L1
.L12:
	mov.l	@(32,r8),r1
.L41:
	mov.l	.L43,r0
	mov	#1,r2
	mov.l	r2,@r0
	jsr	@r1
	nop
	bra	.L40
	mov	r9,r0
.L9:
	cmp/pz	r10
	bt.s	.L17
	mov	#0,r12
	bra	.L41
	mov.l	@(32,r8),r1
.L30:
	bt	.L17
	bra	.L42
	mov.l	@(8,r8),r1
.L1:
	mov	r9,r0
.L40:
	add	#4,r15
	lds.l	@r15+,pr
	mov.l	@r15+,r12
	mov.l	@r15+,r11
	mov.l	@r15+,r10
	mov.l	@r15+,r9
	rts	
	mov.l	@r15+,r8
	.align 1
.L38:
	.short	256
.L34:
	.short	28672
.L39:
	.align 2
.L36:
	.long	536866816
.L37:
	.long	-1610612736
.L43:
	.long	0xfd8017c4
	.balign 4
_cg_usbguard_end:
