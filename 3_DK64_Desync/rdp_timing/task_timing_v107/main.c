/*
 * task_timing v20 - replay of a game's real RSP graphics task (F3DEX2 microcode, display list, RDRAM image) on the console
 *
 * ares dumps RDRAM (4 MiB), DMEM, IMEM and the VI/DPC registers at the moment the game starts a graphics task
 * (the write to SP_STATUS that clears HALT; IMEM holds the boot microcode, DMEM 0xFC0 the OSTask). This ROM restores all
 * of that and starts the RSP exactly as the game did, then measures with the COP0 count
 *   t_sp   when the RSP halts (end of the task: F3DEX2 breaks after its last command),
 *   t_dp   when the RDP raises the DP interrupt of the task's Sync_Full,
 * and DPC_CLOCK, under the game's VI mode or the VI off, with the CPU idle (polling) or chasing pointers through RDRAM
 * (what the game's CPU does meanwhile: cache misses).
 *
 * In ares the RDP consumes commands the moment the RSP writes DPC_END, so the RSP never waits for a full FIFO and the
 * task ends long before the RDP (BAR frame 2316: RSP 0.5 VI, RDP 1.95 VI). On a console the RSP can only run ahead by the
 * FIFO (OSTask output_buff_size) and should end shortly before the RDP does. The difference decides how the game's CPU,
 * which waits for the SP interrupt, is paced.
 *
 * The ROM is linked at 0x80600000 (n64_high.ld) so that the game's 4 MiB image can be restored underneath; needs 8 MiB.
 * Results: sd:/rdp_timing/task_timing_v20_NNN.txt
 */
#include <libdragon.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <malloc.h>
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>

#define VERSION "107"     /* one place: the title, the header line and the name of the result file all use it */
#define RUNS 2
#define REG(a) (*(volatile uint32_t *)(a))
#define HW_SP_DMEM      ((volatile uint32_t *)0xA4000000)
#define HW_SP_IMEM      ((volatile uint32_t *)0xA4001000)
#define HW_SP_STATUS    REG(0xA4040010)
#define HW_SP_PC        REG(0xA4080000)
#define HW_DPC_START    REG(0xA4100000)
#define HW_DPC_END      REG(0xA4100004)
#define HW_DPC_CURRENT  REG(0xA4100008)
#define TR_PERIOD       15625u             /* v21: a sample of the two pointers every 1/50 VI */
#define TR_MAX          200
#define HW_DPC_STATUS   REG(0xA410000C)
#define HW_DPC_CLOCK    REG(0xA4100010)
#define HW_DPC_BUFBUSY  REG(0xA4100014)
#define HW_DPC_PIPEBUSY REG(0xA4100018)
#define HW_DPC_TMEM     REG(0xA410001C)
#define HW_AI_DRAM_ADDR REG(0xA4500000)
#define HW_AI_LEN       REG(0xA4500004)
#define HW_AI_CONTROL   REG(0xA4500008)
#define HW_AI_STATUS    REG(0xA450000C)
#define HW_AI_DACRATE   REG(0xA4500010)
#define HW_AI_BITRATE   REG(0xA4500014)
#define HW_MI_MODE      REG(0xA4300000)
#define HW_MI_INTR      REG(0xA4300008)
#define HW_VI_BASE      0xA4400000
#define HW_VI_CTRL      REG(0xA4400000)
#define SPSTAT_HALT     0x001
#define SPSTAT_BROKE    0x002
#define MI_INTR_SP      0x01
#define MI_INTR_DP      0x20
#define MI_CLEAR_DP_INT 0x800
#define IMAGE_SIZE      0x440000   /* v102: the MGC 2011 demo keeps data up to 0x440000 */
#define TIMEOUT_TICKS   (4u * 46875000u)   /* 4 s */

#define TAB_RESERVE (32768 + 16)   /* v77: the end of the buffer holds the replay table */
#define DMAS_RESERVE 131072        /* v78: and below it the tasks' transfer tables (the heap is full while the display is open) */
/* v102: the demo has three colour buffers, 0x96000 each, at 0x500000, 0x600000 and 0x700000, a depth buffer at 0x46A000
   and its FIFO at 0x796000 to 0x7E6000. The dumped frames all draw into 0x500000 while the VI shows 0x600000; the
   buffer at 0x700000 is not touched. The ROM is linked at 0x80598000, right above the buffer being drawn; its heap
   follows and must end below the output buffer, which sits in the idle colour buffer. */
#define OUTBUF_SIZE 0x60000
static char *const outbuf = (char *)0x80720000; static size_t outlen;
static void tprintf(const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    outlen += vsnprintf(outbuf + outlen, OUTBUF_SIZE - TAB_RESERVE - DMAS_RESERVE - outlen, fmt, ap);
    va_end(ap);
}
static void show(const char *fmt, ...)
{
    char buf[256]; va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
    printf("%s", buf); console_render();
}

/* ---- dumps -------------------------------------------------------------------------------------------- */
typedef struct {
    char name[32];
    uint32_t rom_rdram, rom_dmem, rom_imem;    /* ROM addresses of the files (PI DMA source) */
    uint32_t vi[14];
    uint32_t dpc_current, sp_pc;
    uint32_t task[16];
    uint32_t *tab; uint32_t n_dmas, tab_bytes, n_write5;      /* v22: the task's SP DMA transfers (v24: one copy; the variant is built before each run) */
} dump_t;
static dump_t dumps[12]; static int n_dumps;
DEFINE_RSP_UCODE(rsp_replay);
DEFINE_RSP_UCODE(rsp_spin);
DEFINE_RSP_UCODE(rsp_dmaloop);
#define TAB_CHUNK   0xC00u          /* bytes of the table in DMEM at a time */
#define NEUTRAL_SZ  0x10000u
static uint8_t *neutral;           /* v22: 64 KiB in a megabyte nothing else uses (0x480000) */
enum { TAB_REAL, TAB_NEUTRAL, TAB_SKIP, TAB_DPEND, TAB_INPLACE, TAB_PAIRREF };
static uint32_t *tab_work;         /* v24: the table the microcode reads (uncached, 32 KiB) */
#define TAB_WORK_BYTES 32768u

/* v22: <name>.dmas = the transfers of the task as the series v20 harness ran it with the 1 MiB FIFO and the RDP frozen:
   big-endian pairs (bit 31 write | RDRAM address, (length - 1) << 16 | delay iterations), ended by a zero word */
static int load_dmas(const char *name, dump_t *d)
{
    char path[64]; snprintf(path, sizeof path, "rom:/%s.dmas", name);
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    uint32_t bytes = ((uint32_t)sz + 8 + TAB_CHUNK - 1) / TAB_CHUNK * TAB_CHUNK + TAB_CHUNK;   /* whole chunks, zero-filled, one spare */
    static uint32_t dmas_used;
    if (dmas_used + bytes + 8 > DMAS_RESERVE) { fclose(f); return 0; }
    uint32_t *tmp = (uint32_t *)(((uintptr_t)(outbuf + OUTBUF_SIZE - TAB_RESERVE - DMAS_RESERVE + dmas_used) + 7) & ~(uintptr_t)7);
    dmas_used += bytes + 8; memset(tmp, 0, bytes);
    if (fread(tmp, 1, sz, f) != (size_t)sz) { fclose(f); return 0; }
    fclose(f);
    d->tab_bytes = bytes; d->n_dmas = 0; d->n_write5 = 0; d->tab = tmp;
    for (uint32_t i = 0; i < bytes / 4; i += 2)
    {
        uint32_t a = tmp[i];
        if (!a) continue;
        if (!(a & 0x40000000)) d->n_dmas++;
        if ((a & 0x80000000) && ((a & 0xFFFFFF) >> 20) == 5) d->n_write5++;
    }
    return 1;
}

/* v24: the variant of the table for one run, written to tab_work */
static void build_table(const dump_t *d, int variant)
{
    for (uint32_t i = 0; i < d->tab_bytes / 4; i += 2)
    {
        uint32_t a = d->tab[i], l = d->tab[i + 1], out = a;
        if (a)
        {
            uint32_t addr = a & 0xFFFFFF, low = addr & 0xFFFF;
            int out5 = (a & 0x80000000) && (addr >> 20) == 5;    /* the task's output: it went to 0x500000 onward, where the finished list now is */
            if (variant == TAB_SKIP) out = a | 0x40000000;
            else if (variant == TAB_NEUTRAL) { if (low >= NEUTRAL_SZ - 0x400) low -= 0x400; out = (a & 0xFF000000) | (PhysicalAddr(neutral) + low); }
            else if (out5)
            {
                if (variant == TAB_REAL)         out = (a & 0xFF000000) | (addr + 0x80000);                 /* half a megabyte further on */
                else if (variant == TAB_DPEND)   out = (a & 0xFF000000) | (addr + 0x80000) | 0x20000000;    /* the same, and DP_END written after it */
                else if (variant == TAB_INPLACE) out = a | 0x10000000;                                      /* where the task wrote it: read, then written back */
                else if (variant == TAB_PAIRREF) out = (a & 0xFF000000) | (addr + 0x80000) | 0x10000000;    /* the same pair half a megabyte further on */
            }
        }
        tab_work[i] = out; tab_work[i + 1] = l;
    }
}


static int load_meta(const char *name, dump_t *d)
{
    char path[64]; snprintf(path, sizeof path, "rom:/%s.meta", name);
    FILE *f = fopen(path, "r"); if (!f) return 0;
    char line[128];
    while (fgets(line, sizeof line, f))
    {
        char key[32]; unsigned long v;
        if (sscanf(line, "%31s %lx", key, &v) != 2) continue;
        if (!strncmp(key, "vi", 2) && key[2] >= '0' && key[2] <= '9') { int r = atoi(key + 2); if (r < 14) d->vi[r] = v; }
        else if (!strcmp(key, "dpc_current")) d->dpc_current = v;
        else if (!strcmp(key, "sp_pc")) d->sp_pc = v;
        else if (!strncmp(key, "task", 4)) { int w = atoi(key + 4); if (w < 16) d->task[w] = v; }
    }
    fclose(f);
    snprintf(path, sizeof path, "rom:/%s.rdram", name); d->rom_rdram = dfs_rom_addr(path + 5);
    snprintf(path, sizeof path, "rom:/%s.dmem", name);  d->rom_dmem = dfs_rom_addr(path + 5);
    snprintf(path, sizeof path, "rom:/%s.imem", name);  d->rom_imem = dfs_rom_addr(path + 5);
    strncpy(d->name, name, sizeof d->name - 1);
    return d->rom_rdram && d->rom_dmem && d->rom_imem;
}

static uint32_t spbuf[2048] __attribute__((aligned(16)));

/* the game's memory at the task start: RDRAM 0x400..0x3FFFFF (the exception vectors stay ours), DMEM, IMEM */
static void restore(const dump_t *d)
{
    HW_SP_STATUS = SPSTAT_BROKE;                       /* set halt */
    while (!(HW_SP_STATUS & SPSTAT_HALT)) {}
    while (HW_SP_STATUS & 0x00C) {}                    /* DMA busy/full */
    data_cache_hit_writeback_invalidate((void *)0x80000400, IMAGE_SIZE - 0x400);   /* no stale lines of the image region */
    dma_read((void *)0x80000400, d->rom_rdram + 0x400, IMAGE_SIZE - 0x400);
    dma_wait();
    dma_read(spbuf, d->rom_dmem, 4096); dma_wait(); data_cache_hit_invalidate(spbuf, 4096);
    for (int i = 0; i < 1024; i++) HW_SP_DMEM[i] = spbuf[i];
    dma_read(spbuf, d->rom_imem, 4096); dma_wait(); data_cache_hit_invalidate(spbuf, 4096);
    for (int i = 0; i < 1024; i++) HW_SP_IMEM[i] = spbuf[i];
}

/* ---- VI ------------------------------------------------------------------------------------------------- */
/* After the title the ROM no longer uses libdragon's display (its display_get() waits on the RSP, which we take over).
   The VI is programmed directly: during a run with the game's CTRL/WIDTH/X_SCALE (the bus load of the VI depends on
   the AA mode, depth and line width) and the console's other timings; between runs with a status picture of ours:
   one green bar per finished condition, blue when done, red on a timeout. */
static uint32_t vi_console_regs[14];
static uint16_t *status_fb;
static void vi_save_console(void) { for (int r = 0; r < 14; r++) vi_console_regs[r] = REG(HW_VI_BASE + r * 4); }
/* v28: on the console the VI stopped loading the bus for good in v25 (27th condition) and v27 (6th), not in v26. All
   three switched it off and on again around every run, at any moment of the field. Here it is switched on ONCE, during
   the vertical blanking, after all the rows that need it off; from then on only VI_ORIGIN is written (as a game does),
   during the blanking too. */
static int vi_running;
static inline uint32_t vi_line(void) { return REG(HW_VI_BASE + 0x10) & 0x3FE; }
static void tt_vi_wait_line(uint32_t line)                 /* at most 2 VI */
{
    uint32_t tw = get_ticks();
    while (vi_line() != (line & 0x3FE) && (uint32_t)(get_ticks() - tw) < 1562500u) {}
}
static void tt_vi_origin(uint32_t origin)              /* written at the end of the picture: the next field shows it */
{
    if (!vi_running) return;
    tt_vi_wait_line(516);
    REG(HW_VI_BASE + 4 * 1) = origin;
}
static void vi_log_regs(const char *what)
{
    tprintf("# VI %s:", what);
    for (int r = 0; r < 14; r++) tprintf(" %08lX", (unsigned long)REG(HW_VI_BASE + r * 4));
    tprintf("\n");
}
static void tt_vi_switch_on(const uint32_t *regs, uint32_t origin, uint32_t ctrl)
{
    tt_vi_wait_line(516);
    for (int r = 1; r < 14; r++) if (r != 4) REG(HW_VI_BASE + r * 4) = regs[r];
    REG(HW_VI_BASE + 4 * 1) = origin;
    HW_VI_CTRL = ctrl;
    REG(HW_VI_BASE + 4 * 1) = origin;
    vi_running = 1;
}
static void status_fill(int bars, uint16_t color)       /* v28: 32 pixels from the left edge, 24 lines from the top (overscan) */
{
    for (int i = 0; i < 320 * 240; i++) status_fb[i] = 0x0001;
    for (int b = 0; b < bars && b < 110; b++)                /* v30: room for 110 conditions */
        for (int y = 24 + (b / 10) * 18; y < 24 + (b / 10) * 18 + 13; y++)
            for (int x = 32 + (b % 10) * 26; x < 32 + (b % 10) * 26 + 20; x++) status_fb[y * 320 + x] = color;
}
static void status_show(int bars, uint16_t color) { status_fill(bars, color); tt_vi_origin(PhysicalAddr(status_fb)); }

/* ---- CPU load ------------------------------------------------------------------------------------------ */
static uint32_t *chasebuf;
static uint32_t *seqbuf;   /* v60: a chain through 64 KiB in line order */
static uint8_t *ibuf;      /* v61: 1024 instruction cache lines of "jr ra; nop" */
static void build_chase(void)
{
    for (int i = 0; i < 4096; i++) { int next = (i * 1061 + 1) & 4095; chasebuf[i * 4] = (uint32_t)(uintptr_t)&chasebuf[next * 4]; }
    data_cache_hit_writeback_invalidate(chasebuf, 65536);
}
static inline uint32_t *chase16(uint32_t *p) { for (int i = 0; i < 16; i++) p = (uint32_t *)(uintptr_t)*(volatile uint32_t *)p; return p; }

/* v23: is the VI really fetching? 4096 dependent line fills with the RDP idle take 4% or more longer when it is
   (rdp_timing v56 / v57: +8 to 11% in the 320x240 modes). v22's console run had the VI without effect in every
   "game" row but those of the game's own FIFO. */
static uint32_t probe_off;
static uint32_t vi_probe(void)
{
    uint32_t *p = chasebuf;
    data_cache_hit_writeback_invalidate(chasebuf, 65536);
    uint32_t t0 = get_ticks();
    for (int i = 0; i < 256; i++) p = chase16(p);
    uint32_t t = get_ticks() - t0;
    data_cache_hit_writeback_invalidate(chasebuf, 65536);
    return t;
}
/* v25: what the VI shows during the run, and whether the AI plays. The replays up to v24 showed our status picture (megabyte 7,
   which the task never touches); in the game the VI shows the game's other frame buffer, in a megabyte the task's
   textures and vertices are read from. Compared frame by frame with the game's own log (bar_tasklog, CPU waiting), the
   same task takes 0.025 to 0.04 VI longer in the game than in the v24 replay; the emulator has 0.004.
     game              v24's row: the game's CTRL / WIDTH / X_SCALE, the console's other timings, our picture (megabyte 7)
     game_own          the same, the VI showing what it showed in the game (the dumped VI_ORIGIN)
     game_own_allregs  all the dumped VI registers
     game_colour       the VI showing the frame buffer the task draws into
     game_z            the VI showing the depth buffer
     game_mb5          the VI showing megabyte 5 (nothing there)
     game_mb0          the VI showing megabyte 0 (the game's output FIFO and code are there)
     game+ai, game_own+ai   the AI playing silence at 22047 Hz from the game's three audio buffers (megabyte 0) */
enum { W_OURS, W_OWN, W_COLOUR, W_Z, W_MB5, W_MB0, W_MB4 };
typedef struct { const char *name; int on, where, allregs, ai, line, quiet, spin; uint32_t reg; int mode, load, place; uint32_t gap, stride, block; int place2, dma; } vivar_t;   /* ai: 1 = the game's buffers, 4 = buffers in megabyte 4; dma: megabyte the RSP reads by DMA beside the RDP alone (0 = none) */
/* v34: does a fill stay cheap when somebody else uses the megabyte? v31 to v33: a cache line fill in the 2 KiB row the
   CPU used last in that megabyte costs the RDP 6.1 (VI off) / 8.3 (VI on) clocks, one in another row 4.5 / 5.4 more;
   measured in a megabyte nothing but the CPU touched. In a game the CPU's megabytes are also read by the RSP's DMAs,
   by the RDP (commands, textures, frame and depth buffer), the VI and the AI. Here consecutive data cache line fills
   (_d16, the same row 127 times in 128) in megabytes others use:
     idle (the task, 8 KiB FIFO)   _d16@4 (unused), @0 (the game's code, FIFO, display list, the RSP's data),
                                   @1 / @2 (frame buffers, textures; the VI shows one), @3 (depth buffer)
     idle+bigfifo+frozen (the RDP alone)   _d16@4lo (lower half of megabyte 4), @1, @2, @3
       +dma4 / +dma7   the RSP reads 64 bytes by DMA every 150 cycles or so from the upper half of megabyte 4 / 7,
                       each read two rows on
       ai4             the AI plays from the upper half of megabyte 4
       vi4             the VI shows the upper half of megabyte 4 */
enum { SPIN_NO, SPIN_SP_GAME, SPIN_CAUSE, SPIN_REG };
enum { L_NONE, L_DATA, L_INSTR, L_STORE, L_ALT, L_CHASE, L_IRAND, L_TRACE, L_PROF, L_END };
enum { PR_ST, PR_PC };
enum { TR_WALK, TR_REPLAY, TR_FAST };
enum { P_LO4 = 40 };
#define ROW(n, mode, load, stride, block, jit) { "game_own+ai_l44" n, 1, W_OWN, 0, 1, 44, 1, SPIN_CAUSE, 0, mode, load, 4, jit, stride, block, 0, 0 }
/* v45: more tasks of the same intro, without a load: is the model's time for the task itself right in the frames
   where the game's frame rate differs between console and emulator? bar_f<n> = frame n of the intro's first scene
   as the in-game logger counts them (bar_s1716 = frame 10): 120, 135, 146, 152 heavy frames of the first scene,
   214 its end, 245 / 262 / 300 the next scene.
     (none), idle                 the real task (8 KiB FIFO), waiting without a bus access
     (none), idle+bigfifo+frozen  the RSP alone, then the RDP alone
     _spin_sp, idle               the real task with the wait of the in-game logger (lw SP_STATUS in a loop) */
#define ROWS(n) { "game_own+ai_l44" n, 1, W_OWN, 0, 1, 44, 1, SPIN_SP_GAME, 0xA4040010, 0, L_NONE, 4, 0, 0, 0, 0, 0 }
/* v50: where the RDP's read pointer is while the RSP waits for it. F3DEX2 hands its output over 344 bytes and more at a
   time into an 8 KiB FIFO and, before every write, waits in a loop until DPC_CURRENT is no longer within that many
   bytes ahead of the place it writes to (0x2A8 to 0x2BC); it does not look at a yield request there. In the game the
   yield takes 12000 to 45000 ticks in 31 of 160 cases on the console, in 15 of 154 in the model (2900 otherwise in
   both). The model moves DPC_CURRENT through each range in proportion to the work done.
     _trace, idle   the real task; the CPU's polling loop reads DPC_END and DPC_CURRENT and records the two pointers
                    (Q line, last run): whenever the RSP has handed over more, and whenever the RDP has fetched 32
                    bytes more
     (none), idle   the real task, waiting without a bus access (what the polling costs) */
#define ROWT(n) { "game_own+ai_l44" n, 1, W_OWN, 0, 1, 44, 0, SPIN_NO, 0, 0, L_NONE, 4, 0, 0, 0, 0, 0 }
/* v51: what makes the large primitives longer in the task than the model has them. In v50's trace the pointer stood
   4 to 13 % longer on the console at the two screen clears and at the large triangles, with the same total. The trace
   wrote an entry for 32 bytes fetched or after 2000 ticks, so a stand's beginning was known to 2000 ticks only; now
   every stand of 2000 ticks and more is recorded by itself, to one round of the polling loop (S line). The traced
   run, with one thing taken away at a time:
     off_trace                    the VI off (the picture is not fetched), no AI
     game_own+ai_l44_trace        v50's row
     game_own+ai_l44_trace_slow   the polling loop goes round once in 600 ticks (a tenth of the register reads)
     each with idle and with idle+bigfifo+frozen: the RSP writes the whole list first, then the RDP draws it alone
   'block' is the pause of the polling loop in ticks. */
