/*
 * nsim: runs an ndless .tns program on the Mac, strictly.
 *
 * It interprets ARMv5TE code (ARM state only) and stands in for the parts of
 * ndless, the OS and the hardware that the QEMU port uses. Where the real
 * machine might get away with something, nsim stops:
 *   - any misaligned access, any access outside memory the program owns
 *   - executing code whose cache lines were not cleaned and invalidated
 *     (caches are modelled as infinitely large, the worst case)
 *   - calling an OS function that does not exist on the chosen OS version
 *   - leaving memory, files, the timer or registers changed on exit
 *
 * GPLv2 or later, like the rest of the port.
 */
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

typedef uint32_t u32; typedef uint8_t u8; typedef uint16_t u16;
typedef int32_t s32; typedef int64_t s64; typedef uint64_t u64;

/* ---- options ---- */
static const char *o_root = ".", *o_tns, *o_elf, *o_script, *o_arg, *o_shotdir = ".";
static double o_mips = 120;
static u32 o_heap = 30u << 20, o_frag = 0, o_stack_used = 8192;
static u64 o_maxinsn = 0;
static bool o_quiet, o_prof, o_captivate, o_nopad;
static long o_disk_free = -1;
static int o_osid = 44;
static u64 o_wfi_miss, o_glitch, o_clkstop, n_wfi, n_pad; /* o_clkstop: timer 1 stops at this ms */ /* faults: the Nth sleep never wakes; every Nth timer read is one tick late */

/* ---- memory ---- */
#define RAM_BASE 0x10000000u
#define RAM_SIZE (64u << 20)
#define STK_BASE 0x17FE0000u
#define STK_SIZE (128u << 10)
static u8 *ram, *mainmem;           /* data side; what an instruction fetch sees */
static u8 *owned;                   /* per 8 bytes: 1 = program may touch */
static u8 *dirty;                   /* per 32-byte line */
static u8 stk[STK_SIZE];
static u32 stk_low = STK_BASE + STK_SIZE;

#define TRAP_BASE 0x10001000u       /* fake OS code addresses */
#define TRAP_BLIT 0x10001000u
#define TRAP_EXIT 0x10001010u
#define FB_ADDR   0x10100000u       /* OS frame buffer, 240x320 */
#define HEAP_BASE 0x11800000u

static u32 r[16];
static bool N, Z, C, V;
static u64 icount, slept_ticks;     /* slept in 1/32768 s, scaled by 1 */
static u32 cur_pc;

static void die(const char *fmt, ...) __attribute__((noreturn, format(printf, 1, 2)));

/* ---- symbols ---- */
typedef struct { u32 addr, size; char *name; } Sym;
static Sym *syms; static int nsyms; static u32 load_base, load_size;
static int symcmp(const void *a, const void *b) {
    u32 x = ((const Sym *)a)->addr, y = ((const Sym *)b)->addr; return x < y ? -1 : x > y; }
static void load_syms(const char *p) {
    FILE *f = fopen(p, "rb"); if (!f) return;
    fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f);
    u8 *d = malloc(n); if (fread(d, 1, n, f) != (size_t)n) exit(2); fclose(f);
    u32 shoff = *(u32 *)(d + 32); int shn = *(u16 *)(d + 48);
    for (int i = 0; i < shn; i++) { u32 *s = (u32 *)(d + shoff + i * 40);
        if (s[1] != 2) continue;
        u32 *st = (u32 *)(d + shoff + s[6] * 40); int c = s[5] / 16;
        syms = malloc(sizeof(Sym) * c);
        for (int j = 0; j < c; j++) { u32 *e = (u32 *)(d + s[4] + j * 16);
            const char *nm = (char *)d + st[4] + e[0]; int t = e[3] & 15;
            if (!*nm || *nm == '$' || (t != 2 && t != 1 && t != 0) || (e[3] >> 16) == 0 || (e[3]>>16) >= 0xff00) continue;
            syms[nsyms++] = (Sym){ e[1], e[2], strdup(nm) }; } }
    qsort(syms, nsyms, sizeof(Sym), symcmp); free(d);
}
static const Sym *find_sym(u32 a);
static double now_ms(void);
static double o_keygap, kg_last; static u32 kg_pc[2000]; static int kg_n;
static void key_gap(u32 pc) {
    double t = now_ms(); if (pc) { if (t - kg_last > 3 && kg_n < 2000) kg_pc[kg_n++] = pc; return; }
    if (t - kg_last > o_keygap) { printf("KEYGAP %.0f ms at %.0f:", t - kg_last, t); const char *nm[2000]; int ct[2000], n = 0;
        for (int i = 0; i < kg_n; i++) { const Sym *y = find_sym(kg_pc[i]); const char *q = y ? y->name : "translated code"; int j = 0; while (j < n && strcmp(nm[j], q)) j++; if (j == n) { nm[n] = q; ct[n++] = 0; } ct[j]++; }
        for (int k = 0; k < 5; k++) { int b = -1; for (int j = 0; j < n; j++) if (ct[j] > 0 && (b < 0 || ct[j] > ct[b])) b = j; if (b < 0) break; printf(" %s %d,", nm[b], ct[b]); ct[b] = 0; } printf("\n"); }
    kg_last = t; kg_n = 0; }
static const Sym *find_sym(u32 a) {
    if (a < load_base || a >= load_base + load_size) return NULL;
    a -= load_base; int lo = 0, hi = nsyms;
    while (hi - lo > 1) { int m = (lo + hi) / 2; if (syms[m].addr <= a) lo = m; else hi = m; }
    return nsyms ? &syms[lo] : NULL; }
static u32 sym_addr(const char *name, u32 size) {
    for (int i = 0; i < nsyms; i++) if (!strcmp(syms[i].name, name) && (!size || syms[i].size == size)) return syms[i].addr + load_base;
    return 0; }
static const char *where(u32 a) { static char b[4][128]; static int k; char *s = b[k++ & 3];
    const Sym *y = find_sym(a);
    if (y) snprintf(s, 128, "%s+0x%x", y->name, a - load_base - y->addr); else snprintf(s, 128, "0x%08x", a);
    return s; }

static u64 ticks32k(void) { return slept_ticks + (u64)(icount * (32768.0 / (o_mips * 1e6))); }
static double now_ms(void) { return ticks32k() * 1000.0 / 32768; }

static u32 peek32(u32 a) {
    if (a >= STK_BASE && a < STK_BASE + STK_SIZE - 3) return *(u32 *)(stk + (a - STK_BASE & ~3u));
    if (a >= RAM_BASE && a < RAM_BASE + RAM_SIZE - 3) return *(u32 *)(ram + (a - RAM_BASE & ~3u));
    return 0; }
static void dump_log(void);
static void die(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt); fflush(stdout);
    fprintf(stderr, "\n*** nsim STOP at %.1f ms, %llu instructions: ", now_ms(), (unsigned long long)icount);
    vfprintf(stderr, fmt, ap); va_end(ap);
    fprintf(stderr, "\n  pc %08x %s\n  lr %08x %s\n", cur_pc, where(cur_pc), r[14], where(r[14]));
    for (int i = 0; i < 14; i++) fprintf(stderr, "  r%-2d %08x%s", i, r[i], i % 4 == 3 ? "\n" : "");
    fprintf(stderr, "\n  stack:");
    int shown = 0;
    for (u32 a = r[13] & ~3u; a < STK_BASE + STK_SIZE && shown < 14; a += 4) { u32 v = peek32(a);
        if (v >= load_base && v < load_base + load_size && !(v & 3)) { u32 p = peek32(v - 4);
            if ((p & 0x0f000000) == 0x0b000000 || (p & 0x0ffffff0) == 0x012fff30) { fprintf(stderr, " %s", where(v)); shown++; } } }
    fprintf(stderr, "\n"); dump_log(); exit(3); }

