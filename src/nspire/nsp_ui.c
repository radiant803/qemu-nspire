/* Drawing: text cells, scaled graphics, plain text and boxes.
 * Released under the GNU GPL, version 2 or later. */
#include <string.h>
#include "nsp.h"
#include "nsp_fonts.h"

#define W NSP_SCREEN_W
#define H NSP_SCREEN_H

uint16_t nsp_fb[W * H];
uint16_t nsp_linebuf[NSP_MAX_SRC_W + 16];
uint16_t nsp_text_pal[16];
int nsp_zoom;

static int pan_x, pan_y;            /* source pixels */
static int max_pan_x, max_pan_y;
static int band_y = H;              /* first free row below the picture */

void nsp_fill(int x, int y, int w, int h, uint16_t c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > W) { w = W - x; }
    if (y + h > H) { h = H - y; }
    for (; h > 0; h--, y++) {
        uint16_t *p = nsp_fb + y * W + x;
        for (int i = 0; i < w; i++) {
            p[i] = c;
        }
    }
}

static void glyph8(int x, int y, uint8_t ch, uint16_t fg, uint16_t bg, int rep)
{
    const uint8_t *g = font8x8[ch];
    if (x < 0 || x + 8 > W) {
        return;
    }
    for (int r = 0; r < 8 * rep; r++, y++) {
        if (y < 0 || y >= H) {
            continue;
        }
        uint16_t *p = nsp_fb + y * W + x;
        uint8_t b = g[r / rep];
        for (int i = 0; i < 8; i++) {
            p[i] = (b & (0x80 >> i)) ? fg : bg;
        }
    }
}

static void glyph4(int x, int y, uint8_t ch, uint16_t fg, uint16_t bg)
{
    const uint8_t *g = font4x8[ch];
    if (x < 0 || x + 4 > W || y < 0 || y + 8 > H) {
        return;
    }
    uint16_t *p = nsp_fb + y * W + x;
    for (int r = 0; r < 8; r++, p += W) {
        uint8_t b = g[r];
        p[0] = (b & 8) ? fg : bg;
        p[1] = (b & 4) ? fg : bg;
        p[2] = (b & 2) ? fg : bg;
        p[3] = (b & 1) ? fg : bg;
    }
}

int nsp_text8(int x, int y, const char *s, uint16_t fg, uint16_t bg)
{
    for (; *s && x + 8 <= W; s++, x += 8) {
        glyph8(x, y, (uint8_t)*s, fg, bg, 1);
    }
    return x;
}

int nsp_text4(int x, int y, const char *s, uint16_t fg, uint16_t bg)
{
    for (; *s && x + 4 <= W; s++, x += 4) {
        glyph4(x, y, (uint8_t)*s, fg, bg);
    }
    return x;
}

int nsp_free_band(int *y, int *h)
{
    *y = band_y;
    *h = H - band_y;
    return *h;
}

bool nsp_pan(int dx, int dy)
{
    int ox = pan_x, oy = pan_y;
    pan_x += dx;
    pan_y += dy;
    pan_x = pan_x > max_pan_x ? max_pan_x : pan_x < 0 ? 0 : pan_x;
    pan_y = pan_y > max_pan_y ? max_pan_y : pan_y < 0 ? 0 : pan_y;
    return pan_x != ox || pan_y != oy;
}

/* ------------------------------------------------------------------ */
/* Text modes */
static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

