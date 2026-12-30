/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cseries/allocation.h"
#include "cseries/async.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_system_memory.h"
#include "interface/user_interface_utilities.h"
#include "main/console.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/hashtable.h"
#include "memory/lruv_cache.h"
#include "rasterizer/rasterizer_text.h"
#include "text/font_cache.h"
#include "text/font_fallback.h"
#include "text/font_group.h"

#ifdef OPENH2_NATIVE
/* port: report allocation failure to the shell in both desktop builds. */
#include <new>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\text\\font_cache.cpp"

enum
{
	_font_cache_status_line_characters = 0,
	_font_cache_status_line_pixels,
	_font_cache_status_line_predicted,
	k_font_cache_status_line_count
};

enum e_character_lifecycle
{
	_character_lifecycle_initialized = 0,
	_character_lifecycle_index_being_read,
	_character_lifecycle_index_read,
	_character_lifecycle_character_data_being_read,
	_character_lifecycle_done
};

enum
{
	k_font_cache_maximum_character_count = 512,
	k_font_cache_maximum_predicted_count = 256,
	k_font_cache_hash_table_number_of_buckets = 2 * k_font_cache_maximum_character_count,

	k_font_pixel_cache_page_size_bits = 4,
	k_font_pixel_cache_page_size = 1 << k_font_pixel_cache_page_size_bits,
	k_font_pixel_cache_page_count = 1920,
	k_font_pixel_cache_size = k_font_pixel_cache_page_count * k_font_pixel_cache_page_size
};

/* A font file has a header, the index of every possible character, and then the characters. */
enum
{
	k_font_file_header_size = 1024,
	k_font_file_character_index_count = 65536,
	k_font_file_characters_offset = k_font_file_header_size + k_font_file_character_index_count * sizeof(long)
};

/* ---------- types */

typedef c_flags<e_font_cache_flags, unsigned long, k_font_cache_flag_count> c_font_cache_flags;

struct s_character_key
{
	e_font_index font_index;
	e_utf32 character;
};

struct s_character_datum : s_datum_header
{
	s_character_key key;
	bool volatile character_index_ready;
	bool volatile character_data_ready;
	e_character_lifecycle lifecycle;
	long async_task_id;
	long character_index;
	s_font_character character;
	long pixels_index;
	long last_used_time;
	long hardware_block_index;
};

struct s_font_cache_predicted_datum : s_datum_header
{
	e_font_id font;
	utf32 character;
};

struct s_font_pixel_datum : s_datum_header
{
	bool volatile ready;
#ifdef OPENH2_NATIVE
	/* port: completion alone does not establish a complete pixel read. */
	long volatile bytes_read;
#endif
	e_character_data_index character_data_index;
	long async_task_id;
};

struct s_font_cache_globals
{
	s_status_line status_lines[k_font_cache_status_line_count];
	c_hash_table<e_character_data_index, s_character_key> character_hash_table;
	s_data_array *character_data;
	s_data_array *predicted_data;
	s_data_array *pixel_data;
	s_lruv_cache *pixel_cache;
	void *pixel_base_address;
	long time;
};

/* ---------- prototypes */

static bool font_cache_load_internal_pixels(e_character_data_index character_data_index, c_font_cache_flags flags);
static s_font_character const *font_cache_load_internal(e_font_id font, e_utf32 character, c_font_cache_flags flags);
static e_character_data_index font_cache_load_internal_character(e_font_id font, e_utf32 character, c_font_cache_flags flags);
static void character_data_initialize(void);
static void character_data_terminate(void);
static e_character_data_index character_data_find(e_font_index font_index, e_utf32 character);
static e_character_data_index character_data_allocate(e_font_index font_index, e_utf32 character);
static void character_data_free(e_character_data_index character_data_index);
static void character_data_touch(e_character_data_index character_data_index);
static bool character_data_locked(e_character_data_index character_data_index);
static bool character_data_do_work(e_character_data_index character_data_index, bool block);
static void character_data_do_work_lifecycle_initialized(s_character_datum *character_datum, bool block);
static void character_data_do_work_lifecycle_index_being_read(s_character_datum *character_datum, bool block);
static void character_data_do_work_lifecycle_index_read(s_character_datum *character_datum, bool block);
static void character_data_do_work_lifecycle_character_data_being_read(s_character_datum *character_datum, bool block);
static void font_character_make_valid(s_font_character *font_character);
static void character_data_idle(void);
static unsigned long font_character_hash_function(void const *in_key);
static bool font_character_compare_function(void const *in_key1, void const *in_key2);
static void pixel_data_initialize(void);
static void pixel_data_terminate(void);
static void font_pixel_cache_delete_block_proc(long block_index);
static bool font_pixel_cache_locked_block_proc(long block_index);
static void pixel_data_touch(long pixels_index);
static void *pixel_data_get(long pixels_index, bool block);
static bool pixel_data_create(e_character_data_index character_data_index, bool block);
static void *font_pixel_get_address(long pixels_index);
static void pixel_data_idle(void);
static long font_read_position(e_font_index font_index, void *buffer, long size, unsigned long offset, e_async_priority priority, long volatile *bytes_read, bool volatile *done);