/* ---- OS heap: first fit, everything tracked ---- */
#define RED 32
typedef struct HB { u32 addr, size; bool used, prog; u64 seq; struct HB *next; } HB;
static HB *heap; static u64 mseq; static u32 heap_now, heap_peak; static int nmalloc;
static void own(u32 a, u32 n, int v) { memset(owned + ((a - RAM_BASE) >> 3), v, (n + 7) >> 3); }
static u32 os_malloc(u32 n, bool prog) {
    u32 need = ((n + 7) & ~7u) + 2 * RED;
    if (n > RAM_SIZE) return 0;
    for (HB *b = heap; b; b = b->next) if (!b->used && b->size >= need) {
        if (b->size > need + 64) { HB *t = calloc(1, sizeof *t); *t = (HB){ b->addr + need, b->size - need, false, false, 0, b->next }; b->next = t; b->size = need; }
        b->used = true; b->prog = prog; b->seq = ++mseq; heap_now += b->size; if (heap_now > heap_peak) heap_peak = heap_now; nmalloc++;
        memset(ram + b->addr - RAM_BASE, 0xA5, b->size); memset(dirty + ((b->addr - RAM_BASE) >> 5), 1, (b->size >> 5) + 1);
        own(b->addr + RED, n, 1); *(u32 *)(ram + b->addr - RAM_BASE) = n;
        return b->addr + RED; }
    return 0; }
static HB *hb_find(u32 p) { for (HB *b = heap; b; b = b->next) if (b->used && b->addr + RED == p) return b; return NULL; }
static u32 hb_req(HB *b) { return *(u32 *)(ram + b->addr - RAM_BASE); }
static void os_free(u32 p) {
    if (!p) return;
    HB *b = hb_find(p); if (!b) die("free of 0x%08x, which is not an allocated block", p);
    own(b->addr, b->size, 0); b->used = false; heap_now -= b->size;
    memset(ram + b->addr - RAM_BASE, 0xDD, b->size);
    for (HB *c = heap; c; c = c->next) while (c->next && !c->used && !c->next->used) { HB *t = c->next; c->size += t->size; c->next = t->next; free(t); } }

/* ---- hardware ---- */
static u16 keys[8]; static bool on_key;
static struct { bool touch, press; int x, y; } pad;
static u32 t1[4] = { 0x1000, 0, 0x62, 0 }, t1_clk = 1, t1_saved[3]; static u64 t1_start; static u32 t1_startval = 0xFFFFFF00u;
static u32 t2_load = 0x20, t2_ctrl = 0xE2; static u64 t2_start;
static u32 vic_mask = 0x00190008, lcd_ctrl = 0x1892D, lcd_ctrl0;
static bool fb_dirty; static u64 blits;
static u32 t1_value(void) { return (t1[2] & 0x80) ? t1_startval - (u32)(ticks32k() - t1_start) : t1_startval; }
static u32 io_read(u32 a, int sz) {
    if (a >= 0x900E0010 && a < 0x900E0020) { if (o_keygap) key_gap(0); u32 i = (a - 0x900E0010) / 2; return sz == 4 ? keys[i] | (u32)keys[i + 1] << 16 : keys[i]; }
    switch (a) {
    case 0x900C0000: return t1[0]; case 0x900C0004: { static u64 nr; if (o_clkstop && now_ms() > o_clkstop) { static u32 st; if (!st) st = t1_value(); return st; } return t1_value() + (o_glitch && ++nr % o_glitch == 0 && now_ms() > 12000 ? 1 : 0); } case 0x900C0008: return t1[2]; case 0x900C0080: return t1_clk;
    case 0x900D0000: return t2_load; case 0x900D0008: return t2_ctrl;
    case 0x900D0010: return (t2_ctrl & 0x80) && ticks32k() - t2_start >= t2_load;
    case 0x90090000: return 1798300000u + (u32)(now_ms() / 1000);
    case 0x900A0000: return 0x202;
    case 0xC0000010: return FB_ADDR; case 0xC0000018: return lcd_ctrl;
    case 0xDC000008: case 0xDC000010: return vic_mask;
    case 0x90140810: return on_key ? 0 : 0x100; }
    die("read of unmodelled hardware register 0x%08x", a); }
static void io_write(u32 a, u32 v, int sz) {
    (void)sz;
    switch (a) {
    case 0x900C0000: t1[0] = v; t1_startval = v; t1_start = ticks32k(); return;
    case 0x900C0008: { u32 cur = t1_value(); t1[2] = v; t1_startval = cur; t1_start = ticks32k(); return; }
    case 0x900C000C: return; case 0x900C0080: t1_clk = v; return;
    case 0x900D0000: t2_load = v; t2_start = ticks32k(); return;
    case 0x900D0008: if ((v & 0x80) && !(t2_ctrl & 0x80)) t2_start = ticks32k(); t2_ctrl = v; return;
    case 0x900D000C: return;
    case 0xC0000018: lcd_ctrl = v; return;
    case 0xDC000008: case 0xDC000010: vic_mask = v; return; case 0xDC00000C: case 0xDC000014: vic_mask &= ~v; return; }
    die("write of 0x%x to unmodelled hardware register 0x%08x", v, a); }

static inline u8 *mem(u32 a, int sz, bool wr) {
    u32 o = a - RAM_BASE;
    if (__builtin_expect(o < RAM_SIZE, 1)) {
        if (__builtin_expect(!owned[o >> 3], 0)) die("%s of %d bytes at 0x%08x, which the program does not own", wr ? "write" : "read", sz, a);
        if (wr) dirty[o >> 5] = 1;
        return ram + o; }
    o = a - STK_BASE;
    if (o < STK_SIZE) { if (a < stk_low) stk_low = a; return stk + o; }
    if (a >= STK_BASE - (1u << 20) && a < STK_BASE) die("stack overflow (address 0x%08x)", a);
    if (a >= 0x90000000u) return NULL;
    die("%s of %d bytes at bad address 0x%08x", wr ? "write" : "read", sz, a); }
#define ALIGN(a, n) if (__builtin_expect((a) & ((n) - 1), 0)) die("misaligned %d-byte access at 0x%08x", n, a)
static inline u32 rd32(u32 a) { ALIGN(a, 4); u8 *p = mem(a, 4, false); return p ? *(u32 *)p : io_read(a, 4); }
static inline u32 rd16(u32 a) { ALIGN(a, 2); u8 *p = mem(a, 2, false); return p ? *(u16 *)p : io_read(a, 2); }
static inline u32 rd8(u32 a) { u8 *p = mem(a, 1, false); return p ? *p : io_read(a & ~3u, 4) >> (a & 3) * 8 & 255; }
static inline void wr32(u32 a, u32 v) { ALIGN(a, 4); u8 *p = mem(a, 4, true); if (p) *(u32 *)p = v; else io_write(a, v, 4); }
static inline void wr16(u32 a, u32 v) { ALIGN(a, 2); u8 *p = mem(a, 2, true); if (p) *(u16 *)p = v; else io_write(a, v, 2); }
static inline void wr8(u32 a, u32 v) { u8 *p = mem(a, 1, true); if (p) *p = v; else io_write(a, v, 1); }
/* a host pointer to n bytes the program owns */
static u8 *span(u32 a, u32 n, bool wr) {
    if (!n) return stk; for (u32 x = a & ~7u; x < a + n; x += 8) if (!mem(x < a ? a : x, 1, wr)) die("OS call given hardware address 0x%08x", a);
    return mem(a, 1, wr); }
static const char *str(u32 a) { static char b[4][1024]; static int k; char *s = b[k++ & 3]; int i;
    for (i = 0; i < 1023; i++) if (!(s[i] = rd8(a + i))) break; s[i] = 0; return s; }

