/* Backing symbols for the kernel allocator that LKL's tools/include slab.h
 * declares extern (void *kmalloc(size_t, gfp_t); void kfree(void *)). Mapped to
 * libc. kzalloc()/kcalloc() in slab.h pass __GFP_ZERO, so honour it. */
#include <stdlib.h>

#include <linux/slab.h>

void *kmalloc(size_t size, gfp_t flags)
{
    if (flags & __GFP_ZERO)
        return calloc(1, size);
    return malloc(size);
}

void kfree(void *p)
{
    free(p);
}

/* RL (rl_find_state_ht.c) uses vmalloc/vzalloc for its big contiguous state
 * arena and vfree to release it; the kernel's vzalloc zeroes, so honour that.
 * get_random_u32 drives RL's randomness (LRU eviction etc.). Declared in
 * kshim.h; only linked when the sim is built with RL=1. */
void *vmalloc(unsigned long size)
{
    return malloc(size);
}

void *vzalloc(unsigned long size)
{
    return calloc(1, size);
}

void vfree(const void *addr)
{
    free((void *) addr);
}

unsigned int get_random_u32(void)
{
    /* Not cryptographic; RL only needs a cheap PRNG for eviction choices. */
    return ((unsigned int) rand() << 16) ^ (unsigned int) rand();
}

/* LKL's tools/include declares these bitmap primitives extern (used by RL's
 * find_first_zero_bit / bitmap_weight) but ships their bodies in liblkl, which
 * we don't link. Provide straightforward versions. */
#define BITS_PER_LONG_SIM (8 * (int) sizeof(unsigned long))

unsigned int __bitmap_weight(const unsigned long *bitmap, int bits)
{
    unsigned int w = 0;
    for (int i = 0; i < bits; i++)
        if (bitmap[i / BITS_PER_LONG_SIM] & (1UL << (i % BITS_PER_LONG_SIM)))
            w++;
    return w;
}

unsigned long _find_first_zero_bit(const unsigned long *addr, unsigned long size)
{
    for (unsigned long i = 0; i < size; i++)
        if (!(addr[i / BITS_PER_LONG_SIM] & (1UL << (i % BITS_PER_LONG_SIM))))
            return i;
    return size;
}
