/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/geometry_cache.h"
#include "cache/physical_memory_map.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "game/game_time.h"
#include "geometry/geometry_block.h"
#include "interface/terminal.h"
#include "interface/user_interface_utilities.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "scenario/scenario.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "text/draw_string.h"

#include <stdio.h>
#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\cache\\xbox_geometry_cache.cpp"

enum
{
	k_maximum_geometry_blocks = 4096,
	k_maximum_predicted_geometry_blocks = 350,
	k_maximum_incoming_geometry_blocks = 5,

	k_geometry_cache_page_size_bits = 13,
	k_geometry_cache_page_size = 1 << k_geometry_cache_page_size_bits,
	k_maximum_geometry_cache_pages = 4096,

	k_geometry_cache_locked_block_age = 5,
	k_geometry_cache_blocked_report_milliseconds = 3,
	k_geometry_cache_stabbed_report_interval_milliseconds = 10000,

	k_geometry_cache_debug_rows = 2,
	k_geometry_cache_debug_row_height = 10
};

enum
{
	_geometry_cache_page_structure_bsp_bit = _lruv_cache_page_custom1_bit,
	_geometry_cache_page_structure_lightmap_bit = _lruv_cache_page_custom2_bit
};

/* Of the memory that is left when a map is loaded. */
#define GEOMETRY_CACHE_MEMORY_FRACTION 0.35f
#define GEOMETRY_CACHE_HOG_MEMORY_FRACTION 0.55f

/* ---------- macros */

#define geometry_block_datum_get(index) (DATUM_GET(xbox_geometry_cache_globals.geometry_blocks, (index), geometry_block_datum))
#define geometry_predict_datum_get(index) (DATUM_GET(xbox_geometry_cache_globals.predicted_geometry, (index), s_geometry_predict_datum))

/* ---------- types */

struct geometry_block_datum :
	s_datum_header
{
	bool available;
	long unused;
	long geometry_block_task_id;
	geometry_block_info *block_info;
};

struct s_geometry_predict_datum :
	s_datum_header
{
	geometry_block_info *block_info;
};

struct s_xbox_geometry_cache_globals
{
	s_data_array *geometry_blocks;
	s_data_array *predicted_geometry;
	char *cache_base_address;
	lruv_cache *cache;
};

/* ---------- prototypes */

static void geometry_cache_predict_idle(void);
static long geometry_cache_count_incoming(void);
static void geometry_cache_block_begin(long owner_tag_index);
static void geometry_cache_block_end(long owner_tag_index);
static void geometry_cache_report_stab(geometry_block_info *block_info);
static unsigned char geometry_cache_usage_block_proc(long block_index);
static bool geometry_cache_locked_block_proc(long block_index);
static void geometry_cache_delete_block_proc(long block_index);
static char const *geometry_cache_name_block_proc(char *buffer, long block_index);
static bool geometry_cache_start_loading_block(geometry_block_info *block_info, bool blocking);
static bool compare(long a, long b, void const *data);

/* ---------- globals */

static unsigned long geometry_cache_block_start_time;
static s_xbox_geometry_cache_globals xbox_geometry_cache_globals;
geometry_cache_debug_options_definition geometry_cache_debug_options;
bool debug_geometry_cache;
static bool geometry_cache_report_blocked_time;
static geometry_block_info *geometry_cache_sorted_block_infos[k_maximum_geometry_blocks];

/* ---------- code */

void geometry_cache_new(void)
{
	xbox_geometry_cache_globals.geometry_blocks = data_new("xbox geometry", k_maximum_geometry_blocks, sizeof(geometry_block_datum));
	match_assert(THIS_FILE, 136, xbox_geometry_cache_globals.geometry_blocks);

	xbox_geometry_cache_globals.predicted_geometry = data_new("xbox predicted geometry", k_maximum_predicted_geometry_blocks, sizeof(s_geometry_predict_datum));
	match_assert(THIS_FILE, 142, xbox_geometry_cache_globals.predicted_geometry);

	xbox_geometry_cache_globals.cache = lruv_new(
		"xbox geometry cache",
		0,
		k_geometry_cache_page_size_bits,
		k_maximum_geometry_blocks,
		geometry_cache_delete_block_proc,
		geometry_cache_locked_block_proc,
		geometry_cache_usage_block_proc);
	match_assert(THIS_FILE, 153, xbox_geometry_cache_globals.cache);
}

