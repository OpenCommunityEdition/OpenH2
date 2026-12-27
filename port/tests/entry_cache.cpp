/* ---------- headers */

#include "entry_cache.inc"

#include <SDL3/SDL_stdinc.h>

/* ---------- constants */

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "entry cache line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

/* Shipping requests in order, before rounding to pages. */
static unsigned int const sizes[] = { 0x708C, 0xC6C, 0x303C, 0x7800, 0x188C, 0x30FC, 0x208C, 0x65C, 0x30FC, 0x208C, 0x30FC };
static unsigned int const release_order[] = { 9, 10, 6, 7, 8, 5, 4, 3, 2, 1, 0 };
static_assert(sizeof(s_animation_block_datum) == 16 && sizeof(s_animation_predict_datum) == 12);

/* ---------- globals */

static void *allocations[NUMBEROF(sizes)];
static unsigned int count;
static bool failed;
static bool volatile *completion;
static e_async_category category;
static long volatile bytes_read;
static long promoted_task_id;

/* ---------- prototypes */

decltype(system_malloc) cache_system_malloc;
decltype(async_task_change_priority) host_async_task_change_priority;

/* ---------- code */

/* Dirty the pages and inject failures below the real system allocator. */
extern "C" void *SDLCALL cache_SDL_aligned_alloc(size_t alignment, size_t size)
{
	CHECK(count && alignment == k_physical_memory_page_size);
	CHECK(size == ((sizes[count - 1] + k_physical_memory_page_mask) & ~k_physical_memory_page_mask));
	char const *failure = SDL_getenv("OPENH2_TEST_CACHE_FAILURE");
	if (!failed && failure && (unsigned int)SDL_atoi(failure) == count)
	{
		failed = true;
		return NULL;
	}
	void *base = SDL_aligned_alloc(alignment, size);
	CHECK(base);
	allocations[count - 1] = base;
	return SDL_memset(base, 0xA5, size);
}

void *system_malloc(unsigned int size)
{
	CHECK(count < NUMBEROF(sizes) && size == sizes[count]);
	count++;
	byte *base = (byte *)cache_system_malloc(size);
	CHECK(base == allocations[count - 1]);
	if (!base)
	{
		CHECK(failed);
		return NULL;
	}
	CHECK(!((uintptr_t)base & k_physical_memory_page_mask));
	for (unsigned int i = 0; i < ((size + k_physical_memory_page_mask) & ~k_physical_memory_page_mask); i++)
		CHECK(!base[i]);
	return base;
}

extern "C" void SDLCALL cache_SDL_aligned_free(void *pointer)
{
	if (completion)
	{
		CHECK(!async_category_in_queue(category) && *completion && bytes_read == 4);
		completion = NULL;
	}
	for (unsigned int i : release_order)
	{
		if (allocations[i])
		{
			CHECK(pointer == allocations[i]);
			allocations[i] = NULL;
			SDL_aligned_free(pointer);
			return;
		}
	}
	CHECK(false);
}

bool async_task_change_priority(long id, e_async_priority new_priority)
{
	bool changed = host_async_task_change_priority(id, new_priority);
	if (completion && category == _async_category_cache_file_animation)
	{
		CHECK(changed && promoted_task_id == INVALID_ASYNC_TASK_ID && new_priority == _async_priority_blocking_animation);
		promoted_task_id = id;
	}
	return changed;
}

void queue_cache_read(e_async_category read_category)
{
	static bool volatile done;
	static byte buffer[4];
	s_file_handle file = font_index_get_file(font_get_font_index(_terminal_font));
	category = read_category;
	bytes_read = 0;
	promoted_task_id = INVALID_ASYNC_TASK_ID;
	if (category == _async_category_text)
	{
		font_cache_globals.time = 1;
		completion = &done;
		CHECK(async_read_position(file, font_cache_globals.pixel_base_address, 4, 0, category,
			_async_priority_important_non_blocking, &bytes_read, completion) != INVALID_ASYNC_TASK_ID);
		return;
	}

	/* The map owns the eventual destination. The animation cache owns the flag. */
	animation_cache_open();
	long index = datum_new(xbox_animation_cache_globals.animation_blocks);
	CHECK(index != NONE);
	s_animation_block_datum *block = animation_block_datum_get(index);
	CHECK((byte *)&block->animation_available - (byte *)block == 4);
	CHECK((byte *)&block->task_id - (byte *)block == 8 && (byte *)&block->block_info - (byte *)block == 12);
	completion = &block->animation_available;
	block->task_id = async_read_position(file, buffer, sizeof(buffer), 0, category,
		_async_priority_important_non_blocking, &bytes_read, completion);
	CHECK(block->task_id != INVALID_ASYNC_TASK_ID && xbox_animation_cache_globals.cache->locked_block_proc(index));
	CHECK(animation_cache_count_incoming() == 1);

	char const *eviction = SDL_getenv("OPENH2_TEST_ANIMATION_EVICTION");
	if (!eviction)
		return;

	bool pending = !strcmp(eviction, "pending");
	long task_id = block->task_id;
	if (!pending)
	{
		CHECK(!strcmp(eviction, "complete"));
		async_yield_until_done(completion, false);
		CHECK(!animation_cache_count_incoming() && !xbox_animation_cache_globals.cache->locked_block_proc(index));
	}
	s_animation_block_info info = {};
	info.runtime_cache_block_index = index;
	block->block_info = &info;
	xbox_animation_cache_globals.cache->delete_block_proc(index);
	CHECK(promoted_task_id == (pending ? task_id : INVALID_ASYNC_TASK_ID));
	CHECK(info.runtime_cache_block_index == NONE && !xbox_animation_cache_globals.animation_blocks->actual_count);
	CHECK(!animation_cache_count_incoming());
	CHECK(!async_category_in_queue(category) && bytes_read == sizeof(buffer));
	completion = NULL;
}

