/*
 * rdp_timing v9 - real game display lists, the CPU under RDP load (part 2), SP DMA
 *
 * The ares RDP model built from v3-v8 still leaves Donkey Kong 64 and Beetle Adventure
 * Racing pulling in opposite directions. Three things decide where the remaining error is:
 *
 *   R  replay complete display lists captured from both games (one frame each, with the
 *      depth buffer they started from) and read DPC_CLOCK: the RDP cost of a real frame,
 *      with no model in between. VI off, VI on, and VI on with the CPU chasing pointers
 *      at the same time (both the RDP slowdown and the CPU slowdown of a real frame).
 *      Needs 8 MiB (the lists address up to 6 MiB; they are moved up by a multiple of
 *      1 MiB when they would overlap this program, which keeps the 64-byte and 2 KiB
 *      phases of every address).
 *   F  what v8 could not measure: dependent (random) cache fills while the RDP draws,
 *      random cached writes, a game-like mixed loop, and RDP loads that v8 lacked
 *      (texture loading, 2-cycle mode).
 *   S  SP DMA: RDRAM->DMEM and DMEM->RDRAM, 8 B .. 4 KiB, idle and while the RDP draws.
 *
 * VI on (progress on screen) unless a line says otherwise, 3 runs per case, smallest kept.
 * Results: sd:/rdp_timing/rdp_timing_v<VERSION>_NNN.txt (the name is built from VERSION below)
 * Buttons at power-on: A = R only, B = F only, Z = S only, nothing = R, F, S
 */

#include <libdragon.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <errno.h>
#include <inttypes.h>
#include <sys/stat.h>
#include <unistd.h>

#define VERSION     "75"
#define RUNS        3
#define FB_W        320
#define FB_H        240
#define ZB_DEFAULT  0x4B000     /* default depth buffer offset: after two 320x240x16 colour buffers */

/* --- hardware registers ------------------------------------------------- */

#define REG(a)          (*(volatile uint32_t *)(a))
#define HW_SP_MEM_ADDR  REG(0xA4040000)
#define HW_SP_DRAM_ADDR REG(0xA4040004)
#define HW_SP_RD_LEN    REG(0xA4040008)
#define HW_SP_WR_LEN    REG(0xA404000C)
#define HW_SP_STATUS    REG(0xA4040010)
#define HW_DPC_START    REG(0xA4100000)
#define HW_DPC_END      REG(0xA4100004)
#define HW_DPC_CURRENT  REG(0xA4100008)
#define HW_DPC_STATUS   REG(0xA410000C)
#define HW_DPC_CLOCK    REG(0xA4100010)
#define HW_DPC_BUFBUSY  REG(0xA4100014)
#define HW_DPC_PIPEBUSY REG(0xA4100018)
#define HW_DPC_TMEM     REG(0xA410001C)
#define HW_MI_MODE      REG(0xA4300000)
#define HW_MI_VERSION   REG(0xA4300004)
#define HW_MI_INTR      REG(0xA4300008)
#define HW_VI_CTRL      REG(0xA4400000)

#define DPC_CLR_XBUS        0x001
#define DPC_CLR_FREEZE      0x004
#define DPC_CLR_FLUSH       0x010
#define DPC_CLR_COUNTERS    0x3C0
#define DPC_PENDING         0x600
#define MI_INTR_DP          0x20
#define MI_CLEAR_DP_INT     0x800
#define SPSTAT_DMA_BUSY     0x00C

/* --- RDP command encoders ---------------------------------------------- */

#define CMD(op)         ((uint64_t)(op) << 56)
#define FX2(v)          ((uint64_t)((v) * 4) & 0xFFF)  /* 10.2 fixed point */

enum { FMT_RGBA = 0, FMT_CI = 2, FMT_I = 4 };
enum { SZ_4 = 0, SZ_8 = 1, SZ_16 = 2, SZ_32 = 3 };

typedef struct { uint64_t *p, *start; } cbuf_t;
static inline void emit(cbuf_t *c, uint64_t w) { *c->p++ = w; }
static void sync_full(cbuf_t *c) { emit(c, CMD(0x29)); }
static void sync_pipe(cbuf_t *c) { emit(c, CMD(0x27)); }
static void sync_load(cbuf_t *c) { emit(c, CMD(0x26)); }

static void set_color_image(cbuf_t *c, int size, int width, uint32_t addr)
{
    emit(c, CMD(0x3F) | (uint64_t)FMT_RGBA << 53 | (uint64_t)size << 51 | (uint64_t)(width - 1) << 32 | addr);
}
static void set_mask_image(cbuf_t *c, uint32_t addr) { emit(c, CMD(0x3E) | addr); }
static void set_texture_image(cbuf_t *c, int fmt, int size, int width, uint32_t addr)
{
    emit(c, CMD(0x3D) | (uint64_t)fmt << 53 | (uint64_t)size << 51 | (uint64_t)(width - 1) << 32 | addr);
}
static void set_tile(cbuf_t *c, int tile, int fmt, int size, int line, int tmem, int mask_t, int mask_s)
{
    emit(c, CMD(0x35) | (uint64_t)fmt << 53 | (uint64_t)size << 51 | (uint64_t)line << 41
         | (uint64_t)tmem << 32 | (uint64_t)tile << 24 | (uint64_t)mask_t << 14 | (uint64_t)mask_s << 4);
}
static void tile_cmd(cbuf_t *c, int op, int tile, int sl, int tl, int sh, int th)
{
    emit(c, CMD(op) | FX2(sl) << 44 | FX2(tl) << 32 | (uint64_t)tile << 24 | FX2(sh) << 12 | FX2(th));
}
#define load_tile(c, t, sl, tl, sh, th)     tile_cmd(c, 0x34, t, sl, tl, sh, th)
#define set_tile_size(c, t, sl, tl, sh, th) tile_cmd(c, 0x32, t, sl, tl, sh, th)
static void load_block(cbuf_t *c, int tile, int texels, int dxt)
{
    emit(c, CMD(0x33) | (uint64_t)tile << 24 | (uint64_t)(texels - 1) << 12 | (uint64_t)dxt);
}
static void set_scissor(cbuf_t *c) { emit(c, CMD(0x2D) | FX2(FB_W) << 12 | FX2(FB_H)); }
static void set_prim_depth(cbuf_t *c, int z) { emit(c, CMD(0x2E) | (uint64_t)z << 16); }

typedef struct { int a, b, c, d, aa, ab, ac, ad; } comb_t;
static uint64_t combine_cmd(comb_t c0, comb_t c1)
{
    return CMD(0x3C)
        | (uint64_t)c0.a << 52 | (uint64_t)c0.c << 47 | (uint64_t)c0.aa << 44 | (uint64_t)c0.ac << 41
        | (uint64_t)c1.a << 37 | (uint64_t)c1.c << 32 | (uint64_t)c0.b << 28 | (uint64_t)c1.b << 24
        | (uint64_t)c1.aa << 21 | (uint64_t)c1.ac << 18 | (uint64_t)c0.d << 15 | (uint64_t)c0.ab << 12
        | (uint64_t)c0.ad << 9 | (uint64_t)c1.d << 6 | (uint64_t)c1.ab << 3 | (uint64_t)c1.ad;
}
static const comb_t CC_PRIM     = { 15, 15, 31, 3, 7, 7, 7, 3 };
static const comb_t CC_TEXPRIM  = {  1, 15,  3, 7, 1, 7, 3, 7 };
static const comb_t CC_COMBENV  = {  0, 15,  5, 7, 0, 7, 5, 7 };

#define OM_1CYC         (0u << 20)
#define OM_2CYC         (1u << 20)
#define OM_COPY         (2u << 20)
#define OM_FILL         (3u << 20)
#define OM_BILERP       (1u << 13)
#define OM_BI_LERP01    (3u << 10)
#define OM_NO_DITHER    (0xFu << 4)
#define OM_FORCE_BLEND  (1u << 14)
#define OM_IMAGE_READ   (1u << 6)
#define OM_Z_UPDATE     (1u << 5)
#define OM_Z_COMPARE    (1u << 4)
#define OM_Z_PRIM       (1u << 2)
#define OM_B_M2A_MEM    ((1u << 22) | (1u << 20))

enum { M_FILL16, M_1CYC16, M_1CYC16_BLEND_ZPASS, M_2CYC16_BLEND_ZPASS, M_1CYC16_TEX, M_1CYC16_TEX_BLEND_ZPASS, N_MODES };
enum { F_BLEND = 1, F_Z = 2, F_TEX = 4 };
typedef struct { const char *name; int cyc; int flags; } mode_t_;   /* cyc: 0 fill, 1, 2 */
static const mode_t_ modes[N_MODES] = {
    { "fill16",                 0, 0 },
    { "1cyc16",                 1, 0 },
    { "1cyc16_blend_zpass",     1, F_BLEND | F_Z },
    { "2cyc16_blend_zpass",     2, F_BLEND | F_Z },
    { "1cyc16_tex",             1, F_TEX },
    { "1cyc16_tex_blend_zpass", 1, F_TEX | F_BLEND | F_Z },
};

/* --- buffers --------------------------------------------------------- */

static uint8_t  *arena;             /* colour + depth buffers, 2 KiB aligned */
static size_t    arena_size;
static uint16_t *fb;
static uint16_t *zb;
static int       fb_width = FB_W;
static uint16_t *tex16;             /* 32x32 RGBA16 texture / load source */
static uint8_t  *dma_buf;           /* 64 KiB, SP DMA source/destination */
static cbuf_t    cb_setup, cb_body;
static int       mem_8mb;

/* --- running and measuring ------------------------------------------- */

typedef struct { uint32_t clock, pipebusy, tmem, bufbusy; } meas_t;
static void show(const char *fmt, ...);
static int save_to_sd(void);
static int timed_out;            /* the last list did not finish */
static int rdp_dead;             /* the RDP could not be recovered: skip everything */
static int timeouts;
static uint32_t start_ticks, last_ticks;

static void dp_start_at(uint32_t start, uint32_t end)
{
    uint32_t timeout = 0x400000;
    while (HW_DPC_STATUS & DPC_PENDING)
        if (--timeout == 0) { timed_out = 1; break; }
    HW_DPC_STATUS = DPC_CLR_XBUS;
    HW_DPC_START = start;
    HW_DPC_STATUS = DPC_CLR_COUNTERS;
    start_ticks = get_ticks();
    HW_DPC_END = end;
}
static void dp_start(const cbuf_t *c) { dp_start_at(PhysicalAddr(c->start), PhysicalAddr(c->p)); }
static int rsp_timed_out, rsp_variants_dead;    /* v41 */

/* v41: the same list fed through the XBUS by the RSP (rsp_xbus.S): the RDP reads its commands from DMEM */
DEFINE_RSP_UCODE(rsp_xbus);
static uint32_t xbus_params[8] __attribute__((aligned(16)));
static uint32_t xbus_pace;      /* v53: delay loop iterations after each fifo chunk */
static void dp_start_xbus(uint32_t start, uint32_t end, int chunk, int mode, uint32_t dest)
{
    uint32_t timeout = 0x400000;
    while (HW_DPC_STATUS & DPC_PENDING)
        if (--timeout == 0) { timed_out = 1; break; }
    xbus_params[0] = start; xbus_params[1] = (end - start) / (uint32_t)chunk; xbus_params[2] = (uint32_t)chunk;
    xbus_params[3] = mode == 2 ? 1 : 0; xbus_params[4] = dest; xbus_params[5] = xbus_pace; xbus_params[6] = xbus_params[7] = 0;
    data_cache_hit_writeback_invalidate(xbus_params, sizeof xbus_params);   /* the SP DMA reads RDRAM, not the CPU's cache */
    rsp_load_data(xbus_params, sizeof xbus_params, 0);
    HW_DPC_STATUS = mode == 2 ? DPC_CLR_XBUS : 0x002;          /* fifo: RDRAM; xbus: SET_XBUS_DMEM_DMA */
    HW_DPC_STATUS = DPC_CLR_COUNTERS;
    start_ticks = get_ticks();
    rsp_run_async();
}
/* where the fifo variants' RDRAM output buffer goes: a hole the list does not touch (MGC: above its regions 0x188510-0x680200
 * and below its list at 0x700000; BAR: above its relocated regions, 0x500000-0x6FFFFF; DK64: none big enough) */
static uint32_t fifo_dest(const char *name, uint32_t bytes)
{
    if (strncmp(name, "mgc_", 4) == 0) return bytes <= 0x700000 - 0x680400 ? 0x680400 : 0;
    if (strncmp(name, "bar_", 4) == 0) return bytes <= 0x200000 ? 0x500000 : 0;
    return 0;
}

static void dp_finish(meas_t *m)
{
    uint32_t timeout = 0x1000000;    /* ~2 s */
    while (!(HW_MI_INTR & MI_INTR_DP))
        if (--timeout == 0) { timed_out = 1; break; }
    last_ticks = get_ticks() - start_ticks;
    if (m)
    {
        m->clock    = HW_DPC_CLOCK & 0xFFFFFF;
        m->pipebusy = HW_DPC_PIPEBUSY & 0xFFFFFF;
        m->tmem     = HW_DPC_TMEM & 0xFFFFFF;
        m->bufbusy  = HW_DPC_BUFBUSY & 0xFFFFFF;
    }
    HW_MI_MODE = MI_CLEAR_DP_INT;
}

static int save_to_sd_quiet(void);
static void tprintf(const char *fmt, ...);
static void vi_console(void);
static void on_exception(exception_t *ex);
static void rdp_recover(void)
{
    timeouts++;
    rdp_dead = 1;
    /* no console output from here on: with the RDP hung, libdragon's display_get() would crash */
    tprintf("# RDP TIMEOUT: DP_STATUS 0x%03lX START %06lX END %06lX CURRENT %06lX - stopping, results saved up to here\n",
            (unsigned long)(HW_DPC_STATUS & 0x7FF), (unsigned long)HW_DPC_START, (unsigned long)HW_DPC_END, (unsigned long)HW_DPC_CURRENT);
    vi_console(); enable_interrupts(); save_to_sd_quiet(); disable_interrupts();   /* v68: the console's VI mode back and the file saved before anything is printed: until v67 interrupts were enabled here with the VI still off, which crashes (seen in the emulator), so a timeout on the console left no line in the file */
    fputs("RDP TIMEOUT - STOPPING, SAVED WHAT WE HAVE\n", stdout);
}

static void dp_run(const cbuf_t *c, meas_t *m)
{
    if (rdp_dead) { timed_out = 1; if (m) m->clock = m->pipebusy = m->tmem = 0; return; }
    dp_start(c);
    dp_finish(m);
    if (timed_out) rdp_recover();
}

static void clear_z(uint16_t value, int rows)
{
    uint64_t v = value * 0x0001000100010001ull;
    uint64_t *p = (uint64_t *)zb;
    for (int i = 0; i < fb_width * rows / 4; i++) p[i] = v;
}

/* --- mode setup -------------------------------------------------------- */

static uint64_t other_modes_word(int mode)
{
    const mode_t_ *m = &modes[mode];
    uint32_t hi = OM_BI_LERP01 | OM_NO_DITHER, lo = 0;
    switch (m->cyc)
    {
    case 0: hi = OM_FILL; break;
    case 2: hi |= OM_2CYC; break;
    default: hi |= OM_1CYC; break;
    }
    if (m->flags & F_TEX) hi |= OM_BILERP;
    if (m->flags & F_BLEND) lo |= OM_FORCE_BLEND | OM_IMAGE_READ | OM_B_M2A_MEM;
    if (m->flags & F_Z) lo |= OM_Z_COMPARE | OM_Z_UPDATE | OM_Z_PRIM;
    return CMD(0x2F) | (uint64_t)hi << 32 | lo;
}

static uint64_t combine_word(int mode)
{
    const mode_t_ *m = &modes[mode];
    comb_t c0 = (m->flags & F_TEX) ? CC_TEXPRIM : CC_PRIM;
    comb_t c1 = m->cyc == 2 ? CC_COMBENV : c0;
    return combine_cmd(c0, c1);
}

static void emit_texture_setup(cbuf_t *c)
{
    set_texture_image(c, FMT_RGBA, SZ_16, 32, PhysicalAddr(tex16));
    set_tile(c, 7, FMT_RGBA, SZ_16, 8, 0, 0, 0);
    sync_load(c);
    load_tile(c, 7, 0, 0, 31, 31);
    sync_pipe(c);
    set_tile(c, 0, FMT_RGBA, SZ_16, 8, 0, 5, 5);
    set_tile_size(c, 0, 0, 0, 31, 31);
}

static void run_setup(int mode)
{
    cbuf_t *c = &cb_setup;
    c->p = c->start;
    sync_pipe(c);
    set_color_image(c, SZ_16, fb_width, PhysicalAddr(fb));
    set_mask_image(c, PhysicalAddr(zb));
    set_scissor(c);
    emit(c, CMD(0x3A) | 0xC08040FF);            /* prim color */
    emit(c, CMD(0x3B) | 0x80C0FFFF);            /* env color  */
    set_prim_depth(c, 0x7000);
    emit(c, CMD(0x37) | 0x7BDE7BDEu);           /* fill color */
    if (modes[mode].flags & F_TEX) emit_texture_setup(c);
    else
    {
        set_texture_image(c, FMT_RGBA, SZ_16, 32, PhysicalAddr(tex16));
        set_tile(c, 7, FMT_RGBA, SZ_16, 0, 0, 0, 0);
    }
    emit(c, other_modes_word(mode));
    emit(c, combine_word(mode));
    sync_full(c);
    timed_out = 0;
    dp_run(c, NULL);
}

static void emit_rect(cbuf_t *c, int mode, int x0, int y0, int w, int h)
{
    const mode_t_ *m = &modes[mode];
    int incl = m->cyc == 0;
    uint64_t xl = FX2(x0 + w - incl), yl = FX2(y0 + h - incl), xh = FX2(x0), yh = FX2(y0);
    if (!(m->flags & F_TEX))
        emit(c, CMD(0x36) | xl << 44 | yl << 32 | xh << 12 | yh);
    else
    {
        emit(c, CMD(0x24) | xl << 44 | yl << 32 | xh << 12 | yh);
        emit(c, (uint64_t)(1 << 10) << 16 | (1 << 10));
    }
}

/* --- text output -------------------------------------------------------- */

typedef struct { char *buf; size_t len, cap; } text_t;
static text_t out;

static void tprintf(const char *fmt, ...)
{
    va_list ap;
    if (out.cap - out.len < 1024) return;
    va_start(ap, fmt);
    out.len += vsnprintf(out.buf + out.len, out.cap - out.len, fmt, ap);
    va_end(ap);
}

static void show(const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    fputs(buf, stdout);
    if (strchr(buf, '\n')) console_render();
}

static void progress(const char *fmt, ...)
{
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    console_clear();
    printf("RDP TIMING v" VERSION "\n\n%s\n", buf);
    enable_interrupts();
    console_render();
    disable_interrupts();
}

/* --- generic measurement ----------------------------------------------- */


/* ======================================================================= */
/* R: replay of captured game display lists                                 */
/* ======================================================================= */

/* on 8 MiB consoles the big buffers of this program sit at fixed addresses near the top of RDRAM
 * (below libdragon's 64 KiB stack), so that everything from the heap top up to LIST_BUF_PHYS is
 * free for the replayed lists' colour/depth buffers and textures */
#define LIST_BUF_PHYS   0x700000u       /* the replayed list (prefix + commands) */
#define LIST_BUF_MAX    0x80000u
#define ZCOPY_PHYS      0x780000u       /* copy of the list's initial depth buffer (192 KiB) */
#define OUT_PHYS        0x7B0000u       /* result text (128 KiB) */
#define DMA_PHYS        0x7D0000u       /* SP DMA buffer / pointer chase ring (64 KiB) */
#define RELOC_HIGH      LIST_BUF_PHYS   /* lists' data must end below here ... */
static uint32_t reloc_low;              /* ... and start at or above here (heap top rounded up + margin) */

typedef struct { const char *name; uint32_t vi_ctrl; } rlist_t;
static const rlist_t rlists[] = {
    /* v53: one list of each kind */
    { "mgc_p4_4316.bin", 0x3242 },     /* write-only textured triangles, 640 wide, 351 KiB of commands */
    { "mgc_p5_5075.bin", 0x3242 },     /* the same with larger triangles, 156 KiB */
    { "bar_2316.bin",    0x13012 },    /* 2-cycle depth + blend, 320 wide */
    { "dk64_d6373.bin",  0x13016 },    /* 1-cycle depth + blend, 320 wide */
};
#define N_RLISTS ((int)(sizeof rlists / sizeof rlists[0]))

static uint8_t *zcopy;              /* the depth buffer the list starts from (restored before every run) */
static uint32_t zcopy_bytes, zcopy_addr; static uint8_t *zcopy_cur;
#define ZBIG_PHYS 0x500000u
static uint8_t  stage[16384] __attribute__((aligned(16)));
/* v53: what the loaded list touches (before relocation), its offset, and the colour buffer it draws into */
static uint32_t g_regs[2048][2], g_nregs, g_off, g_color_phys;

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

/* pointer chase for R (built once, over dma_buf's 64 KiB: 4096 nodes of 16 B) */
#define RCHASE_NODES 4096
static uint32_t *rchase;
static uint32_t load_base;         /* v59: RDRAM address of the 64 KiB the CPU loads use (0 = the DMA buffer at 0x7D0000 for data, this ROM's own code for instructions) */
static void (*icode)(void);        /* v59: generated code for the instruction cache load (NULL = big_code) */
/* v59: 1024 cache lines of code at 'phys' (32 KiB): each line jumps to the next, the last returns. The instruction cache
   holds 512 lines, so every line of a pass is a fill, as with big_code, but anywhere in RDRAM. */
static void build_icode(uint32_t phys)
{
    uint32_t *code = (uint32_t *)(0x80000000u | phys);
    for (int i = 0; i < 1024; i++)
    {
        uint32_t *line = code + i * 8;
        uint32_t next = 0x80000000u | (phys + (i + 1) * 32);
        line[0] = i < 1023 ? 0x08000000u | ((next >> 2) & 0x03FFFFFFu) : 0x03E00008u;   /* j next / jr ra */
        for (int k = 1; k < 8; k++) line[k] = 0;                                              /* nop */
    }
    data_cache_hit_writeback_invalidate(code, 32768);
    inst_cache_hit_invalidate(code, 32768);
    icode = (void (*)(void))code;
}
/* v62: the same 1024 lines with a delay loop in each (addiu t0,zero,n / addiu t0,t0,-1 / bne t0,zero,-2 / nop / j next or jr ra / nop) and a return after every 64 lines;
 * called with the entry moving on by 64 lines every time, so that every line is fetched from RDRAM (32 KiB of code against a 16 KiB cache) */
static void build_icode_gap(uint32_t phys, uint32_t n)
{
    uint32_t *code = (uint32_t *)(0x80000000u | phys);
    for (int i = 0; i < 1024; i++)
    {
        uint32_t *line = code + i * 8;
        uint32_t next = 0x80000000u | (phys + (i + 1) * 32);
        line[0] = 0x24080000u | (n & 0xFFFF);      /* addiu t0, zero, n */
        line[1] = 0x2508FFFFu;                     /* addiu t0, t0, -1 */
        line[2] = 0x1500FFFEu;                     /* bne t0, zero, line[1] */
        line[3] = 0;
        line[4] = (i & 63) != 63 ? 0x08000000u | ((next >> 2) & 0x03FFFFFFu) : 0x03E00008u;   /* j next / jr ra */
        line[5] = line[6] = line[7] = 0;
    }
    data_cache_hit_writeback_invalidate(code, 32768);
    inst_cache_hit_invalidate(code, 32768);
    icode = (void (*)(void))code;
}
static void build_rchase(void)
{
    static uint16_t perm[RCHASE_NODES];
    rchase = (uint32_t *)dma_buf;    /* dma_buf is uncached: use the cached alias */
    if (load_base) rchase = (uint32_t *)(0xA0000000u | load_base);   /* v59: the 64 KiB the data loads use */
    rchase = (uint32_t *)CachedAddr(rchase);
    for (int i = 0; i < RCHASE_NODES; i++) perm[i] = i;
    uint32_t rnd = 0xC0FFEE11u;
    for (int i = RCHASE_NODES - 1; i > 0; i--)
    {
        rnd = rnd * 1664525u + 1013904223u;
        int j = (rnd >> 8) % i;
        uint16_t t = perm[i]; perm[i] = perm[j]; perm[j] = t;
    }
    for (int i = 0; i < RCHASE_NODES; i++) rchase[perm[i] * 4] = perm[(i + 1) % RCHASE_NODES];
    data_cache_hit_writeback_invalidate(rchase, RCHASE_NODES * 16);
}

/* load one list file: returns 0 on failure; fills first/last (physical) and the relocation offset */
/* variants: command classes replaced by NOPs (every word of a multi-word command) */
#define V_SYNC   (1u << 0)   /* Sync_Load / Sync_Pipe / Sync_Tile */
#define V_LOAD   (1u << 1)   /* Load_TLUT / Load_Block / Load_Tile */
#define V_TRI    (1u << 2)   /* triangles 08-0F */
#define V_RECT   (1u << 3)   /* Texture_Rectangle(_Flip), Fill_Rectangle */
#define V_STATE  (1u << 4)   /* Set_* (everything else except Sync_Full and NOP) */
/* other-modes patches (applied to every Set_Other_Modes, the carried-over prefix included) */
enum { P_NONE, P_NO_ZCMP, P_NO_AA, P_NO_PERSP, P_NO_LOD, P_1CYC, P_NO_DITHER, P_POINT, P_NO_TLUT, P_NO_CVG, P_NO_IMRD, P_WLIKE, P_NO_ZUPD, P_NO_ATOMIC, P_NO_KEY, P_NO_FBLEND, P_TLUT_ON, P_NO_BILERP, P_2CYC, P_NO_ACMP, P_ATOMIC, P_ACMP_ON, P_DROP_NOZ, P_DROP_Z };   /* v67: P_DROP_* change no mode: the triangles and texture rectangles drawn without / with depth compare or update are replaced by no-ops */
enum { TRI_NONE, TRI_FLAT, TRI_NOSHADE, TRI_NOTEX, TRI_EDGEZ, TRI_VERT, TRI_HALFSLOPE, TRI_DBLSLOPE, TRI_SNAP, TRI_NOSMALL, TRI_ONLYSMALL, TRI_SHRINK, TRI_REVERSE, TRI_INTERLEAVE, TRI_SORTY, TRI_FIRSTHALF, TRI_SECONDHALF, TRI_EVERY2 };
/* zpre: the fill that clears the depth buffer is removed and the depth buffer preset: 1 = 0 (nearest: every depth test fails), 2 = 0xFFFC (farthest: every first
 * draw passes, only the list's own overdraw fails) ... v23's z_near did not remove the fill (bug), so it was the same as full */