void geometry_cache_delete(void)
{
	if (xbox_geometry_cache_globals.geometry_blocks)
	{
		data_dispose(xbox_geometry_cache_globals.geometry_blocks);
		xbox_geometry_cache_globals.geometry_blocks = NULL;
	}

	if (xbox_geometry_cache_globals.cache)
	{
		lruv_delete(xbox_geometry_cache_globals.cache);
		xbox_geometry_cache_globals.cache = NULL;
	}
}

void geometry_cache_open(void)
{
	if (xbox_geometry_cache_globals.cache)
	{
		long free_page_count = physical_memory_get_remaining() / k_geometry_cache_page_size;
		real memory_fraction = GEOMETRY_CACHE_MEMORY_FRACTION;
		long page_count;
		long allocation_size;

		if (geometry_cache_debug_options.hog_memory)
		{
			memory_fraction = GEOMETRY_CACHE_HOG_MEMORY_FRACTION;
		}

		page_count = (long)CEILING(free_page_count * memory_fraction, (real)k_maximum_geometry_cache_pages);
		allocation_size = page_count << k_geometry_cache_page_size_bits;

		xbox_geometry_cache_globals.cache_base_address = (char *)_physical_memory_malloc(_memory_stage_level_initialize, "geometry cache", allocation_size, 0, THIS_FILE, 202);
		match_assert(THIS_FILE, 203, xbox_geometry_cache_globals.cache_base_address != NULL);

		lruv_resize(xbox_geometry_cache_globals.cache, page_count);
		console_printf("geometry cache size %d", allocation_size);
	}

	if (xbox_geometry_cache_globals.geometry_blocks)
	{
		data_make_valid(xbox_geometry_cache_globals.geometry_blocks);
	}

	if (xbox_geometry_cache_globals.predicted_geometry)
	{
		data_make_valid(xbox_geometry_cache_globals.predicted_geometry);
	}
}

void geometry_cache_close(void)
{
	geometry_cache_flush();

	if (xbox_geometry_cache_globals.geometry_blocks)
	{
		data_make_invalid(xbox_geometry_cache_globals.geometry_blocks);
	}

	if (xbox_geometry_cache_globals.predicted_geometry)
	{
		data_make_invalid(xbox_geometry_cache_globals.predicted_geometry);
	}

	if (xbox_geometry_cache_globals.cache)
	{
		lruv_resize(xbox_geometry_cache_globals.cache, 0);
		physical_memory_free(xbox_geometry_cache_globals.cache_base_address);
		xbox_geometry_cache_globals.cache_base_address = NULL;
	}
}

bool geometry_cache_in_use(void)
{
	return xbox_geometry_cache_globals.cache_base_address != NULL;
}

void geometry_cache_predict(geometry_block_info *block_info)
{
	if (block_info->runtime_cache_block_index == NONE)
	{
		long predict_index = datum_new(xbox_geometry_cache_globals.predicted_geometry);

		if (predict_index != NONE)
		{
			s_geometry_predict_datum *predict = geometry_predict_datum_get(predict_index);

			predict->block_info = block_info;
		}
		else
		{
			error(_error_silent, "failed to predict geometry (out of space)");
		}
	}
}

void geometry_cache_idle(void)
{
	if (xbox_geometry_cache_globals.cache)
	{
		lruv_idle(xbox_geometry_cache_globals.cache);
		geometry_cache_predict_idle();
	}
}

