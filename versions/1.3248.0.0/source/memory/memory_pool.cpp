#define CSERIES_ASSERT_ACTION_LOOP
#include "memory/memory_pool.h"
#include "cseries/cseries_errors.h"
#include "saved_games/game_state_allocation.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\memory_pool.cpp"

unsigned long system_milliseconds(void);

extern c_normal_allocation *g_normal_allocation;

enum
{
	k_block_header_signature = 'head',
	k_pool_signature = 'pool',

	k_memory_pool_block_alignment = 16,

	k_uninitialized_pool_fill = 0xFE,
	k_allocated_block_fill = 0xCD,
	k_freed_block_fill = 0xDD
};

struct s_memory_pool_block_header
{
	unsigned long header_signature;
	char const *file;
	long line;
	long timestamp;
};

struct s_memory_pool_block
{
	__int64 reference_offset;
	long size;
	long next_block_offset;
	long previous_block_offset;
};

struct s_memory_pool
{
	unsigned long signature;
	char name[32];
	c_allocation_base *allocation;
	long size;
	long free_size;
	long first_block_offset;
	long last_block_offset;
	bool doesnt_track_references;
	bool can_allocate_from_anywhere_in_the_pool;
	bool verification_disabled;
	bool debug;
};

static_assert(sizeof(s_memory_pool_block_header) == 0x18, "s_memory_pool_block_header");
static_assert(sizeof(s_memory_pool_block) == 0x18, "s_memory_pool_block");
static_assert(sizeof(s_memory_pool) == 0x48, "s_memory_pool");

static void memory_pool_verify(s_memory_pool *pool);
static bool memory_pool_block_valid(s_memory_pool *pool, s_memory_pool_block *block);
static s_memory_pool_block *memory_pool_block_get(s_memory_pool *pool, long *reference);

static __forceinline void *offset_pointer(void *pointer, __int64 offset)
{
	return (byte *)pointer + offset;
}

static __forceinline byte *memory_pool_base_address(s_memory_pool *pool)
{
	return (byte *)(((size_t)(pool + 1) + k_memory_pool_block_alignment - 1) & ~(size_t)(k_memory_pool_block_alignment - 1));
}

void *memory_pool_block_address(s_memory_pool *pool, long offset)
{
	return offset == NONE ? NULL : memory_pool_base_address(pool) + offset;
}

#define memory_pool_block_pointer(pool, offset) ((offset) == NONE ? NULL : memory_pool_base_address(pool) + (offset))

static __forceinline s_memory_pool_block *memory_pool_get_first(s_memory_pool *pool)
{
	return (s_memory_pool_block *)memory_pool_block_pointer(pool, pool->first_block_offset);
}

static __forceinline s_memory_pool_block *memory_pool_get_last(s_memory_pool *pool)
{
	return (s_memory_pool_block *)memory_pool_block_pointer(pool, pool->last_block_offset);
}

static __forceinline s_memory_pool_block *memory_pool_block_get_next(s_memory_pool *pool, s_memory_pool_block *block)
{
	return (s_memory_pool_block *)memory_pool_block_pointer(pool, block->next_block_offset);
}

static __forceinline s_memory_pool_block *memory_pool_block_get_prev(s_memory_pool *pool, s_memory_pool_block *block)
{
	return (s_memory_pool_block *)memory_pool_block_pointer(pool, block->previous_block_offset);
}

static __forceinline long *memory_pool_block_get_reference(s_memory_pool *pool, s_memory_pool_block *block)
{
	return block->reference_offset == NONE ? NULL : (long *)(memory_pool_base_address(pool) + block->reference_offset);
}

static s_memory_pool_block_header *memory_pool_block_get_header(s_memory_pool *pool, s_memory_pool_block *block)
{
	s_memory_pool_block_header *result = NULL;

	if (pool->debug)
	{
		long offset = sizeof(s_memory_pool_block_header);

		result = (s_memory_pool_block_header *)offset_pointer(block, -offset);
	}

	return result;
}