static void check_data(s_data_array *data, long maximum_count, long size, c_allocation_base *allocation, bool valid = true)
{
	CHECK(data && data->valid == valid && data->maximum_count == maximum_count && data->size == size);
	CHECK(!data->actual_count && data->allocation == allocation);
}

void check_font_cache(bool live)
{
	s_font_cache_globals &cache = font_cache_globals;
	CHECK(cache.character_hash_table.created() == live);
	if (!live)
	{
		CHECK(!SDL_getenv("OPENH2_TEST_CACHE_FAILURE") || failed);
		CHECK(!cache_system_malloc(0) && !cache_system_malloc(UINT_MAX));
		CHECK(!cache.character_data && !cache.predicted_data && !cache.pixel_data);
		CHECK(!cache.pixel_cache && !cache.pixel_base_address && !cache.time);
		for (void *pointer : allocations)
			CHECK(!pointer);
		count = 0;
		CHECK(!completion);
		return;
	}
	CHECK(count == 6);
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
	CHECK(font_character_hash_function(&key) == font_character_hash_function(&other));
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

void check_animation_cache(bool live)
{
	s_xbox_animation_cache_globals &cache = xbox_animation_cache_globals;
	CHECK(g_animation_cache_initialized == live && !g_animation_cache_opened);
	CHECK(!cache.cache_base_address && !cache.animation_cache_size_bytes && !cache.animation_cache_page_count);
	if (!live)
	{
		CHECK(!cache.animation_blocks && !cache.predicted_animation && !cache.cache);
		CHECK(!allocations[6] && !allocations[7] && !allocations[8] && !completion);
		if (count > 6)
			count = 6;
		return;
	}
	CHECK((count == 9 || count == NUMBEROF(sizes)) && !allocations[9] && !allocations[10]);
	CHECK(cache.animation_blocks == allocations[6] && cache.predicted_animation == allocations[7]);
	check_data(cache.animation_blocks, 512, 16, g_normal_allocation, false);
	check_data(cache.predicted_animation, 128, 12, g_normal_allocation, false);
	s_lruv_cache *lruv = cache.cache;
	CHECK(lruv && lruv == allocations[8] && lruv->allocation == g_normal_allocation);
	CHECK(!lruv->page_count && lruv->page_size_bits == 11 && lruv->hole_algorithm == _lruv_hole_algorithm_age);
	CHECK(lruv->frame_index == 1 && lruv->first_block_index == NONE && lruv->last_block_index == NONE);
	CHECK(lruv->delete_block_proc == animation_cache_delete_block_proc);
	CHECK(lruv->locked_block_proc == animation_cache_locked_block_proc && !lruv->usage_block_proc);
	CHECK(lruv->blocks == (s_data_array *)(lruv + 1));
	check_data(lruv->blocks, 512, 24, g_no_allocation);
}

void check_sound_cache(s_data_array *sounds, s_lruv_cache *cache)
{
	CHECK(count == NUMBEROF(sizes) && sounds == allocations[9] && cache == allocations[10]);
	check_data(sounds, 512, 16, g_normal_allocation, false);
	CHECK(cache && cache->allocation == g_normal_allocation && cache->page_count == 192);
	CHECK(cache->page_size_bits == 14 && cache->hole_algorithm == _lruv_hole_algorithm_blend);
	check_data(cache->blocks, 512, 24, g_no_allocation);
}