static void geometry_cache_predict_idle(void)
{
	s_data_array *data = xbox_geometry_cache_globals.predicted_geometry;

	if (data->valid)
	{
		long incoming_count = geometry_cache_count_incoming();
		long const maximum_incoming_count = k_maximum_incoming_geometry_blocks;
		c_data_iterator<s_geometry_predict_datum> iterator;

		iterator.begin(xbox_geometry_cache_globals.predicted_geometry);
		while (iterator.next() && incoming_count < maximum_incoming_count)
		{
			geometry_cache_block_precache(iterator.get_datum()->block_info);
			datum_delete(xbox_geometry_cache_globals.predicted_geometry, iterator.get_index());
			incoming_count++;
		}
	}
}

static long geometry_cache_count_incoming(void)
{
	long count = 0;
	c_data_iterator<geometry_block_datum> iterator;

	iterator.begin(xbox_geometry_cache_globals.geometry_blocks);
	while (iterator.next())
	{
		if (!iterator.get_datum()->available)
		{
			count++;
		}
	}

	return count;
}

void geometry_cache_block_new(geometry_block_info *block_info)
{
	match_assert(THIS_FILE, 338, block_info);

	block_info->runtime_cache_block_index = NONE;
	block_info->runtime_section_data_valid = false;
}

void geometry_cache_block_delete(geometry_block_info *block_info)
{
	match_assert(THIS_FILE, 350, block_info);

	if (block_info->runtime_cache_block_index != NONE)
	{
		lruv_block_delete(xbox_geometry_cache_globals.cache, block_info->runtime_cache_block_index);
		block_info->runtime_cache_block_index = NONE;
	}
}

bool _geometry_cache_block_query(geometry_block_info *block_info, long flags)
{
	bool blocking = TEST_FLAG(flags, _geometry_cache_query_block_bit);
	bool load = TEST_FLAG(flags, _geometry_cache_query_load_bit);
	bool geometry_available = false;

	match_assert(THIS_FILE, 420, load || !blocking);

	if (geometry_block_info_valid(block_info))
	{
		match_assert(THIS_FILE, 429, xbox_geometry_cache_globals.cache_base_address != NULL);

		if (block_info->runtime_cache_block_index == NONE && load)
		{
			geometry_cache_start_loading_block(block_info, blocking);
		}

		if (block_info->runtime_cache_block_index != NONE)
		{
			geometry_block_datum *geometry = geometry_block_datum_get(block_info->runtime_cache_block_index);

			lruv_block_touch(xbox_geometry_cache_globals.cache, block_info->runtime_cache_block_index);

			if (!async_test_completion_flag(&geometry->available) && blocking)
			{
				if (debug_geometry_cache)
				{
					console_warning("%s", tag_get_name(block_info->owner_tag_index));
				}

				async_task_change_priority(geometry->geometry_block_task_id, _async_priority_blocking_render);
				geometry_cache_block_begin(block_info->owner_tag_index);
				async_yield_until_done_attributed(&geometry->available, true, _yield_for_geometry_cache);
				geometry_cache_block_end(block_info->owner_tag_index);
			}

			if (async_test_completion_flag(&geometry->available))
			{
				geometry_available = true;
			}
		}

		if (!geometry_available)
		{
			if (blocking)
			{
				geometry_cache_report_stab(block_info);
			}
			else if (load && block_info->runtime_cache_block_index == NONE)
			{
				if (debug_geometry_cache)
				{
					console_warning("precache failed: %s", tag_get_name(block_info->owner_tag_index));
				}
			}
		}

		if (geometry_available)
		{
			unsigned long block_address = lruv_block_get_address(xbox_geometry_cache_globals.cache, block_info->runtime_cache_block_index);
			byte const *base_address = (byte const *)xbox_geometry_cache_globals.cache_base_address + block_address;

			geometry_available = geometry_section_verify_block(block_info, block_info->geometry_block_size, base_address);
			match_assert(THIS_FILE, 492, geometry_available);

			if (geometry_available && !block_info->runtime_section_data_valid)
			{
				geometry_section_reconstruct_from_block(block_info, block_info->geometry_block_size, base_address);
				block_info->runtime_section_data_valid = true;
			}
		}
	}

	return geometry_available;
}

