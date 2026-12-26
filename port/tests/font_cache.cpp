/* ---------- headers */

#include "entry_cache.inc"

#include <SDL3/SDL_stdinc.h>

/* ---------- constants */

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "font cache line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

/* Shipping requests in order, before rounding to pages. */
static unsigned int const sizes[] = { 0x708C, 0xC6C, 0x303C, 0x7800, 0x188C, 0x30FC };

/* ---------- globals */

static void *allocations[NUMBEROF(sizes)];
static unsigned int count;
static bool failed;

/* ---------- prototypes */

decltype(system_malloc) host_system_malloc;
decltype(system_free) host_system_free;

/* ---------- code */

void *system_malloc(unsigned int size)
{
	CHECK(count < NUMBEROF(sizes) && size == sizes[count]);
	char const *failure = SDL_getenv("OPENH2_TEST_CACHE_FAILURE");
	unsigned int index = count++;
	if (!failed && failure && (unsigned int)SDL_atoi(failure) == count)
	{
		failed = true;
		return NULL;
	}
	byte *base = (byte *)host_system_malloc(size);
	CHECK(base && !((uintptr_t)base & k_physical_memory_page_mask));
	for (unsigned int i = 0; i < ((size + k_physical_memory_page_mask) & ~k_physical_memory_page_mask); i++)
		CHECK(!base[i]);
	allocations[index] = base;
	return base;
}

void system_free(void *pointer)
{
	while (count && !allocations[count - 1])
		count--;
	CHECK(pointer && count && allocations[count - 1] == pointer);
	allocations[--count] = NULL;
	host_system_free(pointer);
}

static void check_data(s_data_array *data, long maximum_count, long size, c_allocation_base *allocation)
{
	CHECK(data && data->valid && data->maximum_count == maximum_count && data->size == size);
	CHECK(!data->actual_count && data->allocation == allocation);
}

void check_font_cache(bool live)
{
	s_font_cache_globals &cache = font_cache_globals;
	CHECK(cache.character_hash_table.created() == live);
	if (!live)
	{
		CHECK(!SDL_getenv("OPENH2_TEST_CACHE_FAILURE") || failed);
		CHECK(!host_system_malloc(0) && !host_system_malloc(UINT_MAX));
		CHECK(!cache.character_data && !cache.predicted_data && !cache.pixel_data);
		CHECK(!cache.pixel_cache && !cache.pixel_base_address);
		for (void *pointer : allocations)
			CHECK(!pointer);
		count = 0;
		return;
	}
	CHECK(count == NUMBEROF(sizes));
	CHECK(cache.character_data == allocations[0] && cache.predicted_data == allocations[1]);
	CHECK(cache.pixel_base_address == allocations[3] && cache.pixel_data == allocations[4]);
	check_data(cache.character_data, 512, 56, g_normal_allocation);
	check_data(cache.predicted_data, 256, 12, g_normal_allocation);
	check_data(cache.pixel_data, 512, 12, g_normal_allocation);

	/* Equal hashes for different (font, character) pairs must stay distinct. */
	s_character_key key = { (e_font_index)0, (e_utf32)'D' };
	s_character_key other = { (e_font_index)1, (e_utf32)'A' };
	e_character_data_index index = (e_character_data_index)0;
	e_character_data_index found = _character_data_index_none;
	CHECK(cache.character_hash_table.add(&key, &index));
	CHECK(!cache.character_hash_table.find(&other, &found));
	CHECK(cache.character_hash_table.find(&key, &found) == &key && found == index);
	CHECK(cache.character_hash_table.remove(&key));

	s_lruv_cache *pixels = cache.pixel_cache;
	CHECK(pixels == allocations[5] && pixels->allocation == g_normal_allocation);
	CHECK(pixels->page_count == 1920 && pixels->page_size_bits == 4);
	CHECK(pixels->hole_algorithm == _lruv_hole_algorithm_blend && pixels->frame_index == 1);
	CHECK(pixels->first_block_index == NONE && pixels->last_block_index == NONE);
	CHECK(pixels->delete_block_proc == font_pixel_cache_delete_block_proc);
	CHECK(pixels->locked_block_proc == font_pixel_cache_locked_block_proc);
	CHECK(pixels->blocks == (s_data_array *)(pixels + 1));
	check_data(pixels->blocks, 512, 24, g_no_allocation);
}