/* img: 1 = the colour image moved to COLOR_LOW (below the relocated lists' data, in the first RDRAM megabyte), 2 = the depth image moved up by 1 MiB (BAR only) */
typedef struct { const char *name; uint32_t mask; int om; int tri; int zpre; int img; int chunk; int xbus; } variant_t;   /* v41: chunk = pad the list into chunks of this many bytes; xbus 1 = feed it through the RSP/XBUS, 2 = RSP copies it chunk by chunk into another RDRAM buffer just ahead of the RDP (fifo microcodes) */
#define COLOR_LOW 0x0F5000u
static const variant_t var_pad1k = { "pad1k", 0, P_NONE, TRI_NONE, 0, 0, 1024, 0 };   /* v53: whole commands in 1 KiB chunks */
static const variant_t var_pad344 = { "pad344", 0, P_NONE, TRI_NONE, 0, 0, 344, 0 };  /* v54: in 344 B chunks, the size F3DEX2 flushes */
static const variant_t variants[] = {
    { "full",      0, P_NONE, TRI_NONE, 0, 0, 0, 0 },        /* the list fetched by the RDP from RDRAM */
    { "fifo1k",    0, P_NONE, TRI_NONE, 0, 0, 1024, 2 },     /* the RSP writes it chunk by chunk into an RDRAM output buffer ahead of the RDP (fifo microcodes) */
};
#define N_VARIANTS ((int)(sizeof variants / sizeof variants[0]))
static uint64_t patch_om(uint64_t w, int om)
{
    uint32_t hi = (uint32_t)(w >> 32) & 0xFFFFFF, lo = (uint32_t)w;
    switch (om)
    {
    case P_NO_ZCMP:   lo &= ~(1u << 4); break;
    case P_NO_ZUPD:   lo &= ~(1u << 5); break;
    case P_NO_AA:     lo &= ~(1u << 3); break;
    case P_NO_PERSP:  hi &= ~(1u << 19); break;
    case P_NO_LOD:    hi &= ~(7u << 16); break;
    case P_1CYC:      if (((hi >> 20) & 3) == 1) hi &= ~(3u << 20); break;
    case P_NO_DITHER: hi |= 0xFu << 4; break;
    case P_POINT:     hi &= ~(1u << 13); break;
    case P_NO_TLUT:   hi &= ~(3u << 14); break;
    case P_NO_CVG:    lo &= ~((3u << 12) | (3u << 8) | (1u << 7) | 3u); break;
    case P_NO_IMRD:   lo &= ~(1u << 6); break;
    case P_NO_KEY:    hi &= ~(1u << 8); break;
    case P_NO_FBLEND: lo &= ~(1u << 14); break;
    case P_TLUT_ON:   hi |= 1u << 15; break;
    case P_NO_BILERP: hi &= ~(3u << 10); break;
    case P_2CYC:      if (((hi >> 20) & 3) == 0) hi |= 1u << 20; break;
    case P_NO_ATOMIC: hi &= ~(1u << 23); break;
    case P_NO_ACMP:   lo &= ~3u; break;                                         /* v62: alpha compare (and its dither) off */
    case P_ATOMIC:    hi |= 1u << 23; break;                                    /* v62: ATOMIC_PRIM on */
    case P_ACMP_ON:   if (((hi >> 20) & 3) < 2) lo = (lo & ~2u) | 1u; break;    /* v62: alpha compare against the blend colour's alpha on (1/2-cycle modes) */
    case P_WLIKE:     hi = (hi & (3u << 20)) | OM_BILERP | OM_BI_LERP01 | OM_NO_DITHER;
                       lo &= 0xFFFF0000u | OM_FORCE_BLEND | OM_IMAGE_READ | OM_Z_UPDATE | OM_Z_COMPARE; break;
    default: break;
    }
    return (w & 0xFF00000000000000ull) | (uint64_t)hi << 32 | lo;
}
/* n = the command's words; returns the words to write (always n: dropped words become NOPs) */
static void patch_tri(uint64_t *cmd, int n, int tri)
{
    int code = (int)(cmd[0] >> 56) & 0x3F;
    if (tri >= TRI_VERT)
    {   /* edge geometry: word 0 = lft | YL<<32 | YM<<16 | YH (s14, 11.2), words 1..3 = XL/DxLDy, XH/DxHDy, XM/DxMDy (s32 16.16) */
        int32_t yl = (int32_t)((cmd[0] >> 32) & 0x3FFF), ym = (int32_t)((cmd[0] >> 16) & 0x3FFF), yh = (int32_t)(cmd[0] & 0x3FFF);
        if (yl & 0x2000) yl -= 0x4000;
        if (ym & 0x2000) ym -= 0x4000;
        if (yh & 0x2000) yh -= 0x4000;
        int32_t x[3], dx[3];
        for (int i = 0; i < 3; i++) { x[i] = (int32_t)(uint32_t)(cmd[1 + i] >> 32); dx[i] = (int32_t)(uint32_t)cmd[1 + i]; }
        int rows = (yl - yh + 3) >> 2;
        int drop = 0;
        switch (tri)
        {
        case TRI_VERT:      {   /* vertical edges at the positions the edges have at their mid-heights (an apex-at-top triangle would otherwise collapse) */
                                int64_t dmid = ((int64_t)(yl - yh) / 2), dup = ((int64_t)(ym - yh) / 2), dlo = ((int64_t)(yl - ym) / 2);   /* in 1/4 rows */
                                x[1] = (int32_t)(x[1] + ((int64_t)dx[1] * dmid) / 4);
                                x[2] = (int32_t)(x[2] + ((int64_t)dx[2] * dup) / 4);
                                x[0] = (int32_t)(x[0] + ((int64_t)dx[0] * dlo) / 4);
                                for (int i = 0; i < 3; i++) dx[i] = 0;
                            } break;
        case TRI_HALFSLOPE: for (int i = 0; i < 3; i++) dx[i] /= 2; break;
        case TRI_DBLSLOPE:  for (int i = 0; i < 3; i++) dx[i] *= 2; break;
        case TRI_SNAP:      for (int i = 0; i < 3; i++) x[i] &= ~0xFFFF; break;
        case TRI_NOSMALL:   drop = rows < 4; break;
        case TRI_ONLYSMALL: drop = rows >= 4; break;
        case TRI_SHRINK:    { int32_t ymm = yh + (ym - yh) / 2, yll = yh + (yl - yh) / 2; ym = ymm; yl = yll;
                              int32_t xr = x[1]; for (int i = 0; i < 3; i++) x[i] = xr + (x[i] - xr) / 2; } break;
        }
        if (drop) { for (int i = 0; i < n; i++) cmd[i] = 0; return; }
        cmd[0] = (cmd[0] & 0xFFFFC000C000C000ull) | ((uint64_t)(yl & 0x3FFF) << 32) | ((uint64_t)(ym & 0x3FFF) << 16) | (uint64_t)(yh & 0x3FFF);
        for (int i = 0; i < 3; i++) cmd[1 + i] = (uint64_t)(uint32_t)x[i] << 32 | (uint32_t)dx[i];
        return;
    }
    if (code == 0x0F)           /* shade + texture + depth (22 words) */
    {
        if (tri == TRI_FLAT)
        {
            for (int i = 4; i < 12; i++) if (i != 4 && i != 6) cmd[i] = 0;            /* shade: keep R G B A int and frac */
            for (int i = 12; i < 20; i++) if (i != 12 && i != 14) cmd[i] = 0;         /* texture: keep S T W int and frac */
            cmd[20] &= 0xFFFFFFFF00000000ull; cmd[21] = 0;                            /* depth: keep Z, no slopes */
            return;
        }
        uint64_t t[22]; memcpy(t, cmd, sizeof t);
        int k = 4;
        if (tri == TRI_NOSHADE) { cmd[0] = (cmd[0] & ~CMD(0x3F)) | CMD(0x0B); memcpy(cmd + k, t + 12, 8 * 8); k += 8; memcpy(cmd + k, t + 20, 2 * 8); k += 2; }
        if (tri == TRI_NOTEX)   { cmd[0] = (cmd[0] & ~CMD(0x3F)) | CMD(0x0D); memcpy(cmd + k, t + 4, 8 * 8); k += 8; memcpy(cmd + k, t + 20, 2 * 8); k += 2; }
        if (tri == TRI_EDGEZ)   { cmd[0] = (cmd[0] & ~CMD(0x3F)) | CMD(0x09); memcpy(cmd + k, t + 20, 2 * 8); k += 2; }
        for (; k < n; k++) cmd[k] = 0;
        return;
    }
    if (code == 0x0E)           /* shade + texture, no depth (20 words): what the MGC 2011 demo draws */
    {
        if (tri == TRI_FLAT)
        {
            for (int i = 4; i < 12; i++) if (i != 4 && i != 6) cmd[i] = 0;
            for (int i = 12; i < 20; i++) if (i != 12 && i != 14) cmd[i] = 0;
            return;
        }
        uint64_t t[22]; memcpy(t, cmd, sizeof t);
        int k = 4;
        if (tri == TRI_NOSHADE) { cmd[0] = (cmd[0] & ~CMD(0x3F)) | CMD(0x0A); memcpy(cmd + k, t + 12, 8 * 8); k += 8; }
        if (tri == TRI_NOTEX)   { cmd[0] = (cmd[0] & ~CMD(0x3F)) | CMD(0x0C); memcpy(cmd + k, t + 4, 8 * 8); k += 8; }
        if (tri == TRI_EDGEZ)   { cmd[0] = (cmd[0] & ~CMD(0x3F)) | CMD(0x08); }
        for (; k < n; k++) cmd[k] = 0;
        return;
    }
}
static int nop_class(int code)
{
    if (code >= 0x08 && code <= 0x0F) return V_TRI;
    if (code == 0x24 || code == 0x25 || code == 0x36) return V_RECT;
    if (code == 0x26 || code == 0x27 || code == 0x28) return V_SYNC;
    if (code == 0x30 || code == 0x33 || code == 0x34) return V_LOAD;
    if (code == 0x29 || code == 0x00) return 0;
    return V_STATE;
}

/* v38: the buffered run of triangles lives in the top 128 KiB of the list buffer (0x760000-0x780000: the longest list,
 * dk64_797, ends at 0x756000), so that it does not move the heap top and the relocation range. A run longer than
 * RUN_MAX triangles is flushed in pieces (reordered piecewise). */
#define RUN_MAX 744
#define RUN_PHYS (LIST_BUF_PHYS + LIST_BUF_MAX - 0x20000u)
typedef uint64_t run_cmd_t[22];
#define run_cmd ((run_cmd_t *)(0xA0000000u | RUN_PHYS))
static uint8_t run_len[RUN_MAX]; static int run_n;
static int run_top(int i) { int yh = (int)(run_cmd[i][0] & 0x3FFF); return yh & 0x2000 ? yh - 0x4000 : yh; }
static uint64_t *flush_run(uint64_t *dst, int tri)
{
    static int order[RUN_MAX];
    int n = run_n;
    for (int i = 0; i < n; i++) order[i] = i;
    if (tri == TRI_REVERSE) for (int i = 0; i < n; i++) order[i] = n - 1 - i;
    else if (tri == TRI_INTERLEAVE) { int k = 0; for (int i = 0; i < n; i += 2) order[k++] = i; for (int i = 1; i < n; i += 2) order[k++] = i; }
    else if (tri == TRI_SORTY) { for (int i = 1; i < n; i++) { int v = order[i], j = i; while (j > 0 && run_top(order[j - 1]) > run_top(v)) { order[j] = order[j - 1]; j--; } order[j] = v; } }
    for (int k = 0; k < n; k++)
    {
        int i = order[k];
        int keep = 1;
        if (tri == TRI_FIRSTHALF) keep = k < n / 2 || n == 1;
        if (tri == TRI_SECONDHALF) keep = k >= n / 2;
        if (tri == TRI_EVERY2) keep = (k & 1) == 0;
        for (int q = 0; q < run_len[i]; q++) *dst++ = keep ? run_cmd[i][q] : 0;   /* dropped triangles become NOPs (same list length) */
    }
    run_n = 0;
    return dst;
}

static int tail_pad;     /* v71: 1 = No_Op words after the Sync_Full, as up to v70 */
static int load_list(const char *name, const variant_t *var, uint32_t *first, uint32_t *last, uint32_t *off_out, uint32_t *model, char *info, size_t infolen)
{
    run_n = 0;
    uint32_t variant_mask = var->mask;
    char path[64];
    snprintf(path, sizeof path, "rom:/%s", name);
    int fd = dfs_open(path + 5);     /* dfs_open wants the path without "rom:/" */
    if (fd < 0) { snprintf(info, infolen, "open failed %d", fd); return 0; }
    uint8_t hdr[64];
    if (dfs_read(hdr, 1, 64, fd) != 64 || memcmp(hdr, "RDPL", 4) || be32(hdr + 4) != 2) { dfs_close(fd); snprintf(info, infolen, "bad header"); return 0; }
    uint32_t list_bytes = be32(hdr + 8), color = be32(hdr + 12), zaddr = be32(hdr + 20), zbytes = be32(hdr + 24);
    uint32_t nreg = be32(hdr + 28), cyc = be32(hdr + 32), prefix = be32(hdr + 56);
    (void)color;
    uint32_t total = prefix * 8 + list_bytes;
    if (total > (var->tri >= TRI_REVERSE ? LIST_BUF_MAX - 0x20000 : LIST_BUF_MAX) || zbytes > 0x96000) { dfs_close(fd); snprintf(info, infolen, "too big"); return 0; }

    /* the regions come after the list and the depth buffer: read them first to pick the offset */
    uint32_t lo = 0xFFFFFFFF, hi = 0;
    static uint32_t regs[2048][2]; uint32_t nregs = 0;
    {
        dfs_seek(fd, 64 + total + zbytes, SEEK_SET);
        for (uint32_t r = 0; r < nreg; r++)
        {
            uint8_t e[12];
            if (dfs_read(e, 1, 12, fd) != 12) break;
            uint32_t a = be32(e), b = be32(e + 4), k = be32(e + 8);
            if (k == 2) continue;                       /* generous texture image bound: not a real access */
            if (a < lo) lo = a;
            if (a + b > hi) hi = a + b;
            if (nregs < 2048) { regs[nregs][0] = a; regs[nregs][1] = a + b; nregs++; }
        }
    }
    uint32_t off = 0;
    while (lo + off < reloc_low) off += 0x100000;
    g_nregs = nregs; memcpy(g_regs, regs, sizeof g_regs); g_off = off; g_color_phys = 0;
    if (hi + off > RELOC_HIGH) { dfs_close(fd); snprintf(info, infolen, "no room: %06lX-%06lX", (unsigned long)lo, (unsigned long)hi); return 0; }
    if (zbytes > 0x30000)
        for (uint32_t r = 0; r < nregs; r++)
            if (regs[r][0] + off < ZBIG_PHYS + zbytes && regs[r][1] + off > ZBIG_PHYS)
            { dfs_close(fd); snprintf(info, infolen, "no room for the depth copy: %06lX-%06lX", (unsigned long)(regs[r][0] + off), (unsigned long)(regs[r][1] + off)); return 0; }

    /* list (prefix + commands) into the list buffer, relocating image addresses */
    uint64_t *dst = (uint64_t *)(0xA0000000u | LIST_BUF_PHYS);
    uint64_t *dst0 = dst, *dst_end = (uint64_t *)(0xA0000000u | (LIST_BUF_PHYS + LIST_BUF_MAX));
    dfs_seek(fd, 64, SEEK_SET);
    uint32_t done = 0, pending = 0, nopping = 0, prefix_left = prefix;     /* 'pending' = remaining words of a multi-word command */
    uint64_t cur_om = 0;
    uint32_t cur_color = 0xFFFFFFFF, cur_mask = zaddr;                       /* to tell depth-clearing fills from other rectangles */
    static const uint8_t cmdlen[64] = {
        1, 1, 1, 1, 1, 1, 1, 1, 4, 6,12,14,12,14,20,22,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    };
    uint64_t cmd[22]; int cmdn = 0, cmdcode = 0;
    while (done < total)
    {
        uint32_t n = total - done; if (n > sizeof stage) n = sizeof stage;
        if (dfs_read(stage, 1, n, fd) != (int)n) { dfs_close(fd); snprintf(info, infolen, "read failed"); return 0; }
        for (uint32_t i = 0; i < n; i += 8)
        {
            uint64_t w = (uint64_t)be32(stage + i) << 32 | be32(stage + i + 4);
            if (pending == 0)
            {
                int code = stage[i] & 0x3F;
                pending = cmdlen[code]; cmdcode = code; cmdn = 0;
                if (code == 0x3D || code == 0x3E || code == 0x3F)
                    w = (w & ~0x3FFFFFFull) | ((w + off) & 0x3FFFFFF);
                if (code == 0x3F) cur_color = w & 0x3FFFFFF;        /* after relocation */
                if (code == 0x3F && !prefix_left && cur_color != zaddr + off) g_color_phys = cur_color;   /* v53: the last colour buffer of the list proper */
                if (code == 0x3E) cur_mask = w & 0x3FFFFFF;
                if (var->img == 1 && code == 0x3F && cur_color != zaddr + off) w = (w & ~0x3FFFFFFull) | COLOR_LOW;      /* the drawn colour buffer only */
                if (var->img == 2 && (code == 0x3E || (code == 0x3F && cur_color == zaddr + off))) w = (w & ~0x3FFFFFFull) | ((w + 0x100000) & 0x3FFFFFF);
                if (code == 0x2F && var->om != P_NONE) w = patch_om(w, var->om);
                if (code == 0x2F) cur_om = w;
                int cls = nop_class(code);
                int drop = (cls & variant_mask) != 0;
                if (cls == V_RECT && code == 0x36 && cur_color == cur_mask) drop = var->zpre != 0;   /* a fill into the depth buffer: keep (z_far/z_near: remove) */
                if ((var->om == P_DROP_NOZ || var->om == P_DROP_Z) && ((code >= 0x08 && code <= 0x0F) || code == 0x24 || code == 0x25) && ((cur_om >> 52) & 3) < 2)
                {
                    int z = (cur_om & 0x30) != 0;
                    if (var->om == P_DROP_NOZ ? !z : z) drop = 1;
                }
                nopping = prefix_left == 0 && drop;                   /* the prefix (carried-over state) always stays */
                if (prefix_left) prefix_left--;
            }
            pending--;
            cmd[cmdn++] = nopping ? 0 : w;
            if (pending == 0)
            {
                int istri = cmdcode >= 0x08 && cmdcode <= 0x0F && !nopping;
                if (var->tri >= TRI_REVERSE)
                {   /* v38: reorder runs of consecutive triangles; the run is flushed at the first other command */
                    if (istri) { if (run_n == RUN_MAX) dst = flush_run(dst, var->tri); memcpy(run_cmd[run_n], cmd, cmdn * 8); run_len[run_n] = cmdn; run_n++; continue; }
                    dst = flush_run(dst, var->tri);
                    for (int q = 0; q < cmdn; q++) *dst++ = cmd[q];
                    continue;
                }
                if (istri && var->tri != TRI_NONE) patch_tri(cmd, cmdn, var->tri);
                if (var->chunk)
                {   /* v41: whole commands only inside a chunk; pad the rest of the chunk with No_Op */
                    uint32_t used = (uint32_t)((uintptr_t)dst - (uintptr_t)dst0) % (uint32_t)var->chunk;
                    if (used + cmdn * 8 > (uint32_t)var->chunk) while (used < (uint32_t)var->chunk) { *dst++ = 0; used += 8; }
                }
                if ((uintptr_t)dst + cmdn * 8 > (uintptr_t)dst_end) { dfs_close(fd); snprintf(info, infolen, "too big when padded"); return 0; }
                for (int q = 0; q < cmdn; q++) *dst++ = cmd[q];
            }
        }
        done += n;
    }
    /* v71: up to v70 the list was padded with No_Op to the end of its last chunk, AFTER its Sync_Full. Nothing follows the Sync_Full now, unless tail_pad asks for the old layout */
    if (var->chunk && tail_pad) { uint32_t used = (uint32_t)((uintptr_t)dst - (uintptr_t)dst0) % (uint32_t)var->chunk; if (used) while (used < (uint32_t)var->chunk) { *dst++ = 0; used += 8; } }
    if (var->tri >= TRI_REVERSE) dst = flush_run(dst, var->tri);
    /* depth buffer into its (relocated) place and a copy for the following runs */
    zcopy_addr = zaddr + off; zcopy_bytes = zbytes;
    /* a 640x480 depth buffer (600 KiB) does not fit the copy area near the top: it goes into the gap between the
     * list's own depth and colour buffers (MGC: 0x4EA200-0x600000), which the list does not touch */
    zcopy_cur = zbytes <= 0x30000 ? zcopy : (uint8_t *)(0x80000000u | ZBIG_PHYS);
    if (dfs_read(zcopy_cur, 1, zbytes, fd) != (int)zbytes) { dfs_close(fd); snprintf(info, infolen, "z read failed"); return 0; }
    if (var->zpre == 1) memset(zcopy_cur, 0, zbytes);          /* nearest: every depth test fails */
    if (var->zpre == 2) memset(zcopy_cur, 0xFF, zbytes);       /* farthest (0xFFFF: dz max, z max) */
    if (var->img == 2) zcopy_addr += 0x100000;
    dfs_close(fd);
    *first = LIST_BUF_PHYS; *last = (uint32_t)((uintptr_t)dst & 0x1FFFFFFF); *off_out = off; *model = cyc;
    snprintf(info, infolen, "list %lu B, prefix %lu, z %06lX+%lu, regions %06lX-%06lX, offset +%06lX", (unsigned long)list_bytes,
             (unsigned long)prefix, (unsigned long)zaddr, (unsigned long)zbytes, (unsigned long)lo, (unsigned long)hi, (unsigned long)off);
    return 1;
}

static void restore_z(void)
{
    memcpy((void *)(0xA0000000u | zcopy_addr), zcopy_cur, zcopy_bytes);
}

/* VI modes: the console display of this ROM uses AA_MODE 3 (replicate, 1 line fetched per output line);
 * games use AA_MODE 0 + divot + dedither, which fetches 3 framebuffer lines per output line */
typedef struct { const char *name; uint32_t ctrl; } vimode_t;
static const vimode_t vimodes[] = {
    { "vi_off",                 0 },
    { "aa3_replicate(rom)",     0x00003302 },   /* what this ROM's console mode sets */
    { "aa2_resample",           0x00003202 },
    { "aa1_aa_if_needed+divot", 0x00003112 },
    { "aa0_aa_always+divot",    0x00003012 },
    { "bar_0x13012",            0x00013012 },   /* Beetle Adventure Racing (J): aa0 + divot + dedither */
    { "dk64_0x13016",           0x00013016 },   /* Donkey Kong 64 (J): + gamma dither */
    { "hires_640x480i_0x13052", 0x00013052 },   /* 640x480 interlaced (serrate) 16-bit, aa0 + divot + dedither; VI_WIDTH 640 */
    { "mgc2011_0x3242_w1280",   0x00003242 },   /* MGC 2011 demo: 640x480 interlaced, aa2 (resample only), VI_WIDTH 1280 */
};
#define N_VIMODES ((int)(sizeof vimodes / sizeof vimodes[0]))

/* CPU loads run beside the list (as in v10) */
enum { C_NONE, C_CHASE, C_ICACHE, C_RWRITE, C_MIXED, C_UCWRITE, C_DMA64, C_DMA512, N_COND };
static const char *const cnames[N_COND] = {
    "none", "cpu_chase(dependent fills)", "cpu_icache(32B fills)", "cpu_random_write(fill+writeback)",
    "cpu_mixed(load+store+alu+fpu)", "cpu_uncached_write32", "sp_dma_64B", "sp_dma_512B",
};

__attribute__((noinline)) static void big_code(void)
{
    asm volatile(".rept 8192\n nop\n .endr");
}

#define C_CHASE_GAP64   100     /* v61: a data cache fill every ~250 CPU cycles */
#define C_CHASE_GAP320  101     /* v61: every ~1000 CPU cycles */
#define C_CHASE_GAP22   102     /* v62: every ~125 CPU cycles */
#define C_CHASE_GAP147  103     /* v62: every ~500 CPU cycles */
#define C_ICACHE_GAP    104     /* v62: one instruction cache fill every ~250 CPU cycles (generated code: 1024 lines, a delay loop in each, a return every 64 lines) */
__attribute__((noinline)) static void spin(uint32_t n) { while (n--) asm volatile(""); }
static uint32_t load_chunk(int cond, uint32_t *state)
{
    volatile uint32_t *ch = rchase;
    volatile uint32_t *uc = (volatile uint32_t *)dma_buf;
    uint32_t n = state[0], rnd = state[1], sink = state[2];
    switch (cond)
    {
    case C_CHASE:   for (int i = 0; i < 256; i++) n = ch[n * 4]; state[0] = n; return 256;
    case C_CHASE_GAP64:  for (int i = 0; i < 32; i++) { n = ch[n * 4]; spin(64); } state[0] = n; return 32;
    case C_CHASE_GAP320: for (int i = 0; i < 8; i++) { n = ch[n * 4]; spin(320); } state[0] = n; return 8;
    case C_CHASE_GAP22:  for (int i = 0; i < 64; i++) { n = ch[n * 4]; spin(22); } state[0] = n; return 64;
    case C_CHASE_GAP147: for (int i = 0; i < 16; i++) { n = ch[n * 4]; spin(147); } state[0] = n; return 16;
    case C_ICACHE_GAP:   ((void (*)(void))((uint32_t)icode + 64 * 32 * (state[0]++ & 15)))(); return 64;
    case C_ICACHE:  if (icode) icode(); else big_code(); return 1024;
    case C_RWRITE:  for (int i = 0; i < 256; i++) { rnd = rnd * 1664525u + 1013904223u; ch[(rnd >> 7) & 0x3FFF & ~3u] = i; } state[1] = rnd; return 256;
    case C_MIXED:
        for (int i = 0; i < 256; i++)
        {
            rnd = rnd * 1664525u + 1013904223u;
            uint32_t a = ch[(rnd >> 7) & 0x3FFF];
            sink = sink * 7 + a;
            ch[((rnd >> 3) * 97) & 0x3FFF] = sink;
            asm volatile("" : "+r"(sink));
        }
        state[1] = rnd; state[2] = sink; return 256;
    case C_UCWRITE: for (int i = 0; i < 256; i++) uc[(n + i * 61) & 0x3FFF] = i; state[0] = n + 256 * 61; return 256;
    case C_DMA64: case C_DMA512:
    {
        int size = cond == C_DMA64 ? 64 : 512;
        if (HW_SP_STATUS & SPSTAT_DMA_BUSY) return 0;
        HW_SP_MEM_ADDR  = 0;
        HW_SP_DRAM_ADDR = PhysicalAddr(dma_buf) + ((n * size) & 0xFFFF & ~(size - 1));
        HW_SP_RD_LEN    = size - 1;
        state[0] = n + 1; return 1;
    }
    default: return 0;
    }
}

#define HW_VI_WIDTH     REG(0xA4400008)
#define HW_VI_V_SYNC    REG(0xA4400018)
#define HW_VI_X_SCALE   REG(0xA4400030)
static uint32_t vi_ctrl_console, vi_width_console, vi_vsync_console, vi_xscale_console;   /* what libdragon's console display uses */
static void set_vi(uint32_t ctrl)
{
    wait_ms(40);
    if (ctrl == 0x3242) { HW_VI_WIDTH = 1280; HW_VI_X_SCALE = 0x400; }  /* the demo's stride */
    else if (ctrl & 0x40) { HW_VI_WIDTH = 640; HW_VI_X_SCALE = 0x400; }   /* hires: 1280-byte lines, 1:1 scale */
    else if (ctrl == 0)   { }
    else             { HW_VI_WIDTH = 320; HW_VI_X_SCALE = 0x200; }        /* the games' 320x240 framebuffer (the console display of this ROM uses 640) */
    /* interlaced (serrate) modes need the interlaced line count, or the VI/interrupt timing goes wrong (v12 on NTSC hung here) */
    if (ctrl & 0x40) HW_VI_V_SYNC = vi_vsync_console & ~1u; else HW_VI_V_SYNC = vi_vsync_console;
    HW_VI_CTRL = ctrl;
    wait_ms(40);     /* two fields: the VI settles */
}
/* back to the console display (all four registers), before anything renders text */
static void vi_console(void)
{
    HW_VI_CTRL = 0; wait_ms(20);
    HW_VI_WIDTH = vi_width_console; HW_VI_X_SCALE = vi_xscale_console; HW_VI_V_SYNC = vi_vsync_console;
    HW_VI_CTRL = vi_ctrl_console;
    wait_ms(40);
}

/* the load alone (RDP idle) under a VI mode: ticks per operation */
static void cpu_alone(uint32_t vi_ctrl_on)
{
    tprintf("# VA lines: vi mode, load, ticks, operations, ticks per operation (RDP idle)\n");
    for (int vi = 0; vi < N_VIMODES; vi++)
    {
        for (int cond = C_CHASE; cond < N_COND; cond++)
        {
            HW_VI_CTRL = vi_ctrl_on; wait_ms(40);        /* the console display needs the VI on while progress() renders */
            progress("VA  %s  %s", vimodes[vi].name, cnames[cond]);
            set_vi(vimodes[vi].ctrl ? vimodes[vi].ctrl : (vi_ctrl_on & ~3u));
            uint32_t best = 0xFFFFFFFF, bops = 0;
            for (int r = 0; r < RUNS; r++)
            {
                uint32_t state[3] = { 0, 0x2545F491u, 0 }, ops = 0;
                if (cond == C_CHASE) build_rchase();
                uint32_t t0 = get_ticks();
                while (ops < 8192 || (cond >= C_DMA64 && ops < 256)) ops += load_chunk(cond, state);
                uint32_t timeout = 0x100000;
                while ((HW_SP_STATUS & SPSTAT_DMA_BUSY) && --timeout) {}
                uint32_t t = get_ticks() - t0;
                data_cache_hit_writeback_invalidate(rchase, 65536);
                if (t < best) { best = t; bops = ops; }
            }
            tprintf("VA\t%s\t%s\t%lu\t%lu\t%.2f\n", vimodes[vi].name, cnames[cond], (unsigned long)best, (unsigned long)bops, (double)best / bops);
        }
    }
    set_vi(vi_ctrl_on);
}

/* 4096 dependent line fills with the RDP idle: the VI's framebuffer fetch slows them by 7% (v12), so the ticks say whether the VI is really on */
static uint32_t vi_probe(void)
{
    uint32_t state[3] = { 0, 0x2545F491u, 0 }, ops = 0;
    build_rchase();
    uint32_t t0 = get_ticks();
    while (ops < 4096) ops += load_chunk(C_CHASE, state);
    uint32_t t = get_ticks() - t0;
    data_cache_hit_writeback_invalidate(rchase, 65536);
    return t;
}

