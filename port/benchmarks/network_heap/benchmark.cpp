/* ---------- headers */

#include "memory/rockall_heap.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <time.h>
#endif

/* ---------- constants */

enum
{
	k_small_heap = 0x10000,
	k_large_heap = 0x100000,
	k_session_array = 50 * 524,
	k_unsuitable_array = 150 * 8,
	k_slots = 1024,
	k_repetitions = 8
};

static_assert(sizeof(void *) == 4 && sizeof(long) == 4);
static_assert(sizeof(c_rockall_heap) == 12 && sizeof(c_fixed_memory_rockall_heap) == 16);

/* ---------- types */

struct s_samples
{
	long long values[4096 * k_repetitions];
	size_t count;

	void record(long long value)
	{
		assert(count < 4096 * k_repetitions);
		values[count++] = value;
	}
};

struct s_request
{
	long slot;
	long bytes; /* zero releases the slot */
};

struct s_workload
{
	char const *name;
	s_request requests[8192];
	size_t count;
	size_t checkpoint;

	void add(long slot, long bytes)
	{
		assert(count < 8192 && slot >= 0 && slot < k_slots);
		requests[count++] = { slot, bytes };
	}
};

struct s_block
{
	void *address;
	long bytes;
};

struct s_result
{
	long failures;
	long allocated;
	long peak;
	long outside;
	long largest;
};

/* ---------- prototypes */

char const *candidate_name();
extern "C" long external_bytes(void *memory);
extern "C" long largest_slot(void *memory);

/* ---------- globals */

alignas(4096) static unsigned char arena[k_large_heap + 4096];

/* ---------- private code */

static s_workload searches()
{
	s_workload work = { "search" };
	for (long i = 0; i < 256; i++)
	{
		/* Success cancels saved sessions first. Partial creation unwinds in allocation order. */
		work.add(0, k_session_array);
		work.add(1, k_session_array);
		work.add(2, k_unsuitable_array);
		work.add(1, 0);
		work.add(0, 0);
		work.add(2, 0);
	}
	work.checkpoint = 3;
	return work;
}

static s_workload replication()
{
	s_workload work = { "replication" };
	for (long i = 0; i < 512; i++)
	{
		/* A motion and a prediction for each of four local players. */
		for (long slot = 0; slot < 8; slot += 2)
		{
			work.add(slot, 52);
			work.add(slot + 1, 64);
		}
		for (long slot = 0; slot < 8; slot++)
			work.add(slot, 0);
	}
	work.checkpoint = 8;
	return work;
}

static s_workload mixed(long size)
{
	s_workload work = { "mixed" };
	uint32_t seed = 0x9809;
	long slots = size == k_small_heap ? 64 : 512;
	bool live[k_slots] = {};

	for (long i = 0; i < 4096; i++)
	{
		seed = seed * 1664525u + 1013904223u;
		long slot = (seed >> 16) % slots;
		if (live[slot])
			work.add(slot, 0);
		work.add(slot, 1 + long(seed % 1500));
		live[slot] = true;
	}
	work.checkpoint = work.count;
	for (long slot = 0; slot < slots; slot++)
	{
		if (live[slot])
			work.add(slot, 0);
	}
	return work;
}

static s_workload fragmented(long size)
{
	s_workload work = { "holes" };
	long count = size / 1024 * 3 / 4;
	for (long slot = 0; slot < count; slot++)
		work.add(slot, 1024);
	for (long slot = 0; slot < count; slot += 2)
		work.add(slot, 0);
	work.checkpoint = work.count;
	for (long slot = 0; slot < count; slot += 2)
		work.add(slot, 1536);
	for (long slot = 0; slot < count; slot++)
		work.add(slot, 0);
	return work;
}

static long largest_request(c_fixed_memory_rockall_heap &heap, long size)
{
	long low = largest_slot(arena);
	long high = size;
	while (low < high)
	{
		long request = low + (high - low + 1) / 2;
		if (void *block = heap.allocate(request))
		{
			heap.deallocate(block);
			low = request;
		}
		else
			high = request - 1;
	}
	if (low)
	{
		void *block = heap.allocate(low);
		assert(block);
		heap.deallocate(block);
	}
	return low;
}

