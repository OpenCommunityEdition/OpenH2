#define CSERIES_ASSERT_ACTION_LOOP
#include "cseries/cseries.h"
#include "memory/rockall_heap.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\rockall_heap.cpp"

// The Rockall allocator is external. Its virtual interfaces here follow
// external_libraries/rockall/interface, with the game's custom heaps below.
class CACHE;
class FIND;
class HEAP;
class NEW_PAGE;
class THREAD_SAFE;

class ROCKALL_BACK_END
{
public:
	ROCKALL_BACK_END();

	virtual void DeleteArea(void *memory, int size, bool user);
	virtual int NaturalSize();
	virtual void *NewArea(int alignment_mask, int size, bool user);
	virtual ~ROCKALL_BACK_END();
};

class ROCKALL_FRONT_END
{
public:
	struct CACHE_DETAILS
	{
		int AllocationSize;
		int CacheSize;
		int ChunkSize;
		int PageSize;
	};

	CACHE **Array;
	CACHE *Caches;
	HEAP *Heap;
	NEW_PAGE *NewPage;
	FIND *PrivateFind;
	FIND *PublicFind;
	ROCKALL_BACK_END *RockallBackEnd;
	THREAD_SAFE *ThreadSafe;
	bool GlobalDelete;
	int GuardWord;
	int NumberOfCaches;
	int TotalSize;

	ROCKALL_FRONT_END(CACHE_DETAILS *caches1, CACHE_DETAILS *caches2, int find_cache_size,
		int find_cache_threshold, int find_size, int max_free_space, int *new_page_sizes,
		ROCKALL_BACK_END *back_end, bool recycle, bool single_image, int stride1, int stride2, bool thread_safe);

	virtual bool Delete(void *pointer, int size = -1);
	virtual bool Details(void *pointer, int *size);
	virtual bool KnownArea(void *pointer);
	virtual bool MultipleDelete(int actual, void *pointers[], int size = -1);
	virtual bool MultipleNew(int *actual, void *pointers[], int requested, int size, int *space = NULL, bool zero = false);
	virtual void *New(int size, int *space = NULL, bool zero = false);
	virtual void *Resize(void *pointer, int size, int move, int *space = NULL, bool no_delete = false, bool zero = false);
	virtual bool Verify(void *pointer, int *space = NULL);
	virtual void DeleteAll(bool recycle = true);
	virtual void LockAll();
	virtual bool Truncate(int size = 0);
	virtual void UnlockAll();
	virtual bool Walk(bool *active, void **address, int *space = NULL);
	virtual ~ROCKALL_FRONT_END();
};

static_assert(sizeof(ROCKALL_FRONT_END) == 0x58, "ROCKALL_FRONT_END");

inline void *operator new(size_t, void *pointer) noexcept
{
	return pointer;
}

void profile_enter(wchar_t const *name);
void profile_exit(void);

class c_profile_section_scoped
{
public:
	explicit c_profile_section_scoped(wchar_t const *name)
	{
		profile_enter(name);
	}

	~c_profile_section_scoped()
	{
		profile_exit();
	}
};

inline size_t align_address(size_t address, long alignment_bits)
{
	size_t mask = (long)((1ULL << alignment_bits) - 1);

	return (address + mask) & ~mask;
}

inline void *align_pointer(void *pointer, long alignment_bits)
{
	return (void *)align_address((size_t)pointer, alignment_bits);
}

inline void *offset_pointer(void *pointer, long offset)
{
	return (byte *)pointer + offset;
}

inline __int64 pointer_difference(void const *start, void const *end)
{
	return (byte const *)end - (byte const *)start;
}

inline bool pointer_is_aligned(void const *pointer, long alignment_bits)
{
	return ((size_t)pointer & (long)((1ULL << alignment_bits) - 1)) == 0;
}

