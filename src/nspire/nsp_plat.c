/* Platform layer: lifetime, time, files, keys, logging.
 * Everything here talks to ndless/OS or hardware; nothing else in the port does.
 * Released under the GNU GPL, version 2 or later. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <libndls.h>
#include <syscall-decls.h>
#include <syscall-list.h>
#include "nsp.h"

/* ------------------------------------------------------------------ */
/* Timer: the first SP804 timer, free-running at 32768 Hz, the same setup
 * nSDL uses. Its previous configuration is put back on exit. */
#define T1_LOAD   (*(volatile uint32_t *)0x900C0000)
#define T1_VALUE  (*(volatile uint32_t *)0x900C0004)
#define T1_CTRL   (*(volatile uint32_t *)0x900C0008)
#define T1_INTCLR (*(volatile uint32_t *)0x900C000C)
#define T1_CLOCK  (*(volatile uint32_t *)0x900C0080)
#define KEYPAD    ((volatile uint16_t *)0x900E0010)
#define RTC_NOW   (*(volatile uint32_t *)0x90090000)

static bool plat_up, timer_up, lcd_up;
static uint32_t t1_load, t1_ctrl, t1_clock;
static uint32_t tick_last;
static uint64_t tick_total;
static int64_t panic_since;

static void timer_start(void)
{
    t1_load = T1_LOAD;
    t1_ctrl = T1_CTRL;
    t1_clock = T1_CLOCK;
    T1_CTRL = 0;
    T1_INTCLR = 1;
    T1_LOAD = 0xFFFFFFFF;       /* 36 hours until it reaches zero */
    T1_CLOCK = 0x0A;
    T1_CTRL = 0x82;             /* enabled, free-running, 32 bit, no interrupt */
    tick_last = T1_VALUE;
    tick_total = 0;
    timer_up = true;
}

static void timer_stop(void)
{
    if (!timer_up) {
        return;
    }
    timer_up = false;
    T1_CTRL = 0;
    T1_INTCLR = 1;
    T1_CLOCK = t1_clock;
    T1_LOAD = t1_load;
    T1_CTRL = t1_ctrl;
}

bool nsp_panic_keys(void)
{
    return (KEYPAD[6] & 0x080) && (KEYPAD[5] & 0x200);
}

/* The timer is trusted only as far as it can be checked. A reading that goes
 * backwards is ignored, a jump is cut short, and a timer that stands still is
 * set up again, then replaced by the real-time clock. */
#define MAX_STEP (2 * 32768u)
static uint32_t still, backwards, restarts;
static bool use_rtc;
static uint32_t rtc_last;

static uint32_t clock_step(void)
{
    if (use_rtc) {
        /* Whole seconds only, so fill them in by counting calls, at the rate
         * seen in the second before. */
        static uint32_t n, rate = 2500, given;
        uint32_t d = RTC_NOW - rtc_last, step;
        if (d) {
            rtc_last += d;
            rate = n > 100 ? n : 100;
            n = 0;
            step = (d <= 2 ? d : 1) * 32768u - given;
            given = 0;
            return step;
        }
        n++;
        uint32_t want = n >= rate ? 32767 : (uint32_t)((uint64_t)n * 32768u / rate);
        step = want > given ? want - given : 0;
        given += step;
        return step;
    }
    uint32_t now = T1_VALUE;    /* counts down */
    uint32_t d = tick_last - now;
    if (!d) {
        if (++still > 1500) {   /* a tick is 30 us; this is far longer */
            still = 0;
            if (++restarts > 1) {
                use_rtc = true;
                rtc_last = RTC_NOW;
                return 0;
            }
            T1_CTRL = 0;
            T1_INTCLR = 1;
            T1_LOAD = 0xFFFFFFFF;
            T1_CLOCK = 0x0A;
            T1_CTRL = 0x82;
            tick_last = T1_VALUE;
        }
        return 0;
    }
    still = 0;
    if (d & 0x80000000u) {
        if (++backwards > 1000) {   /* not a stray reading: start from here */
            backwards = 0;
            tick_last = now;
        }
        return 0;
    }
    backwards = 0;
    tick_last = now;
    return d > MAX_STEP ? MAX_STEP : d;
}

