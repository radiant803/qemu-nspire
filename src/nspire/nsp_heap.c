/* Private heap.
 *
 * ndless does not reclaim memory a program got from the OS heap, and QEMU
 * deliberately leaves most of its memory allocated when it exits. Every block
 * taken from the OS is therefore tracked here and handed back in one go.
 *
 * Small requests come from 256 KiB segments managed with boundary tags.
 * Requests of 64 KiB and more get their own OS block.
 *
 * The OS is always left NSP_OS_RESERVE bytes.
 */
#include <stdlib.h>
#include <string.h>
#include "nsp.h"

#define SEG_SIZE   (256u * 1024u)
#define BIG_LIMIT  (64u * 1024u)
#define MAGIC_USED 0x51E40000u
#define MAGIC_FREE 0x51EF0000u
#define MAGIC_BIG  0x51EB0000u
#define MAGIC_MASK 0xffff0000u

/* 16-byte header in front of every block; keeps payloads 16-aligned relative
 * to the segment base, and the segment base is 16-aligned. */
typedef struct Block {
    uint32_t magic;
    uint32_t size;          /* payload bytes, multiple of 16 */
    struct Block *prev;     /* physically previous block in segment */
    uint32_t last;          /* last block of the segment? */
} Block;

typedef struct FreeLinks { Block *next, *prev; } FreeLinks;

typedef struct Seg {
    struct Seg *next, *prev;
    void *raw;              /* pointer returned by the OS */
    uint32_t bytes;         /* requested from the OS */
    uint32_t big;
    uint32_t pad[3];
} Seg;                      /* 32 bytes */

#define NBINS 28
static Block *bins[NBINS];
static Seg *segs;
static size_t os_bytes;

static inline void *payload(Block *b) { return (uint8_t *)b + sizeof(Block); }
static inline Block *header(void *p) { return (Block *)((uint8_t *)p - sizeof(Block)); }
static inline FreeLinks *links(Block *b) { return payload(b); }
static inline Block *next_block(Block *b)
{
    return b->last ? NULL : (Block *)((uint8_t *)payload(b) + b->size);
}

static int bin_of(uint32_t size)
{
    /* 16..256 in 16-byte steps, then powers of two */
    if (size <= 256) {
        return (size >> 4) - 1;
    }
    int b = 16 + (31 - __builtin_clz(size)) - 8;
    return b < NBINS ? b : NBINS - 1;
}

static void bin_add(Block *b)
{
    int i = bin_of(b->size);
    b->magic = MAGIC_FREE;
    links(b)->prev = NULL;
    links(b)->next = bins[i];
    if (bins[i]) {
        links(bins[i])->prev = b;
    }
    bins[i] = b;
}

static void bin_del(Block *b)
{
    FreeLinks *l = links(b);
    if (l->prev) {
        links(l->prev)->next = l->next;
    } else {
        bins[bin_of(b->size)] = l->next;
    }
    if (l->next) {
        links(l->next)->prev = l->prev;
    }
}

/* Take memory from the OS, but never eat into the reserve. */
static void *os_take(size_t n)
{
    void *p = malloc(n);
    if (!p) {
        return NULL;
    }
    void *reserve = malloc(NSP_OS_RESERVE);
    if (!reserve) {
        free(p);
        return NULL;
    }
    free(reserve);
    return p;
}

static Seg *seg_new(size_t body, uint32_t big)
{
    size_t n = sizeof(Seg) + body + 16;
    if (n < body) {
        return NULL;
    }
    void *raw = os_take(n);
    if (!raw) {
        return NULL;
    }
    Seg *s = (Seg *)(((uintptr_t)raw + 15) & ~(uintptr_t)15);
    s->raw = raw;
    s->bytes = n;
    s->big = big;
    s->prev = NULL;
    s->next = segs;
    if (segs) {
        segs->prev = s;
    }
    segs = s;
    os_bytes += n;
    return s;
}

