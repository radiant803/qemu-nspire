/* Platform layer for running QEMU as an ndless program on the TI-Nspire CX II.
 * Released under the GNU GPL, version 2 or later. */
#ifndef NSP_H
#define NSP_H
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdbool.h>

#define NSP_SCREEN_W 320
#define NSP_SCREEN_H 240

/* ---- lifetime ---- */
void nsp_platform_init(void);
/* Undo everything we changed: files, timer, screen, memory. Safe to call twice. */
void nsp_platform_fini(void);
/* Leave the program from any depth, after cleaning up. */
void nsp_exit(int code) __attribute__((noreturn));
/* exit() as called by QEMU: explains itself when the code is not 0. */
void nsp_qemu_exit(int code) __attribute__((noreturn));
/* Show a message box, then leave through nsp_exit(). */
void nsp_fatal(const char *fmt, ...) __attribute__((noreturn, format(printf, 1, 2)));
void nsp_abort_at(const char *file, int line) __attribute__((noreturn));
void nsp_msgbox(const char *title, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
/* 1 if the user picks the first button */
int nsp_ask(const char *title, const char *msg, const char *yes, const char *no);
unsigned nsp_stack_free(void);

/* ---- log: kept in RAM, optionally written to a file on exit ---- */
void nsp_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void nsp_vlog(const char *fmt, va_list ap);
const char *nsp_log_tail(unsigned max);
void nsp_log_enable_file(const char *path);

/* ---- memory ---- */
void *nsp_malloc(size_t n);
void *nsp_calloc(size_t n, size_t m);
void *nsp_realloc(void *p, size_t n);
void nsp_free(void *p);
void *nsp_memalign(size_t align, size_t n);
size_t nsp_heap_used(void);          /* bytes taken from the OS */
size_t nsp_heap_check(void);         /* 0 if intact, else address of the bad block */
void nsp_heap_release_all(void);
/* Total memory that can still be taken while keeping the OS reserve. */
size_t nsp_heap_available(size_t cap);
size_t nsp_largest_block(size_t cap);
#define NSP_OS_RESERVE (1536u * 1024u)

/* ---- time ---- */
int64_t nsp_clock_ns(void);
void nsp_sleep_ms(unsigned ms);
enum { NSP_MARK_RUN, NSP_MARK_PAD, NSP_MARK_DRAW, NSP_MARK_FILE, NSP_MARK_WAIT };
int nsp_mark(int what);             /* returns what it was before */
uint32_t nsp_rtc_seconds(void);

/* ---- files (OS stdio directly; the SDK's fd layer has gaps) ---- */
typedef struct NspFile NspFile;
NspFile *nsp_fopen(const char *path, bool writable);
NspFile *nsp_fcreate(const char *path);
int nsp_fclose(NspFile *f);
int nsp_pread(NspFile *f, void *buf, uint32_t len, uint32_t off);   /* bytes or -errno */
int nsp_pwrite(NspFile *f, const void *buf, uint32_t len, uint32_t off);
int nsp_fflush(NspFile *f);
uint32_t nsp_fsize(NspFile *f);
bool nsp_fwritable(NspFile *f);
void nsp_close_all_files(void);
void nsp_flush_all_files(void);
/* POSIX-like descriptors on top, for QEMU's firmware and kernel loaders. */
int nsp_open(const char *path, int flags, ...);
int nsp_close(int fd);
int nsp_read(int fd, void *buf, size_t len);
long nsp_lseek(int fd, long off, int whence);

/* ---- built-in firmware ---- */
const uint8_t *nsp_builtin_rom(const char *name, uint32_t *size);

/* ---- code cache maintenance ---- */
void nsp_flush_icache(uintptr_t start, uintptr_t end);

/* ---- keys ---- */
typedef struct { uint16_t row[8]; } NspKeys;
void nsp_keys_read(NspKeys *k);
#define NSP_KEY(r, c) ((((r) - 0x10) / 2) << 16 | (c))
static inline bool nsp_key_down(const NspKeys *k, uint32_t code)
{
    return (k->row[code >> 16] & (code & 0xffff)) != 0;
}
bool nsp_any_key(const NspKeys *k);
void nsp_wait_release(void);
bool nsp_panic_keys(void);           /* ESC + DEL held together */
typedef struct { bool touching, pressed; int x, y, w, h; } NspPad;
bool nsp_pad_read(NspPad *p);

/* ---- run loop glue ---- */
#define NSP_POLL_INTERVAL 400
#define NSP_TRANSLATE_COST 25      /* what translating one block takes off that */
void nsp_poll(void);
void nsp_set_deadline(int64_t ns);
int64_t nsp_deadline(void);

/* ---- UI: drawing (nsp_ui.c) ---- */
extern uint16_t nsp_fb[NSP_SCREEN_W * NSP_SCREEN_H];    /* RGB565 */
void nsp_blit(const uint16_t *fb);
#define NSP_RGB(r, g, b) (uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3)
void nsp_fill(int x, int y, int w, int h, uint16_t c);
/* returns the x position after the text; stops at the right edge */
int nsp_text8(int x, int y, const char *s, uint16_t fg, uint16_t bg);
int nsp_text4(int x, int y, const char *s, uint16_t fg, uint16_t bg);

/* text modes: cells are character | VGA attribute << 8 */
#define NSP_MAX_CELLS (160 * 100)
extern uint16_t nsp_text_pal[16];
void nsp_draw_cells(const uint32_t *cells, int cols, int rows, int cur_x, int cur_y,
                    int y_from, int y_to);
/* graphics modes: scan lines arrive as RGB565 */
#define NSP_MAX_SRC_W 2048
#define NSP_MAX_SRC_H 1536
extern uint16_t nsp_linebuf[NSP_MAX_SRC_W + 16];
void nsp_gfx_begin(int w, int h);
int nsp_gfx_width(void);             /* of the PC's picture, as last begun */
void nsp_gfx_line(int y, const uint16_t *src);
bool nsp_gfx_end(void);              /* compose; true if the picture changed */
void nsp_gfx_blank(void);
extern int nsp_guest_mouse;         /* set by ps2.c: the PC uses its mouse */
void nsp_screen_is_text(int text);   /* told by vga.c on every refresh */
/* 0 = whole screen, 1 and 2 = magnified, following the cursor or panned */
extern int nsp_zoom;
bool nsp_pan(int dx, int dy);        /* true if the view moved */
int nsp_free_band(int *y, int *h);   /* unused area below the picture */

/* ---- UI: menus and dialogs (nsp_menu.c) ---- */
enum { NK_NONE, NK_UP, NK_DOWN, NK_LEFT, NK_RIGHT, NK_OK, NK_BACK, NK_TAB, NK_DEL,
       NK_MENU, NK_CTRL, NK_CHAR };
/* one key press, or NK_NONE after timeout_ms; *ch gets letters and digits */
int nsp_menu_key(int timeout_ms, char *ch);
/* list with titles; returns index, -1 when cancelled, NSP_MENU_HELP for tab */
#define NSP_MENU_HELP -2
int nsp_menu(const char *title, const char *const *items, int n, int start, const char *hint);
void nsp_text_page(const char *title, const char *text);
/* choose a file with one of the extensions (NULL-terminated list) */
bool nsp_pick_file(const char *title, char *path, size_t size, const char *const *exts);
/* direct character for a keypad code, 0 if none */
char nsp_key_char(uint32_t code, bool shift);
#define NSP_K_ESC   NSP_KEY(0x1C, 0x080)
#define NSP_K_TAB   NSP_KEY(0x1C, 0x200)
#define NSP_K_CTRL  NSP_KEY(0x1E, 0x200)
#define NSP_K_SHIFT NSP_KEY(0x1E, 0x100)
#define NSP_K_VAR   NSP_KEY(0x1A, 0x002)
#define NSP_K_DEL   NSP_KEY(0x1A, 0x200)
#define NSP_K_MENU  NSP_KEY(0x1C, 0x020)
#define NSP_K_DOC   NSP_KEY(0x1C, 0x008)
#define NSP_K_CAT   NSP_KEY(0x1A, 0x080)
#define NSP_K_PAD   NSP_KEY(0x1A, 0x400)
#define NSP_K_ENTER NSP_KEY(0x10, 0x002)
#define NSP_K_RET   NSP_KEY(0x10, 0x001)
#define NSP_K_FLAG  NSP_KEY(0x1C, 0x001)

/* ---- start-up (nsp_main.c, q_display.c) ---- */
bool nsp_launcher(int argc, char **argv, int *out_argc, char ***out_argv);
struct DisplayState;
void nsp_display_init(struct DisplayState *ds);
void nsp_ui_sample(void);            /* called from nsp_poll() */
int qemu_main(int argc, char **argv, char **envp);

#endif
