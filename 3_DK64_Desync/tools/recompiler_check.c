#include <libdragon.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static volatile uint32_t sys_count, sink;
static void sys_handler(exception_t *exc, uint32_t code) { (void)exc; (void)code; sys_count++; }
static char bufa[512], bufb[512];
static int __attribute__((noinline)) leaf(int a, int b) { sink += a; return a * 3 + b; }
static int __attribute__((noinline)) rec(int n) { volatile int x[4]; x[0] = n; if (n <= 0) return 1; return rec(n - 1) + x[0]; }
#define T(name, code) do { for (int w = 0; w < 3; w++) { code; } uint32_t t0 = C0_COUNT(); code; uint32_t t1 = C0_COUNT(); fprintf(stderr, "X\t%s\t%lu\n", name, (unsigned long)(t1 - t0)); } while (0)
int main(void)
{
    debug_init_isviewer();
    register_syscall_handler(sys_handler, 0x55, 0x55);
    disable_interrupts();
    fprintf(stderr, "---- RESULTS ----\n");
    T("empty", (void)0);
    T("syscall", __asm__ volatile ("syscall 0x55"));
    T("syscall4", { __asm__ volatile ("syscall 0x55"); __asm__ volatile ("syscall 0x55"); __asm__ volatile ("syscall 0x55"); __asm__ volatile ("syscall 0x55"); });
    T("irq_pair", { enable_interrupts(); disable_interrupts(); });
    T("memcpy256", memcpy(bufa, bufb, 256));
    T("memcpy255", memcpy(bufa + 1, bufb + 2, 255));
    T("memset", memset(bufa, 3, 300));
    T("leaf100", { for (int i = 0; i < 100; i++) sink += leaf(i, 2); });
    T("rec50", sink += rec(50));
    T("sprintf", sprintf(bufa, "%d %s %x", 12345, "abc", 0xbeef));
    T("strlen", sink += strlen("the quick brown fox jumps over the lazy dog"));
    T("nops", __asm__ volatile (".rept 200\nnop\n.endr"));
    T("branches", { for (int i = 0; i < 100; i++) { if (i & 1) sink += 3; else sink ^= 5; } });
    T("mfc0x", { for (int i = 0; i < 50; i++) sink += C0_STATUS(); });
    T("mtc0x", { for (int i = 0; i < 50; i++) C0_WRITE_STATUS(C0_STATUS()); });
    { volatile uint32_t *u = (volatile uint32_t *)0xA0400000; u[0] = 0x03E00008; u[1] = 0; u[0x1000] = 0x03E00008; u[0x1001] = 0;   /* jr ra; nop at 0x80400000 and 16 KiB on: the same instruction cache line */
      u[0x40] = 0x03E00008; u[0x41] = 0;
      void (*fa)(void) = (void (*)(void))0x80400000, (*fb)(void) = (void (*)(void))0x80404000, (*fc)(void) = (void (*)(void))0x80400100;
      T("icall_same", { for (int i = 0; i < 100; i++) { fa(); fc(); } });
      T("icall_alias", { for (int i = 0; i < 100; i++) { fa(); fb(); } });
      volatile uint32_t *pa = (volatile uint32_t *)0x80500000, *pb = (volatile uint32_t *)0x80502000, *pc = (volatile uint32_t *)0x80500100;
      T("dload_same", { for (int i = 0; i < 100; i++) { sink += *pa; sink += *pc; } });
      T("dload_alias", { for (int i = 0; i < 100; i++) { sink += *pa; sink += *pb; } }); }
    fprintf(stderr, "---- END ----\nDONE\n");
    for (;;) {}
}
