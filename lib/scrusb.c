/* cg: Screen Receiver's end of the USB module: scrusb.h (V200CASIOLINK).

   Why not gint's driver: it is on the bus with a vendor, product and text of its own, leaves the drive class's requests ("how many
   drives", "from the beginning", a stopped pipe) without an answer, and starts again after every call of the OS. The registers are
   set in the order gint's driver sets them: that order is known to work on this calculator.

   Two pipes, each with a FIFO port of its own for good: 5 to the computer (2 KiB of the module's memory, sent when full or told),
   4 from it (one packet at a time). Everything happens in the interrupt, in pieces of 2 KiB at most. */
#include "scrusb.h"
#include <gint/clock.h>
#include <gint/cpu.h>
#include <gint/drivers.h>
#include <gint/intc.h>
#include <gint/mpu/usb.h>
#if __has_include(<gint/cu.h>)
#include <gint/cu.h>
#endif
#include "cg.h"

#define USB SH7305_USB
extern gint_driver_t drv_usb;                   /* gint */
/* gint's: bytes to a FIFO port, by words, what is left over in buf; and that written out */
void usb_pipe_write4(void const *data, int size, uint32_t volatile *buf, uint8_t volatile *buf_n, void volatile *fifo);
void usb_pipe_flush4(uint32_t buf, int n, void volatile *fifo);

enum { P_OUT = 4, P_IN = 5 };
enum { NAK, BUF, STALL };
#define IN_ROOM 2048
/* never for ever: an interrupt that waits stops the calculator */
#define UNTIL(cond) do { for(int _n = 20000; _n && !(cond); _n--) {} } while(0)

static scr_t *scr;
static fast_t *fast;                            /* our own program's, instead of it: no drive, no commands (scrfast.h) */
static bool idle;                               /* it: nothing is on its way out */
static enum { COMMAND, FROM, TO, STATUS } step;
static scr_cmd_t cmd;
static uint32_t at;                             /* bytes of it done */
static bool ended;                              /* an empty packet has said: that was all */
static bool configured;
static int packet;                              /* 512, 64 on a slow bus */
static volatile bool moved;
static uint16_t inten;

//--- To the computer -------------------------------------------------------------------

static void put(void volatile *fifo, uint8_t const *p, int n)
{
    uint32_t volatile left = 0;
    uint8_t volatile left_n = 0;
    if(p) usb_pipe_write4(p, n, &left, &left_n, fifo);
    else {
        for(int i = 0; i < n >> 2; i++) *(uint32_t volatile *)fifo = 0;
        left_n = n & 3;
    }
    if(left_n) usb_pipe_flush4(left, left_n, fifo);
}

/* n bytes, IN_ROOM at most; a full room goes by itself, less has to be told */
static void send(uint8_t const *p, int n)
{
    UNTIL(USB.D0FIFOCTR.FRDY);
    if(n) put(&USB.D0FIFO, p, n);
    if(n < IN_ROOM) USB.D0FIFOCTR.word = 0x8000;
}

static void send_status(void)
{
    static uint8_t csw[16] __attribute__((aligned(4)));
    scr_status(&cmd, at, csw);
    step = STATUS;
    send(csw, 13);
}

static void fast_go(void)
{
    uint8_t const *p;
    int n = configured && idle ? fast_next(fast, IN_ROOM, &p) : 0;
    if(!n) return;
    idle = false;
    send(p, n);
}

/* the room is empty: the next piece */
static void next(void)
{
    if(fast) { idle = true; fast_go(); return; }
    if(step == STATUS) step = COMMAND;
    if(step != TO) return;
    int n = (int)(cmd.n - at);
    if(n) {
        if(n > IN_ROOM) n = IN_ROOM;
        uint8_t const *p = cmd.data ? cmd.data + at : NULL;
        at += (uint32_t)n;
        send(p, n);
        return;
    }
    if(at < cmd.len && !(at % (uint32_t)packet) && !ended) {
        ended = true;
        send(NULL, 0);
        return;
    }
    if(cmd.vendor) scr_taken(scr, at, cg_ms());
    send_status();
}

//--- From it ---------------------------------------------------------------------------

static void stop_pipes(void)
{
    USB.PIPECTR[P_IN - 1].PID = STALL;
    USB.PIPECTR[P_OUT - 1].PID = STALL;
}