int64_t nsp_clock_ns(void)
{
    static uint32_t calls, panic_rtc;
    tick_total += clock_step();
    /* ticks * 1e9 / 32768 without losing precision */
    int64_t ns = (int64_t)((tick_total * 1953125ull) >> 6);

    /* Last resort: if ESC+DEL stays down for three seconds, leave no matter
     * what the emulator is doing. Nearly every loop asks for the time. The
     * real-time clock is asked too, in case the timer is what went wrong. */
    if ((++calls & 63) == 0) {
        if (!nsp_panic_keys()) {
            panic_since = 0;
        } else if (!panic_since) {
            panic_since = ns ? ns : 1;
            panic_rtc = RTC_NOW;
        } else if (ns - panic_since > 3000000000ll || RTC_NOW - panic_rtc >= 4) {
            nsp_exit(3);
        }
    }
    return ns;
}

/* Not the SDK's msleep(): that halts the processor until one particular
 * interrupt arrives, however long it takes. */
void nsp_sleep_ms(unsigned ms)
{
    int old = nsp_mark(NSP_MARK_WAIT);
    int64_t end = nsp_clock_ns() + ms * 1000000ll;
    while (nsp_clock_ns() < end) {
    }
    nsp_mark(old);
}

/* A dot in the corner of the screen that shows what is being done, so that a
 * photo of a frozen screen tells where it froze. Written straight to the
 * frame buffer, because drawing is one of the things that could hang. */
int nsp_mark(int what)
{
    static const uint16_t colour[] = { 0x07E0, 0xF800, 0x001F, 0xFFE0, 0xFFFF };
    static int current;
    int old = current;
    if (!lcd_up || what == old) {
        return old;
    }
    current = what;
    uintptr_t fb = *(volatile uint32_t *)0xC0000010;
    if ((fb & 3) || !((fb >= 0x10000000 && fb < 0x13FC0000) ||
                      (fb >= 0xA8000000 && fb < 0xA8018000))) {
        return old;
    }
    for (int y = 0; y < 7; y++) {
        volatile uint16_t *p = (volatile uint16_t *)fb + y * NSP_SCREEN_W;
        for (int x = 0; x < 7; x++) {
            p[x] = x < 6 && y < 6 ? colour[what] : 0;
        }
        __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" : : "r"(p) : "memory");
    }
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4" : : "r"(0) : "memory");
    return old;
}

uint32_t nsp_rtc_seconds(void)
{
    return RTC_NOW;
}

int nsp_gettimeofday(struct timeval *tv, void *tz)
{
    static uint32_t base_sec;
    static int64_t base_ns;
    int64_t ns = nsp_clock_ns();
    (void)tz;
    if (!base_sec) {
        base_sec = RTC_NOW;
        base_ns = ns;
    }
    ns -= base_ns;
    tv->tv_sec = base_sec + ns / 1000000000ll;
    tv->tv_usec = (ns % 1000000000ll) / 1000;
    return 0;
}

time_t nsp_time(time_t *t)
{
    struct timeval tv;
    nsp_gettimeofday(&tv, NULL);
    if (t) {
        *t = tv.tv_sec;
    }
    return tv.tv_sec;
}

/* ------------------------------------------------------------------ */
/* Keys */
void nsp_keys_read(NspKeys *k)
{
    for (int i = 0; i < 8; i++) {
        k->row[i] = KEYPAD[i] & 0x7ff;
    }
}

bool nsp_any_key(const NspKeys *k)
{
    for (int i = 0; i < 8; i++) {
        if (k->row[i]) {
            return true;
        }
    }
    return false;
}

void nsp_wait_release(void)
{
    /* Bounded, so that a stuck key cannot trap the user. */
    for (int i = 0; i < 150; i++) {
        NspKeys k;
        nsp_keys_read(&k);
        if (!nsp_any_key(&k)) {
            return;
        }
        nsp_sleep_ms(10);
    }
}

