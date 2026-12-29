/*
 * Screen, keypad and touchpad of the calculator as QEMU's display and input.
 *
 * Released under the GNU GPL, version 2 or later.
 */
#include "qemu-common.h"
#include "console.h"
#include "sysemu.h"
#include "qemu-timer.h"
#include "block.h"
#include "blockdev.h"

static DisplayState *the_ds;
static DisplayChangeListener dcl;
static console_ch_t cells[NSP_MAX_CELLS];
static int cols, rows, cur_x = -1, cur_y = -1;
static int dirty_from, dirty_to;            /* text rows to redraw */
static bool is_text = true, redraw_all, blit_needed;

/* ---------------------------------------------------------------- */
/* PC keyboard. Codes above 0x80 take the 0xe0 prefix. */
#define E0(c) (0x100 | (c))
enum {
    PC_ESC = 0x01, PC_BKSP = 0x0e, PC_TAB = 0x0f, PC_ENTER = 0x1c, PC_CTRL = 0x1d,
    PC_SHIFT = 0x2a, PC_ALT = 0x38, PC_F1 = 0x3b, PC_F11 = 0x57, PC_F12 = 0x58,
    PC_HOME = E0(0x47), PC_UP = E0(0x48), PC_PGUP = E0(0x49), PC_LEFT = E0(0x4b),
    PC_RIGHT = E0(0x4d), PC_END = E0(0x4f), PC_DOWN = E0(0x50), PC_PGDN = E0(0x51),
    PC_INS = E0(0x52), PC_DELETE = E0(0x53),
};

/* US layout: position in the string is the scan code */
static const char set1[] =
    "\0\0" "1234567890-=\0\0qwertyuiop[]\0\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ";
static const char set1s[] =
    "\0\0" "!@#$%^&*()_+\0\0QWERTYUIOP{}\0\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0\0\0 ";

static int char_to_pc(char c, bool *shift)
{
    int i;
    for (i = 2; i < 0x3a; i++) {
        if (c && i != 0x37 && (set1[i] == c || set1s[i] == c)) {
            *shift = set1[i] != c;
            return i;
        }
    }
    return 0;
}

#define NKEYS (8 * 11)
static uint16_t sent[NKEYS];                /* what each held key was sent as */
static bool ctrl, alt, shift, fn, pc_shift;
static bool digit_arrows, mouse_mode, pad_off;
static bool auto_mouse;                     /* mouse_mode was set by auto_pad() */
static const char *note;                    /* a line shown over the picture for a while */
static int64_t note_until;
static bool want_menu, want_symbols;
static int repeat_code, repeat_sym;
static bool repeat_shift;
static int64_t repeat_at;
static int pad_code;                        /* arrow held on the touchpad */

static void put(int code, bool down)
{
    if (code & 0x100) {
        kbd_put_keycode(0xe0);
    }
    kbd_put_keycode((code & 0x7f) | (down ? 0 : 0x80));
}

static void set_pc_shift(bool on)
{
    if (on != pc_shift) {
        pc_shift = on;
        put(PC_SHIFT, on);
    }
}

static void say_pad_mode(void)
{
    note = pad_off ? "Touchpad: off" : mouse_mode ? "Touchpad: mouse. Press it to click."
                                                  : "Touchpad: arrow keys";
    note_until = nsp_clock_ns() + 3000000000ll;
}

/* A graphics screen on a PC that has switched its mouse on is most likely
 * Windows or the like: make the touchpad its mouse, once, so that a choice
 * made by hand stays. Back to arrow keys when the PC returns to text. */
static void auto_pad(void)
{
    static bool was;
    bool now = !is_text && nsp_guest_mouse && is_graphic_console() &&
               nsp_gfx_width() >= 640;

    if (now && !was) {
        was = true;
        if (!mouse_mode && !pad_off) {
            mouse_mode = auto_mouse = true;
            say_pad_mode();
        }
    } else if (was && is_text && is_graphic_console()) {
        was = false;
        if (auto_mouse) {
            mouse_mode = auto_mouse = false;
        }
    }
}