static void got(uint8_t const *p, int n)
{
    if(fast) { fast_given(fast, p, n); fast_go(); return; }
    if(step == FROM) {
        uint32_t left = cmd.len - at;
        if((uint32_t)n > left) n = (int)left;
        if(cmd.vendor) scr_given(scr, p, (uint32_t)n, cg_ms());
        at += (uint32_t)n;
        if(n < packet || at == cmd.len) send_status();
        return;
    }
    if(!scr_command(scr, p, n, cg_ms(), &cmd)) {        /* not a command: until the computer starts from the beginning */
        stop_pipes();
        return;
    }
    at = 0;
    ended = false;
    step = !cmd.len ? STATUS : cmd.in ? TO : FROM;
    if(step == STATUS) send_status();
    else if(step == TO) next();
}

static void receive(void)
{
    static uint32_t in[512 / 4];
    USB.PIPECTR[P_OUT - 1].PID = NAK;
    UNTIL(!USB.PIPECTR[P_OUT - 1].PBUSY);
    UNTIL(USB.D1FIFOCTR.FRDY);
    int n = USB.D1FIFOCTR.DTLN;
    if(n > (int)sizeof in) n = sizeof in;
    for(int i = 0; i < (n + 3) >> 2; i++) in[i] = USB.D1FIFO;
    USB.D1FIFOCTR.word = 0x4000;
    USB.PIPECTR[P_OUT - 1].PID = BUF;
    got((uint8_t const *)in, n);
}

//--- Set up ----------------------------------------------------------------------------

static void pipe_restart(int p)
{
    USB.PIPECTR[p - 1].PID = NAK;
    UNTIL(!USB.PIPECTR[p - 1].PBUSY);
    USB.PIPECTR[p - 1].ACLRM = 1;
    USB.PIPECTR[p - 1].ACLRM = 0;
    USB.PIPECTR[p - 1].SQCLR = 1;
    UNTIL(!USB.PIPECTR[p - 1].SQMON);
}

static void pipe_set(int p, uint16_t cfg, uint16_t buf)
{
    pipe_restart(p);
    USB.PIPESEL.word = (uint16_t)p;
    USB.PIPECFG.word = cfg;
    USB.PIPEBUF.word = buf;
    USB.PIPEMAXP.word = (uint16_t)packet;
    USB.PIPEPERI.word = 0;
}

static void ports_off(void)
{
    USB.D0FIFOSEL.word = 0;
    USB.D1FIFOSEL.word = 0;
    UNTIL(!USB.D0FIFOSEL.CURPIPE && !USB.D1FIFOSEL.CURPIPE);
}

/* The computer has chosen the configuration */
static void set_up(void)
{
    packet = USB.DVSTCTR.RHST == 3 ? 512 : 64;
    USB.PIPECTR[P_IN - 1].PID = NAK;
    USB.PIPECTR[P_OUT - 1].PID = NAK;
    ports_off();
    /* bulk; pipe 5: to the computer, end point 2, 2 KiB in one go, at block 8 of the module's memory; 4: end point 1, 512 */
    pipe_set(P_IN, 0x4112, (IN_ROOM / 64 - 1) << 10 | 8);
    pipe_set(P_OUT, 0x4001, (512 / 64 - 1) << 10 | (8 + IN_ROOM / 64));
    USB.D0FIFOSEL.word = 0x0900 | P_IN;         /* by 32 bits, the first byte on top */
    USB.D1FIFOSEL.word = 0x0900 | P_OUT;
    UNTIL(USB.D0FIFOSEL.CURPIPE == P_IN && USB.D1FIFOSEL.CURPIPE == P_OUT);
    USB.BRDYSTS = 0;
    USB.BEMPSTS = 0;
    USB.BRDYENB = 1 << P_OUT;
    USB.BEMPENB = 1 << P_IN;
    step = COMMAND;
    idle = configured = true;
    if(fast) fast_reset(fast);
    else scr_configured(scr, cg_ms());
    USB.PIPECTR[P_IN - 1].PID = BUF;
    USB.PIPECTR[P_OUT - 1].PID = BUF;
}

static void gone(void)
{
    configured = false;
    if(fast) fast_reset(fast);
    else scr_gone(scr);
}

