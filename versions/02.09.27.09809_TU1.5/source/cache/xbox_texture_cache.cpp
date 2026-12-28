/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/physical_memory_map.h"
#ifdef OPENH2_NATIVE
/* port: low detail textures use a sector-aligned map transfer. */
#include "cache/cache_file_reads.h"
#endif
#include "cache/predicted_resources.h"
#include "cache/texture_cache.h"
#include "cseries/allocation.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_windows_debug.h"
#include "cseries/profile.h"
#include "game/game_time.h"
#include "interface/user_interface_utilities.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "memory/static_arrays.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_swizzle.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <xtl.h>
#include <xmmintrin.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\cache\\xbox_texture_cache.cpp"

enum
{
	k_maximum_cached_textures = 512,
	k_maximum_predicted_textures = 200,
	k_maximum_textures_predicted_per_idle = 5,

	k_texture_cache_page_size_bits = 12,
	k_texture_cache_page_size = 1 << k_texture_cache_page_size_bits,
	k_texture_cache_allocation_maximum_size = 0x2000000,

	/* Blocks used within this many frames are in use. */
	k_texture_cache_locked_age = 5,

	k_low_detail_texture_max_size = 8,
	k_reduced_texture_minimum_pixels_size = 1024,

	k_stolen_block_signature = 0x2281972,

	k_texture_cache_mipmap_bias_bitmap_count = 5
};

enum e_texture_datum_flags
{
	_texture_datum_stolen_bit = 0,
	_texture_datum_permanently_locked_bit,
	k_texture_datum_flags_count
};

/* The lines of texture_cache_status_lines. */
enum
{
	_texture_cache_status_size = 0,
	_texture_cache_status_locked,
	_texture_cache_status_savings,
	_texture_cache_status_low_detail,
	_texture_cache_status_stab,
	_texture_cache_status_block,
	_texture_cache_status_lod_bias,
	_texture_cache_status_efficiency,
	_texture_cache_status_predicted,
	k_texture_cache_status_line_count
};

/* What texture_cache_usage_block_proc reports to the cache's page usage display. */
enum
{
	_texture_cache_page_usage_stolen_bit = _lruv_cache_page_custom1_bit,
	_texture_cache_page_usage_reduced_size_bit = _lruv_cache_page_custom2_bit
};

enum
{
	k_texture_cache_first_lruv_age = 4,
	k_texture_cache_fast_path_frame_count = 2,

	k_texture_cache_block_frame_count = 3,
	k_texture_cache_blocked_report_threshold_milliseconds = 3,
	k_texture_cache_maximum_loads_per_idle = 10,
	k_texture_cache_periodic_idle_interval_milliseconds = 200,
	k_texture_cache_predict_error_interval_milliseconds = 30000
};

/* The colors of the mipmap bias bitmaps, as a4r4g4b4. */
enum
{
	_mipmap_bias_color_white = 0x0FFF,
	_mipmap_bias_color_yellow = 0x0FF0,
	_mipmap_bias_color_red = 0x0F00,
	_mipmap_bias_color_green = 0x00F0,
	_mipmap_bias_color_blue = 0x000F
};

enum
{
	/* An allocation that has to succeed takes the memory of blocks that were used a few frames ago. */
	k_texture_cache_blocking_minimum_age = 2
};

/* ---------- macros */

#define texture_get(index) (DATUM_GET(xbox_texture_cache_globals.textures, (index), texture_datum))
#define texture_predict_datum_get(index) (DATUM_GET(xbox_texture_cache_globals.predicted_textures, (index), s_texture_predict_datum))

/* ---------- types */

struct texture_datum : s_datum_header
{
	c_flags_no_init<e_texture_datum_flags, byte, k_texture_datum_flags_count> flags;
	bool volatile available;
	e_texture_size texture_size;
	e_async_priority priority;
	long request_index;
	bitmap_data *texture_bitmap;
	D3DBaseTexture hardware_format;
};

struct s_texture_predict_datum : s_datum_header
{
	bitmap_data *bitmap;
};

/* Precedes the memory that texture_cache_malloc returns. */
struct s_stolen_block_info
{
	long cache_block_index;
	unsigned long signature;
	void *user_address;
	long size;
	void *user_data;
#ifdef DEBUG
	char const *file;
	long line;
	long magic_number;
#endif
	void (*idle_proc)(void *pointer, void *user_data);
	void (*termination_proc)(void *pointer, void *user_data);
	s_stolen_block_info *prev;
	s_stolen_block_info *next;
};

struct s_texture_cache_info
{
	long size;
	long aligned_size;
	long usage_sizes[k_bitmap_cache_usage_count];
};

struct s_xbox_texture_cache_globals
{
	s_data_array *textures;
	s_data_array *predicted_textures;
	s_stolen_block_info *stolen_blocks;
	void *standard_cache_base_address;
	s_lruv_cache *standard_cache;
	bool low_detail_cache_available;
	void *low_detail_cache_base_address;

	/* While it is positive, textures of blocking_type do not make do with their low detail version. */
	long blocking_frame_count;
	e_texture_cache_block_type blocking_type;

	bool stolen_memory;
	bool closing;
	bool stabbed;
	bool game_texture_disabled;
	real lod_bias;
	unsigned long next_periodic_idle_time;

	/* Since the last idle. */
	long loaded_texture_count;

	bitmap_data *mipmap_bias_bitmaps[k_texture_cache_mipmap_bias_bitmap_count];
};

typedef char t_texture_cache_entry_layout[
	sizeof(texture_datum) == 0x28 &&
	sizeof(s_texture_predict_datum) == 0x8 ? 1 : -1];

typedef char t_stolen_block_layout[sizeof(s_stolen_block_info) == 0x30 ? 1 : -1];

/* ---------- prototypes */

static void texture_cache_create_mipmap_bias_bitmaps(void);
static void texture_cache_allocate_memory(void);
static void texture_cache_idle_five_times_per_second(void);
static void texture_cache_predict_idle(void);
static void texture_cache_lruv_idle(void);
static void texture_cache_reset_lruv_age(void);
static void texture_cache_block_begin(long tag_index);
static void texture_cache_block_end(long tag_index);
static void *_texture_cache_bitmap_get_hardware_format_fast_path(bitmap_data *bitmap, long flags, real lod_bias);
static real compute_adjusted_lod(bitmap_data *bitmap, real lod_bias);
static void *_texture_cache_bitmap_get_hardware_format_slow_path(bitmap_data *bitmap, long flags, real lod_bias);
static void texture_cache_report_stab(bitmap_data *bitmap);
static void texture_cache_report_block(bitmap_data *bitmap, long flags, real lod_bias);
static e_texture_size compute_ideal_texture_size(bitmap_data *bitmap, real lod);
static void texture_cache_idle_stolen_blocks(void);
static void texture_cache_load_low_detail_textures(void);
static void texture_cache_purge_low_detail_textures(void);
static D3DBaseTexture *bitmap_get_low_detail_format(bitmap_data *bitmap);
static void texture_cache_initialize_low_detail_hardware_format(bitmap_data *bitmap);
static void texture_cache_terminate_stolen_blocks(void);
static unsigned char texture_cache_usage_block_proc(long block_index);
static bool texture_cache_locked_block_proc(long block_index);
static void texture_cache_delete_block_proc(long block_index);
#ifdef DEBUG
static void texture_cache_verify_stolen_blocks(void);
#else
#define texture_cache_verify_stolen_blocks() ((void)0)
#endif
static void *texture_cache_malloc_internal(long size, long min_age, char const *file, long line, void *user_data, void (*idle_proc)(void *, void *), void (*termination_proc)(void *, void *));
static bool stolen_block_header_in_list(s_stolen_block_info const *header);
static bool texture_cache_start_loading_bitmap(bitmap_data *bitmap, e_texture_size texture_size, bool block, bool request_only, e_async_priority priority);
static void texture_cache_initialize_hardware_format(bitmap_data *bitmap, e_texture_size texture_size, D3DBaseTexture *texture);
static real_rgb_color const *texture_lruv_render_page_usage_callback(long row, unsigned char page_usage);
static void texture_cache_idle_profiling(void);
static void texture_cache_compute_info(s_texture_cache_info *info);
static real texture_cache_compute_efficiency(void);

inline bool bitmap_has_texture_size(bitmap_data *bitmap, e_texture_size texture_size);

/* ---------- globals */

static s_xbox_texture_cache_globals xbox_texture_cache_globals;

static unsigned long texture_cache_block_start_time;

long g_texture_cache_lruv_age;
bool g_texture_cache_allow_fast_path;
static bool texture_cache_print_blocks;
s_status_line texture_cache_status_lines[k_texture_cache_status_line_count];
s_status_line texture_usage_status_lines[k_bitmap_cache_usage_count];

texture_cache_debug_options_definition texture_cache_debug_options =
{
	false,
	false,
	false,
	false,
	false,
	false,
	false,
	false,
	false,
	true,
	true
};

static profile_section profile_section_texture_cache_get_spec_slow = { "texture_cache_get_spec_slow", NONE, true };
static profile_section profile_section_texture_cache_get_spec_fast = { "texture_cache_get_spec_fast", NONE, true };
static profile_section profile_section_texture_cache_slow_path = { "texture_cache_slow_path", NONE, true };
static profile_section profile_section_texture_cache_fast_path = { "texture_cache_fast_path", NONE, true };

/* ---------- code */

