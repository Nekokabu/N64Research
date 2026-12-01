/*
 * cpu_timing v25 - osWritebackDCacheAll with the data cache as Beetle Adventure Racing leaves it, and runs of dirty lines
 *
 * The RCP is idle, VI_CTRL = 0. The logger (bar_tasklog v6) shows the game's osWritebackDCacheAll taking 6570 CPU cycles
 * on the console and 7300 in the model; everything else between "audio task done" and "graphics task loaded" agrees.
 * v24's loops with every line in the same state agree too. What v24 did not have: dirty lines in runs of 1 to 14
 * between clean ones, which is what the game's cache looks like (156 of 512 dirty in 49 runs).
 *   W lines  the loop of osWritebackDCacheAll (cache 0x01, 0(t0); sltu; bnez; addiu, 512 rounds), timed with the COP0
 *            Count, with: the game's cache state replayed line by line at the game's own addresses (taken from the
 *            model during the intro); runs of 2, 3, 4, 6, 8, 12 and 16 dirty lines between clean lines; every line
 *            dirty with the lines alternating between two megabytes.
 * A "# start" line is written and the file saved before every case.
 *
 * The ROM is linked at 0x80600000 (n64_high.ld). Needs 8 MiB.
 * Results: sd:/rdp_timing/cpu_timing_v25_NNN.txt
 */
#include <libdragon.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <malloc.h>
#include <errno.h>
#include <sys/stat.h>

#define VERSION "25"      /* one place: the title, the header line and the name of the result file all use it */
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

/* ---- a cache instruction over the whole cache --------------------------------------------------------- */
#define VB 0x80400000u                 /* megabyte 4: nothing else is there */
typedef uint32_t (*loop_fn)(void);
/* op < 0: a nop in the cache instruction's place (the loop itself) */
static loop_fn gen_cloop(int op, uint32_t base, uint32_t bytes, uint32_t step)
{
    cw = (volatile uint32_t *)(code_at | 0xA0000000u);
    e_li(R_T0, base); e_li(R_T2, bytes);
    e_rrr(R_T1, R_T0, R_T2, OP_ADDU);
    E(0x24000000u | R_T1 << 21 | R_T1 << 16 | ((0u - step) & 0xFFFF));      /* addiu t1, t1, -step */
    e_pad();
    E(0x40000000u | R_T7 << 16 | 9 << 11);                       /* mfc0 t7, Count */
    volatile uint32_t *loop = cw;
    E(op < 0 ? 0 : 0xBC000000u | R_T0 << 21 | (uint32_t)op << 16);           /* cache op, 0(t0) */
    E(R_T0 << 21 | R_T1 << 16 | 1 << 11 | 0x2B);                 /* sltu at, t0, t1 */
    { int32_t off = (int32_t)(loop - (cw + 1)); E(0x14000000u | 1 << 21 | ((uint32_t)off & 0xFFFF)); }      /* bnez at, loop */
    E(0x24000000u | R_T0 << 21 | R_T0 << 16 | step);             /* addiu t0, t0, step */
    E(0x40000000u | R_V0 << 16 | 9 << 11);                       /* mfc0 v0, Count */
    E((uint32_t)R_RA << 21 | 0x08);                              /* jr ra */
    e_rrr(R_V0, R_V0, R_T7, OP_SUBU);
    return (loop_fn)(uintptr_t)code_at;
}
/* data cache states. Line k of the cache holds VB + 16 k (+ 8 KiB x ((37 k) & 31) with scatter: every line in another
   2 KiB row). mode: 0 every line invalid, 1 valid and clean, 2 dirty; every > 1: only one line in 'every' is dirty,
   the others as 'rest' says (0 invalid, 1 clean) */
/* the game's data cache at the start of an osWritebackDCacheAll in the intro (the model, logger v6, waiting run): the
   line's physical address | 1 valid | 2 dirty, by cache index */