bool nsp_pad_read(NspPad *p)
{
    static bool have_info;
    static int w, h;
    touchpad_report_t r;

    memset(p, 0, sizeof(*p));
    memset(&r, 0, sizeof(r));
    if (!have_info) {
        touchpad_info_t *ti = touchpad_getinfo();
        have_info = true;
        if (ti) {
            w = ti->width;
            h = ti->height;
        }
        /* Units with the newer touchpad do not answer in this format. */
        if (w < 200 || w > 8000 || h < 200 || h > 8000) {
            w = h = 0;
        }
        nsp_log("touchpad: %dx%d\n", w, h);
    }
    if (!w) {
        return false;
    }
    int old = nsp_mark(NSP_MARK_PAD);
    int failed = touchpad_scan(&r);
    nsp_mark(old);
    if (failed) {
        return false;
    }
    if (r.x > w || r.y > h) {
        return false;
    }
    /* any value but 0 is "true"; a press needs a finger, whatever contact says */
    p->pressed = r.pressed != 0;
    p->touching = r.contact != 0 || p->pressed;
    p->x = r.x;
    p->y = r.y;
    p->w = w;
    p->h = h;
    return true;
}

/* ------------------------------------------------------------------ */
/* Code cache: ARM926EJ-S, 32-byte lines. Clean the data cache lines, invalidate
 * the instruction cache lines, then drain the write buffer. */
void __attribute__((noinline)) nsp_flush_icache(uintptr_t start, uintptr_t end)
{
    start &= ~31u;
    for (uintptr_t p = start; p < end; p += 32) {
        __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" : : "r"(p) : "memory");
    }
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4" : : "r"(0) : "memory");
    for (uintptr_t p = start; p < end; p += 32) {
        __asm__ volatile("mcr p15, 0, %0, c7, c5, 1" : : "r"(p) : "memory");
    }
    __asm__ volatile("nop\n\tnop\n\tnop\n\tnop" : : : "memory");
}

/* ------------------------------------------------------------------ */
/* Log: a RAM ring; the tail is shown when something goes wrong. */
#define LOG_SIZE 8192
static char log_buf[LOG_SIZE + 1];
static unsigned log_len;
static char log_path[256];

void nsp_vlog(const char *fmt, va_list ap)
{
    char line[512];
    int n = vsnprintf(line, sizeof(line), fmt, ap);
    if (n < 0) {
        return;
    }
    if (n >= (int)sizeof(line)) {
        n = sizeof(line) - 1;
    }
    if (log_len + n > LOG_SIZE) {
        unsigned drop = log_len + n - LOG_SIZE;
        if (drop < LOG_SIZE / 4) {
            drop = LOG_SIZE / 4;
        }
        if (drop > log_len) {
            drop = log_len;
        }
        memmove(log_buf, log_buf + drop, log_len - drop);
        log_len -= drop;
    }
    memcpy(log_buf + log_len, line, n);
    log_len += n;
    log_buf[log_len] = 0;
}

void nsp_log(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    nsp_vlog(fmt, ap);
    va_end(ap);
}

const char *nsp_log_tail(unsigned max)
{
    if (log_len <= max) {
        return log_buf;
    }
    const char *p = log_buf + log_len - max;
    const char *nl = strchr(p, '\n');
    return nl && nl[1] ? nl + 1 : p;
}

void nsp_log_enable_file(const char *path)
{
    snprintf(log_path, sizeof(log_path), "%s", path);
}

int nsp_vprintf(const char *fmt, va_list ap)
{
    nsp_vlog(fmt, ap);
    return 0;
}

int nsp_printf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    nsp_vlog(fmt, ap);
    va_end(ap);
    return 0;
}

int nsp_vfprintf(FILE *f, const char *fmt, va_list ap)
{
    (void)f;
    nsp_vlog(fmt, ap);
    return 0;
}