void texture_cache_new(void)
{
	texture_cache_create_mipmap_bias_bitmaps();

	xbox_texture_cache_globals.textures = data_new("xbox texture", k_maximum_cached_textures, sizeof(texture_datum), 0, THIS_FILE, 321, g_normal_allocation);
	match_assert(THIS_FILE, 322, xbox_texture_cache_globals.textures);

	xbox_texture_cache_globals.predicted_textures = data_new("xbox predicted texture", k_maximum_predicted_textures, sizeof(s_texture_predict_datum), 0, THIS_FILE, 328, g_normal_allocation);
	match_assert(THIS_FILE, 329, xbox_texture_cache_globals.predicted_textures);

	xbox_texture_cache_globals.standard_cache = lruv_new("xbox texture cache", 0, k_texture_cache_page_size_bits, k_maximum_cached_textures, texture_cache_delete_block_proc, texture_cache_locked_block_proc, texture_cache_usage_block_proc, THIS_FILE, 340, g_normal_allocation);
	lruv_debug_register(xbox_texture_cache_globals.standard_cache);
	match_assert(THIS_FILE, 341, xbox_texture_cache_globals.standard_cache);

	lruv_set_hole_algorithm(xbox_texture_cache_globals.standard_cache, _lruv_hole_algorithm_blend);
	status_lines_initialize(texture_cache_status_lines, &texture_cache_debug_options.status, k_texture_cache_status_line_count);
	status_lines_initialize(texture_usage_status_lines, &texture_cache_debug_options.usage, k_bitmap_cache_usage_count);
}

static void texture_cache_create_mipmap_bias_bitmaps(void)
{
	for (long bitmap_index = 0; bitmap_index < NUMBEROF(xbox_texture_cache_globals.mipmap_bias_bitmaps); bitmap_index++)
	{
		bitmap_data *bitmap = bitmap_2d_new(8, 8, 0, _bitmap_format_a4r4g4b4, 0);

		if (bitmap && rasterizer_bitmap_new(bitmap))
		{
			word color = 0;
			rectangle2d bounds;

			bounds.x0 = 0;
			bounds.x1 = bitmap->width - 1;
			bounds.y0 = 0;
			bounds.y1 = bitmap->height - 1;

			switch (bitmap_index)
			{
			case 0:
				color = _mipmap_bias_color_white;
				break;
			case 1:
				color = _mipmap_bias_color_yellow;
				break;
			case 2:
				color = _mipmap_bias_color_red;
				break;
			case 3:
				color = _mipmap_bias_color_green;
				break;
			case 4:
				color = _mipmap_bias_color_blue;
				break;
			}

			for (long y = 0; y < bitmap->height; y++)
			{
				for (long x = 0; x < bitmap->width; x++)
				{
					word *pixel = (word *)bitmap_2d_address(bitmap, (short)x, (short)y, 0);

					*pixel = color;
				}
			}

			rasterizer_bitmap_2d_changed_rect(bitmap, &bounds, false);
			xbox_texture_cache_globals.mipmap_bias_bitmaps[bitmap_index] = bitmap;
		}
	}
}

void texture_cache_delete(void)
{
	if (xbox_texture_cache_globals.textures)
	{
		data_dispose(xbox_texture_cache_globals.textures, THIS_FILE, 366);
		xbox_texture_cache_globals.textures = NULL;
	}

	if (xbox_texture_cache_globals.standard_cache)
	{
		lruv_delete(xbox_texture_cache_globals.standard_cache, THIS_FILE, 372);
		lruv_debug_unregister(xbox_texture_cache_globals.standard_cache);
		xbox_texture_cache_globals.standard_cache = NULL;
	}
}

void texture_cache_open_pregame(void)
{
	texture_cache_allocate_memory();
}

static void texture_cache_allocate_memory(void)
{
	long remaining_size = physical_memory_get_remaining();
	long page_count = remaining_size / k_texture_cache_page_size;
	long allocation_size = page_count << k_texture_cache_page_size_bits;

	xbox_texture_cache_globals.standard_cache_base_address = _physical_memory_malloc(_memory_stage_level_initialize, "texture cache", allocation_size, FLAG(_physical_memory_write_combine_bit), THIS_FILE, 390);
	match_assert(THIS_FILE, 391, xbox_texture_cache_globals.standard_cache_base_address != NULL);

	lruv_resize(xbox_texture_cache_globals.standard_cache, page_count);
	data_make_valid(xbox_texture_cache_globals.textures);
	data_make_valid(xbox_texture_cache_globals.predicted_textures);
}

void texture_cache_close_pregame(void)
{
	texture_cache_close();
}

void texture_cache_open(void)
{
	xbox_texture_cache_globals.game_texture_disabled = false;
	xbox_texture_cache_globals.closing = false;
	xbox_texture_cache_globals.blocking_frame_count = 0;
	g_texture_cache_lruv_age = k_texture_cache_first_lruv_age;
	texture_cache_load_low_detail_textures();
	texture_cache_allocate_memory();
}

void texture_cache_close(void)
{
	xbox_texture_cache_globals.closing = true;
	texture_cache_flush();
	data_make_invalid(xbox_texture_cache_globals.textures);
	data_make_invalid(xbox_texture_cache_globals.predicted_textures);
	texture_cache_purge_low_detail_textures();
	lruv_resize(xbox_texture_cache_globals.standard_cache, 0);
	physical_memory_free(xbox_texture_cache_globals.standard_cache_base_address);
	xbox_texture_cache_globals.standard_cache_base_address = NULL;
}

bool texture_cache_is_open(void)
{
	return xbox_texture_cache_globals.standard_cache_base_address != NULL;
}

void texture_cache_block_for_one_frame(e_texture_cache_block_type block_type)
{
	xbox_texture_cache_globals.blocking_frame_count = k_texture_cache_block_frame_count;
	xbox_texture_cache_globals.blocking_type = block_type;
}

void texture_cache_update_for_render(void)
{
	if (xbox_texture_cache_globals.blocking_frame_count > 0)
	{
		xbox_texture_cache_globals.blocking_frame_count--;
	}
}

bool texture_cache_is_blocking(void)
{
	bool blocking = xbox_texture_cache_globals.blocking_frame_count > 0 &&
		xbox_texture_cache_globals.blocking_type != _texture_cache_block_type_screenshot;
	return blocking;
}

void texture_cache_idle(void)
{
	g_texture_cache_allow_fast_path = !texture_cache_debug_options.display_mipmap_bias
		&& !texture_cache_debug_options.force_high_detail
		&& !texture_cache_debug_options.force_low_detail
		&& !texture_cache_debug_options.force_medium_detail
		&& !texture_cache_debug_options.status
		&& !texture_cache_debug_options.block_warning;

	if (!has_cached_exception())
	{
		texture_cache_idle_stolen_blocks();
		texture_cache_predict_idle();
		texture_cache_idle_profiling();
		texture_cache_lruv_idle();

		if (system_milliseconds() > xbox_texture_cache_globals.next_periodic_idle_time)
		{
			xbox_texture_cache_globals.next_periodic_idle_time = system_milliseconds() + k_texture_cache_periodic_idle_interval_milliseconds;
			texture_cache_idle_five_times_per_second();
		}

		xbox_texture_cache_globals.loaded_texture_count = 0;
		c_prediction_stats::display_stats();
	}
}

static void texture_cache_idle_five_times_per_second(void)
{
	long page_count = lruv_get_page_count(xbox_texture_cache_globals.standard_cache);
	real locked_fraction = 0.0f;

	if (page_count > 0)
	{
		long locked_page_count = lruv_get_locked_pages(xbox_texture_cache_globals.standard_cache, k_texture_cache_locked_age);

		locked_fraction = (real)locked_page_count / (real)page_count;
	}

	lruv_set_hole_algorithm(xbox_texture_cache_globals.standard_cache, _lruv_hole_algorithm_blend);

	if (texture_cache_debug_options.lod_bias && page_count > 0)
	{
		if (locked_fraction >= 0.95f || xbox_texture_cache_globals.stabbed)
		{
			xbox_texture_cache_globals.lod_bias += 0.05f;
		}
		else if (locked_fraction >= 0.85f)
		{
			xbox_texture_cache_globals.lod_bias += 0.02f;
		}
		else if (locked_fraction <= 0.5f)
		{
			xbox_texture_cache_globals.lod_bias -= 0.05f;
		}
		else if (locked_fraction <= 0.6f)
		{
			xbox_texture_cache_globals.lod_bias -= 0.02f;
		}
		else if (locked_fraction <= 0.7f)
		{
			xbox_texture_cache_globals.lod_bias -= 0.01f;
		}

		xbox_texture_cache_globals.lod_bias = PIN(xbox_texture_cache_globals.lod_bias, 0.0f, 2.0f);
	}
	else
	{
		xbox_texture_cache_globals.lod_bias = 0.0f;
	}

	xbox_texture_cache_globals.stabbed = false;
}

static void texture_cache_idle_stolen_blocks(void)
{
	s_stolen_block_info *current = xbox_texture_cache_globals.stolen_blocks;

	texture_cache_verify_stolen_blocks();

	while (current)
	{
		if (current->idle_proc)
		{
			current->idle_proc(current->user_address, current->user_data);
		}

		/* The callback may have freed its block. */
		if (!stolen_block_header_in_list(current))
		{
			current = xbox_texture_cache_globals.stolen_blocks;
		}
		else
		{
			current = current->next;
		}
	}
}