static void seg_drop(Seg *s)
{
    if (s->prev) {
        s->prev->next = s->next;
    } else {
        segs = s->next;
    }
    if (s->next) {
        s->next->prev = s->prev;
    }
    os_bytes -= s->bytes;
    free(s->raw);
}

static bool grow(void)
{
    Seg *s = seg_new(SEG_SIZE, 0);
    if (!s) {
        return false;
    }
    Block *b = (Block *)(s + 1);
    b->size = SEG_SIZE - sizeof(Block);
    b->prev = NULL;
    b->last = 1;
    bin_add(b);
    return true;
}

/* Cut b down to size, returning the tail to the free lists. */
static void split(Block *b, uint32_t size)
{
    if (b->size < size + sizeof(Block) + 16) {
        return;
    }
    Block *t = (Block *)((uint8_t *)payload(b) + size);
    t->size = b->size - size - sizeof(Block);
    t->prev = b;
    t->last = b->last;
    b->size = size;
    b->last = 0;
    Block *n = next_block(t);
    if (n) {
        n->prev = t;
        if (n->magic == MAGIC_FREE) {
            bin_del(n);
            t->size += sizeof(Block) + n->size;
            t->last = n->last;
            Block *nn = next_block(t);
            if (nn) {
                nn->prev = t;
            }
        }
    }
    bin_add(t);
}

static void *take(uint32_t size)
{
    for (int attempt = 0; attempt < 2; attempt++) {
        for (int i = bin_of(size); i < NBINS; i++) {
            for (Block *b = bins[i]; b; b = links(b)->next) {
                if (b->magic != MAGIC_FREE) {
                    nsp_fatal("Internal error: heap damaged at %p", (void *)b);
                }
                if (b->size >= size) {
                    bin_del(b);
                    b->magic = MAGIC_USED;
                    split(b, size);
                    return payload(b);
                }
            }
        }
        if (!grow()) {
            return NULL;
        }
    }
    return NULL;
}

/* Big blocks: Seg, then padding up to the alignment, then Block, payload. */
static void *take_big(size_t align, size_t size)
{
    if (align < 32) {
        align = 32;
    }
    size_t body = size + align + sizeof(Block);
    if (body < size) {
        return NULL;
    }
    Seg *s = seg_new(body, 1);
    if (!s) {
        return NULL;
    }
    uintptr_t p = (uintptr_t)(s + 1) + sizeof(Block);
    p = (p + align - 1) & ~(uintptr_t)(align - 1);
    Block *b = header((void *)p);
    b->magic = MAGIC_BIG;
    b->size = size;
    b->prev = (Block *)s;
    b->last = 1;
    return (void *)p;
}

void *nsp_malloc(size_t n)
{
    if (n > 0x7fffffffu) {
        return NULL;
    }
    n = n ? (n + 15) & ~(size_t)15 : 16;
    return n >= BIG_LIMIT ? take_big(32, n) : take(n);
}

void *nsp_memalign(size_t align, size_t n)
{
    if (n > 0x7fffffffu || (align & (align - 1))) {
        return NULL;
    }
    if (align <= 16) {
        return nsp_malloc(n);
    }
    n = n ? (n + 15) & ~(size_t)15 : 16;
    if (n + align + sizeof(Block) + 16 >= BIG_LIMIT) {
        return take_big(align, n);
    }
    /* Over-allocate, then give the misaligned head back as its own block. */
    uint8_t *p = take(n + align + sizeof(Block) + 16);
    if (!p) {
        return NULL;
    }
    if ((uintptr_t)p & (align - 1)) {
        Block *b = header(p);
        uintptr_t q = ((uintptr_t)p + sizeof(Block) + 16 + align - 1) & ~(uintptr_t)(align - 1);
        Block *a = header((void *)q);
        uint32_t head = (uint8_t *)a - p;
        a->magic = MAGIC_USED;
        a->size = b->size - head - sizeof(Block);
        a->last = b->last;
        a->prev = b;
        b->size = head;
        b->last = 0;
        Block *nx = next_block(a);
        if (nx) {
            nx->prev = a;
        }
        nsp_free(p);
        p = (void *)q;
    }
    split(header(p), n);
    return p;
}