/* ---------- globals */

bool g_font_cache_status = false;
s_font_cache_globals font_cache_globals;

/* ---------- code */

inline s_character_datum *character_get(e_character_data_index character_index)
{
	return DATUM_GET(font_cache_globals.character_data, character_index, s_character_datum);
}

void font_cache_new(void)
{
#ifdef OPENH2_NATIVE
	/* port: the console keeps registered lines across desktop launches. */
	if (!font_cache_globals.status_lines[0].in_use)
#endif
		status_lines_initialize(font_cache_globals.status_lines, &g_font_cache_status, k_font_cache_status_line_count);
	character_data_initialize();
	pixel_data_initialize();
}

void font_cache_delete(void)
{
	pixel_data_terminate();
	character_data_terminate();
#ifdef OPENH2_NATIVE
	/* port: the next launch starts at the original frame. */
	font_cache_globals.time = 0;
#endif
}

void font_cache_debug_render(void)
{
	if (g_font_cache_status)
	{
		unsigned long white = 0xFFFFFFFF;
		bitmap_data *bitmap = rasterizer_text_cache_get_bitmap();
		long blend_function = 0;
		real_rectangle2d bounds;

		bounds.x0 = bounds.y0 = 0.0f;
		bounds.x1 = bitmap->width;
		bounds.y1 = bitmap->height;
		draw_bitmap(bitmap, &bounds, &bounds, white, false, blend_function);
	}
}

void font_cache_idle_status_lines(void)
{
	long total_character_count = 0;
	long locked_character_count = 0;
	long locked_pixel_data = 0;
	long pixel_data_size = 0;
	c_data_iterator<s_character_datum> character_iterator;

	character_iterator.begin(font_cache_globals.character_data);
	while (character_iterator.next())
	{
		total_character_count++;
		if (character_data_locked((e_character_data_index)character_iterator.get_index()))
		{
			locked_character_count++;
		}

		if (character_iterator.get_datum()->pixels_index != NONE)
		{
			long pixels_index = character_iterator.get_datum()->pixels_index;

			match_assert(THIS_FILE, 235, character_iterator.get_datum()->character_data_ready);

			long character_data_align_up_size = character_iterator.get_datum()->character.packed_size;
			long packed_size = align_up(character_data_align_up_size, k_font_pixel_cache_page_size_bits);

			pixel_data_size += packed_size;
			if (font_pixel_cache_locked_block_proc(pixels_index) || lruv_block_get_age(font_cache_globals.pixel_cache, pixels_index) <= 1)
			{
				locked_pixel_data += packed_size;
			}
		}
	}

	font_cache_globals.status_lines[_font_cache_status_line_characters].text.print("locked %d/%d {%d}", locked_character_count, k_font_cache_maximum_character_count, total_character_count);
	font_cache_globals.status_lines[_font_cache_status_line_pixels].text.print("pixel data %d (lock %d)/%d", pixel_data_size, locked_pixel_data, k_font_pixel_cache_size);
	font_cache_globals.status_lines[_font_cache_status_line_predicted].text.print("predicted characters %d", font_cache_globals.predicted_data->actual_count);
}

void font_cache_idle(void)
{
	c_data_iterator<s_font_cache_predicted_datum> iterator;

	if (g_font_cache_status)
	{
		font_cache_idle_status_lines();
	}

	character_data_idle();
	pixel_data_idle();
	font_cache_globals.time++;

	iterator.begin(font_cache_globals.predicted_data);
	while (iterator.next())
	{
		s_font_character const *character = font_cache_character_precache(iterator.get_datum()->font, iterator.get_datum()->character);

		if (character != NULL)
		{
			datum_delete(font_cache_globals.predicted_data, iterator.get_index());
		}
	}
}