#define ROWV(n, on, ai, line, mode, pause) { n, on, W_OWN, 0, ai, line, 0, SPIN_NO, 0, mode, L_NONE, 4, 0, 0, pause, 0, 0 }
/* v54: light frames. A recording of the console shows 244 frames of one VI in the six scenes of the intro where the model
   has 161; the scenes last the same number of VI, so the model draws 2109 frames where the console draws 2165. Four
   frames that take two VI in the model beside frames of one VI (scene 3: gfx task 2760 at its start, 3022 in its
   middle; scene 4: 3395, 3432), recorded as in v51. */
/* v55: what another bus master costs the RDP while it draws small triangles. In v54 the stretches of a light frame that are
   nothing but triangles of a few spans of two or three pixels (23 of them in 4 KiB of the list, 5600 to 10000 ticks) take
   7 to 19 % longer in the model, the large primitives of the same list 1 to 3 % less. The triangles' own work in the model
   is below the console's time; what the model adds for the SP DMA transfers and the polling loop's register reads, as
   much as for a large primitive, puts it above. The RDP alone (idle+bigfifo+frozen), the time of every 128 bytes of the
   list recorded (F line), with one load at a time:
     off_trace                 the polling loop alone (about 60 ticks a round)
     off_trace_slow            the polling loop once in 300 ticks: a fifth of the register reads
     off_trace_chase           16 dependent data cache line fills a round
     off_trace_dma4 / _dma4f   the RSP reads 64 bytes by DMA from megabyte 4 in a loop (300 / 30 iterations between two)
     game_own+ai_l44_trace     the VI on, the AI playing */
/* v56: the time of every command. The RDP alone; the CPU does nothing but read DPC_CURRENT (about 25 ticks a round) and
   notes every change: the ticks since the change before and the words the pointer moved (P line). The pointer moves on
   when a command is taken into work, so the time between two changes is the time of one command (of a few, where
   they are shorter than a round).
     off_tight    the VI off
     game_tight   the VI on, showing what the game showed, start on half-line 44, no AI
   place2 = 9 marks the row. */
#define ROWP(n, on, line) { n, on, W_OWN, 0, 0, line, 0, SPIN_NO, 0, 2, L_NONE, 4, 0, 0, 0, 9, 0 }
/* v59: the same loop with data cache line fills between the reads (block = fills a round): what a command of each kind
   loses to the CPU's memory traffic. The fills walk the 64 KiB chain of v55's _chase row (every load misses the cache);
   the T line's "chase loads" column has their number.
     off_tight_fill1    one fill a round        off_tight_fill4    four fills a round
     game_tight_fill1   the VI on, one fill a round */
#define ROWPF(n, on, line, fills) { n, on, W_OWN, 0, 0, line, 0, SPIN_NO, 0, 2, L_NONE, 4, 0, 0, fills, 9, 0 }
/* v60: the same with fills in the row of RDRAM the CPU used last (block | 0x100: the fills walk 64 KiB line by line, so
   127 of 128 stay in the 2 KiB row of the one before): the cheap fill of task_timing v31, where v59's were all dear.
     off_tight_seq1 / _seq4 / game_tight_seq1    as v59's _fill rows, in line order
     off_tight_fill1                             v59's row again (the same session's reference) */
/* v61: instruction cache line fills (block | 0x200): a call into a 32 KiB field of 32-byte lines that hold nothing but
   "jr ra", in line order (| 0x100: the row of the one before) or 265 lines on (another row every time).
     off_tight_iseq1 / game_tight_iseq1   one instruction fill a round, in line order
     off_tight_ifill1                     one a round, another row every time
     off_tight_seq1                       v60's data fill row again (the same session's reference) */
/* v62: write-backs and the RSP's DMA.
     off_tight_wb1 / game_tight_wb1   v60's data fill in line order, and the line is written to (block | 0x400): 512 fills
                                      later it leaves the cache by a write-back, so a round has one write-back and one fill
     off_tight_seq1                   v60's row again (the fill alone)
     game_tight_dma                   the RSP reads 64 bytes by DMA from megabyte 4 in a loop (300 iterations between two,
                                      v55's _dma4), the VI on. Last, because v55's faster loop stopped the console */
#define ROWPD(n, on, line, dmamb, dmagap) { n, on, W_OWN, 0, 0, line, 0, SPIN_NO, 0, 2, L_NONE, 4, dmagap, 0, 0, 9, dmamb }
/* v63: where the CPU's fills are. One data fill a round in line order (16 bytes on every time, as v35's _d16 rows), read
   from megabyte N of the game's image (block | 0x800 | N << 12; nothing is written):
     off_tight_d16@4   megabyte 4: no one else's (the reference)     off_tight_d16@0   megabyte 0: the game's code
     off_tight_d16@1   megabyte 1: the colour buffer                 off_tight_d16@3   megabyte 3: the depth buffer
     off_tight_d16@5   megabyte 5 from 0x580000: the megabyte of the command list
     game_tight_d16@1  megabyte 1 with the VI on: the VI reads the same megabyte */
#define ROWPM(n, on, line, mb) { n, on, W_OWN, 0, 0, line, 0, SPIN_NO, 0, 2, L_NONE, 4, 0, 0, 0x801 | ((mb) << 12), 9, 0 }
/* v65: v64's rows with the VI on (the game's mode, showing the game's picture in megabyte 1), which is how a game runs:
   game_tight_d16@4 / @0 / @1 / @3 / @5. off_tight and off_tight_d16@4 again as the session's reference (VI_CTRL = 0). */
/* v66: the open points of v64 / v65, all with the VI on:
     game_tight_d16@6      megabyte 6 (this ROM's own: nothing of the RDP's is in megabytes 6 and 7)
     game_tight_d16@2      megabyte 2 (the colour buffer of two of the lists, what the VI shows for the third)
     game_tight_d16x2@4 / game_tight_d16x2@3   two fills a round (megabyte 4, megabyte 3 = the depth buffer)
     game_tight_iseq1@4 / game_tight_ifill1@4  v61's instruction fills from a field in megabyte 4 (0x460000), in line
                                               order / another row every time (block | 0x8000) */
#define ROWPM2(n, on, line, mb, fills) { n, on, W_OWN, 0, 0, line, 0, SPIN_NO, 0, 2, L_NONE, 4, 0, 0, 0x800 | (fills) | ((mb) << 12), 9, 0 }
/* v70: why does a data fill in line order cost a load or a state command nothing in v60 (a chain of pointers through
   64 KiB of this ROM's heap) and 3 to 5 clocks in v64 to v66 (16 bytes on every time through a megabyte)? The two ways
   of walking and the two sizes, in megabyte 7 (the heap) and megabyte 4. All with the VI off (VI_CTRL = 0).
     off_tight_seq1      the chain through 64 KiB of the heap (v60's row)
     off_tight_a64@7     16 bytes on every time through the same 64 KiB (block | 0x10000)
     off_tight_d16@7     16 bytes on every time through megabyte 7
     off_tight_c64@4     a chain through 64 KiB of megabyte 4, 0x450000 (block | 0x20000)
     off_tight_d16@4     16 bytes on every time through megabyte 4 (v64's row)
   And the time of one round of the loop itself (the last column of the T line counts the rounds): with fills the console's
   round is 0.6 to 2.2 ticks longer than the model's (v59, v60, v69), and without fills it was never counted.
     game_tight, game_tight_seq1   the same with the game's VI and the AI */
/* v76: v72's measurement (the RDP alone beside v35's load loop, no register read near the fill; _nodraw = every
   triangle and rectangle of the list turned into No_Op words) on three lists of the second scene of the Beetle
   Adventure Racing intro (bar_h2172, bar_h2414, bar_h2695; v68's), and bar_s1727 again for reference. Patch 0062
   charges a fill beside any drawing the same; the table it replaced had this scene's lists lower than the others,
   and in the game the model's RDP is 1.7% slow in this scene.
     _d16 / _d4112   a data fill a round, 16 / 4112 bytes on (lower half of megabyte 4)
     _d16_j64        a pause of 0 to 63 empty rounds before every fill (uneven intervals, as a game's)
   With the game's VI and the AI. The loss a fill = (t_dp with the load - t_dp without) / rounds (L line, 7th column). */
#define RM_BIG 0x1000000
#define RM_SMALL 0x2000000
#define RM_RECT 0x4000000
#define NODRAW (RM_BIG | RM_SMALL | RM_RECT)
#define TC(k) (0x40000u << (k))   /* v87: a class of triangles that stays */
#define TC_ANY (TC(0) | TC(1) | TC(2) | TC(3) | TC(4))
#define TM(m) (0x100u << (m))     /* v88: with a TC bit: only the triangles drawn in this mode stay (bits 8 to 11; no v83 head / tail then) */
#define TM_ANY (TM(0) | TM(1) | TM(2) | TM(3))
#define PFX 0x800000u             /* v89: the drawing commands (triangles and rectangles) from number 'gap' on become No_Op; nothing else is touched */
#define PFX_STEP 32   /* v97 (v89: 16) */
#define KEEP_FILL 0x10000u   /* v85: with RM_RECT: the fill rectangles stay */
#define KEEP_TEX 0x20000u    /* v85: with RM_RECT: the texture rectangles stay */
#define RM_LOAD 0x20000000u
#define RM_SYNC 0x40000000u
#define RM_STATE 0x80000000u
#define RM_ALL (NODRAW | RM_LOAD | RM_SYNC | RM_STATE)
#define ROWQ(n, on, mode_, load, stride, jit, flags) { n, on, W_OWN, 0, on, (on) ? 44 : -1, 1, SPIN_CAUSE, flags, mode_, load, P_LO4, jit, stride, 0, 0, 0 }
/* v77: the same measurement with the RSP busy beside the RDP. The RDP alone works through the finished list as before
   (+bigfifo+frozen); from the same moment the RSP runs
     q_spin*     an empty loop (rsp_spin: no transfer; v78: it reads SP_STATUS once in 256 rounds) until the DP interrupt,
     q_replay*   the SP DMA transfers of the task itself (rsp_replay, v22's table, its output writes half a megabyte
                 further on), the table over and over (as often as 32 KiB hold it: 2.7 to 4.4 times) so that it lasts
                 longer than the RDP's work.
   The CPU stops the RSP after the DP interrupt; the L line's last column is SP_STATUS at the interrupt (bit 0 clear =
   the RSP was still running). _nodraw = the list with every triangle and rectangle turned into No_Op.
     q_task*     the task itself with the 8 KiB FIFO (v37's rows; the fills stop when the RSP is done).
   v69's tight loop gave a fill beside a load or a state command the price of one beside a triangle whenever the task was
   running; here the same is measured without a register read near the fill, and it shows whether the running RSP alone
   or its transfers make the difference. */
#define RS_SPIN 0x8000000
#define RS_REPLAY 0x10000000
/* v104: synthetic spans. In the list of a frozen row every triangle becomes No_Op, except those drawn in one of the
   demo's four modes ('kind' by the Z_COMPARE / Z_UPDATE / IMAGE_READ bits of the Set_Other_Modes in force: 0 = none of
   them, 1 = IMAGE_READ, 2 = Z_COMPARE + IMAGE_READ, 3 = Z_COMPARE + Z_UPDATE), which are rewritten in place as an
   upright strip 'width' pixels wide and 'lines' lines high (edges without a slope, constant colour, texel and depth),
   40 a row across lines 72 to 408 (inside the frame's scissor). Everything else of the list stays: its state, its loads, its clear.
   gap = kind << 16 | lines << 8 | width; width 0 = no triangle at all (the base); bit 24 = a sliver instead: half a
   pixel wide and leaning 0.37 pixel a line, as the small triangles of the frame are. */
#define SYN 0x08000000u
/* v105: the width in eighths of a pixel (bits 0 to 7), the lines (8 to 15), the kind (16 to 19), the strip's left edge
   that many eighths of a pixel right of a whole pixel (20 to 22), bit 24 = leaning 0.37 pixel a line */
/* v106: kind 4 = the mode of the demo's third part: shaded triangles without a texture (0x0C), blended (Set_Other_Modes
   0xEF082CAF 00504240, Set_Combine 0xFC11FE23 FFFFF7FB). The frame's write-only triangles become such triangles and every
   1-cycle Set_Other_Modes and every Set_Combine of the list gets these values (the fill mode of the clear stays).
   shape (bits 25, 26): 0 = a strip; 1 = a triangle with its apex on top, upright on the left and 'w8' eighths wide at
   its foot; 2 = the same starting half a line down (a first row that is not whole) */
#define ROWY(n, kind, lines, w8, phase, lean, shape) { n, 0, W_OWN, 0, 0, -1, 1, SPIN_CAUSE, SYN, 2, L_NONE, P_LO4, ((uint32_t)(shape) << 25) | ((uint32_t)(lean) << 24) | ((uint32_t)(phase) << 20) | ((uint32_t)(kind) << 16) | ((lines) << 8) | (w8), 0, 0, 0, 0 }
/* v107: the strip's top that many quarter lines below a whole line (bits 27, 28) and its foot that many quarter lines
   below one (bits 29, 30): a first row whose first sub-scanline lies above the strip, a last row that is not whole */
#define ROWZ(n, kind, lines, w8, phase, tq, bq) { n, 0, W_OWN, 0, 0, -1, 1, SPIN_CAUSE, SYN, 2, L_NONE, P_LO4, ((uint32_t)(bq) << 29) | ((uint32_t)(tq) << 27) | ((uint32_t)(phase) << 20) | ((uint32_t)(kind) << 16) | ((lines) << 8) | (w8), 0, 0, 0, 0 }
/* v107: shape 3 = the frame's own triangles of one kind, where they are and as they are (mode = their kind), or drawn
   in the third part's mode (mode 4; src = the kind they come from). Every other triangle becomes No_Op as before. */
#define ROWG(n, mode, src) { n, 0, W_OWN, 0, 0, -1, 1, SPIN_CAUSE, SYN, 2, L_NONE, P_LO4, ((uint32_t)(src) << 27) | (3u << 25) | ((uint32_t)(mode) << 16) | (8 << 8) | 8, 0, 0, 0, 0 }
/* v107: bit 31 = dense: after the rewrite the list is closed up (see nodraw_filter): the same commands and the same
   number of No_Ops, but the No_Ops all in front of the commands instead of between them */
#define SYN_DENSE 0x80000000u
#define ROWYD(n, kind, lines, w8) { n, 0, W_OWN, 0, 0, -1, 1, SPIN_CAUSE, SYN, 2, L_NONE, P_LO4, SYN_DENSE | ((uint32_t)(kind) << 16) | ((lines) << 8) | (w8), 0, 0, 0, 0 }
#define ROWGD(n, mode, src) { n, 0, W_OWN, 0, 0, -1, 1, SPIN_CAUSE, SYN, 2, L_NONE, P_LO4, SYN_DENSE | ((uint32_t)(src) << 27) | (3u << 25) | ((uint32_t)(mode) << 16) | (8 << 8) | 8, 0, 0, 0, 0 }
static uint32_t syn_par, syn_n, syn_dense_words;
/* v87: the time of triangles by their height. v84 has the model 3 to 13% long on the small triangles of three lists
   (12 to 32 clocks each) and 0 to 2% short on the large ones; v86 has the RDP alone 0.6 to 0.9% long on the lists that
   are mostly small triangles (bar_s1716, bar_g2760: scenes 1 and 3) and 0.6 to 0.9% short on those with large
   triangles and texture rectangles. The RDP alone, no load on the CPU, the list with one class of triangles kept (the
   rectangles taken out; the first clear, of the depth buffer, stays: it is in the 30 words a frozen RDP holds):
     _nodraw   no triangle        _t2   those of up to 2 lines      _t4   3 to 4      _t8   5 to 8
     _t16      9 to 16            _tbig more than 16 lines
   C line (run 0): dump, row, the triangles of each class (five numbers), then their words. */
#define ROWF(n, on, f) { n, on, W_OWN, 0, on, (on) ? 44 : -1, 1, SPIN_CAUSE, f, 2, L_NONE, P_LO4, 0, 0, 0, 0, 0 }
/* v88: the time of triangles by the mode they are drawn in. v87 has the model 25 to 60 clocks long on a triangle of 3 to
   16 lines, 3 to 12 on one of up to 2 (bar_g3395: 53), and within 3.5% on the larger ones; the lists differ, and they
   differ in the modes of their triangles (all 2-cycle, depth compared):
     mode a  IMAGE_READ, Z_UPDATE        mode b  IMAGE_READ, no Z_UPDATE        mode c  no IMAGE_READ, Z_UPDATE
     mode x  any other (no depth compare)
   The mode is the Set_Other_Modes last seen in the list (bits 4 Z_COMPARE, 5 Z_UPDATE, 6 IMAGE_READ of the low word).
   Rows: _nodraw, _tri (every triangle, no rectangle), _<mode><class> = one class of height of one mode, _x = mode x.
   M line (run 0): dump, row, the triangles by mode and class (4 x 5 numbers: a2 a4 a8 a16 abig b2 ...), then their words. */
#define QM(n, on, m, l) ROWF(n "_" l "2", on, RM_RECT | TM(m) | TC(0)), ROWF(n "_" l "4", on, RM_RECT | TM(m) | TC(1)), ROWF(n "_" l "8", on, RM_RECT | TM(m) | TC(2)), \
    ROWF(n "_" l "16", on, RM_RECT | TM(m) | TC(3)), ROWF(n "_" l "big", on, RM_RECT | TM(m) | TC(4))
#define QT(n, on) ROWF(n "_nodraw", on, NODRAW), ROWF(n "_tri", on, RM_RECT), QM(n, on, 0, "a"), QM(n, on, 1, "b"), QM(n, on, 2, "c"), ROWF(n "_x", on, RM_RECT | TM(3) | TC_ANY)
/* v89: the time of the drawing commands in their place in the list. v88 has the triangles of one mode and one height
   alone: those without IMAGE_READ (mode c) take 59 to 69 clocks less a triangle than the model says, in all four lists.
   But alone the triangles of mode b fail the depth test (they are decals on what mode c draws), part of mode a passes
   that fails in the game, and the sum of the parts is not the whole: the console has the triangles together 3200 to
   4700 ticks longer than the model's account of the depth test explains, in three of the four lists. So: the list as
   the game has it, cut after the first n drawing commands (triangles and rectangles, in list order; the rest of them
   No_Op, every other command in place). The time of commands n to n + 15 = row p(n + 16) - row p(n), with the depth
   buffer and the neighbours they have in the game. VI off. A dump runs the rows up to its number of drawing commands.
   P line (run 0): dump, row, n, drawing commands in the list, then those kept: triangles of mode a, b, c, x, texture
   rectangles, fill rectangles; then the words of the kept triangles. */
#define ROWX(n, cut) { n, 0, W_OWN, 0, 0, -1, 1, SPIN_CAUSE, PFX, 2, L_NONE, P_LO4, cut, 0, 0, 0, 0 }
/* v90: where the list is read from. Every list timed since v22 lay in megabyte 5, in the Expansion Pak; the game's own
   FIFO is in megabyte 0 (0x0FDF80, 8 KiB), its frame buffers at 0x1DA800 and 0x200000, its depth buffer at 0x3DA800.
   v86 has the RDP 660 to 3260 ticks faster on the game's FIFO than on the 1 MiB one beside the same task (the model:
   300 to 660), and the model, right for the RDP alone on a list in megabyte 5 (v89), has the game's frames 0.5 to 2%
   long. So: the 1 MiB FIFO (mode 1: the RSP running free; mode 2: the RDP frozen until the list is complete) at
     _m5   0x500000 (as before)      _m4   0x400000 (the same module)
     _fb   the frame buffer the task does not draw into (the one the game's VI shows: megabyte 1 or 2), VI off only
   and the game's own FIFO (mode 0). F line (run 0): dump, row, the FIFO's start and end. */
#define ROWL(n, on, mode_, where_) { n, on, W_OWN, 0, on, (on) ? 44 : -1, 1, SPIN_CAUSE, 0, mode_, L_NONE, P_LO4, where_, 0, 0, 0, 0 }
/* v91: what an SP DMA transfer costs the RDP, by the pause before it, with the VI off and on. v90: where the list lies
   makes no difference (megabyte 5, 4 or a frame buffer: within 300 ticks; No_Op lists at six addresses: the same). The
   model's excess in the game is beside the RSP: with the game's VI the RDP beside the real task is 31600 to 42100
   ticks longer than alone on the console, 32300 to 47800 in the model (4 to 13% more); with the VI off 1 to 5% more.
   In the real task the RSP waits for room in the FIFO, so its transfers come after long pauses; with the 1 MiB FIFO
   they come one after another. So: the RDP alone on the finished list, and beside it a microcode replaying the
   task's own transfers (table made from the model's log of the same task) with every pause times 1, 2, 4, 8, 16:
     _frozen            no replay              _r1 .. _r16      the replay, pauses x 1 .. 16, the output writes in megabyte 5
     _r1_m0, _r4_m0     the output writes into the game's own FIFO (megabyte 0)
   R line (every run): dump, row, run, transfers the replay started before the DP interrupt, t_dp. */
#define ROWR(n, on, scale_) { n, on, W_OWN, 0, on, (on) ? 44 : -1, 1, SPIN_CAUSE, (scale_) ? RS_REPLAY : 0, 2, L_NONE, P_LO4, scale_, 0, 0, 0, 0 }
#define QR(n, on) ROWR(n "_frozen", on, 0), ROWR(n "_r1", on, 1), ROWR(n "_r2", on, 2), ROWR(n "_r4", on, 4), ROWR(n "_r8", on, 8), ROWR(n "_r16", on, 16), \
    ROWR(n "_r1_m0", on, 0x101), ROWR(n "_r4_m0", on, 0x104)