/* for the monitor and serial consoles, which want characters */
static int code_to_sym(int code, char c)
{
    switch (code) {
    case PC_ENTER:  return '\r';
    case PC_BKSP:   return QEMU_KEY_BACKSPACE;
    case PC_TAB:    return '\t';
    case PC_ESC:    return 27;
    case PC_UP:     return QEMU_KEY_UP;
    case PC_DOWN:   return QEMU_KEY_DOWN;
    case PC_LEFT:   return QEMU_KEY_LEFT;
    case PC_RIGHT:  return QEMU_KEY_RIGHT;
    case PC_HOME:   return QEMU_KEY_HOME;
    case PC_END:    return QEMU_KEY_END;
    case PC_DELETE: return QEMU_KEY_DELETE;
    case PC_PGUP:   return QEMU_KEY_CTRL_PAGEUP;
    case PC_PGDN:   return QEMU_KEY_CTRL_PAGEDOWN;
    }
    if (c && ctrl && qemu_isalpha(c)) {
        return c & 0x1f;
    }
    return (unsigned char)c;
}

static void key_down(int slot, int code, char c, bool need_shift)
{
    if (is_graphic_console()) {
        set_pc_shift(need_shift);
        put(code, true);
        if (slot >= 0) {
            sent[slot] = code;
        }
        repeat_sym = 0;
    } else {
        int sym = code_to_sym(code, c);
        if (sym) {
            kbd_put_keysym(sym);
        }
        repeat_sym = sym;
    }
    repeat_code = code;
    repeat_shift = need_shift;
    repeat_at = nsp_clock_ns() + 450000000ll;
}

static void key_up(int slot)
{
    if (sent[slot]) {
        put(sent[slot], false);
        if (repeat_code == sent[slot]) {
            repeat_code = 0;
        }
        sent[slot] = 0;
        set_pc_shift(shift);
    }
}

static void release_all(void)
{
    int i;
    for (i = 0; i < NKEYS; i++) {
        key_up(i);
    }
    if (pad_code) {
        put(pad_code, false);
        pad_code = 0;
    }
    if (ctrl) {
        put(PC_CTRL, false);
    }
    if (alt) {
        put(PC_ALT, false);
    }
    ctrl = alt = shift = fn = false;
    set_pc_shift(false);
    repeat_code = 0;
}

/* One key of the calculator changed. */
static void key_event(int row, int bit, bool down)
{
    uint32_t code = NSP_KEY(0x10 + row * 2, 1u << bit);
    int slot = row * 11 + bit, pc = 0;
    bool need_shift = shift;
    char c;

    switch (code) {
    case NSP_K_DOC:   want_menu |= down; return;
    case NSP_K_CAT:   want_symbols |= down; return;
    case NSP_K_PAD:
        if (down) {
            mouse_mode = !mouse_mode;
            pad_off = auto_mouse = false;
            say_pad_mode();
        }
        return;
    case NSP_K_FLAG:
        if (down) {
            digit_arrows = !digit_arrows;
            note = digit_arrows ? "Keys 8 4 6 2: arrow keys" : "Keys 8 4 6 2: digits";
            note_until = nsp_clock_ns() + 3000000000ll;
        }
        return;
    case NSP_K_MENU:  fn = down; return;
    case NSP_K_CTRL:
        ctrl = down;
        if (is_graphic_console()) {
            put(PC_CTRL, down);
        }
        return;
    case NSP_K_VAR:
        alt = down;
        if (is_graphic_console()) {
            put(PC_ALT, down);
        }
        return;
    case NSP_K_SHIFT:
        shift = down;
        if (is_graphic_console()) {
            set_pc_shift(down);
        }
        return;
    }
    if (!down) {
        key_up(slot);
        repeat_code = 0;
        return;
    }
    switch (code) {
    case NSP_K_ESC:   pc = PC_ESC; break;
    case NSP_K_TAB:   pc = PC_TAB; break;
    case NSP_K_ENTER:
    case NSP_K_RET:   pc = PC_ENTER; break;
    case NSP_K_DEL:   pc = fn ? PC_DELETE : PC_BKSP; break;
    }
    if (pc) {
        key_down(slot, pc, 0, shift);
        return;
    }
    c = nsp_key_char(code, false);
    if (!c) {
        return;
    }
    if (fn) {
        switch (c) {
        case '0':           pc = PC_F1 + 9; break;
        case '1' ... '9':   pc = PC_F1 + (c - '1'); break;
        case '-':           pc = PC_F11; break;
        case '+':           pc = PC_F12; break;
        case 'h':           pc = PC_HOME; break;
        case 'e':           pc = PC_END; break;
        case 'u':           pc = PC_PGUP; break;
        case 'd':           pc = PC_PGDN; break;
        case 'i':           pc = PC_INS; break;
        case 'z':
            nsp_zoom = (nsp_zoom + 1) % 3;
            redraw_all = true;
            return;
        default:            return;
        }
    } else if (digit_arrows) {
        switch (c) {
        case '8': pc = PC_UP; break;
        case '2': pc = PC_DOWN; break;
        case '4': pc = PC_LEFT; break;
        case '6': pc = PC_RIGHT; break;
        case '7': pc = PC_HOME; break;
        case '1': pc = PC_END; break;
        case '9': pc = PC_PGUP; break;
        case '3': pc = PC_PGDN; break;
        }
    }
    if (pc) {
        key_down(slot, pc, 0, shift);
        return;
    }
    c = nsp_key_char(code, shift);
    pc = char_to_pc(c, &need_shift);
    if (pc) {
        key_down(slot, pc, c, need_shift);
    }
}