bool font_cache_get_pixels(e_character_data_index character_data_index, c_static_array<unsigned short, 4096> *pixel_buffer)
{
	bool success = false;
	c_font_cache_flags flags;

	flags.clear();
	flags.set(_font_cache_block_bit, true);
	flags.set(_font_cache_load_bit, true);
	success = font_cache_load_internal_pixels(character_data_index, flags);
	if (success)
	{
		s_character_datum const *character = character_get(character_data_index);
#ifdef OPENH2_NATIVE
		/* port: count the decoded pixels before writing the hardware cache buffer. */
		s_font_character const &glyph = character->character;
		if (glyph.bitmap_width <= 0 || glyph.bitmap_width > k_font_character_maximum_bitmap_width ||
			glyph.bitmap_height <= 0 || glyph.bitmap_height > k_font_character_maximum_bitmap_height ||
			!glyph.packed_size || glyph.packed_size > k_font_maximum_packed_byte_count)
			return false;
		long count = glyph.bitmap_width * glyph.bitmap_height;
		if (count > pixel_buffer->get_count() ||
			font_unpack_character_pixels(glyph.packed_size, font_pixel_get_address(character->pixels_index), NULL) != count)
			return false;
#endif
		void *pixels = font_pixel_get_address(character->pixels_index);

		font_unpack_character_pixels(character->character.packed_size, pixels, pixel_buffer->get_elements());
	}

	return success;
}

static bool font_cache_load_internal_pixels(e_character_data_index character_data_index, c_font_cache_flags flags)
{
	bool success = false;
	bool block = flags.test(_font_cache_block_bit);

	if (character_data_index != _character_data_index_none)
	{
		s_character_datum const *character = character_get(character_data_index);

#ifdef OPENH2_NATIVE
		/* port: spacing characters have metrics but no pixel allocation. */
		if (!character->character.packed_size)
			return !character->character.bitmap_width || !character->character.bitmap_height;
#endif
		if (character->pixels_index == NONE)
		{
			pixel_data_create(character_data_index, block);
		}

		if (character->pixels_index != NONE)
		{
			void *pixels = pixel_data_get(character->pixels_index, block);

#ifdef OPENH2_NATIVE
			/* port: an incomplete read may have released this block. */
			if (character->pixels_index == NONE)
				return false;
#endif
			pixel_data_touch(character->pixels_index);
			success = pixels != NULL;
		}
	}

	return success;
}

s_font_character const *font_cache_character_load(e_font_id font, utf32 character)
{
	c_font_cache_flags flags;
	s_font_character const *result = NULL;

	flags.clear();
	flags.set(_font_cache_block_bit, true);
	flags.set(_font_cache_load_bit, true);
	result = font_cache_load_internal(font, character.character, flags);

	return result;
}

static s_font_character const *font_cache_load_internal(e_font_id font, e_utf32 character, c_font_cache_flags flags)
{
	s_font_character const *result = NULL;
	e_character_data_index character_data_index = font_cache_load_internal_character(font, character, flags);

	if (character_data_index != _character_data_index_none)
	{
		bool pixels_loaded = font_cache_load_internal_pixels(character_data_index, flags);

		if (pixels_loaded)
		{
			result = character_data_get_character(character_data_index);
		}
	}

	return result;
}

static e_character_data_index font_cache_load_internal_character(e_font_id font, e_utf32 character, c_font_cache_flags flags)
{
	e_font_index font_index = font_get_font_index(font);
	e_character_data_index character_data_index = character_data_find(font_index, character);
	bool load = flags.test(_font_cache_load_bit);
	bool block = flags.test(_font_cache_block_bit);
	bool loaded = false;

	if (character_data_index == _character_data_index_none && load)
	{
		character_data_index = character_data_allocate(font_index, character);
	}

	if (character_data_index != _character_data_index_none)
	{
		s_character_datum const *character_datum = character_get(character_data_index);

		loaded = character_datum->lifecycle == _character_lifecycle_done;
		if (!loaded)
		{
			do
			{
				loaded = character_data_do_work(character_data_index, block);
			} while (block && !loaded);
		}

		character_data_touch(character_data_index);
	}

	if (!loaded)
	{
		character_data_index = _character_data_index_none;
	}

	return character_data_index;
}