static void check_heap(long size)
{
	memset(arena + size, 0x5a, 4096);
	c_fixed_memory_rockall_heap heap(arena, size, true);
	assert(!heap.allocate(-1) && !heap.allocate(0x7fffffff));
	void *first = heap.allocate(1);
	void *second = heap.allocate(3);
	assert(first && second && first != second && uintptr_t(second) % 4 == 0);
	assert(heap.get_allocation_size(first) == 1 && heap.get_allocation_size(second) == 3);
	assert(!heap.verify_pointer((char *)second + 1));
	heap.deallocate(first);
	assert(!heap.verify_pointer(first) && heap.verify_pointer(second));
	heap.deallocate(second);
	long largest = largest_request(heap, size);
	assert(largest > 0);
	void *block = heap.allocate(largest);
	assert(block && !heap.allocate(largest + 1));
	assert(!heap.verify_pointer(nullptr) && !heap.verify_pointer(&heap));
	assert(!heap.verify_pointer((char *)block + 1));
	assert(heap.verify_pointer(block) && heap.get_allocation_size(block) == largest);
	heap.deallocate(block);
	assert(!heap.verify_pointer(block));

	/* Exhaust the arena, release in reverse and reuse the same reservation. */
	void *blocks[k_slots];
	long count = 0;
	while (void *p = heap.allocate(1024))
	{
		assert(count < k_slots);
		blocks[count++] = p;
	}
	assert(count > 0);
	for (long i = count - 1; i >= 0; i--)
	{
		assert(heap.verify_pointer(blocks[i]) && heap.get_allocation_size(blocks[i]) == 1024);
		heap.deallocate(blocks[i]);
	}
	assert(largest_request(heap, size) == largest);
	/* Force a partial search even on the large heap. Clean up in creation order. */
	void *guard = heap.allocate(size == k_small_heap ? 16384 : size - 49152);
	void *sessions = heap.allocate(k_session_array);
	assert(guard && sessions && !heap.allocate(k_session_array));
	void *unsuitable = heap.allocate(k_unsuitable_array);
	heap.deallocate(sessions);
	if (unsuitable)
		heap.deallocate(unsuitable);
	heap.deallocate(guard);
	assert(largest_request(heap, size) == largest);
	printf("%s %ld empty_max=%ld full_1024=%ld\n", candidate_name(), size, largest, count);
}

static long long now()
{
#ifdef _WIN32
	LARGE_INTEGER ticks;
	QueryPerformanceCounter(&ticks);
	return ticks.QuadPart;
#else
	timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return time.tv_sec * 1000000000LL + time.tv_nsec;
#endif
}

static long long elapsed(long long start)
{
	long long ticks = now() - start;
#ifdef _WIN32
	static LARGE_INTEGER frequency;
	if (!frequency.QuadPart)
		QueryPerformanceFrequency(&frequency);
	return ticks * 1000000000LL / frequency.QuadPart;
#else
	return ticks;
#endif
}

/* Only a separate replay may probe capacity. A failed request can compact the page heap. */
enum e_pass { _verify, _capacity, _latency, _throughput };

