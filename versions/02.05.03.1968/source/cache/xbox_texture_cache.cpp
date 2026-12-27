/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/physical_memory_map.h"
#include "cache/texture_cache.h"
#include "cache/xbox_texture_cache.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "game/game_time.h"
#include "interface/terminal.h"
#include "interface/user_interface_utilities.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_swizzle.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"

#include <stdio.h>
#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\cache\\xbox_texture_cache.cpp"

#define LOW_DETAIL_TEXTURE_MAX_SIZE 16

enum
{
	k_maximum_cached_textures = 2048,

	k_texture_cache_page_size_bits = 14,
	k_texture_cache_page_size = 1 << k_texture_cache_page_size_bits,
	k_texture_cache_maximum_page_count = 2048,

	/* Blocks used within this many frames are in use. */
	k_texture_cache_locked_age = 5,
	k_texture_cache_blocking_minimum_age = 1,

	k_texture_cache_stolen_block_alignment = 4096,
	k_stolen_block_signature = 0x2281972,

	k_texture_cache_blocked_report_threshold_milliseconds = 3,
	k_texture_cache_stabbed_interval_milliseconds = 30000,

	k_texture_cache_usage_row_count = 2,
	k_texture_cache_usage_row_height = 10,

	k_texture_cache_list_lines_per_page = 35,
	k_texture_cache_list_line_height = 10,
	k_texture_cache_list_maximum_displayed_age = 9
};

enum
{
	_texture_cache_page_usage_stolen_bit = _lruv_cache_page_custom1_bit,
	_texture_cache_page_usage_reduced_size_bit = _lruv_cache_page_custom2_bit
};

/* ---------- macros */

#define texture_get(index) (DATUM_GET(xbox_texture_cache_globals.textures, index, texture_datum))

/* ---------- types */

struct texture_datum
{
	short identifier;
	bool available;
	bool stolen;
	e_texture_size texture_size;
	long request_index;
	bitmap_data *texture_bitmap;
	D3DBaseTexture hardware_format;
};

/* Precedes the memory that texture_cache_malloc returns. */
struct s_stolen_block_info
{
	long cache_block_index;
	unsigned long signature;
	void *user_address;
	long size;
};

struct s_xbox_texture_cache_globals
{
	s_data_array *textures;
	void *standard_cache_base_address;
	lruv_cache *standard_cache;
	void *low_detail_cache_base_address;
	bool stolen_memory;
	bool low_detail_cache_available;
};

/* ---------- prototypes */

static void texture_cache_load_low_detail_textures(cache_file_header const *header);
static void texture_cache_purge_low_detail_textures(void);
static void texture_cache_block_begin(long tag_index);
static void texture_cache_block_end(long tag_index);
static void texture_cache_postprocess_texture(bitmap_data *bitmap, e_texture_size texture_size);
static D3DBaseTexture *bitmap_get_low_detail_format(bitmap_data *bitmap);
static void texture_cache_initialize_low_detail_hardware_format(bitmap_data *bitmap);
static void texture_cache_report_stab(bitmap_data *bitmap);
static e_texture_size compute_ideal_texture_size(bitmap_data *bitmap, real lod);
static unsigned char texture_cache_usage_block_proc(long block_index);
static bool texture_cache_locked_block_proc(long block_index);
static void texture_cache_delete_block_proc(long block_index);
static char const *texture_cache_name_block_proc(char *buffer, long block_index);
static bool texture_cache_start_loading_bitmap(bitmap_data *bitmap, e_texture_size texture_size, bool block);
static void texture_cache_initialize_hardware_format(bitmap_data *bitmap, e_texture_size texture_size, D3DBaseTexture *texture);
static long texture_get_size(texture_datum *texture);
static bool compare_textures(long block_index0, long block_index1, void const *unused);

/* ---------- globals */

static unsigned long texture_cache_block_start_time;
static s_xbox_texture_cache_globals xbox_texture_cache_globals;