static void *memory_pool_block_get_base(s_memory_pool *pool, s_memory_pool_block *block)
{
	void *result = block;

	if (pool->debug)
	{
		long offset = sizeof(s_memory_pool_block_header);

		result = offset_pointer(result, -offset);
	}

	return result;
}

static void *memory_pool_block_get_end_of_block(s_memory_pool *pool, s_memory_pool_block *block)
{
	void *base = memory_pool_block_get_base(pool, block);
	void *end_of_block = offset_pointer(base, block->size);

	return end_of_block;
}

static size_t memory_pool_block_sizeof(s_memory_pool *pool)
{
	size_t result = sizeof(s_memory_pool_block);

	if (pool->debug)
	{
		result += sizeof(s_memory_pool_block_header);
	}

	return result;
}

s_memory_pool *memory_pool_new(char const *name, size_t size, c_allocation_base *allocation)
{
	s_memory_pool *pool;

	if (allocation == NULL)
	{
		allocation = g_normal_allocation;
	}

	pool = (s_memory_pool *)allocation->allocate(memory_pool_allocation_size(size), THIS_FILE, 144, "memory_pool", name, NULL);
	if (pool)
	{
		memory_pool_initialize(pool, name, size, allocation);
	}

	return pool;
}

void memory_pool_dispose(s_memory_pool *pool)
{
	c_allocation_base *allocation;

	memory_pool_verify(pool);

	allocation = pool->allocation;
	csmemset(pool, 0, sizeof(*pool));
	if (allocation)
	{
		allocation->deallocate(pool, THIS_FILE, 170);
	}
}

long memory_pool_allocation_size(size_t size)
{
	return size + sizeof(s_memory_pool) + k_memory_pool_block_alignment;
}

static long memory_pool_compute_fixed_size(long fixed_memory_size)
{
	return fixed_memory_size - memory_pool_allocation_size(0);
}

s_memory_pool *fixed_memory_pool_new(char const *name, void *scratch_buffer, size_t scratch_size)
{
	s_memory_pool *pool = NULL;
	long size = memory_pool_compute_fixed_size(scratch_size);

	match_assert(THIS_FILE, 184, size>=0);

	if (memory_pool_compute_fixed_size(scratch_size) >= 0)
	{
		pool = (s_memory_pool *)scratch_buffer;
		memory_pool_initialize(pool, name, size, NULL);
	}

	return pool;
}

void fixed_memory_pool_free(s_memory_pool *pool)
{
	memory_pool_verify(pool);

	match_assert(THIS_FILE, 199, memory_pool_get_number_of_blocks(pool)==0);
	match_assert(THIS_FILE, 200, pool->free_size==pool->size);
}

void memory_pool_toggle_reference_tracking(s_memory_pool *pool, bool track_references)
{
	match_assert(THIS_FILE, 209, pool!=NULL);
	match_assert(THIS_FILE, 210, memory_pool_get_first(pool)==NULL);

	pool->doesnt_track_references = !track_references;
}

void memory_pool_toggle_allocation_from_anywhere_in_pool(s_memory_pool *pool, bool can_allocate_from_anywhere)
{
	match_assert(THIS_FILE, 221, pool!=NULL);

	pool->can_allocate_from_anywhere_in_the_pool = can_allocate_from_anywhere;
}

void memory_pool_toggle_verification(s_memory_pool *pool, bool use_verification)
{
	match_assert(THIS_FILE, 232, pool!=NULL);

	pool->verification_disabled = !use_verification;
}

void memory_pool_initialize(s_memory_pool *pool, char const *name, size_t size, c_allocation_base *allocation)
{
	csmemset(pool, 0, sizeof(*pool));

	pool->signature = k_pool_signature;
	csstrnzcpy(pool->name, name, sizeof(pool->name));
	if (allocation != g_gamestate_allocation)
	{
		pool->allocation = allocation;
	}
	pool->size = size;
	pool->free_size = size;
	pool->first_block_offset = NONE;
	pool->last_block_offset = NONE;
	pool->doesnt_track_references = false;
	pool->can_allocate_from_anywhere_in_the_pool = false;
	pool->debug = true;

	csmemset(memory_pool_base_address(pool), k_uninitialized_pool_fill, pool->size);
}