s_font_character const *font_cache_character_precache(e_font_id font, utf32 character)
{
	c_font_cache_flags flags;
	s_font_character const *result = NULL;

	flags.clear();
	flags.set(_font_cache_load_bit, true);
	result = font_cache_load_internal(font, character.character, flags);

	return result;
}

s_font_character const *font_cache_cahracter_loaded(e_font_id font, utf32 character)
{
	c_font_cache_flags flags;
	s_font_character const *result = NULL;

	flags.clear();
	result = font_cache_load_internal(font, character.character, flags);

	return result;
}

static void character_data_initialize(void)
{
	font_cache_globals.character_data = data_new("character data", k_font_cache_maximum_character_count, sizeof(s_character_datum), 0, THIS_FILE, 461, g_normal_allocation);
#ifdef OPENH2_NATIVE
	/* port: stop before making a missing array valid. */
	if (!font_cache_globals.character_data)
		throw std::bad_alloc();
#else
	match_assert(THIS_FILE, 462, font_cache_globals.character_data);
#endif

	font_cache_globals.predicted_data = data_new("predicted data", k_font_cache_maximum_predicted_count, sizeof(s_font_cache_predicted_datum), 0, THIS_FILE, 465, g_normal_allocation);
#ifdef OPENH2_NATIVE
	/* port: stop before making a missing array valid. */
	if (!font_cache_globals.predicted_data)
		throw std::bad_alloc();
#else
	match_assert(THIS_FILE, 466, font_cache_globals.predicted_data);
#endif

	font_cache_globals.character_hash_table.create("font character hash table", k_font_cache_hash_table_number_of_buckets, k_font_cache_maximum_character_count, font_character_hash_function, font_character_compare_function, THIS_FILE, 469, g_normal_allocation);
#ifdef OPENH2_NATIVE
	/* port: the character lookup requires a complete hash table. */
	if (!font_cache_globals.character_hash_table.created())
		throw std::bad_alloc();
#endif
	data_make_valid(font_cache_globals.character_data);
	data_make_valid(font_cache_globals.predicted_data);
}

static void character_data_terminate(void)
{
	if (font_cache_globals.character_hash_table.created())
	{
		font_cache_globals.character_hash_table.dispose(THIS_FILE, 482);
	}

	if (font_cache_globals.predicted_data)
	{
		data_dispose(font_cache_globals.predicted_data, THIS_FILE, 487);
		font_cache_globals.predicted_data = NULL;
	}

	if (font_cache_globals.character_data)
	{
		data_dispose(font_cache_globals.character_data, THIS_FILE, 493);
		font_cache_globals.character_data = NULL;
	}
}

static e_character_data_index character_data_find(e_font_index font_index, e_utf32 character)
{
	e_character_data_index index = _character_data_index_none;
	s_character_key key;

	key.font_index = font_index;
	key.character = character;
	font_cache_globals.character_hash_table.find(&key, &index);

	return index;
}

static e_character_data_index character_data_allocate(e_font_index font_index, e_utf32 character)
{
	e_character_data_index datum_index = character_data_find(font_index, character);

	if (datum_index == _character_data_index_none)
	{
		datum_index = (e_character_data_index)datum_new(font_cache_globals.character_data);
		if (datum_index == _character_data_index_none)
		{
			long time = font_cache_globals.time;
			long oldest_age = 0;
			c_data_iterator<s_character_datum> iterator;

			iterator.begin(font_cache_globals.character_data);
			while (iterator.next())
			{
				if (!character_data_locked((e_character_data_index)iterator.get_index()))
				{
					long age = time - iterator.get_datum()->last_used_time;

					if (age > oldest_age)
					{
						oldest_age = age;
						datum_index = (e_character_data_index)iterator.get_index();
					}
				}
			}

			if (datum_index != _character_data_index_none)
			{
				character_data_free(datum_index);
				datum_index = (e_character_data_index)datum_new_at_index(font_cache_globals.character_data, datum_index);
			}
		}

		if (datum_index != _character_data_index_none)
		{
			s_character_datum *character_datum = character_get(datum_index);

			datum_clear(character_datum, sizeof(s_character_datum));
			character_datum->key.character = character;
			character_datum->key.font_index = font_index;
			character_datum->character_index_ready = false;
			character_datum->character_data_ready = false;
			character_datum->lifecycle = _character_lifecycle_initialized;
			character_datum->async_task_id = NONE;
			character_datum->character_index = NONE;
			character_datum->pixels_index = NONE;
			character_datum->last_used_time = font_cache_globals.time;
			character_datum->hardware_block_index = NONE;

			{
				bool added = font_cache_globals.character_hash_table.add(&character_datum->key, &datum_index);

				match_assert(THIS_FILE, 575, added);
			}
		}
	}

	return datum_index;
}

