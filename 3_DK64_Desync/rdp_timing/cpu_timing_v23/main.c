/*
 * cpu_timing v23 - when an SP DMA transfer started by the CPU is over as the CPU sees it, and SP interrupts counted
 *
 * The RCP is idle, VI_CTRL = 0, the RSP halted.
 *   S lines  The CPU writes the length register, runs d instruction slots that touch nothing, and reads SP_STATUS
 *            once. d is searched (bisection, then every d around the edge) for the smallest one at which the read
 *            shows no DMA busy / full any more: the transfer's time as the CPU sees it, to one CPU cycle. Read and
 *            write, 8 to 4096 bytes, behind a transfer in the same 2 KiB row of RDRAM and behind one in another row.
 *            (v22 polled SP_STATUS in a loop: its values are steps of one poll, 14 ticks.)
 *   C lines  Loops of four instructions as in v20 / v22: a read of SP_STATUS, MI_INTR or uncached RDRAM with the
 *            next instruction using the value, the shape of a polling loop (v22's polls were 14 ticks apart on the
 *            console, 13.25 in the model).
 *   I lines  Loops of 256 rounds: a write to SP_STATUS that raises the SP interrupt and 3 to 63 nops. The handler at
 *            the exception vector clears the interrupt, counts itself in $at and returns. Ticks and the count; the
 *            same loops with a write that raises nothing as their base. (v22's handler did not count.)
 * A "# start" line is written and the file saved before every case; the interrupt cases run last.
 *
 * The ROM is linked at 0x80600000 (n64_high.ld). Needs 8 MiB.
 * Results: sd:/rdp_timing/cpu_timing_v23_NNN.txt
 */
#include <libdragon.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <malloc.h>
#include <errno.h>
#include <sys/stat.h>

#define VERSION "23"      /* one place: the title, the header line and the name of the result file all use it */
#define RUNS 3
#define N_EV 256
#define REG(a) (*(volatile uint32_t *)(a))
#define HW_VI_BASE      0xA4400000
#define HW_VI_CTRL      REG(0xA4400000)
#define HW_SP_STATUS    REG(0xA4040010)
#define GAME_VI_CTRL    0x00003012u         /* Beetle Adventure Racing (J): 16 bpp, AA + resample, divot */
#define GAME_VI_XSCALE  0x00000200u

static char outbuf[131072]; static size_t outlen;
static void tprintf(const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    outlen += vsnprintf(outbuf + outlen, sizeof outbuf - outlen, fmt, ap);
    va_end(ap);
}
static void show(const char *fmt, ...)
{
    char buf[256]; va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
    printf("%s", buf); console_render();
}

/* ---- VI ----------------------------------------------------------------------------------------------- */
static uint32_t vi_console_regs[14];
static uint16_t *status_fb;
static int vi_running;
static void vi_save_console(void) { for (int r = 0; r < 14; r++) vi_console_regs[r] = REG(HW_VI_BASE + r * 4); }
static inline uint32_t vi_line(void) { return REG(HW_VI_BASE + 0x10) & 0x3FE; }
static void __attribute__((noinline)) vi_wait_line(uint32_t line)                 /* at most 2 VI */
{
    uint32_t tw = get_ticks();
    while (vi_line() != (line & 0x3FE) && (uint32_t)(get_ticks() - tw) < 1562500u) {}
}
static void vi_log_regs(const char *what)
{
    tprintf("# VI %s:", what);
    for (int r = 0; r < 14; r++) tprintf(" %08lX", (unsigned long)REG(HW_VI_BASE + r * 4));
    tprintf("\n");
}
static void vi_switch_on(void)                          /* once, during the blanking: the console's timings, the game's mode */
{
    vi_wait_line(516);
    for (int r = 1; r < 14; r++) if (r != 4) REG(HW_VI_BASE + r * 4) = vi_console_regs[r];
    REG(HW_VI_BASE + 4 * 2) = 320;                      /* the status picture is 320 wide */
    REG(HW_VI_BASE + 4 * 12) = GAME_VI_XSCALE;
    REG(HW_VI_BASE + 4 * 1) = PhysicalAddr(status_fb);
    HW_VI_CTRL = GAME_VI_CTRL;
    REG(HW_VI_BASE + 4 * 1) = PhysicalAddr(status_fb);
    vi_running = 1;
}
static void status_fill(int bars, uint16_t color)       /* 32 pixels from the left edge, 24 lines from the top (overscan) */
{
    for (int i = 0; i < 320 * 240; i++) status_fb[i] = 0x0001;
    for (int b = 0; b < bars && b < 110; b++)
        for (int y = 24 + (b / 10) * 18; y < 24 + (b / 10) * 18 + 13; y++)
            for (int x = 32 + (b % 10) * 26; x < 32 + (b % 10) * 26 + 20; x++) status_fb[y * 320 + x] = color;
}
/* the probe of the task_timing ROMs: 4096 dependent line fills through 64 KiB (93.2k ticks with the VI off) */
static uint32_t *chasebuf;
static void build_chase(void)
{
    uint32_t n = 4096, idx = 0;
    for (uint32_t i = 0; i < n; i++) { uint32_t next = (idx + 1657) % n; chasebuf[idx * 4] = (uint32_t)(uintptr_t)&chasebuf[next * 4]; idx = next; }
}
static inline uint32_t *chase16(uint32_t *p) { for (int i = 0; i < 16; i++) p = (uint32_t *)(uintptr_t)*(volatile uint32_t *)p; return p; }
static uint32_t __attribute__((noinline)) vi_probe(void)
{
    uint32_t *p = chasebuf;
    data_cache_hit_writeback_invalidate(chasebuf, 65536);
    uint32_t t0 = get_ticks();
    for (int i = 0; i < 256; i++) p = chase16(p);
    uint32_t t = get_ticks() - t0;
    data_cache_hit_writeback_invalidate(chasebuf, 65536);
    return t;
}