static void texture_cache_predict_idle(void)
{
	s_data_array *data = xbox_texture_cache_globals.predicted_textures;

	if (texture_cache_debug_options.status)
	{
		texture_cache_status_lines[_texture_cache_status_predicted].text.print("predicted %d", xbox_texture_cache_globals.predicted_textures->actual_count);
	}

	if (data->valid && !async_busy_hint())
	{
		long predict_count = 0;
		long const maximum_predict_count = k_maximum_textures_predicted_per_idle;
		c_data_iterator<s_texture_predict_datum> iterator;

		iterator.begin(xbox_texture_cache_globals.predicted_textures);

		while (iterator.next() && predict_count < maximum_predict_count)
		{
			s_texture_predict_datum *predict_datum = iterator.get_datum();

			match_assert(THIS_FILE, 602, predict_datum->bitmap);
			match_assert(THIS_FILE, 603, TEST_BIT(predict_datum->bitmap->flags, _bitmap_predicted_bit));
			texture_cache_bitmap_precache(iterator.get_datum()->bitmap, 0.0f);
			SET_BIT(predict_datum->bitmap->flags, _bitmap_predicted_bit, false);
			datum_delete(xbox_texture_cache_globals.predicted_textures, iterator.get_index());
			predict_count++;
		}
	}
}

static void texture_cache_lruv_idle(void)
{
	if (++g_texture_cache_lruv_age == 0)
	{
		texture_cache_reset_lruv_age();
	}

	lruv_idle(xbox_texture_cache_globals.standard_cache);
}

static void texture_cache_reset_lruv_age(void)
{
	if (xbox_texture_cache_globals.textures->valid)
	{
		c_data_iterator<texture_datum> iterator;

		iterator.begin(xbox_texture_cache_globals.textures);

		while (iterator.next())
		{
			texture_datum *texture = iterator.m_datum;

			if (texture->texture_bitmap)
			{
				texture->texture_bitmap->base_address = NULL;
				texture->texture_bitmap->hardware_format = NULL;
				texture->texture_bitmap->hardware_format_lruv_age = 0;
			}
		}
	}

	g_texture_cache_lruv_age = k_texture_cache_first_lruv_age;
}

void texture_cache_enable_game_texture(bool enable)
{
	xbox_texture_cache_globals.game_texture_disabled = !enable;
}

static void texture_cache_load_low_detail_textures(void)
{
	tag_iterator iterator;
	long tag_index;

	tag_iterator_new(&iterator, BITMAP_GROUP_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		bitmap_group *group = bitmap_group_get(tag_index);

		for (short bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
		{
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);

			match_assert(THIS_FILE, 747, bitmap->low_detail_format.initialized == 0);
		}
	}

	{
		bool done;
		s_cache_file_header const *header = cache_files_get_header();

		if (!header || !header->low_detail_texture_offset || !header->low_detail_texture_byte_count)
		{
			xbox_texture_cache_globals.low_detail_cache_available = false;
		}
		else
		{
#ifdef OPENH2_NATIVE
			/* port: leave a page for the standard cache and check both rounding steps. */
			xbox_texture_cache_globals.low_detail_cache_available = false;
			long remaining = physical_memory_get_remaining();
			if (remaining <= k_texture_cache_page_size ||
				cache_file_offset_get_shared_type(header->low_detail_texture_offset) != _shared_resource_database_type_none ||
				!cache_file_read_fits(header, header->low_detail_texture_offset, header->low_detail_texture_byte_count,
					(remaining - k_texture_cache_page_size) & ~k_physical_memory_page_mask))
				return;
#endif
			long memory_low_detail_cache_size = physical_memory_round_up_allocation_size(header->low_detail_texture_byte_count);
			long disk_low_detail_cache_size = cache_file_round_up_read_size(header->low_detail_texture_byte_count);

			xbox_texture_cache_globals.low_detail_cache_base_address = _physical_memory_malloc(_memory_stage_level_initialize, "low detail texture cache", memory_low_detail_cache_size, FLAG(_physical_memory_write_combine_bit), THIS_FILE, 766);
#ifdef OPENH2_NATIVE
			/* port: keep the optional cache unavailable until the complete transfer arrives. */
			if (!xbox_texture_cache_globals.low_detail_cache_base_address)
				return;
			long volatile bytes_read = 0;
			done = false;
			long task = cache_file_read_ex(NONE, header->low_detail_texture_offset, disk_low_detail_cache_size,
				xbox_texture_cache_globals.low_detail_cache_base_address, &bytes_read, &done,
				_async_category_cache_file_texture, _async_priority_blocking_render);
			if (task != INVALID_ASYNC_TASK_ID)
				async_yield_until_done_attributed(&done, false, _yield_for_texture_cache);
			if (!done || bytes_read != disk_low_detail_cache_size)
			{
				texture_cache_purge_low_detail_textures();
				return;
			}
			xbox_texture_cache_globals.low_detail_cache_available = true;
#else
			match_assert(THIS_FILE, 768, xbox_texture_cache_globals.low_detail_cache_base_address);
			match_assert(THIS_FILE, 769, disk_low_detail_cache_size <= memory_low_detail_cache_size);

			xbox_texture_cache_globals.low_detail_cache_available = true;
			cache_file_read(NONE, header->low_detail_texture_offset, disk_low_detail_cache_size, xbox_texture_cache_globals.low_detail_cache_base_address, &done, _async_category_cache_file_texture, _async_priority_blocking_render);
			match_assert(THIS_FILE, 781, (((long) xbox_texture_cache_globals.low_detail_cache_base_address) % D3DTEXTURE_ALIGNMENT) == 0);
			async_yield_until_done_attributed(&done, false, _yield_for_texture_cache);
#endif
		}
	}
}

static void texture_cache_purge_low_detail_textures(void)
{
#ifdef OPENH2_NATIVE
	/* port: clear availability before releasing storage. */
	xbox_texture_cache_globals.low_detail_cache_available = false;
#endif
	if (xbox_texture_cache_globals.low_detail_cache_base_address)
	{
		physical_memory_free(xbox_texture_cache_globals.low_detail_cache_base_address);
		xbox_texture_cache_globals.low_detail_cache_base_address = NULL;
	}
}

bool texture_cache_bitmap_new(long tag_index, bitmap_data *bitmap)
{
	bool success = true;

	match_assert(THIS_FILE, 825, !TEST_BIT(bitmap->flags, _bitmap_cached_bit));
	match_assert(THIS_FILE, 826, !TEST_BIT(bitmap->flags, _bitmap_predicted_bit));
	match_assert(THIS_FILE, 827, bitmap->base_address);
	match_vassert(THIS_FILE, 829, false, "cannot add new textures to a non-dynamic cache file (which does not exist anyway)");

	return success;
}

void texture_cache_bitmap_delete(bitmap_data *bitmap)
{
	if (TEST_BIT(bitmap->flags, _bitmap_cached_bit))
	{
		if (TEST_BIT(bitmap->flags, _bitmap_predicted_bit))
		{
			bool found = false;
			c_data_iterator<s_texture_predict_datum> iterator;
			iterator.begin(xbox_texture_cache_globals.predicted_textures);
			while (iterator.next())
			{
				if (iterator.get_datum()->bitmap == bitmap)
				{
					datum_delete(xbox_texture_cache_globals.predicted_textures, iterator.get_index());
					found = true;
					break;
				}
			}

			match_vassert(THIS_FILE, 861, found, "bitmap had predicted bit but was not in texture prediction list");
		}

#ifdef DEBUG
		if (xbox_texture_cache_globals.predicted_textures->valid)
		{
			c_data_iterator<s_texture_predict_datum> iterator;
			iterator.begin(xbox_texture_cache_globals.predicted_textures);
			while (iterator.next())
			{
				s_texture_predict_datum *predict_datum = iterator.get_datum();
				match_assert(THIS_FILE, 875, predict_datum->bitmap!=bitmap);
			}
		}
#endif

		for (e_texture_size texture_size = k_texture_size_first; texture_size < k_texture_size_count; texture_size++)
		{
			if (bitmap->cache_block_index[texture_size] != NONE)
			{
				lruv_block_delete(xbox_texture_cache_globals.standard_cache, bitmap->cache_block_index[texture_size]);
				bitmap->cache_block_index[texture_size] = NONE;
			}

			bitmap->cache_base_address[texture_size] = NULL;
		}

		SET_BIT(bitmap->flags, _bitmap_predicted_bit, false);
		SET_BIT(bitmap->flags, _bitmap_cached_bit, false);
		bitmap->base_address = NULL;
	}
}

void texture_cache_bitmap_reset(long tag_index, bitmap_data *bitmap)
{
	for (e_texture_size texture_size = k_texture_size_first; texture_size < k_texture_size_count; texture_size++)
	{
		bitmap->cache_block_index[texture_size] = NONE;
		bitmap->cache_base_address[texture_size] = NULL;
	}

	bitmap->tag_index = tag_index;
}

void texture_cache_bitmap_downsample(long tag_index, bitmap_data *bitmap)
{
	match_vwarn(THIS_FILE, 920, false, NULL);
}