static void series_x(uint32_t vi_ctrl_on)
{
    (void)vi_ctrl_on;
    tprintf("# X lines (v42): list, variant, vi mode, clock (smallest of %d), ticks, model, VI_CTRL read back, VI_WIDTH, VI probe, CPU/SP load beside the list, load ticks, load operations, ticks per operation\n", RUNS);
    tprintf("# v24 variants: z_far / z_near = the depth-clearing fill removed and the depth buffer preset farthest / nearest (every first draw passes / every test fails); om_no_atomic = ATOMIC_PRIM off; color_low = the drawn colour buffer moved to 0x0F5000; z_up1m = the depth buffer 1 MiB higher (BAR only); tri_only_zfar / znear = the same on tri_only\n");
    tprintf("# XI lines: list, info (placement in RDRAM)\n");
    tprintf("# variants: no_tri / tri_only as v22 (NOPs replace the class); om_* patch every Set_Other_Modes (no_zcmp: Z_COMPARE off = all pass; no_zupd: Z_UPDATE off; no_aa: AA_EN off; no_persp: TEX_PERSP off; no_lod: TEX_LOD/SHARPEN/DETAIL off; 1cyc: 2-cycle lists as 1-cycle; no_dither: dither off; point: point sampling; no_tlut: EN_TLUT off; no_cvg: ALPHA_CVG_SEL/CVG_X_ALPHA/CVG_DST/COLOR_ON_CVG/ALPHA_COMPARE off; no_imrd: IMAGE_READ off; wlike: v22 W's mode bits with the list's cycle type, blender mux, Z and IMAGE_READ)\n");
    tprintf("# z_near: the depth-clearing fill removed and the depth buffer preset to 0 (every depth test fails); tri_flat: all shade/texture/depth slopes of the 0F triangles zeroed; tri_noshade/notex/edgez: 0F -> 0B / 0D / 09 (dropped words become NOPs)\n");
    if (!mem_8mb) { tprintf("# X skipped: needs 8 MiB\n"); return; }
    if (dfs_init(DFS_DEFAULT_LOCATION) != DFS_ESUCCESS) { tprintf("# X skipped: no filesystem\n"); return; }
    for (int li = 0; li < N_RLISTS && !rdp_dead; li++)
    {
        for (int vi = 0; vi < N_VARIANTS && !rdp_dead; vi++)
        {
            uint32_t first, last, off, model; char info[160];
            if (variants[vi].img == 2 && strncmp(rlists[li].name, "bar_", 4) != 0) continue;   /* z_up1m: BAR only (DK64's depth + 1 MiB would hit this program) */
            vi_console();
            progress("X  %s  %s", rlists[li].name, variants[vi].name);
            enable_interrupts();
            int ok = load_list(rlists[li].name, &variants[vi], &first, &last, &off, &model, info, sizeof info);
            disable_interrupts();
            if (vi == 0) tprintf("XI\t%s\t%s\n", rlists[li].name, info);
            if (!ok) { if (vi == 0) break; continue; }
            if (variants[vi].xbus && rsp_variants_dead) continue;
            uint32_t fdest = variants[vi].xbus == 2 ? fifo_dest(rlists[li].name, last - first) : 0;
            if (variants[vi].xbus == 2 && !fdest) { tprintf("X\t%s\t%s\tskipped: no RDRAM hole for the output buffer\n", rlists[li].name, variants[vi].name); continue; }
            /* v42: each list under every CPU / SP DMA load, VI off and in the title's VI mode */
            for (int cond = C_NONE; cond < N_COND && !rdp_dead; cond++)
            for (int m = 0; m < 2 && !rdp_dead; m++)
            {
                uint32_t ctrl = m == 0 ? 0 : rlists[li].vi_ctrl;
                vi_console();
                progress("X  %s  %s  %s %s", rlists[li].name, variants[vi].name, cnames[cond], m == 0 ? "vi_off" : "game");
                set_vi(ctrl);
                uint32_t best = 0xFFFFFFFF, bticks = 0, bload = 0, bops = 0;
                for (int r = 0; r < RUNS && !rdp_dead; r++)
                {
                    restore_z();
                    if (cond == C_CHASE) build_rchase();
                    meas_t m2;
                    timed_out = 0; rsp_timed_out = 0;
                    uint32_t load_ticks = 0, ops = 0;
                    if (variants[vi].xbus) dp_start_xbus(first, last, variants[vi].chunk, variants[vi].xbus, fdest);
                    else dp_start_at(first, last);
                    if (cond != C_NONE && !(variants[vi].xbus && cond >= C_DMA64))   /* the SP DMA loads cannot run beside the RSP feeder */
                    {
                        uint32_t state[3] = { 0, 0x2545F491u, 0 };
                        uint32_t t0 = get_ticks();
                        while (!(HW_MI_INTR & MI_INTR_DP) && ops < 0x400000) ops += load_chunk(cond, state);
                        load_ticks = get_ticks() - t0;
                    }
                    dp_finish(&m2);
                    if (variants[vi].xbus)
                    {
                        uint32_t t2 = 0x800000; while (!(HW_SP_STATUS & 1) && --t2) {} if (!t2) { rsp_timed_out = 1; HW_SP_STATUS = 0x2; }
                        HW_DPC_STATUS = DPC_CLR_XBUS;
                    }
                    if (cond >= C_DMA64) { uint32_t timeout = 0x100000; while ((HW_SP_STATUS & SPSTAT_DMA_BUSY) && --timeout) {} }
                    if (rchase) data_cache_hit_writeback_invalidate(rchase, 65536);
                    if (rsp_timed_out) { tprintf("# RSP TIMEOUT in %s %s %s\n", rlists[li].name, variants[vi].name, cnames[cond]); rsp_variants_dead = 1; best = 0; break; }
                    if (timed_out) { rdp_recover(); best = 0; break; }
                    if (m2.clock < best) { best = m2.clock; bticks = last_ticks; bload = load_ticks; bops = ops; }
                }
                uint32_t probe = vi_probe();
                tprintf("X\t%s\t%s\t%s\t%lu\t%lu\t%lu\t%lX\t%lu\t%lu\t%s\t%lu\t%lu\t%.2f\n", rlists[li].name, variants[vi].name, m == 0 ? "vi_off" : "game",
                        (unsigned long)best, (unsigned long)bticks, (unsigned long)model, (unsigned long)(HW_VI_CTRL & 0xFFFF), (unsigned long)HW_VI_WIDTH, (unsigned long)probe,
                        cnames[cond], (unsigned long)bload, (unsigned long)bops, bops ? (double)bload / bops : 0.0);
                if (variants[vi].xbus && cond >= C_DMA64) break;
            }
            vi_console(); enable_interrupts(); save_to_sd_quiet(); disable_interrupts();
            if (rdp_dead) { enable_interrupts(); save_to_sd_quiet(); disable_interrupts(); return; }
        }
        vi_console();
        enable_interrupts(); save_to_sd(); disable_interrupts();
    }
}


/* ======================================================================= */
/* R (v52): RSP instruction timing (rsp_bench.S). Each test is a loop run for two iteration counts; the difference */
/* is free of the start-up cost. RDP idle, VI off.                                                                 */
/* ======================================================================= */
DEFINE_RSP_UCODE(rsp_bench);
typedef struct { const char *name; int body; } rtest_t;     /* body = instructions in the loop body (the loop itself adds addiu, bnez, nop) */
static const rtest_t rtests[] = {
    { "empty_loop", 0 }, { "alu_indep8", 8 }, { "alu_dep8", 8 }, { "load4", 4 }, { "load_use4", 8 }, { "load_gap_use4", 12 },
    { "store4", 4 }, { "store_load4", 8 }, { "branch_taken4", 8 }, { "branch_not_taken4", 8 }, { "jal_jr2", 8 },
    { "vec_indep8", 8 }, { "vec_dep8", 8 }, { "vec_mac8", 8 }, { "lqv4", 4 }, { "sqv4", 4 }, { "lqv_use4", 8 },
    { "mfc2_4", 4 }, { "mtc2_4", 4 }, { "mtc2_use4", 8 }, { "mfc2_use4", 8 }, { "vcmp_cfc2_4", 8 },
    { "scalar_vector4", 8 }, { "vector_scalar4", 8 }, { "mfc0_dp_status4", 4 }, { "mfc0_sp_status4", 4 },
    { "vrcp6", 6 }, { "vec_broadcast8", 8 }, { "packed_load_store8", 8 }, { "vertex_transform", 12 },
};
#define N_RTESTS ((int)(sizeof rtests / sizeof rtests[0]))
static uint32_t bench_params[4] __attribute__((aligned(16)));
static uint32_t rsp_bench_run(int test, uint32_t count)
{
    bench_params[0] = (uint32_t)test; bench_params[1] = count; bench_params[2] = bench_params[3] = 0;
    data_cache_hit_writeback_invalidate(bench_params, sizeof bench_params);   /* the SP DMA reads RDRAM, not the CPU's cache */
    rsp_load_data(bench_params, sizeof bench_params, 0);
    uint32_t timeout = 0x2000000;
    uint32_t t0 = get_ticks();
    rsp_run_async();
    while (!(HW_SP_STATUS & 1) && --timeout) {}
    uint32_t t = get_ticks() - t0;
    HW_SP_STATUS = 0x008 | 0x004;      /* clear the SP interrupt and BROKE */
    HW_MI_MODE = MI_CLEAR_DP_INT;
    if (!timeout) { HW_SP_STATUS = 0x002; return 0; }   /* set HALT */
    return t;
}
#define R_N1 1024u
#define R_N2 9216u
static void series_r(void)
{
    tprintf("# R lines (v52): test, instructions in the loop body, ticks for %u iterations, ticks for %u iterations (each the smallest of %d), RSP cycles per iteration = (difference) x 4/3 / %u, the same minus the empty loop. RDP idle, VI off\n", R_N1, R_N2, RUNS, R_N2 - R_N1);
    tprintf("# R tests: every loop is body + addiu + bnez + nop. 4 x means four repetitions; 'use' = the next instruction reads the result\n");
    rsp_load(&rsp_bench);
    vi_console();
    progress("R  RSP instruction timing");
    set_vi(0);
    double empty = 0.0;
    for (int ti = 0; ti < N_RTESTS; ti++)
    {
        uint32_t b1 = 0xFFFFFFFF, b2 = 0xFFFFFFFF;
        for (int r = 0; r < RUNS; r++)
        {
            uint32_t t1 = rsp_bench_run(ti, R_N1), t2 = rsp_bench_run(ti, R_N2);
            if (t1 && t1 < b1) b1 = t1;
            if (t2 && t2 < b2) b2 = t2;
        }
        if (b1 == 0xFFFFFFFF || b2 == 0xFFFFFFFF) { tprintf("R\t%s\t%d\ttimeout\n", rtests[ti].name, rtests[ti].body); continue; }
        double cyc = (double)(b2 - b1) * 4.0 / 3.0 / (double)(R_N2 - R_N1);
        if (ti == 0) empty = cyc;
        tprintf("R\t%s\t%d\t%lu\t%lu\t%.3f\t%.3f\n", rtests[ti].name, rtests[ti].body, (unsigned long)b1, (unsigned long)b2, cyc, cyc - empty);
    }
    vi_console();
}

/* ======================================================================= */
/* S (v52): SP DMA beside a list by direction, size and spacing: what one transfer costs the RDP, and how long the  */
/* transfer itself takes while the RDP draws.                                                                       */
/* ======================================================================= */
typedef struct { const char *name; int wr; int size; int gap; } scond_t;    /* wr 2 = alternate rd 168 / wr 344; gap in COP0 ticks after the transfer ended (x 4/3 = RDP clocks) */
static const scond_t sconds[] = {
    { "none", 0, 0, 0 },
    { "rd64", 0, 64, 0 }, { "rd168", 0, 168, 0 }, { "rd344", 0, 344, 0 }, { "rd512", 0, 512, 0 }, { "rd1024", 0, 1024, 0 },
    { "wr64", 1, 64, 0 }, { "wr168", 1, 168, 0 }, { "wr344", 1, 344, 0 }, { "wr512", 1, 512, 0 }, { "wr1024", 1, 1024, 0 },
    { "rd168_gap100", 0, 168, 75 }, { "rd168_gap400", 0, 168, 300 }, { "rd168_gap1600", 0, 168, 1200 }, { "rd168_gap6400", 0, 168, 4800 },
    { "wr344_gap100", 1, 344, 75 }, { "wr344_gap400", 1, 344, 300 }, { "wr344_gap1600", 1, 344, 1200 }, { "wr344_gap6400", 1, 344, 4800 },
    { "rd64_gap1600", 0, 64, 1200 }, { "rd344_gap1600", 0, 344, 1200 }, { "rd1024_gap1600", 0, 1024, 1200 },
    { "wr64_gap1600", 1, 64, 1200 }, { "wr168_gap1600", 1, 168, 1200 }, { "wr1024_gap1600", 1, 1024, 1200 },
    { "rd168_wr344_gap400", 2, 0, 300 },
};
#define N_SCONDS ((int)(sizeof sconds / sizeof sconds[0]))
/* transfers until 'stop' is set (the DP interrupt, or a fixed number when the RDP is idle): returns the number, the ticks the
 * transfers were busy and the ticks from the first start to the last end */
static uint32_t sdma_base;      /* v53: RDRAM address of the 64 KiB the transfers use (0 = the DMA buffer at 0x7D0000) */
static uint32_t sdma_run(const scond_t *c, uint32_t max_ops, int until_dp, uint32_t *busy_out, uint32_t *elapsed_out)
{
    uint32_t base = sdma_base ? sdma_base : PhysicalAddr(dma_buf);
    uint32_t ops = 0, busy = 0, n = 0, first = get_ticks(), t1 = first;
    while (ops < max_ops && !(until_dp && (HW_MI_INTR & MI_INTR_DP)))
    {
        int wr = c->wr == 2 ? (int)(ops & 1) : c->wr;
        int size = c->wr == 2 ? ((ops & 1) ? 344 : 168) : c->size;
        HW_SP_MEM_ADDR  = 0;
        HW_SP_DRAM_ADDR = base + ((n * 1024u) & 0xFC00u);
        uint32_t t0 = get_ticks();
        if (wr) HW_SP_WR_LEN = (uint32_t)size - 1; else HW_SP_RD_LEN = (uint32_t)size - 1;
        while (HW_SP_STATUS & SPSTAT_DMA_BUSY) {}
        t1 = get_ticks();
        busy += t1 - t0; ops++; n++;
        if (c->gap) while ((uint32_t)(get_ticks() - t1) < (uint32_t)c->gap && !(until_dp && (HW_MI_INTR & MI_INTR_DP))) {}
    }
    *busy_out = busy; *elapsed_out = t1 - first;
    return ops;
}
static void series_s(void)
{
    tprintf("# S0 lines (v52): SP DMA with the RDP idle: condition, direction (rd = RDRAM to DMEM, wr = DMEM to RDRAM), bytes, gap after each transfer [COP0 ticks], transfers, ticks busy per transfer, ticks per transfer including the gap and the CPU's loop. VI off\n");
    tprintf("# S lines (v52): list, condition, direction, bytes, gap [ticks], DPC_CLOCK of the list (smallest of %d), transfers during the list, ticks busy per transfer, ticks per transfer, VI probe. Transfers are started by the CPU (SP_RD_LEN / SP_WR_LEN) one after another, each after the gap; rd168_wr344 alternates the two as F3DEX2 does. RDP clocks lost per transfer = (clock - clock of 'none') / transfers\n");
    if (!mem_8mb) { tprintf("# S skipped: needs 8 MiB\n"); return; }
    if (dfs_init(DFS_DEFAULT_LOCATION) != DFS_ESUCCESS) { tprintf("# S skipped: no filesystem\n"); return; }
    static const char *const dirs[] = { "rd", "wr", "rd+wr" };
    vi_console();
    progress("S0  SP DMA, RDP idle");
    set_vi(0);
    for (int ci = 1; ci < N_SCONDS; ci++)
    {
        uint32_t bb = 0xFFFFFFFF, be = 0, ops = 0;
        for (int r = 0; r < RUNS; r++)
        {
            uint32_t busy, el; uint32_t n = sdma_run(&sconds[ci], 256, 0, &busy, &el);
            if (busy < bb) { bb = busy; be = el; ops = n; }
        }
        tprintf("S0\t%s\t%s\t%d\t%d\t%lu\t%.2f\t%.2f\n", sconds[ci].name, dirs[sconds[ci].wr], sconds[ci].size, sconds[ci].gap, (unsigned long)ops, (double)bb / ops, (double)be / ops);
    }
    vi_console(); enable_interrupts(); save_to_sd_quiet(); disable_interrupts();
    for (int li = 0; li < N_RLISTS && !rdp_dead; li++)
    {
        uint32_t first, last, off, model; char info[160];
        vi_console();
        progress("S  %s", rlists[li].name);
        enable_interrupts();
        int ok = load_list(rlists[li].name, &variants[0], &first, &last, &off, &model, info, sizeof info);
        disable_interrupts();
        tprintf("XI\t%s\t%s\n", rlists[li].name, info);
        if (!ok) continue;
        for (int ci = 0; ci < N_SCONDS && !rdp_dead; ci++)
        {
            vi_console();
            progress("S  %s  %s", rlists[li].name, sconds[ci].name);
            set_vi(0);
            uint32_t best = 0xFFFFFFFF, bops = 0, bbusy = 0, bel = 0;
            for (int r = 0; r < RUNS && !rdp_dead; r++)
            {
                restore_z();
                meas_t m2;
                timed_out = 0;
                uint32_t ops = 0, busy = 0, el = 0;
                dp_start_at(first, last);
                if (ci) ops = sdma_run(&sconds[ci], 0x100000, 1, &busy, &el);
                dp_finish(&m2);
                { uint32_t timeout = 0x100000; while ((HW_SP_STATUS & SPSTAT_DMA_BUSY) && --timeout) {} }
                if (timed_out) { rdp_recover(); best = 0; break; }
                if (m2.clock < best) { best = m2.clock; bops = ops; bbusy = busy; bel = el; }
            }
            uint32_t probe = vi_probe();
            tprintf("S\t%s\t%s\t%s\t%d\t%d\t%lu\t%lu\t%.2f\t%.2f\t%lu\n", rlists[li].name, sconds[ci].name, dirs[sconds[ci].wr], sconds[ci].size, sconds[ci].gap,
                    (unsigned long)best, (unsigned long)bops, bops ? (double)bbusy / bops : 0.0, bops ? (double)bel / bops : 0.0, (unsigned long)probe);
        }
        vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
    }
    vi_console();
}

/* ======================================================================= */
/* P / F / V / Q (v53): does it matter WHERE in RDRAM the other streams are? The console's task log of the MGC   */
/* demo shows frames 1% apart by colour buffer (0x500000 / 0x600000 / 0x700000 in turn; its command buffer is at  */
/* 0x79xxxx), and v41's RSP-fed lists cost the RDP more than v52's DMA figures when the output buffer shared the  */
/* colour buffer's megabyte.                                                                                      */
/*   P: the list read by the RDP from four places: 0x700000, the megabyte of the colour buffer, of the depth      */
/*      buffer, and another one                                                                                   */
/*   F: the list fed by the RSP (1 KiB chunks) into an output buffer in those places, back to back and paced      */
/*      over about 60% of the list's time, as a graphics microcode feeds it                                       */
/*   V: the list at 0x700000 with the VI on (the title's mode) showing a buffer in each of those megabytes        */
/*   Q: SP DMA started by the CPU (v52's S) with its 64 KiB in the colour buffer's megabyte                       */
/* ======================================================================= */
#define HW_VI_ORIGIN    REG(0xA4400004)
static int busy_at(uint32_t a, uint32_t b)
{
    if (a < reloc_low || b > LIST_BUF_PHYS) return 1;       /* the program below; the list, depth copy, results and DMA buffer above */
    for (uint32_t r = 0; r < g_nregs; r++) if (g_regs[r][0] + g_off < b && g_regs[r][1] + g_off > a) return 1;
    if (zcopy_addr < b && zcopy_addr + zcopy_bytes > a) return 1;
    uint32_t zc = (uint32_t)(uintptr_t)zcopy_cur & 0x1FFFFFFF;
    if (zc < b && zc + zcopy_bytes > a) return 1;
    return 0;
}
static uint32_t find_hole(uint32_t mib, uint32_t bytes)
{
    uint32_t lo = mib << 20, hi = lo + 0x100000;
    for (uint32_t a = lo + 0x400; a + bytes + 0x400 <= hi; a += 0x1000)
        if (!busy_at(a - 0x200, a + bytes + 0x200)) return a;
    return 0;
}
enum { PL_FAR, PL_COLOR, PL_DEPTH, PL_OTHER, N_PLACES };
static const char *const place_names[N_PLACES] = { "far(0x700000)", "color_mib", "depth_mib", "other_mib" };
static uint32_t place_addr(int where, uint32_t bytes)
{
    uint32_t cm = g_color_phys >> 20, zm = zcopy_addr >> 20;
    if (where == PL_FAR) return LIST_BUF_PHYS;
    if (where == PL_COLOR) return find_hole(cm, bytes);
    if (where == PL_DEPTH) return zm == cm ? 0 : find_hole(zm, bytes);
    for (int pass = 0; pass < 2; pass++)        /* a megabyte the list does not touch at all, else any hole */
        for (uint32_t m = 6; m >= 1; m--)
        {
            if (m == cm || m == zm) continue;
            if (pass == 0 && busy_at(m << 20, (m << 20) + 0x100000)) continue;
            uint32_t a = find_hole(m, bytes);
            if (a) return a;
        }
    return 0;
}
/* v54: the AI playing silence from RDRAM beside the list (two 16 KiB buffers kept queued) */
#define HW_AI_DRAM_ADDR REG(0xA4500000)
#define HW_AI_LEN       REG(0xA4500004)
#define HW_AI_CONTROL   REG(0xA4500008)
#define HW_AI_STATUS    REG(0xA450000C)
#define HW_AI_DACRATE   REG(0xA4500010)
#define HW_AI_BITRATE   REG(0xA4500014)
#define AI_BYTES        0x4000u
static uint32_t ai_hz, ai_addr, p_chunk = 1024;
static void ai_feed(void)
{
    for (int k = 0; k < 2; k++)
        if (!(HW_AI_STATUS & 0x80000000u)) { HW_AI_DRAM_ADDR = ai_addr; HW_AI_LEN = AI_BYTES; }
}
static void ai_drain(void)
{
    uint32_t t0 = get_ticks();
    while ((HW_AI_STATUS & 0x40000000u) && (uint32_t)(get_ticks() - t0) < 46875000u * 2) {}
    HW_AI_STATUS = 0;       /* acknowledge the AI interrupt */
}
static void ai_set(uint32_t hz, uint32_t addr)
{
    static const uint32_t vclk[3] = { 49656530, 48681812, 48628316 };       /* PAL, NTSC, MPAL */
    ai_drain();
    ai_hz = hz; ai_addr = addr;
    if (!hz) { HW_AI_CONTROL = 0; return; }
    memset((void *)(0xA0000000u | addr), 0, AI_BYTES);
    HW_AI_DACRATE = vclk[get_tv_type() % 3] / hz - 1;
    HW_AI_BITRATE = 15;
    HW_AI_CONTROL = 1;
}

/* smallest DPC_CLOCK of RUNS runs of the list at [a, a + len); feed: 0 = the RDP reads it there, else the RSP feeds the
 * list at LIST_BUF_PHYS into an output buffer at 'a' (1 KiB chunks, 'pace' delay iterations after each) */
static uint32_t p_run(uint32_t a, uint32_t len, int feed, uint32_t pace, uint32_t *ticks, int load, uint32_t *lops, uint32_t *lbusy)
{
    uint32_t best = 0xFFFFFFFF;
    for (int r = 0; r < RUNS && !rdp_dead; r++)
    {
        restore_z();
        meas_t m2;
        timed_out = 0; rsp_timed_out = 0;
        uint32_t ops = 0, busy = 0, el = 0;
        if (ai_hz) ai_feed();
        if (feed) { xbus_pace = pace; dp_start_xbus(LIST_BUF_PHYS, LIST_BUF_PHYS + len, p_chunk, 2, a); }
        else dp_start_at(a, a + len);
        if (load) ops = sdma_run(&sconds[load], 0x100000, 1, &busy, &el);
        dp_finish(&m2);
        if (feed)
        {
            uint32_t t2 = 0x800000; while (!(HW_SP_STATUS & 1) && --t2) {} if (!t2) { rsp_timed_out = 1; HW_SP_STATUS = 0x2; }
            HW_DPC_STATUS = DPC_CLR_XBUS;
        }
        if (load) { uint32_t timeout = 0x100000; while ((HW_SP_STATUS & SPSTAT_DMA_BUSY) && --timeout) {} }
        if (rsp_timed_out) { tprintf("# RSP TIMEOUT\n"); rsp_variants_dead = 1; return 0; }
        if (timed_out) { rdp_recover(); return 0; }
        if (m2.clock < best) { best = m2.clock; if (ticks) *ticks = last_ticks; if (lops) *lops = ops; if (lbusy) *lbusy = busy; }
    }
    return best;
}
static int scond_index(const char *name) { for (int i = 0; i < N_SCONDS; i++) if (!strcmp(sconds[i].name, name)) return i; return 0; }
static void series_p(void)
{
    tprintf("# P lines (v53): list, where the RDP reads the list from, its address, DPC_CLOCK (smallest of %d), ticks. The list is padded to whole commands per 1 KiB (pad1k). VI off\n", RUNS);
    tprintf("# F lines (v53): list, where the RSP's output buffer is, its address, pace (delay loop iterations of 4 RSP cycles after each 1 KiB chunk; 0 = back to back), DPC_CLOCK, ticks. The RSP reads each chunk from 0x700000 and writes it to the output buffer, then advances DP_END (rsp_xbus.S, fifo mode). VI off\n");
    tprintf("# V lines (v53): list (read from 0x700000), megabyte the VI shows, VI_ORIGIN, DPC_CLOCK, ticks, VI probe. VI in the title's mode\n");
    tprintf("# Q lines (v53): list (read from 0x700000), SP DMA condition (as v52's S, started by the CPU), where its 64 KiB are, address, DPC_CLOCK, transfers, ticks busy per transfer. VI off\n");
    tprintf("# PI lines: list, colour buffer, depth buffer, megabytes of the four places\n");
    if (!mem_8mb) { tprintf("# P skipped: needs 8 MiB\n"); return; }
    if (dfs_init(DFS_DEFAULT_LOCATION) != DFS_ESUCCESS) { tprintf("# P skipped: no filesystem\n"); return; }
    uint32_t origin_console = HW_VI_ORIGIN;
    static const char *const qconds[] = { "rd1024", "wr1024", "rd168_wr344_gap400" };
    for (int li = 0; li < N_RLISTS && !rdp_dead; li++)
    {
        uint32_t first, last, off, model; char info[160];
        vi_console();
        progress("P  %s", rlists[li].name);
        enable_interrupts();
        int ok = load_list(rlists[li].name, &var_pad1k, &first, &last, &off, &model, info, sizeof info);
        disable_interrupts();
        tprintf("XI\t%s\t%s\n", rlists[li].name, info);
        if (!ok) continue;
        uint32_t len = last - first, addr[N_PLACES];
        for (int w = 0; w < N_PLACES; w++) addr[w] = place_addr(w, len);
        tprintf("PI\t%s\tcolour %06lX\tdepth %06lX\t%06lX\t%06lX\t%06lX\t%06lX\n", rlists[li].name, (unsigned long)g_color_phys, (unsigned long)zcopy_addr,
                (unsigned long)addr[0], (unsigned long)addr[1], (unsigned long)addr[2], (unsigned long)addr[3]);
        set_vi(0);
        uint32_t far_clock = 0;
        /* P: the RDP reads the list from each place */
        for (int w = 0; w < N_PLACES && !rdp_dead; w++)
        {
            if (!addr[w]) { tprintf("P\t%s\t%s\tno hole\n", rlists[li].name, place_names[w]); continue; }
            if (w) memcpy((void *)(0xA0000000u | addr[w]), (void *)(0xA0000000u | first), len);
            uint32_t ticks = 0, c = p_run(addr[w], len, 0, 0, &ticks, 0, NULL, NULL);
            if (w == 0) far_clock = c;
            tprintf("P\t%s\t%s\t%06lX\t%lu\t%lu\n", rlists[li].name, place_names[w], (unsigned long)addr[w], (unsigned long)c, (unsigned long)ticks);
        }
        /* F: the RSP feeds it; paced so that the chunks arrive over about 60% of the list's time */
        uint32_t chunks = len / 1024, pace = 0;
        if (far_clock && chunks) { uint32_t per = far_clock * 6 / 10 / chunks; pace = per > 450 ? (per - 450) / 4 : 0; }
        for (int w = 1; w < N_PLACES && !rdp_dead && !rsp_variants_dead; w++)
            for (int k = 0; k < 2 && !rdp_dead && !rsp_variants_dead; k++)
            {
                if (!addr[w]) { tprintf("F\t%s\t%s\tno hole\n", rlists[li].name, place_names[w]); break; }
                uint32_t ticks = 0, c = p_run(addr[w], len, 1, k ? pace : 0, &ticks, 0, NULL, NULL);
                tprintf("F\t%s\t%s\t%06lX\t%lu\t%lu\t%lu\n", rlists[li].name, place_names[w], (unsigned long)addr[w], (unsigned long)(k ? pace : 0), (unsigned long)c, (unsigned long)ticks);
            }
        /* Q: CPU-started SP DMA with its buffer far away (0x7D0000) and in the colour buffer's megabyte */
        for (int q = 0; q < 3 && !rdp_dead; q++)
            for (int w = 0; w < 2; w++)
            {
                uint32_t base = w ? find_hole(g_color_phys >> 20, 0x10000) : 0;
                if (w && !base) { tprintf("Q\t%s\t%s\t%s\tno hole\n", rlists[li].name, qconds[q], place_names[w]); continue; }
                sdma_base = base;
                uint32_t ops = 0, busy = 0, c = p_run(first, len, 0, 0, NULL, scond_index(qconds[q]), &ops, &busy);
                sdma_base = 0;
                tprintf("Q\t%s\t%s\t%s\t%06lX\t%lu\t%lu\t%.2f\n", rlists[li].name, qconds[q], place_names[w], (unsigned long)(base ? base : PhysicalAddr(dma_buf)),
                        (unsigned long)c, (unsigned long)ops, ops ? (double)busy / ops : 0.0);
            }
        /* V: the VI on, showing a buffer in each megabyte (what it shows does not matter) */
        for (int w = -1; w < N_PLACES && !rdp_dead; w++)
        {
            uint32_t org = w < 0 ? origin_console : w == PL_FAR ? ZCOPY_PHYS : w == PL_COLOR ? g_color_phys : w == PL_DEPTH ? zcopy_addr : addr[PL_OTHER];
            if (!org) continue;
            set_vi(rlists[li].vi_ctrl);
            HW_VI_ORIGIN = org;
            wait_ms(40);
            uint32_t ticks = 0, c = p_run(first, len, 0, 0, &ticks, 0, NULL, NULL);
            uint32_t probe = vi_probe();
            HW_VI_ORIGIN = origin_console;
            tprintf("V\t%s\t%s\t%06lX\t%lu\t%lu\t%lu\n", rlists[li].name, w < 0 ? "console_buffer" : place_names[w], (unsigned long)org, (unsigned long)c, (unsigned long)ticks, (unsigned long)probe);
        }
        HW_VI_ORIGIN = origin_console;
        vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
    }
    vi_console();
}