void memory_pool_clear(s_memory_pool *pool)
{
	memory_pool_verify(pool);

	pool->first_block_offset = NONE;
	pool->last_block_offset = NONE;
	pool->free_size = pool->size;
}

void memory_pool_check_validity(s_memory_pool *pool)
{
	memory_pool_verify(pool);
}

long memory_pool_get_free_size(s_memory_pool *pool)
{
	return pool->free_size;
}

size_t memory_pool_get_used_size(s_memory_pool *pool)
{
	return memory_pool_get_last(pool) == NULL ? 0 : (byte *)memory_pool_get_last(pool) + memory_pool_get_last(pool)->size - memory_pool_base_address(pool);
}

long memory_pool_get_number_of_blocks(s_memory_pool *pool)
{
	long count = 0;

	for (s_memory_pool_block *block = memory_pool_get_first(pool); block; block = memory_pool_block_get_next(pool, block))
	{
		count++;
	}

	return count;
}

long memory_pool_get_contiguous_free_size(s_memory_pool *pool)
{
	return pool->size - memory_pool_get_used_size(pool);
}

#define memory_pool_offset(pool, address) ((address) == NULL ? NONE : (byte *)(address) - memory_pool_base_address(pool))

static s_memory_pool_block *memory_pool_base_get_block(s_memory_pool *pool, void *base)
{
	s_memory_pool_block *result = (s_memory_pool_block *)base;

	if (pool->debug)
	{
		result = (s_memory_pool_block *)offset_pointer(result, sizeof(s_memory_pool_block_header));
	}

	return result;
}

static long memory_pool_block_compute_actual_size(s_memory_pool *pool, long size)
{
	size += memory_pool_block_sizeof(pool);

	if (size & (k_memory_pool_block_alignment - 1))
	{
		size = (size | (k_memory_pool_block_alignment - 1)) + 1;
	}

	return size;
}

static s_memory_pool_block *memory_pool_block_initialize(s_memory_pool *pool, void *base_address, long size, char const *file, long line, s_memory_pool_block *next_block, s_memory_pool_block *previous_block)
{
	s_memory_pool_block *new_block = memory_pool_base_get_block(pool, base_address);
	s_memory_pool_block_header *header = memory_pool_block_get_header(pool, new_block);

	if (header)
	{
		header->header_signature = k_block_header_signature;
		header->file = file;
		header->line = line;
		header->timestamp = system_milliseconds();
	}

	new_block->size = size;
	new_block->next_block_offset = memory_pool_offset(pool, next_block);
	new_block->previous_block_offset = memory_pool_offset(pool, previous_block);

	if (previous_block == NULL)
	{
		match_assert(THIS_FILE, 784, memory_pool_get_first(pool)==next_block);
		pool->first_block_offset = memory_pool_offset(pool, new_block);
	}
	else
	{
		previous_block->next_block_offset = memory_pool_offset(pool, new_block);
	}

	if (next_block == NULL)
	{
		match_assert(THIS_FILE, 795, memory_pool_get_last(pool)==previous_block);
		pool->last_block_offset = memory_pool_offset(pool, new_block);
	}
	else
	{
		next_block->previous_block_offset = memory_pool_offset(pool, new_block);
	}

	csmemset(&new_block[1], k_allocated_block_fill, new_block->size - memory_pool_block_sizeof(pool));

	match_assert(THIS_FILE, 808, memory_pool_block_valid(pool, new_block));

	return new_block;
}

static s_memory_pool_block *memory_pool_block_new_from_end_of_pool(s_memory_pool *pool, long size, char const *file, long line)
{
	s_memory_pool_block *available_block = NULL;
	void *end_of_last_block;

	if (memory_pool_get_last(pool) == NULL)
	{
		end_of_last_block = memory_pool_base_address(pool);
	}
	else
	{
		end_of_last_block = memory_pool_block_get_end_of_block(pool, memory_pool_get_last(pool));
	}

	if ((byte *)end_of_last_block + size <= (byte *)memory_pool_base_address(pool) + pool->size)
	{
		available_block = memory_pool_block_initialize(pool, end_of_last_block, size, file, line, NULL, memory_pool_get_last(pool));
	}

	return available_block;
}