D3DBaseTexture *get_specified_texture(bitmap_data *bitmap, e_texture_size texture_size, bool block, bool load, bool request_only, e_async_priority priority, bool *blocked, bool *stabbed)
{
	D3DBaseTexture *result = NULL;
	bool busy = async_busy_hint() || xbox_texture_cache_globals.loaded_texture_count >= k_texture_cache_maximum_loads_per_idle;

	if (!load || (!block && priority <= _async_priority_important_non_blocking && busy))
	{
		c_profile_section_scoped profile(&profile_section_texture_cache_get_spec_fast);

		if (bitmap->cache_block_index[texture_size] != NONE)
		{
			texture_datum *texture = texture_get(bitmap->cache_block_index[texture_size]);

			lruv_block_touch(xbox_texture_cache_globals.standard_cache, bitmap->cache_block_index[texture_size]);

			if (texture->available)
			{
				result = &texture->hardware_format;
			}
		}
	}
	else if (bitmap_has_texture_size(bitmap, texture_size))
	{
		c_profile_section_scoped profile(&profile_section_texture_cache_get_spec_slow);

		if (bitmap->cache_block_index[texture_size] == NONE && load)
		{
			if (texture_size == _texture_size_standard
				|| (texture_size == _texture_size_medium
					&& bitmap->cache_block_index[_texture_size_standard] == NONE)
				|| (texture_size == _texture_size_low
					&& bitmap->cache_block_index[_texture_size_medium] == NONE
					&& bitmap->cache_block_index[_texture_size_standard] == NONE))
			{
				c_prediction_stats::stats_add_missed_resource(_predicted_resource_bitmap);
			}

			bool success = texture_cache_start_loading_bitmap(bitmap, texture_size, block, request_only, priority);

			if (!success)
			{
				*stabbed = true;
			}
		}

		if (bitmap->cache_block_index[texture_size] != NONE)
		{
			texture_datum *texture = texture_get(bitmap->cache_block_index[texture_size]);

			lruv_block_touch(xbox_texture_cache_globals.standard_cache, bitmap->cache_block_index[texture_size]);

			if (!async_test_completion_flag((void *)&texture->available))
			{
				if (block)
				{
					*blocked = true;
					async_task_change_priority(texture->request_index, _async_priority_blocking_render);
					texture_cache_block_begin(bitmap->tag_index);
					async_yield_until_done_attributed(&texture->available, true, _yield_for_texture_cache);
					texture_cache_block_end(bitmap->tag_index);
				}
				else if (priority > texture->priority)
				{
					texture->priority = priority;
					async_task_change_priority(texture->request_index, priority);
				}
			}

			if (async_test_completion_flag((void *)&texture->available))
			{
				result = &texture->hardware_format;
			}
		}
	}

	return result;
}

static void texture_cache_block_begin(long tag_index)
{
	texture_cache_block_start_time = system_milliseconds();
}

static void texture_cache_block_end(long tag_index)
{
	long elapsed_milliseconds = system_milliseconds() - texture_cache_block_start_time;

	if (elapsed_milliseconds > k_texture_cache_blocked_report_threshold_milliseconds && texture_cache_print_blocks)
	{
		console_printf(
			"%x%x] blocked on %s %dms",
			(game_time_get() & 0xF0) >> 4,
			game_time_get() & 0xF,
			tag_name_strip_path(tag_get_name(tag_index)),
			elapsed_milliseconds);
	}
}

inline bool bitmap_has_texture_size(bitmap_data *bitmap, e_texture_size texture_size)
{
	bool result = true;

	if (bitmap->pixels_offset[texture_size] == NONE || bitmap->pixels_size[texture_size] == 0)
	{
		match_assert(THIS_FILE, 1114, texture_size!=_texture_size_standard);
		result = false;
	}
	else if (texture_size != _texture_size_standard && bitmap->pixels_size[texture_size] <= k_reduced_texture_minimum_pixels_size)
	{
		result = false;
	}

	return result;
}

bool texture_cache_bitmap_permanently_lock(bitmap_data *bitmap)
{
	bool locked = true;

	for (e_texture_size texture_size = k_texture_size_first; texture_size < k_texture_size_count; texture_size++)
	{
		if (bitmap_has_texture_size(bitmap, texture_size))
		{
			bool blocked;
			bool stabbed;

			get_specified_texture(bitmap, texture_size, true, true, false, _async_priority_blocking_render, &blocked, &stabbed);

			if (bitmap->cache_block_index[texture_size] != NONE)
			{
				texture_datum *texture = texture_get(bitmap->cache_block_index[texture_size]);

				texture->flags.set(_texture_datum_permanently_locked_bit, true);
			}
			else
			{
				locked = false;
			}
		}
	}

	return locked;
}

bool texture_cache_predict(bitmap_data *bitmap)
{
	bool result = false;

	if (xbox_texture_cache_globals.predicted_textures->valid)
	{
		if (bitmap->cache_block_index[_texture_size_standard] != NONE)
		{
			texture_datum *texture = texture_get(bitmap->cache_block_index[_texture_size_standard]);

			lruv_block_touch(xbox_texture_cache_globals.standard_cache, bitmap->cache_block_index[_texture_size_standard]);

			if (texture->available)
			{
				result = true;
			}
		}
		else
		{
#ifdef DEBUG
			bool found = false;
			c_data_iterator<s_texture_predict_datum> iterator;

			iterator.begin(xbox_texture_cache_globals.predicted_textures);

			while (iterator.next())
			{
				if (bitmap == iterator.m_datum->bitmap)
				{
					match_assert(THIS_FILE, 1326, !found);
					found = true;
				}
			}

			match_assert(THIS_FILE, 1331, found==TEST_BIT(bitmap->flags, _bitmap_predicted_bit));
#endif

			if (!TEST_BIT(bitmap->flags, _bitmap_predicted_bit))
			{
				long datum_index = datum_new(xbox_texture_cache_globals.predicted_textures);

				if (datum_index != NONE)
				{
					s_texture_predict_datum *predict_datum = texture_predict_datum_get(datum_index);

					predict_datum->bitmap = bitmap;
					SET_BIT(bitmap->flags, _bitmap_predicted_bit, true);
				}
				else
				{
					static unsigned long next_error_time = 0;

					if (system_milliseconds() > next_error_time)
					{
						error(_error_silent, "failed to predict texture (out of space)");
						next_error_time = system_milliseconds() + k_texture_cache_predict_error_interval_milliseconds;
					}
				}
			}
		}
	}

	return result;
}

void *_texture_cache_bitmap_get_hardware_format(bitmap_data *bitmap, long flags, real lod_bias)
{
	void *hardware_format = NULL;

	_mm_prefetch((char const *)&bitmap->flags, _MM_HINT_T0);
	_mm_prefetch((char const *)&bitmap->cache_block_index[_texture_size_standard], _MM_HINT_T0);
	_mm_prefetch((char const *)&bitmap->cache_block_index[_texture_size_medium], _MM_HINT_T0);
	_mm_prefetch((char const *)&bitmap->cache_block_index[_texture_size_low], _MM_HINT_T0);
	_mm_prefetch((char const *)bitmap->hardware_format, _MM_HINT_T0);

	if (g_texture_cache_allow_fast_path)
	{
		c_profile_section_scoped profile(&profile_section_texture_cache_fast_path);

		hardware_format = _texture_cache_bitmap_get_hardware_format_fast_path(bitmap, flags, lod_bias);
	}

	if (!hardware_format)
	{
		c_profile_section_scoped profile(&profile_section_texture_cache_slow_path);

		hardware_format = _texture_cache_bitmap_get_hardware_format_slow_path(bitmap, flags, lod_bias);
	}

	return hardware_format;
}

static __forceinline bool bitmap_is_game_texture(e_bitmap_cache_usage usage)
{
	bool result = false;

	switch (usage)
	{
	case _bitmap_cache_usage_environment:
	case _bitmap_cache_usage_environment_bump:
	case _bitmap_cache_usage_environment_lightmap:
	case _bitmap_cache_usage_scenery:
	case _bitmap_cache_usage_scenery_bump:
	case _bitmap_cache_usage_weapon:
	case _bitmap_cache_usage_weapon_bump:
	case _bitmap_cache_usage_vehicle:
	case _bitmap_cache_usage_vehicle_bump:
	case _bitmap_cache_usage_biped:
	case _bitmap_cache_usage_biped_bump:
	case _bitmap_cache_usage_sky:
	case _bitmap_cache_usage_first_person:
		result = true;
		break;
	}

	return result;
}

static void *_texture_cache_bitmap_get_hardware_format_fast_path(bitmap_data *bitmap, long flags, real lod_bias)
{
	void *hardware_format = NULL;
	real lod = compute_adjusted_lod(bitmap, lod_bias);
	bool high_resolution_only = TEST_BIT(flags, _texture_cache_high_resolution_only_bit);

	if (high_resolution_only)
	{
		lod = 0.0f;
	}

	if (!TEST_BIT(bitmap->flags, _bitmap_cached_bit))
	{
		hardware_format = bitmap->hardware_format;
	}
	else if (xbox_texture_cache_globals.game_texture_disabled && bitmap_is_game_texture(bitmap->usage))
	{
		hardware_format = high_resolution_only ? NULL : bitmap_get_low_detail_format(bitmap);
	}
	else if (bitmap->low_detail_lod > lod)
	{
		e_texture_size texture_size = _texture_size_standard;

		if (lod >= k_texture_size_low_mipmap_offset)
		{
			texture_size = _texture_size_low;
		}
		else if (lod >= k_texture_size_medium_mipmap_offset)
		{
			texture_size = _texture_size_medium;
		}

		if (bitmap->cache_block_index[texture_size] != NONE)
		{
			texture_datum *texture = texture_get(bitmap->cache_block_index[texture_size]);

			lruv_block_touch(xbox_texture_cache_globals.standard_cache, bitmap->cache_block_index[texture_size]);

			if (texture->available)
			{
				hardware_format = &texture->hardware_format;

				if (texture_size == _texture_size_standard)
				{
					bitmap->hardware_format_lruv_age = g_texture_cache_lruv_age + k_texture_cache_fast_path_frame_count;
					bitmap->hardware_format = &texture->hardware_format;
				}
			}
		}
	}

	if (bitmap->hardware_format_lruv_age >= g_texture_cache_lruv_age && bitmap->hardware_format)
	{
		hardware_format = bitmap->hardware_format;
	}

	return hardware_format;
}