texture_cache_debug_options_definition texture_cache_debug_options = { false };
bool debug_texture_cache = false;
static bool texture_cache_print_blocks = false;

/* ---------- code */

void texture_cache_new(void)
{
	xbox_texture_cache_globals.textures = data_new("xbox texture", k_maximum_cached_textures, sizeof(texture_datum));
	match_assert(THIS_FILE, 160, xbox_texture_cache_globals.textures);

	xbox_texture_cache_globals.standard_cache = lruv_new(
		"xbox texture cache",
		0,
		k_texture_cache_page_size_bits,
		k_maximum_cached_textures,
		texture_cache_delete_block_proc,
		texture_cache_locked_block_proc,
		texture_cache_usage_block_proc);
	match_assert(THIS_FILE, 171, xbox_texture_cache_globals.standard_cache);
}

void texture_cache_delete(void)
{
	if (xbox_texture_cache_globals.textures)
	{
		data_dispose(xbox_texture_cache_globals.textures);
		xbox_texture_cache_globals.textures = NULL;
	}

	if (xbox_texture_cache_globals.standard_cache)
	{
		lruv_delete(xbox_texture_cache_globals.standard_cache);
		xbox_texture_cache_globals.standard_cache = NULL;
	}
}

void texture_cache_open(void)
{
	cache_file_header const *header = NULL;

	header = cache_files_get_header();
	texture_cache_load_low_detail_textures(header);

	{
		long remaining_size = physical_memory_get_remaining();
		long page_count = MIN(remaining_size / k_texture_cache_page_size, k_texture_cache_maximum_page_count);
		long texture_cache_size = page_count << k_texture_cache_page_size_bits;

		xbox_texture_cache_globals.standard_cache_base_address = _physical_memory_malloc(_memory_stage_level_initialize, "texture cache", texture_cache_size, FLAG(_physical_memory_write_combine_bit), THIS_FILE, 214);
		match_assert(THIS_FILE, 215, xbox_texture_cache_globals.standard_cache_base_address != NULL);

		lruv_resize(xbox_texture_cache_globals.standard_cache, page_count);
		console_printf("texture cache size %d", texture_cache_size);
	}

	data_make_valid(xbox_texture_cache_globals.textures);
}

void texture_cache_close(void)
{
	match_assert(THIS_FILE, 234, !xbox_texture_cache_globals.stolen_memory);

	texture_cache_flush();
	data_make_invalid(xbox_texture_cache_globals.textures);
	texture_cache_purge_low_detail_textures();
	lruv_resize(xbox_texture_cache_globals.standard_cache, 0);
	physical_memory_free(xbox_texture_cache_globals.standard_cache_base_address);
	xbox_texture_cache_globals.standard_cache_base_address = NULL;
}

void texture_cache_idle(void)
{
	lruv_idle(xbox_texture_cache_globals.standard_cache);
}

static void texture_cache_load_low_detail_textures(cache_file_header const *header)
{
	tag_iterator iterator;
	bool loaded;
	long tag_index;

	tag_iterator_new(&iterator, BITMAP_GROUP_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		bitmap_group *group = bitmap_group_get(tag_index);

		for (short bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
		{
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);

			match_assert(THIS_FILE, 275, bitmap->low_detail_format.initialized == 0);
		}
	}

	if (!header->low_detail_texture_offset || !header->low_detail_texture_byte_count)
	{
		xbox_texture_cache_globals.low_detail_cache_available = false;
	}
	else
	{
		long memory_low_detail_cache_size = physical_memory_round_up_allocation_size(header->low_detail_texture_byte_count);
		long disk_low_detail_cache_size = cache_file_round_up_read_size(header->low_detail_texture_byte_count);

		xbox_texture_cache_globals.low_detail_cache_base_address = _physical_memory_malloc(_memory_stage_level_initialize, "low detail texture cache", memory_low_detail_cache_size, FLAG(_physical_memory_write_combine_bit), THIS_FILE, 293);
		match_assert(THIS_FILE, 295, xbox_texture_cache_globals.low_detail_cache_base_address);
		match_assert(THIS_FILE, 296, disk_low_detail_cache_size <= memory_low_detail_cache_size);

		xbox_texture_cache_globals.low_detail_cache_available = true;
		cache_file_read(NONE, header->low_detail_texture_offset, disk_low_detail_cache_size, xbox_texture_cache_globals.low_detail_cache_base_address, &loaded, _async_priority_generic_blocking);
		async_yield_until_done_attributed(&loaded, false, _yield_for_texture_cache);
	}
}