/* A stopped pipe goes on */
static void pipe_go(int p)
{
    if(!configured) return;
    USB.PIPECTR[p - 1].PID = NAK;
    UNTIL(!USB.PIPECTR[p - 1].PBUSY);
    USB.PIPECTR[p - 1].SQCLR = 1;
    USB.PIPECTR[p - 1].PID = BUF;
}

/* One flag, and only that one: a 1 written changes nothing. (A bit field would write the others as they were a moment ago) */
static void clear(uint16_t bit)
{
    USB.INTSTS0.word = (uint16_t)~bit;
    UNTIL(!(USB.INTSTS0.word & bit));
}

static void control(void)
{
    int req, type, val, ind, len;
    uint8_t ans[64] __attribute__((aligned(4))) = { 0 };
    int n = -1;                                 /* no such request */
    /* The registers have the last request that came. One that comes meanwhile sets both flags again, so with CTRT set they are read again, here:
       its interrupt can't be left to it, because VALID, by which that knows a request, may just have been cleared. (Left to it, each request
       right after another was lost, and the computer never got through: a real calculator, 27 Dec) */
    for(int again = 8; again; again--) {
        if(USB.INTSTS0.CTRT) clear(0x0800);
        req = USB.USBREQ.BREQUEST, type = USB.USBREQ.BMREQUEST;
        val = USB.USBVAL.word, ind = USB.USBINDX.word, len = USB.USBLENG.word;
        USB.INTSTS0.word = (uint16_t)~0x0008;
        UNTIL(!USB.INTSTS0.VALID || USB.INTSTS0.CTRT);
        if(!USB.INTSTS0.CTRT) break;
    }
    if(type == 0x80 && req == 6) { n = (fast ? fast_descriptor : scr_descriptor)(val >> 8, val & 0xff, USB.DVSTCTR.RHST == 3, ans); if(!n) n = -1; }
    else if(type == 0x80 && req == 8) { ans[0] = configured; n = 1; }
    else if(type == 0x80 && req == 0) { ans[0] = 1; n = 2; }
    else if(type == 0x81 && req == 0) n = 2;
    else if(type == 0x81 && req == 10) n = 1;
    else if(type == 0x82 && req == 0) {
        if(configured && (ind & 0x7f) >= 1 && (ind & 0x7f) <= 2)
            ans[0] = USB.PIPECTR[((ind & 0x7f) == 1 ? P_OUT : P_IN) - 1].PID >= STALL;
        n = 2;
    }
    else if(type == 0xA1 && req == 0xFE && !fast) n = 1;                     /* how many drives: the last one's number, 0 */
    else if(type == 0x00 && req == 9 && val <= 1) {
        if(!val) gone();
        else if(configured) set_up();                               /* (the first time: with the module's own word of it) */
        n = 0;
    }
    else if(type == 0x01 && req == 11 && !val) n = 0;
    else if(type == 0x02 && req == 1 && !val) { pipe_go((ind & 0x7f) == 1 ? P_OUT : P_IN); n = 0; }
    else if(type == 0x02 && req == 3 && !val && configured) { USB.PIPECTR[((ind & 0x7f) == 1 ? P_OUT : P_IN) - 1].PID = STALL; n = 0; }
    else if(type == 0x21 && req == 0xFF && !fast) { step = COMMAND; if(configured) { USB.D0FIFOCTR.word = 0x4000; USB.D1FIFOCTR.word = 0x4000; } n = 0; }
    if(n < 0) { USB.DCPCTR.PID = STALL; return; }
    if(type & 0x80) {
        if(n > len) n = len;
        USB.CFIFOSEL.word = 0x0920;
        UNTIL(USB.CFIFOSEL.ISEL);
        for(int i = 0; i < 50 && !USB.CFIFOCTR.FRDY; i++) {}
        if(!USB.CFIFOCTR.FRDY) {                /* an answer that was never fetched. Only then: gint's driver never clears it */
            USB.CFIFOCTR.word = 0x4000;
            UNTIL(USB.CFIFOCTR.FRDY);
        }
        if(n) put(&USB.CFIFO, ans, n);
        USB.CFIFOCTR.word = 0x8000;
    }
    if(USB.INTSTS0.VALID) return;               /* (V200REAL: another came meanwhile) */
    USB.DCPCTR.PID = BUF;
    USB.DCPCTR.CCPL = 1;
}

//--- The interrupt ---------------------------------------------------------------------