static D3DBaseTexture *bitmap_get_low_detail_format(bitmap_data *bitmap)
{
	D3DBaseTexture *result = NULL;
	bool available = false;

	if (xbox_texture_cache_globals.low_detail_cache_available && (bitmap->low_detail_format.initialized || bitmap->low_detail_format.pixels_size > 0))
	{
		available = true;
	}

	if (available)
	{
		match_assert(THIS_FILE, 965, sizeof(D3DBaseTexture) == sizeof(bitmap->low_detail_format));

		result = (D3DBaseTexture *)&bitmap->low_detail_format;

		if (!low_detail_format_is_d3d(&bitmap->low_detail_format))
		{
			match_assert(THIS_FILE, 1031, bitmap->low_detail_format.width <= k_low_detail_texture_max_size);
			match_assert(THIS_FILE, 1032, bitmap->low_detail_format.height <= k_low_detail_texture_max_size);
			match_assert(THIS_FILE, 1033, bitmap->low_detail_format.depth <= k_low_detail_texture_max_size);
			match_assert(THIS_FILE, 1034, bitmap->low_detail_format.format >= 0);
			match_assert(THIS_FILE, 1035, bitmap->low_detail_format.initialized == 0);

			texture_cache_initialize_low_detail_hardware_format(bitmap);
			match_assert(THIS_FILE, 1039, (result->Common & D3DCOMMON_TYPE_TEXTURE) > 0);
		}
	}

	return result;
}

static void texture_cache_initialize_low_detail_hardware_format(bitmap_data *bitmap)
{
	char *base_address = (char *)xbox_texture_cache_globals.low_detail_cache_base_address + bitmap->low_detail_format.pixels_offset;
	D3DBaseTexture *texture = (D3DBaseTexture *)&bitmap->low_detail_format;
	unsigned long low_detail_format = rasterizer_bitmap_format_to_hardware_format(bitmap->low_detail_format.format, bitmap->flags, false);
	long max_mipmap_count = rasterizer_xbox_bitmap_get_low_detail_max_mipmap_count(bitmap);
	long low_detail_width = bitmap->low_detail_format.width;
	long low_detail_height = bitmap->low_detail_format.height;
	long low_detail_depth = bitmap->low_detail_format.depth;

	match_assert(THIS_FILE, 963, texture);
	match_assert(THIS_FILE, 903, bitmap);
	match_assert(THIS_FILE, 965, base_address);

	/* This overwrites the description of the texture, which was read above. */
	texture->Data = 0;
	texture->Lock = 0;
	texture->Common = D3DCOMMON_TYPE_TEXTURE | 1;

	match_assert(THIS_FILE, 977, !TEST_BIT(bitmap->flags, _bitmap_linear_bit));

	texture->Format = 0;
	texture->Format |= D3DFORMAT_DMACHANNEL_A;
	texture->Format |= D3DFORMAT_BORDERSOURCE_COLOR;
	if (bitmap->type == _bitmap_type_cube_map)
	{
		texture->Format |= D3DFORMAT_CUBEMAP;
	}
	texture->Format |= (bitmap->type == _bitmap_type_3d ? 3 : 2) << D3DFORMAT_DIMENSION_SHIFT;
	texture->Format |= low_detail_format << D3DFORMAT_FORMAT_SHIFT;
	texture->Format |= (max_mipmap_count + 1) << D3DFORMAT_MIPMAP_SHIFT;
	texture->Format |= floor_log2(low_detail_width) << D3DFORMAT_USIZE_SHIFT;
	texture->Format |= floor_log2(low_detail_height) << D3DFORMAT_VSIZE_SHIFT;
	texture->Format |= floor_log2(low_detail_depth) << D3DFORMAT_PSIZE_SHIFT;
	texture->Size = 0;

	match_assert(THIS_FILE, 999, (((long) base_address) % D3DTEXTURE_ALIGNMENT) == 0);

	IDirect3DBaseTexture8_Register(texture, base_address);
}

static real compute_adjusted_lod(bitmap_data *bitmap, real lod_bias)
{
	real lod = lod_bias;

	if (texture_cache_debug_options.lod_bias)
	{
		lod += bitmap->lod_bias * 0.01f;
		lod += xbox_texture_cache_globals.lod_bias;
	}

	return lod;
}

static void *_texture_cache_bitmap_get_hardware_format_slow_path(bitmap_data *bitmap, long flags, real lod_bias)
{
	bool block = TEST_BIT(flags, _texture_cache_block_bit);
	bool load = TEST_BIT(flags, _texture_cache_load_bit);
	bool high_resolution_only = TEST_BIT(flags, _texture_cache_high_resolution_only_bit);
	void *hardware_format = NULL;
	real lod = compute_adjusted_lod(bitmap, lod_bias);
	bool request_only = false;
	bool stabbed = false;
	bool blocked = false;

	if (texture_cache_debug_options.display_mipmap_bias
		&& !high_resolution_only
		&& bitmap->type == _bitmap_type_2d
		&& TEST_BIT(bitmap->flags, _bitmap_cached_bit)
		&& (bitmap->format == _bitmap_format_dxt1 || bitmap->format == _bitmap_format_dxt3 || bitmap->format == _bitmap_format_dxt5))
	{
		long bias_index = real_to_long_round(lod_bias * 2.0f);

		bias_index = PIN(bias_index, 0, NUMBEROF(xbox_texture_cache_globals.mipmap_bias_bitmaps) - 1);

		if (xbox_texture_cache_globals.mipmap_bias_bitmaps[bias_index])
		{
			bitmap = xbox_texture_cache_globals.mipmap_bias_bitmaps[bias_index];
		}
	}

	if (texture_cache_debug_options.force_high_detail)
	{
		lod = 0.0f;
	}

	if (texture_cache_debug_options.force_medium_detail)
	{
		lod = texture_size_get_mipmap_offset(_texture_size_medium);
	}

	match_assert(THIS_FILE, 1545, lod>=0.f && lod<10.f);
	match_assert(THIS_FILE, 1548, load || !block);

	if (!TEST_BIT(bitmap->flags, _bitmap_cached_bit))
	{
		hardware_format = bitmap->hardware_format;
	}
	else
	{
		match_assert(THIS_FILE, 1558, xbox_texture_cache_globals.standard_cache_base_address != NULL);

		if (!high_resolution_only)
		{
			hardware_format = bitmap_get_low_detail_format(bitmap);

			if (xbox_texture_cache_globals.blocking_frame_count > 0)
			{
				if (xbox_texture_cache_globals.blocking_type == _texture_cache_block_type_all)
				{
					request_only = true;
				}
				else if (xbox_texture_cache_globals.blocking_type == _texture_cache_block_type_lightmaps
					&& bitmap->usage == _bitmap_cache_usage_environment_lightmap)
				{
					request_only = true;
				}
			}

			if (request_only)
			{
				block = xbox_texture_cache_globals.blocking_frame_count == 1;
			}
			else if (hardware_format && !TEST_BIT(bitmap->flags, _bitmap_prefer_stutter_bit))
			{
				block = false;
			}
		}

		if (xbox_texture_cache_globals.blocking_frame_count > 0 &&
			xbox_texture_cache_globals.blocking_type == _texture_cache_block_type_screenshot)
		{
			load = true;
			block = true;
		}

		{
			bool low_detail_only = false;

			if (xbox_texture_cache_globals.game_texture_disabled && bitmap_is_game_texture(bitmap->usage))
			{
				low_detail_only = true;
			}

			low_detail_only = low_detail_only || texture_cache_debug_options.force_low_detail;
			low_detail_only = low_detail_only || lod_bias >= bitmap->low_detail_lod;

			if (low_detail_only && hardware_format)
			{
				/* the low detail texture is all that is needed */
			}
			else
			{
				e_texture_size texture_size = high_resolution_only ? _texture_size_standard : compute_ideal_texture_size(bitmap, lod);
				e_async_priority priority = _async_priority_important_non_blocking;

				if (request_only)
				{
					priority = _async_priority_important_non_blocking;
				}
				else if (block)
				{
					priority = _async_priority_blocking_render;
				}
				else if (TEST_BIT(flags, _texture_cache_important_bit))
				{
					priority = _async_priority_very_important_non_blocking;
				}
				else if (TEST_BIT(flags, _texture_cache_predicted_bit))
				{
					priority = _async_priority_predicted;
				}

				D3DBaseTexture *specified_texture = get_specified_texture(bitmap, texture_size, block, load, request_only, priority, &blocked, &stabbed);

				if (specified_texture)
				{
					hardware_format = specified_texture;
				}
				else if (high_resolution_only)
				{
					/* nothing else will do */
				}
				else
				{
					load = false;

					for (e_texture_size other_texture_size = k_texture_size_first; other_texture_size < k_texture_size_count; other_texture_size++)
					{
						D3DBaseTexture *other_texture = get_specified_texture(bitmap, other_texture_size, false, false, false, _async_priority_important_non_blocking, &blocked, &stabbed);

						if (other_texture)
						{
							hardware_format = other_texture;
							block = false;
						}
					}

					if (block && !hardware_format)
					{
						stabbed = true;
						match_assert(THIS_FILE, 1561, !high_resolution_only);
						hardware_format = rasterizer_get_default_bitmap_hardware_format(bitmap);
						match_assert(THIS_FILE, 1691, hardware_format);
					}
				}
			}
		}
	}

	if (stabbed)
	{
		texture_cache_report_stab(bitmap);
	}

	if (blocked)
	{
		texture_cache_report_block(bitmap, flags, lod_bias);
	}

	if (!(texture_cache_debug_options.status && hardware_format))
	{
		return hardware_format;
	}

	if (hardware_format == bitmap_get_low_detail_format(bitmap))
	{
		texture_cache_status_lines[_texture_cache_status_low_detail].text.print("low detail= %s", tag_name_strip_path(tag_get_name(bitmap->tag_index)));
	}

	return hardware_format;
}