static s_memory_pool_block *memory_pool_block_new_from_front_of_pool(s_memory_pool *pool, long size, char const *file, long line)
{
	s_memory_pool_block *available_block = NULL;
	void *start_of_first_block;

	if (memory_pool_get_first(pool) == NULL)
	{
		start_of_first_block = (byte *)memory_pool_base_address(pool) + pool->size;
	}
	else
	{
		start_of_first_block = memory_pool_block_get_base(pool, memory_pool_get_first(pool));
	}

	if ((byte *)memory_pool_base_address(pool) + size <= start_of_first_block)
	{
		available_block = memory_pool_block_initialize(pool, memory_pool_base_address(pool), size, file, line, memory_pool_get_first(pool), NULL);
	}

	return available_block;
}

static s_memory_pool_block *memory_pool_block_new_from_in_between_blocks(s_memory_pool *pool, long size, char const *file, long line)
{
	s_memory_pool_block *available_block = NULL;
	s_memory_pool_block *block = memory_pool_get_first(pool);

	while (block)
	{
		s_memory_pool_block *next_block = memory_pool_block_get_next(pool, block);

		if (next_block)
		{
			void *start_of_next_block = memory_pool_block_get_base(pool, next_block);
			void *end_of_this_block = memory_pool_block_get_end_of_block(pool, block);

			if ((byte *)end_of_this_block + size <= start_of_next_block)
			{
				available_block = memory_pool_block_initialize(pool, end_of_this_block, size, file, line, next_block, block);
				break;
			}
		}

		block = next_block;
	}

	return available_block;
}

static s_memory_pool_block *memory_pool_block_new(s_memory_pool *pool, long actual_size, char const *file, long line)
{
	s_memory_pool_block *available_block;

	if (pool->can_allocate_from_anywhere_in_the_pool)
	{
		available_block = memory_pool_block_new_from_in_between_blocks(pool, actual_size, file, line);

		if (available_block == NULL)
		{
			available_block = memory_pool_block_new_from_front_of_pool(pool, actual_size, file, line);

			if (available_block == NULL)
			{
				available_block = memory_pool_block_new_from_end_of_pool(pool, actual_size, file, line);
			}
		}
	}
	else
	{
		available_block = memory_pool_block_new_from_end_of_pool(pool, actual_size, file, line);
	}

	return available_block;
}

bool memory_pool_block_allocate(s_memory_pool *pool, long *reference, size_t size, char const *file, long line)
{
	s_memory_pool_block *new_block;
	long actual_size = memory_pool_block_compute_actual_size(pool, size);
	bool success;

	match_assert(THIS_FILE, 313, reference!=NULL);
	match_assert(THIS_FILE, 314, size>0);

	memory_pool_verify(pool);

	new_block = memory_pool_block_new(pool, actual_size, file, line);
	if (new_block)
	{
		match_assert(THIS_FILE, 325, memory_pool_block_valid(pool, new_block));

		new_block->reference_offset = memory_pool_offset(pool, pool->doesnt_track_references ? NULL : reference);

		pool->free_size -= new_block->size;
		match_assert(THIS_FILE, 332, pool->free_size>=0);

		*reference = memory_pool_offset(pool, &new_block[1]);
		success = true;
	}
	else
	{
		*reference = NONE;
		success = false;
	}

	memory_pool_verify(pool);

	return success;
}