static void character_data_free(e_character_data_index character_data_index)
{
	s_character_datum *character_datum = character_get(character_data_index);

	match_assert(THIS_FILE, 588, !character_data_locked(character_data_index));

	if (character_datum->hardware_block_index != NONE)
	{
		rasterizer_text_flush_hardware_character(character_datum->hardware_block_index);
		match_assert(THIS_FILE, 593, character_datum->hardware_block_index == NONE);
	}

	if (character_datum->pixels_index != NONE)
	{
		lruv_block_delete(font_cache_globals.pixel_cache, character_datum->pixels_index);
	}

	{
		bool removed = font_cache_globals.character_hash_table.remove(&character_datum->key);

		match_assert(THIS_FILE, 605, removed);
	}

	datum_delete(font_cache_globals.character_data, character_data_index);
}

static void character_data_touch(e_character_data_index character_data_index)
{
	s_character_datum *character_datum = character_get(character_data_index);

	character_datum->last_used_time = font_cache_globals.time;
}

static bool character_data_locked(e_character_data_index character_data_index)
{
	s_character_datum const *character = character_get(character_data_index);
	bool locked = false;
	long time_since_used = font_cache_globals.time - character->last_used_time;

	locked = locked || time_since_used <= 1;
	locked = locked || character->lifecycle == _character_lifecycle_index_being_read;
	locked = locked || character->lifecycle == _character_lifecycle_character_data_being_read;
	if (character->pixels_index != NONE)
	{
		s_font_pixel_datum const *font_pixel_datum = DATUM_GET(font_cache_globals.pixel_data, character->pixels_index, s_font_pixel_datum const);

		locked = locked || !font_pixel_datum->ready;
	}

	return locked;
}

static bool character_data_do_work(e_character_data_index character_data_index, bool block)
{
	bool done = false;
	s_character_datum *character_datum = character_get(character_data_index);

	switch (character_datum->lifecycle)
	{
	case _character_lifecycle_initialized:
		character_data_do_work_lifecycle_initialized(character_datum, block);
		break;
	case _character_lifecycle_index_being_read:
		character_data_do_work_lifecycle_index_being_read(character_datum, block);
		break;
	case _character_lifecycle_index_read:
		character_data_do_work_lifecycle_index_read(character_datum, block);
		break;
	case _character_lifecycle_character_data_being_read:
		character_data_do_work_lifecycle_character_data_being_read(character_datum, block);
		break;
	}

	if (character_datum->lifecycle == _character_lifecycle_done)
	{
		done = true;
	}

	return done;
}

static void character_data_do_work_lifecycle_initialized(s_character_datum *character_datum, bool block)
{
	unsigned long offset = k_font_file_header_size + character_datum->key.character * sizeof(long);
	e_async_priority priority = block ? _async_priority_blocking_generic : _async_priority_important_non_blocking;

	character_datum->async_task_id = font_read_position(character_datum->key.font_index, &character_datum->character_index, sizeof(character_datum->character_index), offset, priority, NULL, &character_datum->character_index_ready);
	character_datum->lifecycle = _character_lifecycle_index_being_read;
}

static void character_data_do_work_lifecycle_index_being_read(s_character_datum *character_datum, bool block)
{
	if (!character_datum->character_index_ready && block)
	{
		async_task_change_priority(character_datum->async_task_id, _async_priority_blocking_generic);
		async_yield_until_done_attributed(&character_datum->character_index_ready, false, _yield_for_font_cache);
	}

	if (character_datum->character_index_ready)
	{
		character_datum->lifecycle = _character_lifecycle_index_read;
		character_data_do_work_lifecycle_index_read(character_datum, block);
	}
}

static void character_data_do_work_lifecycle_index_read(s_character_datum *character_datum, bool block)
{
	unsigned long offset = k_font_file_characters_offset + character_datum->character_index * sizeof(s_font_character);
	e_async_priority priority = block ? _async_priority_blocking_generic : _async_priority_important_non_blocking;

	character_datum->async_task_id = font_read_position(character_datum->key.font_index, &character_datum->character, sizeof(character_datum->character), offset, priority, NULL, &character_datum->character_data_ready);
	character_datum->lifecycle = _character_lifecycle_character_data_being_read;
}