void nsp_draw_cells(const uint32_t *cells, int cols, int rows, int cur_x, int cur_y,
                    int y_from, int y_to)
{
    static int l_cols, l_rows, l_zoom = -1, l_x0 = -1, l_y0 = -1, l_cx = -1, l_cy = -1;
    int cw, ch, rep = 1;

    if (cols <= 0 || rows <= 0) {
        return;
    }
    if (nsp_zoom == 0 && cols > 40) {
        cw = 4;
        ch = 8;
    } else {
        cw = 8;
        ch = nsp_zoom == 2 ? 16 : 8;
        rep = ch / 8;
    }
    int vis_c = clampi(W / cw, 1, cols), vis_r = clampi(H / ch, 1, rows);
    int x0 = 0, y0 = 0;

    max_pan_x = max_pan_y = 0;
    /* Keep the cursor in view when not everything fits. */
    if (vis_c < cols) {
        x0 = l_x0 < 0 ? 0 : l_x0;
        if (cur_x >= 0) {
            if (cur_x < x0) {
                x0 = cur_x - vis_c / 4;
            } else if (cur_x >= x0 + vis_c) {
                x0 = cur_x - vis_c * 3 / 4;
            }
        }
        x0 = clampi(x0, 0, cols - vis_c);
    }
    if (vis_r < rows) {
        y0 = l_y0 < 0 ? 0 : l_y0;
        if (cur_y >= 0) {
            if (cur_y < y0) {
                y0 = cur_y;
            } else if (cur_y >= y0 + vis_r) {
                y0 = cur_y - vis_r + 1;
            }
        }
        y0 = clampi(y0, 0, rows - vis_r);
    }

    bool all = cols != l_cols || rows != l_rows || nsp_zoom != l_zoom || x0 != l_x0 ||
               y0 != l_y0 || y_from < 0;
    int left = (W - vis_c * cw) / 2;
    if (cols != l_cols || rows != l_rows || nsp_zoom != l_zoom || y_from < 0) {
        nsp_fill(0, 0, W, H, 0);
    }
    for (int r = 0; r < vis_r; r++) {
        int sr = r + y0;
        if (!all && !(sr >= y_from && sr < y_to) && sr != cur_y && sr != l_cy) {
            continue;
        }
        const uint32_t *c = cells + sr * cols + x0;
        for (int i = 0; i < vis_c; i++) {
            uint16_t fg = nsp_text_pal[(c[i] >> 8) & 15];
            uint16_t bg = nsp_text_pal[(c[i] >> 12) & 15];
            if (cw == 4) {
                glyph4(left + i * 4, r * 8, c[i] & 0xff, fg, bg);
            } else {
                glyph8(left + i * 8, r * ch, c[i] & 0xff, fg, bg, rep);
            }
        }
        if (sr == cur_y && cur_x >= x0 && cur_x < x0 + vis_c) {
            uint16_t fg = nsp_text_pal[(c[cur_x - x0] >> 8) & 15];
            uint16_t bg = nsp_text_pal[(c[cur_x - x0] >> 12) & 15];
            nsp_fill(left + (cur_x - x0) * cw, r * ch + ch - 2 * rep, cw, 2 * rep,
                     fg != bg ? fg : (uint16_t)~bg);
        }
    }
    band_y = vis_r * ch;
    l_cols = cols;
    l_rows = rows;
    l_zoom = nsp_zoom;
    l_x0 = x0;
    l_y0 = y0;
    l_cx = cur_x;
    l_cy = cur_y;
    (void)l_cx;
}

/* ------------------------------------------------------------------ */
/* Graphics modes.
 *
 * Whole-screen view: each incoming line is shrunk to at most 320 pixels right
 * away and kept in "half" (one row per source line); rows are then averaged
 * vertically. A screen that fits is copied unchanged. Magnified view: the
 * visible part is copied 1:1 (zoom 1) or doubled (zoom 2). */
static int src_w, src_h, dst_w, dst_h, off_x, off_y;
static uint16_t *half;              /* dst_w * src_h, or NULL */
static size_t half_size;
static uint8_t touched[H / 8 + 1];  /* output rows to recompute */
static bool any_touched;
static uint16_t xmap[W + 1];        /* first source column of each output column */

static inline uint16_t avg2(uint16_t a, uint16_t b)
{
    return (a & b) + (((a ^ b) & 0xF7DE) >> 1);
}

/* average of n RGB565 pixels at the given stride */
static uint16_t avgn(const uint16_t *p, int n, int stride)
{
    static const uint16_t recip[9] = { 0, 4096, 2048, 1366, 1024, 820, 683, 586, 512 };
    uint32_t rb = 0, g = 0;
    if (n > 8) {
        stride *= (n + 7) / 8;
        n = n / ((n + 7) / 8);
    }
    for (int i = 0; i < n; i++, p += stride) {
        rb += *p & 0xF81F;
        g += *p & 0x07E0;
    }
    uint32_t r = ((rb >> 11) * recip[n]) >> 12;
    uint32_t b = ((rb & 0x7ff) * recip[n]) >> 12;
    g = ((g >> 5) * recip[n]) >> 12;
    return r << 11 | g << 5 | b;
}

int nsp_gfx_width(void)
{
    return src_w;
}