/* ======================================================================= */
/* A / G (v54): what the replays never had beside the list.                                                        */
/*   A: the AI playing from RDRAM (16-bit stereo silence) at 22050 / 32000 / 44100 Hz, its buffer in another       */
/*      megabyte, in the colour buffer's and in the command list's. The games play music through the whole frame.  */
/*   G: the list in 344 B chunks (what F3DEX2 flushes at a time): read by the RDP, and fed by the RSP back to back  */
/*      and paced; against v52's 99 clocks for a 344 B read + write this shows what a DP_END write itself costs.     */
/* ======================================================================= */
static void series_a(void)
{
    tprintf("# A lines (v54): list (read from 0x700000), AI rate [Hz] (0 = AI idle), megabyte of the AI's buffer, its address, DPC_CLOCK (smallest of %d), ticks, AI_STATUS after the last run. VI off\n", RUNS);
    tprintf("# G lines (v54): list padded to whole commands per 344 B, case (read = the RDP reads it from that megabyte; feed = the RSP writes it there 344 B at a time), address, pace, DPC_CLOCK, ticks, chunks. VI off\n");
    if (!mem_8mb) { tprintf("# A skipped: needs 8 MiB\n"); return; }
    if (dfs_init(DFS_DEFAULT_LOCATION) != DFS_ESUCCESS) { tprintf("# A skipped: no filesystem\n"); return; }
    static const uint32_t rates[] = { 22050, 32000, 44100 };
    for (int li = 0; li < N_RLISTS && !rdp_dead; li++)
    {
        uint32_t first, last, off, model; char info[160];
        vi_console();
        progress("A  %s", rlists[li].name);
        enable_interrupts();
        int ok = load_list(rlists[li].name, &var_pad1k, &first, &last, &off, &model, info, sizeof info);
        disable_interrupts();
        tprintf("XI\t%s\t%s\n", rlists[li].name, info);
        if (!ok) continue;
        uint32_t len = last - first;
        uint32_t other = place_addr(PL_OTHER, 0x8000), color = find_hole(g_color_phys >> 20, 0x8000);
        set_vi(0);
        uint32_t ticks = 0, c = p_run(first, len, 0, 0, &ticks, 0, NULL, NULL);
        tprintf("A\t%s\t0\tnone\t000000\t%lu\t%lu\t%08lX\n", rlists[li].name, (unsigned long)c, (unsigned long)ticks, (unsigned long)HW_AI_STATUS);
        for (int r = 0; r < 3 && !rdp_dead; r++)
            for (int w = 0; w < 3 && !rdp_dead; w++)
            {
                if (w && r != 2) continue;      /* the other places at 44100 Hz only */
                uint32_t a = w == 0 ? other : w == 1 ? color : DMA_PHYS;
                if (!a) { tprintf("A\t%s\t%lu\t%s\tno hole\n", rlists[li].name, (unsigned long)rates[r], w == 0 ? "other_mib" : "color_mib"); continue; }
                ai_set(rates[r], a);
                c = p_run(first, len, 0, 0, &ticks, 0, NULL, NULL);
                uint32_t st = HW_AI_STATUS;
                tprintf("A\t%s\t%lu\t%s\t%06lX\t%lu\t%lu\t%08lX\n", rlists[li].name, (unsigned long)rates[r], w == 0 ? "other_mib" : w == 1 ? "color_mib" : "list_mib",
                        (unsigned long)a, (unsigned long)c, (unsigned long)ticks, (unsigned long)st);
            }
        ai_set(0, 0);
        /* G: 344 B chunks */
        vi_console();
        progress("G  %s", rlists[li].name);
        enable_interrupts();
        ok = load_list(rlists[li].name, &var_pad344, &first, &last, &off, &model, info, sizeof info);
        disable_interrupts();
        if (!ok) { tprintf("G\t%s\t%s\n", rlists[li].name, info); continue; }
        len = last - first;
        uint32_t chunks = len / 344, dest = place_addr(PL_OTHER, len);
        set_vi(0);
        c = p_run(first, len, 0, 0, &ticks, 0, NULL, NULL);
        tprintf("G\t%s\tread far(0x700000)\t%06lX\t0\t%lu\t%lu\t%lu\n", rlists[li].name, (unsigned long)first, (unsigned long)c, (unsigned long)ticks, (unsigned long)chunks);
        if (!dest) { tprintf("G\t%s\tno hole\n", rlists[li].name); continue; }
        memcpy((void *)(0xA0000000u | dest), (void *)(0xA0000000u | first), len);
        uint32_t c2 = p_run(dest, len, 0, 0, &ticks, 0, NULL, NULL);
        tprintf("G\t%s\tread other_mib\t%06lX\t0\t%lu\t%lu\t%lu\n", rlists[li].name, (unsigned long)dest, (unsigned long)c2, (unsigned long)ticks, (unsigned long)chunks);
        uint32_t per = chunks ? c * 6 / 10 / chunks : 0, pace = per > 160 ? (per - 160) / 4 : 0;
        p_chunk = 344;
        for (int k = 0; k < 3 && !rdp_dead && !rsp_variants_dead; k++)
        {
            uint32_t pc = k == 0 ? 0 : k == 1 ? pace / 2 : pace;
            c2 = p_run(dest, len, 1, pc, &ticks, 0, NULL, NULL);
            tprintf("G\t%s\tfeed other_mib\t%06lX\t%lu\t%lu\t%lu\t%lu\n", rlists[li].name, (unsigned long)dest, (unsigned long)pc, (unsigned long)c2, (unsigned long)ticks, (unsigned long)chunks);
        }
        p_chunk = 1024;
        vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
    }
    vi_console();
}

/* ======================================================================= */
/* D (v55): SP DMA beside the lists, by where its RDRAM side is and with the VI on.                                */
/* task_timing v21: a real F3DEX2 task costs the RDP 51 to 61 clocks per transfer with the VI off where v52's      */
/* figures give 45, and 1.4 times that under the game's VI mode. BAR's display list and vertices (what the task    */
/* reads) share a megabyte with its depth buffer, which v53's Q did not cover (colour buffer's megabyte only).     */
/* Transfers started by the CPU as in v52's S / v53's Q: 168 B reads, 344 B writes, the two alternating, each 400  */
/* clocks after the previous one, and 1024 B reads back to back; their 64 KiB at 0x7D0000, in the megabyte of the  */
/* colour buffer and in that of the depth buffer; VI off and in the title's mode (the ROM's own buffer shown).     */
/* ======================================================================= */
static void series_d(void)
{
    tprintf("# D lines (v55): list (read from 0x700000), VI (vi_off / game), SP DMA condition, megabyte of its 64 KiB, address, DPC_CLOCK (smallest of %d), transfers, ticks busy per transfer, VI probe. RDP clocks lost per transfer = (clock - clock of 'none' under the same VI) / transfers\n", RUNS);
    if (!mem_8mb) { tprintf("# D skipped: needs 8 MiB\n"); return; }
    if (dfs_init(DFS_DEFAULT_LOCATION) != DFS_ESUCCESS) { tprintf("# D skipped: no filesystem\n"); return; }
    static const char *const dconds[] = { "rd168_gap400", "wr344_gap400", "rd168_wr344_gap400", "rd1024" };
    static const char *const dplaces[] = { "far(0x7D0000)", "color_mib", "depth_mib" };
    for (int li = 0; li < N_RLISTS && !rdp_dead; li++)
    {
        uint32_t first, last, off, model; char info[160];
        vi_console();
        progress("D  %s", rlists[li].name);
        enable_interrupts();
        int ok = load_list(rlists[li].name, &var_pad1k, &first, &last, &off, &model, info, sizeof info);
        disable_interrupts();
        tprintf("XI\t%s\t%s\n", rlists[li].name, info);
        if (!ok) continue;
        uint32_t len = last - first, base[3];
        base[0] = 0;
        base[1] = find_hole(g_color_phys >> 20, 0x10000);
        base[2] = (zcopy_addr >> 20) == (g_color_phys >> 20) ? 0 : find_hole(zcopy_addr >> 20, 0x10000);
        tprintf("PI\t%s\tcolour %06lX\tdepth %06lX\t%06lX\t%06lX\t%06lX\n", rlists[li].name, (unsigned long)g_color_phys, (unsigned long)zcopy_addr,
                (unsigned long)PhysicalAddr(dma_buf), (unsigned long)base[1], (unsigned long)base[2]);
        for (int v = 0; v < 2 && !rdp_dead; v++)
        {
            set_vi(v ? rlists[li].vi_ctrl : 0);
            uint32_t ticks = 0, c = p_run(first, len, 0, 0, &ticks, 0, NULL, NULL);
            uint32_t probe = vi_probe();
            tprintf("D\t%s\t%s\tnone\t-\t000000\t%lu\t0\t0.00\t%lu\n", rlists[li].name, v ? "game" : "vi_off", (unsigned long)c, (unsigned long)probe);
            for (int q = 0; q < 4 && !rdp_dead; q++)
                for (int w = 0; w < 3 && !rdp_dead; w++)
                {
                    if (w && !base[w]) { tprintf("D\t%s\t%s\t%s\t%s\tno hole\n", rlists[li].name, v ? "game" : "vi_off", dconds[q], dplaces[w]); continue; }
                    sdma_base = base[w];
                    uint32_t ops = 0, busy = 0;
                    c = p_run(first, len, 0, 0, NULL, scond_index(dconds[q]), &ops, &busy);
                    sdma_base = 0;
                    probe = vi_probe();
                    tprintf("D\t%s\t%s\t%s\t%s\t%06lX\t%lu\t%lu\t%.2f\t%lu\n", rlists[li].name, v ? "game" : "vi_off", dconds[q], dplaces[w],
                            (unsigned long)(base[w] ? base[w] : PhysicalAddr(dma_buf)), (unsigned long)c, (unsigned long)ops, ops ? (double)busy / ops : 0.0, (unsigned long)probe);
                }
            vi_console(); enable_interrupts(); save_to_sd_quiet(); disable_interrupts();
        }
        vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
    }
    vi_console();
}

/* ======================================================================= */
/* E (v56): what the SP DMA and the CPU cost the RDP with the VI on, in each title's VI mode.                      */
/* v55's "game" rows of BAR and DK64 were measured with the VI off: the 320x240 modes did not start (VI probe and   */
/* the list's own clock the same as with the VI off). v53's V series, where they did start, wrote VI_ORIGIN after   */
/* VI_CTRL; vi_start() does the same, checks with the probe that the VI is really fetching and tries again if not.  */
/* The transfers' 64 KiB are at 0x7D0000 (the megabyte of the command list, as in v52) and in a megabyte the list   */
/* does not use at all (v55: the list's megabyte costs about 2 clocks more than that).                              */
/* ======================================================================= */
static uint32_t vi_origin_console, probe_off, vi_origin_use;
static int vi_start(uint32_t ctrl, uint32_t *probe_out)   /* attempts needed; 0 = the VI could not be confirmed running */
{
    for (int attempt = 1; attempt <= 4; attempt++)
    {
        if (attempt > 1) { vi_console(); enable_interrupts(); wait_ms(60); disable_interrupts(); }
        set_vi(ctrl);
        HW_VI_ORIGIN = vi_origin_use ? vi_origin_use : vi_origin_console;
        wait_ms(40);
        uint32_t p = vi_probe();
        if (probe_out) *probe_out = p;
        if ((uint64_t)p * 1000 >= (uint64_t)probe_off * 1008) return attempt;
    }
    return 0;
}
static uint32_t e_run_cpu(uint32_t a, uint32_t len, int cond, uint32_t *ops_out, uint32_t *ticks_out)
{
    uint32_t best = 0xFFFFFFFF;
    for (int r = 0; r < RUNS && !rdp_dead; r++)
    {
        restore_z();
        if (cond == C_CHASE || cond == C_RWRITE) build_rchase();
        meas_t m2; timed_out = 0;
        uint32_t state[3] = { 0, 0x2545F491u, 0 }, ops = 0;
        dp_start_at(a, a + len);
        uint32_t t0 = get_ticks();
        while (!(HW_MI_INTR & MI_INTR_DP) && ops < 0x400000) ops += load_chunk(cond, state);
        uint32_t lt = get_ticks() - t0;
        dp_finish(&m2);
        if (rchase) data_cache_hit_writeback_invalidate(rchase, 65536);
        if (timed_out) { rdp_recover(); return 0; }
        if (m2.clock < best) { best = m2.clock; *ops_out = ops; *ticks_out = lt; }
    }
    return best;
}
static void series_e(void)
{
    tprintf("# E lines (v56): list (read from 0x700000), VI (vi_off / game), load (none / dma / cpu), condition, megabyte of the DMA's 64 KiB, address, DPC_CLOCK (smallest of %d), operations, ticks per operation (DMA: busy ticks per transfer), VI probe, attempts vi_start() needed (0 = the VI is NOT running: ignore the row)\n", RUNS);
    tprintf("# RDP clocks lost per operation = (clock - clock of 'none' under the same VI) / operations. cpu conditions as v42: chase = dependent data cache fills, icache = 32 B instruction fills, rwrite = random store (fill + write-back)\n");
    if (!mem_8mb) { tprintf("# E skipped: needs 8 MiB\n"); return; }
    if (dfs_init(DFS_DEFAULT_LOCATION) != DFS_ESUCCESS) { tprintf("# E skipped: no filesystem\n"); return; }
    static const char *const dconds[] = { "rd168_gap400", "wr344_gap400", "rd168_wr344_gap400" };
    static const int cconds[] = { C_CHASE, C_ICACHE, C_RWRITE }; static const char *const cnames2[] = { "chase", "icache", "rwrite" };
    vi_console();
    vi_origin_console = HW_VI_ORIGIN;
    set_vi(0); probe_off = vi_probe(); vi_console();
    tprintf("# VI probe with the VI off: %lu; console VI_ORIGIN %06lX\n", (unsigned long)probe_off, (unsigned long)vi_origin_console);
    for (int li = 0; li < N_RLISTS && !rdp_dead; li++)
    {
        uint32_t first, last, off, model; char info[160];
        vi_console();
        progress("E  %s", rlists[li].name);
        enable_interrupts();
        int ok = load_list(rlists[li].name, &var_pad1k, &first, &last, &off, &model, info, sizeof info);
        disable_interrupts();
        tprintf("XI\t%s\t%s\n", rlists[li].name, info);
        if (!ok) continue;
        uint32_t len = last - first, other = place_addr(PL_OTHER, 0x10000);
        tprintf("PI\t%s\tcolour %06lX\tdepth %06lX\t%06lX\t%06lX\n", rlists[li].name, (unsigned long)g_color_phys, (unsigned long)zcopy_addr, (unsigned long)PhysicalAddr(dma_buf), (unsigned long)other);
        for (int v = 0; v < 2 && !rdp_dead; v++)
        {
            uint32_t probe = 0; int att = 1;
            if (v) att = vi_start(rlists[li].vi_ctrl, &probe); else { set_vi(0); probe = vi_probe(); }
            const char *vn = v ? "game" : "vi_off";
            uint32_t ticks = 0, c = p_run(first, len, 0, 0, &ticks, 0, NULL, NULL);
            tprintf("E\t%s\t%s\tnone\tnone\t-\t000000\t%lu\t0\t0.00\t%lu\t%d\n", rlists[li].name, vn, (unsigned long)c, (unsigned long)probe, att);
            for (int q = 0; q < 3 && !rdp_dead; q++)
                for (int w = 0; w < 2 && !rdp_dead; w++)
                {
                    if (w && !other) { tprintf("E\t%s\t%s\tdma\t%s\tother_mib\tno hole\n", rlists[li].name, vn, dconds[q]); continue; }
                    sdma_base = w ? other : 0;
                    uint32_t ops = 0, busy = 0;
                    c = p_run(first, len, 0, 0, NULL, scond_index(dconds[q]), &ops, &busy);
                    sdma_base = 0;
                    tprintf("E\t%s\t%s\tdma\t%s\t%s\t%06lX\t%lu\t%lu\t%.2f\t%lu\t%d\n", rlists[li].name, vn, dconds[q], w ? "other_mib" : "list_mib(0x7D0000)",
                            (unsigned long)(w ? other : PhysicalAddr(dma_buf)), (unsigned long)c, (unsigned long)ops, ops ? (double)busy / ops : 0.0, (unsigned long)vi_probe(), att);
                }
            for (int q = 0; q < 3 && !rdp_dead; q++)
            {
                uint32_t ops = 0, lt = 0;
                c = e_run_cpu(first, len, cconds[q], &ops, &lt);
                tprintf("E\t%s\t%s\tcpu\t%s\t-\t000000\t%lu\t%lu\t%.2f\t%lu\t%d\n", rlists[li].name, vn, cnames2[q], (unsigned long)c, (unsigned long)ops, ops ? (double)lt / ops : 0.0, (unsigned long)vi_probe(), att);
            }
            HW_VI_ORIGIN = vi_origin_console;
            vi_console(); enable_interrupts(); save_to_sd_quiet(); disable_interrupts();
        }
        vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
    }
    vi_console();
}

/* ======================================================================= */
/* F (v57): where the RDRAM side of an SP DMA is, with the VI on and confirmed running (v55's question; its BAR /   */
/* DK64 rows were void). Megabytes: one the list does not use, the colour buffer's, the depth buffer's; and, with   */
/* the VI on, the VI showing the megabyte the DMA uses (VI_ORIGIN moved there). Conditions include back-to-back     */
/* transfers, which is how a task's bursts look.                                                                    */
/* ======================================================================= */
static void series_f(void)
{
    tprintf("# F lines (v57): list (read from 0x700000), VI (vi_off / game = the title's mode showing the console buffer / game_vi_dma_mib = the same showing the megabyte the DMA uses), condition, megabyte of the DMA's 64 KiB, address, VI_ORIGIN, DPC_CLOCK (smallest of %d), transfers, busy ticks per transfer, VI probe, attempts vi_start() needed (0 = the VI is NOT running: ignore the row)\n", RUNS);
    tprintf("# RDP clocks lost per transfer = (clock - clock of 'none' under the same VI) / transfers. Conditions without _gap are back to back\n");
    if (!mem_8mb) { tprintf("# F skipped: needs 8 MiB\n"); return; }
    if (dfs_init(DFS_DEFAULT_LOCATION) != DFS_ESUCCESS) { tprintf("# F skipped: no filesystem\n"); return; }
    static const char *const dconds[] = { "rd168_gap400", "wr344_gap400", "rd168_wr344_gap400", "rd168", "wr344", "rd1024" };
    static const char *const pnames[] = { "other_mib", "color_mib", "depth_mib" };
    static const char *const vnames[] = { "vi_off", "game", "game_vi_dma_mib" };
    vi_console();
    vi_origin_console = HW_VI_ORIGIN;
    set_vi(0); probe_off = vi_probe(); vi_console();
    tprintf("# VI probe with the VI off: %lu; console VI_ORIGIN %06lX\n", (unsigned long)probe_off, (unsigned long)vi_origin_console);
    for (int li = 0; li < N_RLISTS && !rdp_dead; li++)
    {
        uint32_t first, last, off, model; char info[160];
        vi_console();
        progress("F  %s", rlists[li].name);
        enable_interrupts();
        int ok = load_list(rlists[li].name, &var_pad1k, &first, &last, &off, &model, info, sizeof info);
        disable_interrupts();
        tprintf("XI\t%s\t%s\n", rlists[li].name, info);
        if (!ok) continue;
        uint32_t len = last - first, base[3];
        base[0] = place_addr(PL_OTHER, 0x10000); base[1] = place_addr(PL_COLOR, 0x10000); base[2] = place_addr(PL_DEPTH, 0x10000);
        /* the VI shows 150 KiB of the megabyte the DMA uses: the other half of that megabyte */
        uint32_t vi_other = base[0] ? (base[0] & 0xF00000) + ((base[0] & 0xFFFFF) < 0x80000 ? 0xC0000 : 0x10000) : 0;
        tprintf("PI\t%s\tcolour %06lX\tdepth %06lX\tother %06lX\tcolor_mib %06lX\tdepth_mib %06lX\tvi_dma_mib origin %06lX\n", rlists[li].name, (unsigned long)g_color_phys, (unsigned long)zcopy_addr,
                (unsigned long)base[0], (unsigned long)base[1], (unsigned long)base[2], (unsigned long)vi_other);
        for (int v = 0; v < 3 && !rdp_dead; v++)
        {
            uint32_t probe = 0; int att = 1;
            if (v == 2 && !vi_other) continue;
            vi_origin_use = v == 2 ? vi_other : 0;
            if (v) att = vi_start(rlists[li].vi_ctrl, &probe); else { set_vi(0); probe = vi_probe(); }
            uint32_t origin = v ? (vi_origin_use ? vi_origin_use : vi_origin_console) : 0;
            uint32_t ticks = 0, c = p_run(first, len, 0, 0, &ticks, 0, NULL, NULL);
            tprintf("F\t%s\t%s\tnone\t-\t000000\t%06lX\t%lu\t0\t0.00\t%lu\t%d\n", rlists[li].name, vnames[v], (unsigned long)origin, (unsigned long)c, (unsigned long)probe, att);
            for (int q = 0; q < 6 && !rdp_dead; q++)
                for (int w = 0; w < (v == 2 ? 1 : 3) && !rdp_dead; w++)
                {
                    if (!base[w]) { tprintf("F\t%s\t%s\t%s\t%s\tno hole\n", rlists[li].name, vnames[v], dconds[q], pnames[w]); continue; }
                    sdma_base = base[w];
                    uint32_t ops = 0, busy = 0;
                    c = p_run(first, len, 0, 0, NULL, scond_index(dconds[q]), &ops, &busy);
                    sdma_base = 0;
                    tprintf("F\t%s\t%s\t%s\t%s\t%06lX\t%06lX\t%lu\t%lu\t%.2f\t%lu\t%d\n", rlists[li].name, vnames[v], dconds[q], pnames[w],
                            (unsigned long)base[w], (unsigned long)origin, (unsigned long)c, (unsigned long)ops, ops ? (double)busy / ops : 0.0, (unsigned long)vi_probe(), att);
                }
            vi_origin_use = 0;
            HW_VI_ORIGIN = vi_origin_console;
            vi_console(); enable_interrupts(); save_to_sd_quiet(); disable_interrupts();
        }
        vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
    }
    vi_console();
}

/* ======================================================================= */
/* Y: synthetic triangles, one property of the games' triangles at a time, on top of v22's W triangles         */
/*    (2cyc_tex_blend_z, random positions, H spans of w pixels). v22 found the game lists 10-20% dearer per span */
/*    than these; the candidates are the mode bits (AA, perspective, LOD, dither, TLUT), slanted edges (the edge */
/*    walker visits floor(xmin)..floor(xmax) over 4 sub-scanlines), attribute slopes, strips, interleaved state. */
/* ======================================================================= */

#define OM_TEX_2CYC (OM_2CYC | OM_BILERP | OM_BI_LERP01 | OM_NO_DITHER)
#define OM_TEX_1CYC (OM_1CYC | OM_BILERP | OM_BI_LERP01 | OM_NO_DITHER)
#define OM_BLENDL   (OM_FORCE_BLEND | OM_IMAGE_READ | OM_B_M2A_MEM)
#define OM_ZL       (OM_Z_COMPARE | OM_Z_UPDATE)
#define Y_SPANS 4096
#define Y_H     8
enum { SH_RECT, SH_SHEAR_HALF, SH_SHEAR_TWO, SH_APEX, SH_RECT_FRAC };
enum { PL_RANDOM, PL_STRIP, PL_SAME, PL_RANDOM_Y, PL_RANDOM_X };
enum { IL_NONE, IL_STATE1, IL_STATE8, IL_TILE1, IL_LOAD8, IL_SYNCPIPE1 };
enum { TX_RGBA16, TX_CI4, TX_RGBA32, TX_I8 };
typedef struct {
    const char *name;
    uint32_t om_hi, om_lo;      /* other modes (hi = bits 32..55) */
    int shape, place, inter, tex, op; /* op: triangle opcode 0x08..0x0F */
    int slopes;                 /* 1: shade/texture/depth slopes nonzero */
    int lod;                    /* 1: tile 1 defined too (for TEX_LOD) */
    uint32_t fb_phys, zb_phys;  /* 0 = the default arena; else absolute RDRAM addresses of the colour / depth buffers */
    int zclear;                 /* 0 = far (all pass), 1 = near (all fail) */
} ycase_t;
#define BAR_HI  0x182c0fu
#define BAR_LO  0x0c182078u
#define DK_HI   0x882c0fu
#define DK_LO   0x00552078u
#define W_HI    (OM_TEX_2CYC)
#define W_LO    (OM_BLENDL | OM_ZL)
#define W1_HI   (OM_TEX_1CYC)
#define YB      SH_RECT, PL_RANDOM, IL_NONE, TX_RGBA16, 0x0F, 0, 0
static const ycase_t ycases[] = {
    { "base",            W_HI, W_LO, YB, 0, 0, 0 },     /* = v22 W / v23 base */
    /* depth: all fail, compare off, update off (the v23 X lists: no_zcmp -14..-20%, no_zupd -2.5..-7%) */
    { "zfail",           W_HI, W_LO, YB, 0, 0, 1 },
    { "no_zcmp",         W_HI, W_LO & ~OM_Z_COMPARE, YB, 0, 0, 0 },
    { "no_zupd",         W_HI, W_LO & ~OM_Z_UPDATE, YB, 0, 0, 0 },
    { "no_imrd",         W_HI, W_LO & ~OM_IMAGE_READ, YB, 0, 0, 0 },
    /* where the colour and depth buffers sit in RDRAM (the games: BAR colour 0x200000 / depth 0x3DA800, replayed +1 MiB; DK64 0x1D240 / 0x5D2E00, replayed +1 MiB) */
    { "fbzb_adjacent",   W_HI, W_LO, YB, 0x300000, 0x325800, 0 },
    { "fbzb_300k",       W_HI, W_LO, YB, 0x300000, 0x34B000, 0 },    /* the default arena's spacing, at a fixed place */
    { "fbzb_1m",         W_HI, W_LO, YB, 0x300000, 0x400000, 0 },
    { "fbzb_bar",        W_HI, W_LO, YB, 0x200000, 0x3DA800, 0 },    /* BAR as in the game */
    { "fbzb_bar_reloc",  W_HI, W_LO, YB, 0x300000, 0x4DA800, 0 },    /* BAR as replayed in X */
    { "fbzb_2m",         W_HI, W_LO, YB, 0x200000, 0x400000, 0 },
    { "fbzb_4m",         W_HI, W_LO, YB, 0x200000, 0x600000, 0 },
    { "fbzb_dk_like",    W1_HI, W_LO, YB, 0x21D240, 0x6D2E00, 0 },   /* DK64's depth address, colour 1 MiB above the replayed one (1-cycle) */
    { "fbzb_adjacent2m", W_HI, W_LO, YB, 0x200000, 0x225800, 0 },
    { "fbzb_bar_om",     BAR_HI, BAR_LO, YB, 0x300000, 0x4DA800, 0 },
    /* v23's cases that were not reached (the ROM stopped after state_every8 on both consoles) */
    { "syncpipe_every1", W_HI, W_LO, SH_RECT, PL_RANDOM, IL_SYNCPIPE1, TX_RGBA16, 0x0F, 0, 0, 0, 0, 0 },
    { "tile_every1",     W_HI, W_LO, SH_RECT, PL_RANDOM, IL_TILE1, TX_RGBA16, 0x0F, 0, 0, 0, 0, 0 },
    { "load_every8",     W_HI, W_LO, SH_RECT, PL_RANDOM, IL_LOAD8, TX_RGBA16, 0x0F, 0, 0, 0, 0, 0 },
    { "ci4_tlut",        W_HI | (1u << 15), W_LO, SH_RECT, PL_RANDOM, IL_NONE, TX_CI4, 0x0F, 0, 0, 0, 0, 0 },
    { "rgba32_tex",      W_HI, W_LO, SH_RECT, PL_RANDOM, IL_NONE, TX_RGBA32, 0x0F, 0, 0, 0, 0, 0 },
    { "i8_tex",          W_HI, W_LO, SH_RECT, PL_RANDOM, IL_NONE, TX_I8, 0x0F, 0, 0, 0, 0, 0 },
    { "op_0b_texz",      W_HI, W_LO, SH_RECT, PL_RANDOM, IL_NONE, TX_RGBA16, 0x0B, 0, 0, 0, 0, 0 },
    { "op_09_z",         W_HI, W_LO, SH_RECT, PL_RANDOM, IL_NONE, TX_RGBA16, 0x09, 0, 0, 0, 0, 0 },
    { "op_08_plain",     W_HI, W_LO & ~OM_ZL, SH_RECT, PL_RANDOM, IL_NONE, TX_RGBA16, 0x08, 0, 0, 0, 0, 0 },
    { "1cyc_base",       W1_HI, W_LO, YB, 0, 0, 0 },
    { "1cyc_apex",       W1_HI, W_LO, SH_APEX, PL_RANDOM, IL_NONE, TX_RGBA16, 0x0F, 0, 0, 0, 0, 0 },
    { "1cyc_aa",         W1_HI, W_LO | (1u << 3), YB, 0, 0, 0 },
    { "1cyc_atomic",     W1_HI | (1u << 23), W_LO, YB, 0, 0, 0 },
    { "dk_om",           DK_HI, DK_LO, YB, 0, 0, 0 },
    { "dk_om_noatomic",  DK_HI & ~(1u << 23), DK_LO, YB, 0, 0, 0 },
    { "dk_om_apex",      DK_HI, DK_LO, SH_APEX, PL_RANDOM, IL_NONE, TX_RGBA16, 0x0F, 1, 0, 0, 0, 0 },
    { "2cyc_atomic",     W_HI | (1u << 23), W_LO, YB, 0, 0, 0 },
    /* locality once more: only the row random (same x), only the column random (same rows) */
    { "random_rows",     W_HI, W_LO, SH_RECT, PL_RANDOM_Y, IL_NONE, TX_RGBA16, 0x0F, 0, 0, 0, 0, 0 },
    { "random_cols",     W_HI, W_LO, SH_RECT, PL_RANDOM_X, IL_NONE, TX_RGBA16, 0x0F, 0, 0, 0, 0, 0 },
    { "same_place",      W_HI, W_LO, SH_RECT, PL_SAME, IL_NONE, TX_RGBA16, 0x0F, 0, 0, 0, 0, 0 },
};
#define N_YCASES ((int)(sizeof ycases / sizeof ycases[0]))

