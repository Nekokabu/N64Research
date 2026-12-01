/*
 * cpu_timing v19 - what a VR4300 cache line transfer costs the CPU itself, by where the line is in RDRAM
 *
 * The RCP is idle (no RSP task, no RDP list, no AI). Generated code touches 256 lines and is timed with the COP0 Count:
 *   D cases   a register-only loop of loads or stores, one or two streams, each stream base + ((i * stride) & mask)
 *   I cases   a chain of 32-byte lines of code, each jumping to the next (an instruction cache fill per line)
 *   C cases   such a chain whose lines also load one data line and store to another (cold operating-system-like code)
 *   M cases   loops of mfc0 / mtc0
 * under three conditions: vi_off (VI_CTRL = 0), vi_pic (the VI running in the game's mode, the run started on half-line
 * 100, inside the picture) and vi_blank (the same, started on half-line 520, inside the vertical blanking).
 * Before each run the data cache is emptied (every line invalid) or filled with dirty lines (victims: every fill then
 * also writes a line back), and for the chains the instruction cache is emptied.
 *
 * The ROM is linked at 0x80600000 (n64_high.ld): megabytes 1 to 5 hold nothing but the test's lines. Needs 8 MiB.
 * Results: sd:/rdp_timing/cpu_timing_v19_NNN.txt
 */
#include <libdragon.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <malloc.h>
#include <errno.h>
#include <sys/stat.h>

#define VERSION "19"      /* one place: the title, the header line and the name of the result file all use it */
#define RUNS 3
#define N_EV 256
#define REG(a) (*(volatile uint32_t *)(a))
#define HW_VI_BASE      0xA4400000
#define HW_VI_CTRL      REG(0xA4400000)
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
static uint32_t codearea[8192] __attribute__((aligned(16384)));   /* 32 KiB: the code goes where its cache lines keep away from ours */
static uint32_t code_at;                                          /* KSEG0 address of the generated function */
static volatile uint32_t *cw;
static void E(uint32_t w) { *cw++ = w; }
static void e_li(int r, uint32_t v) { E(0x3C000000u | (uint32_t)r << 16 | (v >> 16)); E(0x34000000u | (uint32_t)r << 21 | (uint32_t)r << 16 | (v & 0xFFFF)); }
static void e_rrr(int rd, int rs, int rt, uint32_t fn) { E((uint32_t)rs << 21 | (uint32_t)rt << 16 | (uint32_t)rd << 11 | fn); }
static void e_pad(void) { while (((uintptr_t)cw) & 31) E(0); }
static void e_start(void) { cw = (volatile uint32_t *)(code_at | 0xA0000000u); }
#define OP_ADDU 0x21
#define OP_AND  0x24
#define OP_SUBU 0x23
typedef uint32_t (*timed_fn)(uint32_t n);

