/* Start-up: checks, launcher, command line.
 * Released under the GNU GPL, version 2 or later. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <libndls.h>
#include <syscall-decls.h>
#include "nsp.h"
#include "nsp_roms.h"

const uint8_t *nsp_builtin_rom(const char *name, uint32_t *size)
{
    for (unsigned i = 0; i < sizeof(nsp_rom_table) / sizeof(nsp_rom_table[0]); i++) {
        if (!strcmp(name, nsp_rom_table[i].name)) {
            *size = nsp_rom_table[i].size;
            return nsp_rom_table[i].data;
        }
    }
    return NULL;
}

#define MB (1024u * 1024u)
/* Needed besides guest RAM: video memory, translation buffer with its tables,
 * and QEMU's own data. */
#define VIDEO_BYTES (1 * MB)
#define OTHER_BYTES (5 * MB / 2)
/* tables of image formats such as qcow2, for two images */
#define IMAGE_BYTES (3 * MB / 4)
#define TB_BYTES(mb) ((mb) * MB + (mb) * MB / 2)

static const uint8_t ram_steps[] = { 2, 4, 6, 8, 12, 16, 24, 32 };
#define NSTEPS ((int)sizeof(ram_steps))
static int ram_max, ram_auto;       /* MB */
static int tb_mb = 2;

static void size_memory(void)
{
    size_t avail = nsp_heap_available(48 * MB);
    size_t block = nsp_largest_block(33 * MB);
    nsp_log("free memory: %u KB, largest block %u KB\n",
            (unsigned)(avail / 1024), (unsigned)(block / 1024));
    for (int i = 0; i < NSTEPS; i++) {
        size_t guest = ram_steps[i] * MB;
        size_t used = guest + VIDEO_BYTES + OTHER_BYTES + IMAGE_BYTES;
        if (used + TB_BYTES(1) <= avail && guest + 64 * 1024 <= block) {
            ram_max = ram_steps[i];
            /* Suggest no more than leaves room for a full-size translation
             * buffer: a small one makes Windows several times slower. */
            if (ram_max <= 8 || (ram_max <= 16 && used + TB_BYTES(4) <= avail)) {
                ram_auto = ram_max;
            }
        }
    }
}

static void choose_tb(int ram, bool discard)
{
    size_t avail = nsp_heap_available(48 * MB);
    /* image formats with tables, and kept changes, need some room as well */
    size_t used = ram * MB + VIDEO_BYTES + OTHER_BYTES + IMAGE_BYTES + (discard ? 2 * MB : 0);
    tb_mb = 1;
    while (tb_mb < 4 && used + TB_BYTES(tb_mb + 1) <= avail) {
        tb_mb++;
    }
}

/* ------------------------------------------------------------------ */
#define MAX_ARGS 64
static char *args[MAX_ARGS + 1];
static int nargs;

static void add(const char *s)
{
    char *p;
    if (nargs >= MAX_ARGS || !(p = nsp_malloc(strlen(s) + 1))) {
        nsp_fatal("Too many options.");
    }
    strcpy(p, s);
    args[nargs++] = p;
    args[nargs] = NULL;
}

static bool ends_with(const char *s, const char *e)
{
    size_t a = strlen(s), b = strlen(e);
    return a >= b && !strcasecmp(s + a - b, e);
}

static bool exists(const char *path)
{
    struct nuc_stat st;
    memset(&st, 0, sizeof(st));
    return !nuc_stat(path, &st) && (st.st_mode & 0170000) != 0040000;
}

/* Turn "disk.img" into the full path of disk.img or disk.img.tns next to the
 * options file, if there is such a file. Otherwise leave it alone. */
static void add_word(const char *dir, const char *word)
{
    char out[400];
    const char *name = word;
    size_t pre = 0;
    if (!strncmp(word, "file=", 5)) {
        pre = 5;
    }
    name += pre;
    size_t len = strcspn(name, pre ? "," : "");
    if (*name && *name != '-' && *name != '/' && len < 100) {
        for (int i = 0; i < 2; i++) {
            char path[300];
            snprintf(path, sizeof(path), "%s/%.*s%s", dir, (int)len, name, i ? ".tns" : "");
            if (exists(path)) {
                snprintf(out, sizeof(out), "%.*s%s%s", (int)pre, word, path, name + len);
                add(out);
                return;
            }
        }
    }
    add(word);
}