static void geometry_cache_block_begin(long owner_tag_index)
{
	geometry_cache_block_start_time = system_milliseconds();
}

static void geometry_cache_block_end(long owner_tag_index)
{
	long elapsed_milliseconds = system_milliseconds() - geometry_cache_block_start_time;

	if (elapsed_milliseconds > k_geometry_cache_blocked_report_milliseconds && geometry_cache_report_blocked_time)
	{
		console_printf(
			"%x%x] blocked on %s %dms",
			(game_time_get() & 0xF0) >> 4,
			game_time_get() & 0xF,
			tag_name_strip_path(tag_get_name(owner_tag_index)),
			elapsed_milliseconds);
	}
}

static void geometry_cache_report_stab(geometry_block_info *block_info)
{
	static unsigned long last_stabbed_time = 0;

	if (!profile_active() && system_milliseconds() - last_stabbed_time > k_geometry_cache_stabbed_report_interval_milliseconds)
	{
		char const *tag_name = tag_get_name(block_info->owner_tag_index);

		terminal_printf(global_real_argb_yellow, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
		error(_error_silent, "YOU GOT STABBED!!!! (this time you really are screwed)");
		terminal_printf(global_real_argb_yellow, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
		lruv_debug_to_file(
			"d:\\geometry_stabbed.txt",
			tag_name,
			block_info->geometry_block_size,
			xbox_geometry_cache_globals.cache,
			scenario_debug_to_file,
			geometry_cache_name_block_proc);
		last_stabbed_time = system_milliseconds();
	}
}

void geometry_cache_flush(void)
{
	if (xbox_geometry_cache_globals.cache)
	{
		IDirect3DDevice8_KickPushBuffer(global_d3d_device);
		IDirect3DDevice8_IsBusy(global_d3d_device);
		lruv_flush(xbox_geometry_cache_globals.cache);
	}
}

static unsigned char geometry_cache_usage_block_proc(long block_index)
{
	unsigned char page_usage = 0;
	geometry_block_datum *geometry = geometry_block_datum_get(block_index);
	unsigned long geometry_group_tag;

	match_assert(THIS_FILE, 539, geometry->block_info);

	geometry_group_tag = tag_get_group_tag(geometry->block_info->owner_tag_index);
	if (geometry_group_tag == STRUCTURE_BSP_TAG)
	{
		page_usage |= FLAG(_geometry_cache_page_structure_bsp_bit);
	}
	else if (geometry_group_tag == STRUCTURE_LIGHTMAP_TAG)
	{
		page_usage |= FLAG(_geometry_cache_page_structure_lightmap_bit);
	}

	return page_usage;
}

static bool geometry_cache_locked_block_proc(long block_index)
{
	geometry_block_datum *geometry = geometry_block_datum_get(block_index);
	bool locked = false;

	if (!geometry->available)
	{
		locked = true;
	}

	return locked;
}

static void geometry_cache_delete_block_proc(long block_index)
{
	geometry_block_datum *geometry = geometry_block_datum_get(block_index);

	if (geometry->block_info)
	{
		while (geometry_cache_locked_block_proc(block_index))
		{
		}

		if (geometry->block_info->runtime_section_data_valid)
		{
			unsigned long block_address = lruv_block_get_address(xbox_geometry_cache_globals.cache, geometry->block_info->runtime_cache_block_index);
			byte const *base_address = (byte const *)xbox_geometry_cache_globals.cache_base_address + block_address;

			geometry_section_release_block(geometry->block_info, geometry->block_info->geometry_block_size, base_address);
			geometry->block_info->runtime_section_data_valid = false;
		}

		match_assert(THIS_FILE, 601, geometry->block_info->runtime_cache_block_index==block_index);
		geometry->block_info->runtime_cache_block_index = NONE;
	}

	datum_delete(xbox_geometry_cache_globals.geometry_blocks, block_index);
}

static char const *geometry_cache_name_block_proc(char *buffer, long block_index)
{
	geometry_block_datum *geometry = geometry_block_datum_get(block_index);

	match_assert(THIS_FILE, 618, geometry->block_info);

	return tag_get_name(geometry->block_info->owner_tag_index);
}

static bool geometry_cache_start_loading_block(geometry_block_info *block_info, bool blocking)
{
	long cache_block_index = lruv_block_new(xbox_geometry_cache_globals.cache, block_info->geometry_block_size, blocking ? 1 : k_geometry_cache_locked_block_age);
	bool result = false;

	if (cache_block_index != NONE)
	{
		async_priority priority = blocking ? _async_priority_blocking_render : _async_priority_predicted_resources;
		char *base_address = xbox_geometry_cache_globals.cache_base_address + lruv_block_get_address(xbox_geometry_cache_globals.cache, cache_block_index);
		long l_base_address = (long)base_address;
		long l_start = (long)xbox_geometry_cache_globals.cache_base_address;
		long l_end = l_start + (lruv_get_page_count(xbox_geometry_cache_globals.cache) << k_geometry_cache_page_size_bits);
		long new_geometry_index;
		geometry_block_datum *geometry;

		match_assert(THIS_FILE, 644, xbox_geometry_cache_globals.cache_base_address != NULL);
		match_assert(THIS_FILE, 645, l_base_address >= l_start);
		match_assert(THIS_FILE, 646, (l_base_address + cache_file_round_up_read_size(block_info->geometry_block_size)) <= l_end);
		match_assert(THIS_FILE, 647, physical_memory_range_writable(base_address, block_info->geometry_block_size));

		new_geometry_index = datum_new_at_index(xbox_geometry_cache_globals.geometry_blocks, cache_block_index);
		geometry = geometry_block_datum_get(new_geometry_index);
		match_assert(THIS_FILE, 654, new_geometry_index==cache_block_index);

		geometry->block_info = block_info;
		geometry->block_info->runtime_cache_block_index = cache_block_index;
		geometry->block_info->runtime_section_data_valid = false;

		geometry->geometry_block_task_id = cache_file_read(
			block_info->owner_tag_index,
			block_info->geometry_block_offset,
			cache_file_round_up_read_size(block_info->geometry_block_size),
			base_address,
			&geometry->available,
			priority);

		result = true;
	}

	return result;
}

void geometry_cache_debug_render(void)
{
	if (rasterizer_debug_options.debug_bitmap)
	{
		bitmap_data *bitmap = rasterizer_debug_options.debug_bitmap;
		rectangle2d bounds;

		bounds.x0 = 450;
		bounds.x1 = 550;
		bounds.y0 = 100;
		bounds.y1 = 200;
		draw_bitmap_in_rect_halo1(bitmap, &bounds, NULL, NULL, 0xffffffff, NULL, false);
	}

	if (geometry_cache_debug_options.display_cache_graph)
	{
		byte page_usage[k_maximum_geometry_cache_pages];
		long page_index;
		short line_width = render.camera.window_bounds.x1 - render.camera.window_bounds.x0;
		long page_count = lruv_get_page_count(xbox_geometry_cache_globals.cache);

		lruv_cache_get_page_usage(xbox_geometry_cache_globals.cache, page_usage);

		for (page_index = 0; page_index < page_count; page_index++)
		{
			long usage_index;
			short screen_x = render.camera.window_bounds.x0 - render.camera.viewport_bounds.x0;
			short screen_y = 8 * (render.camera.window_bounds.y0 - render.camera.viewport_bounds.y0);

			for (usage_index = 0; usage_index < k_geometry_cache_debug_rows; usage_index++)
			{
				real_argb_color const *color = NULL;

				switch (usage_index)
				{
				case 0:
					if (TEST_FLAG(page_usage[page_index], _lruv_cache_page_usage_allocated_bit))
					{
						if (TEST_FLAG(page_usage[page_index], _geometry_cache_page_structure_bsp_bit))
						{
							color = global_real_argb_red;
						}
						else if (TEST_FLAG(page_usage[page_index], _geometry_cache_page_structure_lightmap_bit))
						{
							color = global_real_argb_orange;
						}
						else if (TEST_FLAG(page_usage[page_index], _lruv_cache_page_usage_allocated_bit))
						{
							color = global_real_argb_yellow;
						}
					}
					else
					{
						color = global_real_argb_grey;
					}
					break;
				case 1:
					if (TEST_FLAG(page_usage[page_index], _lruv_cache_page_usage_allocated_bit))
					{
						if (TEST_FLAG(page_usage[page_index], _lruv_cache_page_usage_used_this_frame_bit))
						{
							color = global_real_argb_green;
						}
						else if (!TEST_FLAG(page_usage[page_index], _lruv_cache_page_usage_old_bit))
						{
							color = global_real_argb_blue;
						}
					}
					break;
				}

				if (color)
				{
					real_point2d screen_coordinates[2];
					real_point3d world_coordinates[2];
					long point_index;

					screen_coordinates[0].x = (real)(page_index % line_width + screen_x);
					screen_coordinates[0].y = (real)(screen_y + k_geometry_cache_debug_row_height * (usage_index + k_geometry_cache_debug_rows * (page_index / line_width)));
					screen_coordinates[1].x = (real)(page_index % line_width + screen_x);
					screen_coordinates[1].y = (real)(screen_y + k_geometry_cache_debug_row_height * (usage_index + k_geometry_cache_debug_rows * (page_index / line_width) + 1));

					for (point_index = 0; point_index < 2; point_index++)
					{
						real_vector3d vector;

						render_camera_screen_to_world(&render.camera, &render.projection, &screen_coordinates[point_index], &world_coordinates[point_index], &vector);
						point_from_line3d(&world_coordinates[point_index], &vector, (render.camera.z_near + 0.001f) / dot_product3d(&vector, &render.camera.forward), &world_coordinates[point_index]);
					}

					OLD_render_debug_line(true, &world_coordinates[0], &world_coordinates[1], color);
				}
			}
		}
	}

	if (geometry_cache_debug_options.display_cache_list)
	{
		short count = 0;
		c_data_iterator<geometry_block_datum> iterator;

		iterator.begin(xbox_geometry_cache_globals.geometry_blocks);
		while (iterator.next())
		{
			geometry_block_datum *geometry = iterator.get_datum();

			if (geometry->block_info && geometry->block_info->owner_tag_index != NONE)
			{
				geometry_cache_sorted_block_infos[count++] = geometry->block_info;
			}
		}

		qsort_4byte(geometry_cache_sorted_block_infos, count, compare, NULL);

		{
			long index;
			rectangle2d bounds;
			short tab_stops[2];

			rasterizer_get_frame_bounds(&bounds);
			tab_stops[0] = bounds.x0;
			tab_stops[1] = bounds.x0 + 110;
			draw_string_set_tab_stops(tab_stops, 2);
			draw_string_set_font(_terminal_font);

			for (index = count - 1; index >= 0; index--)
			{
				char string[1024];
				rectangle2d string_bounds;

				sprintf(
					string,
					"|t%d|t%s%s",
					geometry_cache_sorted_block_infos[index]->geometry_block_size,
					lruv_block_touched(xbox_geometry_cache_globals.cache, geometry_cache_sorted_block_infos[index]->runtime_cache_block_index) ? "" : "*",
					tag_get_name(geometry_cache_sorted_block_infos[index]->owner_tag_index));
				string_bounds.x0 = 10;
				string_bounds.y0 = k_geometry_cache_debug_row_height * (count - index) + 35;
				string_bounds.x1 = SHORT_MAX;
				string_bounds.y1 = SHORT_MAX;
				draw_string_set_color(global_real_argb_yellow);
				rasterizer_draw_string(&string_bounds, NULL, NULL, 0, string);
			}
		}

		draw_string_set_color(global_real_argb_white);
		draw_string_set_tab_stops(NULL, 0);
	}
}

static bool compare(long a, long b, void const *data)
{
	return ((geometry_block_info const *)a)->geometry_block_size - ((geometry_block_info const *)b)->geometry_block_size > 0;
}