typedef struct { int kind; uint32_t base, stride, mask; } stream_t;       /* kind 0 none, 1 lw, 2 sw */
/* n in a0. Returns the Count ticks of the loop */
static timed_fn gen_dloop(const stream_t *a, const stream_t *b, int gap)
{
    e_start();
    e_rrr(R_V1, R_A0, 0, OP_ADDU);
    e_li(R_A1, 0x80000000u + a->base); e_li(R_A2, a->stride); e_li(R_A3, a->mask & ~15u);
    e_li(R_T4, 0x80000000u + b->base); e_li(R_T5, b->stride); e_li(R_T6, b->mask & ~15u);
    e_rrr(R_T8, 0, 0, OP_ADDU); e_rrr(R_T9, 0, 0, OP_ADDU);
    e_pad();
    E(0x40000000u | R_T7 << 16 | 9 << 11);                       /* mfc0 t7, Count */
    volatile uint32_t *loop = cw;
    if (a->kind)
    {
        e_rrr(R_T0, R_T8, R_A3, OP_AND); e_rrr(R_T0, R_T0, R_A1, OP_ADDU);
        E((a->kind == 1 ? 0x8C000000u : 0xAC000000u) | R_T0 << 21 | R_T1 << 16);
        e_rrr(R_T8, R_T8, R_A2, OP_ADDU);
    }
    if (b->kind)
    {
        e_rrr(R_T2, R_T9, R_T6, OP_AND); e_rrr(R_T2, R_T2, R_T4, OP_ADDU);
        E((b->kind == 1 ? 0x8C000000u : 0xAC000000u) | R_T2 << 21 | R_T3 << 16);
        e_rrr(R_T9, R_T9, R_T5, OP_ADDU);
    }
    for (int i = 0; i < gap; i++) E(0);
    E(0x24000000u | R_V1 << 21 | R_V1 << 16 | 0xFFFF);           /* addiu v1, v1, -1 */
    { int32_t off = (int32_t)(loop - (cw + 1)); E(0x14000000u | R_V1 << 21 | ((uint32_t)off & 0xFFFF)); }   /* bne v1, zero, loop */
    E(0);
    E(0x40000000u | R_V0 << 16 | 9 << 11);                       /* mfc0 v0, Count */
    E((uint32_t)R_RA << 21 | 0x08);                              /* jr ra */
    e_rrr(R_V0, R_V0, R_T7, OP_SUBU);
    return (timed_fn)(uintptr_t)code_at;
}
/* loops of one COP0 instruction; use = an andi of the result follows (as a polling loop has it) */
static timed_fn gen_mloop(uint32_t op, int use)
{
    e_start();
    e_rrr(R_V1, R_A0, 0, OP_ADDU);
    E(0x40000000u | R_T1 << 16 | 12 << 11);                      /* mfc0 t1, Status (what an mtc0 writes back) */
    e_pad();
    E(0x40000000u | R_T7 << 16 | 9 << 11);
    volatile uint32_t *loop = cw;
    E(op);
    if (use) E(0x30000000u | R_T0 << 21 | R_T0 << 16 | 0x400);   /* andi t0, t0, 0x400 */
    E(0x24000000u | R_V1 << 21 | R_V1 << 16 | 0xFFFF);
    { int32_t off = (int32_t)(loop - (cw + 1)); E(0x14000000u | R_V1 << 21 | ((uint32_t)off & 0xFFFF)); }
    E(0);
    E(0x40000000u | R_V0 << 16 | 9 << 11);
    E((uint32_t)R_RA << 21 | 0x08);
    e_rrr(R_V0, R_V0, R_T7, OP_SUBU);
    return (timed_fn)(uintptr_t)code_at;
}
/* a chain of N_EV lines of code. Line i is at base + ((i * stride) & mask), or with alt at base / base2 in turn.
   ops: the line also loads from lbase + ((i * lstride) & lmask) and stores to sbase + ((i * sstride) & smask) */