int nsp_fprintf(FILE *f, const char *fmt, ...)
{
    va_list ap;
    (void)f;
    va_start(ap, fmt);
    nsp_vlog(fmt, ap);
    va_end(ap);
    return 0;
}

int nsp_puts(const char *s)
{
    nsp_log("%s\n", s);
    return 0;
}

int nsp_fputs(const char *s, FILE *f)
{
    (void)f;
    nsp_log("%s", s);
    return 0;
}

char *nsp_strdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *p = nsp_malloc(n);
    if (p) {
        memcpy(p, s, n);
    }
    return p;
}

/* ------------------------------------------------------------------ */
/* Files */
struct NspFile {
    NUC_FILE *f;
    uint32_t size, pos;
    bool writable, dirty, used;
    int last_op;                /* 0 none, 1 read, 2 write */
};
#define MAX_FILES 12
static NspFile files[MAX_FILES];

static int os_fflush(NUC_FILE *f)
{
    if (!nl_hassyscall(fflush)) {
        return 0;               /* data still goes out when the file is closed */
    }
    register int r0 __asm__("r0") = (int)f;
    __asm__ volatile("swi %[nr]" : "+r"(r0) : [nr] "i"(e_fflush)
                     : "memory", "cc", "r1", "r2", "r3", "r12", "lr");
    return r0;
}

static NspFile *file_open(const char *path, const char *mode, bool writable)
{
    NspFile *n = NULL;
    for (int i = 0; i < MAX_FILES; i++) {
        if (!files[i].used) {
            n = &files[i];
            break;
        }
    }
    if (!n) {
        errno = EMFILE;
        return NULL;
    }
    struct nuc_stat st;
    if (mode[0] == 'r') {
        memset(&st, 0, sizeof(st));
        if (nuc_stat(path, &st) || (st.st_mode & 0170000) == 0040000) {
            errno = ENOENT;
            return NULL;
        }
    }
    NUC_FILE *f = nuc_fopen(path, mode);
    if (!f) {
        errno = EACCES;
        return NULL;
    }
    long size = 0;
    if (nuc_fseek(f, 0, SEEK_END) || (size = nuc_ftell(f)) < 0) {
        nuc_fclose(f);
        errno = EIO;
        return NULL;
    }
    n->f = f;
    n->size = size;
    n->pos = size;
    n->writable = writable;
    n->dirty = false;
    n->last_op = 0;
    n->used = true;
    return n;
}

NspFile *nsp_fopen(const char *path, bool writable)
{
    return file_open(path, writable ? "r+b" : "rb", writable);
}

NspFile *nsp_fcreate(const char *path)
{
    return file_open(path, "wb", true);
}

uint32_t nsp_fsize(NspFile *f)
{
    return f->size;
}

bool nsp_fwritable(NspFile *f)
{
    return f->writable;
}

static int nsp_fflush_do(NspFile *f)
{
    if (!f->dirty) {
        return 0;
    }
    f->last_op = 0;
    if (os_fflush(f->f)) {
        return -EIO;
    }
    f->dirty = false;
    return 0;
}

int nsp_fflush(NspFile *f)
{
    int old = nsp_mark(NSP_MARK_FILE);
    int r = nsp_fflush_do(f);
    nsp_mark(old);
    return r;
}

int nsp_fclose(NspFile *f)
{
    if (!f || !f->used) {
        return -EBADF;
    }
    int r = nsp_fflush(f);
    f->used = false;
    if (nuc_fclose(f->f)) {
        r = -EIO;
    }
    f->f = NULL;
    return r;
}

/* C stdio needs a seek between reads and writes on the same stream. */
static int seek_for(NspFile *f, uint32_t off, int op)
{
    if (f->pos == off && f->last_op == op) {
        return 0;
    }
    if (nuc_fseek(f->f, off, SEEK_SET)) {
        f->last_op = 0;
        return -EIO;
    }
    f->pos = off;
    f->last_op = op;
    return 0;
}

