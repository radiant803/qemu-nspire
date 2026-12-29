typedef unsigned u32; void armtest(u32 *st, u32 *mem);
#ifdef BARE
static void out(const char *s) { while (*s) *(volatile u32 *)0x101f1000 = *s++; *(volatile u32 *)0x101f1000 = '\n'; }
#else
#include <libndls.h>
#include <syscall-decls.h>
#define out(s) nuc_puts(s)
#endif
static u32 mem[64] __attribute__((aligned(32))), res[64]; static struct { u32 r[8], h, k[4]; u32 *out; } st;
int main(void) {
    u32 s = 1; for (int run = 0; run < 8; run++) {
        for (int i = 0; i < 64; i++) mem[i] = s = s * 1664525 + 1013904223; for (int i = 0; i < 8; i++) st.r[i] = s = s * 1664525 + 1013904223;
        for (int i = 0; i < 4; i++) st.k[i] = s = s * 1664525 + 1013904223; st.h = 0; st.out = res; armtest((u32 *)&st, mem);
        for (int i = 0; i < 30; i++) { char b[14]; b[0] = '0' + run; b[1] = 'a' + i % 26; b[2] = 'a' + i / 26; b[3] = ' '; for (int k = 0; k < 8; k++) b[4 + k] = "0123456789abcdef"[res[i] >> (28 - 4 * k) & 15]; b[12] = 0; out(b); } }
    out("END"); 
#ifdef BARE
    *(volatile u32 *)0x10000020 = 0xa05f; *(volatile u32 *)0x10000040 = 0x106; for (;;);
#endif
    return 0; }