bool memory_pool_block_reallocate(s_memory_pool *pool, long *reference, size_t new_size, char const *file, long line)
{
	s_memory_pool_block *block = memory_pool_block_get(pool, reference);
	long actual_new_size = memory_pool_block_compute_actual_size(pool, new_size);
	bool success = false;

	memory_pool_verify(pool);

	match_assert(THIS_FILE, 363, memory_pool_block_valid(pool, block));

	if (!success)
	{
		byte *maximum_address = memory_pool_block_get_next(pool, block) ? (byte *)memory_pool_block_get_next(pool, block) : (byte *)memory_pool_base_address(pool) + pool->size;

		if ((byte *)block + actual_new_size <= maximum_address)
		{
			s_memory_pool_block_header *header;

			pool->free_size += block->size - actual_new_size;
			match_assert(THIS_FILE, 374, pool->free_size>=0 && pool->free_size<=pool->size);
			block->size = actual_new_size;

			header = memory_pool_block_get_header(pool, block);
			if (header)
			{
				header->file = file;
				header->line = line;
				header->timestamp = system_milliseconds();
			}

			match_assert(THIS_FILE, 388, memory_pool_block_valid(pool, block));

			success = true;
		}
	}

	if (!success)
	{
		long new_buffer;

		if (memory_pool_block_allocate(pool, &new_buffer, new_size, file, line))
		{
			s_memory_pool_block *new_block;

			match_assert(THIS_FILE, 402, actual_new_size>block->size);

			csmemcpy(memory_pool_block_pointer(pool, new_buffer), memory_pool_block_pointer(pool, *reference), block->size - memory_pool_block_sizeof(pool));
			memory_pool_block_free(pool, reference);

			new_block = memory_pool_block_get(pool, &new_buffer);
			new_block->reference_offset = memory_pool_offset(pool, pool->doesnt_track_references ? NULL : reference);
			*reference = new_buffer;

			match_assert(THIS_FILE, 413, memory_pool_block_valid(pool, new_block));

			success = true;
		}
	}

	memory_pool_verify(pool);

	return success;
}

void memory_pool_block_free(s_memory_pool *pool, long *reference)
{
	s_memory_pool_block *block = memory_pool_block_get(pool, reference);

	memory_pool_verify(pool);

	match_assert(THIS_FILE, 430, memory_pool_block_valid(pool, block));

	pool->free_size += block->size;
	match_assert(THIS_FILE, 434, pool->free_size<=pool->size);

	if (memory_pool_block_get_prev(pool, block))
	{
		memory_pool_block_get_prev(pool, block)->next_block_offset = memory_pool_offset(pool, memory_pool_block_get_next(pool, block));
	}
	else
	{
		pool->first_block_offset = memory_pool_offset(pool, memory_pool_block_get_next(pool, block));
	}

	if (memory_pool_block_get_next(pool, block))
	{
		memory_pool_block_get_next(pool, block)->previous_block_offset = memory_pool_offset(pool, memory_pool_block_get_prev(pool, block));
	}
	else
	{
		pool->last_block_offset = memory_pool_offset(pool, memory_pool_block_get_prev(pool, block));
	}

	csmemset(memory_pool_block_get_base(pool, block), k_freed_block_fill, block->size);

	memory_pool_verify(pool);
}

void memory_pool_compact(s_memory_pool *pool)
{
	memory_pool_verify(pool);

	if (!pool->doesnt_track_references && memory_pool_get_first(pool))
	{
		s_memory_pool_block *block = memory_pool_get_first(pool);
		s_memory_pool_block *previous_block = NULL;
		void *end_of_previous_block = memory_pool_base_address(pool);

		while (block)
		{
			void *base = memory_pool_block_get_base(pool, block);

			match_assert(THIS_FILE, 517, memory_pool_block_valid(pool, block));

			if (base > end_of_previous_block)
			{
				memmove(end_of_previous_block, base, block->size);

				base = end_of_previous_block;
				block = memory_pool_base_get_block(pool, base);

				if (pool->doesnt_track_references)
				{
					*memory_pool_block_get_reference(pool, block) = NONE;
				}
				else
				{
					*memory_pool_block_get_reference(pool, block) = memory_pool_offset(pool, &block[1]);
				}
			}

			block->previous_block_offset = memory_pool_offset(pool, previous_block);

			if (previous_block)
			{
				previous_block->next_block_offset = memory_pool_offset(pool, block);
			}
			else
			{
				pool->first_block_offset = memory_pool_offset(pool, block);
			}

			match_assert(THIS_FILE, 553, memory_pool_block_valid(pool, block));

			end_of_previous_block = (byte *)base + block->size;
			previous_block = block;
			block = memory_pool_block_get_next(pool, block);
		}

		previous_block->next_block_offset = NONE;
		pool->last_block_offset = memory_pool_offset(pool, previous_block);
	}

	memory_pool_verify(pool);
}