/* v92: the progress of the real task. v91: replayed beside the RDP, the task's transfers cost it what the model says
   once the pause term is dropped under the VI (within 4% a list); yet beside the real task, with the game's VI, the RDP
   is 1000 to 5000 ticks faster on the console than in the model (v86, v90), and not with the VI off. So: where in the
   list. The rows of v86 / v90 (quiet: the CPU waits on Cause and reads nothing) and the same with the CPU's polling
   loop reading DPC_END and DPC_CURRENT:
     U line   ticks to the first DPC_END write, ticks the RDP had fetched all it was handed (it waits for the RSP), ...
     TR line  (last run) every 15625 ticks: bytes the RSP has handed over / bytes the RDP has fetched
     Q line   (last run, the game's FIFO) one entry whenever either moved: ticks . bytes handed over . bytes fetched
     E line   (last run, 1 MiB FIFO) the stretches the RDP waited for the RSP */
/* v93: what an SP DMA transfer costs the RDP by what the RDP is drawing. v92: with the CPU's polling loop the real
   task runs as in the model (the RDP waits for the RSP 6800 to 19100 ticks on the console, 6500 to 18400 in the model),
   and with patch 0070 the RDP beside the task is within 0.3% of the RDP alone for three lists; bar_h2414 is 0.5 to
   0.7% long, lost in the first eighth of the list, where the RSP's transfers are densest and the RDP draws 25 large
   triangles without depth (mode x). v91 has the model's loss a transfer 4 to 10% high for the same list alone.
   So: the list with one kind of drawing kept, alone and with the task's transfers replayed beside it (pauses x 1):
     _full  everything          _nodraw  no triangle, no rectangle (state, loads, the first clear)
     _a _b _c _x  the triangles of one mode (v88; x = no depth compare)      _rect  the rectangles
   each as it is and with _r (the replay). R line: transfers started before the DP interrupt. */
#define ROWK(n, on, flags, rep_) { n, on, W_OWN, 0, on, (on) ? 44 : -1, 1, SPIN_CAUSE, (flags) | ((rep_) ? RS_REPLAY : 0), 2, L_NONE, P_LO4, (rep_) ? 1 : 0, 0, 0, 0, 0 }
#define K2(n, on, flags) ROWK(n, on, flags, 0), ROWK(n "_r", on, flags, 1)
#define QK(n, on) K2(n "_full", on, 0), K2(n "_nodraw", on, NODRAW), K2(n "_a", on, RM_RECT | TM(0) | TC_ANY), K2(n "_b", on, RM_RECT | TM(1) | TC_ANY), \
    K2(n "_c", on, RM_RECT | TM(2) | TC_ANY), K2(n "_x", on, RM_RECT | TM(3) | TC_ANY), K2(n "_rect", on, RM_BIG | RM_SMALL)
/* v94: what a CPU cache-line transfer costs the RDP beside the real task, on the four lists. With patches 0070 to 0072
   the RDP alone and the RDP beside the task agree with the console to 1.5% a list and do not depend on the VI any more;
   in the game the model's dp is -1.1 to +0.7% a scene. What the game adds is its CPU: a transfer every 35 ticks or so,
   each costing the RDP about 7 clocks - some 15% of dp. That charge was measured beside the RDP alone (v72 to v85) and
   beside the task for three lists of the first scene only (v37, v77 to v79). So, with the game's VI:
     q_task*   the task itself (the game's FIFO); the fills stop when the RSP is done
     q_game*   the RDP alone on the finished list
   each without a load and with _d16 (data fills, 16 bytes on: the same row of RDRAM), _d16_j64 (the same with pauses),
   _d4112 (another row each time), _i32 (instruction fills), _s16 (stores: write-backs).
   L line: rounds of the load. Loss a transfer = (t_dp with the load - t_dp without) / rounds. */
/* v95: how long a cache-line transfer takes the CPU. v72 to v94 measured what a transfer costs the RDP; the rounds of
   the same loop also say how long the CPU takes for it, and there console and model differ: beside the RDP alone, the
   round with one data fill is 27.1 to 27.3 ticks of Count longer than the round without a load on the console and
   24.8 in the model (game's VI; VI off 24.0 to 24.4 against 22.6), beside the list without its triangles and rectangles
   28.8 to 29.6 (VI off 26.5 to 27.3) against the same 24.8 (22.6); an instruction fill is 1.0 to 1.3 ticks shorter on
   the console than in the model and 2.2 to 2.9 shorter beside the list without drawing. What these runs lack is the
   same loop with the RCP at rest: this version adds it to every run (W line: ticks, rounds; one field long, between the
   RSP's part and the RDP's part, the RDP frozen), and rows with a fixed pause between the transfers.
     q_off / q_game            VI off / the game's VI + AI; the RDP alone works through the finished list
     _nodraw                   the list with every triangle and rectangle turned into No_Op
     (none) _p8 _p32           no load; with a pause of 8 / 32 rounds of an empty loop each round
     _d16 _d16_p8 _d16_p32     one data fill a round, 16 bytes on (the same row of RDRAM); with the pauses
     _d4112 _d4112_p32         a data fill in another row each time
     _i32 _i32_p32             an instruction fill (a call into a field of 32-byte lines)
     _s16 _s16_p32             a store, 16 bytes on: a fill and, 512 rounds later, the write-back of the line
     _x                        of the drawing only the triangles without a depth compare stay: what a transfer costs
                               the RDP beside write-only triangles (v94: bar_h2414 as a whole loses 6.6 clocks a data
                               fill, the model 7.3; the other three lists agree within 0.3)
   CPU ticks a round = t_dp / rounds (L line) beside the RDP, W line at rest. */
#define ROWC(n, on, load, stride, block, pause, flags) { n, on, W_OWN, 0, on, (on) ? 44 : -1, 1, SPIN_CAUSE, flags, 2, load, P_LO4, (uint32_t)(pause) << 16, stride, block, 0, 0 }
#define C12(n, on, f) ROWC(n, on, L_NONE, 0, 0, 0, f), ROWC(n "_p8", on, L_NONE, 0, 0, 8, f), ROWC(n "_p32", on, L_NONE, 0, 0, 32, f), \
    ROWC(n "_d16", on, L_DATA, 16, 0, 0, f), ROWC(n "_d16_p8", on, L_DATA, 16, 0, 8, f), ROWC(n "_d16_p32", on, L_DATA, 16, 0, 32, f), \
    ROWC(n "_d4112", on, L_DATA, 4112, 0, 0, f), ROWC(n "_d4112_p32", on, L_DATA, 4112, 0, 32, f), \
    ROWC(n "_i32", on, L_INSTR, 32, 1, 0, f), ROWC(n "_i32_p32", on, L_INSTR, 32, 1, 32, f), \
    ROWC(n "_s16", on, L_STORE, 16, 0, 0, f), ROWC(n "_s16_p32", on, L_STORE, 16, 0, 32, f)
/* v96: the same with pauses of a random length. v95 showed that a loop with a steady rhythm locks to the bus use of the
   RDP (and of the VI): beside the list without drawing a data fill a round waits 5.2 ticks and costs the RDP 2.3 clocks,
   with 32 pause rounds it waits 1.4 ticks and costs the RDP 8.7 clocks; an instruction fill does the opposite. A game's
   transfers come at uneven intervals, so what the model needs is the average over the phases.
     _j15 / _j63   every round a pause of 0 to 15 / 0 to 63 rounds of an empty loop (1.5 ticks each), pseudo-random,
                   the same sequence in every run; J line: the pause rounds in all (RSP's part, RDP's part), W line's
                   last column the same for the part at rest
     q_task_j63    the real task (8 KiB FIFO), the load while the RSP runs
   CPU ticks a load = (ticks - 1.5 x pause rounds) / rounds, less the same of the row without a load. */
#define ROWJ(n, on, mode_, load, stride, block, jit, f) { n, on, W_OWN, 0, on, (on) ? 44 : -1, 1, SPIN_CAUSE, f, mode_, load, P_LO4, jit, stride, block, 0, 0 }
#define J5(n, on, mode_, jit, f) ROWJ(n, on, mode_, L_NONE, 0, 0, jit, f), ROWJ(n "_d16", on, mode_, L_DATA, 16, 0, jit, f), ROWJ(n "_d4112", on, mode_, L_DATA, 4112, 0, jit, f), \
    ROWJ(n "_i32", on, mode_, L_INSTR, 32, 1, jit, f), ROWJ(n "_s16", on, mode_, L_STORE, 16, 0, jit, f)
/* v107: THE WAIT. In the rows of v104 to v106 the loop that waits for the DP interrupt paused between its looks at
   Cause, and took the length of the pause from the field that holds the strips' parameters: a fixed pause of
   (parameters >> 16) rounds of 1.5 ticks, or, where that is 0, a pseudo-random one of up to (parameters & 0xFFFF)
   rounds. So the base s_none was timed in steps of up to 11520 ticks, kind x on whole pixels likewise, the leaning
   strips in steps of 390 ticks, v106's triangles in steps of 770 / 1540 ticks; kinds y / b / c / s were not affected
   themselves, but every value "a strip" has the base in it (3833 ticks between the console's and the model's base =
   9 clocks a strip of kind s, 26 to 31 of y / b / c). Differences between two rows of one kind stand (the two levels
   of v105, clocks a line); the clocks a strip beyond its lines do not. v107 waits without a pause and repeats the
   rows: v_<kind>_h30_w<pixels> / v_<kind>_h08_w<pixels>, u_<kind>_w<eighths>_p<eighths>, t_<kind>_... as in v104 to v106.
   The first and the last row of a triangle. v106 put the per-triangle costs right for the blended kinds, and
   the demo's triangles timed one by one (rdp_timing v75) say that a triangle's first row saves what a row without a
   written pixel saves; a triangle that starts between two lines has no first sub-scanline in its first row, so no
   pixel of that row can be written. Rows f_<kind>_w<pixels>_t<n>b<m>: upright strips of 8 lines whose top lies n quarter
   lines and whose foot m quarter lines below a whole line (t0b0 = the whole lines of v104), kinds s / x / c at 1 and 4
   pixels, y / b at 4. Rows u_<kind>_h08_w4_p<0|2>: the strips half a pixel wide of v105 / v106 at 8 lines instead of 30
   (p0 holds a pixel position, p2 none): the cost of a strip of rows without a pixel beyond its rows.
   u_s_h30_w8_p4: one pixel wide, half a pixel off the whole positions.
   Rows r_<kind>: the frame's own triangles of one kind alone, where they are (x: 588 slivers 39 lines high and 2 pixels
   wide, y: 164 large ones, b: 191 and c: 196 small ones of 8 to 11 lines); r_s_<kind>: the same triangles drawn in the
   third part's mode. The model is right for strips in a tidy grid and for the demo's triangles timed one by one, but
   2 to 3% short for a whole list of part 3: these rows time real shapes at real places in a list. r_x0: the frame's
   18 large write-only triangles (another mode word); r_x + r_x0 + r_y + r_b + r_c = every triangle of the frame.
   Rows d_* and dr_*: the list closed up. In rdp_timing v75 a whole list of the demo takes the console about 10 clocks
   a triangle longer than its triangles timed one by one add up to (the model: no difference), and the strips of v104
   to v106 have the No_Ops of the frame's other triangles between them. d_none: no triangle; d_<kind>_w<pixels>: the
   strips of f_<kind>_w<pixels>_t0b0 (8 lines; d_s_h30_w4: 30 lines, beside v_s_h30_w04); dr_*: the rows r_*.
   v106: the mode of the demo's third part and small triangles. v105: without anti-aliasing a row writes a pixel only if
   the span holds a whole pixel position on the row's first sub-scanline; a row that does not costs 0.5 to 0.7 of a
   one-pixel span. A model with this rule gets the frames of part 5 right (+2.3% to -0.2%) but makes the frames of
   part 3, 4700 small blended triangles without a texture, 4% short: their mode has never been measured, and the
   triangles' own costs were fitted with the old way of counting. Rows v_s / u_s / l_s: strips in that mode (see ROWY);
   t_<kind>_h<lines>_w<foot>: triangles with their apex on top, in that mode and in two of the frame's own.
   v105: strips narrower than a pixel. v104: an upright strip of 1 to 12 pixels costs what the model says at every width
   (within 1 clock a span; 2 for depth compare + write), but a sliver half a pixel wide and leaning 0.37 pixel a line
   costs the console 12 to 19% less than a strip of one pixel, while the model counts it as 30 spans of one pixel.
   Rows v_<kind>_w<eighths>_p<eighths>: upright strips 2 / 4 / 6 / 8 eighths of a pixel wide whose left edge is 0 to 7
   eighths right of a whole pixel (every line of such a strip is the same: it tells which sub-pixel strips get a pixel
   written and what a line without one costs); l_<kind>_w<eighths>: leaning strips 2 to 16 eighths wide.
   v104: synthetic spans in the modes and state of a frame of the demo's fifth part (mgc_e7790). v103: the model prices
   spans of 1 to 3 pixels too high in these modes (too much per span, too little per pixel; the two meet near 4
   pixels). The rows s_<kind>_h<lines>_w<width> replace the frame's triangles of one mode by strips of a fixed width
   and height and remove all the other triangles (see SYN); s_none removes all of them. Kinds: x = write-only
   textured, y = blended, b = depth compare + blend, c = depth compare + depth write.
   v102: the MGC 2011 demo's own graphics tasks replayed (mgc_c = part 3, mgc_d = part 4, mgc_e = part 5, mgc_f = the logo;
   the number is the graphics task's in the series v42 harness). In the demo's log the model's frames are 1.3% long in
   the first half of part 3 and 0.9% in part 5, 0.3 to 0.8% short in part 4 and the logo; lists of the same parts on
   the RDP alone with the VI off agree to 0.6% (rdp_timing v75), and so do the VI's factor and the CPU's transfers in
   this VI mode (v100, v101). The demo uses megabytes 5 to 7 for its three colour buffers and its FIFO, so this ROM is
   linked at 0x80598000 and the 1 MiB FIFO of the earlier versions is gone.
   v99: four frames of the intro's third scene that take one VI (the lists bar_m2810, bar_m2830 from VI 69 / 99 of the
   scene, bar_m2968, bar_m2990 from VI 261 / 294; the number is the graphics task's in the series v41 harness). A frame of
   this game takes one VI when the DP interrupt of its task comes before the next vertical interrupt, about 0.91 VI after
   the task's start; in the in-game log the model's dp time of these frames is 2 to 4% short around VI 64 to 128 and 2
   to 4% long around VI 256 to 384, which decides between one and two VI. The rows are v97's.
   v97: lists of the intro's fifth and sixth scene. In the game the dp time of scene 6 is 1.2% long in the model (scene 5
   -0.4%), and no list of these scenes has been measured alone. bar_k4230 = scene 5, bar_k4769 / bar_k5000 / bar_k5229 =
   scene 6 (the number is the graphics task's in the series v41 harness).
     q_off / q_game, _bigfifo, _frozen   v86's rows: the real task, the 1 MiB FIFO, the RSP alone then the RDP alone
     q_off_p0000 ... q_off_p1408         v89's rows in steps of 32: the RDP alone, the drawing commands from number n on turned into No_Op */
#define ROWM(n, on, mode_) { n, on, W_OWN, 0, on, (on) ? 44 : -1, 1, SPIN_CAUSE, 0, mode_, L_NONE, P_LO4, 0, 0, 0, 0, 0 }
/* v102: the MGC 2011 demo's own tasks. q_off / q_game: the real task into the demo's own FIFO (0x796000 on); _frozen: the
   RSP alone with the RDP frozen, then the RDP alone, in the same FIFO, for the frames whose list fits into it in one
   pass. The control bar_m2810 (v99) runs q_off only. */
/* v103: v102 stopped on the console in mgc_f8943 q_off_frozen: with the whole list of the logo frame in the FIFO and the
   RDP running through it without the RSP, DPC_CURRENT stood at 0x7B70F0 (inside a triangle, 64% into the list) with the
   pipeline busy for good; the same list had run twice as the real task. The cause is not known. The logo frames and
   the frames of part 3 (list longer than the FIFO) run the real task only, and they come first. */
#define DUMP_NAMES "mgc_e7790", "bar_m2810"
#define NO_FROZEN "none"
static const vivar_t vivars[] = { ROWM("q_off_frozen", 0, 2),
    ROWY("s_none", 0, 30, 0, 0, 0, 0), ROWYD("d_none", 0, 30, 0), ROWY("v_s_h30_w01", 4, 30, 8, 0, 0, 0), ROWY("v_s_h30_w04", 4, 30, 32, 0, 0, 0), ROWY("v_s_h30_w08", 4, 30, 64, 0, 0, 0), ROWY("v_s_h30_w12", 4, 30, 96, 0, 0, 0),
    ROWY("v_x_h30_w01", 0, 30, 8, 0, 0, 0), ROWY("v_x_h30_w02", 0, 30, 16, 0, 0, 0), ROWY("v_x_h30_w04", 0, 30, 32, 0, 0, 0), ROWY("v_x_h30_w08", 0, 30, 64, 0, 0, 0), ROWY("v_x_h30_w12", 0, 30, 96, 0, 0, 0), ROWY("v_y_h30_w01", 1, 30, 8, 0, 0, 0),
    ROWY("v_y_h30_w04", 1, 30, 32, 0, 0, 0), ROWY("v_y_h30_w08", 1, 30, 64, 0, 0, 0), ROWY("v_b_h30_w01", 2, 30, 8, 0, 0, 0), ROWY("v_b_h30_w04", 2, 30, 32, 0, 0, 0), ROWY("v_b_h30_w08", 2, 30, 64, 0, 0, 0), ROWY("v_c_h30_w01", 3, 30, 8, 0, 0, 0),
    ROWY("v_c_h30_w04", 3, 30, 32, 0, 0, 0), ROWY("v_c_h30_w08", 3, 30, 64, 0, 0, 0), ROWY("v_s_h08_w08", 4, 8, 64, 0, 0, 0), ROWY("v_x_h08_w08", 0, 8, 64, 0, 0, 0), ROWY("v_y_h08_w08", 1, 8, 64, 0, 0, 0), ROWY("v_y_h08_w01", 1, 8, 8, 0, 0, 0),
    ROWY("v_b_h08_w08", 2, 8, 64, 0, 0, 0), ROWY("v_b_h08_w01", 2, 8, 8, 0, 0, 0), ROWY("v_c_h08_w08", 3, 8, 64, 0, 0, 0), ROWY("v_c_h08_w01", 3, 8, 8, 0, 0, 0), ROWY("u_x_w2_p0", 0, 30, 2, 0, 0, 0), ROWY("u_x_w4_p0", 0, 30, 4, 0, 0, 0),
    ROWY("u_x_w6_p0", 0, 30, 6, 0, 0, 0), ROWY("u_x_w4_p2", 0, 30, 4, 2, 0, 0), ROWY("u_c_w4_p0", 3, 30, 4, 0, 0, 0), ROWY("u_c_w4_p2", 3, 30, 4, 2, 0, 0), ROWY("u_s_w4_p0", 4, 30, 4, 0, 0, 0), ROWY("u_s_w4_p2", 4, 30, 4, 2, 0, 0),
    ROWY("u_s_h30_w8_p4", 4, 30, 8, 4, 0, 0), ROWY("t_s_h08_w12", 4, 8, 96, 0, 0, 1), ROWY("t_s_h08_w12_half", 4, 8, 96, 0, 0, 2), ROWY("t_s_h04_w08", 4, 4, 64, 0, 0, 1), ROWY("t_s_h16_w06", 4, 16, 48, 0, 0, 1), ROWY("t_y_h08_w12", 1, 8, 96, 0, 0, 1),
    ROWY("t_y_h08_w12_half", 1, 8, 96, 0, 0, 2), ROWY("t_y_h04_w08", 1, 4, 64, 0, 0, 1), ROWY("t_y_h16_w06", 1, 16, 48, 0, 0, 1), ROWY("t_x_h08_w12", 0, 8, 96, 0, 0, 1), ROWY("t_x_h08_w12_half", 0, 8, 96, 0, 0, 2), ROWY("t_x_h04_w08", 0, 4, 64, 0, 0, 1),
    ROWY("t_x_h16_w06", 0, 16, 48, 0, 0, 1), ROWZ("f_s_w1_t0b0", 4, 8, 8, 0, 0, 0), ROWZ("f_s_w1_t1b0", 4, 8, 8, 0, 1, 0), ROWZ("f_s_w1_t2b0", 4, 8, 8, 0, 2, 0), ROWZ("f_s_w1_t3b0", 4, 8, 8, 0, 3, 0), ROWZ("f_s_w1_t0b1", 4, 8, 8, 0, 0, 1),
    ROWZ("f_s_w1_t0b2", 4, 8, 8, 0, 0, 2), ROWZ("f_s_w1_t0b3", 4, 8, 8, 0, 0, 3), ROWZ("f_s_w1_t2b2", 4, 8, 8, 0, 2, 2), ROWZ("f_s_w4_t0b0", 4, 8, 32, 0, 0, 0), ROWZ("f_s_w4_t1b0", 4, 8, 32, 0, 1, 0), ROWZ("f_s_w4_t2b0", 4, 8, 32, 0, 2, 0),
    ROWZ("f_s_w4_t3b0", 4, 8, 32, 0, 3, 0), ROWZ("f_s_w4_t0b1", 4, 8, 32, 0, 0, 1), ROWZ("f_s_w4_t0b2", 4, 8, 32, 0, 0, 2), ROWZ("f_s_w4_t0b3", 4, 8, 32, 0, 0, 3), ROWZ("f_s_w4_t2b2", 4, 8, 32, 0, 2, 2), ROWZ("f_x_w4_t0b0", 0, 8, 32, 0, 0, 0),
    ROWZ("f_x_w4_t1b0", 0, 8, 32, 0, 1, 0), ROWZ("f_x_w4_t2b0", 0, 8, 32, 0, 2, 0), ROWZ("f_x_w4_t3b0", 0, 8, 32, 0, 3, 0), ROWZ("f_x_w4_t0b1", 0, 8, 32, 0, 0, 1), ROWZ("f_x_w4_t0b2", 0, 8, 32, 0, 0, 2), ROWZ("f_x_w4_t0b3", 0, 8, 32, 0, 0, 3),
    ROWZ("f_x_w4_t2b2", 0, 8, 32, 0, 2, 2), ROWZ("f_c_w4_t0b0", 3, 8, 32, 0, 0, 0), ROWZ("f_c_w4_t1b0", 3, 8, 32, 0, 1, 0), ROWZ("f_c_w4_t2b0", 3, 8, 32, 0, 2, 0), ROWZ("f_c_w4_t3b0", 3, 8, 32, 0, 3, 0), ROWZ("f_c_w4_t0b1", 3, 8, 32, 0, 0, 1),
    ROWZ("f_c_w4_t0b2", 3, 8, 32, 0, 0, 2), ROWZ("f_c_w4_t0b3", 3, 8, 32, 0, 0, 3), ROWZ("f_c_w4_t2b2", 3, 8, 32, 0, 2, 2), ROWZ("f_x_w1_t0b0", 0, 8, 8, 0, 0, 0), ROWZ("f_y_w4_t0b0", 1, 8, 32, 0, 0, 0), ROWZ("f_y_w4_t2b0", 1, 8, 32, 0, 2, 0),
    ROWZ("f_y_w4_t0b2", 1, 8, 32, 0, 0, 2), ROWZ("f_b_w4_t0b0", 2, 8, 32, 0, 0, 0), ROWZ("f_b_w4_t2b0", 2, 8, 32, 0, 2, 0), ROWZ("f_b_w4_t0b2", 2, 8, 32, 0, 0, 2), ROWY("u_s_h08_w4_p0", 4, 8, 4, 0, 0, 0), ROWY("u_s_h08_w4_p2", 4, 8, 4, 2, 0, 0),
    ROWY("u_x_h08_w4_p0", 0, 8, 4, 0, 0, 0), ROWY("u_x_h08_w4_p2", 0, 8, 4, 2, 0, 0), ROWY("u_c_h08_w4_p0", 3, 8, 4, 0, 0, 0), ROWY("u_c_h08_w4_p2", 3, 8, 4, 2, 0, 0), ROWG("r_x", 0, 0), ROWG("r_x0", 0, 1),
    ROWG("r_y", 1, 1), ROWG("r_b", 2, 2), ROWG("r_c", 3, 3), ROWG("r_s_x", 4, 0), ROWG("r_s_b", 4, 2), ROWG("r_s_c", 4, 3),
    ROWYD("d_s_w1", 4, 8, 8), ROWYD("d_s_w4", 4, 8, 32), ROWYD("d_s_h30_w4", 4, 30, 32), ROWYD("d_x_w4", 0, 8, 32), ROWYD("d_y_w4", 1, 8, 32), ROWYD("d_b_w4", 2, 8, 32),
    ROWYD("d_c_w4", 3, 8, 32), ROWGD("dr_x", 0, 0), ROWGD("dr_y", 1, 1), ROWGD("dr_b", 2, 2), ROWGD("dr_c", 3, 3), ROWGD("dr_s_x", 4, 0),
    ROWGD("dr_s_b", 4, 2), ROWGD("dr_s_c", 4, 3) };