#define CEILING(n, ceiling) ((n) > (ceiling) ? (ceiling) : (n))
#define PIN(n, floor, ceiling) ((n) < (floor) ? (floor) : CEILING(n, ceiling))
#define IN_RANGE(value, begin, end) (PIN(value, begin, end) == (value))
#define BIT_VECTOR_TEST_FLAG(vector, bit) ((((unsigned long const *)(vector))[(bit) >> LONG_BITS_BITS] & FLAG((bit) & (LONG_BITS - 1))) != 0)
#define BIT_VECTOR_SET_FLAG(vector, bit, value) \
	((value) ? (((unsigned long *)(vector))[(bit) >> LONG_BITS_BITS] |= FLAG((bit) & (LONG_BITS - 1))) \
		: (((unsigned long *)(vector))[(bit) >> LONG_BITS_BITS] &= ~FLAG((bit) & (LONG_BITS - 1))))

template<typename t_type>
__forceinline t_type *_assert_return(t_type *pointer, char const *string, char const *file, long line)
{
	match_vassert(file, line, pointer, string);
	return pointer;
}

#define match_assert_return(file, line, pointer) match_assert_return_expanded(file, line, pointer)
#define match_assert_return_expanded(file, line, pointer) _assert_return( pointer, #pointer, file, line )

enum
{
	k_rockall_page_size_bits = 12,
	k_rockall_page_size = 1 << k_rockall_page_size_bits,
	k_rockall_find_cache_size = 2048,
	k_rockall_find_cache_threshold = 0,
	k_rockall_find_size = 1024,
	k_rockall_maximum_free_space = 0x100000,
	k_rockall_stride1 = 4,
	k_rockall_stride2 = 1024,
	k_rockall_maximum_debug_heap_alignment_bits = 5
};

/* ---------- types */

