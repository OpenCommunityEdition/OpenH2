/* Give both single-threaded benchmarks the same uncontended lock cost.
   Only the in-arena critical section needs the Win32 x86 storage size. */
#pragma once

struct RTL_CRITICAL_SECTION
{
	unsigned long lock;
	unsigned long padding[5];
};

static inline void acquire(unsigned long *lock)
{
	while (__atomic_exchange_n(lock, 1, __ATOMIC_ACQUIRE))
	{
	}
}

static inline void release_lock(unsigned long *lock)
{
	__atomic_store_n(lock, 0, __ATOMIC_RELEASE);
}

#define InitializeCriticalSection(p) ((p)->lock = 0)
#define EnterCriticalSection(p) acquire(&(p)->lock)
#define LeaveCriticalSection(p) release_lock(&(p)->lock)

#define pthread_mutex_t unsigned long
#define PTHREAD_MUTEX_INITIALIZER 0
#define pthread_mutex_lock(p) acquire(p)
#define pthread_mutex_unlock(p) release_lock(p)