static const char *const no_frozen[] = { NO_FROZEN };   /* dumps whose list does not fit into the FIFO in one pass */

#define VAR_PHASE(v) (vivars[v].on ? 1 : 0)   /* v88: the VI-off rows of every dump first, then the rows with the game's VI (was a table of the v87 rows) */
#define Q_MAX 24000
#define SD_MAX 512
#define F_STEP 128
#define F_MAX 2304
#define PC_MAX 12000
static uint16_t pc_n[PC_MAX];        /* v71: rounds of the loop since the change before */
static uint32_t pc_w[PC_MAX];        /* v56: every change of DPC_CURRENT: ticks since the one before << 16 | words */
static uint16_t f_w[F_MAX];        /* v55: ticks the pointer took for every F_STEP bytes of the list */
static uint32_t sd_t[SD_MAX], sd_d[SD_MAX], sd_c[SD_MAX];   /* v51: the pointer's stands of 2000 ticks and more: begin, length, bytes fetched */
static uint32_t q_w[Q_MAX];      /* one word an entry: ticks since the entry before (12 bits) | bytes handed over since / 8 (10 bits) | bytes fetched since / 8 (10 bits) */
static int runs_of(const vivar_t *v) { return v->load == L_PROF ? (int)v->stride : RUNS; }
/* the histogram of one run (16-bit counters, 4 KiB: stays in the data cache) and the sum over the runs of a condition */
static uint16_t prof_run[2048] __attribute__((aligned(16)));
static uint32_t prof_sum[2048], prof_n, prof_busy, prof_full, prof_io;
#define END_MAX 640
static uint32_t end_t[END_MAX], end_v[END_MAX], end_n, end_last;   /* _end: COP0 Count and DP_END at each change */
static void prof_flush(void) { for (int i = 0; i < 2048; i++) { prof_sum[i] += prof_run[i]; prof_run[i] = 0; } }
/* the tables: at 0x400000 + 0x40000 x dump (read through the cache) */
static uint32_t trace_entries[8];
static const uint32_t *cur_trace;
static int __attribute__((unused)) load_trace(const char *name, int i)
{
    char path[64]; snprintf(path, sizeof path, "rom:/%s.cpu", name);
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz > 0x40000) { fclose(f); return 0; }
    static uint8_t buf[4096];
    volatile uint8_t *dst = (volatile uint8_t *)(0xA0400000u + (uint32_t)i * 0x40000u);
    for (long o = 0; o < sz; ) { size_t n = fread(buf, 1, sizeof buf, f); if (!n) break; for (size_t k = 0; k < n; k++) dst[o + k] = buf[k]; o += n; }
    fclose(f);
    trace_entries[i] = (uint32_t)sz / 8 - 1;
    return 1;
}
/* rdp_timing's data load: 4096 lines of 16 bytes in 64 KiB at 0x440000, each holding the address of the next in a
   scattered order */
/* v36: 'lines' = 4096 (64 KiB at 0x440000, as rdp_timing) or 65536 (the whole megabyte 4, each step 40501 lines on) */
static uint32_t *chase_start;
static void build_chase4(uint32_t lines)
{
    uint32_t base = lines == 4096 ? 0x00440000u : 0x00400000u, mul = lines == 4096 ? 1061 : 40501;
    volatile uint32_t *u = (volatile uint32_t *)(0xA0000000u + base);
    for (uint32_t i = 0; i < lines; i++) { uint32_t next = (i * mul + 1) & (lines - 1); u[i * 4] = 0x80000000u + base + next * 16; }
    data_cache_hit_invalidate((void *)(0x80000000u + base), lines * 16);
    chase_start = (uint32_t *)(0x80000000u + base);
}
/* v36: instruction lines of megabyte 4 in a scattered order (each jumps 1061 lines on, a return every 64 lines) */
static uint32_t rand_entry[512];
static void build_irand(void)
{
    volatile uint32_t *u = (volatile uint32_t *)0xA0400000;
    uint32_t cur = 0;
    for (uint32_t k = 0; k < 32768; k++)
    {
        uint32_t next = (cur * 1061 + 1) & 32767;
        if (k % 64 == 0) rand_entry[k / 64] = 0x80400000u + cur * 32;
        u[cur * 8] = (k % 64 == 63) ? 0x03E00008u : (0x08000000u | (((0x80400000u + next * 32) & 0x0FFFFFFFu) >> 2));
        u[cur * 8 + 1] = 0;
        cur = next;
    }
    for (uint32_t a = 0x80000000u; a < 0x80004000u; a += 32) __asm__ volatile ("cache 0x00, 0(%0)" : : "r"(a));
}
/* megabyte 4 whole, or the upper half of megabyte 5 */
static uint32_t reg_base(int place) { return place == 5 ? 0x00580000u : place == P_LO4 ? 0x00400000u : ((uint32_t)place << 20); }
static uint32_t reg_size(int place) { return place == 5 || place == P_LO4 ? 0x00080000u : 0x00100000u; }
/* the generated code: a line every 'stride' bytes, each jumping to the next, a return in every 'block'-th */
static void build_chain(int place, uint32_t stride, uint32_t block)
{
    uint32_t base = reg_base(place), size = reg_size(place), lines = size / stride;
    volatile uint32_t *u = (volatile uint32_t *)(0xA0000000u + base);
    for (uint32_t j = 0; j < lines; j++)
    {
        uint32_t next = 0x80000000u + base + ((j + 1) % lines) * stride;
        u[j * stride / 4] = (j % block == block - 1 || j == lines - 1) ? 0x03E00008u : (0x08000000u | ((next & 0x0FFFFFFFu) >> 2));   /* jr ra / j next */
        u[j * stride / 4 + 1] = 0;
    }
    for (uint32_t a = 0x80000000u; a < 0x80004000u; a += 32) __asm__ volatile ("cache 0x00, 0(%0)" : : "r"(a));   /* Index_Invalidate_I: nothing of an earlier chain stays in the cache */
}
/* the load: until the interrupt shows in the Cause register. No bus access but the load itself. Returns the Count at
   the end, *count = rounds (an instruction round = 'block' fills; an _alt round = one instruction and one data fill) */
static int load_timeout;
/* v72: every triangle (0x08 to 0x0F) and rectangle (0x24, 0x25, 0x36) of the list in [start, end) becomes No_Op words.
   v74: only the kinds in 'what' (RM_BIG = triangles of more than 8 lines, RM_SMALL = the others, RM_RECT).
   Returns the number of commands turned. The RDP is frozen and has read nothing of the list yet. */
/* v80: and the loads (RM_LOAD: Load_Tlut, Load_Block, Load_Tile), the syncs (RM_SYNC: Sync_Load, Sync_Pipe, Sync_Tile)
   and every other command but Sync_Full (RM_STATE). list_words[] = the words of the list by kind before the filter:
   large triangles, small triangles, texture rectangles, fill rectangles, loads, syncs, other commands, No_Op, Sync_Full;
   [9] = the words turned into No_Op */
static uint32_t fill_idx[3], tri_class[10], tri_mode[40];
static uint32_t prefix_cut, draw_total = 0xFFFFFFFFu, pfx_kept[7];   /* v89 */
#define REST_WARM 78125u      /* v95: 0.1 field */
#define REST_TICKS 781250u    /* v95: one field */
static uint32_t rest_ticks, rest_rounds, rest_psum, psum_sp, psum_dp;
static uint32_t list_words[16];   /* v81: [10..14] = the words of Set_Other_Modes, Set_Combine, Set_Tile, Set_Tile_Size, Set_Texture_Image */
static uint32_t nodraw_filter(uint32_t start, uint32_t end, uint32_t what)
{
    for (int k = 0; k < 16; k++) list_words[k] = 0;
    for (int k = 0; k < 10; k++) tri_class[k] = 0;
    for (int k = 0; k < 40; k++) tri_mode[k] = 0;
    int tmode = 3;   /* v88: the mode of the triangles from here on */
    uint32_t draw_idx = 0;   /* v89 */
    uint32_t omode = 0, ohi = 0; syn_n = 0;   /* v104; v106: the upper word of the Set_Other_Modes in force */
    for (int k = 0; k < 7; k++) pfx_kept[k] = 0;
    static const uint8_t tri_words[8] = { 4, 6, 12, 14, 12, 14, 20, 22 };
    volatile uint32_t *w = (volatile uint32_t *)(0xA0000000u | start);
    uint32_t n = (end - start) / 8, turned = 0;
    for (uint32_t i = 0; i < n; )
    {
        uint32_t code = (w[i * 2] >> 24) & 0x3F, len = 1; int turn = 0;
        if (code >= 0x08 && code <= 0x0F)
        {
            int32_t yl = (int32_t)(w[i * 2] << 18) >> 18, yh = (int32_t)(w[i * 2 + 1] << 18) >> 18;   /* s11.2 */
            len = tri_words[code - 8];
            turn = ((yl - yh) >> 2) > 8 ? (what & RM_BIG) != 0 : (what & RM_SMALL) != 0;
            {   /* v87: classes by height in lines: up to 2, 3 to 4, 5 to 8, 9 to 16, more. With any TC bit set only those classes stay */
                int lines = (yl - yh) >> 2, k = lines <= 2 ? 0 : lines <= 4 ? 1 : lines <= 8 ? 2 : lines <= 16 ? 3 : 4;
                tri_class[k]++; tri_class[5 + k] += len;
                tri_mode[tmode * 5 + k]++; tri_mode[20 + tmode * 5 + k] += len;
                if (what & TC_ANY) turn = !((what & TC(k)) && (!(what & TM_ANY) || (what & TM(tmode))));
            }
            if (what & PFX) { turn = draw_idx >= prefix_cut; if (!turn) { pfx_kept[tmode]++; pfx_kept[6] += len; } }   /* v89 */
            if (what & SYN)   /* v104 */
            {
                uint32_t b = omode & 0x70, kind = b == 0x00 ? 0 : b == 0x40 ? 1 : b == 0x50 ? 2 : b == 0x30 ? 3 : 4;
                uint32_t sw = syn_par & 0xFF, sh = (syn_par >> 8) & 0xFF;
                turn = 1;
                uint32_t want = (syn_par >> 16) & 0xF, shape = (syn_par >> 25) & 3;
                uint32_t src = want == 4 ? (shape == 3 ? (syn_par >> 27) & 3 : 0) : want;   /* v107: the kind of the frame's triangles that is used */
                if (sw && kind == src && shape == 3 && (src != 0 || (ohi == 0xEF082CAFu) != (want == 0 && ((syn_par >> 27) & 3) == 1)) && (code == 0x0E || code == 0x0F))
                {   /* v107: the triangle as it is; in the third part's mode without its texture and depth words */
                    if (want == 4) { w[i * 2] = 0xCC000000u | (w[i * 2] & 0x00FFFFFFu); for (uint32_t k2 = 12; k2 < len; k2++) { w[(i + k2) * 2] = 0; w[(i + k2) * 2 + 1] = 0; } }
                    syn_n++; turn = 0;
                }
                else if (sw && shape != 3 && kind == src && (want != 4 || ohi == 0xEF082CAFu) && (code == 0x0E || code == 0x0F))   /* v106: kind 4 without the frame's first 18 triangles (another mode word; the model reads the commands in front of them before the list is rewritten) */
                {
                    uint32_t per = 40 * (336 / (sh + 3)), k = syn_n++ % per, x0 = 16 + (k % 40) * 15, y0 = 72 + (k / 40) * (sh + 3);   /* the frame's scissor leaves lines 60 to 420 or so */
                    uint32_t sl = (syn_par & 0x1000000u) ? 0x5EB8u : 0, xl = (x0 << 16) + ((syn_par >> 20) & 7) * 0x2000u, xr = xl + sw * 0x2000u;   /* v105: eighths of a pixel */
                    uint32_t yq = y0 * 4 + (shape == 2 ? 2 : 0) + ((syn_par >> 27) & 3), yb = y0 * 4 + (shape == 2 ? 2 : 0) + sh * 4 + ((syn_par >> 29) & 3), grow = shape ? (sw * 0x2000u) / sh : 0;   /* v106: a triangle widens by 'grow' a line from its apex */
                    uint32_t head = want == 4 ? 0xCC000000u : (w[i * 2] & 0xFF000000u), words = want == 4 ? 12 : len;
                    w[i * 2] = head | (w[i * 2] & 0x003F0000u) | 0x00800000u | yb;   /* the command; level and tile as they were; left major; YL */
                    w[i * 2 + 1] = (yb << 16) | yq;                             /* YM = YL, YH */
                    w[i * 2 + 2] = shape ? xl : xr; w[i * 2 + 3] = shape ? grow : sl;       /* XL, DxLDy */
                    w[i * 2 + 4] = xl; w[i * 2 + 5] = sl;                                 /* XH, DxHDy */
                    w[i * 2 + 6] = shape ? xl : xr; w[i * 2 + 7] = shape ? grow : sl;       /* XM, DxMDy */
                    for (uint32_t k2 = 4; k2 < len; k2++) { w[(i + k2) * 2] = 0; w[(i + k2) * 2 + 1] = 0; }
                    w[(i + 4) * 2] = 0x00800080u; w[(i + 4) * 2 + 1] = 0x008000FFu;         /* red, green, blue, alpha */
                    if (words > 12) w[(i + 12) * 2 + 1] = 0x7FFF0000u;                    /* S = T = 0, W */
                    if (words > 20) w[(i + 20) * 2] = 0x00100000u;                        /* depth: nearer than the cleared buffer */
                    turn = 0;
                }
            }
            draw_idx++;
        }
        else if (code == 0x24 || code == 0x25) { len = 2; turn = (what & RM_RECT) != 0 && !(what & KEEP_TEX); if (what & PFX) { turn = draw_idx >= prefix_cut; if (!turn) pfx_kept[4]++; } draw_idx++; }   /* v85, v89 */
        else if (code == 0x36) { turn = (what & RM_RECT) != 0 && !(what & KEEP_FILL); if (what & PFX) { turn = draw_idx >= prefix_cut; if (!turn) pfx_kept[5]++; } draw_idx++; }
        else if (code == 0x30 || code == 0x33 || code == 0x34) turn = (what & RM_LOAD) != 0;
        else if (code >= 0x26 && code <= 0x28) turn = (what & RM_SYNC) != 0;
        else if (code != 0x00 && code != 0x29) turn = (what & RM_STATE) != 0 && code != (what & 0xFF);   /* v81: the low byte = one command code that stays */
        if (code == 0x2F) { omode = w[i * 2 + 1]; ohi = w[i * 2]; }   /* v104 */
        if ((what & SYN) && ((syn_par >> 16) & 0xF) == 4)   /* v106: the third part's mode for every 1-cycle command of the list */
        {
            if (code == 0x2F && ((w[i * 2] >> 20) & 3) == 0) { w[i * 2] = 0xEF082CAFu; w[i * 2 + 1] = 0x00504240u; }
            if (code == 0x3C) { w[i * 2] = 0xFC11FE23u; w[i * 2 + 1] = 0xFFFFF7FBu; }
        }
        if (code == 0x2F) { uint32_t b = w[i * 2 + 1] & 0x70; tmode = b == 0x70 ? 0 : b == 0x50 ? 1 : b == 0x30 ? 2 : 3; }   /* v88: Z_COMPARE 0x10, Z_UPDATE 0x20, IMAGE_READ 0x40 */
        {
            int cls = code >= 0x08 && code <= 0x0F ? (((int32_t)(w[i * 2] << 18) >> 18) - ((int32_t)(w[i * 2 + 1] << 18) >> 18)) >> 2 > 8 ? 0 : 1
                    : code == 0x24 || code == 0x25 ? 2 : code == 0x36 ? 3 : code == 0x30 || code == 0x33 || code == 0x34 ? 4
                    : code >= 0x26 && code <= 0x28 ? 5 : code == 0x00 ? 7 : code == 0x29 ? 8 : 6;
            list_words[cls] += len; if (turn) list_words[9] += len;
            if (code == 0x2F) list_words[10]++; else if (code == 0x3C) list_words[11]++; else if (code == 0x35) list_words[12]++; else if (code == 0x32) list_words[13]++; else if (code == 0x3D) list_words[14]++;
        }
        if (turn)
        {
            for (uint32_t k = 0; k < len && i + k < n; k++) { w[(i + k) * 2] = 0; w[(i + k) * 2 + 1] = 0; }
            turned++;
        }
        i += len;
    }
    if ((what & SYN) && (syn_par & SYN_DENSE))   /* v107: the No_Ops first, then every command that is not No_Op in its order; the last Sync_Full stays where it is */
    {
        uint32_t wq = 0, last = n;
        for (uint32_t i = 0; i < n; )
        {
            uint32_t code = (w[i * 2] >> 24) & 0x3F, len = code >= 0x08 && code <= 0x0F ? tri_words[code - 8] : code == 0x24 || code == 0x25 ? 2 : 1;
            if (code == 0x29) last = i;
            i += len;
        }
        for (uint32_t i = 0; i < last; )
        {
            uint32_t code = (w[i * 2] >> 24) & 0x3F, len = code >= 0x08 && code <= 0x0F ? tri_words[code - 8] : code == 0x24 || code == 0x25 ? 2 : 1;
            if (code != 0x00)
            {
                if (wq != i) for (uint32_t k = 0; k < len && i + k < last; k++) { w[(wq + k) * 2] = w[(i + k) * 2]; w[(wq + k) * 2 + 1] = w[(i + k) * 2 + 1]; }
                wq += len;
            }
            i += len;
        }
        /* the commands now stand at the front; all but the first 30 words (which the frozen RDP already holds, v83) move
           to the end of the list, in front of the Sync_Full, and the No_Ops come first: nothing is drawn beside them */
        uint32_t first = 30, cnt = wq > first ? wq - first : 0, dst = last - cnt;
        if (cnt && dst > first) for (uint32_t k = cnt; k-- > 0; ) { w[(dst + k) * 2] = w[(first + k) * 2]; w[(dst + k) * 2 + 1] = w[(first + k) * 2 + 1]; }
        for (uint32_t i = first; i < dst; i++) { w[i * 2] = 0; w[i * 2 + 1] = 0; }
        syn_dense_words = cnt;
    }
    /* v83: bits 8 to 15 of 'what': 1 = nothing stays but the head of the list (through its second fill rectangle: the
       two clears and their state) and the Sync_Full; 2 = the head and the tail (from behind the last triangle, texture
       rectangle or load before the third fill rectangle to the Sync_Full: the fill rectangles that end the list, with
       their state); 3 = the head, and the tail moved right behind it. Everything else is No_Op words.
       fill_idx[] = head, start of the tail, words of the tail (0 = the list has no such tail) */
    draw_total = draw_idx;   /* v89 */
    uint32_t fm = (what & TC_ANY) ? 0 : (what >> 8) & 0xFF;   /* v88: the bits are the mode with a TC bit */
    fill_idx[0] = fill_idx[1] = fill_idx[2] = 0;
    if (fm)
    {
        uint32_t head = 0, tail0 = 0, fills = 0, last_draw_end = 0, third = 0;
        for (uint32_t i = 0; i < n; )
        {
            uint32_t code = (w[i * 2] >> 24) & 0x3F, len = 1;
            if (code >= 0x08 && code <= 0x0F) len = tri_words[code - 8]; else if (code == 0x24 || code == 0x25) len = 2;
            if (code == 0x36) { fills++; if (fills == 2) head = i + 1; if (fills == 3) { third = i; tail0 = last_draw_end; } }
            if ((code >= 0x08 && code <= 0x0F) || code == 0x24 || code == 0x25 || code == 0x30 || code == 0x33 || code == 0x34) last_draw_end = i + len;
            i += len;
        }
        static uint32_t tailbuf[2 * 512];
        uint32_t tl = (third && tail0 >= head && n - 1 > tail0) ? n - 1 - tail0 : 0;
        if (!head || tl > 512) tl = 0;
        if (head)
        {
            for (uint32_t k = 0; k < tl * 2; k++) tailbuf[k] = w[tail0 * 2 + k];
            for (uint32_t i = head; i < n - 1; i++) if (!(fm == 2 && tl && i >= tail0)) { w[i * 2] = 0; w[i * 2 + 1] = 0; }
            if (fm == 3 && tl && head + tl < n - 1) for (uint32_t k = 0; k < tl * 2; k++) w[head * 2 + k] = tailbuf[k];
        }
        fill_idx[0] = head; fill_idx[1] = tail0; fill_idx[2] = tl;
    }
    return turned;
}
static uint32_t nodraw_count, sp_at_dp;
/* v77: the task's transfers 'copies' times over (TAB_REAL addresses), ended by zero words through a spare chunk */
/* v91: scale = the pauses between the transfers times this (a pause = 19 RSP cycles + 3 a delay iteration);
   fifo0 = the task's output writes go to the game's own FIFO (megabyte 0: 0x0FDF80, 8 KiB) instead of megabyte 5 */