/* Lives at the start of the memory it manages, and fills exactly one page of it. */
class c_fixed_memory_rockall_backend :
	public ROCKALL_BACK_END
{
public:
	c_fixed_memory_rockall_backend(void *start_address, long size, long *allocated_page_count_tracker, bool initialize_tracker) :
		m_start_address(offset_pointer(start_address, sizeof(*this))),
		m_end_address(offset_pointer(start_address, size)),
		m_allocated_page_count_tracker(allocated_page_count_tracker)
	{
		c_profile_section_scoped scope(L"rockall_backend");

		match_assert(THIS_FILE, 36, this==start_address);
		match_assert(THIS_FILE, 37, size-sizeof(*this)<=k_maximum_number_of_pages*k_rockall_page_size);
		match_assert(THIS_FILE, 38, align_pointer(start_address, k_rockall_page_size_bits)==start_address);
		match_assert(THIS_FILE, 39, align_pointer(m_start_address, k_rockall_page_size_bits)==m_start_address);
		match_assert(THIS_FILE, 40, m_allocated_page_count_tracker);

		csmemset(m_used_pages_bit_vector, 0, sizeof(m_used_pages_bit_vector));
		m_total_page_count = size / k_rockall_page_size - 1;

		if (initialize_tracker)
		{
			*m_allocated_page_count_tracker = 0;
		}
	}

	virtual void DeleteArea(void *memory, int size, bool user)
	{
		c_profile_section_scoped scope(L"rockall_backend");
		long start_offset;
		long start_page_index;
		long end_page_index;

		match_assert(THIS_FILE, 61, IN_RANGE(memory, m_start_address, m_end_address));
		match_assert(THIS_FILE, 62, IN_RANGE(offset_pointer(memory, size), m_start_address, m_end_address));

		start_offset = pointer_difference(m_start_address, memory);
		start_page_index = start_offset / k_rockall_page_size;
		end_page_index = (start_offset + size + k_rockall_page_size - 1) / k_rockall_page_size;

		match_assert(THIS_FILE, 68, start_page_index<=end_page_index);
		match_assert(THIS_FILE, 69, IN_RANGE(start_page_index, 0, m_total_page_count-1));
		match_assert(THIS_FILE, 70, IN_RANGE(end_page_index, 0, m_total_page_count));

		flag_and_check_pages(start_page_index, end_page_index - start_page_index, false);

		match_assert(THIS_FILE, 74, m_allocated_page_count_tracker);
		*m_allocated_page_count_tracker -= end_page_index - start_page_index;
	}

	virtual int NaturalSize()
	{
		c_profile_section_scoped scope(L"rockall_backend");

		return k_rockall_page_size;
	}

	virtual void *NewArea(int alignment_mask, int size, bool user)
	{
		c_profile_section_scoped scope(L"rockall_backend");
		void *new_pointer = NULL;
		long page_alignment_count = 0;
		long page_alignment_bits = 0;

		switch (alignment_mask)
		{
		case 0x0FFF:
			page_alignment_count = 1;
			page_alignment_bits = 0;
			break;
		case 0x1FFF:
			page_alignment_count = 2;
			page_alignment_bits = 1;
			break;
		case 0x3FFF:
			page_alignment_count = 4;
			page_alignment_bits = 2;
			break;
		case 0x7FFF:
			page_alignment_count = 8;
			page_alignment_bits = 3;
			break;
		case 0xFFFF:
			page_alignment_count = 16;
			page_alignment_bits = 4;
			break;
		default:
			match_vassert(THIS_FILE, 131, false, "unsupported alignment size");
		}

		if (page_alignment_count > 0)
		{
			long page_count = (size + k_rockall_page_size - 1) / k_rockall_page_size;
			long first_page_index = pointer_difference(m_start_address,
				align_pointer(m_start_address, page_alignment_bits + k_rockall_page_size_bits)) / k_rockall_page_size;
			long base_page_index = first_page_index;

			while (first_page_index + page_count <= m_total_page_count)
			{
				bool available = true;
				long next_page_index = first_page_index;

				for (long page_index = first_page_index, end_page_index = first_page_index + page_count;
					page_index < end_page_index && available;
					page_index++, next_page_index++)
				{
					available = !BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 156, m_used_pages_bit_vector), page_index);
				}

				if (available)
				{
					break;
				}

				first_page_index = align_address(MAX(first_page_index + 1, next_page_index) - base_page_index, page_alignment_bits) + base_page_index;
			}

			if (first_page_index + page_count <= m_total_page_count)
			{
				flag_and_check_pages(first_page_index, page_count, true);
				new_pointer = offset_pointer(m_start_address, first_page_index * k_rockall_page_size);

				match_assert(THIS_FILE, 175, ((size_t)new_pointer & alignment_mask)==0);

				match_assert(THIS_FILE, 177, m_allocated_page_count_tracker);
				*m_allocated_page_count_tracker += page_count;
			}
		}

		return new_pointer;
	}

private:
	enum
	{
		/* What is left of the page after the other members. */
		k_used_pages_bit_vector_size = k_rockall_page_size - 5 * sizeof(void *),
		k_maximum_number_of_pages = k_used_pages_bit_vector_size * CHAR_BITS
	};

	void flag_and_check_pages(long start_page_index, long page_count, bool commit)
	{
		c_profile_section_scoped scope(L"rockall_backend");

		match_assert(THIS_FILE, 193, start_page_index<m_total_page_count);
		match_assert(THIS_FILE, 194, start_page_index+page_count<=m_total_page_count);

		for (long page_index = start_page_index; page_index < start_page_index + page_count; page_index++)
		{
			match_vassert(THIS_FILE, 198, page_index >= 0 && (page_index >> LONG_BITS_BITS) < NUMBEROF(m_used_pages_bit_vector), "BIT_VECTOR_TEST_FLAG_OK(m_used_pages_bit_vector, page_index)");
			match_vassert(THIS_FILE, 199, !BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 199, m_used_pages_bit_vector), page_index) == commit, "!BIT_VECTOR_TEST_FLAG(m_used_pages_bit_vector, page_index)==commit");
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 200, m_used_pages_bit_vector), page_index, commit);
		}
	}

	void *m_start_address;
	void *m_end_address;
	dword m_used_pages_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_number_of_pages)];
	long *m_allocated_page_count_tracker;
	long m_total_page_count;
};