bool memory_pool_block_verify(s_memory_pool *pool, long const *reference)
{
	s_memory_pool_block *block = memory_pool_block_get(pool, (long *)reference);

	return memory_pool_block_valid(pool, block);
}

long memory_pool_get_block_size(s_memory_pool *pool, long *reference)
{
	s_memory_pool_block *block = memory_pool_block_get(pool, reference);
	long header_size = memory_pool_block_sizeof(pool);
	long usable_size = block->size - header_size;

	match_assert(THIS_FILE, 488, usable_size >= 0);

	memory_pool_verify(pool);

	match_assert(THIS_FILE, 492, memory_pool_block_valid(pool, block));

	return block->size;
}

static void memory_pool_verify(s_memory_pool *pool)
{
	s_memory_pool_block *block;
	s_memory_pool_block *previous_block;

	match_assert(THIS_FILE, 935, pool!=NULL);
	match_assert(THIS_FILE, 936, pool->signature==k_pool_signature);
	match_assert(THIS_FILE, 937, pool->size>0);

	if (pool->verification_disabled)
	{
		return;
	}

	for (block = memory_pool_get_first(pool), previous_block = NULL; block; previous_block = block, block = memory_pool_block_get_next(pool, block))
	{
		match_assert(THIS_FILE, 953, memory_pool_block_valid(pool, block));
		match_vassert(THIS_FILE, 954, memory_pool_block_get_prev(pool, block)==previous_block, "memory_pool_block_get_prev(block)==previous_block");
		match_vassert(THIS_FILE, 955, memory_pool_block_get_next(pool, block) || memory_pool_get_last(pool)==block, "memory_pool_block_get_next(block) || memory_pool_get_last(pool)==block");
	}
}

static bool memory_pool_block_valid(s_memory_pool *pool, s_memory_pool_block *block)
{
	bool valid;
	s_memory_pool_block_header *header = memory_pool_block_get_header(pool, block);

	if (block == NULL)
	{
		valid = false;
	}
	else if (header && header->header_signature != k_block_header_signature)
	{
		valid = false;
	}
	else if (block->size <= 0)
	{
		valid = false;
	}
	else if ((byte *)block < memory_pool_base_address(pool))
	{
		valid = false;
	}
	else if (memory_pool_block_get_end_of_block(pool, block) > (byte *)memory_pool_base_address(pool) + pool->size)
	{
		valid = false;
	}
	else
	{
		valid = true;
	}

	return valid;
}

static s_memory_pool_block *memory_pool_block_get(s_memory_pool *pool, long *reference)
{
	s_memory_pool_block *block;
	long offset;

	match_assert(THIS_FILE, 1008, reference && (*reference));

	memory_pool_verify(pool);

	offset = sizeof(s_memory_pool_block);
	block = (s_memory_pool_block *)((byte *)memory_pool_block_address(pool, *reference) - offset);

	if (!pool->doesnt_track_references)
	{
		match_vassert(THIS_FILE, 1021, memory_pool_block_get_reference(pool, block)==reference, csnzprintf(temporary, sizeof(temporary), "expected reference %p but got %p", memory_pool_block_get_reference(pool, block), reference));
	}

	match_assert(THIS_FILE, 1023, memory_pool_block_valid(pool, block));

	{
		s_memory_pool_block *other_block;

		for (other_block = memory_pool_get_first(pool); other_block && block != other_block; other_block = memory_pool_block_get_next(pool, other_block))
		{
		}

		match_assert(THIS_FILE, 1032, other_block);
	}

	return block;
}

#define LONG_MAX 0x7fffffffL