/* Keys are sampled from the poll hook, more often than the screen refreshes,
 * so that quick taps are not lost. */
#define RING 32
static NspKeys ring[RING], last_sample, last_done;
static unsigned ring_in, ring_out;
static int64_t sampled_at;

void nsp_ui_sample(void)
{
    int64_t now = nsp_clock_ns();
    NspKeys k;

    if (!the_ds || now - sampled_at < 8000000) {
        return;
    }
    sampled_at = now;
    nsp_keys_read(&k);
    if (memcmp(&k, &last_sample, sizeof(k)) && ring_in - ring_out < RING) {
        last_sample = k;
        ring[ring_in++ % RING] = k;
    }
}

static void do_keys(void)
{
    while (ring_out != ring_in) {
        NspKeys *k = &ring[ring_out++ % RING];
        int r, b, pass;

        /* releases first, then modifiers, then the rest */
        for (pass = 0; pass < 3; pass++) {
            for (r = 0; r < 8; r++) {
                uint16_t diff = k->row[r] ^ last_done.row[r];
                for (b = 0; b < 11; b++) {
                    uint32_t code = NSP_KEY(0x10 + r * 2, 1u << b);
                    bool down = k->row[r] >> b & 1;
                    bool mod = code == NSP_K_CTRL || code == NSP_K_SHIFT ||
                               code == NSP_K_VAR || code == NSP_K_MENU;
                    if ((diff >> b & 1) && pass == (!down ? 0 : mod ? 1 : 2)) {
                        key_event(r, b, down);
                    }
                }
            }
        }
        last_done = *k;
    }
    if (repeat_code && nsp_clock_ns() >= repeat_at) {
        repeat_at = nsp_clock_ns() + 50000000ll;
        if (repeat_sym) {
            kbd_put_keysym(repeat_sym);
        } else if (is_graphic_console()) {
            put(repeat_code, true);
        }
    }
}

static void do_pad(void)
{
    static bool was_touching;
    static int last_x, last_y, buttons, rest_x, rest_y;
    NspPad p;
    int dx = 0, dy = 0, code = 0;

    if (pad_off || !nsp_pad_read(&p)) {
        memset(&p, 0, sizeof(p));
    }
    if (p.touching && was_touching) {
        /* pad units to pixels, keeping the remainder for slow movement */
        rest_x += p.x - last_x;
        rest_y += last_y - p.y;
        dx = rest_x / 5;
        dy = rest_y / 5;
        rest_x -= dx * 5;
        rest_y -= dy * 5;
    } else {
        rest_x = rest_y = 0;
    }
    was_touching = p.touching;
    last_x = p.x;
    last_y = p.y;

    if (mouse_mode && !fn) {
        int b = p.pressed ? (shift ? MOUSE_EVENT_RBUTTON : MOUSE_EVENT_LBUTTON) : 0;
        if (dx || dy || b != buttons) {
            buttons = b;
            kbd_mouse_event(dx, dy, 0, b);
        }
    } else if (buttons) {
        buttons = 0;                /* the mode changed with the button held */
        kbd_mouse_event(0, 0, 0, 0);
    } else if (p.pressed) {
        int col = p.x * 3 / (p.w + 1), row = p.y * 3 / (p.h + 1);
        if (col == 1 && row == 1) {
            code = PC_ENTER;
        } else if (col == 1) {
            code = row == 2 ? (fn ? PC_PGUP : PC_UP) : (fn ? PC_PGDN : PC_DOWN);
        } else if (row == 1) {
            code = col == 2 ? (fn ? PC_END : PC_RIGHT) : (fn ? PC_HOME : PC_LEFT);
        }
    } else if ((dx || dy) && nsp_zoom && nsp_pan(-dx, -dy)) {
        redraw_all = true;
    }
    if (code != pad_code) {
        if (pad_code) {
            if (is_graphic_console()) {
                put(pad_code, false);
            }
            if (repeat_code == pad_code) {
                repeat_code = 0;
            }
        }
        pad_code = code;
        if (code) {
            key_down(-1, code, 0, shift);
        }
    }
}