static_assert(sizeof(c_fixed_memory_rockall_backend) == k_rockall_page_size, "c_fixed_memory_rockall_backend");

/* The default back end, with a limit to how much it allocates. */
class c_capped_memory_rockall_backend :
	public ROCKALL_BACK_END
{
public:
	c_capped_memory_rockall_backend(long maximum_allocated_size, long *allocated_size_tracker, bool initialize_tracker) :
		m_max_allocated_size(maximum_allocated_size),
		m_allocated_size_tracker(allocated_size_tracker)
	{
		match_assert(THIS_FILE, 234, m_allocated_size_tracker);

		if (initialize_tracker)
		{
			*m_allocated_size_tracker = 0;
		}
	}

	virtual void DeleteArea(void *memory, int size, bool user)
	{
		if (memory)
		{
			match_assert(THIS_FILE, 250, m_allocated_size_tracker);
			*m_allocated_size_tracker -= size;
			match_assert(THIS_FILE, 252, *m_allocated_size_tracker>=0);
		}

		ROCKALL_BACK_END::DeleteArea(memory, size, user);
	}

	virtual void *NewArea(int alignment_mask, int size, bool user)
	{
		void *new_pointer = NULL;

		if (*m_allocated_size_tracker + size <= m_max_allocated_size)
		{
			new_pointer = ROCKALL_BACK_END::NewArea(alignment_mask, size, user);
		}

		if (new_pointer)
		{
			match_assert(THIS_FILE, 274, m_allocated_size_tracker);
			*m_allocated_size_tracker += size;
			match_assert(THIS_FILE, 276, *m_allocated_size_tracker<=m_max_allocated_size);
		}

		return new_pointer;
	}

private:
	long m_max_allocated_size;
	long *m_allocated_size_tracker;
};

/* An aligned allocation of a debug heap has its offset from the heap's own pointer stored right before it. */
typedef unsigned long t_pointer_offset;

class c_heap_pointer;

class c_user_pointer
{
public:
	c_heap_pointer *get_heap_pointer()
	{
		return (c_heap_pointer *)offset_pointer(this, -(long)((t_pointer_offset *)this)[-1]);
	}
};

class c_heap_pointer
{
public:
	static long calculate_heap_size(long size, long alignment_bits)
	{
		long maximum_offset = MAX((1ULL << alignment_bits), 2 * sizeof(t_pointer_offset));

		return size + maximum_offset;
	}

	c_heap_pointer(long alignment_bits)
	{
		c_user_pointer *user_pointer;
		long offset;

		match_assert(THIS_FILE, 305, alignment_bits>k_rockall_maximum_debug_heap_alignment_bits);

		user_pointer = get_user_pointer(alignment_bits);
		offset = pointer_difference(this, user_pointer);
		match_assert(THIS_FILE, 310, offset>=sizeof(t_pointer_offset));

		*(t_pointer_offset *)offset_pointer(user_pointer, -(long)sizeof(t_pointer_offset)) = offset;
	}

	c_user_pointer *get_user_pointer(long alignment_bits)
	{
		return (c_user_pointer *)align_pointer(this, alignment_bits);
	}
};

/* ---------- globals */