static void read_options(const char *path)
{
    char dir[256];
    NspFile *f = nsp_fopen(path, false);
    if (!f) {
        nsp_fatal("Cannot open\n%s", path);
    }
    uint32_t size = nsp_fsize(f);
    if (size > 4096) {
        nsp_fatal("The options file is too long.");
    }
    char *text = nsp_malloc(size + 1);
    if (!text || nsp_pread(f, text, size, 0) != (int)size) {
        nsp_fatal("Cannot read\n%s", path);
    }
    text[size] = 0;
    nsp_fclose(f);
    snprintf(dir, sizeof(dir), "%s", path);
    char *slash = strrchr(dir, '/');
    if (slash) {
        *slash = 0;
    }

    char word[256];
    size_t n = 0;
    char quote = 0;
    bool in = false;
    for (char *p = text;; p++) {
        if (!quote && *p == '#' && !in) {           /* comment */
            while (*p && *p != '\n') {
                p++;
            }
        }
        if (!*p || (!quote && isspace((unsigned char)*p))) {
            if (in) {
                word[n] = 0;
                add_word(dir, word);
            }
            in = false;
            n = 0;
            if (!*p) {
                break;
            }
            continue;
        }
        in = true;
        if (quote ? *p == quote : (*p == '"' || *p == '\'')) {
            quote = quote ? 0 : *p;
            continue;
        }
        if (n + 1 >= sizeof(word)) {
            nsp_fatal("An option is too long.");
        }
        word[n++] = *p;
    }
    if (quote) {
        nsp_fatal("A quote is not closed in\n%s", path);
    }
    nsp_free(text);
}

static bool is_floppy_size(uint32_t n)
{
    static const uint16_t kb[] = { 160, 180, 320, 360, 720, 1200, 1440, 1680, 1722, 2880 };
    for (unsigned i = 0; i < sizeof(kb) / sizeof(kb[0]); i++) {
        if (n == kb[i] * 1024u) {
            return true;
        }
    }
    return false;
}

static const char *const image_exts[] = {
    ".img.tns", ".ima.tns", ".flp.tns", ".vfd.tns", ".dsk.tns", ".hdd.tns", ".raw.tns",
    ".iso.tns", ".qcow2.tns", ".qcow.tns", ".vmdk.tns", ".vdi.tns", ".vhd.tns",
    ".qemu.tns", NULL
};

static void build_args(const char *prog, const char *image, int ram, bool discard)
{
    char num[12];
    bool has_snapshot = false;
    nargs = 0;
    add(prog);
    add("-net"); add("none");
    add("-parallel"); add("none");
    add("-vga"); add("std");
    add("-nodefconfig");
    if (ends_with(image, ".qemu.tns")) {
        read_options(image);
        bool has_m = false, has_tb = false;
        for (int i = 1; i < nargs; i++) {
            if (!strcmp(args[i], "-m") && i + 1 < nargs) {
                has_m = true;
                ram = atoi(args[i + 1]);
                if (ram < 2 || ram > ram_max) {
                    nsp_fatal("%s asks for %s MB of RAM. This calculator can give "
                              "2 to %d MB right now.", strrchr(image, '/') + 1,
                              args[i + 1], ram_max);
                }
            }
            has_tb |= !strcmp(args[i], "-tb-size");
            if (!strcmp(args[i], "-snapshot")) {
                discard = has_snapshot = true;
            }
        }
        choose_tb(ram, discard);
        if (!has_m) {
            snprintf(num, sizeof(num), "%d", ram);
            add("-m"); add(num);
        }
        if (!has_tb) {
            snprintf(num, sizeof(num), "%d", tb_mb);
            add("-tb-size"); add(num);
        }
    } else {
        NspFile *f = nsp_fopen(image, false);
        if (!f) {
            nsp_fatal("Cannot open\n%s", image);
        }
        uint32_t size = nsp_fsize(f);
        nsp_fclose(f);
        if (size < 512) {
            nsp_fatal("This file is too small to be a disk image:\n%s", image);
        }
        if (ends_with(image, ".iso.tns")) {
            add("-cdrom"); add(image);
            add("-boot"); add("d");
        } else if (is_floppy_size(size)) {
            add("-fda"); add(image);
            add("-boot"); add("a");
        } else {
            add("-hda"); add(image);
            add("-boot"); add("c");
        }
        choose_tb(ram, discard);
        snprintf(num, sizeof(num), "%d", ram);
        add("-m"); add(num);
        snprintf(num, sizeof(num), "%d", tb_mb);
        add("-tb-size"); add(num);
    }
    if (discard && ram * MB + VIDEO_BYTES + OTHER_BYTES + IMAGE_BYTES + TB_BYTES(1) + 2 * MB >
                   nsp_heap_available(48 * MB)) {
        nsp_fatal("There is too little free memory to keep disk changes in memory. "
                  "Choose less RAM for the PC, or let the changes be saved.");
    }
    if (discard && !has_snapshot) {
        add("-snapshot");
    }
    for (int i = 0; i < nargs; i++) {
        nsp_log("%s ", args[i]);
    }
    nsp_log("\n");
}