static void texture_cache_report_stab(bitmap_data *bitmap)
{
	xbox_texture_cache_globals.stabbed = true;

	if (texture_cache_debug_options.status)
	{
		texture_cache_status_lines[_texture_cache_status_stab].text.print("stab= %s %d", tag_name_strip_path(tag_get_name(bitmap->tag_index)), game_time_get());
	}
}

static void texture_cache_report_block(bitmap_data *bitmap, long flags, real lod_bias)
{
	if (texture_cache_debug_options.status)
	{
		texture_cache_status_lines[_texture_cache_status_block].text.print("block = %s", tag_name_strip_path(tag_get_name(bitmap->tag_index)));
	}

	if (texture_cache_debug_options.block_warning)
	{
		error(
			_error_silent,
			"block lod %f high= %s texture %s",
			lod_bias,
			TEST_BIT(flags, _texture_cache_high_resolution_only_bit) ? "true" : "false",
			tag_name_strip_path(tag_get_name(bitmap->tag_index)));
	}
}

static e_texture_size compute_ideal_texture_size(bitmap_data *bitmap, real lod)
{
	e_texture_size result = _texture_size_standard;

	for (e_texture_size texture_size = k_texture_size_first; texture_size < k_texture_size_count; texture_size++)
	{
		if (bitmap_has_texture_size(bitmap, texture_size))
		{
			if (texture_size_get_mipmap_offset(texture_size) > lod)
			{
				break;
			}

			result = texture_size;
		}
	}

	return result;
}

void texture_cache_test_malloc(void)
{
	void *buffer = texture_cache_malloc(0x100000, _texture_cache_allocation_most_reliable, THIS_FILE, 1723, NULL, NULL, NULL);

	if (buffer)
	{
		console_printf("allocated buffer");
		texture_cache_free(buffer, THIS_FILE, 1728);
	}
	else
	{
		console_printf("failed to allocate buffer");
	}
}

void texture_cache_flush(void)
{
	texture_cache_terminate_stolen_blocks();
	match_assert(THIS_FILE, 1745, !xbox_texture_cache_globals.stolen_memory);

	IDirect3DDevice8_KickPushBuffer(global_d3d_device);
	IDirect3DDevice8_IsBusy(global_d3d_device);
	lruv_flush(xbox_texture_cache_globals.standard_cache);

	if (xbox_texture_cache_globals.predicted_textures->valid)
	{
		c_data_iterator<s_texture_predict_datum> iterator;

		iterator.begin(xbox_texture_cache_globals.predicted_textures);

		while (iterator.next())
		{
			s_texture_predict_datum *predict_datum = iterator.get_datum();

			match_assert(THIS_FILE, 1764, predict_datum->bitmap!=NULL);
			match_assert(THIS_FILE, 1765, TEST_BIT(predict_datum->bitmap->flags, _bitmap_predicted_bit));
			SET_BIT(predict_datum->bitmap->flags, _bitmap_predicted_bit, false);
			datum_delete(xbox_texture_cache_globals.predicted_textures, iterator.get_index());
		}
	}
}

static void texture_cache_terminate_stolen_blocks(void)
{
	while (xbox_texture_cache_globals.stolen_blocks)
	{
		s_stolen_block_info *current = xbox_texture_cache_globals.stolen_blocks;

		if (!current->termination_proc)
		{
			error(_error_silent, "block index %x", current->cache_block_index);
			error(_error_silent, "block index %x", current->signature);
			error(_error_silent, "block index %x", current->user_address);
			error(_error_silent, "block index %x", current->size);
			error(_error_silent, "block index %x", current->user_data);
#ifdef DEBUG
			error(_error_silent, "block index %s", current->file);
			error(_error_silent, "block index %d", current->line);
			error(_error_silent, "block index %x", current->magic_number);
#endif
		}

		match_assert(THIS_FILE, 560, current->termination_proc != NULL);
		current->termination_proc(current->user_address, current->user_data);
		match_vassert(THIS_FILE, 563, current != xbox_texture_cache_globals.stolen_blocks, "texture cache terminate proc failed to delete its block");
	}
}

static unsigned char texture_cache_usage_block_proc(long block_index)
{
	texture_datum *texture = texture_get(block_index);
	unsigned char usage = 0;

	if (texture->flags.test(_texture_datum_stolen_bit))
	{
		usage |= FLAG(_texture_cache_page_usage_stolen_bit);
	}
	else if (texture->texture_size != _texture_size_standard)
	{
		usage |= FLAG(_texture_cache_page_usage_reduced_size_bit);
	}

	return usage;
}

static bool texture_cache_locked_block_proc(long block_index)
{
	texture_datum *texture = texture_get(block_index);
	bool permanently_locked = texture->flags.test(_texture_datum_permanently_locked_bit);
	bool locked;

	if (texture->flags.test(_texture_datum_stolen_bit))
	{
		locked = true;
	}
	else if (permanently_locked && !xbox_texture_cache_globals.closing)
	{
		locked = true;
	}
	else if (texture->request_index == INVALID_ASYNC_TASK_ID)
	{
		locked = false;
	}
	else
	{
		locked = !texture->available || IDirect3DBaseTexture8_IsBusy(&texture->hardware_format);
	}

	return locked;
}

static void texture_cache_delete_block_proc(long block_index)
{
	texture_datum *texture = texture_get(block_index);

	match_vassert(THIS_FILE, 1832, !texture->flags.test(_texture_datum_stolen_bit), "attempted to delete a stolen block");

	if (texture->texture_bitmap)
	{
		while (texture_cache_locked_block_proc(block_index))
		{
			async_idle();

			if (texture->available)
			{
				IDirect3DBaseTexture8_BlockUntilNotBusy(&texture->hardware_format);
			}
		}

		match_assert(THIS_FILE, 1849, texture->texture_bitmap->cache_block_index[texture->texture_size]==block_index);
		texture->texture_bitmap->cache_block_index[texture->texture_size] = NONE;
		texture->texture_bitmap->cache_base_address[texture->texture_size] = NULL;

		if (texture->texture_size == _texture_size_standard)
		{
			texture->texture_bitmap->base_address = NULL;
			texture->texture_bitmap->hardware_format = NULL;
			texture->texture_bitmap->hardware_format_lruv_age = 0;
		}
	}

	datum_delete(xbox_texture_cache_globals.textures, block_index);
}

#ifdef DEBUG
static void texture_cache_verify_stolen_blocks(void)
{
#ifdef DEBUG
	static long x_magic_number = 0;
#endif

	s_stolen_block_info *current = xbox_texture_cache_globals.stolen_blocks;
	unsigned long base_address = (unsigned long)xbox_texture_cache_globals.standard_cache_base_address;
	unsigned long base_address_count = lruv_get_page_count(xbox_texture_cache_globals.standard_cache) * k_texture_cache_page_size;

	/* Every walk over the list has its own number, which finds loops. Zero is for new blocks. */
#ifdef DEBUG
	if (++x_magic_number == 0)
	{
		x_magic_number = 1;
	}
#endif

	while (current)
	{
		unsigned long address_start = (unsigned long)current->user_address;
		unsigned long address_end = address_start + current->size;
		unsigned long expected_signature = (unsigned long)current->user_address ^ k_stolen_block_signature;

		match_assert(THIS_FILE, 1970, current->magic_number != x_magic_number);
		match_assert(THIS_FILE, 1971, current->signature == expected_signature);
		match_assert(THIS_FILE, 1972, address_start >= base_address);
		match_assert(THIS_FILE, 1973, address_end < (base_address + base_address_count));

#ifdef DEBUG
		current->magic_number = x_magic_number;
#endif

		if (current->next)
		{
			match_assert(THIS_FILE, 1979, current->next->prev == current);
		}

		if (!current->prev)
		{
			match_assert(THIS_FILE, 1984, current == xbox_texture_cache_globals.stolen_blocks);
		}
		else
		{
			match_assert(THIS_FILE, 1988, current->prev->next == current);
		}

		current = current->next;
	}
}
#endif

void *texture_cache_malloc(long size, e_texture_cache_allocation allocation_speed, char const *source_file, long source_line, void *user_data, void (*idle_proc)(void *, void *), void (*termination_proc)(void *, void *))
{
	c_stop_watch stop_watch;
	real max_time = 0.0f;
	long max_idle_frames = 0;
	long min_age = k_texture_cache_locked_age;
	void *result = NULL;

	match_assert(THIS_FILE, 2015, size>=0 && size<=k_texture_cache_allocation_maximum_size);

	switch (allocation_speed)
	{
	case _texture_cache_allocation_more_reliable:
		max_idle_frames = 30;
		max_time = 0.1f;
		min_age = k_texture_cache_blocking_minimum_age;
		break;

	case _texture_cache_allocation_most_reliable:
		max_idle_frames = 90;
		max_time = 1.0f;
		min_age = k_texture_cache_blocking_minimum_age;
		break;
	}

	if (size > 0 && lruv_get_page_count(xbox_texture_cache_globals.standard_cache) > 0)
	{
		long idle_frames = 0;
		bool done = false;

		while (!done)
		{
			result = texture_cache_malloc_internal(size, min_age, source_file, source_line, user_data, idle_proc, termination_proc);

			if (result)
			{
				done = true;
			}
			else if (idle_frames < max_idle_frames)
			{
				idle_frames++;
				texture_cache_idle();
			}
			else if (stop_watch.total_elapsed_time_in_seconds() < max_time)
			{
				IDirect3DDevice8_KickPushBuffer(global_d3d_device);
				IDirect3DDevice8_IsBusy(global_d3d_device);
				SwitchToThread();
			}
			else
			{
				done = true;
			}
		}
	}

	texture_cache_verify_stolen_blocks();

	return result;
}

