/*
 * "file" block protocol on top of the calculator's file system.
 *
 * With -snapshot (or snapshot=on) the image is opened read-only and changed
 * sectors are kept in memory, so the file on the calculator is never written.
 *
 * Released under the GNU GPL, version 2 or later.
 */
#include "qemu-common.h"
#include "qemu-timer.h"
#include "block_int.h"
#include "module.h"

#define OV_SHIFT 12
#define OV_PAGE  (1u << OV_SHIFT)
#define OV_L2    1024
#define OV_LIMIT (6u * 1024 * 1024)

typedef struct {
    NspFile *f;
    bool overlay;
    uint32_t length;            /* bytes, as seen by the guest */
    uint8_t ***l1;              /* overlay pages */
    uint32_t l1_size, used;
} BDRVNspState;

bool nsp_open_overlay;          /* set by block.c around an open with snapshot */
static QEMUTimer *flush_timer;

static void flush_cb(void *opaque)
{
    nsp_flush_all_files();
}

static int nsp_file_open(BlockDriverState *bs, const char *filename, int flags)
{
    BDRVNspState *s = bs->opaque;

    strstart(filename, "file:", &filename);
    s->overlay = nsp_open_overlay;
    s->f = nsp_fopen(filename, (flags & BDRV_O_RDWR) && !s->overlay);
    if (!s->f) {
        return -errno;
    }
    s->length = nsp_fsize(s->f);
    if (s->overlay) {
        s->l1_size = (0x80000000u >> OV_SHIFT) / OV_L2;
        s->l1 = nsp_calloc(s->l1_size, sizeof(*s->l1));
        if (!s->l1) {
            nsp_fclose(s->f);
            return -ENOMEM;
        }
    }
    return 0;
}

static uint8_t **ov_slot(BDRVNspState *s, uint32_t page, bool create)
{
    uint8_t ***l2 = &s->l1[page / OV_L2];

    if (!*l2) {
        if (!create) {
            return NULL;
        }
        *l2 = nsp_calloc(OV_L2, sizeof(**l2));
        if (!*l2) {
            return NULL;
        }
    }
    return &(*l2)[page % OV_L2];
}

static int file_get(BDRVNspState *s, uint8_t *buf, uint32_t len, uint32_t off)
{
    int r = nsp_pread(s->f, buf, len, off);

    if (r < 0) {
        return r;
    }
    if (r < len) {
        memset(buf + r, 0, len - r);
    }
    return 0;
}

static int nsp_file_read(BlockDriverState *bs, int64_t sector, uint8_t *buf, int nb)
{
    BDRVNspState *s = bs->opaque;
    uint32_t off, len;

    if (sector < 0 || nb < 0 || sector + nb > (0x7fffffff >> 9)) {
        return -EIO;
    }
    off = sector << 9;
    len = (uint32_t)nb << 9;
    if (!s->overlay) {
        return file_get(s, buf, len, off);
    }
    while (len) {
        uint32_t in = off & (OV_PAGE - 1);
        uint32_t n = MIN(len, OV_PAGE - in);
        uint8_t **slot = ov_slot(s, off >> OV_SHIFT, false);

        if (slot && *slot) {
            memcpy(buf, *slot + in, n);
        } else {
            int r = file_get(s, buf, n, off);
            if (r) {
                return r;
            }
        }
        buf += n;
        off += n;
        len -= n;
    }
    return 0;
}

/* Kept changes must not take the memory the emulator itself still needs. */
static bool headroom(BDRVNspState *s)
{
    void *p;

    if (s->used % (32 * OV_PAGE)) {
        return true;
    }
    p = nsp_malloc(768 * 1024);
    nsp_free(p);
    return p != NULL;
}