static void character_data_do_work_lifecycle_character_data_being_read(s_character_datum *character_datum, bool block)
{
	if (!character_datum->character_data_ready && block)
	{
		async_task_change_priority(character_datum->async_task_id, _async_priority_blocking_generic);
		async_yield_until_done_attributed(&character_datum->character_data_ready, false, _yield_for_font_cache);
	}

	if (character_datum->character_data_ready)
	{
		font_character_make_valid(&character_datum->character);
		character_datum->lifecycle = _character_lifecycle_done;
	}
}

static void font_character_make_valid(s_font_character *font_character)
{
#ifdef OPENH2_NATIVE
	/* port: keep empty glyphs, and never adjust a read to a different packed size. */
	if (font_character->bitmap_width < 0 || font_character->bitmap_width > k_font_character_maximum_bitmap_width ||
		font_character->bitmap_height < 0 || font_character->bitmap_height > k_font_character_maximum_bitmap_height ||
		font_character->packed_size > k_font_maximum_packed_byte_count ||
		((font_character->packed_size == 0) != (font_character->bitmap_width == 0 || font_character->bitmap_height == 0)))
		csmemset(font_character, 0, sizeof(*font_character));
#else
	if (font_character->bitmap_width < 0 || font_character->bitmap_width > k_font_character_maximum_bitmap_width ||
		font_character->bitmap_height < 0 || font_character->bitmap_height > k_font_character_maximum_bitmap_height ||
		font_character->packed_size <= 0 || font_character->packed_size > k_font_maximum_packed_byte_count)
	{
		match_vassert(THIS_FILE, 685, false, "font character make valid found an invalid character");
		font_character->bitmap_width = PIN(font_character->bitmap_width, 0, k_font_character_maximum_bitmap_width);
		font_character->bitmap_height = PIN(font_character->bitmap_height, 0, k_font_character_maximum_bitmap_height);
		font_character->packed_size = PIN(font_character->packed_size, 1, k_font_maximum_packed_byte_count);
		font_invalidate_cached_fonts();
	}
#endif
}

static void character_data_idle(void)
{
}

long character_data_get_hardware_block_index(e_character_data_index character_data_index)
{
	long hardware_block_index = NONE;

	match_assert(THIS_FILE, 798, character_data_index != _character_data_index_none);

	if (character_data_index != _character_data_index_none)
	{
		s_character_datum const *character_datum = character_get(character_data_index);

		hardware_block_index = character_datum->hardware_block_index;
	}

	return hardware_block_index;
}

void character_data_set_hardware_block_index(e_character_data_index character_data_index, long hardware_block_index)
{
	match_assert(THIS_FILE, 814, character_data_index != _character_data_index_none);

	if (character_data_index != _character_data_index_none)
	{
		s_character_datum *character_datum = character_get(character_data_index);

		character_datum->hardware_block_index = hardware_block_index;
	}
}

e_character_data_index font_cache_get_character_data_index(e_font_id font, utf32 character)
{
	e_font_index font_index = font_get_font_index(font);
	e_character_data_index character_data_index = character_data_find(font_index, character.character);

	return character_data_index;
}

s_font_character const *character_data_get_character(e_character_data_index character_data_index)
{
	s_font_character const *result = NULL;
	s_character_datum const *character = character_get(character_data_index);

	if (character->lifecycle == _character_lifecycle_done)
	{
		result = &character->character;
	}

	return result;
}

static unsigned long font_character_hash_function(void const *in_key)
{
	s_character_key const *key = (s_character_key const *)in_key;
	unsigned long hash_value = key->font_index * 3 + key->character;

	return hash_value;
}

static bool font_character_compare_function(void const *in_key1, void const *in_key2)
{
	s_character_key const *key1 = (s_character_key const *)in_key1;
	s_character_key const *key2 = (s_character_key const *)in_key2;
	bool equal = key1->font_index == key2->font_index && key1->character == key2->character;

	return equal;
}