/* one triangle of H rows whose spans average w pixels, starting at x0 (left edge of the top row), y0 */
static int g_zdescend; static uint32_t g_tri_index;
static void emit_tri_y(cbuf_t *c, const ycase_t *y, int x0, int y0, int w, int H, uint32_t rnd)
{
    int op = y->op;
    int64_t xh, xm, xl, dxh = 0, dxm = 0, dxl = 0; int ym;
    int64_t X0 = (int64_t)x0 << 16, W = (int64_t)w << 16;
    switch (y->shape)
    {
    default:
    case SH_RECT:      xh = X0; xm = xl = X0 + W; ym = y0 + H; break;
    case SH_RECT_FRAC: xh = X0 + 0x8000; xm = xl = X0 + W + 0x8000; ym = y0 + H; break;
    case SH_SHEAR_HALF: xh = X0; xm = xl = X0 + W; dxh = dxm = dxl = 0x8000; ym = y0 + H; break;      /* all edges +0.5 px per row */
    case SH_SHEAR_TWO:  xh = X0; xm = xl = X0 + W; dxh = dxm = dxl = 0x20000; ym = y0 + H; break;     /* +2 px per row */
    case SH_APEX:                                                                                      /* apex at the top centre, base 2w wide: spans average w */
        xh = xm = xl = X0 + W; dxh = -(W / H); dxm = dxl = W / H; ym = y0 + H; break;
    }
    /* lft (bit 55): major edge on the left when the major edge is the one with the smaller x */
    uint64_t lft = (y->shape == SH_APEX || dxh <= dxm) ? 1ull << 55 : 0;
    uint64_t yl = (uint64_t)((y0 + H) * 4) & 0x3FFF, ymw = (uint64_t)(ym * 4) & 0x3FFF, yhw = (uint64_t)(y0 * 4) & 0x3FFF;
    emit(c, CMD(op) | lft | yl << 32 | ymw << 16 | yhw);
    emit(c, (uint64_t)(uint32_t)xl << 32 | (uint32_t)dxl);
    emit(c, (uint64_t)(uint32_t)xh << 32 | (uint32_t)dxh);
    emit(c, (uint64_t)(uint32_t)xm << 32 | (uint32_t)dxm);
    int shade = op & 4, tex = op & 2, z = op & 1;
    if (shade)
    {
        emit(c, 0x00FF00C000800040ull);
        if (y->slopes) { emit(c, 0x0001000200030004ull); emit(c, 0); emit(c, 0); emit(c, 0xFFFF0001FFFF0001ull); emit(c, 0x0001FFFF0001FFFFull); emit(c, 0); emit(c, 0); }
        else { emit(c, 0); emit(c, 0); emit(c, 0); emit(c, 0); emit(c, 0); emit(c, 0); emit(c, 0); }
    }
    if (tex)
    {
        /* S, T start at a random texel (10.5), W = 1; DsDx = 1/32 texel (v22) or one texel per pixel with slopes */
        uint64_t s0 = (uint64_t)((rnd >> 3) & 0x3FF) << 48 | (uint64_t)((rnd >> 13) & 0x3FF) << 32;
        emit(c, s0 | 0x00010000ull);                                                  /* S.i T.i | W.i 0 */
        if (y->slopes) { emit(c, (uint64_t)0x0020 << 48 | (uint64_t)0x0008 << 32); emit(c, 0); emit(c, 0); emit(c, (uint64_t)0x0008 << 48 | (uint64_t)0x0020 << 32); emit(c, (uint64_t)0x0010 << 48 | (uint64_t)0x0010 << 32); emit(c, 0); emit(c, 0); }
        else { emit(c, (uint64_t)(1u << 16) << 32); emit(c, 0); emit(c, 0); emit(c, 0); emit(c, (uint64_t)(1u << 16)); emit(c, 0); emit(c, 0); }
    }
    if (z)
    {
        if (y->slopes) { emit(c, (uint64_t)0x40000000ull << 32 | 0x00001000u); emit(c, (uint64_t)0x00001000ull << 32 | 0x00001000u); }
        else if (g_zdescend) { emit(c, (uint64_t)(0x7FF00000u - g_tri_index * 0xF0000u) << 32); emit(c, 0); }   /* v65: every triangle nearer than the one before: every pixel passes whatever it lies on */
        else { emit(c, (uint64_t)0x40000000ull << 32); emit(c, 0); }
    }
}

static void y_texture_setup(cbuf_t *c, const ycase_t *y)
{
    switch (y->tex)
    {
    default:
    case TX_RGBA16:
        set_texture_image(c, FMT_RGBA, SZ_16, 32, PhysicalAddr(tex16));
        set_tile(c, 7, FMT_RGBA, SZ_16, 8, 0, 0, 0); sync_load(c); load_tile(c, 7, 0, 0, 31, 31); sync_pipe(c);
        set_tile(c, 0, FMT_RGBA, SZ_16, 8, 0, 5, 5); set_tile_size(c, 0, 0, 0, 31, 31);
        if (y->lod) { set_tile(c, 1, FMT_RGBA, SZ_16, 8, 0, 5, 5); set_tile_size(c, 1, 0, 0, 31, 31); }
        break;
    case TX_RGBA32:
        set_texture_image(c, FMT_RGBA, SZ_32, 32, PhysicalAddr(tex16));                  /* 32x16 of the 2 KiB buffer, read as 32-bit */
        set_tile(c, 7, FMT_RGBA, SZ_32, 8, 0, 0, 0); sync_load(c); load_tile(c, 7, 0, 0, 31, 15); sync_pipe(c);
        set_tile(c, 0, FMT_RGBA, SZ_32, 8, 0, 4, 5); set_tile_size(c, 0, 0, 0, 31, 15);
        break;
    case TX_I8:
        set_texture_image(c, FMT_I, SZ_8, 32, PhysicalAddr(tex16));
        set_tile(c, 7, FMT_I, SZ_8, 4, 0, 0, 0); sync_load(c); load_tile(c, 7, 0, 0, 31, 31); sync_pipe(c);
        set_tile(c, 0, FMT_I, SZ_8, 4, 0, 5, 5); set_tile_size(c, 0, 0, 0, 31, 31);
        break;
    case TX_CI4:
        set_texture_image(c, FMT_RGBA, SZ_16, 16, PhysicalAddr(tex16));                  /* the palette: 16 entries */
        set_tile(c, 5, FMT_RGBA, SZ_16, 0, 256, 0, 0); sync_load(c); tile_cmd(c, 0x30, 5, 0, 0, 15, 0); sync_pipe(c);
        set_texture_image(c, FMT_CI, SZ_4, 32, PhysicalAddr(tex16) + 64);
        set_tile(c, 7, FMT_CI, SZ_4, 2, 0, 0, 0); sync_load(c); load_tile(c, 7, 0, 0, 31, 31); sync_pipe(c);
        set_tile(c, 0, FMT_CI, SZ_4, 2, 0, 5, 5); set_tile_size(c, 0, 0, 0, 31, 31);
        break;
    }
}

static void y_setup(const ycase_t *y)
{
    cbuf_t *c = &cb_setup;
    c->p = c->start;
    sync_pipe(c);
    set_color_image(c, SZ_16, fb_width, PhysicalAddr(fb));
    set_mask_image(c, PhysicalAddr(zb));
    set_scissor(c);
    emit(c, CMD(0x3A) | 0xC08040FF);
    emit(c, CMD(0x3B) | 0x80C0FFFF);
    set_prim_depth(c, 0x7000);
    emit(c, CMD(0x37) | 0x7BDE7BDEu);
    emit(c, CMD(0x39) | 0x808080FF);            /* blend color */
    y_texture_setup(c, y);
    emit(c, CMD(0x2F) | (uint64_t)y->om_hi << 32 | y->om_lo);
    int cyc2 = ((y->om_hi >> 20) & 3) == 1;
    comb_t c0 = (y->op & 2) ? CC_TEXPRIM : CC_PRIM;
    emit(c, cyc2 ? combine_cmd(c0, CC_COMBENV) : combine_cmd(c0, c0));
    sync_full(c);
    timed_out = 0;
    dp_run(c, NULL);
}

/* ======================================================================= */
/* H (v59): what a CPU cache line transfer costs the RDP, by where in RDRAM it is. v42's values were taken with the */
/* data loads in the megabyte of the command list (0x7D0000) and the instruction load in this ROM's own code        */
/* (megabyte 0, which the replayed lists do not use). In the games most of BAR's CPU transfers are in the megabyte  */
/* of its command FIFO, and most of DK64's and the MGC demo's in megabytes the RDP does not use.                    */
/* ======================================================================= */
static void series_h(void)
{
    tprintf("# H lines (v59): list (read from 0x700000), VI (vi_off / game = the title's mode showing the console buffer / game_vi_load_mib = the same showing the megabyte the load uses), CPU load (chase = data cache fills, icache = instruction cache fills, rwrite = random stores: fill + write-back), megabyte of the load's 64 KiB, address, VI_ORIGIN, DPC_CLOCK (smallest of %d), operations, RDP clocks lost per operation = (clock - clock of 'none' under the same VI) / operations, VI probe, attempts vi_start() needed (0 = the VI is NOT running: ignore the row)\n", RUNS);
    if (!mem_8mb) { tprintf("# H skipped: needs 8 MiB\n"); return; }
    if (dfs_init(DFS_DEFAULT_LOCATION) != DFS_ESUCCESS) { tprintf("# H skipped: no filesystem\n"); return; }
    static const int cconds[] = { C_CHASE, C_ICACHE, C_RWRITE }; static const char *const cnames2[] = { "chase", "icache", "rwrite" };
    static const char *const pnames[] = { "other_mib", "list_mib", "color_mib", "depth_mib" };
    static const char *const vnames[] = { "vi_off", "game", "game_vi_load_mib" };
    vi_console();
    vi_origin_console = HW_VI_ORIGIN;
    set_vi(0); probe_off = vi_probe(); vi_console();
    tprintf("# VI probe with the VI off: %lu; console VI_ORIGIN %06lX\n", (unsigned long)probe_off, (unsigned long)vi_origin_console);
    for (int li = 0; li < N_RLISTS && !rdp_dead; li++)
    {
        uint32_t first, last, off, model; char info[160];
        vi_console();
        progress("H  %s", rlists[li].name);
        enable_interrupts();
        int ok = load_list(rlists[li].name, &var_pad1k, &first, &last, &off, &model, info, sizeof info);
        disable_interrupts();
        tprintf("XI\t%s\t%s\n", rlists[li].name, info);
        if (!ok) continue;
        uint32_t len = last - first, base[4];
        base[0] = place_addr(PL_OTHER, 0x10000); base[1] = PhysicalAddr(dma_buf); base[2] = place_addr(PL_COLOR, 0x10000); base[3] = place_addr(PL_DEPTH, 0x10000);
        uint32_t vi_other = base[0] ? (base[0] & 0xF00000) + ((base[0] & 0xFFFFF) < 0x80000 ? 0xC0000 : 0x10000) : 0;
        tprintf("PI\t%s\tcolour %06lX\tdepth %06lX\tother %06lX\tlist_mib %06lX\tcolor_mib %06lX\tdepth_mib %06lX\tvi_load_mib origin %06lX\n", rlists[li].name, (unsigned long)g_color_phys, (unsigned long)zcopy_addr,
                (unsigned long)base[0], (unsigned long)base[1], (unsigned long)base[2], (unsigned long)base[3], (unsigned long)vi_other);
        for (int v = 0; v < 3 && !rdp_dead; v++)
        {
            uint32_t probe = 0; int att = 1;
            if (v == 2 && !vi_other) continue;
            vi_origin_use = v == 2 ? vi_other : 0;
            if (v) att = vi_start(rlists[li].vi_ctrl, &probe); else { set_vi(0); probe = vi_probe(); }
            uint32_t origin = v ? (vi_origin_use ? vi_origin_use : vi_origin_console) : 0;
            uint32_t ticks = 0, none = p_run(first, len, 0, 0, &ticks, 0, NULL, NULL);
            tprintf("H\t%s\t%s\tnone\t-\t000000\t%06lX\t%lu\t0\t0.00\t%lu\t%d\n", rlists[li].name, vnames[v], (unsigned long)origin, (unsigned long)none, (unsigned long)probe, att);
            for (int w = 0; w < (v == 2 ? 1 : 4) && !rdp_dead; w++)
            {
                if (!base[w]) { tprintf("H\t%s\t%s\t-\t%s\tno hole\n", rlists[li].name, vnames[v], pnames[w]); continue; }
                load_base = base[w];
                for (int q = 0; q < 3 && !rdp_dead; q++)
                {
                    uint32_t ops = 0, lt = 0;
                    if (cconds[q] == C_ICACHE) build_icode(base[w]);    /* the same 64 KiB as the data loads (they rebuild their chain before each run) */
                    uint32_t c = e_run_cpu(first, len, cconds[q], &ops, &lt);
                    tprintf("H\t%s\t%s\t%s\t%s\t%06lX\t%06lX\t%lu\t%lu\t%.2f\t%lu\t%d\n", rlists[li].name, vnames[v], cnames2[q], pnames[w], (unsigned long)base[w], (unsigned long)origin,
                            (unsigned long)c, (unsigned long)ops, ops ? (double)((int32_t)(c - none)) / ops : 0.0, (unsigned long)vi_probe(), att);
                }
                load_base = 0; icode = NULL;
            }
            vi_origin_use = 0;
            HW_VI_ORIGIN = vi_origin_console;
            vi_console(); enable_interrupts(); save_to_sd_quiet(); disable_interrupts();
        }
        vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
    }
    vi_console();
}

/* ======================================================================= */
/* J (v61): what a CPU cache line transfer costs the RDP beside many game lists. v59 / v60: the cost depends on     */
/* what the RDP is drawing (DK64's list 0.8 times the others; synthetic depth-compared spans: falling with the     */
/* span width), and a model built from the synthetic spans does not give the game lists. The loads are in a        */
/* megabyte the list does not use, the VI is off; the DPC counters of every run are recorded.                      */
/* ======================================================================= */
static const char *const jlists[] = {
    "mgc_p1_0152.bin",
    "mgc_p2_1802.bin",
    "mgc_p3_2555.bin",
    "mgc_p4_3794.bin",
    "mgc_p4_4316.bin",
    "mgc_p4_4772.bin",
    "mgc_p5_5075.bin",
    "mgc_p5_5360.bin",
    "mgc_p6_5810.bin",
    "bar_s1716.bin",
    "bar_i2274.bin",
    "bar_s1745.bin",
    "bar_s1767.bin",
    "bar_2316.bin",
    "bar_s1800.bin",
    "bar_s1840.bin",
    "bar_s1905.bin",
    "bar_s1960.bin",
    "bar_s2000.bin",
    "bar_s2060.bin",
    "bar_s2120.bin",
    "bar_s2180.bin",
    "bar_s2240.bin",
    "dk64_s6310.bin",
    "dk64_s6340.bin",
    "dk64_d6373.bin",
    "dk64_s6400.bin",
    "dk64_s6430.bin",
    "dk64_s6455.bin",
};
#define N_JLISTS ((int)(sizeof jlists / sizeof jlists[0]))
static uint32_t j_run(uint32_t a, uint32_t len, int cond, uint32_t *ops_out, uint32_t *ticks_out, meas_t *mo, uint32_t *list_ticks)
{
    uint32_t best = 0xFFFFFFFF; *ops_out = 0; *ticks_out = 0;
    for (int r = 0; r < RUNS && !rdp_dead; r++)
    {
        restore_z();
        if (cond == C_CHASE || cond == C_RWRITE || cond == C_CHASE_GAP64 || cond == C_CHASE_GAP320 || cond == C_CHASE_GAP22 || cond == C_CHASE_GAP147) build_rchase();
        meas_t m2; timed_out = 0;
        uint32_t state[3] = { 0, 0x2545F491u, 0 }, ops = 0;
        dp_start_at(a, a + len);
        uint32_t t0 = get_ticks();
        if (cond != C_NONE) while (!(HW_MI_INTR & MI_INTR_DP) && ops < 0x400000) ops += load_chunk(cond, state);
        uint32_t lt = get_ticks() - t0;
        dp_finish(&m2);
        if (rchase) data_cache_hit_writeback_invalidate(rchase, 65536);
        if (timed_out) { rdp_recover(); return 0; }
        if (m2.clock < best) { best = m2.clock; *ops_out = ops; *ticks_out = lt; *mo = m2; *list_ticks = last_ticks; }
    }
    return best;
}
static void series_j(void)
{
    static const int cconds[] = { C_CHASE, C_CHASE_GAP64, C_CHASE_GAP320, C_ICACHE, C_RWRITE };
    static const char *const cnames2[] = { "chase", "chase_gap250", "chase_gap1000", "icache", "rwrite" };
    tprintf("# J lines (v61): list (read from 0x700000), CPU load (none / chase = data cache fills back to back / chase_gap250, chase_gap1000 = one data cache fill every ~250, ~1000 CPU cycles / icache = instruction cache fills / rwrite = random stores: fill + write-back), address of the load's 64 KiB (a megabyte the list does not use; the PI line says if it holds other data of the list after all), DPC_CLOCK (smallest of %d), operations, RDP clocks lost per operation = (clock - clock of 'none') / operations, COP0 ticks the load ran, DPC_PIPEBUSY, DPC_TMEM, DPC_BUFBUSY of that run, COP0 ticks from the list's start to its DP interrupt, VI probe after the run (VI off throughout: it should stay at the value below)\n", RUNS);
    if (!mem_8mb) { tprintf("# J skipped: needs 8 MiB\n"); return; }
    if (dfs_init(DFS_DEFAULT_LOCATION) != DFS_ESUCCESS) { tprintf("# J skipped: no filesystem\n"); return; }
    set_vi(0); probe_off = vi_probe(); vi_console();
    tprintf("# VI probe with the VI off: %lu\n", (unsigned long)probe_off);
    for (int li = 0; li < N_JLISTS && !rdp_dead; li++)
    {
        uint32_t first, last, off, model; char info[160];
        vi_console();
        progress("J  %d/%d  %s", li + 1, N_JLISTS, jlists[li]);
        enable_interrupts();
        int ok = load_list(jlists[li], &var_pad1k, &first, &last, &off, &model, info, sizeof info);
        disable_interrupts();
        tprintf("XI\t%s\t%s\n", jlists[li], info);
        if (!ok) continue;
        uint32_t len = last - first, base = place_addr(PL_OTHER, 0x10000);
        tprintf("PI\t%s\tcolour %06lX\tdepth %06lX\tload %06lX\t%s\n", jlists[li], (unsigned long)g_color_phys, (unsigned long)zcopy_addr, (unsigned long)base,
                !base ? "-" : busy_at(base & 0xF00000, (base & 0xF00000) + 0x100000) ? "megabyte_holds_list_data" : "megabyte_unused");
        set_vi(0);
        uint32_t ops = 0, lt = 0, lticks = 0; meas_t m = { 0, 0, 0, 0 };
        uint32_t none = j_run(first, len, C_NONE, &ops, &lt, &m, &lticks);
        tprintf("J\t%s\tnone\t000000\t%lu\t0\t0.00\t0\t%lu\t%lu\t%lu\t%lu\t%lu\n", jlists[li], (unsigned long)none, (unsigned long)m.pipebusy, (unsigned long)m.tmem, (unsigned long)m.bufbusy, (unsigned long)lticks, (unsigned long)vi_probe());
        if (!base) { tprintf("J\t%s\t-\tno hole\n", jlists[li]); continue; }
        load_base = base;
        for (int q = 0; q < 5 && !rdp_dead; q++)
        {
            if (cconds[q] == C_ICACHE) build_icode(base);    /* the same 64 KiB as the data loads (they rebuild their chain before each run) */
            uint32_t c = j_run(first, len, cconds[q], &ops, &lt, &m, &lticks);
            tprintf("J\t%s\t%s\t%06lX\t%lu\t%lu\t%.2f\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\n", jlists[li], cnames2[q], (unsigned long)base, (unsigned long)c, (unsigned long)ops,
                    ops ? (double)((int32_t)(c - none)) / ops : 0.0, (unsigned long)lt, (unsigned long)m.pipebusy, (unsigned long)m.tmem, (unsigned long)m.bufbusy, (unsigned long)lticks, (unsigned long)vi_probe());
        }
        load_base = 0; icode = NULL;
        if ((li & 3) == 3) { vi_console(); enable_interrupts(); save_to_sd_quiet(); disable_interrupts(); }
    }
    vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
}

/* ======================================================================= */
/* K (v62): which property of a game list makes a CPU transfer cheaper. v61: beside DK64's lists and those of BAR's  */
/* second scene a transfer costs 0.87 to 0.89 times what it costs beside BAR's first scene; DK64 draws everything   */
/* with ATOMIC_PRIM, BAR's second scene a third of its time with alpha compare. The lists as they are and with one  */
/* thing changed in every Set_Other_Modes (or with the texture loads removed).                                      */
/* ======================================================================= */
#define KV(n, m, o) { n, m, o, TRI_NONE, 0, 0, 1024, 0 }
typedef struct { const char *list; variant_t var; } kcase_t;
static const kcase_t kcases[] = {
    { "dk64_s6340.bin", { "drop_z", 0, P_DROP_Z, TRI_NONE, 0, 0, 1024, 0 } },
    { "bar_s1960.bin", { "full", 0, P_NONE, TRI_NONE, 0, 0, 1024, 0 } },
    { "bar_s1960.bin", { "om_no_zcmp", 0, P_NO_ZCMP, TRI_NONE, 0, 0, 1024, 0 } },
    { "bar_s1960.bin", { "z_near", 0, P_NONE, TRI_NONE, 1, 0, 1024, 0 } },
    { "bar_s2120.bin", { "full", 0, P_NONE, TRI_NONE, 0, 0, 1024, 0 } },
    { "bar_s2120.bin", { "om_no_zcmp", 0, P_NO_ZCMP, TRI_NONE, 0, 0, 1024, 0 } },
    { "bar_s2120.bin", { "z_near", 0, P_NONE, TRI_NONE, 1, 0, 1024, 0 } },
    { "bar_2316.bin", { "full", 0, P_NONE, TRI_NONE, 0, 0, 1024, 0 } },
    { "bar_2316.bin", { "om_no_zcmp", 0, P_NO_ZCMP, TRI_NONE, 0, 0, 1024, 0 } },
    { "bar_2316.bin", { "z_near", 0, P_NONE, TRI_NONE, 1, 0, 1024, 0 } },
    { "dk64_d6373.bin", { "om_no_zcmp", 0, P_NO_ZCMP, TRI_NONE, 0, 0, 1024, 0 } },
    { "dk64_s6340.bin", { "om_no_zcmp", 0, P_NO_ZCMP, TRI_NONE, 0, 0, 1024, 0 } },
    { "dk64_s6340.bin", { "z_near", 0, P_NONE, TRI_NONE, 1, 0, 1024, 0 } },
    { "bar_s2120.bin", { "z_near_tailpad", 0, P_NONE, TRI_NONE, 1, 0, 1024, 0 } },
    { "bar_2316.bin", { "full_tailpad", 0, P_NONE, TRI_NONE, 0, 0, 1024, 0 } },
};
#define N_KCASES ((int)(sizeof kcases / sizeof kcases[0]))
static const int kconds[] = { C_CHASE, C_CHASE_GAP22, C_CHASE_GAP64, C_CHASE_GAP147, C_ICACHE, C_ICACHE_GAP };
static const char *const knames[] = { "chase", "chase_gap125", "chase_gap250", "chase_gap500", "icache", "icache_gap250" };
/* v70: v67 and v69 stopped on the console at the same place: after the save that follows the loading of bar_s1960 'full' and before the
 * first save of its measurement, with no timeout line. The list that stops is fed to the RDP in steps of 2 KiB (whole commands: the
 * list is stored in 1 KiB chunks of whole commands), a line saved before every step. If the previous result file on the card ends in
 * a step that did not finish, that step is fed command by command this time. */