typedef struct _iobuf FILE;
extern "C" __declspec(dllimport) int fopen_s(FILE **stream, char const *path, char const *mode);
extern "C" __declspec(dllimport) int fclose(FILE *stream);
extern "C" int fprintf(FILE *stream, char const *format, ...);
extern "C" char const *strrchr(char const *string, int character);

class c_report_directory
{
public:
	c_report_directory();
	char const *get_path();
	char const *get_path(char const *name);

private:
	char m_path[260];
	char m_full_path[260];
};

void memory_pool_dump_to_file(s_memory_pool *pool, char const *dump_prefix)
{
	c_report_directory directory;
	char filename[256];
	FILE *dump_file;

	if (!pool->debug)
	{
		error(_error_silent, "memory pool %s was not a debug pool, cannot dump to file", pool->name);
		return;
	}

	match_assert(THIS_FILE, 621, pool);
	match_assert(THIS_FILE, 622, dump_prefix);

	csnzprintf(filename, sizeof(filename), "%s%s_memory_dump.txt", directory.get_path(), dump_prefix);

	if (fopen_s(&dump_file, filename, "w") == 0)
	{
		s_memory_pool_block *last_block = NULL;
		long block_count = 0;
		long total_size = 0;
		long min_size = LONG_MAX;
		long max_size = 0;
		long average;

		fprintf(dump_file, "MEMORY POOL DUMP FOR '%s'\n", dump_prefix);
		fprintf(dump_file, "=========================\n");
		fprintf(dump_file, "\n\n");
		fprintf(dump_file, "pool '%s' size %d free %d\n", pool->name, pool->size, pool->free_size);
		fprintf(dump_file, "\n");

		/* list the blocks from the oldest to the newest */
		while (true)
		{
			s_memory_pool_block *oldest_block = NULL;

			for (s_memory_pool_block *block = memory_pool_get_first(pool); block; block = memory_pool_block_get_next(pool, block))
			{
				s_memory_pool_block_header *header = memory_pool_block_get_header(pool, block);
				s_memory_pool_block_header *last_header = memory_pool_block_get_header(pool, last_block);

				match_assert(THIS_FILE, 652, last_block==NULL || header);

				if (!last_block || header->timestamp > last_header->timestamp || (header->timestamp == last_header->timestamp && block > last_block))
				{
					match_assert(THIS_FILE, 659, oldest_block==NULL || header);

					if (!oldest_block || header->timestamp < memory_pool_block_get_header(pool, oldest_block)->timestamp)
					{
						oldest_block = block;
					}
				}
			}

			if (oldest_block)
			{
				long size = oldest_block->size - memory_pool_block_sizeof(pool);
				char const *file_name = "NULL";
				s_memory_pool_block_header *oldest_header = memory_pool_block_get_header(pool, oldest_block);

				match_assert(THIS_FILE, 677, oldest_header);

				if (oldest_header->file)
				{
					char const *separator = strrchr(oldest_header->file, '\\');

					file_name = separator ? separator + 1 : oldest_header->file;
				}

				fprintf(dump_file, "block@0x%p size: %7d time: %10d from: %s(%d)\n", &oldest_block[1], size, oldest_header->timestamp, file_name, oldest_header->line);

				block_count++;
				total_size += size;
				min_size = MIN(min_size, size);
				max_size = MAX(max_size, size);

				last_block = oldest_block;
			}
			else
			{
				break;
			}
		}

		{
			long test_block_count = 0;
			s_memory_pool_block *block;

			for (block = memory_pool_get_first(pool); block; block = memory_pool_block_get_next(pool, block))
			{
				test_block_count++;
			}

			match_assert(THIS_FILE, 714, block_count==test_block_count);
		}

		average = block_count == 0 ? 0 : total_size / block_count;

		fprintf(dump_file, "\n");
		fprintf(dump_file, "%d blocks %d bytes (min/avg/max %d/%d/%d)\n", block_count, total_size, min_size, average, max_size);
		fclose(dump_file);
	}
	else
	{
		error(_error_silent, "memory_pool_dump_to_file: couldn't open %s", filename);
	}
}