static void interrupt(void)
{
    uint16_t pipe = USB.PIPESEL.word;
    if(USB.INTSTS0.VBINT) { clear(0x8000); moved = true; }
    else if(USB.INTSTS0.CTRT) { clear(0x0800); if(USB.INTSTS0.VALID) control(); }
    else if(USB.INTSTS0.DVST) {
        clear(0x1000);
        int q = USB.INTSTS0.DVSQ;
        if(q == 3 && !configured) set_up();
        else if(q == 1) { step = COMMAND; gone(); }      /* a reset */
    }
    else if(USB.INTSTS0.BEMP) {
        uint16_t s = USB.BEMPSTS & USB.BEMPENB;
        USB.BEMPSTS = 0;
        if(s >> P_IN & 1) next();
    }
    else if(USB.INTSTS0.BRDY) {
        uint16_t s = USB.BRDYSTS & USB.BRDYENB;
        USB.BRDYSTS = 0;
        if(s >> P_OUT & 1) receive();
    }
    USB.PIPESEL.word = pipe;
}

//--- cable.c's -------------------------------------------------------------------------

/* gint puts the module's registers away before every call of the OS and back after it, and the pipes come out empty: to a computer,
   a new device each time. "Shared" leaves the module alone: Casio's code does not touch it unless a session of its own is asked for */
static void alone(bool on)
{
    uint8_t *f = &gint_driver_flags[&drv_usb - gint_drivers];
    if(on) *f |= GINT_DRV_SHARED | GINT_DRV_FOREIGN_POWERED;
    else *f &= (uint8_t)~(GINT_DRV_SHARED | GINT_DRV_FOREIGN_POWERED);
}

void scr_usb_open(scr_t *s, fast_t *f)
{
    scr = s;
    fast = f;
    step = COMMAND;
    configured = moved = false;
    packet = 512;
    if(!drv_usb.hpowered()) drv_usb.hpoweron();
    USB.SYSCFG.SCKE = 1;
    for(int i = 0; i < 10; i++) __asm__ volatile("nop");
    USB.BUSWAIT.word = 5;
    USB.REG_C2 = 0x0020;
    USB.SYSCFG.DPRPU = 0;
    USB.SYSCFG.DRPD = 0;
    USB.SYSCFG.DCFM = 0;
    USB.SYSCFG.USBE = 0;
    USB.SYSCFG.HSE = 1;
    USB.SYSCFG.USBE = 1;
    for(int p = 1; p <= 9; p++) USB.PIPECTR[p - 1].PID = NAK;
    ports_off();
    USB.DCPCTR.PID = NAK;
    USB.DCPCFG.word = 0;
    USB.DCPMAXP.word = 64;
    USB.SOFCFG.enable = 1;
    USB.CFIFOSEL.word = 0x0900;
    USB.INTENB0.word = 0x9D00;                  /* the plug, the bus, a request, sent, received */
    USB.INTENB1.word = 0;
    USB.BRDYENB = USB.NRDYENB = USB.BEMPENB = 0;
    USB.BRDYSTS = 0;
    USB.NRDYSTS = 0;
    USB.BEMPSTS = 0;
    intc_handler_function(0xA20, GINT_CALL(interrupt));
#if defined(GINT_CU) && GINT_CU >= 1
    cu_cache_flush();                           /* (V200REAL: it was written as data, and is run) */
#endif
    intc_priority(INTC_USB, 8);
    alone(true);
    USB.SYSCFG.DPRPU = 1;
    (void)USB.SYSSTS.LNST;                      /* (to be read after it) */
}

void scr_usb_close(void)
{
    intc_priority(INTC_USB, 0);
    USB.INTENB0.word = 0;
    USB.BRDYENB = 0;
    USB.BEMPENB = 0;
    ports_off();
    USB.SYSCFG.DPRPU = 0;
    USB.SYSCFG.USBE = 0;
    configured = false;
    alone(false);
    drv_usb.hpoweroff();
}

void scr_usb_hold(bool on)
{
    if(on) { inten = USB.INTENB0.word; USB.INTENB0.word = 0; }
    else USB.INTENB0.word = inten;
}

void scr_usb_go(void) { if(fast) fast_go(); }

bool scr_usb_plug_moved(void)
{
    bool m = moved;
    moved = false;
    return m;
}

void scr_usb_lock(void) { cpu_atomic_start(); }
void scr_usb_unlock(void) { cpu_atomic_end(); }