#define TRACE_STEP 2048u
static int sd_ok; static char save_path[64];
static char refine_list[40]; static uint32_t refine_a, refine_b; static int refine_on;
static void k_mark(void) { vi_console(); enable_interrupts(); save_to_sd_quiet(); disable_interrupts(); set_vi(0); }
static void read_previous(void)
{
#ifdef TEST_REFINE
    refine_on = 1; strcpy(refine_list, "bar_s1960.bin"); refine_a = TEST_REFINE; refine_b = TEST_REFINE + TRACE_STEP;
#else
    if (sd_ok <= 0) return;
    int n = atoi(save_path + strlen(save_path) - 7);       /* ..._NNN.txt: this run's file */
    if (n < 2) return;
    char prev[64];
    snprintf(prev, sizeof prev, "sd:/rdp_timing/rdp_timing_v" VERSION "_%03d.txt", n - 1);
    FILE *f = fopen(prev, "r");
    if (!f) return;
    static char line[512]; int at_start = 1, open_step = 0;
    while (fgets(line, sizeof line, f))
    {
        size_t l = strlen(line);
        if (at_start && l > 1)
        {
            unsigned long a = 0, b = 0; char name[40];
            open_step = sscanf(line, "KD\t%39[^\t]\tstep\t%lu\t%lu\tstarting", name, &a, &b) == 3 && strstr(line, "\tstarting") != NULL;
            if (open_step) { strcpy(refine_list, name); refine_a = (uint32_t)a; refine_b = (uint32_t)b; }
        }
        at_start = l > 0 && line[l - 1] == '\n';
    }
    fclose(f);
    refine_on = open_step;                                   /* the last line of the previous file is a step that did not finish */
    if (refine_on) tprintf("# the previous file %s ends in an unfinished step of %s (+%lu to +%lu): that part is fed command by command this time\n", prev, refine_list, (unsigned long)refine_a, (unsigned long)refine_b);
    else tprintf("# the previous file %s does not end in an unfinished step: the same run as before\n", prev);
#endif
}
static uint32_t trace_cmd_bytes(uint32_t phys)
{
    static const uint8_t len[64] = {
        1, 1, 1, 1, 1, 1, 1, 1, 4, 6,12,14,12,14,20,22,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    };
    return 8u * len[*(volatile uint8_t *)(0xA0000000u | phys) & 0x3F];
}
static void k_trace(const char *list, uint32_t first, uint32_t len)
{
    int fine = refine_on && !strcmp(list, refine_list);
    uint32_t fine_lo = refine_a / TRACE_STEP * TRACE_STEP, fine_hi = fine_lo + TRACE_STEP;
    tprintf("KD\t%s\ttrace\tbefore the depth buffer is restored\n", list); k_mark();
    restore_z();
    tprintf("KD\t%s\ttrace\tdepth buffer restored, DPC_STATUS %03lX; %lu bytes in steps of %u%s\n", list, (unsigned long)(HW_DPC_STATUS & 0x7FF), (unsigned long)len, (unsigned)TRACE_STEP,
            fine ? ", one command at a time in the step that did not finish last time" : "");
    uint32_t t = 0x400000; while ((HW_DPC_STATUS & DPC_PENDING) && --t) {}
    HW_DPC_STATUS = DPC_CLR_XBUS; HW_DPC_START = first; HW_DPC_STATUS = DPC_CLR_COUNTERS;
    uint32_t pos = 0; int stuck = 0;
    while (pos < len)
    {
        uint32_t next;
        volatile uint32_t *w = (volatile uint32_t *)(0xA0000000u | (first + pos));
        if (fine && pos >= fine_lo && pos < fine_hi)
        {
            next = pos;
            while (next < len && next < fine_hi && !w[(next - pos) / 4] && !w[(next - pos) / 4 + 1]) next += 8;      /* the padding (No_Op) goes with the command after it */
            if (next < len && next < fine_hi) next += trace_cmd_bytes(first + next);
            volatile uint32_t *q = w; uint32_t off = pos;
            while (off < next && !q[0] && !q[1]) { q += 2; off += 8; }
            if (off < next) tprintf("KD\t%s\tstep\t%lu\t%lu\tstarting\tcommand at +%lu: %08lX %08lX %08lX %08lX\n", list, (unsigned long)pos, (unsigned long)next, (unsigned long)off,
                                    (unsigned long)q[0], (unsigned long)q[1], (unsigned long)(off + 8 < next ? q[2] : 0), (unsigned long)(off + 8 < next ? q[3] : 0));
            else tprintf("KD\t%s\tstep\t%lu\t%lu\tstarting\tpadding only\n", list, (unsigned long)pos, (unsigned long)next);
        }
        else
        {
            next = pos + TRACE_STEP; if (next > len) next = len;
            tprintf("KD\t%s\tstep\t%lu\t%lu\tstarting\n", list, (unsigned long)pos, (unsigned long)next);
        }
        k_mark();
        HW_DPC_END = first + next;
        uint32_t to = 0x800000;
        while (--to) if ((HW_DPC_CURRENT & 0xFFFFFF) == first + next) break;         /* everything of the step fetched */
        uint32_t st = HW_DPC_STATUS & 0x7FF;
        for (volatile int d = 0; d < 20000; d++) {}
        tprintf("KD\t%s\tstep\t%lu\t%lu\t%s\tDPC_STATUS %03lX then %03lX\tCURRENT %06lX\tCLOCK %lu\n", list, (unsigned long)pos, (unsigned long)next, to ? "done" : "TIMEOUT",
                (unsigned long)st, (unsigned long)(HW_DPC_STATUS & 0x7FF), (unsigned long)(HW_DPC_CURRENT & 0xFFFFFF), (unsigned long)(HW_DPC_CLOCK & 0xFFFFFF));
        if (!to) { stuck = 1; break; }
        pos = next;
    }
    if (!stuck) { uint32_t to = 0x1000000; while (!(HW_MI_INTR & MI_INTR_DP) && --to) {} if (!to) stuck = 1; }
    tprintf("KD\t%s\ttrace\t%s\tDPC_STATUS %03lX\tCLOCK %lu\n", list, stuck ? "the RDP did not finish" : "end, the DP interrupt arrived", (unsigned long)(HW_DPC_STATUS & 0x7FF), (unsigned long)(HW_DPC_CLOCK & 0xFFFFFF));
    HW_MI_MODE = MI_CLEAR_DP_INT;
    k_mark();
    if (stuck) { rdp_dead = 1; timeouts++; }
}
/* ======================================================================= */
/* T (v71): what the RDP does with the command words that follow a Sync_Full. Up to v70 every replayed list had 10 to  */
/* 127 No_Op words after its Sync_Full (padding to 1 KiB). v70: the RDP hangs, or the CPU dies, within the first 20      */
/* words of a NEW list (all of them Set_* commands) when the list before it was shorter; DPC_STATUS reads 140 (DMA      */
/* busy, command busy) before such a start and 040 after a list fed in steps. If the RDP stops fetching at the          */
/* Sync_Full and takes the rest of the old range when the next list is started, it then reads whatever the new list    */
/* has put there. List A = a few fills, Sync_Full, n No_Op words; after its interrupt the n words are overwritten with */
/* fills of one marker pixel each; list B (one fill, Sync_Full, nothing after it) is started; which markers are set?  */
/* ======================================================================= */
#define T_SCRATCH 0x500000u
#define T_FILL1(x, y) (CMD(0x36) | FX2(x) << 44 | FX2(y) << 32 | FX2(x) << 12 | FX2(y))
static void series_t(void)
{
    static const int tails[] = { 0, 8, 24, 54, 106, 127 };
    tprintf("# T lines (v71): body of list A (short = one fill / busy = 400 fills of a row first), where list B is (other = another address / same = the address of list A, as the replayed lists), No_Op words after list A's Sync_Full; "
            "at list A's DP interrupt, 1 ms and 100 ms later: DPC_STATUS, DPC_CURRENT - list A's start (its end is the last column); the words after the Sync_Full are then overwritten with marker fills: markers set 50 ms later; "
            "after list B's DP interrupt + 100 ms: DPC_STATUS, DPC_CURRENT, markers set (number, first, last), pixel of list A, pixel of list B; list A's length\n");
    volatile uint16_t *px = (volatile uint16_t *)(0xA0000000u | T_SCRATCH);
    for (int body = 0; body < 2; body++)
    for (int same = 0; same < 2; same++)
    for (int ti = 0; ti < 6; ti++)
    {
        int n = tails[ti];
        for (int i = 0; i < 640; i++) px[i] = 0;
        uint32_t pa = LIST_BUF_PHYS, pb = same ? LIST_BUF_PHYS : LIST_BUF_PHYS + 0x40000;
        cbuf_t a; a.start = a.p = (uint64_t *)(0xA0000000u | pa);
        sync_pipe(&a); set_color_image(&a, SZ_16, FB_W, T_SCRATCH); set_scissor(&a);
        emit(&a, CMD(0x2F) | (uint64_t)OM_FILL << 32); emit(&a, CMD(0x37) | 0xFFFFFFFFu);
        if (body) for (int i = 0; i < 400; i++) emit(&a, CMD(0x36) | FX2(FB_W - 1) << 44 | FX2(1) << 32 | FX2(0) << 12 | FX2(1));
        emit(&a, T_FILL1(300, 0));
        sync_full(&a);
        uint64_t *tail = a.p;
        for (int i = 0; i < n; i++) emit(&a, 0);
        uint32_t alen = (uint32_t)((uintptr_t)a.p - (uintptr_t)a.start);
        uint32_t st[5], cu[5], to;
        HW_MI_MODE = MI_CLEAR_DP_INT;
        timed_out = 0; dp_start_at(pa, pa + alen);
        to = 0x1000000; while (!(HW_MI_INTR & MI_INTR_DP) && --to) {}
        st[0] = HW_DPC_STATUS & 0x7FF; cu[0] = HW_DPC_CURRENT & 0xFFFFFF;
        wait_ms(1);   st[1] = HW_DPC_STATUS & 0x7FF; cu[1] = HW_DPC_CURRENT & 0xFFFFFF;
        wait_ms(100); st[2] = HW_DPC_STATUS & 0x7FF; cu[2] = HW_DPC_CURRENT & 0xFFFFFF;
        HW_MI_MODE = MI_CLEAR_DP_INT;
        int a_timeout = !to;
        for (int i = 0; i < n; i++) tail[i] = T_FILL1(i, 0);
        wait_ms(50);
        int early = 0; for (int i = 0; i < n; i++) if (px[i]) early++;
        cbuf_t b; b.start = b.p = (uint64_t *)(0xA0000000u | pb);
        emit(&b, T_FILL1(310, 0)); sync_full(&b);
        timed_out = 0; dp_start_at(pb, pb + 16);
        to = 0x1000000; while (!(HW_MI_INTR & MI_INTR_DP) && --to) {}
        wait_ms(100); st[3] = HW_DPC_STATUS & 0x7FF; cu[3] = HW_DPC_CURRENT & 0xFFFFFF;
        HW_MI_MODE = MI_CLEAR_DP_INT;
        int cnt = 0, first = -1, last = -1; for (int i = 0; i < n; i++) if (px[i]) { cnt++; if (first < 0) first = i; last = i; }
        tprintf("T\t%s\t%s\t%d\t%03lX %ld\t%03lX %ld\t%03lX %ld\t%d\t%03lX %06lX\t%d\t%d\t%d\t%s\t%s\t%lu%s%s\n", body ? "busy" : "short", same ? "same" : "other", n,
                (unsigned long)st[0], (long)(cu[0] - pa), (unsigned long)st[1], (long)(cu[1] - pa), (unsigned long)st[2], (long)(cu[2] - pa), early,
                (unsigned long)st[3], (unsigned long)cu[3], cnt, first, last, px[300] ? "A_drawn" : "A_missing", px[310] ? "B_drawn" : "B_missing", (unsigned long)alen,
                a_timeout ? "\tLIST A TIMED OUT" : "", to ? "" : "\tLIST B TIMED OUT");
        enable_interrupts(); save_to_sd_quiet(); disable_interrupts();
        if (!to || a_timeout) break;
    }
}
/* a CPU exception (libdragon's screen would be the only trace of it): into the file first */
static void on_exception(exception_t *ex)
{
    static int once;
    if (!once++)
    {
        static char msg[256];
        snprintf(msg, sizeof msg, "# CPU EXCEPTION: %s (code %d), EPC %08lX, BadVAddr %08lX, cause %08lX, status %08lX, ra %08lX, sp %08lX\n", ex->info ? ex->info : "?", (int)ex->code,
                 (unsigned long)ex->regs->epc, (unsigned long)C0_BADVADDR(), (unsigned long)ex->regs->cr, (unsigned long)ex->regs->sr, (unsigned long)ex->regs->ra, (unsigned long)ex->regs->sp);
        tprintf("%s", msg); fputs(msg, stderr);
        vi_console();
        save_to_sd_quiet();
    }
    exception_default_handler(ex);
}
static void series_k(void)
{
    tprintf("# K lines (as v62; *_tailpad = No_Op words after the list's Sync_Full as up to v70; KD lines: the RDP's state before a list's first run): list (read from 0x700000), variant (full = as it is; om_* = one thing changed in every Set_Other_Modes: ATOMIC_PRIM off / on, alpha compare off / on, 1-cycle made 2-cycle, antialias off, IMAGE_READ off, TLUT off; no_load = the texture loads replaced by no-ops; no_rect_zfar = the fill and texture rectangles replaced by no-ops and the depth buffer preset to the farthest value; z_far / z_near = the depth-clearing fill removed and the depth buffer preset to the farthest value (every first draw passes, only the list's own overdraw fails) / the nearest (every test fails); tri_only_* = the same with the rectangles and texture loads replaced by no-ops; om_no_zcmp = the depth compare off in every Set_Other_Modes: every pixel is written; drop_noz / drop_z = the triangles and texture rectangles of 1/2-cycle modes without / with depth compare or update replaced by no-ops, fills and loads stay), CPU load (none / chase = data cache fills back to back / chase_gap125, 250, 500 = one data cache fill every ~125, ~250, ~500 CPU cycles / icache = instruction cache fills back to back / icache_gap250 = one every ~250 CPU cycles), address of the load's 64 KiB, DPC_CLOCK (smallest of %d), operations, RDP clocks lost per operation = (clock - clock of 'none') / operations, COP0 ticks the load ran, DPC_PIPEBUSY, DPC_TMEM, DPC_BUFBUSY of that run, COP0 ticks from the list's start to its DP interrupt, VI probe after the run. VI off\n", RUNS);
    if (!mem_8mb) { tprintf("# K skipped: needs 8 MiB\n"); return; }
    if (dfs_init(DFS_DEFAULT_LOCATION) != DFS_ESUCCESS) { tprintf("# K skipped: no filesystem\n"); return; }
    set_vi(0); probe_off = vi_probe(); vi_console();
    tprintf("# VI probe with the VI off: %lu\n", (unsigned long)probe_off);
#ifdef TEST_EXCEPTION
    *(volatile uint32_t *)0x00000004 = 1;
#endif
    for (int ki = 0; ki < N_KCASES && !rdp_dead; ki++)
    {
        const kcase_t *k = &kcases[ki];
        uint32_t first, last, off, model; char info[160];
        vi_console();
        progress("K  %d/%d  %s  %s", ki + 1, N_KCASES, k->list, k->var.name);
        tprintf("KS\t%s\t%s\tstarting (v62 stopped on the console between two saves: this line is saved before the variant runs)\n", k->list, k->var.name);
        enable_interrupts(); save_to_sd_quiet();
        tail_pad = strstr(k->var.name, "tailpad") != NULL;
        int ok = load_list(k->list, &k->var, &first, &last, &off, &model, info, sizeof info);
        disable_interrupts();
        tprintf("XI\t%s\t%s\t%s\n", k->list, k->var.name, info);
        enable_interrupts(); save_to_sd_quiet(); disable_interrupts();   /* v67: v62 and v66 stopped at bar_2316 full right after bar_s2120: is it the loading or the running? */
        if (!ok) continue;
        uint32_t len = last - first, base = place_addr(PL_OTHER, 0x10000);
        tprintf("PI\t%s\t%s\tcolour %06lX\tdepth %06lX\tload %06lX\t%s\n", k->list, k->var.name, (unsigned long)g_color_phys, (unsigned long)zcopy_addr, (unsigned long)base,
                !base ? "-" : busy_at(base & 0xF00000, (base & 0xF00000) + 0x100000) ? "megabyte_holds_list_data" : "megabyte_unused");
        tprintf("KD\t%s\t%s\tbefore the first run: DPC_STATUS %03lX, DPC_CURRENT %06lX; the list is %06lX to %06lX, %s\n", k->list, k->var.name, (unsigned long)(HW_DPC_STATUS & 0x7FF),
                (unsigned long)(HW_DPC_CURRENT & 0xFFFFFF), (unsigned long)first, (unsigned long)last, tail_pad ? "No_Op words follow its Sync_Full (as up to v70)" : "its Sync_Full is the last word");
        set_vi(0);
        uint32_t ops = 0, lt = 0, lticks = 0; meas_t m = { 0, 0, 0, 0 };
        uint32_t none = j_run(first, len, C_NONE, &ops, &lt, &m, &lticks);
        tprintf("K\t%s\t%s\tnone\t000000\t%lu\t0\t0.00\t0\t%lu\t%lu\t%lu\t%lu\t%lu\n", k->list, k->var.name, (unsigned long)none, (unsigned long)m.pipebusy, (unsigned long)m.tmem, (unsigned long)m.bufbusy, (unsigned long)lticks, (unsigned long)vi_probe());
        if (!base) { tprintf("K\t%s\t%s\t-\tno hole\n", k->list, k->var.name); continue; }
        load_base = base;
        for (int q = 0; q < 6 && !rdp_dead; q++)
        {
            if (kconds[q] == C_ICACHE) build_icode(base);
            if (kconds[q] == C_ICACHE_GAP) build_icode_gap(base, 64);
            tprintf("KC\t%s\t%s\t%s\tstarting\n", k->list, k->var.name, knames[q]);
            vi_console(); enable_interrupts(); save_to_sd_quiet(); disable_interrupts(); set_vi(0);   /* v68: v62 / v66 / v67 stopped in the middle of a variant without a timeout line (the console's VI mode back first: interrupts must not be enabled with the VI off) */
            uint32_t c = j_run(first, len, kconds[q], &ops, &lt, &m, &lticks);
            tprintf("K\t%s\t%s\t%s\t%06lX\t%lu\t%lu\t%.2f\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\n", k->list, k->var.name, knames[q], (unsigned long)base, (unsigned long)c, (unsigned long)ops,
                    ops ? (double)((int32_t)(c - none)) / ops : 0.0, (unsigned long)lt, (unsigned long)m.pipebusy, (unsigned long)m.tmem, (unsigned long)m.bufbusy, (unsigned long)lticks, (unsigned long)vi_probe());
        }
        load_base = 0; icode = NULL;
        vi_console(); enable_interrupts(); save_to_sd_quiet(); disable_interrupts();
    }
    vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
}

/* ======================================================================= */
/* G (v58): what a CPU bus transfer costs the RDP, by what the RDP is drawing. v42 found it to differ from list to  */
/* list (an instruction cache fill: 5.1 to 6.8 clocks beside the MGC and DK64 lists, 7.1 / 8.0 beside BAR's).       */
/* The Y triangles, one property at a time, with the CPU loads of v42 beside them; VI off and BAR's VI mode.        */
/* ======================================================================= */
static int g_div = 1;
static int g_build(const ycase_t *y, int w)
{
    int H = Y_H;
    cbuf_t *c = &cb_body; c->p = c->start;
    int ntri = Y_SPANS / H * 4 / g_div;   /* four times series Y: long enough for a few thousand transfers (v64: g_div for the wide spans) */
    uint32_t rnd = 0x1234567u;
    int sx = 0, sy = 0;
    for (int t = 0; t < ntri; t++)
    {
        int x0, y0, wmax = y->shape == SH_APEX ? 2 * w : w + (y->shape == SH_SHEAR_TWO ? 2 * H : y->shape == SH_SHEAR_HALF ? H / 2 + 1 : 1);
        rnd = rnd * 1664525u + 1013904223u;
        if (y->place == PL_STRIP)
        {
            x0 = sx; y0 = sy; sx += w; if (sx + wmax >= FB_W) { sx = 0; sy += H; if (sy + H >= FB_H) sy = 0; }
        }
        else if (y->place == PL_SAME) { x0 = 100; y0 = 100; }
        else if (y->place == PL_RANDOM_Y) { x0 = 100; y0 = (int)((rnd >> 20) % (uint32_t)(FB_H - H)); }
        else if (y->place == PL_RANDOM_X) { x0 = (int)((rnd >> 8) % (uint32_t)(FB_W - wmax)); y0 = 100; }
        else { x0 = (int)((rnd >> 8) % (uint32_t)(FB_W - wmax)); y0 = (int)((rnd >> 20) % (uint32_t)(FB_H - H)); }
        switch (y->inter)
        {
        case IL_STATE1: emit(c, CMD(0x2F) | (uint64_t)y->om_hi << 32 | y->om_lo); emit(c, combine_cmd(CC_TEXPRIM, CC_COMBENV)); break;
        case IL_STATE8: if ((t & 7) == 0) { emit(c, CMD(0x2F) | (uint64_t)y->om_hi << 32 | y->om_lo); emit(c, combine_cmd(CC_TEXPRIM, CC_COMBENV)); } break;
        case IL_SYNCPIPE1: sync_pipe(c); break;
        case IL_TILE1: set_tile(c, 0, FMT_RGBA, SZ_16, 8, 0, 5, 5); set_tile_size(c, 0, 0, 0, 31, 31); emit(c, CMD(0x28)); break;
        case IL_LOAD8: if ((t & 7) == 0) { sync_load(c); set_tile(c, 7, FMT_RGBA, SZ_16, 8, 0, 0, 0); load_block(c, 7, 32, 0); emit(c, CMD(0x28)); } break;
        default: break;
        }
        g_tri_index = (uint32_t)t;
        emit_tri_y(c, y, x0, y0, w, H, rnd);
    }
    sync_full(c);
    return ntri * H;
}
/* v72: the run kept is the one with the smallest DPC_PIPEBUSY (it stops with the RDP; DPC_CLOCK runs on until the load loop notices the end of the list); an emulator that does not count it (reads 0 or 1) falls back to DPC_CLOCK */
static uint32_t run_pipe, none_pipe;
static uint32_t g_run(const ycase_t *y, int cond, uint32_t *ops_out)
{
    uint32_t best = 0xFFFFFFFF, bestkey = 0xFFFFFFFF; *ops_out = 0;
    for (int r = 0; r < RUNS && !rdp_dead; r++)
    {
        y_setup(y);
        clear_z(y->zclear ? 0x0000 : 0xFFFC, FB_H);
        if (cond == C_CHASE || cond == C_RWRITE || cond == C_CHASE_GAP22 || cond == C_CHASE_GAP64 || cond == C_CHASE_GAP147) build_rchase();
        if (cond == C_ICACHE && load_base) build_icode(load_base);
        if (cond == C_ICACHE_GAP && load_base) build_icode_gap(load_base, 64);
        meas_t m2; timed_out = 0;
        uint32_t state[3] = { 0, 0x2545F491u, 0 }, ops = 0;
        dp_start(&cb_body);
        if (cond != C_NONE) while (!(HW_MI_INTR & MI_INTR_DP) && ops < 0x400000) ops += load_chunk(cond, state);
        dp_finish(&m2);
        if (rchase) data_cache_hit_writeback_invalidate(rchase, 65536);
        if (timed_out) { rdp_recover(); return 0; }
        uint32_t key = m2.pipebusy > 1 ? m2.pipebusy : m2.clock;
        if (key < bestkey) { bestkey = key; best = m2.clock; run_pipe = m2.pipebusy; *ops_out = ops; }
    }
    return best;
}
static void series_g(void)
{
    static const char *const gcases[] = { "base", "1cyc_base", "no_zcmp", "no_zupd", "no_imrd", "op_08_plain", "zfail", "fbzb_bar_om", "dk_om", "same_place" };
    static const int widths[] = { 4, 32 };
    static const int conds[] = { C_NONE, C_CHASE, C_ICACHE, C_RWRITE }; static const char *const cnames3[] = { "none", "chase", "icache", "rwrite" };
    tprintf("# G lines (v58): case (as series Y: base = 2-cycle textured, blended, depth compare + update; the others change one thing), span width, VI (vi_off / bar = 0x13012, 320 wide, showing the console buffer), CPU load beside the list, spans, DPC_CLOCK (smallest of %d), operations, RDP clocks lost per operation = (clock - clock of 'none') / operations, VI probe, attempts vi_start() needed (0 = the VI is NOT running: ignore the row)\n", RUNS);
    vi_console();
    vi_origin_console = HW_VI_ORIGIN;
    set_vi(0); probe_off = vi_probe(); vi_console();
    tprintf("# VI probe with the VI off: %lu; console VI_ORIGIN %06lX\n", (unsigned long)probe_off, (unsigned long)vi_origin_console);
    for (unsigned gi = 0; gi < sizeof gcases / sizeof gcases[0] && !rdp_dead; gi++)
    {
        const ycase_t *y = NULL;
        for (int yi = 0; yi < N_YCASES; yi++) if (!strcmp(ycases[yi].name, gcases[gi])) y = &ycases[yi];
        if (!y) continue;
        for (unsigned wi = 0; wi < sizeof widths / sizeof widths[0] && !rdp_dead; wi++)
        {
            int w = widths[wi];
            vi_console();
            progress("G  %s  w%d", y->name, w);
            if (y->fb_phys) { fb = (uint16_t *)(0xA0000000u | y->fb_phys); zb = (uint16_t *)(0xA0000000u | y->zb_phys); }
            else { fb = (uint16_t *)arena; zb = (uint16_t *)(arena + ZB_DEFAULT); }
            int spans = g_build(y, w);
            for (int v = 0; v < 2 && !rdp_dead; v++)
            {
                uint32_t probe = 0; int att = 1;
                if (v) att = vi_start(0x13012, &probe); else { set_vi(0); probe = vi_probe(); }
                uint32_t none = 0;
                for (int q = 0; q < 4 && !rdp_dead; q++)
                {
                    uint32_t ops = 0, c = g_run(y, conds[q], &ops);
                    if (!q) none = c;
                    tprintf("G\t%s\t%d\t%s\t%s\t%d\t%lu\t%lu\t%.2f\t%lu\t%d\n", y->name, w, v ? "bar" : "vi_off", cnames3[q], spans, (unsigned long)c, (unsigned long)ops,
                            ops ? (double)((int32_t)(c - none)) / ops : 0.0, (unsigned long)(q ? vi_probe() : probe), att);
                }
                HW_VI_ORIGIN = vi_origin_console;
                vi_console();
            }
            enable_interrupts(); save_to_sd_quiet(); disable_interrupts();
        }
    }
    fb = (uint16_t *)arena; zb = (uint16_t *)(arena + ZB_DEFAULT);
    vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
}

/* ======================================================================= */
/* L (v62): the same question on synthetic triangles (as series I: colour buffer 0x300000, depth buffer 0x400000,   */
/* commands 0x700000, loads at 0x600000): the base case with ATOMIC_PRIM, with alpha compare (every pixel passing,  */
/* and with the texture's alpha bits cleared so that every pixel fails), 1-cycle with and without ATOMIC_PRIM.      */
/* ======================================================================= */
static void series_l(void)
{
    static const struct { const char *name; const char *from; uint32_t hi_or, lo_or; int alpha0; } lcases[] = {
        { "base", "base", 0, 0, 0 }, { "base_atomic", "base", 1u << 23, 0, 0 }, { "base_acmp", "base", 0, 1, 0 }, { "base_acmp_alpha0", "base", 0, 1, 1 },
        { "1cyc_base", "1cyc_base", 0, 0, 0 }, { "1cyc_atomic", "1cyc_base", 1u << 23, 0, 0 }, { "no_zcmp", "no_zcmp", 0, 0, 0 }, { "no_zcmp_acmp_alpha0", "no_zcmp", 0, 1, 1 },
    };
    static const int widths[] = { 4, 16, 64 };
    tprintf("# L lines (v62): case (base = 2-cycle textured, blended, depth compare + update; _atomic = with ATOMIC_PRIM; _acmp = with alpha compare against the blend colour's alpha 0xFF, the texture's alpha bits set; _acmp_alpha0 = the same with the texture's alpha bits cleared; no_zcmp = without depth compare), span width (8 rows per triangle, 16384 spans), CPU load (as K), DPC_CLOCK (smallest of %d), operations, RDP clocks lost per operation, DPC_TMEM of that run. VI off, loads at 0x600000\n", RUNS);
    if (!mem_8mb) { tprintf("# L skipped: needs 8 MiB\n"); return; }
    set_vi(0);
    for (unsigned gi = 0; gi < sizeof lcases / sizeof lcases[0] && !rdp_dead; gi++)
    {
        const ycase_t *y0 = NULL;
        for (int yi = 0; yi < N_YCASES; yi++) if (!strcmp(ycases[yi].name, lcases[gi].from)) y0 = &ycases[yi];
        if (!y0) continue;
        ycase_t yc = *y0; yc.fb_phys = 0x300000; yc.zb_phys = 0x400000; yc.om_hi |= lcases[gi].hi_or; yc.om_lo |= lcases[gi].lo_or;
        const ycase_t *y = &yc;
        fb = (uint16_t *)(0xA0000000u | yc.fb_phys); zb = (uint16_t *)(0xA0000000u | yc.zb_phys);
        if (lcases[gi].alpha0) for (int i = 0; i < 32 * 32; i++) tex16[i] &= ~1u;
        for (unsigned wi = 0; wi < sizeof widths / sizeof widths[0] && !rdp_dead; wi++)
        {
            int w = widths[wi];
            vi_console();
            progress("L  %s  w%d", lcases[gi].name, w);
            set_vi(0);
            g_build(y, w);
            uint32_t ops = 0, none = g_run(y, C_NONE, &ops);
            tprintf("L\t%s\t%d\tnone\t%lu\t0\t0.00\n", lcases[gi].name, w, (unsigned long)none);
            load_base = 0x600000;
            for (int q = 0; q < 6 && !rdp_dead; q++)
            {
                uint32_t c = g_run(y, kconds[q], &ops);
                tprintf("L\t%s\t%d\t%s\t%lu\t%lu\t%.2f\n", lcases[gi].name, w, knames[q], (unsigned long)c, (unsigned long)ops, ops ? (double)((int32_t)(c - none)) / ops : 0.0);
            }
            load_base = 0; icode = NULL;
        }
        if (lcases[gi].alpha0) for (int i = 0; i < 32 * 32; i++) tex16[i] |= 1u;
        vi_console(); enable_interrupts(); save_to_sd_quiet(); disable_interrupts();
    }
    vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
}

