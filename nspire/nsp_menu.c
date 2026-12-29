/* Keypad characters, menus, message boxes, file chooser.
 * Everything can be driven without the touchpad: 8/2/4/6 move, 5 or enter
 * picks, esc goes back.
 * Released under the GNU GPL, version 2 or later. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <libndls.h>
#include <syscall-decls.h>
#include "nsp.h"

#define C_BG    NSP_RGB(18, 24, 38)
#define C_BAR   NSP_RGB(255, 102, 0)
#define C_TEXT  NSP_RGB(230, 232, 238)
#define C_DIM   NSP_RGB(140, 150, 168)
#define C_SEL   NSP_RGB(52, 72, 110)
#define C_BLACK 0

/* keypad code -> plain and shifted character */
static const struct { uint32_t code; char plain, shifted; } key_chars[] = {
    { NSP_KEY(0x10, 0x010), ' ', ' ' },  { NSP_KEY(0x10, 0x008), '_', '~' },
    { NSP_KEY(0x10, 0x020), 'z', 'Z' },  { NSP_KEY(0x10, 0x040), 'y', 'Y' },
    { NSP_KEY(0x10, 0x080), '0', ')' },  { NSP_KEY(0x10, 0x100), '?', '!' },
    { NSP_KEY(0x12, 0x001), 'x', 'X' },  { NSP_KEY(0x12, 0x002), 'w', 'W' },
    { NSP_KEY(0x12, 0x004), 'v', 'V' },  { NSP_KEY(0x12, 0x008), '3', '#' },
    { NSP_KEY(0x12, 0x010), 'u', 'U' },  { NSP_KEY(0x12, 0x020), 't', 'T' },
    { NSP_KEY(0x12, 0x040), 's', 'S' },  { NSP_KEY(0x12, 0x080), '1', '!' },
    { NSP_KEY(0x12, 0x100), '\\', '|' }, { NSP_KEY(0x12, 0x200), '&', '#' },
    { NSP_KEY(0x12, 0x400), '$', '%' },
    { NSP_KEY(0x14, 0x001), 'r', 'R' },  { NSP_KEY(0x14, 0x002), 'q', 'Q' },
    { NSP_KEY(0x14, 0x004), 'p', 'P' },  { NSP_KEY(0x14, 0x008), '6', '^' },
    { NSP_KEY(0x14, 0x010), 'o', 'O' },  { NSP_KEY(0x14, 0x020), 'n', 'N' },
    { NSP_KEY(0x14, 0x040), 'm', 'M' },  { NSP_KEY(0x14, 0x080), '4', '$' },
    { NSP_KEY(0x14, 0x100), ':', ';' },  { NSP_KEY(0x14, 0x200), '@', '`' },
    { NSP_KEY(0x16, 0x001), 'l', 'L' },  { NSP_KEY(0x16, 0x002), 'k', 'K' },
    { NSP_KEY(0x16, 0x004), 'j', 'J' },  { NSP_KEY(0x16, 0x008), '9', '(' },
    { NSP_KEY(0x16, 0x010), 'i', 'I' },  { NSP_KEY(0x16, 0x020), 'h', 'H' },
    { NSP_KEY(0x16, 0x040), 'g', 'G' },  { NSP_KEY(0x16, 0x080), '7', '&' },
    { NSP_KEY(0x16, 0x100), '/', '\\' }, { NSP_KEY(0x16, 0x200), '"', '\'' },
    { NSP_KEY(0x18, 0x001), 'f', 'F' },  { NSP_KEY(0x18, 0x002), 'e', 'E' },
    { NSP_KEY(0x18, 0x004), 'd', 'D' },  { NSP_KEY(0x18, 0x010), 'c', 'C' },
    { NSP_KEY(0x18, 0x020), 'b', 'B' },  { NSP_KEY(0x18, 0x040), 'a', 'A' },
    { NSP_KEY(0x18, 0x080), '=', '+' },  { NSP_KEY(0x18, 0x100), '*', '&' },
    { NSP_KEY(0x18, 0x200), '^', '~' },
    { NSP_KEY(0x1A, 0x004), '-', '_' },  { NSP_KEY(0x1A, 0x008), ')', ']' },
    { NSP_KEY(0x1A, 0x010), '.', '>' },  { NSP_KEY(0x1A, 0x020), '(', '[' },
    { NSP_KEY(0x1A, 0x040), '5', '%' },  { NSP_KEY(0x1A, 0x100), '{', '}' },
    { NSP_KEY(0x1C, 0x004), '+', '=' },  { NSP_KEY(0x1C, 0x010), '2', '@' },
    { NSP_KEY(0x1C, 0x040), '8', '*' },  { NSP_KEY(0x1E, 0x400), ',', '<' },
};