/* ---- generated code ----------------------------------------------------------------------------------- */
enum { R_V0 = 2, R_V1 = 3, R_A0 = 4, R_A1 = 5, R_A2 = 6, R_A3 = 7, R_T0 = 8, R_T1 = 9, R_T2 = 10, R_T3 = 11, R_T4 = 12, R_T5 = 13, R_T6 = 14, R_T7 = 15, R_T8 = 24, R_T9 = 25, R_RA = 31 };
static uint32_t codearea[8192] __attribute__((aligned(16384)));
static uint32_t code_at;
static uint64_t scratch[8] __attribute__((aligned(32)));          /* the line the loops load from and store to */
static volatile uint32_t *cw;
static void E(uint32_t w) { *cw++ = w; }
static void e_li(int r, uint32_t v) { E(0x3C000000u | (uint32_t)r << 16 | (v >> 16)); E(0x34000000u | (uint32_t)r << 21 | (uint32_t)r << 16 | (v & 0xFFFF)); }
static void e_rrr(int rd, int rs, int rt, uint32_t fn) { E((uint32_t)rs << 21 | (uint32_t)rt << 16 | (uint32_t)rd << 11 | fn); }
static void e_pad(void) { while (((uintptr_t)cw) & 31) E(0); }
#define OP_ADDU 0x21
#define OP_SUBU 0x23
typedef uint32_t (*timed_fn)(uint32_t n);
#define X_JAL 0xFFFFFFF1u     /* jal sub (sub: jr ra; nop, behind the loop) */
#define X_J   0xFFFFFFF2u     /* j to the fourth word of the body */
/* Registers the bodies use: a1 = the cached line, a2 = 0xA0400000 (uncached RDRAM), a3 = 0xA4300000 (MI), t6 =
   0xA4040000 (SP), t0 = 0x12345678, t1 = 0x35, t4 = Status, t3 = FCR31, t8 = the fourth word of the body, t9 = sub,
   f2 / f4 loaded from the line. n in a0; returns the Count ticks of the loop. */
