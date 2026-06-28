#pragma once
/* RL includes <linux/spinlock_types.h> for spinlock_t / DEFINE_SPINLOCK. LKL's
 * tools/include provides those (mapped to pthread_mutex) in <linux/spinlock.h>
 * but ships no separate _types header, so redirect here. */
#include <linux/spinlock.h>
