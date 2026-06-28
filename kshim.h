/* Slim userspace shim, used WITH LKL's tools/include kernel headers (which
 * already provide u8/u32/u64, linux/slab.h, atomic.h, hash.h, string.h, ...).
 * This only fills the gaps LKL's tools/include does NOT cover, so the real kxo
 * algorithm sources compile unmodified. Force-included via -include kshim.h.
 *
 * The kmalloc/kfree symbols (declared extern by LKL's slab.h) live in wrap.c. */
#pragma once

#ifndef _GNU_SOURCE
#define _GNU_SOURCE /* qsort_r */
#endif

#include <stdio.h>
#include <stdlib.h>

/* ---- logging: tools/include has no pr_* ---- */
#define pr_info(...) ((void) 0)
#define pr_debug(...) ((void) 0)
#define pr_warn_ratelimited(...) ((void) 0)
#define pr_warn(...) fprintf(stderr, __VA_ARGS__)
#define pr_err(...) fprintf(stderr, __VA_ARGS__)

/* ---- module params: no-ops in userspace ---- */
#define module_param(name, type, perm)
#define MODULE_PARM_DESC(name, desc)

/* ---- atomic64: LKL's tools atomic.h has atomic_t but not atomic64_t.
 * Backed by a C11 _Atomic so the lock-free shared transposition table (tt.c) is
 * genuinely race-free across the sim's benchmark threads, mirroring the kernel's
 * real atomic64. A plain int64_t here would be UB under concurrency (and would
 * make ThreadSanitizer report tt[] as a data race). Relaxed ordering matches the
 * kernel's atomic64_read/set, which carry no barriers. ---- */
#include <stdatomic.h>
#include <stdint.h>
typedef struct {
    _Atomic int64_t counter;
} atomic64_t;
static inline int64_t atomic64_read(const atomic64_t *a)
{
    return atomic_load_explicit(&a->counter, memory_order_relaxed);
}
static inline void atomic64_set(atomic64_t *a, int64_t v)
{
    atomic_store_explicit(&a->counter, v, memory_order_relaxed);
}

/* ---- int_sqrt: kernel's linux/math.h declares it, LKL tools/include lacks the
 * implementation. Integer floor-sqrt, same contract as the kernel's. ---- */
static inline unsigned long int_sqrt(unsigned long x)
{
    unsigned long b, m = 0, y = 0;
    if (x <= 1)
        return x;
    for (b = 1UL << ((8 * sizeof(x) - 2)); b; b >>= 2) {
        unsigned long t = y + b;
        y >>= 1;
        if (x >= t) {
            x -= t;
            y += b;
        }
        (void) m;
    }
    return y;
}

/* ---- misc not in tools/include ---- */
#ifndef cond_resched
#define cond_resched() ((void) 0)
#endif
#ifndef _IOR
#define _IOR(type, nr, size) 0
#endif

/* ---- RL deps that LKL tools/include lacks (only pulled in with -DSIM_HAS_RL,
 * but harmless otherwise). vmalloc/vfree are backed in wrap.c (libc); the
 * kernel's vzalloc is zeroing, so map it to a zeroing wrapper. get_random_u32
 * is the rl LRU/randomness source. workqueue is only needed so ai_game.h's
 * struct work_struct members have a type; RL itself never queues work. ---- */
#include <stddef.h>
void *vmalloc(unsigned long size);
void *vzalloc(unsigned long size);
void vfree(const void *addr);
unsigned int get_random_u32(void);

/* workqueue.h / mutex stubs: ai_game.h embeds work_struct + struct mutex
 * members, but the RL sources only use ai_game.h's rl_fxp/fixed_mul helpers and
 * never touch struct ai_game, so opaque placeholder types are enough to let the
 * struct definition compile. (LKL has a real mutex.h, but ai_game.h does not
 * include it, so these placeholders are what it sees.) */
struct work_struct {
    int sim_unused;
};
struct mutex {
    int sim_unused;
};

/* bitmap helpers: rl_find_state_ht.c uses bitmap_set/clear/weight and
 * find_first_zero_bit but relies on transitive kernel includes for them. LKL
 * tools/include has them in linux/bitmap.h + linux/find.h; pull them in here so
 * the RL source compiles unmodified. */
#include <linux/bitmap.h>
#include <linux/find.h>

/* LKL tools/include has bitmap_clear but not bitmap_set; provide the matching
 * set. Same contract as the kernel's: set `len` bits starting at `start`. */
#ifndef bitmap_set
static inline void bitmap_set(unsigned long *map, unsigned int start, int len)
{
    for (int i = 0; i < len; i++)
        map[(start + i) / (8 * sizeof(long))] |=
            1UL << ((start + i) % (8 * sizeof(long)));
}
#endif

/* PAGE_SIZE/ALIGN only if LKL's headers (pulled in above) didn't already. */
#ifndef PAGE_SIZE
#define PAGE_SIZE 4096UL
#endif
#ifndef ALIGN
#define ALIGN(x, a) (((x) + ((a) - 1)) & ~((unsigned long) (a) - 1))
#endif

/* ---- sort_r -> glibc qsort_r (same (a, b, priv) cmp arg order) ---- */
static inline void kshim_sort_r(void *base,
                                size_t num,
                                size_t size,
                                int (*cmp)(const void *,
                                           const void *,
                                           const void *),
                                void *swap_unused,
                                const void *priv)
{
    (void) swap_unused;
    qsort_r(base, num, size,
            (int (*) (const void *, const void *, void *)) cmp, (void *) priv);
}
#define sort_r(base, n, size, cmp, swap, priv) \
    kshim_sort_r(base, n, size, cmp, swap, priv)
