/* Force-included in front of every QEMU source file. Routes memory, printing
 * and exits through the platform layer so that nothing outlives the program. */
#ifndef NSP_FORCE_H
#define NSP_FORCE_H
#ifndef __ASSEMBLER__
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <malloc.h>
#include <unistd.h>
#include <fcntl.h>
#include <assert.h>
#include <sys/time.h>
#include <time.h>
#include "nsp.h"

#undef malloc
#undef calloc
#undef realloc
#undef free
#undef memalign
#define malloc   nsp_malloc
#define calloc   nsp_calloc
#define realloc  nsp_realloc
#define free     nsp_free
#define memalign nsp_memalign
#undef strdup
#define strdup   nsp_strdup
char *nsp_strdup(const char *s);

#define exit     nsp_qemu_exit
#undef abort
#define abort()  nsp_abort_at(__FILE__, __LINE__)
#undef assert
#define assert(e) ((e) ? (void)0 : nsp_abort_at(__FILE__, __LINE__))

#undef printf
#undef vprintf
#undef fprintf
#undef vfprintf
#undef puts
#undef fputs
#undef putchar
#undef fflush
#undef perror
#define printf(...) nsp_printf(__VA_ARGS__)
#define vprintf  nsp_vprintf
#define fprintf  nsp_fprintf
#define vfprintf nsp_vfprintf
#define puts     nsp_puts
#define fputs    nsp_fputs
#define putchar(c) nsp_printf("%c", (c))
#define fflush(f) ((void)0)
#define perror(s) nsp_log("%s: error %d\n", (s), errno)
int nsp_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
int nsp_vprintf(const char *fmt, va_list ap);
int nsp_fprintf(FILE *f, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
int nsp_vfprintf(FILE *f, const char *fmt, va_list ap);
int nsp_puts(const char *s);
int nsp_fputs(const char *s, FILE *f);

/* Files: descriptors and streams both end up in nsp_plat.c. These are plain
 * renames, so structure members with the same names change consistently. */
#define open     nsp_open
#define close    nsp_close
#define read     nsp_read
#define write    nsp_write
#define lseek    nsp_lseek
#define access   nsp_access
#define unlink   nsp_unlink
#define fsync    nsp_fsync
#undef getc
#undef fputc
#define fopen    nsp_sopen
#define fclose   nsp_sclose
#define fread    nsp_sread
#define fwrite   nsp_swrite
#define fseek    nsp_sseek
#define ftell    nsp_stell
#define fgets    nsp_sgets
#define fputc    nsp_sputc
#define setvbuf(f, b, m, n) ((void)0)
int nsp_write(int fd, const void *buf, size_t len);
int nsp_access(const char *path, int mode);
int nsp_unlink(const char *path);
int nsp_fsync(int fd);
FILE *nsp_sopen(const char *path, const char *mode);
int nsp_sclose(FILE *f);
size_t nsp_sread(void *p, size_t size, size_t n, FILE *f);
size_t nsp_swrite(const void *p, size_t size, size_t n, FILE *f);
int nsp_sseek(FILE *f, long off, int whence);
long nsp_stell(FILE *f);
char *nsp_sgets(char *s, int n, FILE *f);
int nsp_sputc(int c, FILE *f);

#define gettimeofday nsp_gettimeofday
int nsp_gettimeofday(struct timeval *tv, void *tz);
#undef time
#define time(p) nsp_time(p)
time_t nsp_time(time_t *t);
#endif
#endif