typedef struct { uint32_t base, stride, mask, base2; int alt, ops; uint32_t lbase, lstride, lmask, sbase, sstride, smask; } chain_t;
static uint32_t chain_off;     /* where in the instruction cache a chain of lines following each other lies: away from our own code */
static uint32_t chain_addr(const chain_t *c, uint32_t i)
{
    if (c->alt) return 0x80000000u + ((i & 1) ? c->base2 + 0x1000u : c->base) + chain_off + (((i >> 1) * c->stride) & c->mask & ~31u);
    return 0x80000000u + c->base + chain_off + ((i * c->stride) & c->mask & ~31u);
}
static timed_fn gen_chain(const chain_t *c)
{
    for (uint32_t i = 0; i < N_EV; i++)
    {
        cw = (volatile uint32_t *)(chain_addr(c, i) | 0xA0000000u);
        if (c->ops)
        {
            uint32_t l = 0x80000000u + c->lbase + ((i * c->lstride) & c->lmask & ~15u), s = 0x80000000u + c->sbase + ((i * c->sstride) & c->smask & ~15u);
            E(0x3C000000u | R_T2 << 16 | ((l + 0x8000) >> 16)); E(0x8C000000u | R_T2 << 21 | R_T0 << 16 | (l & 0xFFFF));
            E(0x3C000000u | R_T3 << 16 | ((s + 0x8000) >> 16)); E(0xAC000000u | R_T3 << 21 | R_T0 << 16 | (s & 0xFFFF));
        }
        if (i == N_EV - 1) E((uint32_t)R_RA << 21 | 0x08);
        else E(0x08000000u | ((chain_addr(c, i + 1) & 0x0FFFFFFFu) >> 2));
        E(0);
    }
    e_start();
    e_rrr(R_T5, R_RA, 0, OP_ADDU);
    e_pad();
    E(0x40000000u | R_T7 << 16 | 9 << 11);
    E(0x0C000000u | ((chain_addr(c, 0) & 0x0FFFFFFFu) >> 2));    /* jal line 0 */
    E(0);
    E(0x40000000u | R_V0 << 16 | 9 << 11);
    E((uint32_t)R_T5 << 21 | 0x08);                              /* jr t5 */
    e_rrr(R_V0, R_V0, R_T7, OP_SUBU);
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
#define RND16 0x0009E370u     /* x 16-byte lines: an odd number of lines, never the same 2 KiB row twice in a row */
#define RND32 0x0009E360u
#define M1M   0x000FFFFFu
#define M256K 0x0003FFFFu
typedef struct {
    const char *name, *base;             /* base = the case whose time is the loop without the transfers */
    int type;                            /* 0 D loop, 1 chain, 2 chain timed warm (second pass), 3 mfc0 loop */
    int events;
    stream_t a, b; int gap;
    chain_t c;
    uint32_t mop; int muse;
    int dstate; uint32_t vbase; int scatter;
    const char *what;
} case_t;
#define LW 1
#define SW 2
#define DL(n, b, s, m, g, what)              { n, b, 0, N_EV, { LW, 0x400000, s, m }, { 0, 0, 0, 0 }, g, { 0 }, 0, 0, P_INV, 0, 0, what }
#define DS(n, b, s, m, g, what)              { n, b, 0, N_EV, { SW, 0x400000, s, m }, { 0, 0, 0, 0 }, g, { 0 }, 0, 0, P_INV, 0, 0, what }
#define D2(n, b, ba, sa, ma, bb, sb, mb, what) { n, b, 0, 2 * N_EV, { LW, ba, sa, ma }, { LW, bb, sb, mb }, 0, { 0 }, 0, 0, P_INV, 0, 0, what }
#define DV(n, b, k, s, m, g, vb, sc, what)   { n, b, 0, N_EV, { k, 0x400000, s, m }, { 0, 0, 0, 0 }, g, { 0 }, 0, 0, P_DIRTY, vb, sc, what }
#define IC(n, ty, s, m, what)                { n, "i_warm", ty, N_EV, { 0 }, { 0 }, 0, { 0x400000, s, m, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, 0, 0, P_INV, 0, 0, what }
#define IA(n, b2, what)                      { n, "i_warm", 1, N_EV, { 0 }, { 0 }, 0, { 0x400000, 32, M256K, b2, 1, 0, 0, 0, 0, 0, 0, 0 }, 0, 0, P_INV, 0, 0, what }
#define CC(n, ty, cb, cs, lb, ls, sb, ss, vb, sc, what) { n, "c_warm", ty, N_EV, { 0 }, { 0 }, 0, { cb, cs, M256K, 0, 0, 1, lb, ls, M256K, sb, ss, M256K }, 0, 0, P_DIRTY, vb, sc, what }
#define MC(n, b, op, use, what)              { n, b, 3, N_EV, { 0 }, { 0 }, 0, { 0 }, op, use, P_INV, 0, 0, what }
#define MFC0(r) (0x40000000u | R_T0 << 16 | (uint32_t)(r) << 11)
static const case_t cases[] = {
    DL("dl_hit",      "",       0,     0,     0,  "loads, all of the same line (the loop itself)"),
    DL("dl_s16",      "dl_hit", 16,    M1M,   0,  "load misses, lines 16 bytes apart, megabyte 4, cache empty"),
    DL("dl_s32",      "dl_hit", 32,    M1M,   0,  "32 bytes apart"),
    DL("dl_s64",      "dl_hit", 64,    M1M,   0,  "64 bytes apart"),
    DL("dl_s256",     "dl_hit", 256,   M1M,   0,  "256 bytes apart"),
    DL("dl_s512",     "dl_hit", 512,   M1M,   0,  "512 bytes apart"),
    DL("dl_s1024",    "dl_hit", 1024,  M1M,   0,  "1024 bytes apart"),
    DL("dl_s2048",    "dl_hit", 2048,  M1M,   0,  "2048 bytes apart"),
    DL("dl_s4112",    "dl_hit", 4112,  M1M,   0,  "4112 bytes apart"),
    DL("dl_s8208",    "dl_hit", 8208,  M1M,   0,  "8208 bytes apart"),
    DL("dl_rnd1m",    "dl_hit", RND16, M1M,   0,  "pseudo-random lines of megabyte 4"),
    DL("dl_rnd64k",   "dl_hit", RND16, 0xFFFF, 0, "pseudo-random lines of 64 KiB"),
    DL("dl_hit_g16",  "",       0,     0,     16, "the loop with 16 nops"),
    DL("dl_s16_g16",  "dl_hit_g16", 16,   M1M, 16, "16 bytes apart, 16 nops between the misses"),
    DL("dl_s4112_g16","dl_hit_g16", 4112, M1M, 16, "4112 bytes apart, 16 nops between"),
    DL("dl_hit_g48",  "",       0,     0,     48, "the loop with 48 nops"),
    DL("dl_s16_g48",  "dl_hit_g48", 16,   M1M, 48, "16 bytes apart, 48 nops between"),
    DL("dl_s4112_g48","dl_hit_g48", 4112, M1M, 48, "4112 bytes apart, 48 nops between"),
    D2("d2_hit",      "",       0x400000, 0, 0, 0x501000, 0, 0, "two streams of loads, each of one line"),
    D2("d2_45_s16",   "d2_hit", 0x400000, 16, M256K, 0x501000, 16, M256K, "megabyte 4 and megabyte 5 in turn, each 16 bytes apart"),
    D2("d2_44_s16",   "d2_hit", 0x400000, 16, M256K, 0x481000, 16, M256K, "0x400000 and 0x481000 in turn, each 16 bytes apart"),
    D2("d2_45_s4112", "d2_hit", 0x400000, 4112, M1M, 0x501000, 4112, M1M, "megabyte 4 and 5 in turn, each 4112 bytes apart"),
    D2("d2_45_s16_4112", "d2_hit", 0x400000, 16, M256K, 0x501000, 4112, M1M, "megabyte 4 16 bytes apart, megabyte 5 4112 bytes apart, in turn"),
    DS("ds_hit",      "",       0,     0,     0,  "stores, all to the same line"),
    DS("ds_s16",      "ds_hit", 16,    M1M,   0,  "store misses, 16 bytes apart, cache empty (a fill; no write-back)"),
    DS("ds_s4112",    "ds_hit", 4112,  M1M,   0,  "4112 bytes apart"),
    DS("ds_rnd1m",    "ds_hit", RND16, M1M,   0,  "pseudo-random lines of megabyte 4"),
    DV("dlv_s16_seq4",   "dl_hit", LW, 16,   M1M, 0, 0x4C0000, 0, "load misses 16 bytes apart; every fill evicts a dirty line: victims in a row at 0x4C0000"),
    DV("dlv_s16_seq2",   "dl_hit", LW, 16,   M1M, 0, 0x2C0000, 0, "victims in a row at 0x2C0000 (another megabyte)"),
    DV("dlv_s16_sct4",   "dl_hit", LW, 16,   M1M, 0, 0x480000, 1, "victims scattered over 0x480000 to 0x4BFFFF"),
    DV("dlv_s16_sct2",   "dl_hit", LW, 16,   M1M, 0, 0x280000, 1, "victims scattered over 0x280000 to 0x2BFFFF"),
    DV("dlv_s4112_seq4", "dl_hit", LW, 4112, M1M, 0, 0x4C0000, 0, "load misses 4112 bytes apart; victims in a row at 0x4C0000"),
    DV("dlv_s4112_seq2", "dl_hit", LW, 4112, M1M, 0, 0x2C0000, 0, "victims in a row at 0x2C0000"),
    DV("dlv_s4112_sct4", "dl_hit", LW, 4112, M1M, 0, 0x480000, 1, "victims scattered, megabyte 4"),
    DV("dlv_s4112_sct2", "dl_hit", LW, 4112, M1M, 0, 0x280000, 1, "victims scattered, megabyte 2"),
    DV("dsv_s16_seq4",   "ds_hit", SW, 16,   M1M, 0, 0x4C0000, 0, "store misses 16 bytes apart; victims in a row at 0x4C0000"),
    DV("dsv_s16_seq2",   "ds_hit", SW, 16,   M1M, 0, 0x2C0000, 0, "victims in a row at 0x2C0000"),
    DV("dsv_s16_sct4",   "ds_hit", SW, 16,   M1M, 0, 0x480000, 1, "victims scattered, megabyte 4"),
    DV("dsv_s16_sct2",   "ds_hit", SW, 16,   M1M, 0, 0x280000, 1, "victims scattered, megabyte 2"),
    DV("dsv_s4112_seq4", "ds_hit", SW, 4112, M1M, 0, 0x4C0000, 0, "store misses 4112 bytes apart; victims in a row at 0x4C0000"),
    DV("dsv_s4112_seq2", "ds_hit", SW, 4112, M1M, 0, 0x2C0000, 0, "victims in a row at 0x2C0000"),
    DV("dsv_s4112_sct4", "ds_hit", SW, 4112, M1M, 0, 0x480000, 1, "victims scattered, megabyte 4"),
    DV("dsv_s4112_sct2", "ds_hit", SW, 4112, M1M, 0, 0x280000, 1, "victims scattered, megabyte 2"),
    DV("dsv_rnd_sct4",   "ds_hit", SW, RND16, M256K, 0, 0x480000, 1, "store misses at pseudo-random lines of 0x400000 to 0x43FFFF; victims scattered, megabyte 4"),
    DV("dsv_rnd_sct2",   "ds_hit", SW, RND16, M256K, 0, 0x280000, 1, "victims scattered, megabyte 2"),
    DS("ds_hit_g48",     "",       0,     0,     48, "the store loop with 48 nops"),
    DV("dsv_s16_sct4_g48",   "ds_hit_g48", SW, 16,   M1M, 48, 0x480000, 1, "store misses 16 bytes apart, 48 nops between; victims scattered, megabyte 4"),
    DV("dsv_s4112_sct4_g48", "ds_hit_g48", SW, 4112, M1M, 48, 0x480000, 1, "4112 bytes apart, 48 nops between; victims scattered, megabyte 4"),
    IC("i_warm",   2, 32,    M1M, "a chain of 256 lines of code, lines following each other, all in the cache (second pass)"),
    IC("i_s32",    1, 32,    M1M, "instruction fills, lines following each other, megabyte 4"),
    IC("i_s64",    1, 64,    M1M, "64 bytes apart"),
    IC("i_s256",   1, 256,   M1M, "256 bytes apart"),
    IC("i_s1024",  1, 1024,  M1M, "1024 bytes apart"),
    IC("i_s2048",  1, 2048,  M1M, "2048 bytes apart"),
    IC("i_s4128",  1, 4128,  M1M, "4128 bytes apart"),
    IC("i_s8224",  1, 8224,  M1M, "8224 bytes apart"),
    IC("i_rnd1m",  1, RND32, M1M, "pseudo-random lines of megabyte 4"),
    IA("i_alt45",  0x500000, "megabyte 4 and megabyte 5 in turn, each following its own last line"),
    IA("i_alt44",  0x480000, "0x400000 and 0x480000 in turn, each following its own last line"),
    CC("c_warm",     2, 0x400000, 32,    0x500000, 16,    0x301000, 16,    0x2C0000, 0, "code that loads one line and stores to another per line of code, all in the cache (second pass)"),
    CC("c_seq_4532", 1, 0x400000, 32,    0x500000, 16,    0x301000, 16,    0x2C0000, 0, "code megabyte 4, loads megabyte 5, stores megabyte 3, dirty victims megabyte 2, each following its own last line"),
    CC("c_seq_4444", 1, 0x400000, 32,    0x440000, 16,    0x481000, 16,    0x4C0000, 0, "the same, all four in megabyte 4 (256 KiB apart)"),
    CC("c_rnd_4532", 1, 0x400000, RND32, 0x500000, RND16, 0x300000, RND16, 0x280000, 1, "code, loads, stores at pseudo-random lines of megabytes 4, 5, 3; victims scattered in megabyte 2"),
    CC("c_rnd_4444", 1, 0x400000, RND32, 0x440000, RND16, 0x480000, RND16, 0x4C0000, 1, "the same, all four in megabyte 4"),
    MC("m_none",      "",       0x00004021u, 0, "the loop with addu t0, zero, zero"),
    MC("m_badvaddr",  "m_none", MFC0(8),  0, "mfc0 BadVAddr"),
    MC("m_count",     "m_none", MFC0(9),  0, "mfc0 Count"),
    MC("m_status",    "m_none", MFC0(12), 0, "mfc0 Status"),
    MC("m_cause",     "m_none", MFC0(13), 0, "mfc0 Cause"),
    MC("m_epc",       "m_none", MFC0(14), 0, "mfc0 EPC"),
    MC("m_mtc0",      "m_none", 0x40800000u | R_T1 << 16 | 12 << 11, 0, "mtc0 Status (the value it has)"),
    MC("m_none_use",  "",       0x00004021u, 1, "addu t0, zero, zero; andi t0, t0, 0x400"),
    MC("m_cause_use", "m_none_use", MFC0(13), 1, "mfc0 Cause; andi t0, t0, 0x400"),
    MC("m_status_use","m_none_use", MFC0(12), 1, "mfc0 Status; andi"),
    MC("m_count_use", "m_none_use", MFC0(9),  1, "mfc0 Count; andi"),
};
#define N_CASES ((int)(sizeof cases / sizeof cases[0]))

static void __attribute__((noinline)) run_case(const case_t *c, const char *cond, int line)
{
    prep(P_INV, 0, 0, 0);                    /* nothing dirty is left that could be written over the code generated below */
    timed_fn fn = c->type == 0 ? gen_dloop(&c->a, &c->b, c->gap) : c->type == 3 ? gen_mloop(c->mop, c->muse) : gen_chain(&c->c);
    prep(P_INV, 0, 0, 1);
    uint32_t t[RUNS];
    int ds = (c->type == 0 && !c->base[0]) ? P_KEEP : c->dstate;   /* a base loop keeps its one line in the cache */
    for (int r = 0; r < RUNS; r++)
    {
        if (c->type == 0 || c->type == 3) fn(1);                 /* the loop's own code into the instruction cache */
        prep(ds, c->vbase, c->scatter, c->type == 1 || c->type == 2);
        if (line >= 0) vi_wait_line(line);
        if (c->type == 2) fn(0);                                 /* warm: everything the chain touches is in the caches */
        t[r] = fn(N_EV);
    }
    for (int r = 0; r < RUNS; r++) tprintf("C\t%s\t%s\t%d\t%lu\n", cond, c->name, r, (unsigned long)t[r]);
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
    /* instruction cache indices (16 KiB): our own code is around prep() (P); the chains of lines following each other
       take P + 0x1000 to P + 0x3000, the generated function P + 0x3000 */
    { uint32_t p = (uint32_t)(uintptr_t)&prep & 0x3FE0u;
      chain_off = (p + 0x1000u) & 0x3FE0u;
      code_at = ((uint32_t)(uintptr_t)codearea & ~0x3FFFu) + ((p + 0x3000u) & 0x3FE0u);
      if (code_at < (uint32_t)(uintptr_t)codearea) code_at += 0x4000u; }
    show("results go to the SD card.\nthe screen is black for a few seconds, then blue when done\n");
    wait_ms(3000);
    display_close();
    set_VI_interrupt(0, 0);                 /* libdragon's vertical-blank handler would rewrite the VI registers */
    wait_ms(100);
    status_fill(0, 0x07C1);

    tprintf("# cpu_timing v" VERSION " - what a cache line transfer costs the CPU, by where the line is in RDRAM. RCP idle, no AI. %d events per run, %d runs\n", N_EV, RUNS);
    tprintf("# tv_type\t%s\n# memory_size\t%d\n", tv[get_tv_type() % 3], get_memory_size());
    tprintf("# C lines: condition (vi_off = VI_CTRL 0; vi_pic = the VI on in the game's mode (CTRL %04lX), run started on half-line 100; vi_blank = the same, started on half-line 520), case, run, COP0 Count ticks (46.875 MHz; 1 tick = 2 CPU cycles)\n", (unsigned long)GAME_VI_CTRL);
    tprintf("# D lines: case, kind (0 data loop, 1 chain of code, 2 the chain warm, 3 COP0 loop), events, base case (the same loop without the transfers), what it is\n");
    tprintf("# chains of lines following each other start %04lX into their region; generated function at %08lX, prep() at %08lX, code area %08lX, status picture %06lX, chase buffer %06lX\n", (unsigned long)chain_off, (unsigned long)code_at, (unsigned long)(uintptr_t)&prep, (unsigned long)(uintptr_t)codearea, (unsigned long)PhysicalAddr(status_fb), (unsigned long)PhysicalAddr(chasebuf));
    for (int i = 0; i < N_CASES; i++) tprintf("D\t%s\t%d\t%d\t%s\t%s\n", cases[i].name, cases[i].type, cases[i].events, cases[i].base, cases[i].what);

    disable_interrupts();
    vi_wait_line(516); HW_VI_CTRL = 0;
    { uint32_t tw = get_ticks(); while ((uint32_t)(get_ticks() - tw) < 3 * 781250u) {} }
    { uint32_t p1 = vi_probe(), p2 = vi_probe(); tprintf("# VI_CTRL = 0: probe %lu %lu\n", (unsigned long)p1, (unsigned long)p2); }
    vi_log_regs("registers with the VI off");
    for (int i = 0; i < N_CASES; i++) run_case(&cases[i], "vi_off", -1);
    { uint32_t p1 = vi_probe(); tprintf("# VI_CTRL = 0, after the cases: probe %lu\n", (unsigned long)p1); }

    vi_switch_on();
    { uint32_t tw = get_ticks(); while ((uint32_t)(get_ticks() - tw) < 2 * 781250u) {} }
    { vi_wait_line(100); uint32_t p1 = vi_probe(); vi_wait_line(100); uint32_t p2 = vi_probe(); tprintf("# VI on: probe inside the picture %lu %lu\n", (unsigned long)p1, (unsigned long)p2); }
    vi_log_regs("registers with the VI on");
    for (int i = 0; i < N_CASES; i++) run_case(&cases[i], "vi_pic", 100);
    for (int i = 0; i < N_CASES; i++) run_case(&cases[i], "vi_blank", 520);
    { vi_wait_line(100); uint32_t p1 = vi_probe(); tprintf("# VI on, after the cases: probe inside the picture %lu\n", (unsigned long)p1); }
    prep(P_INV, 0, 0, 1);
    enable_interrupts();

    int saved = save_to_sd();
    printf("MEASURED\n"); printf(saved ? "SAVED\n" : "SD WRITE FAILED\n");
    fputs("---- RESULTS ----\n", stdout); fwrite(outbuf, 1, outlen, stdout); fputs("---- END ----\n", stdout);
    status_fill(40, saved ? 0x003F : 0xFFC1);   /* blue = done and saved, yellow = done but not saved */
    printf("DONE\n");
    for (;;) {}
}