static uint32_t build_table_rep(const dump_t *d, int copies, uint32_t scale, int fifo0)
{
    uint32_t n = 0;
    if (scale < 1) scale = 1;
    if (!d->tab) { for (uint32_t i = 0; i < 2 * TAB_CHUNK / 4; i++) tab_work[i] = 0; return 0; }
    for (int c = 0; c < copies; c++)
        for (uint32_t i = 0; i < d->tab_bytes / 4; i += 2)
        {
            uint32_t a = d->tab[i], l = d->tab[i + 1];
            if (!a) break;
            if ((a & 0x80000000) && ((a & 0xFFFFFF) >> 20) == 5)
            {
                uint32_t off = ((a & 0xFFFFFF) - 0x500000) & 0x1FFF, len = (l >> 16) + 1;
                if (off + len > 0x2000) off = 0;
                a = fifo0 ? (a & 0xFF000000) | (0x0FDF80 + off) : (a & 0xFF000000) | ((a & 0xFFFFFF) + 0x80000);
            }
            if (scale > 1 && !(a & 0x40000000))
            {
                uint32_t it = (l & 0xFFFF) * scale + (scale - 1) * 6;
                l = (l & 0xFFFF0000) | (it > 0xFFFF ? 0xFFFF : it);
            }
            if (n * 4 + 8 + 2 * TAB_CHUNK > TAB_WORK_BYTES) break;
            tab_work[n] = a; tab_work[n + 1] = l; n += 2;
        }
    uint32_t end = (n * 4 + 8 + TAB_CHUNK - 1) / TAB_CHUNK * TAB_CHUNK + TAB_CHUNK;
    if (end > TAB_WORK_BYTES) end = TAB_WORK_BYTES;
    for (uint32_t i = n; i < end / 4; i++) tab_work[i] = 0;
    return n / 2;
}
/* v97: one cycle a round. The round of load_wait without a load takes 23 CPU cycles on the console and 22 in the model
   (v95, v96: 11.50 against 11.00 ticks, with and without pauses, VI on and off). Its 20 instructions hold three places
   where an instruction uses the result of the one before (mfc0 Cause -> and, mfc0 Count -> subu, lw -> jr). Here its
   pieces run alone in a counted loop (addiu, bnez, nop: 3 cycles a round), LT_N rounds each, timed with Count, the RCP
   at rest. Printed: CPU cycles a round x 1000, in this order:
     0 the empty loop                      1 mfc0 Cause; and        2 mfc0 Cause; nop; and
     3 mfc0 Count; subu                    4 mfc0 Count; nop; subu  5 lw; jr; nop
     6 lw; nop; jr; nop                    7 jr; nop (register set before the loop)
     8 bnezl taken; nop                    9 beqzl not taken; nop   10 bnez not taken; nop
     11 lw; addu (uses the load)           12 the round of load_wait itself (20 instructions) */
#define LT_N 100000
#define LT_HEAD ".set push\n.set noreorder\n.set noat\n move $10,$0\n li $12,1\n"
#define LT_TAIL " addiu %0,%0,-1\n bnez %0,1b\n nop\n9:\n.set pop"
#define LT_RUN(k, body) { uint32_t n = LT_N; uint32_t t0 = C0_COUNT(); __asm__ volatile (LT_HEAD body LT_TAIL : "+r"(n) : "r"(sp) : "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15", "$24", "$25", "memory"); lt[k] = C0_COUNT() - t0; }
static void __attribute__((noinline)) loop_test(void)
{
    static uint32_t slot[4];
    uint32_t *sp = slot, lt[13];
    for (int pass = 0; pass < 2; pass++)
    {
        LT_RUN(0, "1:\n")
        LT_RUN(1, "1: mfc0 $9,$13\n and $9,$9,$10\n")
        LT_RUN(2, "1: mfc0 $9,$13\n nop\n and $9,$9,$10\n")
        LT_RUN(3, "1: mfc0 $9,$9\n subu $9,$9,$10\n")
        LT_RUN(4, "1: mfc0 $9,$9\n nop\n subu $9,$9,$10\n")
        LT_RUN(5, " la $9,2f\n sw $9,0(%1)\n1: lw $9,0(%1)\n jr $9\n nop\n2:\n")
        LT_RUN(6, " la $9,2f\n sw $9,0(%1)\n1: lw $9,0(%1)\n nop\n jr $9\n nop\n2:\n")
        LT_RUN(7, " la $11,2f\n1: jr $11\n nop\n2:\n")
        LT_RUN(8, "1: bnezl $12,2f\n nop\n2:\n")
        LT_RUN(9, "1: beqzl $12,2f\n nop\n2:\n")
        LT_RUN(10, "1: bnez $10,9f\n nop\n")
        LT_RUN(11, " sw $0,0(%1)\n1: lw $9,0(%1)\n addu $9,$9,$10\n")
        LT_RUN(12, " la $9,2f\n sw $9,0(%1)\n move $14,$0\n move $15,$0\n move $24,$0\n"
                   "1: mfc0 $9,$13\n and $9,$9,$10\n addu $14,$14,$10\n bnez $9,9f\n addu $15,$15,$10\n"
                   " mfc0 $9,$9\n subu $9,$9,$10\n sltu $9,$10,$9\n bnezl $9,3f\n sltiu $9,$10,10\n nop\n"
                   "3: beqz $9,9f\n sll $9,$10,2\n addu $9,%1,$9\n lw $9,0($9)\n jr $9\n nop\n"
                   "2: or $9,$10,$10\n nop\n bnez $9,9f\n addiu $24,$24,1\n")
    }
    tprintf("# v97 loop test: %d rounds; CPU cycles a round x 1000:", LT_N);
    for (int k = 0; k < 13; k++) tprintf(" %lu", (unsigned long)((uint64_t)lt[k] * 2000 / LT_N));
    tprintf("\n");
}
static uint32_t load_psum;   /* v96: the pause rounds of the last load_wait */
static uint32_t __attribute__((noinline)) load_wait(const vivar_t *v, int loaded, uint32_t *count, uint32_t cause_mask)
{
    uint32_t n = 0, acc = 0;
    uint32_t *cp = chase_start;
    int kind = loaded ? v->load : L_NONE;
    uint32_t jit = loaded ? v->gap & 0xFFFF : 0, fix = loaded ? v->gap >> 16 : 0, seed = 12345;   /* v95: gap >> 16 = a pause of a fixed length, also without a load */
    if (v->reg & (SYN | PFX)) jit = fix = 0;   /* v107: these rows keep their own parameters in 'gap'. Up to v106 the wait took its pauses from them:
                                                  the DP interrupt of a v104 to v106 row was seen up to (gap >> 16) rounds late, or, where that
                                                  is 0 (kind x on whole pixels, s_none), up to (gap & 0xFFFF) rounds: 11520 ticks for s_none */
    const uint32_t *tp = cur_trace; uint32_t done = 0;
    uint32_t pn = 0, pbusy = 0, pfull = 0, pio = 0; int with_pc = v->block == PR_PC;
    uint32_t base = 0x80000000u + reg_base(v->place), mask = reg_size(v->place) - 1, stride = v->stride, step = v->stride * v->block;
    uint32_t base2 = 0x80000000u + reg_base(v->place2), mask2 = (reg_size(v->place2) - 1) & ~15u;
    uint32_t tstart = C0_COUNT();
    for (;;)
    {
        if (C0_CAUSE() & cause_mask) break;                /* v95: 0x400 = the RCP's interrupt, 0x8000 = Count has reached Compare */
        if ((uint32_t)(C0_COUNT() - tstart) > 6u * 46875000u) { load_timeout = 1; break; }   /* v35: 6 s without the interrupt */
        if (kind == L_DATA) acc += *(volatile uint32_t *)(base + ((n * stride) & mask & ~15u));
        else if (kind == L_INSTR) ((void (*)(void))(base + ((n * step) & mask)))();
        else if (kind == L_CHASE) cp = (uint32_t *)(uintptr_t)*(volatile uint32_t *)cp;
        else if (kind == L_IRAND) ((void (*)(void))rand_entry[n & 511])();
        else if (kind == L_STORE) *(volatile uint32_t *)(base + ((n * stride) & mask & ~15u)) = n;
        else if (kind == L_TRACE)
        {
            uint32_t t = tp[0], a = tp[1];
            if (!a) kind = L_NONE;                           /* the end of the table: from here on only the wait */
            else
            {
                if (v->block != TR_FAST) while ((uint32_t)(C0_COUNT() - tstart) < t && !(C0_CAUSE() & 0x400)) {}
                if (v->block != TR_WALK)
                {
                    uint32_t addr = 0x80000000u | (a & 0x007FFFF0u);
                    __asm__ volatile ("cache 0x11, 0(%0)" : : "r"(addr));      /* Hit_Invalidate_D: the line is not in the cache */
                    acc += *(volatile uint32_t *)addr;
                }
                tp += 2; done++;
            }
        }
        else if (kind == L_PROF)
        {
            uint32_t pc = with_pc ? REG(0xA4080000) : 0, st = REG(0xA4040010);     /* SP_PC, SP_STATUS */
            if (with_pc) prof_run[((st & 4) << 8) | ((pc >> 2) & 1023)]++;
            pn++; pbusy += (st >> 2) & 1; pfull += (st >> 3) & 1; pio += (st >> 4) & 1;
        }
        else if (kind == L_END)
        {
            uint32_t e = REG(0xA4100004) & 0xFFFFFF;                               /* DP_END */
            if (e != end_last) { end_last = e; if (end_n < END_MAX) { end_t[end_n] = C0_COUNT(); end_v[end_n] = e; end_n++; } }
        }
        else if (kind == L_ALT) { ((void (*)(void))(base + ((n * step) & mask)))(); acc += *(volatile uint32_t *)(base2 + ((n * 0x1010u) & mask2)); }
        n++;
        if (jit | fix)                                      /* v37: a pause of a pseudo-random length, no bus access; v95: or of a fixed length */
        {
            seed = seed * 1664525u + 1013904223u;
            for (uint32_t k = fix ? fix : (seed >> 16) & jit; k; k--) __asm__ volatile ("");
        }
    }
    uint32_t c = C0_COUNT();
    if (loaded && v->load == L_TRACE) n = done;         /* v38: entries of the table replayed */
    if (kind == L_PROF) { prof_n += pn; prof_busy += pbusy; prof_full += pfull; prof_io += pio; prof_flush(); }
    *count = n + (acc & 0);
    /* v96: the pause rounds of the n rounds, counted after the loop from the same sequence (a counter inside the loop
       changed the code so that, in one build, the round with an instruction fill took two more transfers) */
    if (fix) load_psum = n * fix;
    else { uint32_t sd = 12345, ps = 0; if (jit) for (uint32_t i = 0; i < n; i++) { sd = sd * 1664525u + 1013904223u; ps += (sd >> 16) & jit; } load_psum = ps; }
    return c;
}
static uint32_t __attribute__((noinline)) spin_wait(int kind, uint32_t reg, uint32_t *rounds)
{
    uint32_t t = C0_COUNT() + 7812, n = 0;               /* as the logger: 0.01 VI on the Count first (the status write takes effect a little later) */
    while ((int32_t)(C0_COUNT() - t) < 0) {}
    if (kind == SPIN_SP_GAME)
        __asm__ volatile (".set push\n.set noreorder\n1: lw $8, 0(%1)\n addiu %0, %0, 1\n andi $8, $8, 1\n beqz $8, 1b\n nop\n.set pop" : "+r"(n) : "r"(reg) : "$8");
    else if (kind == SPIN_CAUSE)
        __asm__ volatile (".set push\n.set noreorder\n1: mfc0 $9, $13\n addiu %0, %0, 1\n andi $9, $9, 0x400\n beqz $9, 1b\n nop\n.set pop" : "+r"(n) : : "$9");
    else
        __asm__ volatile (".set push\n.set noreorder\n1: lw $8, 0(%1)\n mfc0 $9, $13\n addiu %0, %0, 1\n andi $9, $9, 0x400\n beqz $9, 1b\n nop\n.set pop" : "+r"(n) : "r"(reg) : "$8", "$9");
    uint32_t c = C0_COUNT();
    *rounds = n;
    return c;
}
static const vivar_t *cur_var = &vivars[0];
static uint32_t vi_origin_of(const dump_t *d, int where)
{
    uint32_t own = d->vi[1] & 0xFFFFFF;                 /* Beetle Adventure Racing: frame buffers at 0x1DA800 and 0x200000, depth buffer at 0x3DA800 */
    switch (where)
    {
    case W_OWN:    return own;
    case W_COLOUR: return (own >> 20) == 2 ? 0x1DAA80 : 0x200280;
    case W_Z:      return 0x3DAA80;
    case W_MB5:    return 0x580280;
    case W_MB0:    return 0x040280;
    case W_MB4:    return 0x4C0280;
    default:       return PhysicalAddr(status_fb);
    }
}
/* the one switch-on: the console's timings with the game's CTRL / WIDTH / X_SCALE (the bus load of the VI depends on the
   AA mode, depth and line width), showing our status picture. Confirmed by the probe, taken inside the picture. */
static uint32_t vi_probe4(void)   /* v64: the same 4096 fills through a chain in megabyte 4 (0x440000) */
{
    build_chase4(4096);
    uint32_t *p = chase_start;
    uint32_t t = get_ticks();
    for (int i = 0; i < 256; i++) p = chase16(p);
    t = get_ticks() - t;
    data_cache_hit_invalidate((void *)0x80440000u, 65536);
    return t;
}
static uint32_t vi_probe_in_picture(void) { tt_vi_wait_line(100); return vi_probe(); }      /* 2.2 ms = 70 half-lines: 100 to 170 */
static int vi_probe_ok(uint32_t p) { return (uint64_t)p * 100 >= (uint64_t)probe_off * 102; }
static int vi_bring_up(const dump_t *d)                 /* attempts needed; 0 = not running */
{
    uint32_t r[14];
    memcpy(r, vi_console_regs, sizeof r); r[2] = d->vi[2]; r[12] = d->vi[12];
    for (int attempt = 1; attempt <= 5; attempt++)
    {
        if (attempt > 1)
        {
            /* it did not come up: off during the blanking, three fields of rest (attempt 4 on: libdragon sets the VI up and closes it again first) */
            tt_vi_wait_line(516); HW_VI_CTRL = 0; vi_running = 0;
            if (attempt >= 4) { enable_interrupts(); set_VI_interrupt(1, vi_console_regs[3]); display_init(RESOLUTION_320x240, DEPTH_16_BPP, 2, GAMMA_NONE, FILTERS_RESAMPLE); wait_ms(200); display_close(); set_VI_interrupt(0, 0); wait_ms(60); disable_interrupts(); }
            { uint32_t tw = get_ticks(); while ((uint32_t)(get_ticks() - tw) < 3 * 781250u) {} }
        }
        tt_vi_switch_on(r, PhysicalAddr(status_fb), d->vi[0]);
        { uint32_t tw = get_ticks(); while ((uint32_t)(get_ticks() - tw) < 2 * 781250u) {} }
        uint32_t p = vi_probe_in_picture();
        tprintf("# VI switch-on attempt %d: probe %lu (off %lu)\n", attempt, (unsigned long)p, (unsigned long)probe_off);
        vi_log_regs("registers after the switch-on");
        if (vi_probe_ok(p)) return attempt;
    }
    return 0;
}
/* the AI as the game runs it: 22047 Hz, 16-bit stereo, buffers of about 1472 bytes at 0x07EB10 / 0x07F590 / 0x080010 in turn */
static const uint32_t ai_bufs[3] = { 0x07EB10, 0x07F590, 0x080010 }; static int ai_next;
/* v30: 2944 bytes per buffer (4 VI for two), so that the AI plays through the longest row; the rate is what loads the bus */
static uint32_t ai_shift;   /* v34: 0, or the distance from the game's buffers to 0x4F0000 */
static void ai_feed(void) { if (!(HW_AI_STATUS & 0x80000000u)) { HW_AI_DRAM_ADDR = ai_bufs[ai_next] + ai_shift; HW_AI_LEN = 2944; ai_next = (ai_next + 1) % 2; } }
static int cur_ai;
static void ai_on(void)
{
    static const uint32_t vclk[3] = { 49656530, 48681812, 48628316 };       /* PAL, NTSC, MPAL */
    ai_shift = cur_ai == 4 ? 0x4F0000 - 0x07EB10 : 0;
    memset((void *)(0xA007EB10 + ai_shift), 0, 0x1B00);              /* silence (the dump holds the game's samples; the graphics task does not read them) */
    HW_AI_DACRATE = vclk[get_tv_type() % 3] / 22047 - 1;
    HW_AI_BITRATE = 15;
    HW_AI_CONTROL = 1;
    ai_next = 0; ai_feed(); ai_feed();
}
static void ai_off(void)
{
    uint32_t t0 = get_ticks();                          /* v26: let it play out what it has (at most 33 ms), then switch the DMA off */
    while ((HW_AI_STATUS & 0x40000000u) && (uint32_t)(get_ticks() - t0) < 46875000u / 4) {}
    HW_AI_CONTROL = 0;
    HW_AI_STATUS = 0;                                   /* acknowledge the AI interrupt */
}

/* ---- the measurement ------------------------------------------------------------------------------------ */
static int rdp_dead;
static const char *const mode_names[] = { "", "+bigfifo", "+bigfifo+frozen", "+replay", "+replay_neutral", "+replay_skip", "+rsp_spin", "+replay_dpend", "+replay_inplace", "+replay_pairref" };
#define EV_MAX 64
/* v78: the RSP halted by the CPU inside rsp_spin's empty loop (bnez / addiu), a short program put at IMEM 0 and SP_PC set
   to 0: does the RSP run the new program from its start, or does a branch that was under way at the halt still take
   place after the first new instruction? The program: 0x000 ori t5, zero, 1; sw t5, 8(zero); break; 0x010 to 0x0FC
   nops; 0x100 ori t5, zero, 2; sw t5, 12(zero); break. "clean" = DMEM 8 holds 1 and DMEM 12 holds 0; "branch taken" =
   DMEM 8 holds 0 and DMEM 12 holds 2 (the first instruction ran as a delay slot, then the old branch target). */
static void halt_test(void)
{
    static const uint32_t probe[] = { 0x340D0001, 0xAC0D0008, 0x0000000D, 0x00000000 };
    static const uint32_t probe2[] = { 0x340D0002, 0xAC0D000C, 0x0000000D, 0x00000000 };
    enum { N = 96 };
    static uint16_t pcs[N]; static uint8_t res[N];
    uint32_t spin_words = ((uint8_t *)rsp_spin.code_end - rsp_spin.code + 3) / 4;
    for (int i = 0; i < N; i++)
    {
        while (HW_SP_STATUS & 0x00C) {}
        HW_SP_STATUS = 0x080 | 0x002;
        for (uint32_t k = 0; k < spin_words; k++) HW_SP_IMEM[k] = ((uint32_t *)rsp_spin.code)[k];
        HW_SP_DMEM[0] = 0x7FFFFFFF; HW_SP_DMEM[1] = 0;
        HW_SP_PC = 0;
        HW_SP_STATUS = 0x001 | 0x004;
        for (volatile int k = 0; k < 50 + i; k++) {}
        HW_SP_STATUS = 0x002;
        while (!(HW_SP_STATUS & 0x001)) {}
        pcs[i] = HW_SP_PC & 0xFFF;
        for (uint32_t k = 0; k < 0x110 / 4; k++) HW_SP_IMEM[k] = k < 4 ? probe[k] : k >= 0x40 ? probe2[k - 0x40] : 0;
        HW_SP_DMEM[2] = 0; HW_SP_DMEM[3] = 0;
        HW_SP_PC = 0;
        HW_SP_STATUS = 0x001 | 0x004;
        uint32_t t = get_ticks();
        while (!(HW_SP_STATUS & 0x001) && (uint32_t)(get_ticks() - t) < 4687500u) {}
        if (!(HW_SP_STATUS & 0x001)) { HW_SP_STATUS = 0x002; while (!(HW_SP_STATUS & 0x001)) {} }
        uint32_t a = HW_SP_DMEM[2], b = HW_SP_DMEM[3];
        res[i] = a == 1 && b == 0 ? 0 : a == 0 && b == 2 ? 1 : 2;
        HW_SP_STATUS = 0x004 | 0x008;
    }
    tprintf("# v78 halt test: the RSP halted by the CPU inside an empty loop %d times, then a new program at 0 and SP_PC = 0. SP_PC read at the halt: clean / branch taken / other", N);
    for (int i = 0; i < N; i++)
    {
        int seen = 0; for (int j = 0; j < i; j++) if (pcs[j] == pcs[i]) seen = 1;
        if (seen) continue;
        int c[3] = { 0, 0, 0 }; for (int j = i; j < N; j++) if (pcs[j] == pcs[i]) c[res[j]]++;
        tprintf("; %03X: %d / %d / %d", pcs[i], c[0], c[1], c[2]);
    }
    tprintf("\n");
}