/* ======================================================================= */
/* M (v63): what a CPU cache line transfer costs the RDP while it does one thing only. v62: with DK64's texture     */
/* loads removed a transfer costs 0.9 clocks more (the loads are 18% of the list: about 4 clocks during a load),    */
/* and the regression over 53 lists puts about 22 clocks on fill rectangles. Lists of fills only, loads only,       */
/* texture rectangles only, state commands only, and triangles of one kind (series I's cases, with sparse loads).   */
/* Colour buffer 0x300000, depth buffer 0x400000, commands 0x700000, texture in megabyte 0, loads at 0x600000.      */
/* ======================================================================= */
static void m_common(cbuf_t *c, uint32_t om_hi, uint32_t om_lo)
{
    sync_pipe(c);
    set_color_image(c, SZ_16, FB_W, 0x300000);
    set_mask_image(c, 0x400000);
    set_scissor(c);
    emit(c, CMD(0x3A) | 0xC08040FF); emit(c, CMD(0x3B) | 0x80C0FFFF); emit(c, CMD(0x37) | 0x7BDE7BDEu); emit(c, CMD(0x39) | 0x808080FF);
    set_texture_image(c, FMT_RGBA, SZ_16, 32, PhysicalAddr(tex16));
    set_tile(c, 7, FMT_RGBA, SZ_16, 8, 0, 0, 0); sync_load(c); load_tile(c, 7, 0, 0, 31, 31); sync_pipe(c);
    set_tile(c, 0, FMT_RGBA, SZ_16, 8, 0, 5, 5); set_tile_size(c, 0, 0, 0, 31, 31);
    emit(c, CMD(0x2F) | (uint64_t)om_hi << 32 | om_lo);
    emit(c, combine_cmd(CC_TEXPRIM, CC_TEXPRIM));
}
static void m_fill_320(cbuf_t *c)  { m_common(c, OM_FILL, 0); for (int i = 0; i < 20; i++) emit(c, CMD(0x36) | FX2(FB_W - 1) << 44 | FX2(FB_H - 1) << 32); }
static void m_fill_32(cbuf_t *c)   { m_common(c, OM_FILL, 0); for (int i = 0; i < 200; i++) { int x = (i % 10) * 32; emit(c, CMD(0x36) | FX2(x + 31) << 44 | FX2(FB_H - 1) << 32 | FX2(x) << 12); } }
static void m_load_block_2k(cbuf_t *c)  { m_common(c, OM_TEX_1CYC, 0); for (int i = 0; i < 1000; i++) load_block(c, 7, 1024, 0); }
static void m_load_block_512(cbuf_t *c) { m_common(c, OM_TEX_1CYC, 0); for (int i = 0; i < 3000; i++) load_block(c, 7, 256, 0); }
static void m_load_tile_32(cbuf_t *c)   { m_common(c, OM_TEX_1CYC, 0); for (int i = 0; i < 1000; i++) load_tile(c, 7, 0, 0, 31, 31); }
static void m_load_tlut_256(cbuf_t *c)  { m_common(c, OM_TEX_1CYC, 0); set_tile(c, 6, FMT_RGBA, SZ_16, 0, 256, 0, 0); for (int i = 0; i < 2000; i++) tile_cmd(c, 0x30, 6, 0, 0, 255, 0); }
static void m_texrect(cbuf_t *c, int copy)
{
    m_common(c, copy ? OM_COPY | OM_NO_DITHER : OM_TEX_1CYC, 0);
    for (int i = 0; i < 2100; i++)
    {
        int x = (i % 10) * 32, y = ((i / 10) % 7) * 32;
        emit(c, CMD(0x24) | FX2(x + 32 - (copy ? 1 : 0)) << 44 | FX2(y + 32 - (copy ? 1 : 0)) << 32 | FX2(x) << 12 | FX2(y));
        emit(c, (uint64_t)((copy ? 4 : 1) << 10) << 16 | (1 << 10));
    }
}
static void m_texrect_1cyc(cbuf_t *c) { m_texrect(c, 0); }
static void m_texrect_copy(cbuf_t *c) { m_texrect(c, 1); }
static void m_state(cbuf_t *c)     { m_common(c, OM_TEX_1CYC, 0); for (int i = 0; i < 50000; i++) emit(c, CMD(i & 1 ? 0x3A : 0x3B) | (uint32_t)(0x10203040u * (uint32_t)i | 0xFF)); }
static uint32_t m_run(int cond, uint32_t *ops_out, uint32_t *tmem_out)
{
    uint32_t best = 0xFFFFFFFF, bestkey = 0xFFFFFFFF; *ops_out = 0;
    for (int r = 0; r < RUNS && !rdp_dead; r++)
    {
        if (cond == C_CHASE || cond == C_CHASE_GAP22 || cond == C_CHASE_GAP64 || cond == C_CHASE_GAP147) build_rchase();
        if (cond == C_ICACHE) build_icode(load_base);
        if (cond == C_ICACHE_GAP) build_icode_gap(load_base, 64);
        meas_t m2; timed_out = 0;
        uint32_t state[3] = { 0, 0x2545F491u, 0 }, ops = 0;
        dp_start(&cb_body);
        if (cond != C_NONE) while (!(HW_MI_INTR & MI_INTR_DP) && ops < 0x400000) ops += load_chunk(cond, state);
        dp_finish(&m2);
        if (rchase) data_cache_hit_writeback_invalidate(rchase, 65536);
        if (timed_out) { rdp_recover(); return 0; }
        uint32_t key = m2.pipebusy > 1 ? m2.pipebusy : m2.clock;
        if (key < bestkey) { bestkey = key; best = m2.clock; run_pipe = m2.pipebusy; *ops_out = ops; *tmem_out = m2.tmem; }
    }
    return best;
}
static void series_m(void)
{
    static const struct { const char *name; void (*build)(cbuf_t *); } mcases[] = {
        { "fill_320x240", m_fill_320 }, { "fill_32x240", m_fill_32 }, { "load_block_2048B", m_load_block_2k }, { "load_block_512B", m_load_block_512 },
        { "load_tile_32x32", m_load_tile_32 }, { "load_tlut_256", m_load_tlut_256 }, { "texrect_1cyc_32x32", m_texrect_1cyc }, { "texrect_copy_32x32", m_texrect_copy }, { "state_commands", m_state },
    };
    static const char *const tcases[] = { "base", "no_imrd", "no_zcmp", "op_08_plain" };
    static const int widths[] = { 8, 32 };
    tprintf("# M lines (v63): what the list consists of (fill_* = 20 fill rectangles of 320x240 / 200 of 32x240; load_block_* = 1000 Load_Block of 2048 bytes / 3000 of 512; load_tile = 1000 Load_Tile of 32x32 RGBA16; load_tlut = 2000 Load_TLUT of 256 entries; texrect_* = 2100 texture rectangles of 32x32, 1-cycle write-only / copy mode; state_commands = 50000 Set_Prim_Color / Set_Env_Color; tri_<case>_w<width> = series I's triangles), CPU load (as K), DPC_CLOCK (smallest of %d), operations, RDP clocks lost per operation, DPC_TMEM of that run. VI off, loads at 0x600000\n", RUNS);
    if (!mem_8mb) { tprintf("# M skipped: needs 8 MiB\n"); return; }
    set_vi(0);
    int ncase = (int)(sizeof mcases / sizeof mcases[0]);
    for (int gi = 0; gi < ncase + 8 && !rdp_dead; gi++)
    {
        char name[40]; const ycase_t *y = NULL; ycase_t yc; int w = 0;
        if (gi < ncase) snprintf(name, sizeof name, "%s", mcases[gi].name);
        else
        {
            const char *cn = tcases[(gi - ncase) / 2]; w = widths[(gi - ncase) & 1];
            for (int yi = 0; yi < N_YCASES; yi++) if (!strcmp(ycases[yi].name, cn)) { yc = ycases[yi]; y = &yc; }
            if (!y) continue;
            yc.fb_phys = 0x300000; yc.zb_phys = 0x400000;
            fb = (uint16_t *)(0xA0000000u | yc.fb_phys); zb = (uint16_t *)(0xA0000000u | yc.zb_phys);
            snprintf(name, sizeof name, "tri_%s_w%d", cn, w);
        }
        vi_console();
        progress("M  %d/%d  %s", gi + 1, ncase + 8, name);
        tprintf("MS\t%s\tstarting\n", name);
        enable_interrupts(); save_to_sd_quiet(); disable_interrupts();
        set_vi(0);
        uint32_t ops = 0, tm = 0, none;
        if (y) { g_build(y, w); none = g_run(y, C_NONE, &ops); }
        else { cbuf_t *c = &cb_body; c->p = c->start; mcases[gi].build(c); sync_full(c); none = m_run(C_NONE, &ops, &tm); }
        none_pipe = run_pipe; tprintf("M\t%s\tnone\t%lu\t0\t0.00\t%lu\t%lu\t0.00\n", name, (unsigned long)none, (unsigned long)tm, (unsigned long)run_pipe);
        load_base = 0x600000;
        for (int q = 0; q < 6 && !rdp_dead; q++)
        {
            uint32_t c = y ? g_run(y, kconds[q], &ops) : m_run(kconds[q], &ops, &tm);
            tprintf("M\t%s\t%s\t%lu\t%lu\t%.2f\t%lu\t%lu\t%.2f\n", name, knames[q], (unsigned long)c, (unsigned long)ops, ops ? (double)((int32_t)(c - none)) / ops : 0.0, (unsigned long)tm, (unsigned long)run_pipe, ops ? (double)((int32_t)(run_pipe - none_pipe)) / ops : 0.0);
        }
        load_base = 0; icode = NULL;
    }
    vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
}

/* ======================================================================= */
/* N (v64): what a CPU cache line transfer costs the RDP beside spans wider than 64 pixels. v60 / v63: beside       */
/* depth-buffered spans the loss falls with the width up to 64 pixels (12.7 clocks at 2, 5.9 at 64), but beside a   */
/* 320-pixel fill it is 12 against 7 beside a 32-pixel one, and BAR's first scene, a quarter of whose time is in    */
/* depth-buffered spans wider than 64 pixels, loses 2 clocks more than the values up to 64 pixels give.             */
/* ======================================================================= */
static void n_fill(cbuf_t *c, int w, int n) { m_common(c, OM_FILL, 0); for (int i = 0; i < n; i++) { int x = (i % (FB_W / w)) * w; emit(c, CMD(0x36) | FX2(x + w - 1) << 44 | FX2(FB_H - 1) << 32 | FX2(x) << 12); } }
static void n_fill_64(cbuf_t *c)  { n_fill(c, 64, 100); }
static void n_fill_128(cbuf_t *c) { n_fill(c, 128, 50); }
static void series_n(void)
{
    static const struct { const char *name; const char *from; int w; } ncases[] = {
        { "base", "base", 64 }, { "base", "base", 128 }, { "base", "base", 256 },
        { "no_imrd", "no_imrd", 64 }, { "no_imrd", "no_imrd", 128 }, { "no_imrd", "no_imrd", 256 },
        { "no_zcmp", "no_zcmp", 64 }, { "no_zcmp", "no_zcmp", 128 }, { "no_zcmp", "no_zcmp", 256 },
        { "wo_tex", "base", 4 }, { "wo_tex", "base", 16 }, { "wo_tex", "base", 64 }, { "wo_tex", "base", 256 },
        { "1cyc_base", "1cyc_base", 128 }, { "zfail", "zfail", 128 }, { "no_zupd", "no_zupd", 128 },
        { "1cyc_no_zcmp", "no_zcmp", 8 }, { "1cyc_no_zcmp", "no_zcmp", 32 },
    };
    static const struct { const char *name; void (*build)(cbuf_t *); } fcases[] = { { "fill_64x240", n_fill_64 }, { "fill_128x240", n_fill_128 }, { "fill_320x240", m_fill_320 } };
    tprintf("# N lines (v64): case (tri_<case>_w<width>: series I's triangles, 8 rows each, 16384 spans up to 64 pixels and 4096 from 128 on; base = 2-cycle textured, blended, depth compare + update; no_imrd / no_zcmp / no_zupd = without IMAGE_READ / depth compare / depth update; zfail = every pixel fails; wo_tex = 1-cycle textured, no blend, no depth; 1cyc_no_zcmp = 1-cycle textured, blended, no depth; fill_* = fill rectangles: 100 of 64x240, 50 of 128x240, 20 of 320x240), CPU load (as v62 / v63), DPC_CLOCK (smallest of %d), operations, RDP clocks lost per operation. VI off, colour buffer 0x300000, depth buffer 0x400000, loads at 0x600000\n", RUNS);
    if (!mem_8mb) { tprintf("# N skipped: needs 8 MiB\n"); return; }
    set_vi(0);
    int nt = (int)(sizeof ncases / sizeof ncases[0]), nf = (int)(sizeof fcases / sizeof fcases[0]);
    for (int gi = 0; gi < nt + nf && !rdp_dead; gi++)
    {
        char name[40]; const ycase_t *y = NULL; ycase_t yc; int w = 0;
        if (gi < nt)
        {
            for (int yi = 0; yi < N_YCASES; yi++) if (!strcmp(ycases[yi].name, ncases[gi].from)) { yc = ycases[yi]; y = &yc; }
            if (!y) continue;
            w = ncases[gi].w;
            if (!strcmp(ncases[gi].name, "wo_tex")) { yc.om_hi = OM_TEX_1CYC; yc.om_lo = 0; yc.op = 0x0A; }
            if (!strcmp(ncases[gi].name, "1cyc_no_zcmp")) yc.om_hi = OM_TEX_1CYC;
            yc.fb_phys = 0x300000; yc.zb_phys = 0x400000;
            fb = (uint16_t *)(0xA0000000u | yc.fb_phys); zb = (uint16_t *)(0xA0000000u | yc.zb_phys);
            snprintf(name, sizeof name, "tri_%s_w%d", ncases[gi].name, w);
        }
        else snprintf(name, sizeof name, "%s", fcases[gi - nt].name);
        vi_console();
        progress("N  %d/%d  %s", gi + 1, nt + nf, name);
        tprintf("NS\t%s\tstarting\n", name);
        enable_interrupts(); save_to_sd_quiet(); disable_interrupts();
        set_vi(0);
        g_div = w >= 128 ? 4 : 1;
        uint32_t ops = 0, tm = 0, none;
        if (y) { g_build(y, w); none = g_run(y, C_NONE, &ops); }
        else { cbuf_t *c = &cb_body; c->p = c->start; fcases[gi - nt].build(c); sync_full(c); none = m_run(C_NONE, &ops, &tm); }
        none_pipe = run_pipe; tprintf("N\t%s\tnone\t%lu\t0\t0.00\t%lu\t0.00\n", name, (unsigned long)none, (unsigned long)run_pipe);
        load_base = 0x600000;
        for (int q = 0; q < 6 && !rdp_dead; q++)
        {
            uint32_t c = y ? g_run(y, kconds[q], &ops) : m_run(kconds[q], &ops, &tm);
            tprintf("N\t%s\t%s\t%lu\t%lu\t%.2f\t%lu\t%.2f\n", name, knames[q], (unsigned long)c, (unsigned long)ops, ops ? (double)((int32_t)(c - none)) / ops : 0.0, (unsigned long)run_pipe, ops ? (double)((int32_t)(run_pipe - none_pipe)) / ops : 0.0);
        }
        load_base = 0; icode = NULL; g_div = 1;
    }
    vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
}

/* ======================================================================= */
/* Q (v73): spans that blend with the colour buffer WITHOUT the depth buffer. The loss table had no measurement of   */
/* them: its row came from "no_zcmp", which still updates the depth buffer (so did "1cyc_no_zcmp"); the only true    */
/* one was op_08_plain (no texture) up to 64 pixels. In the games these spans are wide: DK64 13 to 17% of a frame    */
/* in two 1-cycle modes (a few triangles more than 64 pixels wide), BAR's second scene 6% in a 2-cycle texture       */
/* rectangle 320 pixels wide. Series I's triangles in those modes, and rows of texture rectangles 320 wide.         */
/* ======================================================================= */
static uint32_t q_om_hi, q_om_lo;
static void q_texrect_320(cbuf_t *c)
{
    m_common(c, q_om_hi, q_om_lo);
    for (int i = 0; i < 20; i++)
    {
        emit(c, CMD(0x24) | FX2(FB_W) << 44 | FX2(FB_H) << 32);
        emit(c, (uint64_t)(1 << 10) << 16 | (1 << 10));
    }
}
static void series_q(void)
{
    static const struct { const char *name; const char *from; int w; uint32_t hi, lo; int op; } qcases[] = {
        /* textured, 2-cycle and 1-cycle; colour read + write, no depth */
        { "noz_blend_tex_2cyc", "base", 4, OM_TEX_2CYC, OM_BLENDL, 0x0A }, { "noz_blend_tex_2cyc", "base", 16, OM_TEX_2CYC, OM_BLENDL, 0x0A },
        { "noz_blend_tex_2cyc", "base", 64, OM_TEX_2CYC, OM_BLENDL, 0x0A }, { "noz_blend_tex_2cyc", "base", 256, OM_TEX_2CYC, OM_BLENDL, 0x0A },
        { "noz_blend_tex_1cyc", "base", 4, OM_TEX_1CYC, OM_BLENDL, 0x0A }, { "noz_blend_tex_1cyc", "base", 16, OM_TEX_1CYC, OM_BLENDL, 0x0A },
        { "noz_blend_tex_1cyc", "base", 64, OM_TEX_1CYC, OM_BLENDL, 0x0A }, { "noz_blend_tex_1cyc", "base", 256, OM_TEX_1CYC, OM_BLENDL, 0x0A },
        /* no texture (op_08_plain was measured up to 64 pixels), and shaded */
        { "noz_blend_plain", "op_08_plain", 64, 0, 0, 0 }, { "noz_blend_plain", "op_08_plain", 128, 0, 0, 0 }, { "noz_blend_plain", "op_08_plain", 256, 0, 0, 0 },
        { "noz_blend_shade", "op_08_plain", 64, 0, 0, 0x0C }, { "noz_blend_shade", "op_08_plain", 256, 0, 0, 0x0C },
        /* the two modes of DK64's wide spans without depth (dk64_d6373: EF882C0F00552048, EF892C0F00504340), shaded + textured */
        { "dk_noz_a", "base", 64, 0x882C0Fu, 0x00552048u, 0x0E }, { "dk_noz_a", "base", 256, 0x882C0Fu, 0x00552048u, 0x0E },
        { "dk_noz_b", "base", 64, 0x892C0Fu, 0x00504340u, 0x0E }, { "dk_noz_b", "base", 256, 0x892C0Fu, 0x00504340u, 0x0E },
    };
    static const struct { const char *name; uint32_t hi, lo; } rcases[] = {
        { "texrect_320_bar_2cyc_blend", 0x100CAFu, 0x3C184349u },      /* bar_s1960: EF10CCAF3C184349 without its TLUT bits (the texture here is RGBA16; v62: TLUT makes no difference to the loss) */
        { "texrect_320_1cyc_blend", OM_TEX_1CYC, OM_BLENDL },
        { "texrect_320_1cyc_write_only", OM_TEX_1CYC, 0 },
    };
    tprintf("# Q lines (v73): case (tri_<case>_w<width>: series I's triangles; noz_blend_tex_2cyc / _1cyc = textured, blended with the colour buffer, no depth compare or update; noz_blend_plain = the same without texture (op_08_plain); "
            "noz_blend_shade = shaded, no texture; dk_noz_a / dk_noz_b = the other modes of DK64's wide spans without depth; texrect_320_* = 20 texture rectangles of 320x240: BAR's 2-cycle blended mode, 1-cycle blended, 1-cycle write-only), "
            "CPU load, DPC_CLOCK and operations of the run kept (smallest DPC_PIPEBUSY of 3), clocks lost per operation from DPC_CLOCK, DPC_PIPEBUSY, clocks lost per operation from DPC_PIPEBUSY. VI off, colour buffer 0x300000, depth buffer 0x400000, loads at 0x600000\n");
    if (!mem_8mb) { tprintf("# Q skipped: needs 8 MiB\n"); return; }
    set_vi(0);
    int nt = (int)(sizeof qcases / sizeof qcases[0]), nf = (int)(sizeof rcases / sizeof rcases[0]);
    for (int gi = 0; gi < nt + nf && !rdp_dead; gi++)
    {
        char name[48]; const ycase_t *y = NULL; ycase_t yc; int w = 0;
        if (gi < nt)
        {
            for (int yi = 0; yi < N_YCASES; yi++) if (!strcmp(ycases[yi].name, qcases[gi].from)) { yc = ycases[yi]; y = &yc; }
            if (!y) continue;
            w = qcases[gi].w;
            if (qcases[gi].hi) { yc.om_hi = qcases[gi].hi; yc.om_lo = qcases[gi].lo; }
            if (qcases[gi].op) yc.op = qcases[gi].op;
            yc.fb_phys = 0x300000; yc.zb_phys = 0x400000;
            fb = (uint16_t *)(0xA0000000u | yc.fb_phys); zb = (uint16_t *)(0xA0000000u | yc.zb_phys);
            snprintf(name, sizeof name, "tri_%s_w%d", qcases[gi].name, w);
        }
        else { snprintf(name, sizeof name, "%s", rcases[gi - nt].name); q_om_hi = rcases[gi - nt].hi; q_om_lo = rcases[gi - nt].lo; }
        vi_console();
        progress("Q  %d/%d  %s", gi + 1, nt + nf, name);
        tprintf("QS\t%s\tstarting\n", name);
        enable_interrupts(); save_to_sd_quiet(); disable_interrupts();
        set_vi(0);
        g_div = w >= 128 ? 4 : 1;
        uint32_t ops = 0, tm = 0, none;
        if (y) { g_build(y, w); none = g_run(y, C_NONE, &ops); }
        else { cbuf_t *c = &cb_body; c->p = c->start; q_texrect_320(c); sync_full(c); none = m_run(C_NONE, &ops, &tm); }
        none_pipe = run_pipe; tprintf("Q\t%s\tnone\t%lu\t0\t0.00\t%lu\t0.00\n", name, (unsigned long)none, (unsigned long)run_pipe);
        load_base = 0x600000;
        for (int q = 0; q < 6 && !rdp_dead; q++)
        {
            uint32_t c = y ? g_run(y, kconds[q], &ops) : m_run(kconds[q], &ops, &tm);
            tprintf("Q\t%s\t%s\t%lu\t%lu\t%.2f\t%lu\t%.2f\n", name, knames[q], (unsigned long)c, (unsigned long)ops, ops ? (double)((int32_t)(c - none)) / ops : 0.0, (unsigned long)run_pipe, ops ? (double)((int32_t)(run_pipe - none_pipe)) / ops : 0.0);
        }
        load_base = 0; icode = NULL; g_div = 1;
    }
    vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
}

/* ======================================================================= */
/* C (v74): is the place of a CPU transfer a matter of the megabyte or of the RDRAM chip (2 MiB)? v59 put the loads  */
/* in the megabyte of the colour buffer (3), of the depth buffer (4), of the command list (7) and in megabyte 6,     */
/* "which nothing else uses" - but 6 is on the chip of the command list, and the megabytes next to the colour and    */
/* depth buffers on their chips (2 and 5) were never tried. In Beetle Adventure Racing (4 MiB: two chips) the code   */
/* and most data are in megabyte 0, on the chip of one of the two colour buffers (megabyte 1).                       */
/* Colour buffer 0x300000 (chip 1), depth buffer 0x400000 (chip 2), commands 0x700000 (chip 3); this program is in   */
/* megabyte 0 (chip 0). The loads' 64 KiB in each megabyte from 1 to 7.                                              */
/* ======================================================================= */
static void series_c(void)
{
    static const struct { const char *name; uint32_t base; } places[] = {
        { "mb1_chip0_nothing", 0x180000 }, { "mb2_chip1_beside_colour", 0x280000 }, { "mb3_chip1_colour", 0x380000 }, { "mb4_chip2_depth", 0x480000 },
        { "mb5_chip2_beside_depth", 0x580000 }, { "mb6_chip3_beside_list", 0x600000 }, { "mb7_chip3_list", 0x790000 },
    };
    static const struct { const char *name; const char *from; int w; void (*build)(cbuf_t *); } ccases[] = {
        { "tri_base_pass_w16", "base", 16, NULL }, { "tri_base_pass_w64", "base", 64, NULL }, { "tri_no_imrd_pass_w16", "no_imrd", 16, NULL },
        { "fill_320x240", NULL, 0, m_fill_320 }, { "load_block_2048B", NULL, 0, m_load_block_2k },
    };
    static const int cconds[] = { C_CHASE, C_ICACHE };
    static const char *const cnames2[] = { "chase", "icache" };
    tprintf("# C lines (v74): list (tri_*_pass_w<width>: series I's triangles, every pixel passing the depth test; fill_320x240; load_block_2048B), where the load's 64 KiB are (megabyte, RDRAM chip of 2 MiB, what else is there), "
            "CPU load (chase = data cache fills back to back, icache = instruction cache fills back to back), DPC_CLOCK and operations of the run kept (smallest DPC_PIPEBUSY of 3), clocks lost per operation from DPC_CLOCK, DPC_PIPEBUSY, clocks lost per operation from DPC_PIPEBUSY. "
            "VI off, colour buffer 0x300000, depth buffer 0x400000, commands 0x700000\n");
    if (!mem_8mb) { tprintf("# C skipped: needs 8 MiB\n"); return; }
    set_vi(0);
    int nc = (int)(sizeof ccases / sizeof ccases[0]);
    for (int gi = 0; gi < nc && !rdp_dead; gi++)
    {
        const ycase_t *y = NULL; ycase_t yc; int w = ccases[gi].w; const char *name = ccases[gi].name;
        if (ccases[gi].from)
        {
            for (int yi = 0; yi < N_YCASES; yi++) if (!strcmp(ycases[yi].name, ccases[gi].from)) { yc = ycases[yi]; y = &yc; }
            if (!y) continue;
            yc.fb_phys = 0x300000; yc.zb_phys = 0x400000;
            fb = (uint16_t *)(0xA0000000u | yc.fb_phys); zb = (uint16_t *)(0xA0000000u | yc.zb_phys);
        }
        vi_console();
        progress("C  %d/%d  %s", gi + 1, nc, name);
        tprintf("CS\t%s\tstarting\n", name);
        enable_interrupts(); save_to_sd_quiet(); disable_interrupts();
        set_vi(0);
        g_div = 1; g_zdescend = y ? 1 : 0;
        uint32_t ops = 0, tm = 0, none;
        if (y) { g_build(y, w); none = g_run(y, C_NONE, &ops); }
        else { cbuf_t *c = &cb_body; c->p = c->start; ccases[gi].build(c); sync_full(c); none = m_run(C_NONE, &ops, &tm); }
        none_pipe = run_pipe; tprintf("C\t%s\t-\tnone\t%lu\t0\t0.00\t%lu\t0.00\n", name, (unsigned long)none, (unsigned long)run_pipe);
        for (int pi = 0; pi < 7 && !rdp_dead; pi++)
        {
            load_base = places[pi].base;
            for (int q = 0; q < 2 && !rdp_dead; q++)
            {
                uint32_t c = y ? g_run(y, cconds[q], &ops) : m_run(cconds[q], &ops, &tm);
                tprintf("C\t%s\t%s\t%s\t%lu\t%lu\t%.2f\t%lu\t%.2f\n", name, places[pi].name, cnames2[q], (unsigned long)c, (unsigned long)ops, ops ? (double)((int32_t)(c - none)) / ops : 0.0,
                        (unsigned long)run_pipe, ops ? (double)((int32_t)(run_pipe - none_pipe)) / ops : 0.0);
            }
            vi_console(); enable_interrupts(); save_to_sd_quiet(); disable_interrupts(); set_vi(0);
        }
        load_base = 0; icode = NULL; g_div = 1; g_zdescend = 0;
    }
    vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
}

/* ======================================================================= */
/* P (v65): what a CPU cache line transfer costs the RDP beside depth-buffered spans whose pixels all pass. In       */
/* series I / N every triangle has the same depth and lies on earlier ones, so the wider the spans the more of      */
/* them fail the depth test (base at 128 pixels takes 6% longer than zfail and 9% less than no_zupd): the fall of   */
/* the loss with the width was the fall of the pass rate. Here every triangle is nearer than the one before.        */
/* ======================================================================= */
static void series_p2(void)
{
    static const struct { const char *name; const char *from; int w; } pcases[] = {
        { "base", "base", 4 }, { "base", "base", 8 }, { "base", "base", 16 }, { "base", "base", 32 }, { "base", "base", 64 }, { "base", "base", 256 },
        { "no_imrd", "no_imrd", 4 }, { "no_imrd", "no_imrd", 16 }, { "no_imrd", "no_imrd", 64 }, { "no_imrd", "no_imrd", 256 },
        { "1cyc_base", "1cyc_base", 8 }, { "1cyc_base", "1cyc_base", 64 },
        { "bar_om", "fbzb_bar_om", 8 }, { "bar_om", "fbzb_bar_om", 64 }, { "bar_om", "fbzb_bar_om", 256 },
        { "dk_om", "dk_om", 8 }, { "dk_om", "dk_om", 64 },
    };
    tprintf("# P lines (v65): case (tri_<case>_pass_w<width>: series I's triangles with every triangle nearer than the one before, so that every pixel passes the depth test; base = 2-cycle textured, blended, depth compare + update; no_imrd = without IMAGE_READ; bar_om / dk_om = the other modes of BAR's / DK64's depth-buffered antialiased surfaces), CPU load, DPC_CLOCK (smallest of %d), operations, RDP clocks lost per operation. VI off, colour buffer 0x300000, depth buffer 0x400000, loads at 0x600000\n", RUNS);
    if (!mem_8mb) { tprintf("# P skipped: needs 8 MiB\n"); return; }
    set_vi(0);
    int nt = (int)(sizeof pcases / sizeof pcases[0]);
    for (int gi = 0; gi < nt && !rdp_dead; gi++)
    {
        char name[40]; const ycase_t *y = NULL; ycase_t yc; int w = pcases[gi].w;
        for (int yi = 0; yi < N_YCASES; yi++) if (!strcmp(ycases[yi].name, pcases[gi].from)) { yc = ycases[yi]; y = &yc; }
        if (!y) continue;
        yc.fb_phys = 0x300000; yc.zb_phys = 0x400000;
        fb = (uint16_t *)(0xA0000000u | yc.fb_phys); zb = (uint16_t *)(0xA0000000u | yc.zb_phys);
        snprintf(name, sizeof name, "tri_%s_pass_w%d", pcases[gi].name, w);
        vi_console();
        progress("P  %d/%d  %s", gi + 1, nt, name);
        tprintf("PS\t%s\tstarting\n", name);
        enable_interrupts(); save_to_sd_quiet(); disable_interrupts();
        set_vi(0);
        g_div = w >= 128 ? 4 : 1; g_zdescend = 1;
        uint32_t ops = 0, none;
        g_build(y, w); none = g_run(y, C_NONE, &ops);
        none_pipe = run_pipe; tprintf("P\t%s\tnone\t%lu\t0\t0.00\t%lu\t0.00\n", name, (unsigned long)none, (unsigned long)run_pipe);
        load_base = 0x600000;
        for (int q = 0; q < 6 && !rdp_dead; q++)
        {
            uint32_t c = g_run(y, kconds[q], &ops);
            tprintf("P\t%s\t%s\t%lu\t%lu\t%.2f\t%lu\t%.2f\n", name, knames[q], (unsigned long)c, (unsigned long)ops, ops ? (double)((int32_t)(c - none)) / ops : 0.0, (unsigned long)run_pipe, ops ? (double)((int32_t)(run_pipe - none_pipe)) / ops : 0.0);
        }
        load_base = 0; icode = NULL; g_div = 1; g_zdescend = 0;
    }
    vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
}