static const uint32_t game_lines[512] = {0x001E8001,0x001E8011,0x001E8021,0x001E8031,0x001E8041,0x00172051,0x00172061,0x00172071,0x00172081,0x001E8091,0x001E80A1,0x001E80B1,0x0002E0C3,0x001E20D1,0x001E20E1,0x001E20F1,0x001E2101,0x001E2111,0x001E2121,0x001E2131,0x001E2141,0x001E2151,0x001E2161,0x001E2171,0x00134181,0x00134191,0x001E21A1,0x000A21B1,0x000A21C1,0x000A21D1,0x000C81E1,0x001E61F1,0x001E6201,0x001E6211,0x000A2221,0x001E6231,0x001E6241,0x001E6251,0x000A2261,0x000A2271,0x000A2281,0x001E6291,0x001E62A1,0x001E62B1,0x001E02C1,0x001E02D1,0x001E02E1,0x001E02F1,0x001E0301,0x001E0311,0x001E0321,0x001E0331,0x001E0341,0x001E0351,0x001E0361,0x001E0371,0x001E0381,0x001E0391,0x001E03A1,0x001E03B1,0x001E43C1,0x001E43D1,0x001E43E1,0x001E43F1,0x001E4401,0x001E4411,0x001E4421,0x001E4431,0x001E4441,0x001E4451,0x001E4461,0x001E4471,0x001E4481,0x001E4491,0x001E44A1,0x0008C4B3,0x001384C3,0x001384D3,0x001384E3,0x001384F3,0x00138503,0x001DE511,0x00138523,0x00138533,0x00138543,0x000A0551,0x00300563,0x00020571,0x00020581,0x00020593,0x000205A3,0x000205B3,0x000205C3,0x000205D3,0x001385E3,0x001385F3,0x00138603,0x001E2611,0x00138623,0x00138633,0x00138643,0x001E2651,0x001E2661,0x00138673,0x00138683,0x001E2691,0x001E26A1,0x001E26B1,0x001386C3,0x000206D1,0x000206E1,0x001386F3,0x00138703,0x001E6711,0x00138723,0x00138733,0x00138743,0x001E6751,0x00098761,0x001E6771,0x00138783,0x001E6791,0x001E67A1,0x001E67B1,0x001387C3,0x001387D3,0x000987E1,0x000987F1,0x00098801,0x00098811,0x00098821,0x00098831,0x0002E843,0x0002E853,0x001E0861,0x0002E873,0x00138883,0x0002E893,0x000988A1,0x000428B1,0x000988C1,0x000988D1,0x000988E1,0x000428F1,0x00138903,0x001E4911,0x00138923,0x00098931,0x00098941,0x00098951,0x00098961,0x00098971,0x00138983,0x001E4991,0x0003A9A1,0x001E49B1,0x001389C3,0x000509D1,0x001389E3,0x001389F3,0x00138A03,0x001DEA11,0x00138A23,0x00138A33,0x00138A43,0x001DEA51,0x001DEA61,0x00138A73,0x000C8A81,0x001DEA91,0x001DEAA1,0x001DEAB1,0x00138AC3,0x00138AD3,0x00020AE1,0x000C8AF1,0x000C8B01,0x001E2B11,0x00138B23,0x00138B33,0x00138B43,0x001E2B51,0x001E2B61,0x000C8B71,0x00138B83,0x00020B91,0x001E2BA1,0x00020BB1,0x00020BC1,0x00138BD3,0x00138BE3,0x00138BF3,0x0002EC03,0x001E6C11,0x0002EC23,0x00138C33,0x0002EC43,0x0002EC53,0x0002EC63,0x0002EC73,0x0002EC83,0x0002EC93,0x0002ECA1,0x001E6CB1,0x001E0CC1,0x0002ECD3,0x0003ECE1,0x0002ECF3,0x0002ED03,0x0002ED13,0x0009ED23,0x00030D33,0x00030D43,0x0002ED53,0x0002ED63,0x0002ED73,0x00030D81,0x0002ED93,0x0002EDA1,0x0002EDB1,0x0002EDC1,0x0002EDD3,0x0002EDE1,0x0002EDF1,0x0002EE01,0x0002EE11,0x0002EE21,0x0002EE31,0x0002EE41,0x0002EE51,0x0002EE61,0x0002EE71,0x0002EE81,0x0002EE91,0x0002EEA1,0x0002EEB1,0x0002EEC1,0x0002EED1,0x0002EEE1,0x0002EEF1,0x0002EF01,0x0002EF11,0x0002EF21,0x0002EF31,0x0002EF41,0x0002EF51,0x0002EF61,0x0002EF71,0x000C8F83,0x0002EF91,0x000C8FA1,0x000C8FB1,0x001E2FC1,0x001E2FD1,0x001E2FE1,0x001E2FF1,0x001E3001,0x001E3011,0x001E3021,0x001E3031,0x002A1041,0x001E3051,0x001E3061,0x001E3071,0x001E3081,0x000CD091,0x000CD0A1,0x001E30B1,0x001E70C1,0x001E70D1,0x001E70E1,0x001E70F1,0x001E7101,0x001E7111,0x001E7121,0x00025133,0x00025143,0x00025153,0x00025163,0x00025173,0x00025183,0x00025193,0x000251A3,0x001E71B1,0x000251C3,0x000251D3,0x000251E3,0x0009B1F3,0x0009B203,0x0009B213,0x0009B223,0x0009B233,0x0009B243,0x0009B253,0x00025263,0x00025273,0x00025283,0x0001F293,0x001E12A1,0x000252B3,0x000252C3,0x000252D3,0x000252E3,0x000252F3,0x00025303,0x00025313,0x00025323,0x0001F333,0x0001F343,0x00025353,0x00025363,0x0002F373,0x0002F383,0x0001F391,0x0002F3A3,0x0002F3B3,0x0002F3C3,0x0002F3D3,0x0002D3E3,0x0002F3F3,0x0002F403,0x0002F413,0x0002D421,0x0002F433,0x0001F441,0x0001F451,0x0001F461,0x0001F471,0x0002F483,0x0002F493,0x0002F4A3,0x0002F4B3,0x0002F4C3,0x0002F4D3,0x0002F4E3,0x0002F4F3,0x0002F503,0x0002F513,0x0002F521,0x001A3531,0x001A3541,0x001E3551,0x001E3561,0x001E3571,0x001E3581,0x001E3591,0x001E35A1,0x001E35B1,0x002795C1,0x002795D1,0x001E75E1,0x001E75F1,0x001E7601,0x001E7611,0x001E7621,0x001E7631,0x001E7641,0x001E7651,0x001E7661,0x001E7671,0x00025681,0x000C9691,0x000256A1,0x001E76B1,0x001E16C1,0x001E16D1,0x000256E1,0x001E16F1,0x001E1701,0x001E1711,0x001E1721,0x001E1731,0x001E1741,0x001E1751,0x001E1761,0x001E1771,0x001E1781,0x001E1791,0x001E17A1,0x001E17B1,0x001E57C1,0x000257D1,0x000257E1,0x000257F1,0x001E5801,0x0002F813,0x0002F823,0x001E5831,0x0014B841,0x0002F853,0x0002F863,0x001E5871,0x001E5881,0x001E5891,0x001E58A1,0x001E58B1,0x001DF8C1,0x001DF8D1,0x001DF8E1,0x001DF8F1,0x001DF901,0x0002F913,0x001DF921,0x001DF931,0x001DF941,0x001DF951,0x001DF961,0x001DF971,0x001DF981,0x001DF991,0x001DF9A1,0x001DF9B1,0x000C79C1,0x001E39D1,0x001E39E1,0x001E39F1,0x000B5A03,0x001E3A11,0x001E3A21,0x001E3A31,0x000C7A41,0x001E3A51,0x000B5A63,0x001E3A71,0x001E3A81,0x000B5A93,0x001E3AA1,0x001E3AB1,0x000B5AC3,0x001E7AD1,0x001E7AE1,0x000B5AF3,0x001E7B01,0x001E7B11,0x001E7B21,0x001E7B31,0x000C7B41,0x001E7B51,0x001E7B61,0x001E7B71,0x001E7B81,0x001E7B91,0x001E7BA1,0x001E7BB1,0x000C7BC1,0x001E1BD1,0x001E1BE1,0x001E1BF1,0x001E1C01,0x001E1C11,0x001E1C21,0x001E1C31,0x001E1C41,0x001E1C51,0x001E1C61,0x001E1C71,0x001E1C81,0x001E1C91,0x001E1CA1,0x001E1CB1,0x001E5CC1,0x001E5CD1,0x001E5CE1,0x001E5CF1,0x001E5D01,0x001E5D11,0x001E5D21,0x001E5D31,0x001E5D41,0x001E5D51,0x001E5D61,0x001E5D71,0x001E5D81,0x001E5D91,0x001E5DA1,0x001E5DB1,0x001DFDC1,0x001DFDD1,0x001DFDE1,0x001DFDF1,0x001DFE01,0x001DFE11,0x001DFE21,0x00031E33,0x00031E43,0x00031E53,0x00031E63,0x00031E73,0x00031E83,0x001DFE91,0x001DFEA1,0x001DFEB1,0x00031EC3,0x001E3ED1,0x00031EE3,0x00031EF3,0x001E3F01,0x00031F11,0x001E3F21,0x001E3F31,0x00031F43,0x0008FF53,0x001E3F61,0x001E3F71,0x001E3F81,0x001E3F91,0x0007FFA1,0x001E3FB1,0x001E7FC1,0x001E7FD1,0x0008FFE1,0x001E7FF1};
static void __attribute__((noinline)) dstate(int mode, int scatter, int every, int rest)
{
    for (uint32_t a = 0x80000000u; a < 0x80002000u; a += 16) __asm__ volatile ("cache 0x01, 0(%0)" : : "r"(a));
    if (!mode) return;
    if (mode == 4)            /* the game's lines: a dirty line is read and written with what it holds (nothing in memory changes) */
    {
        for (uint32_t k = 0; k < 512; k++)
        {
            uint32_t w = game_lines[k]; volatile uint32_t *p = (volatile uint32_t *)(0x80000000u | (w & ~15u));
            if (!(w & 1)) continue;
            uint32_t v = *p;
            if (w & 2) *p = v;
        }
        return;
    }
    if (mode == 3 || mode == 5)   /* 3: runs of 'every' dirty lines in every 'rest' lines, the others clean. 5: every line dirty, megabytes 4 and 5 in turn */
    {
        for (uint32_t k = 0; k < 512; k++)
        {
            volatile uint32_t *p = (volatile uint32_t *)(VB + k * 16 + (mode == 5 && (k & 1) ? 0x100000u : 0) + (scatter ? ((k * 37) & 31) * 8192 : 0));
            if (mode == 5 || k % (uint32_t)rest < (uint32_t)every) *p = k; else (void)*p;
        }
        return;
    }
    for (uint32_t k = 0; k < 512; k++)
    {
        volatile uint32_t *p = (volatile uint32_t *)(VB + k * 16 + (scatter ? ((k * 37) & 31) * 8192 : 0));
        if (mode == 2 && k % (uint32_t)every == 0) *p = k;
        else if (mode == 1 || rest) (void)*p;
    }
}
typedef struct { const char *name, *base; int op; uint32_t addr, bytes, step; int mode, scatter, every, rest; const char *what; } wcase_t;
static const wcase_t wcases[] = {
    { "loop_d",        "",       -1, 0x80000000u, 0x2000, 16, 0, 0, 1, 0, "the loop with a nop for the cache instruction, 512 rounds" },
    { "iwb_clean",     "loop_d", 0x01, 0x80000000u, 0x2000, 16, 1, 0, 1, 0, "Index_Write_Back_Invalidate_D, every line valid and clean (v24: 6.0)" },
    { "iwb_dirty",     "loop_d", 0x01, 0x80000000u, 0x2000, 16, 2, 0, 1, 0, "every line dirty, 8 KiB in a row (v24: 17.3)" },
    { "iwb_d128",      "loop_d", 0x01, 0x80000000u, 0x2000, 16, 2, 0, 4, 1, "one line in four dirty (v24: 7.0)" },
    { "game",          "loop_d", 0x01, 0x80000000u, 0x2000, 16, 4, 0, 1, 0, "the game's cache: 512 lines valid, 156 dirty in 49 runs, at the game's addresses" },
    { "run2_8",        "loop_d", 0x01, 0x80000000u, 0x2000, 16, 3, 0, 2, 8, "2 dirty lines in every 8, the others clean" },
    { "run2_16",       "loop_d", 0x01, 0x80000000u, 0x2000, 16, 3, 0, 2, 16, "2 dirty lines in every 16" },
    { "run3_16",       "loop_d", 0x01, 0x80000000u, 0x2000, 16, 3, 0, 3, 16, "3 dirty lines in every 16" },
    { "run4_16",       "loop_d", 0x01, 0x80000000u, 0x2000, 16, 3, 0, 4, 16, "4 dirty lines in every 16" },
    { "run6_16",       "loop_d", 0x01, 0x80000000u, 0x2000, 16, 3, 0, 6, 16, "6 dirty lines in every 16" },
    { "run8_16",       "loop_d", 0x01, 0x80000000u, 0x2000, 16, 3, 0, 8, 16, "8 dirty lines in every 16" },
    { "run8_32",       "loop_d", 0x01, 0x80000000u, 0x2000, 16, 3, 0, 8, 32, "8 dirty lines in every 32" },
    { "run12_32",      "loop_d", 0x01, 0x80000000u, 0x2000, 16, 3, 0, 12, 32, "12 dirty lines in every 32" },
    { "run16_32",      "loop_d", 0x01, 0x80000000u, 0x2000, 16, 3, 0, 16, 32, "16 dirty lines in every 32" },
    { "run16_64",      "loop_d", 0x01, 0x80000000u, 0x2000, 16, 3, 0, 16, 64, "16 dirty lines in every 64" },
    { "run32_64",      "loop_d", 0x01, 0x80000000u, 0x2000, 16, 3, 0, 32, 64, "32 dirty lines in every 64" },
    { "run4_16_sc",    "loop_d", 0x01, 0x80000000u, 0x2000, 16, 3, 1, 4, 16, "4 dirty lines in every 16, every line in another 2 KiB row" },
    { "run8_32_sc",    "loop_d", 0x01, 0x80000000u, 0x2000, 16, 3, 1, 8, 32, "8 dirty lines in every 32, other rows" },
    { "dirty_alt45",   "loop_d", 0x01, 0x80000000u, 0x2000, 16, 5, 0, 1, 0, "every line dirty, megabytes 4 and 5 in turn (each in a row)" },
};
#define N_WCASES ((int)(sizeof wcases / sizeof wcases[0]))
static void __attribute__((noinline)) run_wcase(const wcase_t *c)
{
    tprintf("# start %s\n", c->name);
    enable_interrupts(); save_to_sd(); disable_interrupts();
    uint32_t t[RUNS];
    loop_fn fn = gen_cloop(c->op, c->addr, c->bytes, c->step);
    prep(P_KEEP, 0, 0, 1);
    dstate(0, 0, 1, 0); fn();                                    /* once with nothing in the data cache: the function's lines are in the instruction cache */
    for (int r = 0; r < RUNS; r++) { dstate(c->mode, c->scatter, c->every, c->rest); t[r] = fn(); }
    dstate(0, 0, 1, 0);
    for (int r = 0; r < RUNS; r++) tprintf("W\t%s\t%d\t%lu\n", c->name, r, (unsigned long)t[r]);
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

    tprintf("# cpu_timing v" VERSION " - osWritebackDCacheAll with the game's cache state and with runs of dirty lines. RCP idle. %d runs\n", RUNS);
    tprintf("# tv_type\t%s\n# memory_size\t%d\n", tv[get_tv_type() % 3], get_memory_size());
    tprintf("# C lines: condition (vi_off = VI_CTRL 0), case, run, COP0 Count ticks of 256 rounds of the body + addiu / bne / nop (46.875 MHz; 1 tick = 2 CPU cycles)\n");
    tprintf("# W lines (VI_CTRL = 0): case, run, ticks of the 512 rounds of: cache op, 0(t0); sltu at, t0, t1; bnez at; addiu t0, t0, step\n");
    tprintf("# V lines: case, base case, cache operation (hex; -1 = a nop), first address, bytes, step, state of the data cache before (0 invalid, 1 clean, 2 dirty, 3 runs: the next number of dirty lines in every (the number after it) lines, 4 the game's lines, 5 megabytes 4 and 5 in turn), 1 = every line in another 2 KiB row, two numbers by the state, what\n");
    tprintf("# generated function at %08lX, prep() at %08lX, line %08lX, status picture %06lX\n", (unsigned long)code_at, (unsigned long)(uintptr_t)&prep, (unsigned long)(uintptr_t)scratch, (unsigned long)PhysicalAddr(status_fb));
    tprintf("# MI_MASK %02lX MI_INTR %02lX Status %08lX\n", (unsigned long)REG(0xA430000C), (unsigned long)REG(0xA4300008), (unsigned long)C0_STATUS());
    for (int i = 0; i < N_CASES; i++) tprintf("D\t%s\t3\t%d\t%s\t%s\n", cases[i].name, N_EV, cases[i].base, cases[i].what);
    for (int i = 0; i < N_WCASES; i++) tprintf("V\t%s\t%s\t%x\t%08lX\t%lu\t%lu\t%d\t%d\t%d\t%d\t%s\n", wcases[i].name, wcases[i].base, wcases[i].op, (unsigned long)wcases[i].addr, (unsigned long)wcases[i].bytes, (unsigned long)wcases[i].step, wcases[i].mode, wcases[i].scatter, wcases[i].every, wcases[i].rest, wcases[i].what);

    disable_interrupts();
    vi_wait_line(516); HW_VI_CTRL = 0;
    { uint32_t tw = get_ticks(); while ((uint32_t)(get_ticks() - tw) < 3 * 781250u) {} }
    { uint32_t p1 = vi_probe(), p2 = vi_probe(); tprintf("# VI_CTRL = 0: probe %lu %lu\n", (unsigned long)p1, (unsigned long)p2); }
    for (int i = 0; i < N_CASES; i++) run_case(&cases[i]);

    for (int i = 0; i < N_WCASES; i++) run_wcase(&wcases[i]);
    { uint32_t p1 = vi_probe(); tprintf("# VI_CTRL = 0, after the cases: probe %lu\n", (unsigned long)p1); }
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