static const char about[] =
    "This is QEMU 0.15.1 emulating a PC with VGA, PS/2 keyboard and mouse, "
    "floppy, hard disk and CD drives.\n\n"
    "Copy disk images to the calculator with .tns added to the name, for "
    "example dos.img.tns or tools.iso.tns.\n\n"
    "\"Disk changes: thrown away\" runs without ever writing to the image.\n\n"
    "Press doc while the PC runs for the menu. Quit from there.\n\n"
    "QEMU is free software under the GNU GPL version 2.";

/* returns false if the user wants to leave */
static bool launch(const char *prog, const char *given)
{
    char path[256];
    int ram = ram_auto, sel = 0;
    bool discard = false;

    if (given) {
        build_args(prog, given, ram, false);
        return true;
    }
    for (;;) {
        char l1[40];
        snprintf(l1, sizeof(l1), "RAM: %d MB%s", ram, ram == ram_auto ? " (suggested)" : "");
        const char *items[] = {
            "Start a disk image...", l1,
            discard ? "Disk changes: thrown away" : "Disk changes: saved",
            "About", "Quit",
        };
        sel = nsp_menu("QEMU for TI-Nspire", items, 5, sel, NULL);
        switch (sel) {
        case 0:
            snprintf(path, sizeof(path), "%s", prog);
            char *slash = strrchr(path, '/');
            if (slash) {
                *slash = 0;
            } else {
                path[0] = 0;
            }
            if (nsp_pick_file("Choose a disk image", path, sizeof(path), image_exts)) {
                build_args(prog, path, ram, discard);
                return true;
            }
            break;
        case 1: {
            int i = 0;
            while (i < NSTEPS && ram_steps[i] <= ram) {
                i++;
            }
            ram = i < NSTEPS && ram_steps[i] <= ram_max ? ram_steps[i] : ram_steps[0];
            break;
        }
        case 2:
            discard = !discard;
            break;
        case 3:
            nsp_text_page("About", about);
            break;
        case NSP_MENU_HELP:
            sel = 0;
            break;
        default:
            return false;
        }
    }
}

int main(int argc, char **argv)
{
    unsigned stack;

    if (nl_isstartup()) {
        return 0;                   /* never start by itself with the calculator */
    }
    if (nl_ndless_rev() < 2016 || nl_hwsubtype() != 2) {
        show_msgbox("QEMU", "This program needs a TI-Nspire CX II with Ndless r2016 or newer.");
        return 0;
    }
    stack = nsp_stack_free();
    nsp_platform_init();
    nsp_log("QEMU 0.15.1 for ndless r%u, stack %u KB\n", nl_ndless_rev(), stack / 1024);
    if (stack && stack < 64 * 1024) {
        nsp_fatal("Only %u KB of stack is available. QEMU needs 64 KB to run safely.\n\n"
                  "Restart the calculator and install Ndless again.", stack / 1024);
    }
    size_memory();
    if (!ram_max) {
        nsp_fatal("Not enough free memory.\n\nRestart the calculator, install Ndless "
                  "again and start QEMU before opening documents.");
    }
    const char *prog = argc > 0 && argv[0] ? argv[0] : "/documents/ndless/qemu.tns";
    if (launch(prog, argc > 1 ? argv[1] : NULL)) {
        nsp_fill(0, 0, NSP_SCREEN_W, NSP_SCREEN_H, 0);
        nsp_text8(8, 8, "Starting the PC...", 0xffff, 0);
        nsp_blit(nsp_fb);
        qemu_main(nargs, args, NULL);
    }
    nsp_exit(0);
}