static uint32_t mi_restore = 1;
static timed_fn gen_iloop(const uint32_t *body, int words, uint32_t t6base, int irq)
{
    cw = (volatile uint32_t *)(code_at | 0xA0000000u);
    e_rrr(R_T5, R_RA, 0, OP_ADDU);
    e_rrr(R_V1, R_A0, 0, OP_ADDU);
    e_li(R_A1, (uint32_t)(uintptr_t)scratch); e_li(R_A2, 0xA0400000u); e_li(R_A3, 0xA4300000u); e_li(R_T6, t6base ? t6base : 0xA4040000u);
    e_li(R_T0, 0x12345678u); e_li(R_T1, 0x35u);
    E(0x40000000u | R_T4 << 16 | 12 << 11);                      /* mfc0 t4, Status */
    E(0x44400000u | R_T3 << 16 | 31 << 11);                      /* cfc1 t3, $31 */
    E(0xD4000000u | R_A1 << 21 | 2 << 16 | 0);                   /* ldc1 f2, 0(a1) */
    E(0xD4000000u | R_A1 << 21 | 4 << 16 | 8);                   /* ldc1 f4, 8(a1) */
    volatile uint32_t *fix8 = cw; e_li(R_T8, 0);
    volatile uint32_t *fix9 = cw; e_li(R_T9, 0);
    if (irq) E(0x00000821u);                                    /* addu at, zero, zero: the handler counts itself in $at */
    if (irq == 2) E(0x24000000u | R_T9 << 16 | 8);              /* t9 = 8: the value that clears the SP interrupt */
    if (irq == 1)
    {
        E(0x24000000u | R_T8 << 16 | 0x10);                      /* t8 = 0x10: the value that sets the SP interrupt */
        E(0x24000000u | R_T2 << 16 | 0x106); E(0xAC000000u | R_A3 << 21 | R_T2 << 16 | 0xC);     /* MI_MASK: set SP, clear SI and PI (libdragon has them on) */
        E(0x34000000u | R_T4 << 21 | R_T2 << 16 | 0xFF01); E(0x38000000u | R_T2 << 21 | R_T2 << 16 | 0xFB00);   /* Status: IM2 and IE only */
        E(0x40800000u | R_T2 << 16 | 12 << 11); E(0);
    }
    e_pad();
    E(0x40000000u | R_T7 << 16 | 9 << 11);                       /* mfc0 t7, Count */
    volatile uint32_t *loop = cw;
    for (int i = 0; i < words; i++) E(body[i]);
    E(0x24000000u | R_V1 << 21 | R_V1 << 16 | 0xFFFF);
    { int32_t off = (int32_t)(loop - (cw + 1)); E(0x14000000u | R_V1 << 21 | ((uint32_t)off & 0xFFFF)); }
    E(0);
    E(0x40000000u | R_V0 << 16 | 9 << 11);
    if (irq) E(0xAC000000u | R_A1 << 21 | 1 << 16 | 56);         /* sw at, 56(a1): the count, behind the timed part */
    if (irq == 1)
    {
        E(0x40800000u | R_T4 << 16 | 12 << 11); E(0);            /* Status as it was */
        E(0x24000000u | R_T2 << 16 | mi_restore); E(0xAC000000u | R_A3 << 21 | R_T2 << 16 | 0xC);     /* MI_MASK: clear SP, SI and PI as they were */
    }
    E((uint32_t)R_T5 << 21 | 0x08);                              /* jr t5 */
    e_rrr(R_V0, R_V0, R_T7, OP_SUBU);
    volatile uint32_t *sub = cw;
    E((uint32_t)R_RA << 21 | 0x08); E(0);                        /* sub: jr ra; nop */
    uint32_t a_sub = ((uint32_t)(uintptr_t)sub & 0x1FFFFFFFu) | 0x80000000u, a_t8 = ((uint32_t)(uintptr_t)(loop + 3) & 0x1FFFFFFFu) | 0x80000000u;
    fix8[0] |= a_t8 >> 16; fix8[1] |= a_t8 & 0xFFFF; fix9[0] |= a_sub >> 16; fix9[1] |= a_sub & 0xFFFF;
    for (int i = 0; i < words; i++)
    {
        if (body[i] == X_JAL) loop[i] = 0x0C000000u | ((a_sub & 0x0FFFFFFFu) >> 2);
        if (body[i] == X_J)   loop[i] = 0x08000000u | ((a_t8 & 0x0FFFFFFFu) >> 2);
    }
    return (timed_fn)(uintptr_t)code_at;
}

/* ---- cache states ------------------------------------------------------------------------------------- */
enum { P_KEEP, P_INV, P_DIRTY };
/* victims: the 512 lines of the data cache made dirty with lines of 'vbase' (seq: 8 KiB in a row; scatter: one line per
   cache index, 8 KiB steps apart over 256 KiB, so that consecutive victims lie in different 2 KiB rows) */