static void texture_cache_purge_low_detail_textures(void)
{
	if (xbox_texture_cache_globals.low_detail_cache_base_address)
	{
		physical_memory_free(xbox_texture_cache_globals.low_detail_cache_base_address);
		xbox_texture_cache_globals.low_detail_cache_base_address = NULL;
	}
}

void texture_cache_bitmap_new(long tag_index, bitmap_data *bitmap)
{
	match_vassert(THIS_FILE, 332, !TEST_BIT(bitmap->flags, _bitmap_cached_bit), "!TEST_FLAG(bitmap->flags, _bitmap_cached_bit)");

	SET_FLAG(bitmap->flags, _bitmap_cached_bit, true);

	for (e_texture_size texture_size = k_texture_size_first; texture_size < k_texture_size_count; texture_size++)
	{
		bitmap->cache_block_index[texture_size] = NONE;
		bitmap->cache_base_address[texture_size] = NULL;
		bitmap->pixels_size[texture_size] = 0;
	}

	bitmap->hardware_format = NULL;
	bitmap->base_address = NULL;
	bitmap->pixels_offset = 0;
	bitmap->pixels_size[_texture_size_standard] = bitmap_get_pixel_data_size(bitmap);
	bitmap->tag_index = tag_index;
	bitmap->hardware_format = NULL;
}

void texture_cache_bitmap_delete(bitmap_data *bitmap)
{
	if (TEST_BIT(bitmap->flags, _bitmap_cached_bit))
	{
		for (e_texture_size texture_size = k_texture_size_first; texture_size < k_texture_size_count; texture_size++)
		{
			if (bitmap->cache_block_index[texture_size] != NONE)
			{
				lruv_block_delete(xbox_texture_cache_globals.standard_cache, bitmap->cache_block_index[texture_size]);
				bitmap->cache_block_index[texture_size] = NONE;
			}

			bitmap->cache_base_address[texture_size] = NULL;
		}

		bitmap->base_address = NULL;
		SET_FLAG(bitmap->flags, _bitmap_cached_bit, false);
	}
}