static int nsp_pread_do(NspFile *f, void *buf, uint32_t len, uint32_t off)
{
    if (off >= f->size) {
        return 0;
    }
    if (len > f->size - off) {
        len = f->size - off;
    }
    uint32_t done = 0;
    while (done < len) {
        if (seek_for(f, off + done, 1)) {
            return -EIO;
        }
        uint32_t n = nuc_fread((uint8_t *)buf + done, 1, len - done, f->f);
        if (n == 0 || n > len - done) {
            f->last_op = 0;
            return -EIO;
        }
        f->pos += n;
        done += n;
    }
    return done;
}

int nsp_pread(NspFile *f, void *buf, uint32_t len, uint32_t off)
{
    int old = nsp_mark(NSP_MARK_FILE);
    int r = nsp_pread_do(f, buf, len, off);
    nsp_mark(old);
    return r;
}

static int write_at(NspFile *f, const void *buf, uint32_t len, uint32_t off)
{
    if (seek_for(f, off, 2)) {
        return -EIO;
    }
    uint32_t n = nuc_fwrite((void *)buf, 1, len, f->f);
    f->dirty = true;
    if (n != len) {
        f->last_op = 0;
        return -ENOSPC;
    }
    f->pos += n;
    if (f->pos > f->size) {
        f->size = f->pos;
    }
    return 0;
}

static int nsp_pwrite_do(NspFile *f, const void *buf, uint32_t len, uint32_t off)
{
    if (!f->writable) {
        return -EACCES;
    }
    if (off > 0x7fffffffu - len) {
        return -EFBIG;
    }
    /* Never rely on the file system to fill holes. */
    while (f->size < off) {
        static const uint8_t zero[512];
        uint32_t n = off - f->size;
        int r = write_at(f, zero, n < sizeof(zero) ? n : sizeof(zero), f->size);
        if (r) {
            return r;
        }
    }
    int r = write_at(f, buf, len, off);
    return r ? r : (int)len;
}

int nsp_pwrite(NspFile *f, const void *buf, uint32_t len, uint32_t off)
{
    int old = nsp_mark(NSP_MARK_FILE);
    int r = nsp_pwrite_do(f, buf, len, off);
    nsp_mark(old);
    return r;
}

void nsp_flush_all_files(void)
{
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used) {
            nsp_fflush(&files[i]);
        }
    }
}

void nsp_close_all_files(void)
{
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used) {
            nsp_fclose(&files[i]);
        }
    }
}

/* Descriptors: only for reading whole files (firmware, kernels). */
#define FD_BASE 100
static struct { NspFile *f; const uint8_t *rom; uint32_t size, pos; bool used; } fds[8];

int nsp_open(const char *path, int flags, ...)
{
    int i;
    for (i = 0; i < 8 && fds[i].used; i++) {
    }
    if (i == 8) {
        errno = EMFILE;
        return -1;
    }
    if ((flags & O_ACCMODE) != O_RDONLY) {
        errno = EROFS;
        return -1;
    }
    memset(&fds[i], 0, sizeof(fds[i]));
    const char *base = strrchr(path, '/');
    fds[i].rom = nsp_builtin_rom(base ? base + 1 : path, &fds[i].size);
    if (!fds[i].rom) {
        fds[i].f = nsp_fopen(path, false);
        if (!fds[i].f) {
            return -1;
        }
        fds[i].size = nsp_fsize(fds[i].f);
    }
    fds[i].used = true;
    return FD_BASE + i;
}

static int fd_index(int fd)
{
    fd -= FD_BASE;
    if (fd < 0 || fd >= 8 || !fds[fd].used) {
        errno = EBADF;
        return -1;
    }
    return fd;
}

int nsp_close(int fd)
{
    int i = fd_index(fd);
    if (i < 0) {
        return -1;
    }
    fds[i].used = false;
    if (fds[i].f) {
        nsp_fclose(fds[i].f);
    }
    return 0;
}