static s_result replay(s_workload const &work, long size, e_pass pass, s_samples &allocations, s_samples &releases)
{
	c_fixed_memory_rockall_heap heap(arena, size, true);
	s_block blocks[k_slots] = {};
	s_result result = {};
	long total_bytes = 0;
	long live = 0;
	for (size_t index = 0; index < work.count; index++)
	{
		s_request request = work.requests[index];
		s_block &block = blocks[request.slot];
		unsigned char pattern = (unsigned char)(request.slot * 37 + 1);
		if (request.bytes)
		{
			assert(!block.address);
			long long start = 0;
			if (pass == _latency)
				start = now();
			block.address = heap.allocate(request.bytes);
			if (block.address)
			{
				block.bytes = heap.get_allocation_size(block.address);
				if (pass == _latency)
					allocations.record(elapsed(start));
				assert(block.bytes == request.bytes);
				total_bytes += block.bytes;
				live++;
				result.allocated++;
				if (pass == _verify)
				{
					uintptr_t offset = (uintptr_t)block.address - (uintptr_t)arena;
					assert(offset % 4 == 0 && offset <= uintptr_t(size - block.bytes));
					assert(heap.verify_pointer(block.address));
					memset(block.address, pattern, block.bytes);
					long outside = external_bytes(arena);
					if (outside > result.outside)
						result.outside = outside;
					if (total_bytes > result.peak)
						result.peak = total_bytes;
				}
			}
			else
				result.failures++;
		}
		else if (block.address)
		{
			if (pass == _verify || pass == _capacity)
			{
				assert(heap.verify_pointer(block.address));
				if (pass == _verify)
				{
					for (long i = 0; i < block.bytes; i++)
						assert(((unsigned char *)block.address)[i] == pattern);
				}
			}
			long long start = 0;
			if (pass == _latency)
				start = now();
			/* network_heap_free_block queries the allocation size twice. */
			long original = heap.get_allocation_size(block.address);
			long bytes = heap.get_allocation_size(block.address);
			heap.deallocate(block.address);
			if (pass == _latency)
				releases.record(elapsed(start));
			assert(bytes == original && bytes == block.bytes);
			if (pass == _verify)
				assert(!heap.verify_pointer(block.address));
			block.address = nullptr;
			total_bytes -= bytes;
			live--;
		}
		if (pass == _capacity && index + 1 == work.checkpoint)
			result.largest = largest_request(heap, size);
	}
	assert(!total_bytes && !live);
	return result;
}

static long long percentile(s_samples &values, size_t percent)
{
	assert(values.count);
	return values.values[(values.count * percent + 99) / 100 - 1];
}

static int compare_samples(void const *left, void const *right)
{
	long long a = *(long long const *)left;
	long long b = *(long long const *)right;
	return (a > b) - (a < b);
}

static void benchmark(s_workload const &work, long size, int trial)
{
	static s_samples allocations, releases;
	allocations.count = releases.count = 0;
	s_result checked = replay(work, size, _verify, allocations, releases);
	s_result capacity = replay(work, size, _capacity, allocations, releases);
	for (long i = 0; i < k_repetitions; i++)
		replay(work, size, _latency, allocations, releases);
	assert(allocations.count == size_t(checked.allocated * k_repetitions) && releases.count == allocations.count);

	auto start = now();
	for (long i = 0; i < k_repetitions; i++)
	{
		s_result timed = replay(work, size, _throughput, allocations, releases);
		assert(timed.failures == checked.failures && timed.allocated == checked.allocated);
	}
	long long ns = elapsed(start);
	qsort(allocations.values, allocations.count, sizeof(long long), compare_samples);
	qsort(releases.values, releases.count, sizeof(long long), compare_samples);
	assert(ns > 0);
	for (long i = 0; i < 4096; i++)
		assert(arena[size + i] == 0x5a);
	printf("heap,%s,%d,%ld,%s,%ld,%ld,%ld,%ld,%ld,%lld,%lld,%lld,%lld,%lld\n",
		candidate_name(), trial, size, work.name, checked.allocated, checked.failures, checked.peak,
		size + long(sizeof(c_fixed_memory_rockall_heap)) + checked.outside, capacity.largest,
		2000000000LL * k_repetitions * checked.allocated / ns,
		percentile(allocations, 50), percentile(allocations, 99), percentile(releases, 50), percentile(releases, 99));
}

/* ---------- public code */

int main(int argc, char **argv)
{
	assert(argc == 2);
	long const sizes[] = { k_small_heap, k_large_heap };
	int trial = atoi(argv[1]);
	for (long size : sizes)
	{
		check_heap(size);
		benchmark(searches(), size, trial);
		benchmark(replication(), size, trial);
		benchmark(mixed(size), size, trial);
		benchmark(fragmented(size), size, trial);
	}
	return 0;
}