/* ======================================================================= */
/* I (v60): what a CPU cache line transfer costs the RDP, by what the RDP is drawing, with the place taken out:     */
/* colour buffer at 0x300000, depth buffer at 0x400000, commands at 0x700000, the loads in megabyte 6, which        */
/* nothing else uses. v59: beside DK64's list every load costs about 0.8 times what it costs beside the others.     */
/* ======================================================================= */
static void series_i(void)
{
    static const char *const icases[] = { "base", "1cyc_base", "no_imrd", "no_zcmp", "no_zupd", "op_08_plain", "zfail" };
    static const int widths[] = { 2, 4, 8, 16, 32, 64 };
    static const int conds[] = { C_NONE, C_CHASE, C_ICACHE, C_RWRITE }; static const char *const cnames3[] = { "none", "chase", "icache", "rwrite" };
    static const uint32_t places[] = { 0x600000, 0x7D0000, 0x380000, 0x480000 }; static const char *const pnames[] = { "unused_mib", "list_mib", "color_mib", "depth_mib" };
    tprintf("# I lines (v60): case (as series Y / G: base = 2-cycle textured, blended, depth compare + update; the others change one thing), span width (8 rows per triangle, 16384 spans), megabyte of the loads' 64 KiB, its address, CPU load beside the list, DPC_CLOCK (smallest of %d), operations, RDP clocks lost per operation = (clock - clock of 'none') / operations. VI off. Colour buffer 0x300000, depth buffer 0x400000, commands 0x700000\n", RUNS);
    if (!mem_8mb) { tprintf("# I skipped: needs 8 MiB\n"); return; }
    set_vi(0);
    for (unsigned gi = 0; gi < sizeof icases / sizeof icases[0] && !rdp_dead; gi++)
    {
        const ycase_t *y0 = NULL;
        for (int yi = 0; yi < N_YCASES; yi++) if (!strcmp(ycases[yi].name, icases[gi])) y0 = &ycases[yi];
        if (!y0) continue;
        ycase_t yc = *y0; yc.fb_phys = 0x300000; yc.zb_phys = 0x400000;
        const ycase_t *y = &yc;
        fb = (uint16_t *)(0xA0000000u | yc.fb_phys); zb = (uint16_t *)(0xA0000000u | yc.zb_phys);
        for (unsigned wi = 0; wi < sizeof widths / sizeof widths[0] && !rdp_dead; wi++)
        {
            int w = widths[wi];
            vi_console();
            progress("I  %s  w%d", y->name, w);
            set_vi(0);
            g_build(y, w);
            uint32_t ops = 0, none = g_run(y, C_NONE, &ops);
            tprintf("I\t%s\t%d\t-\t000000\tnone\t%lu\t0\t0.00\n", y->name, w, (unsigned long)none);
            for (int pl = 0; pl < (gi == 0 ? 4 : 1) && !rdp_dead; pl++)     /* the other places only for the base case */
            {
                load_base = places[pl];
                for (int q = 1; q < 4 && !rdp_dead; q++)
                {
                    uint32_t c = g_run(y, conds[q], &ops);
                    tprintf("I\t%s\t%d\t%s\t%06lX\t%s\t%lu\t%lu\t%.2f\n", y->name, w, pnames[pl], (unsigned long)places[pl], cnames3[q], (unsigned long)c, (unsigned long)ops,
                            ops ? (double)((int32_t)(c - none)) / ops : 0.0);
                }
                load_base = 0; icode = NULL;
            }
        }
        vi_console(); enable_interrupts(); save_to_sd_quiet(); disable_interrupts();
    }
    vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
}

static void series_y(uint32_t vi_ctrl_on)
{
    (void)vi_ctrl_on;
    static const int widths[] = { 4, 12, 32 };
    tprintf("# Y lines: case, w, H, triangles, spans, clock (smallest of %d), ticks, clocks/span, clocks/triangle, VI probe. VI off, depth cleared far (all pass), 2cyc_tex_blend_z unless the case says otherwise\n", RUNS);
    tprintf("# v24 cases: zfail = depth cleared nearest; no_zcmp / no_zupd / no_imrd = that mode bit off; fbzb_* = colour / depth buffers at those RDRAM addresses (adjacent = depth right after colour; bar = 0x200000 / 0x3DA800 as the game; bar_reloc / dk_reloc = as replayed in X); random_rows / random_cols = only the row / only the column random; 1cyc_atomic / 2cyc_atomic / dk_om_noatomic = ATOMIC_PRIM\n");
    tprintf("# Y cases: base = v22's W triangle (vertical edges at integer x, random position, 1/32 texel per pixel, constant shade/z); frac = edges at x+0.5; shear_half/two = all edges slanted 0.5/2 px per row (spans stay w wide); apex = real triangle, apex on top, base 2w (spans average w)\n");
    tprintf("#   aa = AA_EN; persp = TEX_PERSP; lod = TEX_LOD (tile 1 = tile 0); dither = rgb/alpha dither on; point = point sampling; cvg = ALPHA_CVG_SEL + CVG_DST full; bar_om = BAR's other modes 0x182c0f/0x0c182078; dk_om = DK64's 0x882c0f/0x00552078 (1-cycle)\n");
    tprintf("#   slopes = shade/texture (1 texel per pixel)/depth slopes nonzero; strip = triangles side by side along rows; same_place = every triangle at the same spot; state_every1/8 = Set_Other_Modes + Set_Combine before every / every 8th triangle; syncpipe_every1 = Sync_Pipe before every triangle; tile_every1 = Set_Tile + Set_Tile_Size + Sync_Tile before every triangle; load_every8 = Sync_Load + Load_Block (64 B) + Sync_Tile before every 8th\n");
    tprintf("#   ci4_tlut / rgba32_tex / i8_tex = texture format; op_0b/0d/09/08 = triangle command type (texture+z 14 words / shade+z 14 / z 6 / plain 4; the combiner reads the missing attribute from the previous one)\n");
    for (int yi = 0; yi < N_YCASES && !rdp_dead; yi++)
    {
        const ycase_t *y = &ycases[yi];
        for (int wi = 0; wi < (int)(sizeof widths / sizeof widths[0]) && !rdp_dead; wi++)
        {
            int w = widths[wi], H = Y_H;
            vi_console();
            progress("Y  %s  w%d", y->name, w);
            if (y->fb_phys) { fb = (uint16_t *)(0xA0000000u | y->fb_phys); zb = (uint16_t *)(0xA0000000u | y->zb_phys); }
            else { fb = (uint16_t *)arena; zb = (uint16_t *)(arena + ZB_DEFAULT); }
            set_vi(0);
            cbuf_t *c = &cb_body; c->p = c->start;
            int ntri = Y_SPANS / H, spans = ntri * H;
            uint32_t rnd = 0x1234567u;
            int sx = 0, sy = 0;
            for (int t = 0; t < ntri; t++)
            {
                int x0, y0, wmax = y->shape == SH_APEX ? 2 * w : w + (y->shape == SH_SHEAR_TWO ? 2 * H : y->shape == SH_SHEAR_HALF ? H / 2 + 1 : 1);
                rnd = rnd * 1664525u + 1013904223u;
                if (y->place == PL_STRIP)
                {
                    x0 = sx; y0 = sy; sx += w; if (sx + wmax >= FB_W) { sx = 0; sy += H; if (sy + H >= FB_H) sy = 0; }
                }
                else if (y->place == PL_SAME) { x0 = 100; y0 = 100; }
                else if (y->place == PL_RANDOM_Y) { x0 = 100; y0 = (int)((rnd >> 20) % (uint32_t)(FB_H - H)); }
                else if (y->place == PL_RANDOM_X) { x0 = (int)((rnd >> 8) % (uint32_t)(FB_W - wmax)); y0 = 100; }
                else { x0 = (int)((rnd >> 8) % (uint32_t)(FB_W - wmax)); y0 = (int)((rnd >> 20) % (uint32_t)(FB_H - H)); }
                switch (y->inter)
                {
                case IL_STATE1: emit(c, CMD(0x2F) | (uint64_t)y->om_hi << 32 | y->om_lo); emit(c, combine_cmd(CC_TEXPRIM, CC_COMBENV)); break;
                case IL_STATE8: if ((t & 7) == 0) { emit(c, CMD(0x2F) | (uint64_t)y->om_hi << 32 | y->om_lo); emit(c, combine_cmd(CC_TEXPRIM, CC_COMBENV)); } break;
                case IL_SYNCPIPE1: sync_pipe(c); break;
                case IL_TILE1: set_tile(c, 0, FMT_RGBA, SZ_16, 8, 0, 5, 5); set_tile_size(c, 0, 0, 0, 31, 31); emit(c, CMD(0x28)); break;
                case IL_LOAD8: if ((t & 7) == 0) { sync_load(c); set_tile(c, 7, FMT_RGBA, SZ_16, 8, 0, 0, 0); load_block(c, 7, 32, 0); emit(c, CMD(0x28)); } break;
                default: break;
                }
                emit_tri_y(c, y, x0, y0, w, H, rnd);
            }
            sync_full(c);
            uint32_t best = 0xFFFFFFFF, bticks = 0;
            for (int r = 0; r < RUNS && !rdp_dead; r++)
            {
                y_setup(y);
                clear_z(y->zclear ? 0x0000 : 0xFFFC, FB_H);
                meas_t m2; timed_out = 0;
                dp_run(c, &m2);
                if (timed_out) { best = 0; break; }
                if (m2.clock < best) { best = m2.clock; bticks = last_ticks; }
            }
            uint32_t probe = vi_probe();
            tprintf("Y\t%s\t%d\t%d\t%d\t%d\t%lu\t%lu\t%.2f\t%.1f\t%lu\n", y->name, w, H, ntri, spans,
                    (unsigned long)best, (unsigned long)bticks, (double)best / spans, (double)best / ntri, (unsigned long)probe);
            if (rdp_dead) { enable_interrupts(); save_to_sd_quiet(); disable_interrupts(); return; }
        }
        vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
    }
    vi_console();
}

/* ======================================================================= */

static char save_path[64];
static int  sd_ok = -1;

static int save_to_sd(void)
{
    if (sd_ok < 0)
    {
        struct stat st;
        sd_ok = 0;
        if (!debug_init_sdfs("sd:/", -1)) { show("NO SD CARD - NOT SAVED\n"); return 0; }
        if (mkdir("sd:/rdp_timing", 0777) != 0 && errno != EEXIST) { show("CANNOT CREATE sd:/rdp_timing\n"); return 0; }
        for (int n = 1; n < 1000; n++)
        {
            snprintf(save_path, sizeof save_path, "sd:/rdp_timing/rdp_timing_v" VERSION "_%03d.txt", n);
            if (stat(save_path, &st) != 0) break;
        }
        sd_ok = 1;
    }
    if (!sd_ok) return 0;
    disable_interrupts();
    FILE *f = fopen(save_path, "w");
    int ok = f && fwrite(out.buf, 1, out.len, f) == out.len;
    if (f && fclose(f) != 0) ok = 0;
    enable_interrupts();
    show(ok ? "SAVED %s (%u bytes)\n" : "SD WRITE FAILED %s\n", save_path, (unsigned)out.len);
    return ok;
}

static int save_to_sd_quiet(void)
{
    if (sd_ok < 0) { if (!debug_init_sdfs("sd:/", -1)) { sd_ok = 0; return 0; } mkdir("sd:/rdp_timing", 0777); struct stat st; for (int n = 1; n < 1000; n++) { snprintf(save_path, sizeof save_path, "sd:/rdp_timing/rdp_timing_v" VERSION "_%03d.txt", n); if (stat(save_path, &st) != 0) break; } sd_ok = 1; }
    if (!sd_ok) return 0;
    FILE *f = fopen(save_path, "w");
    int ok = f && fwrite(out.buf, 1, out.len, f) == out.len;
    if (f && fclose(f) != 0) ok = 0;
    return ok;
}

/* ======================================================================= */
/* U (v75): what a primitive costs behind its predecessor, in the lists of three titles. task_timing v47 to v49 timed the  */
/* RDP on pieces of Beetle Adventure Racing's lists: a triangle whose corners are not on whole rows has a first and a last */
/* row that the model's centre-line count does not see (about 50 clocks each for depth-tested spans), and the model's       */
/* other constants make up for that on average. Counting those rows fits BAR's small triangles and overshoots every        */
/* replayed list by 1 to 8 %: the constants of each kind of span have to be measured again, primitive by primitive.        */
/* unit = a primitive (triangle, rectangle, texture load) with the state commands in front of it. Every list is run three  */
/* ways, each piece an ordinary list ending in a Sync_Full put in place of the list's next word for the time of the piece: */
/*   single  every unit alone        pairs_a  (0,1) (2,3) ...        pairs_b  (0) (1,2) (3,4) ...                          */
/* unit j behind its predecessor = pair(j-1, j) - single(j-1). VI_CTRL = 0. A piece has ended when the DP interrupt is set */
/* and DPC_CURRENT is at its end; 200 us pass before the list's word is put back (task_timing v46 / v47).                  */
/* ======================================================================= */
#define U_MAX 8000
static uint32_t u_cut[U_MAX + 1], u_t[U_MAX + 1];
static int u_words(uint32_t code) { static const uint8_t t[8] = { 4, 6, 12, 14, 12, 14, 20, 22 }; return code >= 0x08 && code <= 0x0F ? t[code - 8] : code == 0x24 || code == 0x25 ? 2 : 1; }
static int u_prim(uint32_t code) { return (code >= 0x08 && code <= 0x0F) || code == 0x24 || code == 0x25 || code == 0x36 || code == 0x30 || code == 0x33 || code == 0x34; }
static uint32_t u_piece(uint32_t start, uint32_t sync_at, uint32_t *flags)
{
    volatile uint32_t *p = (volatile uint32_t *)(0xA0000000u | sync_at);
    uint32_t w0 = p[0], w1 = p[1], end = sync_at + 8, t1;
    p[0] = 0x29000000u; p[1] = 0;
    HW_DPC_START = start;
    if (HW_MI_INTR & MI_INTR_DP) { *flags |= 2; HW_MI_MODE = MI_CLEAR_DP_INT; }
    uint32_t t0 = get_ticks();
    HW_DPC_END = end;
    for (;;)
    {
        if (HW_MI_INTR & MI_INTR_DP)
        {
            t1 = get_ticks();
            if ((HW_DPC_CURRENT & 0xFFFFFF) == end) break;
            HW_MI_MODE = MI_CLEAR_DP_INT; *flags += 0x100;       /* an interrupt before the RDP has read the piece to its end: not the piece's */
        }
        if ((uint32_t)(get_ticks() - t0) > 4u * 46875000u) { timed_out = 1; t1 = get_ticks(); break; }
    }
    HW_MI_MODE = MI_CLEAR_DP_INT;
    if (HW_MI_INTR & MI_INTR_DP) *flags |= 1;
    uint32_t tw = get_ticks(); while ((uint32_t)(get_ticks() - tw) < 9400) {}                  /* 200 us */
    if (HW_MI_INTR & MI_INTR_DP) { *flags += 0x10000; HW_MI_MODE = MI_CLEAR_DP_INT; }
    p[0] = w0; p[1] = w1;
    return t1 - t0;
}
static void series_u(void)
{
    static const char *const ulists[] = { "bar_i2274.bin", "bar_2316.bin", "dk64_d6373.bin", "mgc_p1_0152.bin", "mgc_p2_1802.bin", "mgc_p3_2555.bin", "mgc_p4_3794.bin", "mgc_p5_5360.bin", "mgc_p6_5810.bin" };
    static const char *const vnames[] = { "single", "pairs_a", "pairs_b" };
    tprintf("# U lines: list, way of cutting, pieces, units, flags (hex: 1 the DP interrupt still set right after clearing it, 2 set after a DPC_START write, 0x100 x an interrupt with DPC_CURRENT not at the piece's end, 0x10000 x an interrupt in the 200 us after a piece), "
            "ticks of a Sync_Full alone, then the ticks of every piece (DPC_END write to the DP interrupt; x 4/3 = RDP clocks). units = a primitive (triangle 08-0F, rectangle 24 / 25 / 36, load 30 / 33 / 34) with the state commands in front of it, the list's prefix in the first; "
            "single = every unit a piece, pairs_a = units (0,1) (2,3) ..., pairs_b = (0) (1,2) (3,4) ...\n");
    tprintf("# UW lines: list, the whole list: DPC_CLOCK, DPC_PIPEBUSY, ticks (smallest clock of 2 runs), VI probe\n");
    if (!mem_8mb) { tprintf("# U skipped: needs 8 MiB\n"); return; }
    if (dfs_init(DFS_DEFAULT_LOCATION) != DFS_ESUCCESS) { tprintf("# U skipped: no filesystem\n"); return; }
    set_vi(0); probe_off = vi_probe(); vi_console();
    tprintf("# VI probe with the VI off: %lu\n", (unsigned long)probe_off);
    for (unsigned li = 0; li < sizeof ulists / sizeof ulists[0] && !rdp_dead; li++)
    {
        uint32_t first, last, off, model; char info[160];
        vi_console();
        progress("U  %u/%u  %s", li + 1, (unsigned)(sizeof ulists / sizeof ulists[0]), ulists[li]);
        tprintf("US\t%s\tstarting\n", ulists[li]);
        enable_interrupts(); save_to_sd_quiet();
        tail_pad = 0;
        int ok = load_list(ulists[li], &variants[0], &first, &last, &off, &model, info, sizeof info);
        disable_interrupts();
        tprintf("XI\t%s\t%s\n", ulists[li], info);
        if (!ok) continue;
        /* the units: a new one starts with the command after a primitive */
        volatile uint32_t *w = (volatile uint32_t *)(0xA0000000u | first);
        uint32_t nw = (last - first) / 8, i = 0; int n = 0, fresh = 1;
        while (i + 1 < nw)
        {
            uint32_t code = w[2 * i] >> 24 & 0x3F;
            if (fresh) { if (n >= U_MAX) break; u_cut[n++] = i * 8; fresh = 0; }
            if (u_prim(code)) fresh = 1;
            i += u_words(code);
        }
        if (i + 1 != nw || (w[2 * (nw - 1)] >> 24 & 0x3F) != 0x29 || n < 2)
        {
            tprintf("# U %s: the list does not parse to its Sync_Full (%lu words, stopped at %lu, %d units): skipped\n", ulists[li], (unsigned long)nw, (unsigned long)i, n);
            continue;
        }
        u_cut[n] = (nw - 1) * 8;
        set_vi(0);
        {
            meas_t best = { 0xFFFFFFFF, 0, 0, 0 }; uint32_t bt = 0;
            for (int r = 0; r < 2 && !rdp_dead; r++)
            {
                restore_z(); meas_t m; timed_out = 0;
                dp_start_at(first, last); dp_finish(&m);
                if (timed_out) { rdp_recover(); break; }
                if (m.clock < best.clock) { best = m; bt = last_ticks; }
            }
            tprintf("UW\t%s\t%lu\t%lu\t%lu\t%lu\n", ulists[li], (unsigned long)best.clock, (unsigned long)best.pipebusy, (unsigned long)bt, (unsigned long)vi_probe());
        }
        for (int v = 0; v < 3 && !rdp_dead; v++)
        {
            uint32_t flags = 0; int np = 0;
            restore_z();
            HW_DPC_STATUS = DPC_CLR_XBUS | DPC_CLR_COUNTERS;
            HW_MI_MODE = MI_CLEAR_DP_INT;
            timed_out = 0;
            /* a Sync_Full alone, at the list's start */
            uint32_t base = u_piece(first, first, &flags);
            for (int j = 0; j < n && !timed_out; )
            {
                int k = v == 0 ? 1 : v == 1 ? 2 : j == 0 ? 1 : 2;       /* units in this piece */
                if (j + k > n) k = n - j;
                u_t[np++] = u_piece(first + u_cut[j], first + u_cut[j + k], &flags);
                j += k;
            }
            if (timed_out)
            {
                tprintf("# U %s %s: no DP interrupt within 4 s in piece %d: DPC_STATUS %03lX CURRENT %06lX END %06lX\n", ulists[li], vnames[v], np - 1,
                        (unsigned long)(HW_DPC_STATUS & 0x7FF), (unsigned long)(HW_DPC_CURRENT & 0xFFFFFF), (unsigned long)(HW_DPC_END & 0xFFFFFF));
                rdp_recover();
            }
            tprintf("U\t%s\t%s\t%d\t%d\t%lX\t%lu", ulists[li], vnames[v], np, n, (unsigned long)flags, (unsigned long)base);
            for (int q = 0; q < np; q++) tprintf("\t%lu", (unsigned long)u_t[q]);
            tprintf("\n");
        }
        vi_console(); enable_interrupts(); save_to_sd_quiet(); disable_interrupts();
    }
    vi_console(); enable_interrupts(); save_to_sd(); disable_interrupts();
}

static void checkpoint(const char *done, const char *next)
{
    enable_interrupts();
    show("SERIES %s DONE (%u bytes), NEXT: %s\n", done, (unsigned)out.len, next);
    save_to_sd();
    wait_ms(500);
    disable_interrupts();
}

int main(void)
{
    debug_init_usblog();
    debug_init_isviewer();
    register_exception_handler(on_exception);
    display_init(RESOLUTION_320x240, DEPTH_16_BPP, 2, GAMMA_NONE, FILTERS_RESAMPLE);
    console_init();
    rsp_init(); rsp_load(&rsp_xbus);   /* v41: the XBUS feeder stays loaded (only its DMEM parameters change per run) */
    console_set_render_mode(RENDER_MANUAL);
    mem_8mb = get_memory_size() >= 0x800000;

    /* small allocations only before R: the replayed lists need everything from the heap top up */
    tex16  = malloc_uncached_aligned(64, 32 * 32 * 2);
    cb_setup.start = malloc_uncached_aligned(64, 4096);
    out.cap = 256 * 1024;      /* v75: up to 0x7F0000 (the SP DMA buffer at 0x7D0000 is not used by series U) */
    if (mem_8mb)
    {
        dma_buf = (uint8_t *)(0xA0000000u | DMA_PHYS);
        zcopy   = (uint8_t *)(0x80000000u | ZCOPY_PHYS);
        out.buf = (char *)(0x80000000u | OUT_PHYS);
    }
    else
    {
        dma_buf = malloc_uncached_aligned(64, 64 * 1024);
        zcopy   = malloc(0x30000);
        out.buf = malloc(out.cap);
    }
    if (!tex16 || !cb_setup.start || !dma_buf || !zcopy || !out.buf)
    {
        show("OUT OF MEMORY\n");
        for (;;) {}
    }
    for (int i = 0; i < 32 * 32; i++) tex16[i] = (uint16_t)(i * 0x9E37 | 1);
    uint32_t heap_top = PhysicalAddr(sbrk(0));
    reloc_low = ((heap_top + 0xFFFF) & ~0xFFFFu) + 0x10000;
    uint32_t fb_phys = 0;
    { surface_t *d = display_get(); fb_phys = PhysicalAddr(d->buffer); display_show(d); }

    HW_DPC_STATUS = DPC_CLR_XBUS | DPC_CLR_FREEZE | DPC_CLR_FLUSH;
    HW_MI_MODE = MI_CLEAR_DP_INT;

    static const char *const tv[] = { "PAL", "NTSC", "MPAL" };
    show("RDP TIMING v" VERSION "  %s  %d MiB\n", tv[get_tv_type() % 3], get_memory_size() >> 20);
    tprintf("# rdp_timing v" VERSION " - what a primitive costs behind its predecessor: nine replayed lists (BAR, DK64, MGC) cut into units, every unit timed alone and in pairs, VI_CTRL = 0\n");
    tprintf("# mi_version\t0x%08" PRIX32 "\n# tv_type\t%s\n# memory_size\t%d\n# runs_per_case\t%d\n",
            HW_MI_VERSION, tv[get_tv_type() % 3], get_memory_size(), RUNS);
    tprintf("# texture at 0x%06lX; dma buffer at 0x%06lX; heap top 0x%06lX; display buffer at 0x%06lX; replayed lists at 0x%06lX, their data moved up to at least 0x%06lX\n",
            (unsigned long)PhysicalAddr(tex16), (unsigned long)PhysicalAddr(dma_buf),
            (unsigned long)heap_top, (unsigned long)fb_phys, (unsigned long)LIST_BUF_PHYS, (unsigned long)reloc_low);
    tprintf("# values: smallest DPC_CLOCK of %d runs, including the list start and Sync_Full; ticks are COP0 count (46.875 MHz, x2 = CPU cycles, x4/3 = RDP clocks)\n", RUNS);

    wait_ms(100);
    disable_interrupts();
    uint32_t vi_ctrl = HW_VI_CTRL;
    vi_ctrl_console = vi_ctrl; vi_width_console = HW_VI_WIDTH; vi_vsync_console = HW_VI_V_SYNC; vi_xscale_console = HW_VI_X_SCALE;
    tprintf("# console VI: ctrl 0x%lX width %lu v_sync 0x%lX x_scale 0x%lX\n", (unsigned long)vi_ctrl, (unsigned long)vi_width_console, (unsigned long)vi_vsync_console, (unsigned long)vi_xscale_console);

    {
        cb_setup.p = cb_setup.start;
        sync_full(&cb_setup);
        uint32_t best = 0xFFFFFFFF;
        for (int r = 0; r < RUNS; r++) { meas_t m; dp_run(&cb_setup, &m); if (m.clock < best) best = m.clock; }
        tprintf("B0\t%lu\n", (unsigned long)best);
    }
    (void)vi_ctrl;
    checkpoint("init", "U (what a primitive costs behind its predecessor, lists of three titles)");
    cb_body.start = (uint64_t *)(0xA0000000u | LIST_BUF_PHYS);     /* the synthetic triangles go where the replayed lists are read from */
    fb_width = FB_W;
    series_u(); checkpoint("U", "end");
    if (0) series_q();
    if (0) { series_m(); series_n(); series_p2(); }
    if (0) series_t();
    if (0) series_k();
    if (0) series_l();
    if (0) series_j();
    if (0) series_i();
    if (0) series_h();
    if (0) series_g();
    if (0) series_f();
    if (0) series_e();
    if (0) {
        series_d();
        series_a();
        series_p();
        series_r(); series_s(); series_x(vi_ctrl);
        arena_size = 0x4B000 + 0x25800 + 0x800;
        arena = malloc_uncached_aligned(2048, arena_size);
        cb_body.start = (uint64_t *)(0xA0000000u | LIST_BUF_PHYS);   /* the replayed lists' buffer (X is over): keeps the heap below 0x200000 for the fbzb_* cases */
        if (!arena || !cb_body.start) { enable_interrupts(); show("OUT OF MEMORY\n"); for (;;) {} }
        memset(arena, 0, arena_size);
        fb = (uint16_t *)arena;
        zb = (uint16_t *)(arena + ZB_DEFAULT);
        fb_width = FB_W;
        series_y(vi_ctrl); checkpoint("Y", "end");
    }
    if (timeouts) tprintf("# %d lists timed out (clock 0)\n", timeouts);

    vi_console();
    enable_interrupts();
    if (rdp_dead)
    {
        tprintf("# ABORTED: the RDP stopped responding (%d timeouts)\n", timeouts);
        save_to_sd_quiet();
        fputs("---- RESULTS ----\n", stdout); fwrite(out.buf, 1, out.len, stdout); fputs("---- END ----\n", stdout);
        for (;;) {}      /* the screen keeps the last progress line; the SD file has everything up to the hang */
    }
    if (out.cap - out.len < 1024) tprintf("# OUTPUT TRUNCATED\n");
    show("MEASURED, %u BYTES OF RESULTS\n", (unsigned)out.len);
    sd_ok = sd_ok > 0 ? 1 : -1;
    if (!save_to_sd())
    {
        /* no SD card (an emulator, say): the results go to the debug output instead */
        fputs("---- RESULTS ----\n", stdout);
        fwrite(out.buf, 1, out.len, stdout);
        fputs("---- END ----\n", stdout);
    }
    show("DONE\n");
    for (;;) {}
}