static ROCKALL_FRONT_END::CACHE_DETAILS g_rockall_small_caches[] =
{
	{ 4, 0, 32, 512 },
	{ 8, 0, 32, 512 },
	{ 12, 0, 64, 512 },
	{ 16, 0, 64, 512 },
	{ 20, 0, 64, 512 },
	{ 24, 0, 512, 512 },
	{ 28, 0, 512, 512 },
	{ 32, 0, 512, 512 },
	{ 40, 0, 512, 512 },
	{ 48, 0, 512, 512 },
	{ 56, 0, 512, 512 },
	{ 64, 0, 1024, 1024 },
	{ 80, 0, 1024, 1024 },
	{ 96, 0, 1024, 1024 },
	{ 112, 0, 1024, 1024 },
	{ 128, 0, 2048, 2048 },
	{ 160, 0, 2048, 2048 },
	{ 192, 0, 2048, 2048 },
	{ 224, 0, 2048, 2048 },
	{ 256, 0, 4096, 4096 },
	{ 320, 0, 4096, 4096 },
	{ 384, 0, 4096, 4096 },
	{ 448, 0, 4096, 4096 },
	{ 512, 0, 4096, 4096 },
	{ 576, 0, 8192, 8192 },
	{ 640, 0, 4096, 4096 },
	{ 704, 0, 4096, 4096 },
	{ 768, 0, 4096, 4096 },
	{ 832, 0, 8192, 8192 },
	{ 896, 0, 8192, 8192 },
	{ 960, 0, 4096, 4096 },
	{ 0, 0, 0, 0 }
};

static ROCKALL_FRONT_END::CACHE_DETAILS g_rockall_large_caches[] =
{
	{ 1024, 0, 8192, 8192 },
	{ 2048, 0, 8192, 8192 },
	{ 3072, 0, 8192, 8192 },
	{ 4096, 0, 65536, 65536 },
	{ 5120, 0, 65536, 65536 },
	{ 6144, 0, 65536, 65536 },
	{ 7168, 0, 65536, 65536 },
	{ 8192, 0, 65536, 65536 },
	{ 9216, 0, 65536, 65536 },
	{ 10240, 0, 65536, 65536 },
	{ 12288, 0, 65536, 65536 },
	{ 16384, 0, 65536, 65536 },
	{ 21504, 0, 65536, 65536 },
	{ 32768, 0, 65536, 65536 },
	{ 65536, 0, 65536, 65536 },
	{ 65536, 0, 65536, 65536 },
	{ 0, 0, 0, 0 }
};

static int g_rockall_new_page_sizes[] = { 1, 4, 16, 64, 0 };

/* ---------- public code */

c_rockall_heap::c_rockall_heap(ROCKALL_FRONT_END *rockall_front_end, bool is_debug_heap) :
	m_rockall_front_end(rockall_front_end),
	m_extant_allocation_count(0),
	m_is_debug_heap(is_debug_heap)
{
	match_assert(THIS_FILE, 341, m_rockall_front_end);
}

c_rockall_heap::~c_rockall_heap()
{
	if (m_rockall_front_end)
	{
		delete m_rockall_front_end;
		m_rockall_front_end = NULL;
	}
}

void *c_rockall_heap::allocate(size_t size)
{
	void *block = NULL;

	match_assert(THIS_FILE, 361, m_rockall_front_end);

	c_profile_section_scoped scope(L"rockall_heap_frontend");

	block = m_rockall_front_end->New((int)size);

	if (!block)
	{
		m_rockall_front_end->Truncate();
		block = m_rockall_front_end->New((int)size);
	}

	if (block)
	{
		m_extant_allocation_count++;
	}

	return block;
}

void c_rockall_heap::deallocate(void *pointer)
{

	match_assert(THIS_FILE, 383, m_rockall_front_end);

	c_profile_section_scoped scope(L"rockall_heap_frontend");

	m_rockall_front_end->Delete(pointer);

	if (pointer)
	{
		m_extant_allocation_count--;
	}
}

void *c_rockall_heap::reallocate(void *pointer, size_t new_size)
{
	void *new_pointer;

	match_assert(THIS_FILE, 400, m_rockall_front_end);

	new_pointer = NULL;

	if (new_size > 0)
	{
		new_pointer = m_rockall_front_end->Resize(pointer, (int)new_size, 1);
	}
	else
	{
		deallocate(pointer);
	}

	if (!pointer && new_pointer)
	{
		m_extant_allocation_count++;
	}

	return new_pointer;
}