static void __attribute__((noinline)) prep(int dstate, uint32_t vbase, int scatter, int iinv)
{
    if (dstate != P_KEEP) for (uint32_t a = 0x80000000u; a < 0x80002000u; a += 16) __asm__ volatile ("cache 0x01, 0(%0)" : : "r"(a));   /* Index_Writeback_Invalidate_D */
    if (dstate == P_DIRTY) for (uint32_t k = 0; k < 512; k++) *(volatile uint32_t *)(0x80000000u + vbase + k * 16 + (scatter ? ((k * 37) & 31) * 8192 : 0)) = k;
    if (iinv) for (uint32_t a = 0x80000000u; a < 0x80004000u; a += 32) __asm__ volatile ("cache 0x00, 0(%0)" : : "r"(a));              /* Index_Invalidate_I */
}

/* ---- cases -------------------------------------------------------------------------------------------- */
#define I_(op, rs, rt, imm) ((uint32_t)(op) << 26 | (uint32_t)(rs) << 21 | (uint32_t)(rt) << 16 | ((uint32_t)(imm) & 0xFFFF))
#define R_(rs, rt, rd, sa, fn) ((uint32_t)(rs) << 21 | (uint32_t)(rt) << 16 | (uint32_t)(rd) << 11 | (uint32_t)(sa) << 6 | (uint32_t)(fn))
#define NOP 0u
#define A1 5
#define A2 6
#define A3 7
#define T0 8
#define T1 9
#define T2 10
#define T3 11
#define T4 12
#define T6 14
#define T8 24
#define T9 25
#define LD_(op, off)  I_(op, A1, T2, off)      /* load into t2 from the cached line */
#define ST_(op, off)  I_(op, A1, T0, off)      /* store t0 to the cached line */
#define ADDU_T3 R_(T2, T2, T3, 0, 0x21)        /* addu t3, t2, t2 */
#define MFC0(r) (0x40000000u | T2 << 16 | (uint32_t)(r) << 11)
#define MTC0(t, r) (0x40800000u | (uint32_t)(t) << 16 | (uint32_t)(r) << 11)
#define X4(w) { w, w, w, w }
#define X2(a, b) { a, b, a, b }
#define W3(w) { w, NOP, NOP, NOP }
#define LW(rt, off)   I_(0x23, A1, rt, off)
#define LD(rt, off)   I_(0x37, A1, rt, off)
#define SW(rt, off)   I_(0x2B, A1, rt, off)
#define SD(rt, off)   I_(0x3F, A1, rt, off)
#define CACHE(op, off) I_(0x2F, A1, op, off)
#define SYSCALL 0x0000000Cu
#define BREAK   0x0000000Du
#define ERET    0x42000018u
#define K0 26
#define K1 27
enum { V_NONE, V_SYS, V_IRQ, V_IRQH };
typedef struct { const char *name, *base; uint32_t body[4]; uint32_t t6base; int vec; const char *what; } case_t;
static const case_t cases[] = {
    { "nop4",        "",     X4(NOP), 0, 0,                                       "four nops (the loop itself)" },
#define LWSP(rt) I_(0x23, 14, rt, 0x10)          /* lw rt, SP_STATUS (t6 = 0xA4040000) */
#define USE_T2   I_(0x0C, T2, T3, 0x1C)          /* andi t3, t2, 0x1c */
    { "lw_use",      "nop4", { LW(T2, 0), USE_T2, NOP, NOP }, 0, 0,                "lw t2 (cached); andi t3, t2, 0x1c (v22: +1)" },
    { "r_sp",        "nop4", { LWSP(T2), NOP, NOP, NOP }, 0, 0,                    "lw t2, SP_STATUS (v22: 21.5)" },
    { "r_sp_use",    "nop4", { LWSP(T2), USE_T2, NOP, NOP }, 0, 0,                 "lw t2, SP_STATUS; andi t3, t2, 0x1c" },
    { "r_sp_poll",   "nop4", { LWSP(T2), USE_T2, I_(0x05, T3, T3, 1), NOP }, 0, 0, "lw t2, SP_STATUS; andi t3, t2, 0x1c; bne t3, t3 (never taken); nop - a poll" },
    { "r_sp_poll2",  "nop4", { LWSP(T2), USE_T2, LWSP(T2), USE_T2 }, 0, 0,         "lw; andi; lw; andi - two reads four instructions apart" },
    { "r_sp_x2",     "nop4", { LWSP(T2), LWSP(T3), NOP, NOP }, 0, 0,               "lw t2, SP_STATUS; lw t3, SP_STATUS" },
    { "r_sp_x2n",    "nop4", { LWSP(T2), NOP, LWSP(T3), NOP }, 0, 0,               "lw t2, SP_STATUS; nop; lw t3, SP_STATUS; nop" },
    { "r_mi",        "nop4", { I_(0x23, A3, T2, 8), NOP, NOP, NOP }, 0, 0,         "lw t2, MI_INTR (v22: 11.0)" },
    { "r_mi_use",    "nop4", { I_(0x23, A3, T2, 8), USE_T2, NOP, NOP }, 0, 0,      "lw t2, MI_INTR; andi t3, t2, 0x1c" },
    { "uc_lw",       "nop4", { I_(0x23, A2, T2, 0), NOP, NOP, NOP }, 0, 0,         "lw t2 from uncached RDRAM (v20: 32.5)" },
    { "uc_lw_use",   "nop4", { I_(0x23, A2, T2, 0), USE_T2, NOP, NOP }, 0, 0,      "lw t2 from uncached RDRAM; andi t3, t2, 0x1c" },
};
#define N_CASES ((int)(sizeof cases / sizeof cases[0]))

