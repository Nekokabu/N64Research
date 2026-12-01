/*
 * cpu_timing v20 - what single VR4300 instructions and an exception round trip cost
 *
 * The RCP is idle. Generated loops of 256 rounds, timed with the COP0 Count (1 tick = 2 CPU cycles): the body is four
 * instructions (or two pairs) of one kind - loads and stores of every width, the unaligned ones, FPU moves and
 * control registers, HI/LO, multiplies and divides, shifts, branches and jumps of every kind, COP0 moves, cache
 * operations, uncached RDRAM and RCP register accesses. Everything the loops touch is in the caches (VI_CTRL = 0).
 * Then, with the VI running, inside the vertical blanking: a syscall exception and an SP interrupt through libdragon's
 * handlers (the full register save and restore of an operating system's exception path), warm and with empty caches.
 *
 * The ROM is linked at 0x80600000 (n64_high.ld). Needs 8 MiB.
 * Results: sd:/rdp_timing/cpu_timing_v20_NNN.txt
 */
#include <libdragon.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <malloc.h>
#include <errno.h>
#include <sys/stat.h>

#define VERSION "20"      /* one place: the title, the header line and the name of the result file all use it */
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
static timed_fn gen_iloop(const uint32_t *body, int words)
{
    cw = (volatile uint32_t *)(code_at | 0xA0000000u);
    e_rrr(R_T5, R_RA, 0, OP_ADDU);
    e_rrr(R_V1, R_A0, 0, OP_ADDU);
    e_li(R_A1, (uint32_t)(uintptr_t)scratch); e_li(R_A2, 0xA0400000u); e_li(R_A3, 0xA4300000u); e_li(R_T6, 0xA4040000u);
    e_li(R_T0, 0x12345678u); e_li(R_T1, 0x35u);
    E(0x40000000u | R_T4 << 16 | 12 << 11);                      /* mfc0 t4, Status */
    E(0x44400000u | R_T3 << 16 | 31 << 11);                      /* cfc1 t3, $31 */
    E(0xD4000000u | R_A1 << 21 | 2 << 16 | 0);                   /* ldc1 f2, 0(a1) */
    E(0xD4000000u | R_A1 << 21 | 4 << 16 | 8);                   /* ldc1 f4, 8(a1) */
    volatile uint32_t *fix8 = cw; e_li(R_T8, 0);
    volatile uint32_t *fix9 = cw; e_li(R_T9, 0);
    e_pad();
    E(0x40000000u | R_T7 << 16 | 9 << 11);                       /* mfc0 t7, Count */
    volatile uint32_t *loop = cw;
    for (int i = 0; i < words; i++) E(body[i]);
    E(0x24000000u | R_V1 << 21 | R_V1 << 16 | 0xFFFF);
    { int32_t off = (int32_t)(loop - (cw + 1)); E(0x14000000u | R_V1 << 21 | ((uint32_t)off & 0xFFFF)); }
    E(0);
    E(0x40000000u | R_V0 << 16 | 9 << 11);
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
typedef struct { const char *name, *base; uint32_t body[4]; const char *what; } case_t;
static const case_t cases[] = {
    { "nop4",       "",     X4(NOP),                              "four nops (the loop itself)" },
    { "addu4",      "nop4", X4(R_(T0, T1, T2, 0, 0x21)),          "addu t2, t0, t1" },
    { "lw4",        "nop4", X4(LD_(0x23, 0)),                     "lw (result not used)" },
    { "lw_use",     "nop4", X2(LD_(0x23, 0), ADDU_T3),            "lw t2; addu t3, t2, t2" },
    { "lw_nop_use", "nop4", { LD_(0x23, 0), NOP, ADDU_T3, NOP },  "lw t2; nop; addu t3, t2, t2; nop" },
    { "sw4",        "nop4", X4(ST_(0x2B, 0)),                     "sw" },
    { "sw_nop",     "nop4", X2(ST_(0x2B, 0), NOP),                "sw; nop" },
    { "sw_lw",      "nop4", X2(ST_(0x2B, 0), LD_(0x23, 4)),       "sw; lw" },
    { "ld4",        "nop4", X4(LD_(0x37, 0)),                     "ld" },
    { "sd4",        "nop4", X4(ST_(0x3F, 0)),                     "sd" },
    { "sd_ld",      "nop4", X2(ST_(0x3F, 0), LD_(0x37, 8)),       "sd; ld" },
    { "lb4",        "nop4", X4(LD_(0x20, 1)),                     "lb" },
    { "lbu4",       "nop4", X4(LD_(0x24, 1)),                     "lbu" },
    { "lh4",        "nop4", X4(LD_(0x21, 2)),                     "lh" },
    { "lwu4",       "nop4", X4(LD_(0x27, 0)),                     "lwu" },
    { "sb4",        "nop4", X4(ST_(0x28, 1)),                     "sb" },
    { "sh4",        "nop4", X4(ST_(0x29, 2)),                     "sh" },
    { "lwl_lwr",    "nop4", X2(LD_(0x22, 1), LD_(0x26, 4)),       "lwl t2, 1; lwr t2, 4 (an unaligned load)" },
    { "swl_swr",    "nop4", X2(ST_(0x2A, 1), ST_(0x2E, 4)),       "swl; swr" },
    { "ldl_ldr",    "nop4", X2(LD_(0x1A, 1), LD_(0x1B, 8)),       "ldl; ldr" },
    { "sdl_sdr",    "nop4", X2(ST_(0x2C, 1), ST_(0x2D, 8)),       "sdl; sdr" },
    { "lwc1_4",     "nop4", X4(I_(0x31, A1, 2, 0)),               "lwc1 f2" },
    { "swc1_4",     "nop4", X4(I_(0x39, A1, 2, 16)),              "swc1 f2" },
    { "ldc1_4",     "nop4", X4(I_(0x35, A1, 2, 0)),               "ldc1 f2" },
    { "sdc1_4",     "nop4", X4(I_(0x3D, A1, 2, 16)),              "sdc1 f2" },
    { "sdc1_ldc1",  "nop4", X2(I_(0x3D, A1, 2, 16), I_(0x35, A1, 4, 8)), "sdc1 f2; ldc1 f4" },
    { "mfc1_4",     "nop4", X4(0x44000000u | T2 << 16 | 2 << 11), "mfc1 t2, f2" },
    { "mfc1_use",   "nop4", X2(0x44000000u | T2 << 16 | 2 << 11, ADDU_T3), "mfc1 t2, f2; addu t3, t2, t2" },
    { "mtc1_4",     "nop4", X4(0x44800000u | T0 << 16 | 6 << 11), "mtc1 t0, f6" },
    { "dmfc1_4",    "nop4", X4(0x44200000u | T2 << 16 | 2 << 11), "dmfc1" },
    { "dmtc1_4",    "nop4", X4(0x44A00000u | T0 << 16 | 6 << 11), "dmtc1" },
    { "cfc1_4",     "nop4", X4(0x44400000u | T2 << 16 | 31 << 11), "cfc1 t2, $31" },
    { "ctc1_4",     "nop4", X4(0x44C00000u | T3 << 16 | 31 << 11), "ctc1 t3, $31 (the value it has)" },
    { "cfc1_ctc1",  "nop4", X2(0x44400000u | T2 << 16 | 31 << 11, 0x44C00000u | T3 << 16 | 31 << 11), "cfc1; ctc1" },
    { "mfhi4",      "nop4", X4(R_(0, 0, T2, 0, 0x10)),            "mfhi" },
    { "mflo4",      "nop4", X4(R_(0, 0, T2, 0, 0x12)),            "mflo" },
    { "mthi4",      "nop4", X4(R_(T0, 0, 0, 0, 0x11)),            "mthi" },
    { "mtlo4",      "nop4", X4(R_(T0, 0, 0, 0, 0x13)),            "mtlo" },
    { "mult",       "nop4", W3(R_(T0, T1, 0, 0, 0x18)),           "mult; three nops" },
    { "mult_mflo",  "nop4", { R_(T0, T1, 0, 0, 0x18), R_(0, 0, T2, 0, 0x12), NOP, NOP }, "mult; mflo" },
    { "multu",      "nop4", W3(R_(T0, T1, 0, 0, 0x19)),           "multu" },
    { "div",        "nop4", W3(R_(T0, T1, 0, 0, 0x1A)),           "div" },
    { "div_mflo",   "nop4", { R_(T0, T1, 0, 0, 0x1A), R_(0, 0, T2, 0, 0x12), NOP, NOP }, "div; mflo" },
    { "divu",       "nop4", W3(R_(T0, T1, 0, 0, 0x1B)),           "divu" },
    { "dmult",      "nop4", W3(R_(T0, T1, 0, 0, 0x1C)),           "dmult" },
    { "dmultu",     "nop4", W3(R_(T0, T1, 0, 0, 0x1D)),           "dmultu" },
    { "ddiv",       "nop4", W3(R_(T0, T1, 0, 0, 0x1E)),           "ddiv" },
    { "ddivu",      "nop4", W3(R_(T0, T1, 0, 0, 0x1F)),           "ddivu" },
    { "sll4",       "nop4", X4(R_(0, T0, T2, 3, 0x00)),           "sll" },
    { "srlv4",      "nop4", X4(R_(T1, T0, T2, 0, 0x06)),          "srlv" },
    { "dsll4",      "nop4", X4(R_(0, T0, T2, 3, 0x38)),           "dsll" },
    { "dsll32_4",   "nop4", X4(R_(0, T0, T2, 3, 0x3C)),           "dsll32" },
    { "dsra32_4",   "nop4", X4(R_(0, T0, T2, 3, 0x3F)),           "dsra32" },
    { "dsllv4",     "nop4", X4(R_(T1, T0, T2, 0, 0x14)),          "dsllv" },
    { "daddu4",     "nop4", X4(R_(T0, T1, T2, 0, 0x2D)),          "daddu" },
    { "slt4",       "nop4", X4(R_(T0, T1, T2, 0, 0x2A)),          "slt" },
    { "lui_ori",    "nop4", X2(I_(0x0F, 0, T2, 0x1234), I_(0x0D, T2, T2, 0x5678)), "lui; ori" },
    { "beq_taken",  "nop4", { I_(0x04, 0, 0, 2), NOP, NOP, NOP }, "beq taken over one instruction" },
    { "bne_not",    "nop4", { I_(0x05, 0, 0, 2), NOP, NOP, NOP }, "bne not taken" },
    { "beql_taken", "nop4", { I_(0x14, 0, 0, 2), NOP, NOP, NOP }, "beql taken" },
    { "bnel_not",   "nop4", { I_(0x15, 0, 0, 2), NOP, NOP, NOP }, "bnel not taken (the delay slot is nullified)" },
    { "bgezal",     "nop4", { I_(0x01, 0, 0x11, 2), NOP, NOP, NOP }, "bgezal taken" },
    { "j",          "nop4", { X_J, NOP, NOP, NOP },               "j over one instruction" },
    { "jr_t8",      "nop4", { R_(T8, 0, 0, 0, 0x08), NOP, NOP, NOP }, "jr t8 over one instruction" },
    { "jal_jr",     "nop4", { X_JAL, NOP, NOP, NOP },             "jal sub (jr ra; nop); two nops" },
    { "jalr_jr",    "nop4", { R_(T9, 0, 31, 0, 0x09), NOP, NOP, NOP }, "jalr t9 (jr ra; nop); two nops" },
    { "mfc0_sw",    "nop4", X2(MFC0(13), I_(0x2B, A1, T2, 0)),    "mfc0 t2, Cause; sw t2" },
    { "mfc0_nop_use", "nop4", { MFC0(13), NOP, ADDU_T3, NOP },    "mfc0 t2, Cause; nop; addu t3, t2, t2; nop" },
    { "mfc0_epc_use", "nop4", X2(MFC0(14), ADDU_T3),              "mfc0 t2, EPC; addu t3, t2, t2" },
    { "mtc0_epc4",  "nop4", X4(MTC0(T0, 14)),                     "mtc0 t0, EPC" },
    { "mtc0_mfc0",  "nop4", X2(MTC0(T4, 12), MFC0(12)),           "mtc0 t4, Status; mfc0 t2, Status" },
    { "mtc0_nop",   "nop4", X2(MTC0(T4, 12), NOP),                "mtc0 t4, Status; nop" },
    { "cache_wb_clean", "nop4", { LD_(0x23, 0), I_(0x2F, A1, 0x19, 0), NOP, NOP }, "lw; cache Hit_Write_Back_D on the clean line" },
    { "cache_wb_dirty", "nop4", { ST_(0x2B, 0), I_(0x2F, A1, 0x19, 0), NOP, NOP }, "sw; cache Hit_Write_Back_D (the line is written back)" },
    { "cache_inv_i",    "nop4", { I_(0x2F, A1, 0x10, 0), NOP, NOP, NOP },          "cache Hit_Invalidate_I on an address that is not in the cache" },
    { "uc_lw",      "nop4", W3(I_(0x23, A2, T2, 0)),              "lw from uncached RDRAM; three nops" },
    { "uc_lw2",     "nop4", { I_(0x23, A2, T2, 0), I_(0x23, A2, T2, 4), NOP, NOP }, "two of them" },
    { "uc_sw",      "nop4", W3(I_(0x2B, A2, T0, 0)),              "sw to uncached RDRAM; three nops" },
    { "uc_sw4",     "nop4", { I_(0x2B, A2, T0, 0), I_(0x2B, A2, T0, 4), I_(0x2B, A2, T0, 8), I_(0x2B, A2, T0, 12) }, "four of them" },
    { "uc_sw_lw",   "nop4", { I_(0x2B, A2, T0, 0), I_(0x23, A2, T2, 16), NOP, NOP }, "uncached sw; uncached lw" },
    { "uc_lw_far",  "nop4", { I_(0x23, A2, T2, 0), I_(0x23, A2, T2, 0x4000), NOP, NOP }, "two uncached lw 16 KiB apart" },
    { "mi_lw",      "nop4", W3(I_(0x23, A3, T2, 8)),              "lw MI_INTR; three nops" },
    { "mi_lw2",     "nop4", { I_(0x23, A3, T2, 8), I_(0x23, A3, T2, 8), NOP, NOP }, "two of them" },
    { "sp_lw",      "nop4", W3(I_(0x23, T6, T2, 0x10)),           "lw SP_STATUS; three nops" },
    { "sp_lw2",     "nop4", { I_(0x23, T6, T2, 0x10), I_(0x23, T6, T2, 0x10), NOP, NOP }, "two of them" },
    { "sp_lw_use",  "nop4", { I_(0x23, T6, T2, 0x10), I_(0x0C, T2, T2, 1), NOP, NOP }, "lw SP_STATUS; andi t2, t2, 1" },
    { "mi_sw",      "nop4", W3(I_(0x2B, A3, 0, 0xC)),             "sw zero, MI_MASK (nothing changes); three nops" },
    { "mi_sw_lw",   "nop4", { I_(0x2B, A3, 0, 0xC), I_(0x23, A3, T2, 8), NOP, NOP }, "sw MI_MASK; lw MI_INTR" },
    { "mi_sw_fill", "nop4", { I_(0x2B, A3, 0, 0xC), LD_(0x23, 0), NOP, NOP }, "sw MI_MASK; lw from the cached line" },
};
#define N_CASES ((int)(sizeof cases / sizeof cases[0]))

static void __attribute__((noinline)) run_case(const case_t *c)
{
    uint32_t t[RUNS];
    prep(P_INV, 0, 0, 0);
    timed_fn fn = gen_iloop(c->body, 4);
    prep(P_INV, 0, 0, 1);
    for (int r = 0; r < RUNS; r++) { fn(2); t[r] = fn(N_EV); }
    for (int r = 0; r < RUNS; r++) tprintf("C\tvi_off\t%s\t%d\t%lu\n", c->name, r, (unsigned long)t[r]);
}

/* ---- exception round trips through libdragon ---------------------------------------------------------- */
static volatile uint32_t sys_count, sp_count;
static void sys_handler(exception_t *exc, uint32_t code) { (void)exc; (void)code; sys_count++; }
static void sp_handler(void) { sp_count++; }
static uint32_t __attribute__((noinline)) time_syscall(int fire)
{
    uint32_t t0 = C0_COUNT();
    if (fire) __asm__ volatile ("syscall 0x55");
    return C0_COUNT() - t0;
}
static uint32_t __attribute__((noinline)) time_spirq(int fire)
{
    uint32_t t0 = C0_COUNT();
    if (fire) HW_SP_STATUS = 0x10;                       /* set the SP interrupt: libdragon's handler clears it and calls sp_handler */
    __asm__ volatile (".rept 64\nnop\n.endr");
    return C0_COUNT() - t0;
}
static void run_x(const char *name, uint32_t (*f)(int), int fire, int cold)
{
    uint32_t t[16]; int n = cold ? RUNS : 16;
    for (int r = 0; r < n; r++)
    {
        if (cold) prep(P_INV, 0, 0, 1); else f(fire);
        vi_wait_line(520);
        t[r] = f(fire);
    }
    for (int r = 0; r < n; r++) tprintf("X\t%s\t%d\t%lu\n", name, r, (unsigned long)t[r]);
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
    { double *d = (double *)scratch; d[0] = 1.5; d[1] = 2.5; }
    /* the generated function: 8 KiB of instruction cache index away from prep() and the code around it */
    { uint32_t p = (uint32_t)(uintptr_t)&prep & 0x3FE0u;
      code_at = ((uint32_t)(uintptr_t)codearea & ~0x3FFFu) + ((p + 0x2000u) & 0x3FE0u);
      if (code_at < (uint32_t)(uintptr_t)codearea) code_at += 0x4000u; }
    register_syscall_handler(sys_handler, 0x55, 0x55);
    register_SP_handler(sp_handler);
    show("results go to the SD card.\nthe screen is black for a few seconds, then blue when done\n");
    wait_ms(3000);
    display_close();
    set_VI_interrupt(0, 0);                 /* libdragon's vertical-blank handler would rewrite the VI registers */
    wait_ms(100);
    status_fill(0, 0x07C1);

    tprintf("# cpu_timing v" VERSION " - single instructions and exception round trips. RCP idle. %d rounds per run, %d runs\n", N_EV, RUNS);
    tprintf("# tv_type\t%s\n# memory_size\t%d\n", tv[get_tv_type() % 3], get_memory_size());
    tprintf("# C lines: condition (vi_off = VI_CTRL 0), case, run, COP0 Count ticks of 256 rounds of the body + addiu / bne / nop (46.875 MHz; 1 tick = 2 CPU cycles)\n");
    tprintf("# D lines: case, kind, rounds, base case, what the four instructions of the body are\n");
    tprintf("# X lines (the VI on in the game's mode, started on half-line 520 = inside the blanking): case, run, ticks. sys_base / irq_base = the timed stretch alone; sys = one syscall through libdragon's exception handler; irq = one SP interrupt (SP_STATUS set-interrupt bit written) through libdragon's interrupt handler, over 64 nops; _cold = both caches emptied before (3 runs), otherwise the same thing run just before (16 runs)\n");
    tprintf("# generated function at %08lX, prep() at %08lX, line %08lX, status picture %06lX\n", (unsigned long)code_at, (unsigned long)(uintptr_t)&prep, (unsigned long)(uintptr_t)scratch, (unsigned long)PhysicalAddr(status_fb));
    for (int i = 0; i < N_CASES; i++) tprintf("D\t%s\t3\t%d\t%s\t%s\n", cases[i].name, N_EV, cases[i].base, cases[i].what);

    disable_interrupts();
    vi_wait_line(516); HW_VI_CTRL = 0;
    { uint32_t tw = get_ticks(); while ((uint32_t)(get_ticks() - tw) < 3 * 781250u) {} }
    { uint32_t p1 = vi_probe(), p2 = vi_probe(); tprintf("# VI_CTRL = 0: probe %lu %lu\n", (unsigned long)p1, (unsigned long)p2); }
    for (int i = 0; i < N_CASES; i++) run_case(&cases[i]);
    { uint32_t p1 = vi_probe(); tprintf("# VI_CTRL = 0, after the cases: probe %lu\n", (unsigned long)p1); }

    vi_switch_on();
    { uint32_t tw = get_ticks(); while ((uint32_t)(get_ticks() - tw) < 2 * 781250u) {} }
    { vi_wait_line(100); uint32_t p1 = vi_probe(); tprintf("# VI on: probe inside the picture %lu\n", (unsigned long)p1); }
    prep(P_INV, 0, 0, 1);
    run_x("sys_base", time_syscall, 0, 0);
    run_x("sys", time_syscall, 1, 0);
    run_x("sys_base_cold", time_syscall, 0, 1);
    run_x("sys_cold", time_syscall, 1, 1);
    enable_interrupts();                    /* the VI is on again; its interrupt stays masked */
    set_SP_interrupt(1);
    run_x("irq_base", time_spirq, 0, 0);
    run_x("irq", time_spirq, 1, 0);
    run_x("irq_base_cold", time_spirq, 0, 1);
    run_x("irq_cold", time_spirq, 1, 1);
    set_SP_interrupt(0);
    tprintf("# syscalls handled %lu, SP interrupts handled %lu\n", (unsigned long)sys_count, (unsigned long)sp_count);

    int saved = save_to_sd();
    printf("MEASURED\n"); printf(saved ? "SAVED\n" : "SD WRITE FAILED\n");
    fputs("---- RESULTS ----\n", stdout); fwrite(outbuf, 1, outlen, stdout); fputs("---- END ----\n", stdout);
    status_fill(40, saved ? 0x003F : 0xFFC1);   /* blue = done and saved, yellow = done but not saved */
    printf("DONE\n");
    for (;;) {}
}