bool c_rockall_heap::verify_pointer(void *pointer)
{
	return m_rockall_front_end->Verify(pointer);
}

void *c_rockall_heap::allocate_aligned(long size, long alignment_bits)
{
	void *new_pointer = NULL;

	match_assert(THIS_FILE, 435, alignment_bits>=0);

	if (can_use_default_allocation(alignment_bits))
	{
		long aligned_size = align_allocation_size(size, alignment_bits);

		new_pointer = allocate(aligned_size);
		match_assert(THIS_FILE, 443, pointer_is_aligned(new_pointer, alignment_bits));
	}
	else
	{
		long heap_size = c_heap_pointer::calculate_heap_size(size, alignment_bits);
		void *raw_pointer = allocate(heap_size);

		if (raw_pointer)
		{
			c_heap_pointer *heap_pointer = new (raw_pointer) c_heap_pointer(alignment_bits);
			c_user_pointer *user_pointer = heap_pointer->get_user_pointer(alignment_bits);

			match_assert(THIS_FILE, 455, user_pointer->get_heap_pointer()==heap_pointer);
			new_pointer = user_pointer;
		}

		match_assert(THIS_FILE, 460, pointer_is_aligned(new_pointer, alignment_bits));
	}

	if (new_pointer)
	{
		m_extant_allocation_count++;
	}

	return new_pointer;
}

void *c_rockall_heap::reallocate_aligned(void *pointer, long size, long alignment_bits)
{
	void *new_pointer = NULL;

	if (can_use_default_allocation(alignment_bits))
	{
		long aligned_size = align_allocation_size(size, alignment_bits);

		new_pointer = reallocate(pointer, aligned_size);
		match_assert(THIS_FILE, 483, pointer_is_aligned(new_pointer, alignment_bits));
	}
	else
	{
		if (size > 0)
		{
			if (pointer)
			{
				c_user_pointer *old_user_pointer = (c_user_pointer *)pointer;
				c_heap_pointer *old_heap_pointer = old_user_pointer->get_heap_pointer();
				long new_size = c_heap_pointer::calculate_heap_size(size, alignment_bits);
				c_heap_pointer *new_heap_pointer = (c_heap_pointer *)m_rockall_front_end->Resize(old_heap_pointer, new_size, 0);

				if (new_heap_pointer)
				{
					match_assert(THIS_FILE, 499, new_heap_pointer==old_heap_pointer);
					match_assert(THIS_FILE, 500, new_heap_pointer->get_user_pointer(alignment_bits)==pointer);
					new_pointer = pointer;
				}
				else
				{
					new_pointer = allocate_aligned(size, alignment_bits);

					if (new_pointer)
					{
						csmemcpy(new_pointer, old_user_pointer, size);
						deallocate_aligned(pointer, alignment_bits);
					}
				}
			}
			else
			{
				new_pointer = allocate_aligned(size, alignment_bits);
			}
		}
		else
		{
			deallocate_aligned(pointer, alignment_bits);
		}

		match_assert(THIS_FILE, 524, pointer_is_aligned(new_pointer, alignment_bits));
	}

	if (!pointer && new_pointer)
	{
		m_extant_allocation_count++;
	}

	return new_pointer;
}

void c_rockall_heap::deallocate_aligned(void *pointer, long alignment_bits)
{
	if (pointer)
	{
		if (can_use_default_allocation(alignment_bits))
		{
			deallocate(pointer);
		}
		else
		{
			c_user_pointer *user_pointer = (c_user_pointer *)pointer;
			c_heap_pointer *heap_pointer = user_pointer->get_heap_pointer();

			deallocate(heap_pointer);
		}
	}

	if (pointer)
	{
		m_extant_allocation_count--;
	}
}

bool c_rockall_heap::verify_pointer_aligned(void *pointer)
{
	c_user_pointer *user_pointer = (c_user_pointer *)pointer;

	return m_rockall_front_end->Verify(user_pointer->get_heap_pointer());
}