char nsp_key_char(uint32_t code, bool shift)
{
    for (unsigned i = 0; i < sizeof(key_chars) / sizeof(key_chars[0]); i++) {
        if (key_chars[i].code == code) {
            return shift ? key_chars[i].shifted : key_chars[i].plain;
        }
    }
    return 0;
}

static int classify(const NspKeys *k, char *ch)
{
    static const struct { uint32_t code; int nk; } fixed[] = {
        { NSP_K_ESC, NK_BACK }, { NSP_K_ENTER, NK_OK }, { NSP_K_RET, NK_OK },
        { NSP_K_TAB, NK_TAB }, { NSP_K_DEL, NK_DEL }, { NSP_K_MENU, NK_MENU },
        { NSP_K_CTRL, NK_CTRL }, { NSP_K_DOC, NK_BACK },
    };
    for (unsigned i = 0; i < sizeof(fixed) / sizeof(fixed[0]); i++) {
        if (nsp_key_down(k, fixed[i].code)) {
            return fixed[i].nk;
        }
    }
    for (unsigned i = 0; i < sizeof(key_chars) / sizeof(key_chars[0]); i++) {
        if (nsp_key_down(k, key_chars[i].code)) {
            char c = key_chars[i].plain;
            if (ch) {
                *ch = c;
            }
            switch (c) {
            case '8': return NK_UP;
            case '2': return NK_DOWN;
            case '4': return NK_LEFT;
            case '6': return NK_RIGHT;
            case '5': return NK_OK;
            default:  return NK_CHAR;
            }
        }
    }
    return NK_NONE;
}

static int pad_direction(void)
{
    NspPad p;
    if (!nsp_pad_read(&p) || !p.pressed) {
        return NK_NONE;
    }
    int x = p.x * 3 / (p.w + 1), y = p.y * 3 / (p.h + 1);
    if (x == 1 && y == 1) {
        return NK_OK;
    }
    if (y == 2) {
        return NK_UP;
    }
    if (y == 0) {
        return NK_DOWN;
    }
    return x == 0 ? NK_LEFT : NK_RIGHT;
}

int nsp_menu_key(int timeout_ms, char *ch)
{
    static int held;
    static int64_t next_repeat;
    int64_t end = nsp_clock_ns() + timeout_ms * 1000000ll;
    if (ch) {
        *ch = 0;
    }
    for (;;) {
        NspKeys k;
        nsp_keys_read(&k);
        int nk = classify(&k, ch);
        if (nk == NK_NONE) {
            nk = pad_direction();
        }
        int64_t now = nsp_clock_ns();
        if (nk != held) {
            held = nk;
            next_repeat = now + 450000000ll;
            if (nk != NK_NONE) {
                nsp_sleep_ms(8);    /* let contacts settle */
                return nk;
            }
        } else if (nk >= NK_UP && nk <= NK_RIGHT && now >= next_repeat) {
            next_repeat = now + 90000000ll;
            return nk;
        }
        if (now >= end) {
            return NK_NONE;
        }
        nsp_sleep_ms(12);
    }
}

static void header(const char *title)
{
    nsp_fill(0, 0, NSP_SCREEN_W, NSP_SCREEN_H, C_BG);
    nsp_fill(0, 0, NSP_SCREEN_W, 18, C_BAR);
    nsp_text8(8, 5, title, C_BLACK, C_BAR);
}

static void footer(const char *hint)
{
    nsp_text4(8, NSP_SCREEN_H - 12, hint, C_DIM, C_BG);
}

/* Cut a label to n characters, marking the cut. */
static const char *fit(const char *s, unsigned n, char *buf)
{
    unsigned l = strlen(s);
    if (l <= n) {
        return s;
    }
    memcpy(buf, s, n - 7);
    strcpy(buf + n - 7, "..");
    strcat(buf, s + l - 5);
    return buf;
}