void nsp_free(void *p)
{
    if (!p) {
        return;
    }
    Block *b = header(p);
    if (b->magic == MAGIC_BIG) {
        b->magic = 0;
        seg_drop((Seg *)b->prev);
        return;
    }
    if (b->magic != MAGIC_USED) {
        nsp_fatal("Internal error: bad free at %p", p);
    }
    Block *n = next_block(b);
    if (n && n->magic == MAGIC_FREE) {
        bin_del(n);
        b->size += sizeof(Block) + n->size;
        b->last = n->last;
        n->magic = 0;
    }
    Block *pr = b->prev;
    if (pr && pr->magic == MAGIC_FREE) {
        bin_del(pr);
        pr->size += sizeof(Block) + b->size;
        pr->last = b->last;
        b->magic = 0;
        b = pr;
    }
    n = next_block(b);
    if (n) {
        n->prev = b;
    }
    bin_add(b);
}

void *nsp_calloc(size_t n, size_t m)
{
    uint64_t t = (uint64_t)n * m;
    if (t > 0x7fffffffu) {
        return NULL;
    }
    void *p = nsp_malloc(t);
    if (p) {
        memset(p, 0, t);
    }
    return p;
}

void *nsp_realloc(void *p, size_t n)
{
    if (!p) {
        return nsp_malloc(n);
    }
    Block *b = header(p);
    if (b->magic != MAGIC_USED && b->magic != MAGIC_BIG) {
        nsp_fatal("Internal error: bad realloc at %p", p);
    }
    size_t want = n ? (n + 15) & ~(size_t)15 : 16;
    if (want <= b->size && (b->magic == MAGIC_USED || want >= b->size / 2)) {
        return p;
    }
    void *q = nsp_malloc(n);
    if (!q) {
        return NULL;
    }
    memcpy(q, p, b->size < n ? b->size : n);
    nsp_free(p);
    return q;
}

size_t nsp_heap_used(void)
{
    return os_bytes;
}

size_t nsp_heap_check(void)
{
    for (Seg *s = segs; s; s = s->next) {
        if (s->big) {
            continue;
        }
        Block *prev = NULL;
        for (Block *b = (Block *)(s + 1); b; prev = b, b = next_block(b)) {
            uintptr_t end = (uintptr_t)payload(b) + b->size;
            if ((b->magic != MAGIC_USED && b->magic != MAGIC_FREE) || b->prev != prev ||
                (b->size & 15) || end > (uintptr_t)(s + 1) + SEG_SIZE ||
                (b->last && end != (uintptr_t)(s + 1) + SEG_SIZE)) {
                return (size_t)b;
            }
        }
    }
    return 0;
}

void nsp_heap_release_all(void)
{
    while (segs) {
        seg_drop(segs);
    }
    memset(bins, 0, sizeof(bins));
}

size_t nsp_largest_block(size_t cap)
{
    size_t lo = 0, hi = cap;
    while (hi - lo > 64 * 1024) {
        size_t mid = lo + (hi - lo) / 2;
        void *p = malloc(mid);
        if (p) {
            free(p);
            lo = mid;
        } else {
            hi = mid;
        }
    }
    return lo;
}

/* Measure by really taking blocks, then giving them all back. */
size_t nsp_heap_available(size_t cap)
{
    void *got[24];
    int n = 0;
    size_t total = 0;
    while (n < 24 && total < cap + NSP_OS_RESERVE) {
        size_t sz = nsp_largest_block(cap + NSP_OS_RESERVE - total);
        if (sz < SEG_SIZE) {
            break;
        }
        got[n] = malloc(sz);
        if (!got[n]) {
            break;
        }
        n++;
        total += sz;
    }
    while (n) {
        free(got[--n]);
    }
    return total > NSP_OS_RESERVE ? total - NSP_OS_RESERVE : 0;
}