/* v83: a list of our own, n No_Op words and a Sync_Full at 0x500000, and the ticks from the write that starts it to
   the DP interrupt (MI_INTR polled; the DP interrupt masked). kind 0 = DPC_START, then DPC_END (the clock starts at the
   END write); kind 1 = the RDP frozen, START and END written, then the freeze taken off (the clock starts there), as
   the rows below start their lists. The VI is off. */
static uint32_t list_once(uint32_t n, int kind)
{
    volatile uint32_t *w = (volatile uint32_t *)0xA0500000u;
    for (uint32_t i = 0; i < n; i++) { w[i * 2] = 0; w[i * 2 + 1] = 0; }
    w[n * 2] = 0x29000000; w[n * 2 + 1] = 0;
    HW_DPC_STATUS = 0x001 | 0x004 | 0x010 | 0x3C0;
    HW_MI_MODE = MI_CLEAR_DP_INT;
    uint32_t t0;
    if (kind) { HW_DPC_STATUS = 0x008; HW_DPC_START = 0x00500000; HW_DPC_END = 0x00500000 + 8 * (n + 1); for (volatile int k = 0; k < 2000; k++) {} t0 = C0_COUNT(); HW_DPC_STATUS = 0x004; }
    else { HW_DPC_START = 0x00500000; t0 = C0_COUNT(); HW_DPC_END = 0x00500000 + 8 * (n + 1); }
    uint32_t t;
    do { t = C0_COUNT() - t0; } while (!(HW_MI_INTR & MI_INTR_DP) && t < 46875000u / 2);
    HW_MI_MODE = MI_CLEAR_DP_INT;
    for (volatile int k = 0; k < 20000; k++) {}
    return t;
}
/* v90: the same list (the RDP frozen, then the freeze taken off) read from each megabyte the program does not use.
   Run before the first dump is loaded: megabytes 0 to 3 are free then */
static uint32_t list_once_at(uint32_t base, uint32_t n)
{
    volatile uint32_t *w = (volatile uint32_t *)(0xA0000000u | base);
    for (uint32_t i = 0; i < n; i++) { w[i * 2] = 0; w[i * 2 + 1] = 0; }
    w[n * 2] = 0x29000000; w[n * 2 + 1] = 0;
    HW_DPC_STATUS = 0x001 | 0x004 | 0x010 | 0x3C0;
    HW_MI_MODE = MI_CLEAR_DP_INT;
    HW_DPC_STATUS = 0x008; HW_DPC_START = base; HW_DPC_END = base + 8 * (n + 1);
    for (volatile int k = 0; k < 2000; k++) {}
    uint32_t t0 = C0_COUNT(), t;
    HW_DPC_STATUS = 0x004;
    do { t = C0_COUNT() - t0; } while (!(HW_MI_INTR & MI_INTR_DP) && t < 46875000u / 2);
    HW_MI_MODE = MI_CLEAR_DP_INT;
    for (volatile int k = 0; k < 20000; k++) {}
    return t;
}
static void place_test(void)
{
    static const uint32_t bases[] = { 0x040000, 0x100000, 0x200000, 0x300000, 0x400000, 0x500000 };
    static const uint16_t ns[] = { 1024, 8240 };
    uint32_t mask = REG(0xA430000C);
    REG(0xA430000C) = 0x555;
    for (unsigned b = 0; b < sizeof bases / sizeof bases[0]; b++)
    {
        tprintf("# v90 place test, list at %06lX: No_Op words : ticks to the DP interrupt (three times)", (unsigned long)bases[b]);
        for (unsigned i = 0; i < sizeof ns / sizeof ns[0]; i++)
        {
            uint32_t x = list_once_at(bases[b], ns[i]), y = list_once_at(bases[b], ns[i]), z = list_once_at(bases[b], ns[i]);
            tprintf("; %u: %lu %lu %lu", ns[i], (unsigned long)x, (unsigned long)y, (unsigned long)z);
        }
        tprintf("\n");
    }
    HW_DPC_STATUS = 0x001 | 0x004 | 0x010 | 0x3C0;
    for (int i = 0; i < 6; i++) if (mask & (1u << i)) REG(0xA430000C) = 2u << (2 * i);
}
static void list_test(void)
{
    static const uint16_t ns[] = { 0, 1, 8, 29, 30, 31, 64, 256, 1024, 4096, 8240 };
    uint32_t mask = REG(0xA430000C);
    REG(0xA430000C) = 0x555;
    for (int kind = 0; kind < 2; kind++)
    {
        tprintf("# v83 list test, %s: No_Op words : ticks to the DP interrupt (three times)", kind ? "frozen, then the freeze taken off" : "DPC_START, DPC_END");
        for (unsigned i = 0; i < sizeof ns / sizeof ns[0]; i++)
        {
            uint32_t a = list_once(ns[i], kind), b = list_once(ns[i], kind), c = list_once(ns[i], kind);
            tprintf("; %u: %lu %lu %lu", ns[i], (unsigned long)a, (unsigned long)b, (unsigned long)c);
        }
        tprintf("\n");
    }
    HW_DPC_STATUS = 0x001 | 0x004 | 0x010 | 0x3C0;
    for (int i = 0; i < 6; i++) if (mask & (1u << i)) REG(0xA430000C) = 2u << (2 * i);
}