/* ---- caches ---- */
typedef struct { u32 insn; u8 op, cond, rd, rn, rm, rs, sh, fl; u32 imm; } Dec;   /* 16 bytes */
static Dec *ipages[RAM_SIZE >> 12];
static void clean_line(u32 a) { u32 o = (a - RAM_BASE) & ~31u; if (a - RAM_BASE < RAM_SIZE && dirty[o >> 5]) { memcpy(mainmem + o, ram + o, 32); dirty[o >> 5] = 0; } }
static void clean_all(void) { for (u32 o = 0; o < RAM_SIZE; o += 32) if (dirty[o >> 5]) { memcpy(mainmem + o, ram + o, 32); dirty[o >> 5] = 0; } }
static void inval_line(u32 a) { u32 o = a - RAM_BASE; if (o < RAM_SIZE && ipages[o >> 12]) memset(&ipages[o >> 12][(o & 0xfe0) >> 2], 0, 8 * sizeof(Dec)); }
static void inval_all(void) { for (u32 i = 0; i < RAM_SIZE >> 12; i++) if (ipages[i]) memset(ipages[i], 0, 1024 * sizeof(Dec)); }
static u64 icache_flushes;

/* ---- files ---- */
typedef struct { FILE *f; u32 tok; char name[256]; bool wr; int last; } SF;
static SF sfs[32]; static int files_open;
static void host_path(const char *p, char *out) {
    if (!strncmp(p, "/documents", 10)) p += 10; else if (p[0] == '/') { snprintf(out, 1024, "/nonexistent%s", p); return; }
    snprintf(out, 1024, "%s/%s", o_root, p); }
static SF *sf_get(u32 t) { for (int i = 0; i < 32; i++) if (sfs[i].f && sfs[i].tok == t) return &sfs[i]; die("file operation on bad handle 0x%x", t); }
typedef struct { DIR *d; u32 ent; } SD; static SD sds[8];
static u32 docs_str, errno_ptr, task_ptr, keypad_ptr; static char logbuf[1 << 16]; static size_t loglen;
static void simlog(const char *fmt, ...) { char b[1024]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap); if (!o_quiet) printf("[%9.1f] %s\n", now_ms(), b); }
static void dump_log(void) { u32 b = sym_addr("log_buf", 0), l = sym_addr("log_len", 0); (void)loglen; (void)logbuf;
    if (b && l) { u32 n = peek32(l); if (n && n < 8193) { fprintf(stderr, "--- program log ---\n"); fwrite(ram + b - RAM_BASE, 1, n, stderr); fprintf(stderr, "-------------------\n"); } } }

static void lcd_blit(u32 src) { u16 *s = (u16 *)span(src, 153600, false), *d = (u16 *)(ram + FB_ADDR - RAM_BASE); memcpy(d, s, 153600); blits++; fb_dirty = true;
    icount += 320 * 240 * 4; }