int nsp_menu(const char *title, const char *const *items, int n, int start, const char *hint)
{
    enum { ROWS = 15, RH = 13, TOP = 24 };
    int sel = start < 0 || start >= n ? 0 : start, top = 0;
    bool draw = true;
    if (n <= 0) {
        return -1;
    }
    for (;;) {
        if (draw) {
            if (sel < top) {
                top = sel;
            }
            if (sel >= top + ROWS) {
                top = sel - ROWS + 1;
            }
            header(title);
            for (int i = 0; i < ROWS && top + i < n; i++) {
                char buf[48];
                bool s = top + i == sel;
                int y = TOP + i * RH;
                if (s) {
                    nsp_fill(4, y - 2, NSP_SCREEN_W - 12, RH - 1, C_SEL);
                }
                nsp_text8(10, y, fit(items[top + i], 37, buf), C_TEXT, s ? C_SEL : C_BG);
            }
            if (n > ROWS) {
                int h = ROWS * RH, bh = h * ROWS / n;
                nsp_fill(NSP_SCREEN_W - 5, TOP - 2 + (h - bh) * top / (n - ROWS), 3, bh, C_DIM);
            }
            footer(hint ? hint : "arrows or 8/2: move    enter: choose    esc: back");
            nsp_blit(nsp_fb);
            draw = false;
        }
        char c;
        switch (nsp_menu_key(1000, &c)) {
        case NK_UP:    sel = sel ? sel - 1 : n - 1; draw = true; break;
        case NK_DOWN:  sel = sel + 1 < n ? sel + 1 : 0; draw = true; break;
        case NK_LEFT:  sel = sel > ROWS ? sel - ROWS : 0; draw = true; break;
        case NK_RIGHT: sel = sel + ROWS < n ? sel + ROWS : n - 1; draw = true; break;
        case NK_OK:    return sel;
        case NK_BACK:  return -1;
        case NK_TAB:   return NSP_MENU_HELP;
        case NK_CHAR:
            for (int i = 1; i <= n; i++) {
                int j = (sel + i) % n;
                if (tolower((unsigned char)items[j][0]) == c) {
                    sel = j;
                    draw = true;
                    break;
                }
            }
            break;
        }
    }
}

/* Word wrap in the 8x8 font; returns the number of lines. */
static int wrap(const char *s, int cols, char out[][41], int max)
{
    int n = 0;
    while (*s && n < max) {
        int len = 0, brk = -1;
        while (s[len] && s[len] != '\n' && len < cols) {
            if (s[len] == ' ') {
                brk = len;
            }
            len++;
        }
        if (s[len] && s[len] != '\n' && s[len] != ' ' && brk > 0) {
            len = brk;
        }
        memcpy(out[n], s, len);
        out[n][len] = 0;
        n++;
        s += len;
        if (*s == '\n' || *s == ' ') {
            s++;
        }
    }
    return n;
}

static void show_lines(const char *title, const char *text, const char *hint)
{
    static char lines[25][41];
    int n = wrap(text, 38, lines, 25);
    header(title);
    for (int i = 0; i < n && i < 20; i++) {
        nsp_text8(8, 26 + i * 10, lines[i], C_TEXT, C_BG);
    }
    footer(hint);
    nsp_blit(nsp_fb);
}

void nsp_text_page(const char *title, const char *text)
{
    show_lines(title, text, "esc or enter: back");
    nsp_wait_release();
    for (;;) {
        int k = nsp_menu_key(1000, NULL);
        if (k == NK_OK || k == NK_BACK) {
            return;
        }
    }
}