int nsp_read(int fd, void *buf, size_t len)
{
    int i = fd_index(fd);
    if (i < 0) {
        return -1;
    }
    uint32_t left = fds[i].pos < fds[i].size ? fds[i].size - fds[i].pos : 0;
    if (len > left) {
        len = left;
    }
    if (fds[i].rom) {
        memcpy(buf, fds[i].rom + fds[i].pos, len);
    } else if (len) {
        int r = nsp_pread(fds[i].f, buf, len, fds[i].pos);
        if (r < 0) {
            errno = -r;
            return -1;
        }
        len = r;
    }
    fds[i].pos += len;
    return len;
}

long nsp_lseek(int fd, long off, int whence)
{
    int i = fd_index(fd);
    if (i < 0) {
        return -1;
    }
    long base = whence == SEEK_SET ? 0 : whence == SEEK_CUR ? (long)fds[i].pos : (long)fds[i].size;
    if (base + off < 0) {
        errno = EINVAL;
        return -1;
    }
    fds[i].pos = base + off;
    return fds[i].pos;
}

int nsp_write(int fd, const void *buf, size_t len)
{
    (void)fd; (void)buf; (void)len;
    errno = EROFS;
    return -1;
}

int nsp_access(const char *path, int mode)
{
    struct nuc_stat st;
    uint32_t size;
    const char *base = strrchr(path, '/');
    (void)mode;
    if (nsp_builtin_rom(base ? base + 1 : path, &size)) {
        return 0;
    }
    memset(&st, 0, sizeof(st));
    if (nuc_stat(path, &st)) {
        errno = ENOENT;
        return -1;
    }
    return 0;
}

int nsp_unlink(const char *path)
{
    (void)path;                 /* the emulator never deletes files */
    errno = EROFS;
    return -1;
}

int nsp_fsync(int fd)
{
    (void)fd;
    return 0;
}

/* Streams: just enough for option files, kernels and memory dumps. */
typedef struct { NspFile *f; uint32_t pos; bool append; } Stream;
static Stream streams[4];

static Stream *stream(FILE *f)
{
    Stream *s = (Stream *)f;
    return s >= streams && s < streams + 4 && s->f ? s : NULL;
}

FILE *nsp_sopen(const char *path, const char *mode)
{
    for (int i = 0; i < 4; i++) {
        if (!streams[i].f) {
            streams[i].f = mode[0] == 'r' ? nsp_fopen(path, strchr(mode, '+') != NULL)
                                          : nsp_fcreate(path);
            streams[i].pos = 0;
            return streams[i].f ? (FILE *)&streams[i] : NULL;
        }
    }
    errno = EMFILE;
    return NULL;
}

int nsp_sclose(FILE *f)
{
    Stream *s = stream(f);
    if (!s) {
        return EOF;
    }
    int r = nsp_fclose(s->f);
    s->f = NULL;
    return r ? EOF : 0;
}

size_t nsp_sread(void *p, size_t size, size_t n, FILE *f)
{
    Stream *s = stream(f);
    if (!s || !size || n > 0x7fffffffu / size) {
        return 0;
    }
    int r = nsp_pread(s->f, p, size * n, s->pos);
    if (r <= 0) {
        return 0;
    }
    s->pos += r;
    return r / size;
}

size_t nsp_swrite(const void *p, size_t size, size_t n, FILE *f)
{
    Stream *s = stream(f);
    if (!s) {                   /* stdout or stderr */
        nsp_log("%.*s", (int)(size * n), (const char *)p);
        return n;
    }
    int r = nsp_pwrite(s->f, p, size * n, s->pos);
    if (r <= 0) {
        return 0;
    }
    s->pos += r;
    return r / size;
}

int nsp_sseek(FILE *f, long off, int whence)
{
    Stream *s = stream(f);
    if (!s) {
        return -1;
    }
    long base = whence == SEEK_SET ? 0 : whence == SEEK_CUR ? (long)s->pos : (long)nsp_fsize(s->f);
    if (base + off < 0) {
        return -1;
    }
    s->pos = base + off;
    return 0;
}