/* our own code at the general exception vector, for the cases that take an exception a round */
static uint32_t vec_saved[32];
static int handler_slots = 12;
static void vec_install(int kind)
{
    volatile uint32_t *v = (volatile uint32_t *)0xA0000180; int n = 0;
    for (int i = 0; i < 32; i++) vec_saved[i] = v[i];
    if (kind == V_SYS)
    {
        v[n++] = 0x40000000u | K0 << 16 | 14 << 11;              /* mfc0 k0, EPC */
        v[n++] = I_(0x09, K0, K0, 4);                            /* addiu k0, k0, 4 */
        v[n++] = 0x40800000u | K0 << 16 | 14 << 11;              /* mtc0 k0, EPC */
        for (int i = 0; i < 4; i++) v[n++] = NOP;                /* v21 had one nop here and stopped on the console (not confirmed to be why) */
        v[n++] = ERET;
    }
    else
    {
        v[n++] = 0x3C000000u | K0 << 16 | 0xA404;                /* lui k0, 0xA404 */
        v[n++] = I_(0x09, 0, K1, 8);                             /* addiu k1, zero, 8 */
        v[n++] = I_(0x2B, K0, K1, 0x10);                         /* sw k1, SP_STATUS: clear the SP interrupt */
        v[n++] = I_(0x09, 1, 1, 1);                              /* addiu at, at, 1: count */
        for (int i = 1; i < handler_slots; i++) v[n++] = NOP;    /* 12 slots: the write has left before the eret */
        v[n++] = ERET;
    }
    while (n < 32) v[n++] = NOP;
}
static void vec_restore(void) { volatile uint32_t *v = (volatile uint32_t *)0xA0000180; for (int i = 0; i < 32; i++) v[i] = vec_saved[i]; }

static int save_to_sd(void);
static void __attribute__((noinline)) run_case(const case_t *c)
{
    tprintf("# start %s\n", c->name);
    enable_interrupts(); save_to_sd(); disable_interrupts();   /* the VI is off and its interrupt masked; libdragon's own vector is in place */
    uint32_t t[RUNS];
    prep(P_INV, 0, 0, 0);
    { uint32_t m = REG(0xA430000C); mi_restore = 1 | (m & 0x02 ? 0x8 : 0x4) | (m & 0x10 ? 0x200 : 0x100); }
    timed_fn fn = gen_iloop(c->body, 4, c->t6base, c->vec == V_IRQ ? 1 : c->vec == V_IRQH ? 2 : 0);
    int own = c->vec == V_SYS || c->vec == V_IRQ;
    if (own) vec_install(c->vec);
    prep(P_INV, 0, 0, 1);
    for (int r = 0; r < RUNS; r++) { fn(2); t[r] = fn(N_EV); }
    if (own) { vec_restore(); prep(P_INV, 0, 0, 1); }
    for (int r = 0; r < RUNS; r++) tprintf("C\tvi_off\t%s\t%d\t%lu\n", c->name, r, (unsigned long)t[r]);
}