static void *texture_cache_malloc_internal(long size, long min_age, char const *file, long line, void *user_data, void (*idle_proc)(void *, void *), void (*termination_proc)(void *, void *))
{
	long alignment = k_physical_memory_page_size;
	void *result = NULL;
	long minimum_age = 1; /* the caller's is not used */
	long actual_size = size + alignment + sizeof(s_stolen_block_info) + k_physical_memory_page_size - 1;
	long cache_block_index = lruv_block_new(xbox_texture_cache_globals.standard_cache, actual_size, minimum_age);

	if (cache_block_index != NONE)
	{
		unsigned long block_address = (unsigned long)xbox_texture_cache_globals.standard_cache_base_address + lruv_block_get_address(xbox_texture_cache_globals.standard_cache, cache_block_index);
		unsigned long user_address = (block_address + sizeof(s_stolen_block_info) + alignment - 1) & ~(alignment - 1);
		unsigned long header_address = user_address - sizeof(s_stolen_block_info);
		s_stolen_block_info *header_pointer = (s_stolen_block_info *)header_address;
		long new_texture_index = datum_new_at_index(xbox_texture_cache_globals.textures, cache_block_index);
		texture_datum *texture = texture_get(new_texture_index);

		match_assert(THIS_FILE, 1910, new_texture_index == cache_block_index);

		header_pointer->cache_block_index = cache_block_index;
		header_pointer->signature = user_address ^ k_stolen_block_signature;
		header_pointer->user_address = (void *)user_address;
		header_pointer->size = size;
		header_pointer->idle_proc = idle_proc;
		header_pointer->termination_proc = termination_proc;
		header_pointer->user_data = user_data;
#ifdef DEBUG
		header_pointer->file = file;
		header_pointer->line = line;
		header_pointer->magic_number = 0;
#endif
		header_pointer->prev = NULL;
		header_pointer->next = xbox_texture_cache_globals.stolen_blocks;

		if (header_pointer->next)
		{
			match_assert(THIS_FILE, 1932, header_pointer->next->prev == NULL);
			header_pointer->next->prev = header_pointer;
		}

		xbox_texture_cache_globals.stolen_blocks = header_pointer;
		XPhysicalProtect(header_pointer->user_address, header_pointer->size, PAGE_READWRITE);
		result = (void *)user_address;

		datum_clear(texture, sizeof(texture_datum));
		texture->flags.set(_texture_datum_stolen_bit, true);
	}

	return result;
}

static bool stolen_block_header_in_list(s_stolen_block_info const *header)
{
	bool found = false;

	for (s_stolen_block_info const *current = xbox_texture_cache_globals.stolen_blocks; current; current = current->next)
	{
		if (current == header)
		{
			found = true;
			break;
		}
	}

	return found;
}

void texture_cache_free(void *pointer, char const *source_file, long source_line)
{
	s_stolen_block_info *header = (s_stolen_block_info *)pointer - 1;
	unsigned long signature = (unsigned long)pointer ^ k_stolen_block_signature;

	match_assert(THIS_FILE, 2108, stolen_block_header_in_list(header));
	match_assert(THIS_FILE, 2109, signature == header->signature);
	match_assert(THIS_FILE, 2110, header->user_address == pointer);

	{
		texture_datum *texture = texture_get(header->cache_block_index);

		match_assert(THIS_FILE, 2115, texture->flags.test(_texture_datum_stolen_bit));
		match_assert(THIS_FILE, 2116, texture->texture_bitmap == NULL);

		XPhysicalProtect(header->user_address, header->size, PAGE_READWRITE | PAGE_WRITECOMBINE);
		texture->flags.set(_texture_datum_stolen_bit, false);
		header->signature = 0;

		s_stolen_block_info *prev = header->prev;
		s_stolen_block_info *next = header->next;

		if (next)
		{
			next->prev = prev;
		}

		if (prev)
		{
			prev->next = next;
		}
		else
		{
			xbox_texture_cache_globals.stolen_blocks = next;
		}
	}

	lruv_block_delete(xbox_texture_cache_globals.standard_cache, header->cache_block_index);
	texture_cache_verify_stolen_blocks();
}

static bool texture_cache_start_loading_bitmap(bitmap_data *bitmap, e_texture_size texture_size, bool block, bool request_only, e_async_priority priority)
{
	bool loading_texture = false;
	bool important = block || request_only;
	long minimum_age = important ? k_texture_cache_blocking_minimum_age : k_texture_cache_locked_age;
	long size = bitmap->pixels_size[texture_size];
	long cache_block_index = lruv_block_new(xbox_texture_cache_globals.standard_cache, size, minimum_age);

	if (block && !request_only)
	{
		match_assert(THIS_FILE, 2175, priority == _async_priority_blocking_render);
		priority = _async_priority_blocking_render;
	}
	else
	{
		match_assert(THIS_FILE, 2180, priority <= _async_priority_very_important_non_blocking);
	}

	if (cache_block_index != NONE)
	{
		char *base_address = (char *)xbox_texture_cache_globals.standard_cache_base_address + lruv_block_get_address(xbox_texture_cache_globals.standard_cache, cache_block_index);
		long l_base_address = (long)base_address;
		long l_start = (long)xbox_texture_cache_globals.standard_cache_base_address;
		long l_end = l_start + lruv_get_page_count(xbox_texture_cache_globals.standard_cache) * k_texture_cache_page_size;

		match_assert(THIS_FILE, 2192, xbox_texture_cache_globals.standard_cache_base_address != NULL);
		match_assert(THIS_FILE, 2193, l_base_address >= l_start);
		match_assert(THIS_FILE, 2194, (l_base_address + cache_file_round_up_read_size(bitmap->pixels_size[texture_size])) <= l_end);
		match_assert(THIS_FILE, 2195, physical_memory_range_writable(base_address, bitmap->pixels_size[texture_size]));

		long new_texture_index = datum_new_at_index(xbox_texture_cache_globals.textures, cache_block_index);
		texture_datum *texture = texture_get(cache_block_index);

		texture->available = false;
		texture->flags.set(_texture_datum_stolen_bit, false);
		texture->texture_size = texture_size;
		texture->texture_bitmap = bitmap;
		csmemset(&texture->hardware_format, 0, sizeof(texture->hardware_format));

		match_assert(THIS_FILE, 2210, new_texture_index==cache_block_index);

		bitmap->cache_block_index[texture_size] = cache_block_index;
		bitmap->cache_base_address[texture_size] = base_address;

		if (texture_size == _texture_size_standard)
		{
			bitmap->base_address = base_address;
		}

		texture_cache_initialize_hardware_format(bitmap, texture_size, &texture->hardware_format);
		texture->request_index = cache_file_read(
			bitmap->tag_index,
			bitmap->pixels_offset[texture_size],
			cache_file_round_up_read_size(bitmap->pixels_size[texture_size]),
			base_address,
			&texture->available,
			_async_category_cache_file_texture,
			priority);
		texture->priority = priority;
		xbox_texture_cache_globals.loaded_texture_count++;
		loading_texture = true;
	}

	return loading_texture;
}

static void texture_cache_initialize_hardware_format(bitmap_data *bitmap, e_texture_size texture_size, D3DBaseTexture *texture)
{
	match_assert(THIS_FILE, 2241, bitmap);
	match_assert(THIS_FILE, 2242, texture);

	texture->Data = 0;
	texture->Lock = 0;
	texture->Common = D3DCOMMON_TYPE_TEXTURE | 1;

	if (TEST_BIT(bitmap->flags, _bitmap_linear_bit))
	{
		texture->Format = D3DFORMAT_DMACHANNEL_A |
			D3DFORMAT_BORDERSOURCE_COLOR |
			(2 << D3DFORMAT_DIMENSION_SHIFT) |
			(rasterizer_bitmap_format_to_hardware_format(bitmap->format, bitmap->flags, true) << D3DFORMAT_FORMAT_SHIFT) |
			(1 << D3DFORMAT_MIPMAP_SHIFT);
		texture->Size = (bitmap->width - 1) |
			((bitmap->height - 1) << D3DSIZE_HEIGHT_SHIFT) |
			(((bitmap_mipmap_get_row_pitch(bitmap, 0) - 1) / D3DTEXTURE_PITCH_ALIGNMENT) << D3DSIZE_PITCH_SHIFT);
	}
	else
	{
		long mipmap_offset = (long)texture_size_get_mipmap_offset(texture_size);
		long mipmap_count = bitmap->mipmap_count - mipmap_offset;
		long width = bitmap->width >> mipmap_offset;
		long height = bitmap->height >> mipmap_offset;
		long depth = bitmap->depth >> mipmap_offset;
		long max_mipmap_count = rasterizer_xbox_bitmap_size_get_max_mipmap_count((short)width, (short)height, (short)depth, bitmap->format, false, (short)mipmap_count);

		texture->Format = D3DFORMAT_DMACHANNEL_A |
			D3DFORMAT_BORDERSOURCE_COLOR |
			(bitmap->type == _bitmap_type_cube_map ? D3DFORMAT_CUBEMAP : 0) |
			((bitmap->type == _bitmap_type_3d ? 3 : 2) << D3DFORMAT_DIMENSION_SHIFT) |
			(rasterizer_bitmap_format_to_hardware_format(bitmap->format, bitmap->flags, false) << D3DFORMAT_FORMAT_SHIFT) |
			((max_mipmap_count + 1) << D3DFORMAT_MIPMAP_SHIFT) |
			(floor_log2(width) << D3DFORMAT_USIZE_SHIFT) |
			(floor_log2(height) << D3DFORMAT_VSIZE_SHIFT) |
			(floor_log2(depth) << D3DFORMAT_PSIZE_SHIFT);
		texture->Size = 0;
	}

	IDirect3DBaseTexture8_Register(texture, bitmap->cache_base_address[texture_size]);
}