/* v90: the 1 MiB FIFO of modes 1 and up: megabyte 5, megabyte 4 (512 KiB), or the frame buffer the VI shows in the game (150 KiB) */
static uint32_t fifo_base, fifo_end;
static void fifo_place(const dump_t *d)
{
    uint32_t shown = (d->vi[1] & 0xFFFFFF) - 0x280;   /* Beetle Adventure Racing: the VI origin is 0x280 into the buffer */
    fifo_base = 0x00500000; fifo_end = 0x00600000;
    if ((d->task[10] & 0xFFFFFF) >= 0x600000) { fifo_base = d->task[10] & 0xFFFFFF; fifo_end = d->task[11]; return; }   /* v102: the demo's own buffer, the header as dumped (megabyte 5 is ours now) */
    if (cur_var->reg & (PFX | RS_REPLAY)) return;     /* v89's rows use the field for the cut, v91's replay rows for the pause scale */
    if (cur_var->gap == 4) { fifo_base = 0x00400000; fifo_end = 0x00480000; }
    if (cur_var->gap == 1 && (shown == 0x1DA800 || shown == 0x200000)) { fifo_base = shown; fifo_end = shown + 0x25800; }
}
static void run_task(const dump_t *d, int vi_on, int cpu, int run, int mode)
{
    restore(d);
    fifo_place(d);
    if (mode)
    {
        /* a 1 MiB output FIFO in the expansion memory: F3DEX2 never has to wait for the RDP to free space */
        HW_SP_DMEM[0xFC0 / 4 + 10] = fifo_base;               /* OSTask output_buff */
        HW_SP_DMEM[0xFC0 / 4 + 11] = fifo_end;                /* OSTask output_buff_size (the end address, as F3DEX2 uses it) */
        if (0 && mode >= 2 && (cur_var->reg & RM_ALL))   /* v87: off - the first clear (of the depth buffer) has to stay */
        {
            /* v85: a frozen RDP takes the first 30 words of what it is handed into its command buffer (v83), so a list
               rewritten afterwards keeps its first 30 words - in these lists the first screen clear. The task now
               starts from a display list of our own at 0x480000: 30 x G_RDPPIPESYNC, then a branch to the game's
               list. The 30 Sync_Pipe words are what the RDP holds; every command of the game's list is read from
               RDRAM after the filter has been over it. (Moving DPC_START does not do it: F3DEX2 writes DPC_START
               itself when DPC_END is not where its output begins.) */
            volatile uint32_t *dl = (volatile uint32_t *)0xA0480000u;
            for (int k = 0; k < 30; k++) { dl[k * 2] = 0xE7000000; dl[k * 2 + 1] = 0; }
            dl[60] = 0xDE010000; dl[61] = HW_SP_DMEM[0xFC0 / 4 + 12];     /* G_DL, branch: the task's own data_ptr */
            HW_SP_DMEM[0xFC0 / 4 + 12] = 0x00480000;
        }
        *(volatile uint32_t *)0xA05FFFF8 = 0x00600000;        /* in case the microcode reads the size through it */
    }
    uint32_t probe = 0; int attempts = 1;
    if (cur_var->on)
    {
        tt_vi_origin(vi_origin_of(d, cur_var->where));  /* v28: nothing but the origin changes; the VI is never switched off */
        probe = vi_probe_in_picture();
        if (!vi_probe_ok(probe))
        {
            static int logged;
            if (logged < 8) { logged++; tprintf("# VI probe %lu below 1.02 x %lu before %s %s run %d\n", (unsigned long)probe, (unsigned long)probe_off, d->name, cur_var->name, run); vi_log_regs("registers with the probe failing"); }
            attempts = 0;
        }
    }
    else probe = vi_probe();
    uint32_t vi_ctrl_rb = HW_VI_CTRL, vi_line_a = REG(HW_VI_BASE + 0x10), vi_org_rb = REG(HW_VI_BASE + 4);   /* what the VI says about itself after the probe */
    uint32_t vi_line_b = 0;
    /* RDP: idle, no leftover range (START = END = where the previous frame ended), counters cleared */
    HW_DPC_STATUS = 0x001 | 0x004 | 0x010 | 0x3C0;        /* clear xbus, clear freeze, clear flush, clear tmem/pipe/buf/clock counters */
    HW_DPC_START = mode ? fifo_base : d->dpc_current; HW_DPC_END = mode ? fifo_base : d->dpc_current;
    if (mode >= 2) HW_DPC_STATUS = 0x008;                  /* set freeze: the RDP does not fetch until the RSP is done */
    HW_MI_MODE = MI_CLEAR_DP_INT;
    HW_SP_STATUS = 0x008 | 0x004;                          /* clear SP interrupt, clear broke */
    HW_SP_PC = d->sp_pc;
    uint32_t *cp = chasebuf, loads = 0, trounds = 0;   /* v70: rounds of the tight loop */
    uint32_t t_dp2 = 0;   /* v82: the second DP interrupt */
    uint32_t t_sp = 0, t_dp = 0, dp_count = 0, status_at_sp = 0, t_rsp_alone = 0; int replaying = 0;
    /* v21: DPC_END (what the RSP has handed over) and DPC_CURRENT (what the RDP has fetched) followed through the FIFO's wraps */
    uint32_t buf_start = mode ? fifo_base : (d->task[10] & 0xFFFFFF);
    uint32_t last_end = mode ? fifo_base : (d->dpc_current & 0xFFFFFF), last_cur = last_end, wrap_end = last_end;
    uint32_t produced = 0, consumed = 0, flushes = 0, wraps = 0, t_first = 0, starved = 0, last_now = 0, next_sample = TR_PERIOD;
    static uint32_t tr_rsp[TR_MAX], tr_rdp[TR_MAX]; int ns = 0;
    static uint32_t ev_t[EV_MAX], ev_b[EV_MAX], ev_c[EV_MAX]; int ne = 0, in_st = 0; uint32_t st_t0 = 0;
    int nq = 0; uint32_t q_lp = 0, q_lc = 0, q_lt = 0;      /* v50 */
    int nsd = 0; uint32_t pc_t = 0;                         /* v51 */
    int nf = 0; uint32_t f_next = F_STEP, f_lt = 0;         /* v55 */
    uint32_t npc = 0, pc_first = 0;                         /* v56; v57: the pointer at the first read */
    cur_ai = cur_var->ai;
    sp_at_dp = 0; nodraw_count = 0; rest_rounds = 0; rest_psum = psum_sp = psum_dp = 0;
    if (cur_var->ai) ai_on();
    if (cur_var->line >= 0) tt_vi_wait_line(cur_var->line);  /* v27: the task starts on this half-line */
    vi_line_b = REG(HW_VI_BASE + 0x10);                    /* v28: VI_V_CURRENT at the go */
    uint32_t mi_mask = REG(0xA430000C), rounds = 0;
    if (cur_var->spin) { REG(0xA430000C) = 0x555; REG(0xA430000C) = 0x002; }   /* v29: only the SP interrupt reaches the CPU's Cause register */
    if (cur_var->load == L_END) { memset(end_t, 0, sizeof end_t); memset(end_v, 0, sizeof end_v); end_n = 0; end_last = REG(0xA4100004) & 0xFFFFFF; }   /* the arrays are in the data cache */
    uint32_t t0 = get_ticks();
    HW_SP_STATUS = cur_var->spin ? 0x101 : 0x001;          /* clear halt: go (v29, spin rows: and interrupt on break, as the game sets it) */
    uint32_t rounds2 = 0;
    if (cur_var->spin)
    {
        t_sp = (cur_var->spin == SPIN_SP_GAME ? spin_wait(SPIN_SP_GAME, cur_var->reg, &rounds) : load_wait(cur_var, mode == 0 || cur_var->load == L_PROF || cur_var->load == L_END, &rounds, 0x400)) - t0; psum_sp = load_psum; status_at_sp = HW_DPC_STATUS; loads = rounds;
        if (cur_var->load == L_END)
        {
            tprintf("F\t%s\t%s\tidle%s\t%d\t%lu", d->name, cur_var->name, mode_names[mode], run, (unsigned long)end_n);
            for (uint32_t i = 0; i < end_n; i++) tprintf("\t%lu:%06lX", (unsigned long)(end_t[i] - t0), (unsigned long)end_v[i]);
            tprintf("\n");
        }
        if (load_timeout) tprintf("# TIMEOUT: no SP interrupt within 6 s beside %s %s (run %d)\n", d->name, cur_var->name, run);   /* +bigfifo+frozen: the RSP's part without a load */
        if (mode == 2)
        {
            /* the RSP alone is done. The RDP alone, with the same load: from half-line 44 again, the AI refilled */
            HW_SP_STATUS = 0x008;
            REG(0xA430000C) = 0x555; REG(0xA430000C) = 0x800;      /* now only the DP interrupt reaches the Cause register */
            if (cur_var->ai) { ai_feed(); ai_feed(); }
            if (cur_var->dma)
            {
                /* v34: the RSP reads 64 bytes by DMA at a steady pace from the upper half of that megabyte, two rows on each time */
                uint32_t code_words = ((uint8_t *)rsp_dmaloop.code_end - rsp_dmaloop.code + 3) / 4;
                while (HW_SP_STATUS & 0x00C) {}
                HW_SP_STATUS = 0x080;                      /* no interrupt on break any more */
                for (uint32_t i = 0; i < code_words; i++) HW_SP_IMEM[i] = ((uint32_t *)rsp_dmaloop.code)[i];
                HW_SP_DMEM[0] = 0; HW_SP_DMEM[1] = 4112; HW_SP_DMEM[2] = 0x7FFF8; HW_SP_DMEM[3] = ((uint32_t)cur_var->dma << 20) + 0x80000; HW_SP_DMEM[4] = cur_var->gap;
                HW_SP_PC = 0;
            }
            prefix_cut = cur_var->gap;   /* v89 */
            syn_par = cur_var->gap;      /* v104 */
            nodraw_count = nodraw_filter(buf_start, HW_DPC_END & 0xFFFFFF, cur_var->reg & (RM_ALL | SYN | 0xFFFFFF));   /* v80: always, for the counts */   /* v72 */
            const int rs = (cur_var->reg & (RS_SPIN | RS_REPLAY)) != 0;
            sp_at_dp = 0;
            if (rs)
            {
                /* v77: the RSP busy beside the RDP alone */
                while (HW_SP_STATUS & 0x00C) {}
                HW_SP_STATUS = 0x080;                      /* no interrupt on break */
                if (cur_var->reg & RS_REPLAY)
                {
                    build_table_rep(d, 8, cur_var->gap & 0xFF, (cur_var->gap & 0x100) != 0);   /* as many copies as the 32 KiB hold; v91: pause scale, output to megabyte 0 */
                    HW_SP_DMEM[0xFFC / 4] = 0;
                    HW_SP_DMEM[0xFF4 / 4] = HW_DPC_END;
                    uint32_t code_words = ((uint8_t *)rsp_replay.code_end - rsp_replay.code + 3) / 4;
                    for (uint32_t i = 0; i < code_words; i++) HW_SP_IMEM[i] = ((uint32_t *)rsp_replay.code)[i];
                    for (uint32_t i = 0; i < TAB_CHUNK / 4; i++) HW_SP_DMEM[i] = tab_work[i];
                    HW_SP_DMEM[0xFF8 / 4] = PhysicalAddr(tab_work) + TAB_CHUNK;
                }
                else
                {
                    uint32_t code_words = ((uint8_t *)rsp_spin.code_end - rsp_spin.code + 3) / 4;
                    for (uint32_t i = 0; i < code_words; i++) HW_SP_IMEM[i] = ((uint32_t *)rsp_spin.code)[i];
                    HW_SP_DMEM[0] = 0;
                    HW_SP_DMEM[1] = 3;                     /* v78: the empty loop in blocks of 256 rounds until signal 7 is set */
                }
                HW_SP_PC = 0;
            }
            if (!cur_var->dma && !rs)
            {
                /* v95: the same loop with the RCP at rest (the RSP halted, the RDP frozen with its list complete, the VI
                   and the AI as in the RDP's part): one field long, ended by Count reaching Compare (Cause bit 15; the
                   timer interrupt is masked). REST_WARM ticks of the loop first, so that the caches hold what they hold
                   in a steady state */
                uint32_t rw = 0;
                if (cur_var->line >= 0) tt_vi_wait_line(cur_var->line);
                C0_WRITE_COMPARE(C0_COUNT() + REST_WARM); load_wait(cur_var, 1, &rw, 0x8000);
                uint32_t ta = C0_COUNT();
                C0_WRITE_COMPARE(ta + REST_TICKS); rest_ticks = load_wait(cur_var, 1, &rest_rounds, 0x8000) - ta; rest_psum = load_psum;
                C0_WRITE_COMPARE(C0_COUNT() - 16);          /* clears the timer interrupt; the next match is 91 s away */
                load_timeout = 0;
                if (cur_var->ai) { ai_feed(); ai_feed(); }
            }
            if (cur_var->line >= 0) tt_vi_wait_line(cur_var->line);
            if (cur_var->dma) HW_SP_STATUS = 0x001 | 0x004;   /* clear halt, clear broke */
            HW_DPC_STATUS = 0x3C0; HW_DPC_STATUS = 0x004; t0 = get_ticks();
            if (rs) HW_SP_STATUS = 0x001 | 0x004;             /* v77: the RSP goes with the RDP */
            t_dp = load_wait(cur_var, cur_var->load != L_PROF && cur_var->load != L_END, &rounds2, 0x400) - t0; psum_dp = load_psum;
            if (rs)
            {
                sp_at_dp = HW_SP_STATUS;
                /* v78: the microcode ends by its own break when it sees signal 7 (v77 halted it from here inside its
                   loop, and on the console the task of a later run then left its path after its first instruction) */
                HW_SP_STATUS = 0x1000000;
                uint32_t ts = get_ticks();
                while (!(HW_SP_STATUS & 0x001) && (uint32_t)(get_ticks() - ts) < 9375000u) {}   /* get_ticks is 64 bits wide */
                if (!(HW_SP_STATUS & 0x001)) { tprintf("# FORCED HALT: the RSP did not stop on signal 7 beside %s %s (run %d), SP_PC %03lX\n", d->name, cur_var->name, run, (unsigned long)(HW_SP_PC & 0xFFF)); HW_SP_STATUS = 0x002; }
                while ((HW_SP_STATUS & 0x00D) != 0x001) {}
                HW_SP_STATUS = 0x800000 | 0x004 | 0x008;
                if (cur_var->reg & RS_REPLAY)   /* v91 */
                    tprintf("R\t%s\t%s\t%d\t%lu\t%lu\t%03lX\n", d->name, cur_var->name, run, (unsigned long)HW_SP_DMEM[0xFFC / 4], (unsigned long)t_dp, (unsigned long)(sp_at_dp & 0xFFF));
            }
            if (load_timeout) tprintf("# TIMEOUT: no DP interrupt within 6 s beside %s %s (run %d): DPC_STATUS %03lX DPC_CURRENT %06lX DPC_END %06lX SP_STATUS %04lX SP_PC %03lX rounds %lu\n", d->name, cur_var->name, run,
                (unsigned long)(HW_DPC_STATUS & 0x7FF), (unsigned long)(HW_DPC_CURRENT & 0xFFFFFF), (unsigned long)(HW_DPC_END & 0xFFFFFF), (unsigned long)HW_SP_STATUS, (unsigned long)(HW_SP_PC & 0xFFF), (unsigned long)rounds2);
        }
    }
    /* v50: nothing but the stack and the trace is touched in the loop (with cur_var read every round, the loop took a
       data cache fill and a write-back a round in one build: the table and the stack frame shared a cache index) */
    const int cv_quiet = cur_var->quiet, cv_ai = cur_var->ai;
    const uint32_t cv_pause = cur_var->load == L_NONE ? cur_var->block : 0;
    const int cv_chase = cur_var->load == L_NONE && cur_var->stride;   /* v55 */
    for (;;)
    {
        uint32_t now = get_ticks() - t0;
        if (!t_sp && (HW_SP_STATUS & SPSTAT_HALT))
        {
            t_sp = now; status_at_sp = HW_DPC_STATUS;
            if (mode >= 3 && !replaying)
            {
                /* v22: the list is complete and the RDP still frozen. Load the replay microcode and the first part of
                   the table, then start the replay and the RDP together: the RDP alone plus the task's transfers */
                while (HW_SP_STATUS & 0x00C) {}
                if (mode != 6)
                {
                    static const int variants[] = { TAB_REAL, TAB_NEUTRAL, TAB_SKIP, 0, TAB_DPEND, TAB_INPLACE, TAB_PAIRREF };
                    const uint32_t *tab = tab_work;
                    build_table(d, variants[mode - 3]);
                    HW_SP_DMEM[0xFF4 / 4] = HW_DPC_END;      /* v24: what a +replay_dpend entry writes to DP_END: the END the RDP already has */
                    uint32_t code_words = ((uint8_t *)rsp_replay.code_end - rsp_replay.code + 3) / 4;
                    for (uint32_t i = 0; i < code_words; i++) HW_SP_IMEM[i] = ((uint32_t *)rsp_replay.code)[i];
                    for (uint32_t i = 0; i < TAB_CHUNK / 4; i++) HW_SP_DMEM[i] = tab[i];
                    HW_SP_DMEM[0xFF8 / 4] = PhysicalAddr(tab) + TAB_CHUNK;
                }
                else
                {
                    /* v23: the RSP busy for as long as the task ran, without a transfer: an empty loop, or one reading a register */
                    uint32_t code_words = ((uint8_t *)rsp_spin.code_end - rsp_spin.code + 3) / 4;
                    for (uint32_t i = 0; i < code_words; i++) HW_SP_IMEM[i] = ((uint32_t *)rsp_spin.code)[i];
                    uint32_t cycles = (uint32_t)((uint64_t)t_sp * 4 / 3);          /* COP0 ticks -> RSP cycles */
                    HW_SP_DMEM[0] = cycles / 3;
                    HW_SP_DMEM[1] = 0;
                }
                HW_SP_STATUS = 0x008 | 0x004;
                HW_SP_PC = 0;
                t_rsp_alone = t_sp; t_sp = 0; replaying = 1;
                HW_DPC_STATUS = 0x3C0; HW_DPC_STATUS = 0x004; t0 = get_ticks();
                HW_SP_STATUS = 0x001;
                continue;
            }
            if (mode == 2)
            {
                /* v51: the RDP alone is traced. Everything is handed over already; it starts on the task's half-line */
                if (cv_ai) { ai_feed(); ai_feed(); }
                if (cur_var->dma)
                {
                    /* v55 (as v34's spin rows): the RSP reads 64 bytes by DMA at a steady pace from the upper half of that megabyte, two rows on each time */
                    uint32_t code_words = ((uint8_t *)rsp_dmaloop.code_end - rsp_dmaloop.code + 3) / 4;
                    while (HW_SP_STATUS & 0x00C) {}
                    HW_SP_STATUS = 0x080;                      /* no interrupt on break */
                    for (uint32_t i = 0; i < code_words; i++) HW_SP_IMEM[i] = ((uint32_t *)rsp_dmaloop.code)[i];
                    HW_SP_DMEM[0] = 0; HW_SP_DMEM[1] = 4112; HW_SP_DMEM[2] = 0x7FFF8; HW_SP_DMEM[3] = ((uint32_t)cur_var->dma << 20) + 0x80000; HW_SP_DMEM[4] = cur_var->gap;
                    HW_SP_PC = 0;
                }
                if (cur_var->line >= 0) tt_vi_wait_line(cur_var->line);
                if (cur_var->dma) HW_SP_STATUS = 0x001 | 0x004;   /* clear halt, clear broke */
                last_end = HW_DPC_END & 0xFFFFFF; produced = last_end - buf_start; flushes = 1; t_first = 1;
                nq = 0; q_lt = 0; q_lp = produced; q_lc = 0; last_now = 0; next_sample = TR_PERIOD; nsd = 0; pc_t = 0; nf = 0; f_next = F_STEP; f_lt = 0;
                HW_DPC_STATUS = 0x3C0; HW_DPC_STATUS = 0x004; t0 = get_ticks();
                if (cur_var->place2 == 9)
                {
                    /* v56: nothing but DPC_CURRENT is read while it moves; the DP interrupt is looked for when it has stood for 256 rounds */
                    uint32_t last = HW_DPC_CURRENT & 0xFFFFFF, lt = t0, still = 0;
                    const uint32_t fills = cur_var->block & 0xFF;   /* v59 */
                    const uint32_t iflag = cur_var->block & 0x200, istep = (cur_var->block & 0x100) ? 1 : 265;   /* v61 */
                    uint32_t ii = 0;
                    const uint8_t *const ib = (cur_var->block & 0x8000) ? (const uint8_t *)0x80460000u : ibuf;   /* v66 */
                    const uint32_t wflag = cur_var->block & 0x400;   /* v62 */
                    const uint32_t mflag = cur_var->block & 0x800, mmb = (cur_var->block >> 12) & 7;   /* v63 */
                    const uint32_t a64 = cur_var->block & 0x10000;   /* v70: the 64 KiB of the heap chain, walked by address */
                    const uint32_t mbase = a64 ? (uint32_t)(uintptr_t)seqbuf : 0x80000000u + (mmb == 5 ? 0x00580000u : mmb << 20), mmask = a64 ? 0xFFF0u : (mmb == 4 || mmb == 5 ? 0x00080000u : 0x00100000u) - 16;
                    uint32_t moff = 0;
                    if (cur_var->block & 0x100) cp = (cur_var->block & 0x20000) ? (uint32_t *)0x80450000u : seqbuf;       /* v60: in line order; v70: the chain in megabyte 4 */
                    pc_first = last - buf_start;
                    uint32_t lastr = 0;
#define NOP12 __asm__ volatile ("nop; nop; nop; nop; nop; nop; nop; nop; nop; nop; nop; nop")
#define SHORT_LOOP(PRE, POST) \
                    for (;;) \
                    { \
                        uint32_t c = HW_DPC_CURRENT & 0xFFFFFF; \
                        PRE; \
                        for (uint32_t k = 0; k < fills; k++) cp = (uint32_t *)(uintptr_t)*(volatile uint32_t *)cp; \
                        POST; \
                        trounds++; \
                        if (c != last) \
                        { \
                            uint32_t tn = get_ticks(), dt = tn - lt; \
                            while (dt > 65535 && npc < PC_MAX) { pc_n[npc] = 0; pc_w[npc++] = 0xFFFF0000u; dt -= 65535; } \
                            if (npc < PC_MAX) { pc_n[npc] = (uint16_t)(trounds - lastr); pc_w[npc++] = dt << 16 | (((c - last) >> 3) & 0xFFFF); } \
                            lt = tn; last = c; still = 0; lastr = trounds; \
                        } \
                        else if (++still >= 256) \
                        { \
                            still = 0; \
                            if (HW_MI_INTR & MI_INTR_DP) { t_dp = get_ticks() - t0; dp_count++; HW_MI_MODE = MI_CLEAR_DP_INT; break; } \
                            if ((uint32_t)(get_ticks() - t0) > TIMEOUT_TICKS) { rdp_dead = 1; break; } \
                        } \
                    }
                    if (cur_var->block & 0x40000)   /* v71: v60's short loop */
                    {
                        if (cur_var->block & 0x80000) { SHORT_LOOP(NOP12, (void)0) }
                        else if (cur_var->block & 0x100000) { SHORT_LOOP((void)0, NOP12) }
                        else { SHORT_LOOP((void)0, (void)0) }
                        loads = fills * trounds;
                    }
                    else
                    for (;;)
                    {
                        uint32_t c = HW_DPC_CURRENT & 0xFFFFFF;
                        if (mflag) for (uint32_t k = 0; k < fills; k++) { (void)*(volatile uint32_t *)(mbase + (moff & mmask)); moff += 16; }
                        else if (iflag) for (uint32_t k = 0; k < fills; k++) { ((void (*)(void))(ib + ii * 32))(); ii = (ii + istep) & 1023; }
                        else for (uint32_t k = 0; k < fills; k++)
                        {
                            uint32_t *q = cp;
                            cp = (uint32_t *)(uintptr_t)*(volatile uint32_t *)q;
                            if (wflag) ((volatile uint32_t *)q)[1] = k;   /* v62: the line is dirty when it leaves the cache */
                        }
                        loads += fills; trounds++;
                        if (c != last)
                        {
                            uint32_t tn = get_ticks(), dt = tn - lt;
                            while (dt > 65535 && npc < PC_MAX) { pc_n[npc] = 0; pc_w[npc++] = 0xFFFF0000u; dt -= 65535; }
                            if (npc < PC_MAX) { pc_n[npc] = (uint16_t)(trounds - lastr); pc_w[npc++] = dt << 16 | (((c - last) >> 3) & 0xFFFF); }
                            lt = tn; last = c; still = 0; lastr = trounds;
                        }
                        else if (++still >= 256)
                        {
                            still = 0;
                            if (HW_MI_INTR & MI_INTR_DP) { t_dp = get_ticks() - t0; dp_count++; HW_MI_MODE = MI_CLEAR_DP_INT; break; }
                            if ((uint32_t)(get_ticks() - t0) > TIMEOUT_TICKS) { rdp_dead = 1; break; }
                        }
                    }
                    consumed = last - buf_start;
                    break;
                }
                continue;
            }
        }   /* frozen: clear the counters and unfreeze; t_dp then counts from here (the RDP alone) */
        if (HW_MI_INTR & MI_INTR_DP) { if (!t_dp) t_dp = now; dp_count++; if (dp_count == 2) t_dp2 = now; HW_MI_MODE = MI_CLEAR_DP_INT; }
        if ((mode < 2 || (mode == 2 && t_sp)) && !cv_quiet)
        {
            uint32_t end = HW_DPC_END & 0xFFFFFF, cur = HW_DPC_CURRENT & 0xFFFFFF;
            if (end != last_end)
            {
                if (end > last_end) produced += end - last_end; else { wraps++; wrap_end = last_end; produced += end - buf_start; }
                flushes++; if (!t_first) t_first = now; last_end = end;
            }
            /* v24: the stretches during which the RDP has fetched everything handed over (it waits for the RSP) */
            if (!t_sp && t_first)
            {
                if (cur == end) { if (!in_st) { in_st = 1; st_t0 = now; } }
                else if (in_st) { in_st = 0; if (ne < EV_MAX) { ev_t[ne] = st_t0; ev_c[ne] = now - st_t0; ev_b[ne] = consumed; ne++; } }
            }
            if (cur != last_cur)
            {
                if (now - pc_t >= 2000 && nsd < SD_MAX) { sd_t[nsd] = pc_t; sd_d[nsd] = now - pc_t; sd_c[nsd] = consumed; nsd++; }
                pc_t = now;
                if (cur > last_cur) consumed += cur - last_cur; else consumed += (wrap_end > last_cur ? wrap_end - last_cur : 0) + (cur - buf_start);
                last_cur = cur;
                while (consumed >= f_next && nf < F_MAX) { uint32_t dt = now - f_lt; f_w[nf++] = dt > 65535 ? 65535 : dt; f_lt = now; f_next += F_STEP; }   /* v55 */
            }
            if (!t_sp && t_first && cur == end) starved += now - last_now;     /* the RDP has fetched everything the RSP has handed over */
            last_now = now;
            if (now >= next_sample && ns < TR_MAX) { tr_rsp[ns] = produced; tr_rdp[ns] = consumed; ns++; next_sample += TR_PERIOD; }
            if ((produced != q_lp || consumed - q_lc >= 32 || (consumed != q_lc && now - q_lt >= 2000) || now - q_lt >= 4000) && nq < Q_MAX)
            {
                uint32_t dt = now - q_lt, dp = (produced - q_lp) >> 3, dc = (consumed - q_lc) >> 3;
                if (dt > 4095) dt = 4095;
                if (dp > 1023) dp = 1023;
                if (dc > 1023) dc = 1023;                /* what does not fit goes into the next entry */
                q_w[nq++] = dt << 20 | dp << 10 | dc; q_lt += dt; q_lp += dp << 3; q_lc += dc << 3;
            }
        }
        if (t_sp && t_dp && !(HW_DPC_STATUS & 0x160)) break;   /* RSP halted, DP interrupt seen, RDP not busy (start pending/pipe/cmd busy clear) */
        if (now > TIMEOUT_TICKS) { if (!t_sp) HW_SP_STATUS = SPSTAT_BROKE; rdp_dead = !t_dp; break; }
        if (cpu || cv_chase) { cp = chase16(cp); loads += 16; }
        if (cv_ai) ai_feed();
        if (cv_pause) while ((uint32_t)(get_ticks() - t0) - now < cv_pause) {}   /* v51: no bus access meanwhile */
    }
    uint32_t t_end = get_ticks() - t0;
    if (cur_var->dma) { HW_SP_STATUS = 0x002; while (!(HW_SP_STATUS & SPSTAT_HALT)) {} while (HW_SP_STATUS & 0x00C) {} }   /* v34: stop the RSP's DMA loop */
    if (cur_var->spin)
    {
        HW_SP_STATUS = 0x008 | 0x080;                      /* clear the SP interrupt and the interrupt on break */
        REG(0xA430000C) = 0x555;
        for (int i = 0; i < 6; i++) if (mi_mask & (1u << i)) REG(0xA430000C) = 2u << (2 * i);
    }
    uint32_t clock = HW_DPC_CLOCK & 0xFFFFFF, tmem = HW_DPC_TMEM & 0xFFFFFF, pipe = HW_DPC_PIPEBUSY & 0xFFFFFF, bufb = HW_DPC_BUFBUSY & 0xFFFFFF;
    if (cur_var->ai) ai_off();
    uint32_t probe_after = cur_var->on ? vi_probe_in_picture() : vi_probe();   /* is the VI still fetching after the run? */
    tprintf("T\t%s\t%s\t%s%s\t%d\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%08lX\t%lu\t%d\t%lu\t%lu\t%lu\t%lu\t%04lX\t%06lX\t%lu\t%lu\t%lu\n", d->name, cur_var->name, cpu ? "chase" : "idle", mode_names[mode], run,
            (unsigned long)t_sp, (unsigned long)t_dp, (unsigned long)t_end, (unsigned long)dp_count, (unsigned long)clock, (unsigned long)loads,
            (unsigned long)HW_DPC_CURRENT, (unsigned long)(mode >= 3 ? t_rsp_alone : status_at_sp), (unsigned long)probe, attempts, (unsigned long)tmem, (unsigned long)pipe, (unsigned long)bufb,
            (unsigned long)probe_after, (unsigned long)vi_ctrl_rb, (unsigned long)vi_org_rb, (unsigned long)vi_line_a, (unsigned long)vi_line_b, (unsigned long)trounds);
    if (cur_var->spin) tprintf("L\t%s\t%s\t%s%s\t%d\t%lu\t%lu\t%lu\t%03lX\n", d->name, cur_var->name, cpu ? "chase" : "idle", mode_names[mode], run, (unsigned long)rounds, (unsigned long)rounds2, (unsigned long)nodraw_count, (unsigned long)(sp_at_dp & 0xFFF));
    if (cur_var->spin && mode == 2 && rest_rounds) tprintf("W\t%s\t%s\t%d\t%lu\t%lu\t%lu\n", d->name, cur_var->name, run, (unsigned long)rest_ticks, (unsigned long)rest_rounds, (unsigned long)rest_psum);   /* v95; v96: pause rounds */
    if (cur_var->spin) tprintf("J\t%s\t%s\t%d\t%lu\t%lu\n", d->name, cur_var->name, run, (unsigned long)psum_sp, (unsigned long)psum_dp);   /* v96 */
    if (cur_var->spin && mode == 2 && run == 0)
        tprintf("N\t%s\t%s\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\n", d->name, cur_var->name, (unsigned long)list_words[0], (unsigned long)list_words[1], (unsigned long)list_words[2], (unsigned long)list_words[3],
                (unsigned long)list_words[4], (unsigned long)list_words[5], (unsigned long)list_words[6], (unsigned long)list_words[7], (unsigned long)list_words[8], (unsigned long)list_words[9],
                (unsigned long)list_words[10], (unsigned long)list_words[11], (unsigned long)list_words[12], (unsigned long)list_words[13], (unsigned long)list_words[14]);
    if (cur_var->spin && mode == 2 && (cur_var->reg & 0xFF00) && !(cur_var->reg & TC_ANY) && run == 0) tprintf("S3\t%s\t%s\t%lu\t%lu\t%lu\n", d->name, cur_var->name, (unsigned long)fill_idx[0], (unsigned long)fill_idx[1], (unsigned long)fill_idx[2]);
    if (run == 0 && mode) tprintf("F\t%s\t%s\t%06lX\t%06lX\t%06lX\n", d->name, cur_var->name, (unsigned long)fifo_base, (unsigned long)fifo_end, (unsigned long)(HW_DPC_END & 0xFFFFFF));
    if (cur_var->spin && mode == 2 && run == 0 && (cur_var->reg & PFX))
        tprintf("P\t%s\t%s\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\n", d->name, cur_var->name, (unsigned long)prefix_cut, (unsigned long)draw_total, (unsigned long)pfx_kept[0], (unsigned long)pfx_kept[1],
                (unsigned long)pfx_kept[2], (unsigned long)pfx_kept[3], (unsigned long)pfx_kept[4], (unsigned long)pfx_kept[5], (unsigned long)pfx_kept[6]);
    if (cur_var->spin && mode == 2 && run == 0)
    {
        tprintf("M\t%s\t%s", d->name, cur_var->name);
        for (int k = 0; k < 40; k++) tprintf("\t%lu", (unsigned long)tri_mode[k]);
        tprintf("\n");
    }
    if (cur_var->spin && mode == 2 && run == 0) tprintf("C\t%s\t%s\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\n", d->name, cur_var->name, (unsigned long)tri_class[0], (unsigned long)tri_class[1], (unsigned long)tri_class[2], (unsigned long)tri_class[3], (unsigned long)tri_class[4], (unsigned long)tri_class[5], (unsigned long)tri_class[6], (unsigned long)tri_class[7], (unsigned long)tri_class[8], (unsigned long)tri_class[9]);
    if ((mode == 0 || mode == 2) && !cur_var->quiet)
    {
        if (cur_var->place2 == 9 && (npc < 6000 || run == RUNS - 1))   /* a long list: the last run only (the output buffer is 512 KiB) */
        {
            tprintf("P\t%s\t%s%s\t%d\t%lu\t", d->name, cur_var->name, mode_names[mode], run, (unsigned long)npc);
            tprintf("0.%lx ", (unsigned long)(pc_first >> 3));   /* v57: the words fetched before the first read */
            for (uint32_t i = 0; i < npc; i++) tprintf("%lx.%lx.%x ", (unsigned long)(pc_w[i] >> 16), (unsigned long)(pc_w[i] & 0xFFFF), (unsigned)pc_n[i]);   /* v71: ticks.words.rounds */
            tprintf("\n");
        }
        tprintf("F\t%s\t%s%s\t%d\t%d\t", d->name, cur_var->name, mode_names[mode], run, nf);
        for (int i = 0; i < nf; i++) tprintf("%x ", (unsigned)f_w[i]);
        tprintf("\n");
        tprintf("S\t%s\t%s%s\t%d\t%d", d->name, cur_var->name, mode_names[mode], run, nsd);
        for (int i = 0; i < nsd; i++) tprintf("\t%lu:%lu:%lu", (unsigned long)sd_t[i], (unsigned long)sd_d[i], (unsigned long)sd_c[i]);
        tprintf("\n");
    }
    if (run == RUNS - 1 && mode == 0 && !cv_pause && !cur_var->quiet)
    {
        /* v50: ticks since the entry before . bytes handed over since . bytes fetched since, in hex (v51: the cpu column added) */
        tprintf("Q\t%s\t%s%s\t%d\t%lu\t", d->name, cur_var->name, mode_names[mode], nq, (unsigned long)t_sp);
        for (int i = 0; i < nq; i++) tprintf("%lx.%lx.%lx ", (unsigned long)(q_w[i] >> 20), (unsigned long)((q_w[i] >> 10 & 1023) << 3), (unsigned long)((q_w[i] & 1023) << 3));
        tprintf("\n");
    }
    if (mode < 2 && !cur_var->quiet)
    {
        tprintf("U\t%s\t%s\t%s%s\t%d\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\n", d->name, cur_var->name, cpu ? "chase" : "idle", mode == 1 ? "+bigfifo" : "", run,
                (unsigned long)t_first, (unsigned long)starved, (unsigned long)flushes, (unsigned long)wraps, (unsigned long)produced, (unsigned long)consumed);
        if (run == RUNS - 1 && mode == 1)
        {
            tprintf("E\t%s\t%s\t%d", d->name, cur_var->name, ne);
            for (int i = 0; i < ne; i++) tprintf("\t%lu:%lu:%lu", (unsigned long)ev_t[i], (unsigned long)ev_c[i], (unsigned long)ev_b[i]);
            if (in_st) tprintf("\t%lu:open:%lu", (unsigned long)st_t0, (unsigned long)consumed);
            tprintf("\n");
        }
        if (run == RUNS - 1)
        {
            tprintf("TR\t%s\t%s\t%s%s\t%d", d->name, cur_var->name, cpu ? "chase" : "idle", mode == 1 ? "+bigfifo" : "", ns);
            for (int i = 0; i < ns; i++) tprintf("\t%lu/%lu", (unsigned long)tr_rsp[i], (unsigned long)tr_rdp[i]);
            tprintf("\n");
        }
    }
    tt_vi_origin(PhysicalAddr(status_fb));             /* back to the status picture; the VI stays on */
}

static int save_to_sd(void)
{
    static int sd_ok = -1; static char path[64];
    if (sd_ok < 0) { if (!debug_init_sdfs("sd:/", -1)) { sd_ok = 0; return 0; } mkdir("sd:/rdp_timing", 0777); struct stat st; for (int n = 1; n < 1000; n++) { snprintf(path, sizeof path, "sd:/rdp_timing/task_timing_v" VERSION "_%03d.txt", n); if (stat(path, &st) != 0) break; } sd_ok = 1; }
    if (!sd_ok) return 0;
    FILE *f = fopen(path, "w"); if (!f) return 0;
    int ok = fwrite(outbuf, 1, outlen, f) == outlen; fclose(f);
    return ok;
}