long nsp_stell(FILE *f)
{
    Stream *s = stream(f);
    return s ? (long)s->pos : -1;
}

char *nsp_sgets(char *str, int n, FILE *f)
{
    int i = 0;
    while (i < n - 1) {
        char c;
        if (nsp_sread(&c, 1, 1, f) != 1) {
            break;
        }
        str[i++] = c;
        if (c == '\n') {
            break;
        }
    }
    str[i] = 0;
    return i ? str : NULL;
}

int nsp_sputc(int c, FILE *f)
{
    char ch = c;
    return nsp_swrite(&ch, 1, 1, f) == 1 ? c : EOF;
}

/* ------------------------------------------------------------------ */
/* Screen */
void nsp_blit(const uint16_t *fb)
{
    if (lcd_up) {
        int old = nsp_mark(NSP_MARK_DRAW);
        lcd_blit((void *)fb, SCR_320x240_565);
        nsp_mark(old);
        nsp_mark(old == NSP_MARK_WAIT ? NSP_MARK_RUN : NSP_MARK_WAIT);   /* the picture covered it */
        nsp_mark(old);
    }
}

/* ------------------------------------------------------------------ */
/* Lifetime */
/* Distance from the stack pointer to the bottom of the task's stack, or 0 if
 * the OS structure does not look as expected. Offsets as in ndless' loader. */
unsigned nsp_stack_free(void)
{
    if (!nl_hassyscall(TCC_Current_Task_Pointer)) {
        return 0;
    }
    uint32_t *task = (uint32_t *)TCC_Current_Task_Pointer();
    uintptr_t sp = (uintptr_t)__builtin_frame_address(0);
    if (!task || ((uintptr_t)task & 3) ||
        (uintptr_t)task < 0x10000000 || (uintptr_t)task >= 0x14000000) {
        return 0;
    }
    uintptr_t start = task[9];
    if (start >= sp || sp - start > 1024 * 1024) {
        return 0;
    }
    return sp - start;
}

void nsp_platform_init(void)
{
    plat_up = true;
    timer_start();
    lcd_up = lcd_init(SCR_320x240_565);
}

void nsp_platform_fini(void)
{
    if (!plat_up) {
        return;
    }
    plat_up = false;
    nsp_close_all_files();
    if (log_path[0]) {
        NspFile *f = nsp_fcreate(log_path);
        if (f) {
            nsp_pwrite(f, log_buf, log_len, 0);
            nsp_fclose(f);
        }
    }
    if (lcd_up) {
        lcd_init(SCR_TYPE_INVALID);
        lcd_up = false;
    }
    timer_stop();
    nsp_heap_release_all();
}

void nsp_exit(int code)
{
    nsp_platform_fini();
    exit(code);
}

void nsp_fatal(const char *fmt, ...)
{
    static bool busy;
    if (!busy) {
        static char msg[400];
        va_list ap;
        busy = true;
        if (!plat_up) {             /* C constructors run before main() */
            nsp_platform_init();
        }
        va_start(ap, fmt);
        vsnprintf(msg, sizeof(msg), fmt, ap);
        va_end(ap);
        nsp_log("fatal: %s\n", msg);
        nsp_flush_all_files();
        nsp_msgbox("QEMU has to stop", "%s", msg);
    }
    nsp_exit(1);
}

void nsp_qemu_exit(int code)
{
    if (code) {
        nsp_fatal("QEMU reported:\n\n%s", nsp_log_tail(330));
    }
    nsp_exit(0);
}

void nsp_abort_at(const char *file, int line)
{
    const char *base = strrchr(file, '/');
    nsp_fatal("Internal check failed at %s:%d.\n\n%s", base ? base + 1 : file, line,
              nsp_log_tail(240));
}

/* newlib's assert() ends up here too */
void __assert_func(const char *file, int line, const char *func, const char *expr)
{
    (void)func;
    nsp_log("assertion failed: %s\n", expr);
    nsp_abort_at(file, line);
}