long texture_cache_compute_savings(void)
{
	c_data_iterator<texture_datum> iterator;
	long result = 0;

	if (!xbox_texture_cache_globals.textures->valid)
	{
		/* Nothing is loaded, so nothing is saved. */
	}
	else
	{
		iterator.begin(xbox_texture_cache_globals.textures);

		while (iterator.next())
		{
			texture_datum *texture = iterator.m_datum;
			bitmap_data *bitmap = texture->texture_bitmap;

			if (texture->texture_size != _texture_size_standard)
			{
				/* This subtracts the index of the size, not the number of bytes. */
				result -= texture->texture_size;

				if (bitmap->cache_block_index[_texture_size_standard] == NONE)
				{
					e_texture_size smallest = _texture_size_standard;

					for (e_texture_size texture_size = k_texture_size_first; texture_size < k_texture_size_count; texture_size++)
					{
						if (bitmap->cache_block_index[texture_size] != NONE)
						{
							smallest = texture_size;
						}
					}

					match_assert(THIS_FILE, 2390, smallest != _texture_size_standard);

					if (smallest == texture->texture_size)
					{
						result += bitmap->pixels_size[_texture_size_standard];
					}
				}
			}
		}
	}

	return result;
}

void texture_cache_list_print_string(char *buffer, long buffer_size, long block_index)
{
	texture_datum *texture = texture_get(block_index);
	/* an original bug: a stolen block has no bitmap, so the list crashes when it shows one */
	char const *name = tag_get_name(texture->texture_bitmap->tag_index);
	long mip_level = (long)texture_size_get_mipmap_offset(texture->texture_size);

	if (!name)
	{
		name = "<unknown>";
	}

	csnzprintf(buffer, buffer_size, "m%d %s %s", mip_level, tag_name_strip_path(name), name);
}

void texture_cache_debug_render(void)
{
	if (rasterizer_debug_options.debug_bitmap)
	{
		bitmap_data *bitmap = rasterizer_debug_options.debug_bitmap;
		rectangle2d bounds;

		bounds.x0 = 450;
		bounds.x1 = 550;
		bounds.y0 = 100;
		bounds.y1 = 200;
		draw_bitmap_in_rect_halo1(bitmap, &bounds, NULL, NULL, 0xFFFFFFFF, NULL, false);

		if (!texture_cache_debug_options.force_low_detail && bitmap_get_low_detail_format(bitmap))
		{
			texture_cache_debug_options.force_low_detail = true;
			bounds.x0 = 450;
			bounds.x1 = 550;
			bounds.y0 = 300;
			bounds.y1 = 400;
			draw_bitmap_in_rect_halo1(bitmap, &bounds, NULL, NULL, 0xFFFFFFFF, NULL, false);
			texture_cache_debug_options.force_low_detail = false;
		}
	}

	if (texture_cache_debug_options.display_cache_graph)
	{
		lruv_render_page_usage(xbox_texture_cache_globals.standard_cache, "texture (pink=stolen red=norm purple=med) (green=inuse gray=unused)", texture_lruv_render_page_usage_callback, 2, 20);
	}

	if (texture_cache_debug_options.display_cache_list)
	{
		lruv_render_page_list(xbox_texture_cache_globals.standard_cache, "list", texture_cache_list_print_string);
	}
}

static real_rgb_color const *texture_lruv_render_page_usage_callback(long row, unsigned char page_usage)
{
	real_rgb_color const *color = NULL;

	if (row == 0)
	{
		color = global_real_rgb_grey;

		if (TEST_BIT(page_usage, _texture_cache_page_usage_stolen_bit))
		{
			color = global_real_rgb_pink;
		}
		else if (TEST_BIT(page_usage, _texture_cache_page_usage_reduced_size_bit))
		{
			color = global_real_rgb_purple;
		}
		else if (TEST_BIT(page_usage, _lruv_cache_page_usage_allocated_bit))
		{
			color = global_real_rgb_red;
		}
		else
		{
			color = global_real_rgb_grey;
		}
	}
	else if (row == 1)
	{
		if (TEST_BIT(page_usage, _lruv_cache_page_usage_allocated_bit))
		{
			if (TEST_BIT(page_usage, _lruv_cache_page_usage_used_this_frame_bit))
			{
				color = global_real_rgb_green;
			}
			else if (!TEST_BIT(page_usage, _lruv_cache_page_usage_old_bit))
			{
				color = global_real_rgb_blue;
			}
		}
	}

	return color;
}

static void texture_cache_idle_profiling(void)
{
	long page_count = lruv_get_page_count(xbox_texture_cache_globals.standard_cache);

	if ((texture_cache_debug_options.status || texture_cache_debug_options.usage) && page_count > 0)
	{
		long page_size = k_texture_cache_page_size;
		long locked_pages = lruv_get_locked_pages(xbox_texture_cache_globals.standard_cache, k_texture_cache_locked_age);
		real locked_fraction = (real)locked_pages / ((real)page_count);
		s_texture_cache_info info;

		texture_cache_compute_info(&info);

		texture_cache_status_lines[_texture_cache_status_size].text.print("size= %d (%.2f megs)", page_count, page_size * page_count / 1048576.0f);
		texture_cache_status_lines[_texture_cache_status_locked].text.print("locked= %d (%.2f%%)", locked_pages, locked_fraction);
		texture_cache_status_lines[_texture_cache_status_savings].text.print("savings= %.2f megs", texture_cache_compute_savings() / 1048576.0f);
		texture_cache_status_lines[_texture_cache_status_lod_bias].text.print("lod bias = %.2f", xbox_texture_cache_globals.lod_bias);
		texture_cache_status_lines[_texture_cache_status_efficiency].text.print("efficiency= %.2f", texture_cache_compute_efficiency());

		for (e_bitmap_cache_usage usage = _bitmap_cache_usage_default; usage < k_bitmap_cache_usage_count; usage++)
		{
			char const *usage_name = bitmap_cache_usage_get_string(usage);
			real megabytes = info.usage_sizes[usage] / 1048576.0f;

			texture_usage_status_lines[usage].text.print("%s = %.2f", usage_name, megabytes);
		}
	}
}

static void texture_cache_compute_info(s_texture_cache_info *info)
{
	csmemset(info, 0, sizeof(*info));

	if (xbox_texture_cache_globals.textures && xbox_texture_cache_globals.textures->valid)
	{
		c_data_iterator<texture_datum> iterator;
		iterator.begin(xbox_texture_cache_globals.textures);

		while (iterator.next())
		{
			texture_datum *texture = iterator.m_datum;
			bitmap_data *bitmap = texture->texture_bitmap;

			if (bitmap)
			{
				for (e_texture_size texture_size = k_texture_size_first; texture_size < k_texture_size_count; texture_size++)
				{
					if (bitmap->cache_block_index[texture_size] != NONE)
					{
						bool in_use = lruv_block_get_age(xbox_texture_cache_globals.standard_cache, bitmap->cache_block_index[texture_size]) < k_texture_cache_locked_age;

						if (in_use)
						{
							info->size += bitmap->pixels_size[texture_size];
							info->aligned_size += align_up(bitmap->pixels_size[texture_size], k_texture_cache_page_size_bits);

							if (bitmap->usage.in_range())
							{
								info->usage_sizes[bitmap->usage] += bitmap->pixels_size[texture_size];
							}
						}
					}
				}
			}
		}
	}
}

static real texture_cache_compute_efficiency(void)
{
	long used_size = 0;
	long aligned_size = 0;
	real result = 1.0f;

	if (xbox_texture_cache_globals.textures && xbox_texture_cache_globals.textures->valid)
	{
		c_data_iterator<texture_datum> iterator;
		iterator.begin(xbox_texture_cache_globals.textures);

		while (iterator.next())
		{
			texture_datum *texture = iterator.get_datum();

			if (texture->texture_bitmap)
			{
				long size = texture->texture_bitmap->pixels_size[texture->texture_size];

				used_size += size;
				aligned_size += align_up(size, k_texture_cache_page_size_bits);
			}
		}
	}

	if (aligned_size > 0)
	{
		result = (real)used_size / (real)aligned_size;
	}

	return result;
}

long texture_cache_get_locked_size(void)
{
	long page_size = k_texture_cache_page_size;
	long locked_pages = lruv_get_locked_pages(xbox_texture_cache_globals.standard_cache, k_texture_cache_locked_age);

	return page_size * locked_pages;
}