void nsp_gfx_begin(int w, int h)
{
    src_w = clampi(w, 1, NSP_MAX_SRC_W);
    src_h = clampi(h, 1, NSP_MAX_SRC_H);
    any_touched = false;
    memset(touched, 0, sizeof(touched));
    nsp_fill(0, 0, W, H, 0);

    if (nsp_zoom) {
        int vw = W / nsp_zoom, vh = H / nsp_zoom;
        max_pan_x = src_w > vw ? src_w - vw : 0;
        max_pan_y = src_h > vh ? src_h - vh : 0;
        nsp_pan(0, 0);
        dst_w = clampi(src_w * nsp_zoom, 1, W);
        dst_h = clampi(src_h * nsp_zoom, 1, H);
    } else {
        max_pan_x = max_pan_y = 0;
        dst_w = src_w < W ? src_w : W;
        if (src_h <= H) {
            dst_h = src_h;
        } else if (src_h % 2 == 0 && src_h / 2 <= H) {
            dst_h = src_h / 2;
        } else {
            dst_h = H;
        }
        for (int x = 0; x <= dst_w; x++) {
            xmap[x] = x * src_w / dst_w;
        }
        if (dst_h != src_h) {
            size_t need = (size_t)dst_w * src_h * 2;
            if (need > half_size) {
                nsp_free(half);
                half = nsp_malloc(need);
                half_size = half ? need : 0;
            }
            if (half) {
                memset(half, 0, need);
            }
        }
    }
    off_x = (W - dst_w) / 2;
    /* leave the free rows at the bottom, for the status line */
    off_y = nsp_zoom || dst_h > 220 ? (H - dst_h) / 2 : 0;
    band_y = off_y + dst_h;
}

static void shrink_line(uint16_t *d, const uint16_t *s)
{
    if (dst_w == src_w) {
        memcpy(d, s, dst_w * 2);
    } else if (src_w == dst_w * 2) {
        for (int x = 0; x < dst_w; x++, s += 2) {
            d[x] = avg2(s[0], s[1]);
        }
    } else {
        for (int x = 0; x < dst_w; x++) {
            d[x] = avgn(s + xmap[x], xmap[x + 1] - xmap[x], 1);
        }
    }
}

void nsp_gfx_line(int y, const uint16_t *src)
{
    if (!(y & 31)) {
        nsp_ui_sample();            /* a full picture takes a while */
    }
    if (y < 0 || y >= src_h) {
        return;
    }
    if (nsp_zoom) {
        int r = (y - pan_y) * nsp_zoom;
        if (r < 0 || r >= dst_h) {
            return;
        }
        uint16_t *d = nsp_fb + (off_y + r) * W + off_x;
        if (nsp_zoom == 1) {
            memcpy(d, src + pan_x, dst_w * 2);
        } else {
            for (int x = 0; x < dst_w; x++) {
                d[x] = src[pan_x + x / 2];
            }
            if (r + 1 < dst_h) {
                memcpy(d + W, d, dst_w * 2);
            }
        }
        any_touched = true;
        return;
    }
    if (dst_h == src_h) {
        shrink_line(nsp_fb + (off_y + y) * W + off_x, src);
        any_touched = true;
        return;
    }
    int r = y * dst_h / src_h;
    if (!half) {                    /* short of memory: just take one line */
        shrink_line(nsp_fb + (off_y + r) * W + off_x, src);
    } else {
        shrink_line(half + y * dst_w, src);
        /* rounding can make a source line count for the next row too */
        touched[r >> 3] |= 1 << (r & 7);
        if (r + 1 < dst_h) {
            touched[(r + 1) >> 3] |= 1 << ((r + 1) & 7);
        }
    }
    any_touched = true;
}

bool nsp_gfx_end(void)
{
    if (!any_touched) {
        return false;
    }
    any_touched = false;
    if (nsp_zoom || dst_h == src_h || !half) {
        return true;
    }
    for (int r = 0; r < dst_h; r++) {
        if (!(r & 31)) {
            nsp_ui_sample();
        }
        if (!(touched[r >> 3] & (1 << (r & 7)))) {
            continue;
        }
        int a = r * src_h / dst_h, b = (r + 1) * src_h / dst_h;
        const uint16_t *s = half + a * dst_w;
        uint16_t *d = nsp_fb + (off_y + r) * W + off_x;
        if (b - a == 2) {
            for (int x = 0; x < dst_w; x++) {
                d[x] = avg2(s[x], s[x + dst_w]);
            }
        } else {
            for (int x = 0; x < dst_w; x++) {
                d[x] = avgn(s + x, b - a, dst_w);
            }
        }
    }
    memset(touched, 0, sizeof(touched));
    return true;
}

void nsp_gfx_blank(void)
{
    nsp_fill(0, 0, W, H, 0);
    band_y = 200;
    any_touched = true;
}