D3DBaseTexture *get_specified_texture(bitmap_data *bitmap, e_texture_size texture_size, bool block, bool load, bool *stabbed)
{
	D3DBaseTexture *result = NULL;

	if (!bitmap_has_texture_size(bitmap, texture_size))
	{
		/* there is nothing to load */
	}
	else
	{
		if (bitmap->cache_block_index[texture_size] == NONE && load)
		{
			bool success = texture_cache_start_loading_bitmap(bitmap, texture_size, block);

			if (!success)
			{
				*stabbed = true;
			}
		}

		if (bitmap->cache_block_index[texture_size] != NONE)
		{
			texture_datum *texture = texture_get(bitmap->cache_block_index[texture_size]);

			lruv_block_touch(xbox_texture_cache_globals.standard_cache, bitmap->cache_block_index[texture_size]);

			if (!async_test_completion_flag(&texture->available) && block)
			{
				if (debug_texture_cache)
				{
					console_warning("%s", tag_get_name(bitmap->tag_index));
				}

				async_task_change_priority(texture->request_index, _async_priority_blocking_render);
				texture_cache_block_begin(bitmap->tag_index);
				async_yield_until_done_attributed(&texture->available, true, _yield_for_texture_cache);
				texture_cache_block_end(bitmap->tag_index);
			}

			if (async_test_completion_flag(&texture->available))
			{
				texture_cache_postprocess_texture(bitmap, texture_size);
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

static void texture_cache_postprocess_texture(bitmap_data *bitmap, e_texture_size texture_size)
{
}

bool bitmap_has_texture_size(bitmap_data *bitmap, e_texture_size texture_size)
{
	bool result = true;

	if (bitmap->cache_pixels_offset[texture_size] == 0 || bitmap->pixels_size[texture_size] == 0)
	{
		match_assert(THIS_FILE, 569, texture_size != _texture_size_standard);
		result = false;
	}

	return result;
}

void *_texture_cache_bitmap_get_hardware_format(bitmap_data *bitmap, long flags, real lod_bias)
{
	bool block = TEST_BIT(flags, _texture_cache_block_bit);
	bool load = TEST_BIT(flags, _texture_cache_load_bit);
	bool high_resolution_only = TEST_BIT(flags, _texture_cache_high_resolution_only_bit);
	void *hardware_format = NULL;
	real lod = lod_bias;
	bool stabbed = false;

	if (texture_cache_debug_options.force_medium_detail)
	{
		lod = 2.0f;
	}

	match_assert(THIS_FILE, 679, lod>=0.f && lod<10.f);
	match_assert(THIS_FILE, 682, load || !block);

	if (!TEST_BIT(bitmap->flags, _bitmap_cached_bit))
	{
		hardware_format = bitmap->hardware_format;
	}
	else
	{
		match_assert(THIS_FILE, 692, xbox_texture_cache_globals.standard_cache_base_address != NULL);

		if (!high_resolution_only)
		{
			hardware_format = bitmap_get_low_detail_format(bitmap);
			if (hardware_format)
			{
				block = false;
			}
		}

		if (texture_cache_debug_options.force_low_detail && hardware_format)
		{
			/* the low detail texture is all that is needed */
		}
		else
		{
			e_texture_size last_texture_size = high_resolution_only ? _texture_size_low : k_texture_size_count;
			e_texture_size first_texture_size = high_resolution_only ? _texture_size_standard : compute_ideal_texture_size(bitmap, lod);

			for (e_texture_size texture_size = first_texture_size; texture_size < last_texture_size; texture_size++)
			{
				D3DBaseTexture *specified_texture = get_specified_texture(bitmap, texture_size, block, load, &stabbed);

				if (high_resolution_only)
				{
					match_assert(THIS_FILE, 726, texture_size == _texture_size_standard);
				}

				if (specified_texture)
				{
					block = false;
					hardware_format = specified_texture;
					break;
				}

				load = false;
			}

			if (block && !hardware_format)
			{
				stabbed = true;

				if (!high_resolution_only)
				{
					hardware_format = rasterizer_get_default_bitmap_hardware_format(bitmap);
					match_assert(THIS_FILE, 753, hardware_format);
				}
			}

			if (stabbed)
			{
				texture_cache_report_stab(bitmap);
			}
		}
	}

	return hardware_format;
}

static D3DBaseTexture *bitmap_get_low_detail_format(bitmap_data *bitmap)
{
	bool valid = false;
	D3DBaseTexture *result = NULL;

	if (xbox_texture_cache_globals.low_detail_cache_available && (bitmap->low_detail_format.initialized || bitmap->low_detail_format.pixels_size > 0))
	{
		valid = true;
	}

	if (valid)
	{
		match_assert(THIS_FILE, 497, sizeof(D3DBaseTexture) == sizeof(bitmap->low_detail_format));

		result = (D3DBaseTexture *)&bitmap->low_detail_format;

		if (!low_detail_format_is_d3d(&bitmap->low_detail_format))
		{
			match_assert(THIS_FILE, 502, bitmap->low_detail_format.width <= LOW_DETAIL_TEXTURE_MAX_SIZE);
			match_assert(THIS_FILE, 503, bitmap->low_detail_format.height <= LOW_DETAIL_TEXTURE_MAX_SIZE);
			match_assert(THIS_FILE, 504, bitmap->low_detail_format.depth <= LOW_DETAIL_TEXTURE_MAX_SIZE);
			match_assert(THIS_FILE, 505, bitmap->low_detail_format.format >= 0);
			match_assert(THIS_FILE, 506, bitmap->low_detail_format.initialized == 0);

			texture_cache_initialize_low_detail_hardware_format(bitmap);
			match_assert(THIS_FILE, 510, (result->Common & D3DCOMMON_TYPE_TEXTURE) > 0);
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

	match_assert(THIS_FILE, 435, texture);
	match_assert(THIS_FILE, 436, bitmap);
	match_assert(THIS_FILE, 437, base_address);

	/* This overwrites the description of the texture, which was read above. */
	texture->Data = 0;
	texture->Lock = 0;
	texture->Common = D3DCOMMON_TYPE_TEXTURE | 1;

	match_vassert(THIS_FILE, 449, !TEST_BIT(bitmap->flags, _bitmap_linear_bit), "!TEST_FLAG(bitmap->flags, _bitmap_linear_bit)");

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

	IDirect3DBaseTexture8_Register(texture, base_address);
}

static void texture_cache_report_stab(bitmap_data *bitmap)
{
	static unsigned long last_warning_milliseconds = 0;

	if (!profile_active() && system_milliseconds() - last_warning_milliseconds > k_texture_cache_stabbed_interval_milliseconds)
	{
		char const *name = tag_get_name(bitmap->tag_index);

		terminal_printf(global_real_argb_purple, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
		error(_error_silent, "TEXTURE CACHE BLOWN!!!!");
		terminal_printf(global_real_argb_purple, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");

		lruv_debug_to_file("d:\\texture_stabbed.txt", name, bitmap->pixels_size[_texture_size_standard], xbox_texture_cache_globals.standard_cache, scenario_debug_to_file, texture_cache_name_block_proc);
		last_warning_milliseconds = system_milliseconds();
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

void *texture_cache_steal_memory(long size)
{
	return NULL;
}

void texture_cache_return_memory(void)
{
}

void texture_cache_flush(void)
{
	IDirect3DDevice8_KickPushBuffer(global_d3d_device);
	IDirect3DDevice8_IsBusy(global_d3d_device);
	lruv_flush(xbox_texture_cache_globals.standard_cache);
}

static unsigned char texture_cache_usage_block_proc(long block_index)
{
	texture_datum *texture = texture_get(block_index);
	unsigned char usage = 0;

	if (texture->stolen)
	{
		usage |= FLAG(_texture_cache_page_usage_stolen_bit);
	}
	else if (texture->texture_size == _texture_size_low)
	{
		usage |= FLAG(_texture_cache_page_usage_reduced_size_bit);
	}

	return usage;
}

static bool texture_cache_locked_block_proc(long block_index)
{
	texture_datum *texture = texture_get(block_index);
	bool locked;

	if (texture->stolen)
	{
		locked = true;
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

	match_vassert(THIS_FILE, 838, !texture->stolen, "attempted to delete a stolen block");

	if (texture->texture_bitmap)
	{
		while (texture_cache_locked_block_proc(block_index))
		{
		}

		match_assert(THIS_FILE, 846, texture->texture_bitmap->cache_block_index[texture->texture_size]==block_index);
		texture->texture_bitmap->cache_block_index[texture->texture_size] = NONE;
		texture->texture_bitmap->cache_base_address[texture->texture_size] = NULL;

		if (texture->texture_size == _texture_size_standard)
		{
			texture->texture_bitmap->base_address = NULL;
		}
	}

	datum_delete(xbox_texture_cache_globals.textures, block_index);
}

static char const *texture_cache_name_block_proc(char *buffer, long block_index)
{
	texture_datum *texture = texture_get(block_index);

	_snprintf(buffer, 1024, "m%d %s", texture_size_get_mipmap_offset(texture->texture_size), tag_get_name(texture->texture_bitmap->tag_index));

	return buffer;
}

void *texture_cache_malloc(long size)
{
	long alignment = k_texture_cache_stolen_block_alignment;
	void *result = NULL;
	long minimum_age = k_texture_cache_blocking_minimum_age;
	long actual_size = size + sizeof(s_stolen_block_info) + alignment + k_texture_cache_stolen_block_alignment - 1;
	long cache_block_index = lruv_block_new(xbox_texture_cache_globals.standard_cache, actual_size, minimum_age);

	if (cache_block_index != NONE)
	{
		unsigned long block_address = (unsigned long)xbox_texture_cache_globals.standard_cache_base_address + lruv_block_get_address(xbox_texture_cache_globals.standard_cache, cache_block_index);
		unsigned long user_address = (block_address + sizeof(s_stolen_block_info) + alignment - 1) & ~(alignment - 1);
		unsigned long header_address = user_address - sizeof(s_stolen_block_info);
		s_stolen_block_info *header_pointer = (s_stolen_block_info *)header_address;
		long new_texture_index = datum_new_at_index(xbox_texture_cache_globals.textures, cache_block_index);
		texture_datum *texture = texture_get(new_texture_index);

		match_assert(THIS_FILE, 897, new_texture_index == cache_block_index);

		header_pointer->cache_block_index = cache_block_index;
		header_pointer->signature = user_address ^ k_stolen_block_signature;
		header_pointer->user_address = (void *)user_address;
		header_pointer->size = size;
		result = (void *)user_address;
		datum_clear(texture, sizeof(texture_datum));
		texture->stolen = true;
	}

	return result;
}

void texture_cache_free(void *pointer)
{
	s_stolen_block_info *header = (s_stolen_block_info *)pointer - 1;
	unsigned long signature = (unsigned long)pointer ^ k_stolen_block_signature;
	texture_datum *texture = texture_get(header->cache_block_index);

	match_assert(THIS_FILE, 920, signature == header->signature);
	match_assert(THIS_FILE, 921, texture->stolen);
	match_assert(THIS_FILE, 922, texture->texture_bitmap == NULL);
	match_assert(THIS_FILE, 923, header->user_address == pointer);

	XPhysicalProtect(header->user_address, header->size, PAGE_READWRITE | PAGE_WRITECOMBINE);
	texture->stolen = false;
	header->signature = 0;
	lruv_block_delete(xbox_texture_cache_globals.standard_cache, header->cache_block_index);
}

static bool texture_cache_start_loading_bitmap(bitmap_data *bitmap, e_texture_size texture_size, bool block)
{
	long minimum_age = block ? k_texture_cache_blocking_minimum_age : k_texture_cache_locked_age;
	bool success = false;
	long size = bitmap->pixels_size[texture_size];
	long cache_block_index = lruv_block_new(xbox_texture_cache_globals.standard_cache, size, minimum_age);
	async_priority priority = block ? _async_priority_blocking_render : _async_priority_predicted_resources;

	if (cache_block_index != NONE)
	{
		char *base_address = (char *)xbox_texture_cache_globals.standard_cache_base_address + lruv_block_get_address(xbox_texture_cache_globals.standard_cache, cache_block_index);
		long l_base_address = (long)base_address;
		long l_start = (long)xbox_texture_cache_globals.standard_cache_base_address;
		long l_end = l_start + lruv_get_page_count(xbox_texture_cache_globals.standard_cache) * k_texture_cache_page_size;

		match_assert(THIS_FILE, 963, xbox_texture_cache_globals.standard_cache_base_address != NULL);
		match_assert(THIS_FILE, 964, l_base_address >= l_start);
		match_assert(THIS_FILE, 965, (l_base_address + cache_file_round_up_read_size(bitmap->pixels_size[texture_size])) <= l_end);
		match_assert(THIS_FILE, 966, physical_memory_range_writable(base_address, bitmap->pixels_size[texture_size]));

		long new_texture_index = datum_new_at_index(xbox_texture_cache_globals.textures, cache_block_index);
		texture_datum *texture = texture_get(cache_block_index);

		texture->available = false;
		texture->stolen = false;
		texture->texture_size = texture_size;
		texture->texture_bitmap = bitmap;
		csmemset(&texture->hardware_format, 0, sizeof(texture->hardware_format));

		match_assert(THIS_FILE, 984, new_texture_index==cache_block_index);

		bitmap->cache_block_index[texture_size] = cache_block_index;
		bitmap->cache_base_address[texture_size] = base_address;

		if (texture_size == _texture_size_standard)
		{
			bitmap->base_address = base_address;
		}

		texture_cache_initialize_hardware_format(bitmap, texture_size, &texture->hardware_format);
		texture->request_index = cache_file_read(
			bitmap->tag_index,
			bitmap->cache_pixels_offset[texture_size],
			cache_file_round_up_read_size(bitmap->pixels_size[texture_size]),
			base_address,
			&texture->available,
			priority);
		success = true;
	}

	return success;
}

static void texture_cache_initialize_hardware_format(bitmap_data *bitmap, e_texture_size texture_size, D3DBaseTexture *texture)
{
	match_assert(THIS_FILE, 1016, bitmap);
	match_assert(THIS_FILE, 1017, texture);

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
		unsigned char page_info[k_texture_cache_maximum_page_count];
		short view_width = render.camera.window_bounds.x1 - render.camera.window_bounds.x0;
		long page_count = lruv_get_page_count(xbox_texture_cache_globals.standard_cache);
		long page_index;

		csmemset(page_info, 0, sizeof(page_info));
		if (page_count <= sizeof(page_info))
		{
			lruv_cache_get_page_usage(xbox_texture_cache_globals.standard_cache, page_info);
		}

		for (page_index = 0; page_index < page_count; page_index++)
		{
			short x_offset = render.camera.window_bounds.x0 - render.camera.viewport_bounds.x0;
			short y_offset = 4 * (render.camera.window_bounds.y0 - render.camera.viewport_bounds.y0);
			long row;

			for (row = 0; row < k_texture_cache_usage_row_count; row++)
			{
				unsigned char page_usage = page_info[page_index];
				real_argb_color const *color = NULL;

				if (row == 0)
				{
					color = global_real_argb_grey;

					if (TEST_BIT(page_usage, _texture_cache_page_usage_stolen_bit))
					{
						color = global_real_argb_pink;
					}
					else if (TEST_BIT(page_usage, _texture_cache_page_usage_reduced_size_bit))
					{
						color = global_real_argb_purple;
					}
					else if (TEST_BIT(page_usage, _lruv_cache_page_usage_allocated_bit))
					{
						color = global_real_argb_red;
					}
					else
					{
						color = global_real_argb_grey;
					}
				}
				else if (row == 1)
				{
					if (TEST_BIT(page_usage, _lruv_cache_page_usage_allocated_bit))
					{
						if (TEST_BIT(page_usage, _lruv_cache_page_usage_used_this_frame_bit))
						{
							color = global_real_argb_green;
						}
						else if (!TEST_BIT(page_usage, _lruv_cache_page_usage_old_bit))
						{
							color = global_real_argb_blue;
						}
					}
				}

				if (color)
				{
					real_point2d screen_line_points[2];
					long point_index;
					real_point3d world_points[2];

					screen_line_points[0].x = (real)(page_index % view_width + x_offset);
					screen_line_points[0].y = (real)(y_offset + (row + page_index / view_width * k_texture_cache_usage_row_count) * k_texture_cache_usage_row_height);
					screen_line_points[1].x = (real)(page_index % view_width + x_offset);
					screen_line_points[1].y = (real)(y_offset + (row + page_index / view_width * k_texture_cache_usage_row_count + 1) * k_texture_cache_usage_row_height);

					for (point_index = 0; point_index < 2; point_index++)
					{
						real_vector3d vector;

						render_camera_screen_to_world(&render.camera, &render.projection, &screen_line_points[point_index], &world_points[point_index], &vector);
						point_from_line3d(&world_points[point_index], &vector, (render.camera.z_near + 0.001f) / dot_product3d(&vector, &render.camera.forward), &world_points[point_index]);
					}

					render_debug_line(&world_points[0], &world_points[1], color);
				}
			}
		}
	}

	if (texture_cache_debug_options.display_cache_list)
	{
		long block_indices[k_maximum_cached_textures];
		c_data_iterator<texture_datum> iterator;
		short texture_count = 0;

		iterator.begin(xbox_texture_cache_globals.textures);
		while (iterator.next())
		{
			texture_datum *texture = iterator.get_datum();

			if (texture->texture_bitmap && texture->texture_bitmap->tag_index != NONE)
			{
				block_indices[texture_count] = iterator.get_index();
				texture_count++;
			}
		}

		qsort_4byte(block_indices, texture_count, compare_textures, NULL);

		{
			long count_per_page = k_texture_cache_list_lines_per_page;
			long first_index = texture_cache_debug_options.display_cache_list_page * k_texture_cache_list_lines_per_page;
			long line_count = texture_count - first_index;
			long i;
			rectangle2d frame_rect;
			short tab_stops[2];

			line_count = PIN(line_count, 0, k_texture_cache_list_lines_per_page);
			rasterizer_get_frame_bounds(&frame_rect);
			tab_stops[0] = frame_rect.x0;
			tab_stops[1] = frame_rect.x0 + 60;
			draw_string_set_tab_stops(tab_stops, NUMBEROF(tab_stops));
			draw_string_set_font(_terminal_font);

			for (i = 0; i < line_count; i++)
			{
				long current_index = first_index + i;
				texture_datum *texture = texture_get(block_indices[current_index]);
				long age = lruv_block_get_age(xbox_texture_cache_globals.standard_cache, block_indices[current_index]);
				char line_string[1024];
				char age_text[32];
				rectangle2d string_bounds;

				if (age < k_texture_cache_list_maximum_displayed_age)
				{
					sprintf(age_text, "%d", age);
				}
				else
				{
					sprintf(age_text, "+", age);
				}

				sprintf(
					line_string,
					"|t%d |tm%d %s%s  %s",
					texture_get_size(texture),
					texture_size_get_mipmap_offset(texture->texture_size),
					age_text,
					tag_name_strip_path(tag_get_name(texture->texture_bitmap->tag_index)),
					tag_get_name(texture->texture_bitmap->tag_index));
				string_bounds.x0 = 10;
				string_bounds.x1 = SHRT_MAX;
				string_bounds.y0 = 35 + i * k_texture_cache_list_line_height;
				string_bounds.y1 = SHRT_MAX;
				draw_string_set_color(global_real_argb_white);
				rasterizer_draw_string(&string_bounds, NULL, NULL, 0, line_string);
			}
		}

		draw_string_set_color(global_real_argb_white);
		draw_string_set_tab_stops(NULL, 0);
	}
}

static long texture_get_size(texture_datum *texture)
{
	long size = 0;
	bitmap_data const *bitmap = texture->texture_bitmap;

	if (bitmap)
	{
		size = bitmap->pixels_size[texture->texture_size];
	}

	return size;
}

static bool compare_textures(long block_index0, long block_index1, void const *unused)
{
	texture_datum *texture0 = texture_get(block_index0);
	texture_datum *texture1 = texture_get(block_index1);
	bool young0 = lruv_block_get_age(xbox_texture_cache_globals.standard_cache, block_index0) < k_texture_cache_locked_age;
	bool young1 = lruv_block_get_age(xbox_texture_cache_globals.standard_cache, block_index1) < k_texture_cache_locked_age;
	bool result;

	if (young0 && !young1)
	{
		result = false;
	}
	else if (!young0 && young1)
	{
		result = true;
	}
	else
	{
		result = texture_get_size(texture0) < texture_get_size(texture1);
	}

	return result;
}