static void pixel_data_initialize(void)
{
	font_cache_globals.pixel_base_address = system_malloc(k_font_pixel_cache_size);
#ifdef OPENH2_NATIVE
	/* port: stop allocation if the host cannot reserve the pixel pages. */
	if (!font_cache_globals.pixel_base_address)
		throw std::bad_alloc();
#endif
	font_cache_globals.pixel_data = data_new("font pixel data", k_font_cache_maximum_character_count, sizeof(s_font_pixel_datum), 0, THIS_FILE, 879, g_normal_allocation);
#ifdef OPENH2_NATIVE
	/* port: a partial cache cannot accept pixel reads. */
	if (!font_cache_globals.pixel_data)
		throw std::bad_alloc();
#endif
	font_cache_globals.pixel_cache = lruv_new("font pixel data", k_font_pixel_cache_page_count, k_font_pixel_cache_page_size_bits, k_font_cache_maximum_character_count, font_pixel_cache_delete_block_proc, font_pixel_cache_locked_block_proc, NULL, THIS_FILE, 881, g_normal_allocation);
	lruv_debug_register(font_cache_globals.pixel_cache);
	lruv_set_hole_algorithm(font_cache_globals.pixel_cache, _lruv_hole_algorithm_blend);
	data_make_valid(font_cache_globals.pixel_data);
}

static void pixel_data_terminate(void)
{
	if (font_cache_globals.pixel_cache)
	{
		lruv_delete(font_cache_globals.pixel_cache, THIS_FILE, 895);
		lruv_debug_unregister(font_cache_globals.pixel_cache);
		font_cache_globals.pixel_cache = NULL;
	}

	if (font_cache_globals.pixel_data)
	{
		data_dispose(font_cache_globals.pixel_data, THIS_FILE, 901);
		font_cache_globals.pixel_data = NULL;
	}
#ifdef OPENH2_NATIVE
	/* port: the pixel pages outlive the records but belong to this launch. */
	if (font_cache_globals.pixel_base_address)
	{
		system_free(font_cache_globals.pixel_base_address);
		font_cache_globals.pixel_base_address = NULL;
	}
#endif
}

static void font_pixel_cache_delete_block_proc(long block_index)
{
	s_font_pixel_datum const *font_pixel_datum = DATUM_GET(font_cache_globals.pixel_data, block_index, s_font_pixel_datum const);
	e_character_data_index character_data_index = font_pixel_datum->character_data_index;
	s_character_datum *character = character_get(character_data_index);

	while (font_pixel_cache_locked_block_proc(block_index))
	{
		async_idle();
	}

	character->pixels_index = NONE;
	datum_delete(font_cache_globals.pixel_data, block_index);
}

static bool font_pixel_cache_locked_block_proc(long block_index)
{
	bool locked = false;
	s_font_pixel_datum const *font_pixel_datum = DATUM_GET(font_cache_globals.pixel_data, block_index, s_font_pixel_datum const);

	if (!font_pixel_datum->ready)
	{
		locked = true;
	}

	return locked;
}

static void pixel_data_touch(long pixels_index)
{
	lruv_block_touch(font_cache_globals.pixel_cache, pixels_index);
}

static void *pixel_data_get(long pixels_index, bool block)
{
	void *pixels = NULL;

	if (pixels_index != NONE)
	{
		s_font_pixel_datum *font_pixel_datum = DATUM_GET(font_cache_globals.pixel_data, pixels_index, s_font_pixel_datum);

		if (!font_pixel_datum->ready && block)
		{
			async_task_change_priority(font_pixel_datum->async_task_id, _async_priority_blocking_render);
			async_yield_until_done_attributed(&font_pixel_datum->ready, false, _yield_for_font_cache);
		}

		if (font_pixel_datum->ready)
		{
#ifdef OPENH2_NATIVE
			/* port: discard an incomplete block so the next request can retry. */
			if (font_pixel_datum->bytes_read != character_get(font_pixel_datum->character_data_index)->character.packed_size)
			{
				lruv_block_delete(font_cache_globals.pixel_cache, pixels_index);
				return NULL;
			}
#endif
			pixels = font_pixel_get_address(pixels_index);
		}
	}

	return pixels;
}