/* ---------------------------------------------------------------- */
static const char help_text[] =
    "doc    this emulator's menu\n"
    "ctrl, shift   same as on a PC\n"
    "var    Alt        del   Backspace\n"
    "menu   Fn key: hold it with\n"
    "   1..9 0 - +   F1 .. F12\n"
    "   del Delete    i Insert\n"
    "   h Home  e End  u PgUp  d PgDn\n"
    "   z   magnify the screen\n"
    "book key   list of all symbols\n"
    "calculator key  touchpad: arrows\n"
    "           or mouse (shift: right)\n"
    "flag   8 4 6 2 become arrow keys\n"
    "EE :    pi \\    e^x \"    (-) _\n"
    "\n"
    "Emergency exit: hold esc and del\n"
    "for three seconds.";

static const char *const floppy_exts[] = { ".img.tns", ".ima.tns", ".flp.tns", ".vfd.tns", NULL };
static const char *const cd_exts[] = { ".iso.tns", NULL };

static void change_disk(const char *dev, const char *title, const char *const *exts)
{
    char path[256] = "";

    if (nsp_pick_file(title, path, sizeof(path), exts) &&
        do_change_block(NULL, dev, path, NULL) < 0) {
        nsp_msgbox(title, "Could not insert\n%s\n\n%s", path, nsp_log_tail(160));
    }
}

static void menu_loop(void)
{
    static const char *const zooms[] = { "Screen size: whole", "Screen size: large",
                                         "Screen size: largest" };
    int sel = 0;

    for (;;) {
        const char *items[12];
        items[0] = "Continue";
        items[1] = zooms[nsp_zoom];
        items[2] = pad_off ? "Touchpad: off" : mouse_mode ? "Touchpad: mouse" : "Touchpad: arrow keys";
        items[3] = digit_arrows ? "8 4 6 2: arrow keys" : "8 4 6 2: digits";
        items[4] = "Press Ctrl+Alt+Del";
        items[5] = "Change floppy...";
        items[6] = "Change CD...";
        items[7] = "Show: PC screen";
        items[8] = "Show: QEMU monitor";
        items[9] = "Show: serial port";
        items[10] = "Restart the PC";
        items[11] = "Quit";
        sel = nsp_menu("QEMU - paused", items, 12, sel, "tab: help     esc: continue");
        switch (sel) {
        case 1: nsp_zoom = (nsp_zoom + 1) % 3; continue;
        case 2:
            auto_mouse = false;
            if (pad_off) {
                pad_off = false;
            } else if (mouse_mode) {
                mouse_mode = false;
                pad_off = true;
            } else {
                mouse_mode = true;
            }
            continue;
        case 3: digit_arrows = !digit_arrows; continue;
        case 4:
            put(PC_CTRL, true);
            put(PC_ALT, true);
            put(PC_DELETE, true);
            put(PC_DELETE, false);
            put(PC_ALT, false);
            put(PC_CTRL, false);
            return;
        case 5: change_disk("floppy0", "Choose a floppy image", floppy_exts); return;
        case 6: change_disk("ide1-cd0", "Choose a CD image", cd_exts); return;
        case 7: console_select(0); return;
        case 8: console_select(1); return;
        case 9: console_select(2); return;
        case 10:
            if (nsp_ask("Restart", "Restart the emulated PC now?\n\nAnything it has not saved is lost.",
                        "restart", "cancel")) {
                qemu_system_reset_request();
                return;
            }
            continue;
        case 11:
            if (nsp_ask("Quit", "Switch the emulated PC off and leave QEMU?\n\n"
                        "Anything it has not saved is lost.", "quit", "cancel")) {
                qemu_system_shutdown_request();
                return;
            }
            continue;
        case NSP_MENU_HELP:
            nsp_text_page("Keys", help_text);
            sel = 0;
            continue;
        default:
            return;
        }
    }
}