static void shot(const char *name) { char p[1200]; snprintf(p, sizeof p, "%s/%s.ppm", o_shotdir, name); FILE *f = fopen(p, "wb"); if (!f) { perror(p); exit(2); }
    fprintf(f, "P6 320 240 255\n"); u16 *d = (u16 *)(ram + FB_ADDR - RAM_BASE);
    for (int i = 0; i < 76800; i++) { u16 c = d[i]; fputc((c >> 11) * 255 / 31, f); fputc((c >> 5 & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f); }
    fclose(f); simlog("screenshot %s", name); }

#include "syscall-list.h"   /* from the Ndless SDK; see build.sh */
#define STAGE0
#include "syscall-addrs.h"

static u32 swi(u32 nr) {
    u32 a = r[0], b = r[1], c = r[2], d = r[3];
    if (nr < 0x200000 && !syscall_addrs[o_osid][nr] && nr != e_keypad_type) die("OS call %u does not exist on this OS version", nr);
    switch (nr) {
    case e_malloc: return os_malloc(a, true);
    case e_free: os_free(a); return 0;
    case e_calloc: { u32 p = os_malloc(a * b, true); if (p) memset(ram + p - RAM_BASE, 0, a * b); return p; }
    case e_realloc: { if (!a) return os_malloc(b, true); HB *h = hb_find(a); if (!h) die("realloc of bad block 0x%08x", a); u32 o = hb_req(h), p = os_malloc(b, true); if (!p) return 0; memcpy(ram + p - RAM_BASE, ram + a - RAM_BASE, o < b ? o : b); os_free(a); return p; }
    case e_memset: memset(span(a, c, true), b, c); return a;
    case e_memcpy: memcpy(span(a, c, true), span(b, c, false), c); return a;
    case e_puts: simlog("puts: %s", str(a)); return 0;
    case e_ascii2utf16: { const char *s = str(b); for (u32 i = 0; i < c / 2; i++) { wr16(a + i * 2, (u8)s[i]); if (!s[i]) break; } return 0; }
    case e_show_dialog_box2_: { char t[512]; u32 i; for (i = 0; i < 511 && (t[i] = rd16(c + i * 2)); i++); t[i] = 0; simlog("OS DIALOG: %s", t); return 0; }
    case e_TCT_Local_Control_Interrupts: return 0xC0;
    case e_TCC_Current_Task_Pointer: return task_ptr;
    case e_get_documents_dir: return docs_str;
    case e_errno_addr | __SYSCALLS_ISVAR: case e_errno_addr: return errno_ptr;
    case e_stdin | __SYSCALLS_ISVAR: return 1; case e_stdout | __SYSCALLS_ISVAR: return 2; case e_stderr | __SYSCALLS_ISVAR: return 3;
    case e_keypad_type | __SYSCALLS_ISVAR: return keypad_ptr;
    case e_stat: { char p[1024]; struct stat st; host_path(str(a), p); if (stat(p, &st)) return -1; if (S_ISREG(st.st_mode) == 0 && S_ISDIR(st.st_mode) == 0) return -1;
        memset(span(b, 36, true), 0, 36); wr32(b + 8, S_ISDIR(st.st_mode) ? 0040777 : 0100777); wr32(b + 20, st.st_size); return 0; }
    case e_fopen: { char p[1024]; const char *n = str(a), *m = str(b); host_path(n, p); FILE *f = fopen(p, m); if (!f) return 0;
        for (int i = 0; i < 32; i++) if (!sfs[i].f) { static u32 tk = 0x10200000; sfs[i] = (SF){ f, tk += 64, "", m[0] != 'r' || strchr(m, '+'), 0 }; snprintf(sfs[i].name, 256, "%s", n); files_open++; return sfs[i].tok; }
        die("too many open files"); }
    case e_fclose: { SF *s = sf_get(a); fclose(s->f); s->f = NULL; files_open--; return 0; }
    case e_fread: { SF *s = sf_get(d); if (s->last == 2) die("read after write without seek on %s", s->name); s->last = 1; u32 n = b * c; icount += n / 2 + 2000; u32 g = fread(span(a, n, true), 1, n, s->f); return b ? g / b : 0; }
    case e_fwrite: { SF *s = sf_get(d); if (!s->wr) die("write to read-only file %s", s->name); if (s->last == 1) die("write after read without seek on %s", s->name); s->last = 2; u32 n = b * c; icount += n + 4000;
        if (o_disk_free >= 0) { if (o_disk_free < (long)n) n = o_disk_free; o_disk_free -= n; }
        u32 g = fwrite(span(a, n, false), 1, n, s->f); return b ? g / b : 0; }
    case e_fseek: { SF *s = sf_get(a); s->last = 0; return fseek(s->f, (s32)b, c); }
    case e_ftell: return ftell(sf_get(a)->f);
    case e_fflush: { SF *s = sf_get(a); s->last = 0; icount += 1000000; return fflush(s->f); }
    case e_opendir: { char p[1024]; host_path(str(a), p); DIR *x = opendir(p); if (!x) return 0; for (int i = 0; i < 8; i++) if (!sds[i].d) { sds[i].d = x; if (!sds[i].ent) sds[i].ent = os_malloc(300, false); return 0x10300000 + i * 16; } die("dirs"); }
    case e_readdir: { SD *s = &sds[(a - 0x10300000) / 16]; if (a - 0x10300000 >= 128 || !s->d) die("bad DIR"); struct dirent *e = readdir(s->d); if (!e) return 0; snprintf((char *)ram + s->ent - RAM_BASE, 300, "%s", e->d_name); return s->ent; }
    case e_closedir: { SD *s = &sds[(a - 0x10300000) / 16]; if (!s->d) die("bad DIR"); closedir(s->d); s->d = NULL; return 0; }
    case e_touchpad_write: return !o_nopad;
    case e_touchpad_read: { n_pad++; icount += 40000; if (o_nopad) return 0;
        if (a == 4 && b == 7) { wr8(c, 0x09); wr8(c + 1, 0x18); wr8(c + 2, 0x06); wr8(c + 3, 0x9B); return 1; }
        if (a == 0 && b == 10) { u8 q[11] = { pad.touch, pad.touch ? 60 : 0, pad.x >> 8, pad.x, pad.y >> 8, pad.y, 0, 0, 0, 0, pad.press }; memcpy(span(c, 11, true), q, 11); return 1; }
        return 0; }
    case e_nl_hwtype: return 1; case e_nl_hwsubtype: return 2; case e_nl_ndless_rev: return 2023; case e_nl_isstartup: return 0;
    case e__nl_hassyscall: return a <= 376 && (syscall_addrs[o_osid][a] || a == e_keypad_type);
    case e_nl_lcd_type: return 0; case e_nl_lcd_blit: return TRAP_BLIT;
    case e_nl_lcd_init: lcd_ctrl = (lcd_ctrl & ~0xEu) | 0xC; simlog("lcd_init(%d)", (s32)a); return 1;
    }
    die("OS call %u (0x%x) is not modelled", nr & 0xfffff, nr); }

/* ---- scripted input ---- */
static const struct { const char *n; u8 row, bit; } knames[] = {
    {"ret",0,0},{"enter",0,1},{"neg",0,3},{"space",0,4},{"z",0,5},{"y",0,6},{"0",0,7},{"?",0,8},
    {"x",1,0},{"w",1,1},{"v",1,2},{"3",1,3},{"u",1,4},{"t",1,5},{"s",1,6},{"1",1,7},{"pi",1,8},{"trig",1,9},{"tenx",1,10},
    {"r",2,0},{"q",2,1},{"p",2,2},{"6",2,3},{"o",2,4},{"n",2,5},{"m",2,6},{"4",2,7},{"ee",2,8},{"sq",2,9},
    {"l",3,0},{"k",3,1},{"j",3,2},{"9",3,3},{"i",3,4},{"h",3,5},{"g",3,6},{"7",3,7},{"/",3,8},{"ex",3,9},
    {"f",4,0},{"e",4,1},{"d",4,2},{"c",4,4},{"b",4,5},{"a",4,6},{"=",4,7},{"*",4,8},{"^",4,9},
    {"var",5,1},{"-",5,2},{")",5,3},{".",5,4},{"(",5,5},{"5",5,6},{"cat",5,7},{"frac",5,8},{"del",5,9},{"pad",5,10},
    {"flag",6,0},{"+",6,2},{"doc",6,3},{"2",6,4},{"menu",6,5},{"8",6,6},{"esc",6,7},{"tab",6,9},{"shift",7,8},{"ctrl",7,9},{",",7,10} };
static const struct { char c; const char *k; bool sh; } kchars[] = {
    {' ',"space",0},{'\n',"enter",0},{'\\',"pi",0},{'|',"pi",1},{':',"ee",0},{';',"ee",1},{'"',"ex",0},{'\'',"ex",1},{'_',"neg",0},{'~',"neg",1},
    {'?',"?",0},{'!',"?",1},{'>',".",1},{'<',",",1},{'&',"trig",0},{'#',"trig",1},{'$',"tenx",0},{'%',"tenx",1},{'@',"sq",0},{'[',"(",1},{']',")",1},{'{',"frac",0},{'}',"frac",1} };
static void key(const char *n, bool down) { for (size_t i = 0; i < sizeof knames / sizeof *knames; i++) if (!strcmp(knames[i].n, n)) { if (down) keys[knames[i].row] |= 1 << knames[i].bit; else keys[knames[i].row] &= ~(1 << knames[i].bit); return; }
    fprintf(stderr, "script: unknown key '%s'\n", n); exit(2); }
static char *sc_lines[2000]; static int sc_n, sc_i; static double sc_t; static u64 next_ev; static int ty_pos = -1; static bool ty_down; static double wait_until; static int fails;
/* --key-gaps=MS: report every stretch longer than MS in which the program does not look at the keypad, and where it spent it */
static bool screen_has(const char *w) {
    static u32 cells, cols, rows; if (!cells) { cells = sym_addr("cells", 64000); cols = sym_addr("cols", 4); rows = sym_addr("rows", 4); if (!cells || !cols || !rows) { fprintf(stderr, "no cells symbol\n"); exit(2); } }
    int nc = peek32(cols), nr = peek32(rows); size_t l = strlen(w); if (nc <= 0 || nr <= 0 || nc * nr > 16000) return false;
    for (int y = 0; y < nr; y++) { char ln[200]; for (int x = 0; x < nc && x < 199; x++) ln[x] = ram[cells - RAM_BASE + (y * nc + x) * 4]; ln[nc < 199 ? nc : 199] = 0; for (int x = 0; x < nc; x++) if (!ln[x]) ln[x] = ' '; if (l && strstr(ln, w)) return true; }
    return false; }
static void dump_text(void) { u32 cells = sym_addr("cells", 64000); int nc = peek32(sym_addr("cols", 4)), nr = peek32(sym_addr("rows", 4)); if (nc <= 0 || nr <= 0 || nc * nr > 16000) return;
    printf("--- text screen %dx%d ---\n", nc, nr); for (int y = 0; y < nr; y++) { char ln[200]; int e = 0; for (int x = 0; x < nc && x < 199; x++) { u8 ch = ram[cells - RAM_BASE + (y * nc + x) * 4]; ln[x] = ch >= 32 && ch < 127 ? ch : ch ? '#' : ' '; if (ln[x] != ' ') e = x + 1; } ln[e] = 0; if (e) printf("%2d|%s\n", y, ln); } printf("---\n"); }
/* returns when the next event is not due yet */
static void script_step(void) {
    double t = now_ms();
    while (sc_i < sc_n) {
        if (t < sc_t) break;
        char *l = sc_lines[sc_i], cmd[32] = "", a1[256] = ""; int p = 0; sscanf(l, "%31s %n", cmd, &p); char *rest = l + p; sscanf(rest, "%255s", a1);
        if (!strcmp(cmd, "wait")) { sc_t = t + atof(a1); sc_i++; continue; }
        if (!strcmp(cmd, "down")) key(a1, true); else if (!strcmp(cmd, "up")) key(a1, false);
        else if (!strcmp(cmd, "key")) { if (!ty_down) { key(a1, true); ty_down = true; sc_t = t + 70; continue; } key(a1, false); ty_down = false; sc_t = t + 70; }
        else if (!strcmp(cmd, "type")) { if (ty_pos < 0) ty_pos = 0; char ch = rest[ty_pos]; if (ch == '~' && rest[ty_pos + 1] == 'n') ch = '\n'; int adv = ch == '\n' && rest[ty_pos] == '~' ? 2 : 1;
            if (!ch) { ty_pos = -1; sc_i++; continue; }
            const char *k = NULL; bool sh = false; char one[2] = { (char)tolower(ch), 0 }; for (size_t i = 0; i < sizeof kchars / sizeof *kchars; i++) if (kchars[i].c == ch) { k = kchars[i].k; sh = kchars[i].sh; }
            if (!k) { k = one; sh = isupper((unsigned char)ch); }
            if (!ty_down) { if (sh) key("shift", true); key(k, true); ty_down = true; sc_t = t + 60; continue; }
            key(k, false); if (sh) key("shift", false); ty_down = false; ty_pos += adv; sc_t = t + 60; continue; }
        else if (!strcmp(cmd, "shot")) shot(a1); else if (!strcmp(cmd, "text")) dump_text();
        else if (!strcmp(cmd, "pad")) { int x, y, tc, pr; sscanf(rest, "%d %d %d %d", &x, &y, &tc, &pr); pad.x = x; pad.y = y; pad.touch = tc; pad.press = pr; }
        else if (!strcmp(cmd, "expect")) { /* expect <ms> <text> */ int q = 0; double ms = 0; sscanf(rest, "%lf %n", &ms, &q); if (screen_has(rest + q)) simlog("found: %s", rest + q); else { if (!wait_until) wait_until = t + ms; if (t < wait_until) { sc_t = t + 50; break; } printf("FAIL: text not seen within %.0f ms: %s\n", ms, rest + q); dump_text(); shot("fail"); fails++; } wait_until = 0; }
        else if (!strcmp(cmd, "echo")) simlog("%s", rest);
        else if (!strcmp(cmd, "quit")) { /* leave QEMU through its own menu */ static const char *q[] = { "wait 100", "key doc", "wait 400", "key q", "wait 100", "key enter", "wait 400", "key enter", "wait 3000", "echo still running after quit", "stop1" };
            int m = sizeof q / sizeof *q; memmove(sc_lines + sc_i + 1 + m, sc_lines + sc_i + 1, sizeof(char *) * (sc_n - sc_i - 1)); for (int k = 0; k < m; k++) sc_lines[sc_i + 1 + k] = strdup(q[k]); sc_n += m; }
        else if (!strcmp(cmd, "stop1")) { fails++; printf("RESULT: did not quit\n"); dump_text(); shot("fail"); exit(1); }
        else if (!strcmp(cmd, "stop")) { printf("script stop\n"); dump_text(); exit(fails ? 1 : 0); }
        else if (cmd[0] && cmd[0] != '#') { fprintf(stderr, "script: unknown command %s\n", cmd); exit(2); }
        sc_i++; }
    if (o_script && sc_i >= sc_n) { static double endt; if (!endt) endt = t; if (t > endt + 5000) { printf("RESULT: script over, program still running (%d failed)\n", fails); exit(fails ? 1 : 0); } } }

/* ---- instruction set ---- */
enum { OP_NONE, OP_DP_IMM, OP_DP_SHI, OP_DP_SHR, OP_MUL, OP_MULL, OP_LDR_I, OP_LDR_R, OP_HX, OP_LDM, OP_B, OP_BL, OP_BX, OP_BLXR, OP_CLZ, OP_DSP, OP_QADD, OP_SWI, OP_CP15, OP_MRS, OP_MSR, OP_NOP, OP_SWP, OP_ADD_I, OP_MOV_R, OP_CMP_I, OP_SUB_I, OP_MOV_I, OP_LDRW, OP_STRW };
static void decode(Dec *d, u32 i, u32 pc) {
    d->insn = i; d->cond = i >> 28; d->rd = i >> 12 & 15; d->rn = i >> 16 & 15; d->rm = i & 15; d->rs = i >> 8 & 15; d->sh = i >> 5 & 3; d->fl = i >> 20 & 1; d->imm = 0;
    if (d->cond == 15) { if ((i & 0x0D70F000) == 0x0550F000) { d->op = OP_NOP; d->cond = 14; return; } cur_pc = pc; die("unsupported instruction %08x (Thumb call?)", i); }
    u32 k = i >> 25 & 7;
    if (k == 0 && (i & 0x90) == 0x90) {
        u32 h = i >> 5 & 3;
        if (h) { d->op = OP_HX; d->imm = (i >> 4 & 0xF0) | (i & 15); return; }
        if ((i & 0x0FC000F0) == 0x90) { d->op = OP_MUL; return; }
        if ((i & 0x0F8000F0) == 0x00800090) { d->op = OP_MULL; return; }
        if ((i & 0x0FB00FF0) == 0x01000090) { d->op = OP_SWP; return; }
        cur_pc = pc; die("undefined instruction %08x", i); }
    if (k == 0 && (i & 0x01900000) == 0x01000000) {
        if ((i & 0x0FFFFFF0) == 0x012FFF10) { d->op = OP_BX; return; } if ((i & 0x0FFFFFF0) == 0x012FFF30) { d->op = OP_BLXR; return; }
        if ((i & 0x0FFF0FF0) == 0x016F0F10) { d->op = OP_CLZ; return; } if ((i & 0x0F900FF0) == 0x01000050) { d->op = OP_QADD; return; }
        if ((i & 0x0F900090) == 0x01000080) { d->op = OP_DSP; return; } if ((i & 0x0FBF0FFF) == 0x010F0000) { d->op = OP_MRS; return; }
        if ((i & 0x0FB0FFF0) == 0x0120F000) { d->op = OP_MSR; return; } cur_pc = pc; die("undefined instruction %08x", i); }
    if (k == 0 || k == 1) {
        if (k == 1) { if ((i & 0x01900000) == 0x01000000) { cur_pc = pc; die("undefined instruction %08x", i); }
            u32 ro = (i >> 8 & 15) * 2, v = i & 255; d->imm = ro ? v >> ro | v << (32 - ro) : v; d->rs = ro; d->op = OP_DP_IMM; u32 o = i >> 21 & 15;
            if (d->rd != 15 && !d->fl) { if (o == 4 && d->rn != 15) d->op = OP_ADD_I; else if (o == 2 && d->rn != 15) d->op = OP_SUB_I; else if (o == 13) d->op = OP_MOV_I; }
            if (o == 10) d->op = OP_CMP_I; return; }
        if (i & 0x10) { d->op = OP_DP_SHR; return; } d->imm = i >> 7 & 31; d->op = OP_DP_SHI; if ((i & 0x0FF00FF0) == 0x01A00000 && d->rd != 15 && d->rm != 15) d->op = OP_MOV_R; return; }
    if (k == 2) { d->imm = i & 0xFFF; d->op = OP_LDR_I; if ((i & 0x01600000) == 0x01000000 && d->rd != 15 && d->rn != 15) { if (!(i & 0x800000)) d->imm = -d->imm; d->op = d->fl ? OP_LDRW : OP_STRW; } return; }
    if (k == 3) { if (i & 0x10) { cur_pc = pc; die("undefined instruction %08x", i); } d->imm = i >> 7 & 31; d->op = OP_LDR_R; return; }
    if (k == 4) { d->op = OP_LDM; return; }
    if (k == 5) { d->imm = (u32)((s32)(i << 8) >> 6) + pc + 8; d->op = i & 0x01000000 ? OP_BL : OP_B; return; }
    if ((i & 0x0F000000) == 0x0F000000) { d->op = OP_SWI; d->imm = i & 0xFFFFFF; return; }
    if ((i & 0x0F000F10) == 0x0E000F10) { d->op = OP_CP15; return; }
    cur_pc = pc; die("undefined instruction %08x", i); }

static u64 prof[20000]; static u64 last_script;
#define ROR(v, n) ((v) >> (n) | (v) << (32 - (n)))
static inline u32 shift_imm(u32 v, int t, u32 n, bool *co) {
    switch (t) { case 0: if (!n) return v; *co = v >> (32 - n) & 1; return v << n;
    case 1: if (!n) { *co = v >> 31; return 0; } *co = v >> (n - 1) & 1; return v >> n;
    case 2: if (!n) { *co = v >> 31; return (s32)v >> 31; } *co = v >> (n - 1) & 1; return (s32)v >> n;
    default: if (!n) { u32 x = (u32)*co << 31 | v >> 1; *co = v & 1; return x; } *co = v >> (n - 1) & 1; return ROR(v, n); } }
static inline u32 shift_reg(u32 v, int t, u32 n, bool *co) {
    n &= 255; if (!n) return v;
    switch (t) { case 0: if (n < 32) { *co = v >> (32 - n) & 1; return v << n; } *co = n == 32 ? v & 1 : 0; return 0;
    case 1: if (n < 32) { *co = v >> (n - 1) & 1; return v >> n; } *co = n == 32 ? v >> 31 : 0; return 0;
    case 2: if (n < 32) { *co = v >> (n - 1) & 1; return (s32)v >> n; } *co = v >> 31; return (s32)v >> 31;
    default: n &= 31; if (!n) { *co = v >> 31; return v; } *co = v >> (n - 1) & 1; return ROR(v, n); } }
static inline bool cond_ok(int c) { switch (c) { case 0: return Z; case 1: return !Z; case 2: return C; case 3: return !C; case 4: return N; case 5: return !N; case 6: return V; case 7: return !V;
    case 8: return C && !Z; case 9: return !C || Z; case 10: return N == V; case 11: return N != V; case 12: return !Z && N == V; case 13: return Z || N != V; default: return true; } }
static void branch(u32 *pc, u32 t) { if (t & 1) die("jump to Thumb code at 0x%08x", t); if (t & 2) die("jump to misaligned address 0x%08x", t); *pc = t; }
static inline s32 sat(s64 v) { return v > INT32_MAX ? INT32_MAX : v < INT32_MIN ? INT32_MIN : v; }

static u32 garbage(void) { static u32 g = 0xBAD00001; return g = g * 1103515245 + 12345; }

static void run(u32 entry) {
    u32 pc = entry; next_ev = 0;
    for (;;) {
        if (__builtin_expect(icount >= next_ev, 0)) { if (sc_n) script_step(); if (o_keygap) key_gap(pc); next_ev = icount + (u64)(o_mips * 1000); if (o_maxinsn && icount > o_maxinsn) { dump_text(); shot("timeout"); die("instruction limit reached"); } }
        u32 o = pc - RAM_BASE;
        if (__builtin_expect(o >= RAM_SIZE, 0)) { cur_pc = pc; die("jump to 0x%08x", pc); }
        if (__builtin_expect(o < 0x100000, 0)) { if (pc == TRAP_EXIT) return; if (pc == TRAP_BLIT) { lcd_blit(r[0]); r[1] = garbage(); r[2] = garbage(); r[3] = garbage(); r[12] = garbage(); pc = r[14]; continue; } cur_pc = pc; die("jump into the OS at 0x%08x", pc); }
        Dec *pg = ipages[o >> 12]; if (!pg) pg = ipages[o >> 12] = calloc(1024, sizeof(Dec));
        Dec *d = &pg[(o & 0xFFF) >> 2];
        if (__builtin_expect(!d->op, 0)) { cur_pc = pc; if (!owned[o >> 3]) die("executing memory the program does not own"); if (dirty[o >> 5] && *(u32 *)(ram + o) != *(u32 *)(mainmem + o)) die("instruction fetch from a line that was never cleaned"); decode(d, *(u32 *)(mainmem + o), pc); }
        if (__builtin_expect(d->insn != *(u32 *)(ram + o), 0)) { cur_pc = pc; die("stale instruction cache: runs %08x, memory has %08x", d->insn, *(u32 *)(ram + o)); }
        icount++; cur_pc = pc; if (o_prof && icount % 61 == 0) { const Sym *y = find_sym(pc); if (y) prof[y - syms]++; }
        u32 next = pc + 4;
        if (d->cond != 14 && !cond_ok(d->cond)) { pc = next; continue; }
        r[15] = pc + 8; u32 i = d->insn;
        switch (d->op) {
        case OP_ADD_I: r[d->rd] = r[d->rn] + d->imm; break;
        case OP_SUB_I: r[d->rd] = r[d->rn] - d->imm; break;
        case OP_MOV_I: r[d->rd] = d->imm; break;
        case OP_MOV_R: r[d->rd] = r[d->rm]; break;
        case OP_CMP_I: { u32 a = r[d->rn], x = a - d->imm; N = x >> 31; Z = !x; C = a >= d->imm; V = ((a ^ d->imm) & (a ^ x)) >> 31; break; }
        case OP_LDRW: r[d->rd] = rd32(r[d->rn] + d->imm); break;
        case OP_STRW: wr32(r[d->rn] + d->imm, r[d->rd]); break;
        case OP_DP_IMM: case OP_DP_SHI: case OP_DP_SHR: {
            bool co = C; u32 op2, a = r[d->rn];
            if (d->op == OP_DP_IMM) { op2 = d->imm; if (d->rs) co = op2 >> 31; }
            else if (d->op == OP_DP_SHI) op2 = shift_imm(r[d->rm], d->sh, d->imm, &co);
            else { if (d->rm == 15 || d->rn == 15 || d->rs == 15 || d->rd == 15) die("unpredictable: pc with register shift"); op2 = shift_reg(r[d->rm], d->sh, r[d->rs], &co); }
            u32 opc = i >> 21 & 15, x; bool nc = co, nv = V;
#define ADDF(p, q, ci) { u64 t = (u64)(p) + (u32)(q) + (ci); x = t; nc = t >> 32; nv = (~((p) ^ (q)) & ((p) ^ x)) >> 31; }
            switch (opc) {
            case 0: case 8: x = a & op2; break; case 1: case 9: x = a ^ op2; break;
            case 2: case 10: ADDF(a, ~op2, 1) break; case 3: ADDF(op2, ~a, 1) break;
            case 4: case 11: ADDF(a, op2, 0) break; case 5: ADDF(a, op2, C) break;
            case 6: ADDF(a, ~op2, C) break; case 7: ADDF(op2, ~a, C) break;
            case 12: x = a | op2; break; case 13: x = op2; break; case 14: x = a & ~op2; break; default: x = ~op2; }
            if (d->fl) { if (d->rd == 15 && (opc < 8 || opc > 11)) die("exception return instruction %08x", i); N = x >> 31; Z = !x; C = nc; V = nv; }
            if (opc < 8 || opc > 11) { if (d->rd == 15) branch(&next, x); else r[d->rd] = x; }
            break; }
        case OP_MUL: { u32 rd = d->rn; if (rd == d->rm) die("unpredictable: MUL with rd == rm"); if (rd == 15) die("mul pc"); u32 x = r[d->rm] * r[d->rs]; if (i & 0x200000) x += r[d->rd]; r[rd] = x; if (d->fl) { N = x >> 31; Z = !x; } break; }
        case OP_MULL: { u32 hi = d->rn, lo = d->rd; if (hi == lo || hi == d->rm || lo == d->rm) die("unpredictable: long multiply registers overlap"); u64 x = i & 0x400000 ? (u64)((s64)(s32)r[d->rm] * (s32)r[d->rs]) : (u64)r[d->rm] * r[d->rs]; if (i & 0x200000) x += (u64)r[hi] << 32 | r[lo]; r[lo] = x; r[hi] = x >> 32; if (d->fl) { N = x >> 63; Z = !x; } break; }
        case OP_LDR_I: case OP_LDR_R: {
            bool co = C; u32 off = d->op == OP_LDR_I ? d->imm : shift_imm(r[d->rm], d->sh, d->imm, &co); if (!(i & 0x800000)) off = -off;
            bool P = i >> 24 & 1, W = i >> 21 & 1; u32 a = r[d->rn]; if (P) a += off; if (!P && W) die("LDRT/STRT %08x", i);
            if ((W || !P) && (d->rn == 15 || d->rn == d->rd)) die("unpredictable writeback %08x", i);
            if (d->fl) { u32 v = i & 0x400000 ? rd8(a) : rd32(a); if (W || !P) r[d->rn] = P ? a : a + off; if (d->rd == 15) branch(&next, v); else r[d->rd] = v; }
            else { u32 v = d->rd == 15 ? pc + 12 : r[d->rd]; if (i & 0x400000) wr8(a, v & 255); else wr32(a, v); if (W || !P) r[d->rn] = P ? a : a + off; }
            break; }
        case OP_HX: {
            u32 off = i & 0x400000 ? d->imm : r[d->rm]; if (!(i & 0x800000)) off = -off; bool P = i >> 24 & 1, W = i >> 21 & 1; u32 a = r[d->rn]; if (P) a += off; bool wb = W || !P;
            if (wb && (d->rn == 15 || d->rn == d->rd)) die("unpredictable writeback %08x", i); if (d->rd == 15) die("halfword pc");
            if (d->fl) { u32 v = d->sh == 1 ? rd16(a) : d->sh == 2 ? (u32)(s32)(int8_t)rd8(a) : (u32)(s32)(int16_t)rd16(a); if (wb) r[d->rn] = P ? a : a + off; r[d->rd] = v; }
            else if (d->sh == 1) { wr16(a, r[d->rd] & 0xFFFF); if (wb) r[d->rn] = P ? a : a + off; }
            else { if (d->rd & 1) die("LDRD/STRD odd register"); ALIGN(a, 8); if (d->sh == 2) { u32 v0 = rd32(a), v1 = rd32(a + 4); if (wb) r[d->rn] = P ? a : a + off; r[d->rd] = v0; r[d->rd + 1] = v1; } else { wr32(a, r[d->rd]); wr32(a + 4, r[d->rd + 1]); if (wb) r[d->rn] = P ? a : a + off; } }
            break; }
        case OP_LDM: {
            if (i & 0x400000) die("LDM/STM with user registers"); u32 list = i & 0xFFFF; int n = __builtin_popcount(list); if (!n) die("empty LDM"); u32 b = r[d->rn]; bool U = i >> 23 & 1, P = i >> 24 & 1, W = i >> 21 & 1;
            u32 a = U ? b + (P ? 4 : 0) : b - 4 * n + (P ? 0 : 4), nb = U ? b + 4 * n : b - 4 * n;
            if (d->fl) { if (W && (list >> d->rn & 1)) die("unpredictable LDM writeback"); u32 t = 0; u32 v[16]; for (int k = 0; k < 16; k++) if (list >> k & 1) { v[k] = rd32(a); a += 4; } if (W) r[d->rn] = nb; for (int k = 0; k < 15; k++) if (list >> k & 1) r[k] = v[k]; if (list >> 15) { t = v[15]; branch(&next, t); } }
            else { for (int k = 0; k < 16; k++) if (list >> k & 1) { wr32(a, k == 15 ? pc + 12 : r[k]); a += 4; } if (W) r[d->rn] = nb; }
            icount += n / 2; break; }
        case OP_BL: r[14] = pc + 4; next = d->imm; break;
        case OP_B: next = d->imm; break;
        case OP_BX: branch(&next, r[d->rm]); break;
        case OP_BLXR: { u32 t = r[d->rm]; r[14] = pc + 4; branch(&next, t); break; }
        case OP_CLZ: r[d->rd] = r[d->rm] ? __builtin_clz(r[d->rm]) : 32; break;
        case OP_QADD: { s32 m = r[d->rm], n = r[d->rn]; u32 k = i >> 21 & 3; if (k & 2) n = sat((s64)n * 2); r[d->rd] = sat(k & 1 ? (s64)m - n : (s64)m + n); break; }
        case OP_DSP: { u32 k = i >> 21 & 3; s32 y = (i & 0x40) ? (s32)r[d->rs] >> 16 : (int16_t)r[d->rs]; s32 xh = (i & 0x20) ? (s32)r[d->rm] >> 16 : (int16_t)r[d->rm];
            if (k == 0) r[d->rn] = xh * y + r[d->rd]; else if (k == 3) r[d->rn] = xh * y; else if (k == 1) { s32 p = ((s64)(s32)r[d->rm] * y) >> 16; r[d->rn] = (i & 0x20) ? p : p + r[d->rd]; }
            else { u64 q = ((u64)r[d->rn] << 32 | r[d->rd]) + (s64)(xh * y); r[d->rd] = q; r[d->rn] = q >> 32; } break; }
        case OP_SWP: { u32 v = i & 0x400000 ? rd8(r[d->rn]) : rd32(r[d->rn]); if (i & 0x400000) wr8(r[d->rn], r[d->rm] & 255); else wr32(r[d->rn], r[d->rm]); r[d->rd] = v; break; }
        case OP_MRS: r[d->rd] = N << 31 | Z << 30 | C << 29 | V << 28 | 0xD3; break;
        case OP_MSR: if (i & 0x80000) { u32 v = r[d->rm]; N = v >> 31; Z = v >> 30 & 1; C = v >> 29 & 1; V = v >> 28 & 1; } break;
        case OP_NOP: break;
        case OP_SWI: { u32 v = swi(d->imm); icount += 60; r[0] = v; r[1] = garbage(); r[2] = garbage(); r[3] = garbage(); r[12] = garbage(); r[14] = garbage(); break; }
        case OP_CP15: { u32 crn = d->rn, crm = d->rm, o2 = i >> 5 & 7;
            if (crn == 7 && d->fl && crm == 10 && o2 == 3) { clean_all(); Z = true; }
            else if (crn == 7 && !d->fl) { u32 v = r[d->rd];
                if (crm == 10 && o2 == 1) clean_line(v); else if (crm == 5 && o2 == 1) { inval_line(v); icache_flushes++; } else if (crm == 5 && o2 == 0) inval_all();
                else if (crm == 7 && o2 == 0) { if (memchr(dirty, 1, RAM_SIZE >> 5)) die("data cache invalidated without cleaning it"); inval_all(); }
                else if (crm == 10 && o2 == 4) {} else if (crm == 14 && o2 == 1) { clean_line(v); }
                else if (crm == 0 && o2 == 4) { static u64 nw; n_wfi++; if (o_wfi_miss && ++nw >= o_wfi_miss) { printf("HUNG: the processor sleeps and no interrupt wakes it\n"); dump_text(); exit(1); } u64 e = t2_start + t2_load, n = ticks32k(); if ((t2_ctrl & 0x80) && e > n) { u64 left = e - n; double evms = sc_n && sc_i < sc_n ? sc_t - now_ms() : 1e9; u64 ev = evms > 0.1 ? (u64)(evms * 32.768) + 1 : 4; if (left > ev) left = ev; slept_ticks += left; next_ev = 0; } else if (!(t2_ctrl & 0x80)) die("waiting for an interrupt that cannot come"); }
                else die("cache operation c7,c%u,%u", crm, o2); }
            else die("coprocessor access %08x", i);
            break; }
        default: die("internal: op %d", d->op); }
        pc = next; } }

/* ---- loader: what ndless does with a Zehn file ---- */
#include <zlib.h>
static u32 load_tns(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(2); } fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f); u8 *d = malloc(n); if (fread(d, 1, n, f) != (size_t)n) exit(2); fclose(f);
    u32 *w = (u32 *)d; long s = -1; for (long i = 0; i < 20480 / 4 && i + 1 < n / 4; i++) if (w[i] == 0x6e68655a && w[i + 1] == 1) { s = i * 4; break; } if (s < 0) { fprintf(stderr, "no Zehn header\n"); exit(2); }
    u32 *h = (u32 *)(d + s); u32 fsize = h[2], nrel = h[3], nfl = h[4], extra = h[5], alloc = h[6], entry = h[7]; u32 *rel = h + 8; u8 *body = (u8 *)(rel + nrel + 2 * 0) + nfl * 4 + extra;
    u32 hdr = body - (u8 *)h, rem = alloc - hdr, remf = fsize - hdr; load_base = os_malloc(rem, false); if (!load_base) { fprintf(stderr, "no memory for the program\n"); exit(2); } load_size = rem; u8 *b = ram + load_base - RAM_BASE; memset(b, 0, rem);
    if (nrel && (rel[0] & 255) == 3 + 0 && 0) {}
    int start = 0; if (nrel && (rel[0] & 0xFF) == 4) start = 0;
    uLongf dl = rem; bool comp = false; for (u32 i = 0; i < nrel && i < 1; i++) { if (uncompress(b, &dl, body, remf) == Z_OK) comp = true; } if (!comp) { memset(b, 0, rem); memcpy(b, body, remf); }
    for (u32 i = start; i < nrel; i++) { u32 t = rel[i] & 255, off = rel[i] >> 8; if (i == 0 && comp) continue; u32 v; if (off >= rem) { fprintf(stderr, "bad reloc\n"); exit(2); }
        switch (t) { case 0: memcpy(&v, b + off, 4); v += load_base; memcpy(b + off, &v, 4); break; case 1: for (;; off += 4) { memcpy(&v, b + off, 4); if (v == 0xFFFFFFFF) break; v += load_base; memcpy(b + off, &v, 4); } break; case 2: v = 0; memcpy(b + off, &v, 4); break; case 3: case 4: break; default: fprintf(stderr, "reloc type %u\n", t); exit(2); } }
    if (o_elf) load_syms(o_elf); clean_all();
    if (!o_quiet) printf("loaded at %08x, %u KB in memory (%s), %u relocations\n", load_base, rem / 1024, comp ? "compressed" : "plain", nrel);
    free(d); return load_base + entry; }

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) { char *a = argv[i];
#define OPT(n) (!strncmp(a, n "=", sizeof(n)) && (a += sizeof(n)))
        if (OPT("--root")) o_root = a; else if (OPT("--elf")) o_elf = a; else if (OPT("--script")) o_script = a; else if (OPT("--arg")) o_arg = a; else if (OPT("--shots")) o_shotdir = a;
        else if (OPT("--key-gaps")) o_keygap = atof(a); else if (OPT("--mips")) o_mips = atof(a); else if (OPT("--heap")) o_heap = atof(a) * 1048576; else if (OPT("--frag")) o_frag = atoi(a); else if (OPT("--max-ms")) o_maxinsn = atof(a) * 1; else if (OPT("--stack-used")) o_stack_used = atoi(a);
        else if (OPT("--disk-free")) o_disk_free = atol(a); else if (OPT("--wfi-miss")) o_wfi_miss = atol(a); else if (OPT("--clock-stop")) o_clkstop = atol(a); else if (OPT("--glitch")) o_glitch = atol(a); else if (OPT("--osid")) o_osid = atoi(a); else if (!strcmp(a, "--quiet")) o_quiet = true; else if (!strcmp(a, "--prof")) o_prof = true; else if (!strcmp(a, "--no-pad")) o_nopad = true;
        else if (a[0] != '-') o_tns = a; else { fprintf(stderr, "unknown option %s\n", a); return 2; } }
    if (!o_tns) { fprintf(stderr, "usage: nsim [options] program.tns\n"); return 2; }
    if (o_maxinsn) o_maxinsn = o_maxinsn * o_mips * 1000;
    ram = calloc(1, RAM_SIZE); mainmem = calloc(1, RAM_SIZE); owned = calloc(1, RAM_SIZE >> 3); dirty = calloc(1, RAM_SIZE >> 5);
    if (o_heap > RAM_BASE + RAM_SIZE - HEAP_BASE) o_heap = RAM_BASE + RAM_SIZE - HEAP_BASE;
    heap = calloc(1, sizeof *heap); *heap = (HB){ HEAP_BASE, o_heap & ~63u, false, false, 0, NULL };
    u32 fr[64]; if (o_frag) { u32 hole = o_heap / (o_frag + 1); for (u32 i = 0; i < o_frag; i++) { u32 t = os_malloc(hole - 4096 - 64, false); fr[i] = os_malloc(4096, false); (void)t; sds[0].ent = 0; ((u32 *)fr)[i + 32] = t; } for (u32 i = 0; i < o_frag; i++) os_free(fr[i + 32]); }
    docs_str = os_malloc(32, false); strcpy((char *)ram + docs_str - RAM_BASE, "/documents/"); errno_ptr = os_malloc(4, false); task_ptr = os_malloc(256, false); keypad_ptr = os_malloc(4, false); ram[keypad_ptr - RAM_BASE] = 4;
    *(u32 *)(ram + task_ptr - RAM_BASE + 36) = STK_BASE; *(u32 *)(ram + task_ptr - RAM_BASE + 40) = STK_BASE + STK_SIZE; own(FB_ADDR, 320 * 240 * 2, 1);
    u32 entry = load_tns(o_tns);
    u32 av = os_malloc(16, false), a0 = os_malloc(256, false), a1 = os_malloc(256, false); strcpy((char *)ram + a0 - RAM_BASE, "/documents/ndless/qemu.tns"); int ac = 1; if (o_arg) { snprintf((char *)ram + a1 - RAM_BASE, 256, "%s", o_arg); ac = 2; }
    u32 *avp = (u32 *)(ram + av - RAM_BASE); avp[0] = a0; avp[1] = ac > 1 ? a1 : 0; avp[2] = 0; clean_all();
    if (o_script) { FILE *f = fopen(o_script, "r"); if (!f) { perror(o_script); return 2; } char l[1024]; while (fgets(l, sizeof l, f) && sc_n < 2000) { l[strcspn(l, "\r\n")] = 0; sc_lines[sc_n++] = strdup(l); } fclose(f); }
    lcd_ctrl0 = lcd_ctrl; t1_saved[0] = t1[0]; t1_saved[1] = t1[2]; t1_saved[2] = t1_clk; u32 t2l = t2_load, t2c = t2_ctrl, vm0 = vic_mask;
    u32 sv[16]; for (int i = 0; i < 16; i++) r[i] = sv[i] = garbage(); r[0] = ac; r[1] = av; r[13] = sv[13] = STK_BASE + STK_SIZE - o_stack_used; r[14] = TRAP_EXIT;
    u32 sp0 = r[13]; int runs = 1; struct timespec t0, te; clock_gettime(CLOCK_MONOTONIC, &t0);
    stk_low = sp0; run(entry); clock_gettime(CLOCK_MONOTONIC, &te);
    double el = te.tv_sec - t0.tv_sec + (te.tv_nsec - t0.tv_nsec) / 1e9; int bad = fails; (void)runs;
    printf("program returned %d after %.1f s of calculator time (%llu M instructions, %.0f per us here)\n", (s32)r[0], now_ms() / 1000, (unsigned long long)icount / 1000000, icount / el / 1e6);
    printf("%llu processor sleeps, %llu touchpad reads\n", (unsigned long long)n_wfi, (unsigned long long)n_pad); printf("stack used %u of %u bytes, OS heap peak %u KB, %llu screen updates, %llu code cache lines flushed\n", sp0 - stk_low, STK_SIZE, heap_peak / 1024, (unsigned long long)blits, (unsigned long long)icache_flushes);
    for (int i = 4; i < 12; i++) if (r[i] != sv[i]) { printf("BAD: r%d not restored\n", i); bad++; } if (r[13] != sp0) { printf("BAD: stack pointer not restored\n"); bad++; }
    if (t1[0] != t1_saved[0] || t1[2] != t1_saved[1] || t1_clk != t1_saved[2]) { printf("BAD: timer 1 not restored\n"); bad++; } if (t2_load != t2l || t2_ctrl != t2c) { printf("BAD: timer 2 not restored\n"); bad++; } if (vic_mask != vm0) { printf("BAD: interrupt mask %x not restored\n", vic_mask); bad++; }
    if ((lcd_ctrl & 0xE) != (lcd_ctrl0 & 0xE)) { printf("BAD: LCD mode not restored\n"); bad++; } if (files_open) { printf("BAD: %d files left open\n", files_open); bad++; }
    u32 leak = 0; int nl = 0; for (HB *b = heap; b; b = b->next) if (b->used && b->prog) { leak += hb_req(b); nl++; } if (leak) { printf("BAD: %u bytes leaked in %d blocks\n", leak, nl); for (HB *b = heap; b; b = b->next) if (b->used && b->prog) printf("   block %08x size %u\n", b->addr + RED, hb_req(b)); bad++; }
    if (bad || r[0]) dump_log();
    if (o_prof) { u64 tot = 0; for (int i = 0; i < nsyms && i < 20000; i++) tot += prof[i]; printf("profile (code outside symbols is generated code):\n"); for (int k = 0; k < 25; k++) { int m = 0; for (int i = 0; i < nsyms && i < 20000; i++) if (prof[i] > prof[m]) m = i; if (!prof[m]) break; printf("  %5.1f%% %s\n", prof[m] * 6100.0 / icount, syms[m].name); prof[m] = 0; } (void)tot; }
    printf(bad ? "RESULT: %d problem(s)\n" : "RESULT: clean\n", bad); return bad ? 1 : 0; }