/* ---- interrupts, counted ------------------------------------------------------------------------------ */
static void __attribute__((noinline)) run_irq(const char *name, int nops, int slots, int raise)
{
    static uint32_t body[64];
    tprintf("# start %s\n", name);
    enable_interrupts(); save_to_sd(); disable_interrupts();
    uint32_t t[RUNS], cnt[RUNS];
    body[0] = I_(0x2B, 14, raise ? T8 : T9, 0x10);              /* sw 0x10 (raise) or 8 (clear), SP_STATUS */
    for (int i = 1; i <= nops; i++) body[i] = NOP;
    prep(P_INV, 0, 0, 0);
    { uint32_t m = REG(0xA430000C); mi_restore = 1 | (m & 0x02 ? 0x8 : 0x4) | (m & 0x10 ? 0x200 : 0x100); }
    timed_fn fn = gen_iloop(body, nops + 1, 0xA4040000u, raise ? 1 : 2);
    handler_slots = slots;
    if (raise) vec_install(V_IRQ);
    prep(P_INV, 0, 0, 1);
    for (int r = 0; r < RUNS; r++) { fn(2); t[r] = fn(N_EV); cnt[r] = ((volatile uint32_t *)scratch)[14]; }
    if (raise) { vec_restore(); prep(P_INV, 0, 0, 1); }
    for (int r = 0; r < RUNS; r++) tprintf("I\t%s\t%d\t%d\t%d\t%d\t%lu\t%lu\n", name, nops, slots, raise, r, (unsigned long)t[r], (unsigned long)cnt[r]);
}

/* ---- SP DMA started by the CPU: the length write, d slots, one read of SP_STATUS ---------------------------- */
typedef uint32_t (*dma_fn)(void);
static dma_fn gen_dma(int write, uint32_t len, int d)
{
    cw = (volatile uint32_t *)(code_at | 0xA0000000u);
    int k = 0;
    if (d > 1000) { k = (d - 700) / 3; d -= 1 + 3 * k; }         /* a counted loop for the long ones: 1 + 3 k slots */
    E(0x3C000000u | R_T6 << 16 | 0xA404);                        /* lui t6, 0xA404 */
    e_li(R_T0, len - 1);
    E(0x24000000u | R_V1 << 16 | (uint32_t)k);                   /* addiu v1, zero, k */
    e_pad();
    E(0xAC000000u | R_T6 << 21 | R_T0 << 16 | (write ? 0xC : 0x8));      /* sw t0, SP_RD_LEN / SP_WR_LEN */
    if (k)
    {
        E(0);                                                    /* the slot that makes it 1 + 3 k */
        E(0x24000000u | R_V1 << 21 | R_V1 << 16 | 0xFFFF);       /* addiu v1, v1, -1 */
        E(0x14000000u | R_V1 << 21 | 0xFFFE);                    /* bne v1, zero, the addiu */
        E(0);
    }
    for (int i = 0; i < d; i++) E(0);
    E(0x8C000000u | R_T6 << 21 | R_V0 << 16 | 0x10);             /* lw v0, SP_STATUS */
    E((uint32_t)R_RA << 21 | 0x08); E(0);                        /* jr ra; nop */
    return (dma_fn)(uintptr_t)code_at;
}
static inline void sp_idle(void) { while (HW_SP_STATUS & 0x1C) {} }
/* in how many of RUNS runs the read d slots behind the length write still shows DMA busy / DMA full / IO busy */
static int __attribute__((noinline)) dma_try(int write, uint32_t len, uint32_t dram, uint32_t prime, int d)
{
    dma_fn fn = gen_dma(write, len, d);
    prep(P_KEEP, 0, 0, 1);
    int busy = 0;
    for (int r = -1; r < RUNS; r++)                              /* the first run fills the instruction cache */
    {
        sp_idle();
        REG(0xA4040000) = 0x0FF0; REG(0xA4040004) = prime; REG(write ? 0xA404000C : 0xA4040008) = 7;     /* 8 bytes: the row the next one comes from */
        sp_idle();
        REG(0xA4040000) = write ? 0x0000 : 0x1000; REG(0xA4040004) = dram;
        sp_idle();
        uint32_t s = fn();
        sp_idle();
        if (r >= 0 && (s & 0x1C)) busy++;
    }
    return busy;
}
#define DENSE 20
static void run_sweep(const char *name, int write, uint32_t len, int other, int maxd)
{
    uint32_t dram = 0x400400, prime = other ? 0x402500 : 0x400500;
    tprintf("# start %s %s\n", name, other ? "other" : "same");
    enable_interrupts(); save_to_sd(); disable_interrupts();
    int b0 = dma_try(write, len, dram, prime, 0), bm = dma_try(write, len, dram, prime, maxd);
    int lo = 0, hi = maxd;                                       /* busy at lo, idle at hi */
    while (hi - lo > 1) { int mid = (lo + hi) / 2; if (dma_try(write, len, dram, prime, mid) * 2 > RUNS) lo = mid; else hi = mid; }
    int d0 = hi - DENSE; if (d0 < 0) d0 = 0;
    char str[2 * DENSE + 2]; int n = 0;
    for (int d = d0; d < d0 + 2 * DENSE; d++) str[n++] = (char)('0' + dma_try(write, len, dram, prime, d));
    str[n] = 0;
    tprintf("S\t%s\t%s\t%lu\t%d\t%d\t%d\t%d\t%d\t%s\n", name, other ? "other" : "same", (unsigned long)len, b0, bm, hi, d0, maxd, str);
}
static int save_to_sd(void)
{
    static int sd_ok = -1; static char path[64];
    if (sd_ok < 0) { if (!debug_init_sdfs("sd:/", -1)) { sd_ok = 0; return 0; } mkdir("sd:/rdp_timing", 0777); struct stat st; for (int n = 1; n < 1000; n++) { snprintf(path, sizeof path, "sd:/rdp_timing/cpu_timing_v" VERSION "_%03d.txt", n); if (stat(path, &st) != 0) break; } sd_ok = 1; }
    if (!sd_ok) return 0;
    FILE *f = fopen(path, "w"); if (!f) return 0;
    int ok = fwrite(outbuf, 1, outlen, f) == outlen; fclose(f);
    return ok;
}