static void symbols(void)
{
    static const char list[] = "!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~";
    int n = sizeof(list) - 1, sel = 0, i, k;
    bool sh;

    for (;;) {
        nsp_fill(56, 60, 208, 112, NSP_RGB(18, 24, 38));
        nsp_text8(64, 66, "Choose a symbol", NSP_RGB(255, 102, 0), NSP_RGB(18, 24, 38));
        for (i = 0; i < n; i++) {
            char s[2] = { list[i], 0 };
            int x = 66 + i % 8 * 24, y = 84 + i / 8 * 20;
            uint16_t bg = i == sel ? NSP_RGB(255, 102, 0) : NSP_RGB(40, 50, 70);
            nsp_fill(x, y, 20, 16, bg);
            nsp_text8(x + 6, y + 4, s, i == sel ? 0 : 0xffff, bg);
        }
        nsp_blit(nsp_fb);
        k = nsp_menu_key(1000, NULL);
        if (k == NK_LEFT) {
            sel = (sel + n - 1) % n;
        } else if (k == NK_RIGHT) {
            sel = (sel + 1) % n;
        } else if (k == NK_UP) {
            sel = sel >= 8 ? sel - 8 : sel;
        } else if (k == NK_DOWN) {
            sel = sel + 8 < n ? sel + 8 : sel;
        } else if (k == NK_BACK) {
            return;
        } else if (k == NK_OK) {
            break;
        }
    }
    k = char_to_pc(list[sel], &sh);
    if (is_graphic_console()) {
        set_pc_shift(sh);
        put(k, true);
        put(k, false);
        set_pc_shift(false);
    } else {
        kbd_put_keysym(list[sel]);
    }
}

static void modal(void (*run)(void))
{
    bool running = vm_running || run == menu_loop;   /* Continue also resumes */

    release_all();
    if (vm_running) {
        vm_stop(VMSTOP_USER);
    }
    nsp_wait_release();
    run();
    nsp_wait_release();
    nsp_keys_read(&last_sample);
    last_done = last_sample;
    ring_in = ring_out = 0;
    want_menu = want_symbols = false;
    if (running) {
        vm_start();
    }
    redraw_all = true;
}

static bool disk_full;

static void vm_changed(void *opaque, int running, int reason)
{
    if (!running && reason == VMSTOP_DISKFULL) {
        disk_full = true;
    }
}

static void disk_full_box(void)
{
    nsp_msgbox("The PC is paused", "There is no room left for what the PC wants to write "
               "to its disk: either the calculator's storage is full, or, when changes "
               "are thrown away, the memory for them is used up.\n\n"
               "Press doc and choose Continue to try again, or Quit.");
}

/* ---------------------------------------------------------------- */
void nsp_screen_is_text(int text)
{
    if (is_text != !!text) {
        is_text = text;
        redraw_all |= is_text;
    }
}

static void d_update(DisplayState *s, int x, int y, int w, int h)
{
    dirty_from = MIN(dirty_from, MAX(y, 0));
    dirty_to = MAX(dirty_to, y + h);
}

static void d_resize(DisplayState *s)
{
    cols = MIN(ds_get_width(s), 160);
    rows = MIN(ds_get_height(s), NSP_MAX_CELLS / MAX(cols, 1));
    redraw_all = true;
}

static void d_cursor(DisplayState *s, int x, int y)
{
    if (cur_x != x || cur_y != y) {
        dirty_from = MIN(dirty_from, MAX(MIN(y, cur_y), 0));
        dirty_to = MAX(dirty_to, MAX(y, cur_y) + 1);
        cur_x = x;
        cur_y = y;
    }
}