static bool pixel_data_create(e_character_data_index character_data_index, bool block)
{
	bool success = false;
	s_character_datum *character = character_get(character_data_index);

	if (character->pixels_index != NONE)
	{
		success = true;
	}
	else if (character->lifecycle == _character_lifecycle_done)
	{
		long packed_size = character->character.packed_size;
		long block_index = NONE;

		block_index = lruv_block_new(font_cache_globals.pixel_cache, packed_size, 1);
		if (block_index != NONE)
		{
			long pixels_index = datum_new_at_index(font_cache_globals.pixel_data, block_index);

			match_assert(THIS_FILE, 1001, pixels_index != NONE);

			if (pixels_index != NONE)
			{
				s_font_pixel_datum *font_pixel_datum = DATUM_GET(font_cache_globals.pixel_data, pixels_index, s_font_pixel_datum);
				void *pixels = font_pixel_get_address(pixels_index);
				e_async_priority priority = block ? _async_priority_blocking_generic : _async_priority_important_non_blocking;

				character->pixels_index = pixels_index;
				font_pixel_datum->character_data_index = character_data_index;
#ifdef OPENH2_NATIVE
				/* port: retain the read count until the asynchronous request finishes. */
				font_pixel_datum->bytes_read = 0;
				font_pixel_datum->async_task_id = font_read_position(character->key.font_index, pixels, packed_size, character->character.pixel_address, priority, &font_pixel_datum->bytes_read, &font_pixel_datum->ready);
#else
				font_pixel_datum->async_task_id = font_read_position(character->key.font_index, pixels, packed_size, character->character.pixel_address, priority, NULL, &font_pixel_datum->ready);
#endif
				if (block)
				{
					async_yield_until_done_attributed(&font_pixel_datum->ready, false, _yield_for_font_cache);
				}

				success = true;
			}
		}
	}

	return success;
}

static void *font_pixel_get_address(long pixels_index)
{
	void *address = NULL;
	unsigned long offset = lruv_block_get_address(font_cache_globals.pixel_cache, pixels_index);

	address = offset_pointer(font_cache_globals.pixel_base_address, offset);

	return address;
}

static void pixel_data_idle(void)
{
	lruv_idle(font_cache_globals.pixel_cache);
}

void font_cache_flush(void)
{
	if (font_cache_globals.character_data)
	{
		c_data_iterator<s_font_cache_predicted_datum> predicted_iterator;
		c_data_iterator<s_character_datum> character_iterator;

		predicted_iterator.begin(font_cache_globals.predicted_data);
		while (predicted_iterator.next())
		{
			datum_delete(font_cache_globals.predicted_data, predicted_iterator.get_index());
		}

		character_iterator.begin(font_cache_globals.character_data);
		while (character_iterator.next())
		{
			while (character_iterator.get_datum()->lifecycle != _character_lifecycle_done)
			{
				character_data_do_work((e_character_data_index)character_iterator.get_index(), true);
			}
		}

		font_cache_idle();
		font_cache_idle();

		character_iterator.begin(font_cache_globals.character_data);
		while (character_iterator.next())
		{
			e_character_data_index character_index = (e_character_data_index)character_iterator.get_index();

			if (!character_data_locked(character_index))
			{
				character_data_free(character_index);
			}
		}
	}
}

static long font_read_position(e_font_index font_index, void *buffer, long size, unsigned long offset, e_async_priority priority, long volatile *bytes_read, bool volatile *done)
{
	long async_task_id = NONE;

	if (font_index == _font_index_fallback)
	{
		long fallback_bytes_read = fallback_read(buffer, offset, size);

		if (bytes_read)
		{
			*bytes_read = fallback_bytes_read;
		}

		*done = true;
	}
	else
	{
		s_file_handle file_handle = font_index_get_file(font_index);

		async_task_id = async_read_position(file_handle, buffer, size, offset, _async_category_text, priority, bytes_read, done);
	}

	return async_task_id;
}

bool font_character_predict(e_font_id font, utf32 character)
{
	bool loaded = false;

	if (font_cache_character_precache(font, character) == NULL)
	{
		bool already_predicted = false;
		c_data_iterator<s_font_cache_predicted_datum> iterator;

		iterator.begin(font_cache_globals.predicted_data);
		while (iterator.next())
		{
			if (iterator.get_datum()->font == font && iterator.get_datum()->character.character == character.character)
			{
				already_predicted = true;
				break;
			}
		}

		if (!already_predicted)
		{
			long predicted_index = datum_new(font_cache_globals.predicted_data);

			if (predicted_index != NONE)
			{
				s_font_cache_predicted_datum *predicted_datum = DATUM_GET(font_cache_globals.predicted_data, predicted_index, s_font_cache_predicted_datum);

				predicted_datum->font = font;
				predicted_datum->character = character;
			}
		}
	}
	else
	{
		loaded = true;
	}

	return loaded;
}