static int nsp_file_write(BlockDriverState *bs, int64_t sector, const uint8_t *buf, int nb)
{
    BDRVNspState *s = bs->opaque;
    uint32_t off, len;

    if (sector < 0 || nb < 0 || sector + nb > (0x7fffffff >> 9)) {
        return -EIO;
    }
    off = sector << 9;
    len = (uint32_t)nb << 9;
    if (!s->overlay) {
        int r = nsp_pwrite(s->f, buf, len, off);
        if (r < 0) {
            return r;
        }
        s->length = nsp_fsize(s->f);
        /* Push it out to flash once the disk has been quiet for a second. */
        if (!flush_timer) {
            flush_timer = qemu_new_timer_ms(rt_clock, flush_cb, NULL);
        }
        qemu_mod_timer(flush_timer, qemu_get_clock_ms(rt_clock) + 1000);
        return 0;
    }
    while (len) {
        uint32_t in = off & (OV_PAGE - 1);
        uint32_t n = MIN(len, OV_PAGE - in);
        uint8_t **slot = ov_slot(s, off >> OV_SHIFT, true);

        if (!slot) {
            return -ENOSPC;
        }
        if (!*slot) {
            uint8_t *p;
            int r;
            if (s->used >= OV_LIMIT || !headroom(s) || !(p = nsp_malloc(OV_PAGE))) {
                return -ENOSPC;
            }
            r = file_get(s, p, OV_PAGE, off & ~(OV_PAGE - 1));
            if (r) {
                nsp_free(p);
                return r;
            }
            *slot = p;
            s->used += OV_PAGE;
        }
        memcpy(*slot + in, buf, n);
        buf += n;
        off += n;
        len -= n;
    }
    if (off > s->length) {
        s->length = off;
    }
    return 0;
}

static void nsp_file_close(BlockDriverState *bs)
{
    BDRVNspState *s = bs->opaque;
    uint32_t i, j;

    if (s->l1) {
        for (i = 0; i < s->l1_size; i++) {
            if (s->l1[i]) {
                for (j = 0; j < OV_L2; j++) {
                    nsp_free(s->l1[i][j]);
                }
                nsp_free(s->l1[i]);
            }
        }
        nsp_free(s->l1);
        s->l1 = NULL;
    }
    if (s->f) {
        nsp_fclose(s->f);
        s->f = NULL;
    }
}

static int nsp_file_flush(BlockDriverState *bs)
{
    BDRVNspState *s = bs->opaque;

    return s->overlay ? 0 : nsp_fflush(s->f);
}

static int64_t nsp_file_getlength(BlockDriverState *bs)
{
    BDRVNspState *s = bs->opaque;

    return s->length;
}

static int nsp_file_truncate(BlockDriverState *bs, int64_t offset)
{
    BDRVNspState *s = bs->opaque;

    /* Growing is all the image formats need; the gap reads as zeros and is
     * filled when something is written behind it. */
    if (offset < s->length || offset > 0x7fffffff) {
        return -ENOTSUP;
    }
    if (offset > s->length && !s->overlay) {
        static const uint8_t zero;
        int r = nsp_pwrite(s->f, &zero, 1, offset - 1);
        if (r < 0) {
            return r;
        }
    }
    s->length = offset;
    return 0;
}

static int nsp_file_has_zero_init(BlockDriverState *bs)
{
    return 1;
}

static BlockDriver bdrv_nsp_file = {
    .format_name    = "file",
    .protocol_name  = "file",
    .instance_size  = sizeof(BDRVNspState),
    .bdrv_file_open = nsp_file_open,
    .bdrv_read      = nsp_file_read,
    .bdrv_write     = nsp_file_write,
    .bdrv_close     = nsp_file_close,
    .bdrv_flush     = nsp_file_flush,
    .bdrv_getlength = nsp_file_getlength,
    .bdrv_truncate  = nsp_file_truncate,
    .bdrv_has_zero_init = nsp_file_has_zero_init,
};

static void bdrv_nsp_init(void)
{
    flush_timer = NULL;
    bdrv_register(&bdrv_nsp_file);
}

block_init(bdrv_nsp_init);
