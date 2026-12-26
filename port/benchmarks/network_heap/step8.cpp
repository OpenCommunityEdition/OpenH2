/* ---------- headers */

/* GuvenHuso's unchanged Step 8 allocator, compiled only in this benchmark. */
#include <step8/rockall_heap.cpp>

static_assert(sizeof(ROCKALL_FRONT_END) == 32);
static_assert(sizeof(s_heap_block) == 16);

/* ---------- public code */

char const *candidate_name()
{
	return "step8";
}

/* Step 8 omits this method. Use an independent live-start check for
   verification only. Never dereference the untrusted candidate address. */
bool c_rockall_heap::verify_pointer(void *pointer)
{
	for (s_heap_block *block = m_rockall_front_end->first; block < m_rockall_front_end->end; block = block_next(block))
	{
		if (block + 1 == pointer)
			return block_used(block);
	}
	return false;
}

extern "C" long external_bytes(void *memory)
{
	return 0;
}

extern "C" long largest_slot(void *memory)
{
	return 0;
}