long c_rockall_heap::get_allocation_size(void *pointer)
{
	int size;

	if (!m_rockall_front_end->Details(pointer, &size))
	{
		size = NONE;
	}

	return size;
}

bool c_rockall_heap::can_use_default_allocation(long alignment_bits) const
{
	return !m_is_debug_heap || alignment_bits <= k_rockall_maximum_debug_heap_alignment_bits;
}

long c_rockall_heap::align_allocation_size(long size, long alignment_bits) const
{
	match_assert(THIS_FILE, 580, can_use_default_allocation(alignment_bits));

	return (long)(m_is_debug_heap ?
		align_address(size, MIN(alignment_bits + 1, k_rockall_maximum_debug_heap_alignment_bits)) :
		align_address(size, alignment_bits));
}

/* Owns the back end. This is a base class so that the back end exists before the front end, and outlives it. */
class c_rockall_custom_back_end_front_end_base
{
public:
	c_rockall_custom_back_end_front_end_base(ROCKALL_BACK_END *back_end) :
		m_back_end(back_end)
	{
		match_assert(THIS_FILE, 612, m_back_end);
	}

	~c_rockall_custom_back_end_front_end_base()
	{
		delete m_back_end;
	}

protected:
	ROCKALL_BACK_END *m_back_end;
};

class c_capped_rockall_frontend :
	private c_rockall_custom_back_end_front_end_base,
	public ROCKALL_FRONT_END
{
public:
	c_capped_rockall_frontend(long maximum_allocated_size, long *allocated_size_tracker, bool single_threaded_access) :
		c_rockall_custom_back_end_front_end_base(new c_capped_memory_rockall_backend(maximum_allocated_size, allocated_size_tracker, true)),
		ROCKALL_FRONT_END(
			g_rockall_small_caches,
			g_rockall_large_caches,
			k_rockall_find_cache_size,
			k_rockall_find_cache_threshold,
			k_rockall_find_size,
			k_rockall_maximum_free_space,
			g_rockall_new_page_sizes,
			m_back_end,
			true,
			false,
			k_rockall_stride1,
			k_rockall_stride2,
			!single_threaded_access)
	{
	}
};

c_capped_rockall_heap::c_capped_rockall_heap(long maximum_allocated_size, bool single_threaded_access) :
	c_rockall_heap(new c_capped_rockall_frontend(maximum_allocated_size, &m_allocated_size_tracker, single_threaded_access), false)
{
}

long c_capped_rockall_heap::get_backend_allocation_size() const
{
	return m_allocated_size_tracker;
}

class c_fixed_memory_rockall_frontend :
	public ROCKALL_FRONT_END
{
public:
	c_fixed_memory_rockall_frontend(void *start_address, long size, long *allocated_page_count_tracker, bool initialize_tracker, bool single_threaded_access) :
		ROCKALL_FRONT_END(
			g_rockall_small_caches,
			g_rockall_large_caches,
			k_rockall_find_cache_size,
			k_rockall_find_cache_threshold,
			k_rockall_find_size,
			k_rockall_maximum_free_space,
			g_rockall_new_page_sizes,
			new (start_address) c_fixed_memory_rockall_backend(start_address, size, allocated_page_count_tracker, initialize_tracker),
			true,
			false,
			k_rockall_stride1,
			k_rockall_stride2,
			!single_threaded_access)
	{
	}
};

c_fixed_memory_rockall_heap::c_fixed_memory_rockall_heap(void *start_address, long size, bool single_threaded_access) :
	c_rockall_heap(new c_fixed_memory_rockall_frontend(start_address, size, &m_allocated_page_count_tracker, true, single_threaded_access), false)
{
}

long c_fixed_memory_rockall_heap::get_backend_allocation_size() const
{
	return m_allocated_page_count_tracker * k_rockall_page_size;
}