int main(void)
{
    /* v102: the buffers that live through the measurement first; libdragon's two frame buffers for the start-up text come
       after them and are freed by display_close */
    chasebuf = memalign(16, 65536);   /* cached: every load of the chase misses */
    seqbuf = memalign(16, 65536);
    ibuf = memalign(32, 32768);   /* twice the instruction cache: a line is called again after 1023 others, one of them in its place */
    status_fb = malloc_uncached_aligned(64, 320 * 240 * 2);
    uint32_t heap_start_end = (uint32_t)(uintptr_t)sbrk(0);
    debug_init_usblog();
    debug_init_isviewer();
    display_init(RESOLUTION_320x240, DEPTH_16_BPP, 2, GAMMA_NONE, FILTERS_RESAMPLE);
    console_init();
    console_set_render_mode(RENDER_MANUAL);
    static const char *const tv[] = { "PAL", "NTSC", "MPAL" };
    show("TASK TIMING v" VERSION "  %s  %d MiB\n", tv[get_tv_type() % 3], get_memory_size() >> 20);
    wait_ms(100);
    vi_save_console();
    if (get_memory_size() < 0x800000) { show("needs 8 MiB\n"); for (;;) {} }
    build_chase();
    for (int i = 0; i < 4096; i++) seqbuf[i * 4] = (uint32_t)(uintptr_t)&seqbuf[((i + 1) & 4095) * 4];
    data_cache_hit_writeback_invalidate(seqbuf, 65536);
    for (int i = 0; i < 8192; i++) ((uint32_t *)ibuf)[i] = (i & 7) ? 0 : 0x03E00008;   /* jr ra; the delay slot and the rest of the line are nops */
    data_cache_hit_writeback_invalidate(ibuf, 32768);
    inst_cache_hit_invalidate(ibuf, 32768);
    /* v70: a chain in line order through 64 KiB of megabyte 4 */
    for (int i = 0; i < 4096; i++) ((volatile uint32_t *)0xA0450000u)[i * 4] = 0x80450000u + (((uint32_t)i + 1) & 4095) * 16;
    data_cache_hit_invalidate((void *)0x80450000u, 65536);
    /* v66: the same field in megabyte 4, above the chain of the probe (0x440000 to 0x44FFFF) */
    for (int i = 0; i < 8192; i++) ((volatile uint32_t *)0xA0460000u)[i] = (i & 7) ? 0 : 0x03E00008;
    inst_cache_hit_invalidate((void *)0x80460000u, 32768);
    data_cache_hit_invalidate((void *)0x80460000u, 32768);
    if (dfs_init(DFS_DEFAULT_LOCATION) != DFS_ESUCCESS) { show("no filesystem\n"); for (;;) {} }
    /* v23: allocated before the tables so that it is where v21 had it. v22 allocated it after them (about 0x3C000 higher) and
       on the console the VI then had no effect on the RDP after its first switch-off; v21, with this placement, never lost it */
    /* v21: Beetle Adventure Racing (J) intro, first scene, named by the Sync_Full index of the frame's list in the series v18 harness:
       s1716 / s1727 / s1745 light frames (s1727's list is rdp_timing's bar_i2274), s1767 (bar_i2314), s1772 (bar_2316, the frame of v20b), s1905 a late, heavy one */
    static const char *const names[] = { DUMP_NAMES };   /* v95: scenes 1 and 2 */
    //   /* v77: the lists of v37, with their transfer tables */
    /* v77: the heap has no room for it any more (malloc_uncached_aligned returned NULL): the table takes the last 32 KiB
       of the output buffer, which the results never reach. Nothing else moves. */
    data_cache_hit_writeback_invalidate(outbuf + OUTBUF_SIZE - TAB_RESERVE, TAB_RESERVE);
    tab_work = (uint32_t *)(((uintptr_t)UncachedAddr(outbuf + OUTBUF_SIZE - TAB_RESERVE) + 15) & ~(uintptr_t)15);
    neutral = (uint8_t *)0xA0480000;   /* megabyte 4: not the game's image (0 to 3), not the 1 MiB FIFO (5), not ours (6, 7: our status picture, which the VI shows, is there) */
    for (unsigned i = 0; i < sizeof names / sizeof names[0]; i++) if (load_meta(names[i], &dumps[n_dumps])) { load_dmas(names[i], &dumps[n_dumps]); n_dumps++; }
    show("%d dumps\n", n_dumps);
    { uint32_t he = (uint32_t)(uintptr_t)sbrk(0); tprintf("# v102: linked at 0x80598000 (the demo draws 0x500000 to 0x596000); our buffers end at %08lX, status picture at %06lX, end of the heap now %08lX (must be below the output buffer at %08lX: %s), output buffer + %X\n", (unsigned long)heap_start_end, (unsigned long)PhysicalAddr(status_fb), (unsigned long)he, (unsigned long)(uintptr_t)outbuf, he < (uint32_t)(uintptr_t)outbuf ? "ok" : "NOT OK", OUTBUF_SIZE); }
    show("results go to the SD card.\nthe screen shows one green bar per finished condition (it flickers: the VI shows the game's picture during a run); blue when done, red on a timeout\n");
    wait_ms(4000);
    display_close();
    /* v28: after display_close libdragon's vertical-blank handler stays installed and, on every VI interrupt taken, writes
       VI_H_VIDEO = 0 and sets the AA bits of VI_CTRL ("blank mode", src/vi.c). Up to v27 that blanked our status picture
       whenever interrupts were enabled (the black screen); the runs themselves rewrote every register with interrupts
       off. The VI interrupt is masked from here on. */
    set_VI_interrupt(0, 0);
    wait_ms(100);
    status_fill(0, 0x07C1);

    tprintf("# task_timing v" VERSION " - a game's RSP graphics task (F3DEX2, display list, RDRAM image dumped from ares) replayed on the console; v22: and its SP DMA transfers alone beside the RDP; v23: the VI checked to be running, the RSP merely busy beside the RDP; v24: DP_END writes and output written in place\n# tv_type\t%s\n# memory_size\t%d\n# runs_per_case\t%d\n", tv[get_tv_type() % 3], get_memory_size(), RUNS);
    tprintf("# T lines: dump, vi (game = the dumped VI registers; vi_off), cpu (idle = polling; chase = 16 dependent line fills per poll), run, t_sp (COP0 ticks from SP go to RSP halt; 46.875 MHz, 1 VI = 781250), t_dp (to the DP interrupt), t_end (RSP halted and RDP idle), DP interrupts, DPC_CLOCK (counters cleared at start; wraps at 2^24), chase loads, DPC_CURRENT at the end, DPC_STATUS when the RSP halted; v70: the last column is the number of rounds of the tight loop\n");
    tprintf("# cpu column suffixes: +bigfifo = the OSTask output FIFO moved to a 1 MiB buffer at 0x500000 (the RSP never waits for the RDP; both run free); +bigfifo+frozen = the same with the RDP frozen while the RSP runs (t_sp = the RSP alone), then unfrozen with the counters cleared (t_dp/t_end/clock = the RDP alone, measured from the unfreeze)\n");
    tprintf("# W lines (v95): dump, row, run, ticks and rounds of the same loop with the RCP at rest (RSP halted, RDP frozen, VI and AI as in the run), one field long; _p8 / _p32 = a pause of 8 / 32 rounds of an empty loop in every round\n");
    tprintf("# J lines (v96): dump, row, run, pause rounds (of the empty loop, 1.5 ticks each) in the RSP's part and in the RDP's part; the W line's last column: the same at rest. _j15 / _j63 = a pause of 0 to 15 / 0 to 63 rounds every round, pseudo-random\n");
    tprintf("# U lines (v21): dump, vi, cpu, run, ticks to the first DPC_END write, ticks before the RSP halted during which DPC_CURRENT == DPC_END (the RDP had fetched all the RSP had handed over), DPC_END writes seen, FIFO wraps, bytes handed over, bytes fetched\n");
    tprintf("# TR lines (v21, last run of each condition): dump, vi, cpu, samples, then every %u ticks (1/50 VI): bytes the RSP has handed over (DPC_END) / bytes the RDP has fetched (DPC_CURRENT), both followed through the wraps of the 8 KiB FIFO by the CPU's polling loop\n", TR_PERIOD);
    tprintf("# v22: cpu column suffixes +replay / +replay_neutral / +replay_skip = the task run with the 1 MiB FIFO and the RDP frozen, then the RDP unfrozen (counters cleared) together with a small microcode that repeats the task's SP DMA transfers from a table (address, length, direction, pause since the previous transfer; recorded in the series v20 harness): +replay at the task's own addresses (its output, which went to 0x500000 onward, is written 0x80000 further on), +replay_neutral all of them in 64 KiB at %06lX, +replay_skip the pauses and the table's own DMAs (3 KiB each) without the transfers. For these rows t_sp = the replay's duration and the last column = the RSP alone (ticks) of the run that made the list\n", (unsigned long)PhysicalAddr(neutral));
    for (int i = 0; i < n_dumps; i++) tprintf("# %s: %lu transfers in the table (%lu of them writes to 0x5xxxxx), table %lu bytes\n", dumps[i].name, (unsigned long)dumps[i].n_dmas, (unsigned long)dumps[i].n_write5, (unsigned long)dumps[i].tab_bytes);
    tprintf("# v24: the table the microcode reads is at %06lX. cpu column suffixes +replay_dpend = as +replay, and after each of the task's output writes the microcode writes DP_END (the value it already has); +replay_inplace = the output writes go where the task put them (each is first read, then written back, so the list stays as it is); +replay_pairref = the same read + write pairs 0x80000 further on (the reference for +replay_inplace)\n", (unsigned long)PhysicalAddr(tab_work));
    tprintf("# P lines (v56; every run, the last run only of a list with 6000 changes and more): dump, vi + cpu column, run, count, then for every change of DPC_CURRENT the ticks since the change before . the 64-bit words it moved (hex; the first entry, 0.n, is the words it had moved before the first read; ffff.0 = 65535 ticks more without a change). The RDP alone, from the unfreeze; the CPU reads nothing but DPC_CURRENT (and Count) meanwhile, the DP interrupt is seen up to 256 rounds late (t_dp of these rows is that much too long). vi column: off_tight = the VI off; game_tight = the VI on, showing what the game showed, start on half-line 44, no AI\n");
    tprintf("# S lines (v51; every run of a _trace row): dump, vi + cpu column, run, count, then begin:ticks:bytes for every time DPC_CURRENT stood for 2000 ticks or more (begin = ticks at which the polling loop saw it move last, bytes = fetched up to there). The polling loop takes about 60 ticks a round, in the _slow rows 600. +bigfifo+frozen: counted from the unfreeze, the whole list handed over before. off_trace = before the VI is switched on, no AI\n");
    tprintf("# Q lines (v50; last run of off_trace and _trace, idle): dump, vi + cpu column, entries, ticks at which the RSP halted, then one entry whenever the RSP had handed over more (DPC_END) or the RDP had fetched 32 bytes more (DPC_CURRENT; or anything more after 2000 ticks): ticks since the entry before . bytes handed over since . bytes fetched since (hex; an entry at least every 4000 ticks; 4095 ticks, 8184 bytes at most an entry, the rest in the next)\n");
    tprintf("# E lines (v24, last run of +bigfifo): dump, vi, count, then the first %d stretches during which DPC_CURRENT == DPC_END before the RSP halted (the RDP waits for the RSP): ticks at its start : its length in ticks : bytes the RDP had fetched (the U line's second number is the sum of all of them)\n", EV_MAX);
    disable_interrupts(); loop_test(); probe_off = vi_probe(); probe_off = vi_probe(); enable_interrupts();
    vi_log_regs("registers after display_close (VI off)");
    /* v64: v63's console runs had this probe at 96700 where every ROM before had 93600 to 93700, and the RDP's drawing
       3 to 4% slower in the rows with the VI off: something still used the bus. Here the probe is repeated as
       display_close left the VI, then with VI_CTRL = 0 (written in the vertical blank), each also with a chain in
       megabyte 4. The rows with the VI off then run with VI_CTRL = 0. */
    {
        uint32_t a[4], b[4], a4, b4;
        disable_interrupts();
        for (int i = 0; i < 4; i++) a[i] = vi_probe();
        a4 = vi_probe4();
        tt_vi_wait_line(516); HW_VI_CTRL = 0;
        tt_vi_wait_line(100); tt_vi_wait_line(516); tt_vi_wait_line(100);
        for (int i = 0; i < 4; i++) b[i] = vi_probe();
        b4 = vi_probe4();
        enable_interrupts();
        tprintf("# v64: probe as display_close left the VI: %lu %lu %lu %lu, megabyte 4: %lu; with VI_CTRL = 0: %lu %lu %lu %lu, megabyte 4: %lu\n",
                (unsigned long)a[0], (unsigned long)a[1], (unsigned long)a[2], (unsigned long)a[3], (unsigned long)a4,
                (unsigned long)b[0], (unsigned long)b[1], (unsigned long)b[2], (unsigned long)b[3], (unsigned long)b4);
        probe_off = b[3];
        vi_log_regs("registers with VI_CTRL = 0 (the VI off from v64 on)");
    }
    tprintf("# v25: the vi column = what the VI shows and whether the AI plays: game = v24's row (the game's CTRL / WIDTH / X_SCALE, our status picture); game_own = the VI showing what it showed in the game (the dumped VI_ORIGIN); game_own_allregs = all the dumped VI registers; "
            "game_colour = the frame buffer the task draws into; game_z = the depth buffer (0x3DAA80); game_mb5 = 0x580280 (nothing there); game_mb0 = 0x040280 (the megabyte of the game's output FIFO); +ai = the AI playing silence at 22047 Hz from 0x07EB10 / 0x07F590 / 0x080010 (1472 bytes each, as the game). "
            "Only the game's own 8 KiB FIFO with the CPU polling. Three more columns at the end of a T line: DPC_TMEM, DPC_PIPEBUSY, DPC_BUFBUSY\n");
    tprintf("# v26: the +ai rows come after all the others (v25 lost the VI on the console after its first AI condition), the AI plays out before its DMA is switched off, two more attempts to start the VI (5, 6: after a libdragon display_init / display_close). "
            "Five more columns: VI probe after the run, VI_CTRL and VI_ORIGIN read back before the run, VI_V_CURRENT then and 1 ms later\n");
    tprintf("# v27: the vi column ends in _l<half-line> when the task was started on that half-line of the VI's field (waiting for VI_V_CURRENT just before the go); the picture is half-lines 37 to 511. The game starts its task near half-line 44\n");
    tprintf("# v28: the VI is not switched off and on around the runs any more. Phase 0: every task with the VI off (as libdragon's display_close leaves it). Then the VI is switched on once, during the vertical blanking (the console's timings, the game's CTRL / WIDTH / X_SCALE), and stays on: "
            "before a run VI_ORIGIN is set to what the game showed (written on half-line 516), after it back to the status picture. The probe is taken on half-lines 100 to 170 (inside the picture). Every VI row starts on a half-line (_l<n>). The VI interrupt is masked after display_close (libdragon's handler would write VI_H_VIDEO = 0 on every interrupt). "
            "_quiet = the polling loop reads SP_STATUS, MI_INTR and AI_STATUS only (no DPC_END / DPC_CURRENT; no U / TR line). The last two columns of a T line: VI_V_CURRENT after the probe and at the go. attempts 0 = the probe before the run was below 1.02 x the VI-off value: ignore the row\n");
    tprintf("# v45: nine tasks of the intro without a load; the VI on (showing what the game showed), start on half-line 44, the AI playing. bar_f<n> = frame n of the first scene as the in-game logger counts them (bar_s1716 = frame 10). "
            "vi column (none) = waiting without a bus access (SP / DP interrupt seen in Cause); _spin_sp = the wait of the in-game logger (lw SP_STATUS in a loop until halt). cpu column idle = the game's 8 KiB FIFO (the real task), idle+bigfifo+frozen = the RSP alone (t_sp), then the RDP alone (t_dp).\n");
    tprintf("# status picture (what the VI shows between the runs) at %06lX, chase buffer at %06lX\n", (unsigned long)PhysicalAddr(status_fb), (unsigned long)PhysicalAddr(chasebuf));
    tprintf("# v23: the last two columns of a T line = VI probe (ticks of 4096 dependent line fills before the run; %lu with the VI off) and the attempts needed to get the VI running (0 = it could NOT be confirmed running: ignore the row). cpu column suffix +rsp_spin = as +replay_skip, but the RSP runs an empty loop for as long as the task ran (no transfer at all)\n", (unsigned long)probe_off);
    int done = 0;
    for (int pass = 0; pass < 3 && !rdp_dead; pass++)   /* v51: pass 0 = before the VI is switched on */
    {
        if (pass == 1)
        {
            disable_interrupts();
            int up = vi_bring_up(&dumps[0]);
            enable_interrupts();
            tprintf("# VI switched on: %s (attempts %d)\n", up ? "running" : "NOT RUNNING - the VI rows below are invalid", up);
            status_show(done, 0x07C1);
            save_to_sd();
        }
        for (int i = 0; i < n_dumps && !rdp_dead; i++)
        {
            const dump_t *d = &dumps[i];
            draw_total = 0xFFFFFFFFu;   /* v89: not known before the dump's first row */
            if (pass == 1) tprintf("# %s: OSTask type %lu flags %lu boot %08lX/%lu ucode %08lX/%lu data %08lX/%lu stack %08lX/%lu output_buff %08lX size_ptr %08lX dl %08lX/%lu yield %08lX/%lu; sp_pc %08lX dpc_current %08lX vi_ctrl %08lX origin %08lX width %lu\n", d->name,
                    (unsigned long)d->task[0], (unsigned long)d->task[1], (unsigned long)d->task[2], (unsigned long)d->task[3], (unsigned long)d->task[4], (unsigned long)d->task[5], (unsigned long)d->task[6], (unsigned long)d->task[7],
                    (unsigned long)d->task[8], (unsigned long)d->task[9], (unsigned long)d->task[10], (unsigned long)d->task[11], (unsigned long)d->task[12], (unsigned long)d->task[13], (unsigned long)d->task[14], (unsigned long)d->task[15],
                    (unsigned long)d->sp_pc, (unsigned long)d->dpc_current, (unsigned long)d->vi[0], (unsigned long)d->vi[1], (unsigned long)d->vi[2]);
            for (unsigned v = 0; v < sizeof vivars / sizeof vivars[0] && !rdp_dead; v++)
            {
                if (VAR_PHASE(v) != pass) continue;
                if (strncmp(d->name, "mgc_", 4) && (vivars[v].on || vivars[v].mode)) continue;   /* v102: the control runs the real task with the VI off only */
                { int skip = 0; if (vivars[v].mode) for (unsigned k = 0; k < sizeof no_frozen / sizeof no_frozen[0]; k++) if (!strcmp(d->name, no_frozen[k])) skip = 1; if (skip) continue; }
                if ((vivars[v].reg & (PFX | SYN)) && strncmp(d->name, "mgc_e", 5)) continue;   /* v103: the prefix rows for part 5 only; v104: the synthetic rows too */
                if ((vivars[v].reg & PFX) && vivars[v].gap >= PFX_STEP && vivars[v].gap - PFX_STEP >= draw_total) continue;   /* v89: beyond the list's drawing commands */
                cur_var = &vivars[v];
                tprintf("# start %s %s %s\n", d->name, cur_var->name, mode_names[cur_var->mode]);
                save_to_sd();   /* v85 */
                printf("%s %s idle mode %d\n", d->name, cur_var->name, cur_var->mode);
                if (cur_var->load == L_INSTR || cur_var->load == L_ALT) build_chain(cur_var->place, cur_var->stride, cur_var->block);
                if (cur_var->load == L_CHASE) build_chase4(cur_var->block);
                cur_trace = (const uint32_t *)(0x80400000u + (uint32_t)i * 0x40000u);
                if (cur_var->load == L_TRACE) data_cache_hit_invalidate((void *)cur_trace, 0x40000);
                if (cur_var->load == L_IRAND) build_irand();
                if (cur_var->load == L_STORE) data_cache_hit_writeback_invalidate((void *)0x80400000, 0x100000);
                disable_interrupts();
                for (int r = 0; r < runs_of(cur_var) && !rdp_dead && !load_timeout; r++) run_task(d, cur_var->on, 0, r, cur_var->mode);   /* v103: six runs for part 3, whose two runs of v102 differed by 5.7% in one frame */
                if (cur_var->load == L_PROF)
                {
                    tprintf("H\t%s\t%s\tidle%s\t%lu\t%lu\t%lu\t%lu\n", d->name, cur_var->name, mode_names[cur_var->mode], (unsigned long)prof_n, (unsigned long)prof_busy, (unsigned long)prof_full, (unsigned long)prof_io);
                    for (int b = 0; b < 2; b++) for (int base = 0; base < 1024; base += 16)
                    {
                        const uint32_t *h = &prof_sum[b * 1024 + base]; uint32_t any = 0;
                        for (int k = 0; k < 16; k++) any |= h[k];
                        if (!any) continue;
                        tprintf("P\t%s\t%s\tidle%s\t%d\t%03X", d->name, cur_var->name, mode_names[cur_var->mode], b, base);
                        for (int k = 0; k < 16; k++) tprintf("\t%lu", (unsigned long)h[k]);
                        tprintf("\n");
                    }
                    memset(prof_sum, 0, sizeof prof_sum); prof_n = prof_busy = prof_full = prof_io = 0;
                }
                if (load_timeout) rdp_dead = 1;
                enable_interrupts();
                if (rdp_dead) tprintf("# RDP or RSP did not finish within 4 s: stopping\n");
                status_show(++done, rdp_dead ? 0xF801 : 0x07C1);
                save_to_sd();
            }
        }
    }
    int saved = save_to_sd();
    printf(rdp_dead ? "TIMEOUT - saved what we have\n" : "MEASURED\n"); printf(saved ? "SAVED\n" : "SD WRITE FAILED\n");
    fputs("---- RESULTS ----\n", stdout); fwrite(outbuf, 1, outlen, stdout); fputs("---- END ----\n", stdout);
    disable_interrupts(); tt_vi_switch_on(vi_console_regs, PhysicalAddr(status_fb), vi_console_regs[0]); enable_interrupts();   /* v103: the console's own VI mode for the last picture (v102 ended with the VI off after its timeout and showed nothing) */
    status_show(done, rdp_dead ? 0xF801 : saved ? 0x003F : 0xFFC1);   /* blue = done and saved, yellow = done but not saved, red = timeout */
    printf("DONE\n");
    for (;;) {}
}
