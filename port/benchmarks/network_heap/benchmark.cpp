/* ---------- headers */

#include "memory/rockall_heap.h"

#include <algorithm>
#include <assert.h>
#include <chrono>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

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

using clock_type = std::chrono::steady_clock;
using samples = std::vector<long long>;

struct s_request
{
	long slot;
	long bytes; /* zero releases the slot */
};

struct s_workload
{
	char const *name;
	std::vector<s_request> requests;
	size_t checkpoint;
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
		work.requests.insert(work.requests.end(), { { 0, k_session_array }, { 1, k_session_array },
			{ 2, k_unsuitable_array }, { 1, 0 }, { 0, 0 }, { 2, 0 } });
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
			work.requests.insert(work.requests.end(), { { slot, 52 }, { slot + 1, 64 } });
		for (long slot = 0; slot < 8; slot++)
			work.requests.push_back({ slot, 0 });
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
			work.requests.push_back({ slot, 0 });
		work.requests.push_back({ slot, 1 + long(seed % 1500) });
		live[slot] = true;
	}
	work.checkpoint = work.requests.size();
	for (long slot = 0; slot < slots; slot++)
	{
		if (live[slot])
			work.requests.push_back({ slot, 0 });
	}
	return work;
}

static s_workload fragmented(long size)
{
	s_workload work = { "holes" };
	long count = size / 1024 * 3 / 4;
	for (long slot = 0; slot < count; slot++)
		work.requests.push_back({ slot, 1024 });
	for (long slot = 0; slot < count; slot += 2)
		work.requests.push_back({ slot, 0 });
	work.checkpoint = work.requests.size();
	for (long slot = 0; slot < count; slot += 2)
		work.requests.push_back({ slot, 1536 });
	for (long slot = 0; slot < count; slot++)
		work.requests.push_back({ slot, 0 });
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
	std::vector<void *> blocks;
	while (void *p = heap.allocate(1024))
	{
		blocks.push_back(p);
		assert(blocks.size() <= size_t(size / 1024));
	}
	assert(!blocks.empty());
	for (auto it = blocks.rbegin(); it != blocks.rend(); ++it)
	{
		assert(heap.verify_pointer(*it) && heap.get_allocation_size(*it) == 1024);
		heap.deallocate(*it);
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
	printf("%s %ld empty_max=%ld full_1024=%zu\n", candidate_name(), size, largest, blocks.size());
}

static long long elapsed(clock_type::time_point start)
{
	return std::chrono::duration_cast<std::chrono::nanoseconds>(clock_type::now() - start).count();
}

/* Only a separate replay may probe capacity. A failed request can compact the page heap. */
enum e_pass { _verify, _capacity, _latency, _throughput };

static s_result replay(s_workload const &work, long size, e_pass pass, samples &allocations, samples &releases)
{
	c_fixed_memory_rockall_heap heap(arena, size, true);
	s_block blocks[k_slots] = {};
	s_result result = {};
	long total_bytes = 0;
	long live = 0;
	size_t index = 0;

	for (s_request request : work.requests)
	{
		s_block &block = blocks[request.slot];
		unsigned char pattern = (unsigned char)(request.slot * 37 + 1);
		if (request.bytes)
		{
			assert(!block.address);
			clock_type::time_point start;
			if (pass == _latency)
				start = clock_type::now();
			block.address = heap.allocate(request.bytes);
			if (block.address)
			{
				block.bytes = heap.get_allocation_size(block.address);
				if (pass == _latency)
					allocations.push_back(elapsed(start));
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
					result.peak = std::max(result.peak, total_bytes);
					result.outside = std::max(result.outside, external_bytes(arena));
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
			clock_type::time_point start;
			if (pass == _latency)
				start = clock_type::now();
			/* network_heap_free_block queries the allocation size twice. */
			long original = heap.get_allocation_size(block.address);
			long bytes = heap.get_allocation_size(block.address);
			heap.deallocate(block.address);
			if (pass == _latency)
				releases.push_back(elapsed(start));
			assert(bytes == original && bytes == block.bytes);
			if (pass == _verify)
				assert(!heap.verify_pointer(block.address));
			block.address = nullptr;
			total_bytes -= bytes;
			live--;
		}
		if (pass == _capacity && ++index == work.checkpoint)
			result.largest = largest_request(heap, size);
	}
	assert(!total_bytes && !live);
	return result;
}

static long long percentile(samples &values, size_t percent)
{
	assert(!values.empty());
	return values[(values.size() * percent + 99) / 100 - 1];
}

static void benchmark(s_workload const &work, long size, int trial)
{
	samples allocations, releases;
	s_result checked = replay(work, size, _verify, allocations, releases);
	s_result capacity = replay(work, size, _capacity, allocations, releases);
	allocations.reserve(checked.allocated * k_repetitions);
	releases.reserve(checked.allocated * k_repetitions);
	for (long i = 0; i < k_repetitions; i++)
		replay(work, size, _latency, allocations, releases);
	assert(allocations.size() == size_t(checked.allocated * k_repetitions) && releases.size() == allocations.size());

	auto start = clock_type::now();
	for (long i = 0; i < k_repetitions; i++)
	{
		s_result timed = replay(work, size, _throughput, allocations, releases);
		assert(timed.failures == checked.failures && timed.allocated == checked.allocated);
	}
	long long ns = elapsed(start);
	std::sort(allocations.begin(), allocations.end());
	std::sort(releases.begin(), releases.end());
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
	for (long size : { k_small_heap, k_large_heap })
	{
		check_heap(size);
		for (auto const &work : { searches(), replication(), mixed(size), fragmented(size) })
			benchmark(work, size, atoi(argv[1]));
	}
	return 0;
}