int main(void)
{
    debug_init_usblog();
    debug_init_isviewer();
    display_init(RESOLUTION_320x240, DEPTH_16_BPP, 2, GAMMA_NONE, FILTERS_RESAMPLE);
    console_init();
    console_set_render_mode(RENDER_MANUAL);
    static const char *const tv[] = { "PAL", "NTSC", "MPAL" };
    show("CPU TIMING v" VERSION "  %s  %d MiB\n", tv[get_tv_type() % 3], get_memory_size() >> 20);
    wait_ms(100);
    vi_save_console();
    if (get_memory_size() < 0x800000) { show("needs 8 MiB\n"); for (;;) {} }
    chasebuf = memalign(16, 65536);
    build_chase();
    status_fb = malloc_uncached_aligned(64, 320 * 240 * 2);
    { double *d = (double *)scratch; d[0] = 1.5; d[1] = 2.5; uint32_t *w = (uint32_t *)scratch; w[6] = (uint32_t)(uintptr_t)scratch; w[7] = 0x80000400u; }
    /* the generated function: 8 KiB of instruction cache index away from prep() and the code around it */
    { uint32_t p = (uint32_t)(uintptr_t)&prep & 0x3FE0u;
      code_at = ((uint32_t)(uintptr_t)codearea & ~0x3FFFu) + ((p + 0x2000u) & 0x3FE0u);
      if (code_at < (uint32_t)(uintptr_t)codearea) code_at += 0x4000u; }
    show("results go to the SD card.\nthe screen is black for a few seconds, then blue when done\n");
    wait_ms(3000);
    display_close();
    set_VI_interrupt(0, 0);                 /* libdragon's vertical-blank handler would rewrite the VI registers */
    wait_ms(100);
    status_fill(0, 0x07C1);

    tprintf("# cpu_timing v" VERSION " - SP DMA started by the CPU and read back after d slots; SP interrupts counted. RCP idle. %d runs\n", RUNS);
    tprintf("# tv_type\t%s\n# memory_size\t%d\n", tv[get_tv_type() % 3], get_memory_size());
    tprintf("# C lines: condition (vi_off = VI_CTRL 0), case, run, COP0 Count ticks of 256 rounds of the body + addiu / bne / nop (46.875 MHz; 1 tick = 2 CPU cycles)\n");
    tprintf("# S lines (VI_CTRL = 0, RSP halted): sw length; d instruction slots (nops; over 1000 a counted loop and nops); lw SP_STATUS. case, row of the 8-byte transfer before it (same / other 2 KiB row of RDRAM), bytes, runs of %d busy at d = 0, runs busy at d = max, the smallest d found idle (bisection), d0, max, then for d = d0, d0 + 1, ... the number of runs (of %d) in which the read still showed DMA busy / DMA full / IO busy\n", RUNS, RUNS);
    tprintf("# I lines: case, nops behind the SP_STATUS write in the loop body, slots between the handler's clearing write and its eret, 1 = the write raises the SP interrupt (0 = it clears it, nothing is taken), run, ticks of 256 rounds, the handler's count\n");
    tprintf("# generated function at %08lX, prep() at %08lX, line %08lX, status picture %06lX\n", (unsigned long)code_at, (unsigned long)(uintptr_t)&prep, (unsigned long)(uintptr_t)scratch, (unsigned long)PhysicalAddr(status_fb));
    tprintf("# MI_MASK %02lX MI_INTR %02lX Status %08lX\n", (unsigned long)REG(0xA430000C), (unsigned long)REG(0xA4300008), (unsigned long)C0_STATUS());
    for (int i = 0; i < N_CASES; i++) tprintf("D\t%s\t3\t%d\t%s\t%s\n", cases[i].name, N_EV, cases[i].base, cases[i].what);

    disable_interrupts();
    vi_wait_line(516); HW_VI_CTRL = 0;
    { uint32_t tw = get_ticks(); while ((uint32_t)(get_ticks() - tw) < 3 * 781250u) {} }
    { uint32_t p1 = vi_probe(), p2 = vi_probe(); tprintf("# VI_CTRL = 0: probe %lu %lu\n", (unsigned long)p1, (unsigned long)p2); }
    for (int i = 0; i < N_CASES; i++) run_case(&cases[i]);

    static const struct { const char *name; int write; uint32_t len; int maxd; } sw[] = {
        { "dma_rd_8", 0, 8, 400 }, { "dma_rd_64", 0, 64, 400 }, { "dma_rd_208", 0, 208, 500 }, { "dma_rd_1024", 0, 1024, 900 }, { "dma_rd_4096", 0, 4096, 2400 },
        { "dma_wr_8", 1, 8, 400 }, { "dma_wr_64", 1, 64, 400 }, { "dma_wr_1024", 1, 1024, 900 },
    };
    for (unsigned i = 0; i < sizeof sw / sizeof sw[0]; i++) for (int other = 0; other < 2; other++) run_sweep(sw[i].name, sw[i].write, sw[i].len, other, sw[i].maxd);
    { uint32_t p1 = vi_probe(); tprintf("# VI_CTRL = 0, after the sweeps: probe %lu\n", (unsigned long)p1); }
    tprintf("# the interrupt cases\n");
    static const int nn[] = { 3, 15, 31, 63 };
    for (int i = 0; i < 4; i++) { char nm[32]; snprintf(nm, sizeof nm, "base_n%d", nn[i]); run_irq(nm, nn[i], 12, 0); }
    for (int i = 3; i >= 0; i--) { char nm[32]; snprintf(nm, sizeof nm, "irq_n%d_h12", nn[i]); run_irq(nm, nn[i], 12, 1); }
    run_irq("irq_n63_h20", 63, 20, 1);
    run_irq("irq_n63_h6", 63, 6, 1);
    tprintf("# all cases done\n");
    vi_switch_on();
    { uint32_t tw = get_ticks(); while ((uint32_t)(get_ticks() - tw) < 2 * 781250u) {} }
    enable_interrupts();

    int saved = save_to_sd();
    printf("MEASURED\n"); printf(saved ? "SAVED\n" : "SD WRITE FAILED\n");
    fputs("---- RESULTS ----\n", stdout); fwrite(outbuf, 1, outlen, stdout); fputs("---- END ----\n", stdout);
    status_fill(40, saved ? 0x003F : 0xFFC1);   /* blue = done and saved, yellow = done but not saved */
    printf("DONE\n");
    for (;;) {}
}