static void status_line(bool force)
{
    static char shown[84];
    char s[84];
    int y, h;

    if (nsp_free_band(&y, &h) < 12) {
        return;
    }
    snprintf(s, sizeof(s), " doc: menu   %s   %s   %s%s%s%s%s",
             pad_off ? "pad: off   " : mouse_mode ? "pad: mouse " : "pad: arrows",
             digit_arrows ? "8462: arrows" : "8462: digits",
             ctrl ? "Ctrl " : "", alt ? "Alt " : "", shift ? "Shift " : "", fn ? "Fn " : "",
             vm_running ? "" : " PAUSED");
    if (force || strcmp(s, shown)) {
        strcpy(shown, s);
        nsp_fill(0, NSP_SCREEN_H - 11, NSP_SCREEN_W, 11, NSP_RGB(18, 24, 38));
        nsp_text4(2, NSP_SCREEN_H - 9, s, NSP_RGB(150, 160, 178), NSP_RGB(18, 24, 38));
        blit_needed = true;
    }
}

static void d_refresh(DisplayState *s)
{
    int64_t t0 = nsp_clock_ns(), cost;
    bool full;

    nsp_ui_sample();
    auto_pad();
    do_keys();
    do_pad();
    if (disk_full) {
        disk_full = false;
        modal(disk_full_box);
    } else if (want_menu) {
        modal(menu_loop);
    } else if (want_symbols) {
        modal(symbols);
    }

    if (note && nsp_clock_ns() > note_until) {
        note = NULL;
        redraw_all = true;
    }
    full = redraw_all;
    redraw_all = false;
    if (full) {
        vga_hw_invalidate();
    }
    dirty_from = rows;
    dirty_to = 0;
    if (!is_graphic_console()) {
        static const uint16_t std[16] = {
            NSP_RGB(0, 0, 0), NSP_RGB(0, 0, 170), NSP_RGB(0, 170, 0), NSP_RGB(0, 170, 170),
            NSP_RGB(170, 0, 0), NSP_RGB(170, 0, 170), NSP_RGB(170, 85, 0), NSP_RGB(170, 170, 170),
            NSP_RGB(85, 85, 85), NSP_RGB(85, 85, 255), NSP_RGB(85, 255, 85), NSP_RGB(85, 255, 255),
            NSP_RGB(255, 85, 85), NSP_RGB(255, 85, 255), NSP_RGB(255, 255, 85), NSP_RGB(255, 255, 255),
        };
        memcpy(nsp_text_pal, std, sizeof(std));
        is_text = true;
    }
    vga_hw_text_update(cells);
    full |= redraw_all;             /* the mode may just have changed */
    redraw_all = false;

    if (is_text) {
        if (full || dirty_from < dirty_to) {
            nsp_draw_cells((const uint32_t *)cells, cols, rows, cur_x, cur_y,
                           full ? -1 : dirty_from, dirty_to);
            blit_needed = true;
        }
    } else if (nsp_gfx_end()) {
        blit_needed = true;
    }
    status_line(full);
    if (note && !is_text) {     /* text screens have the status line */
        nsp_fill(0, NSP_SCREEN_H - 14, NSP_SCREEN_W, 14, NSP_RGB(18, 24, 38));
        nsp_text8(4, NSP_SCREEN_H - 11, note, 0xffff, NSP_RGB(18, 24, 38));
        blit_needed = true;
    }
    if (blit_needed) {
        blit_needed = false;
        nsp_blit(nsp_fb);
    }

    /* 25 pictures a second at most, and no more than a third of the time */
    cost = (nsp_clock_ns() - t0) / 1000000;
    dcl.gui_timer_interval = MIN(MAX(40, cost * 3), 250);
}

void nsp_display_init(DisplayState *ds)
{
    the_ds = ds;
    dcl.dpy_update = d_update;
    dcl.dpy_resize = d_resize;
    dcl.dpy_refresh = d_refresh;
    dcl.dpy_text_cursor = d_cursor;
    register_displaychangelistener(ds, &dcl);
    redraw_all = true;
    qemu_add_vm_change_state_handler(vm_changed, NULL);
    nsp_keys_read(&last_sample);
    last_done = last_sample;
}