void nsp_msgbox(const char *title, const char *fmt, ...)
{
    static char msg[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    show_lines(title, msg, "press enter or esc");
    nsp_wait_release();
    for (;;) {
        int k = nsp_menu_key(1000, NULL);
        if (k == NK_OK || k == NK_BACK) {
            return;
        }
    }
}

int nsp_ask(const char *title, const char *msg, const char *yes, const char *no)
{
    char hint[80];
    snprintf(hint, sizeof(hint), "enter: %s      esc: %s", yes, no);
    show_lines(title, msg, hint);
    nsp_wait_release();
    for (;;) {
        int k = nsp_menu_key(1000, NULL);
        if (k == NK_OK) {
            return 1;
        }
        if (k == NK_BACK) {
            return 0;
        }
    }
}

/* ------------------------------------------------------------------ */
#define MAX_ENTRIES 200
typedef struct { char name[72]; bool dir; } Entry;

static bool has_ext(const char *name, const char *const *exts)
{
    size_t n = strlen(name);
    for (; *exts; exts++) {
        size_t e = strlen(*exts);
        if (n > e && !strcasecmp(name + n - e, *exts)) {
            return true;
        }
    }
    return false;
}

static int by_name(const void *a, const void *b)
{
    const Entry *x = a, *y = b;
    if (x->dir != y->dir) {
        return x->dir ? -1 : 1;
    }
    return strcasecmp(x->name, y->name);
}

static int read_dir(const char *dir, Entry *e, const char *const *exts)
{
    int n = 0;
    NUC_DIR *d = nuc_opendir(dir);
    if (!d) {
        return 0;
    }
    struct nuc_dirent *de;
    while (n < MAX_ENTRIES && (de = nuc_readdir(d))) {
        char full[320];
        struct nuc_stat st;
        const char *name = de->d_name;
        if (name[0] == '.' || strlen(name) >= sizeof(e->name)) {
            continue;
        }
        if (snprintf(full, sizeof(full), "%s/%s", dir, name) >= (int)sizeof(full)) {
            continue;
        }
        memset(&st, 0, sizeof(st));
        if (nuc_stat(full, &st)) {
            continue;
        }
        bool is_dir = (st.st_mode & 0170000) == 0040000;
        if (!is_dir && !has_ext(name, exts)) {
            continue;
        }
        strcpy(e[n].name, name);
        e[n].dir = is_dir;
        n++;
    }
    nuc_closedir(d);
    qsort(e, n, sizeof(*e), by_name);
    return n;
}

/* path: in = folder to start in (or a file in it), out = chosen file */
bool nsp_pick_file(const char *title, char *path, size_t size, const char *const *exts)
{
    const char *root = get_documents_dir();
    char dir[256];
    bool ok = false;
    Entry *e = nsp_malloc(sizeof(Entry) * MAX_ENTRIES);
    const char **items = nsp_malloc(sizeof(char *) * (MAX_ENTRIES + 1));
    char (*labels)[80] = nsp_malloc(80 * (MAX_ENTRIES + 1));

    if (!e || !items || !labels) {
        goto out;
    }
    snprintf(dir, sizeof(dir), "%s", path[0] ? path : root);
    for (;;) {
        size_t l = strlen(dir);
        while (l > 1 && dir[l - 1] == '/') {
            dir[--l] = 0;
        }
        bool top = strlen(dir) + 1 <= strlen(root) || !strchr(dir + 1, '/');
        int n = read_dir(dir, e, exts), k = 0;
        if (!top) {
            strcpy(labels[k], "[..] up one folder");
            items[k] = labels[k];
            k++;
        }
        for (int i = 0; i < n; i++, k++) {
            if (e[i].dir) {
                snprintf(labels[k], 80, "[%s]", e[i].name);
            } else {
                snprintf(labels[k], 80, "%s", e[i].name);
                char *dot = strrchr(labels[k], '.');
                if (dot && !strcasecmp(dot, ".tns")) {
                    *dot = 0;
                }
            }
            items[k] = labels[k];
        }
        if (!k) {
            nsp_msgbox(title, "No matching files in\n%s", dir);
            goto out;
        }
        int c;
        do {
            c = nsp_menu(title, items, k, 0, NULL);
        } while (c == NSP_MENU_HELP);
        if (c < 0) {
            goto out;
        }
        if (!top && c-- == 0) {
            *strrchr(dir, '/') = 0;
            continue;
        }
        if (strlen(dir) + 1 + strlen(e[c].name) >= sizeof(dir)) {
            continue;
        }
        strcat(dir, "/");
        strcat(dir, e[c].name);
        if (!e[c].dir) {
            ok = snprintf(path, size, "%s", dir) < (int)size;
            goto out;
        }
    }
out:
    nsp_free(labels);
    nsp_free(items);
    nsp_free(e);
    return ok;
}
