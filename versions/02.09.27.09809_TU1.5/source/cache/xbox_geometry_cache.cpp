/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/geometry_cache.h"
#include "cseries/allocation.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_windows_debug.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "data_mining/data_mining.h"
#include "game/game.h"
#include "game/game_time.h"
#include "geometry/geometry_block.h"
#include "interface/hud.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "math/color_math.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "memory/static_arrays.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"

#ifdef OPENH2_NATIVE
/* port: keep the device submission and busy query before flushing geometry. */
#include "xbox/push_buffer.h"
#else
#include <xtl.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\cache\\xbox_geometry_cache.cpp"

enum
{
	k_maximum_geometry_blocks = 512,
	k_maximum_predicted_geometry_blocks = 350,
	k_maximum_incoming_geometry_blocks = 5,

	k_geometry_cache_page_size_bits = 12,
	k_geometry_cache_page_size = 1 << k_geometry_cache_page_size_bits,

	k_geometry_cache_large_size = 7 * MEG,
	k_geometry_cache_small_size = 6 * MEG + MEG / 2,

	k_geometry_cache_locked_block_age = 5,
	k_geometry_cache_block_frame_count = 3,
	k_geometry_cache_blocked_report_milliseconds = 3,
	k_geometry_cache_stabbed_report_interval_milliseconds = 10000,
	k_geometry_cache_stab_reload_interval_milliseconds = 60000,
	k_geometry_cache_predict_error_interval_milliseconds = 30000,
	k_geometry_cache_delete_timeout_milliseconds = 30000
};

enum e_geometry_cache_usage
{
	_geometry_cache_usage_structure_bsp = 0,
	_geometry_cache_usage_structure_lightmap,
	_geometry_cache_usage_other,
	k_geometry_cache_usage_count
};

enum
{
	_geometry_cache_status_line_size = 0,
	_geometry_cache_status_line_locked,
	_geometry_cache_status_line_predicted,
	_geometry_cache_status_line_blocked,
	_geometry_cache_status_line_load,
	_geometry_cache_status_line_stab_reload,
	k_geometry_cache_status_line_count
};

enum
{
	_geometry_cache_page_structure_bsp_bit = _lruv_cache_page_custom1_bit,
	_geometry_cache_page_structure_lightmap_bit = _lruv_cache_page_custom2_bit
};

/* ---------- macros */

#define geometry_block_datum_get(index) (DATUM_GET(xbox_geometry_cache_globals.geometry_blocks, (index), geometry_block_datum))
#define geometry_predict_datum_get(index) (DATUM_GET(xbox_geometry_cache_globals.predicted_geometry, (index), s_geometry_predict_datum))

/* ---------- types */

struct geometry_block_datum :
	s_datum_header
{
	bool available;
	unsigned char priority;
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
	long cache_size;
	s_lruv_cache *cache;
	long blocking_frame_count;
	e_geometry_block_type blocking_block_type;
	long structure_block_pending_count;
	unsigned long stab_reload_time;
	bool stab_reload_pending;
};

/* ---------- prototypes */

static void geometry_cache_predict_idle(void);
static long geometry_cache_count_incoming(void);
static bool geometry_cache_block_predict(geometry_block_info *block_info);
static char const *geometry_cache_usage_get_string(e_geometry_cache_usage usage);
static e_geometry_cache_usage tag_to_usage(unsigned long group_tag);
static void geometry_cache_block_begin(long owner_tag_index);
static void geometry_cache_block_end(long owner_tag_index);
static void geometry_cache_report_stab(geometry_block_info *block_info);
static unsigned char geometry_cache_usage_block_proc(long block_index);
static bool geometry_cache_locked_block_proc(long block_index);
static void geometry_cache_delete_block_proc(long block_index);
static unsigned long geometry_cache_get_block_address(long block_index);
static long geometry_cache_allocate_block(long block_size, long minimum_age);
static char const *geometry_cache_name_block_proc(char *buffer, long buffer_size, long block_index);
static bool geometry_cache_start_loading_block(geometry_block_info *block_info, bool predicted, bool blocking, bool request_only, e_async_priority priority);
static bool geometry_cache_can_load_block(geometry_block_info *block_info);
static real_rgb_color const *geometry_lruv_render_page_usage_callback(long row, unsigned char page_usage);
static void geometry_cache_idle_profiling(void);

/* ---------- globals */

static real const k_geometry_cache_stab_reload_maximum_locked_fraction = 0.85f;

static unsigned long geometry_cache_block_start_time;
static s_xbox_geometry_cache_globals xbox_geometry_cache_globals;
static bool geometry_cache_report_blocked_time;

geometry_cache_debug_options_definition geometry_cache_debug_options = { false, false, false, false, true, false, true };

s_status_line geometry_cache_status_lines[k_geometry_cache_status_line_count];
s_status_line geometry_cache_usage_status_lines[k_geometry_cache_usage_count];

/* ---------- inline code */

inline ENUM_POSTFIX_INCREMENT(e_geometry_cache_usage)

/* ---------- code */

void geometry_cache_new(void)
{
	xbox_geometry_cache_globals.geometry_blocks = data_new("xbox geometry", k_maximum_geometry_blocks, sizeof(geometry_block_datum), 0, THIS_FILE, 192, g_normal_allocation);
	match_assert(THIS_FILE, 193, xbox_geometry_cache_globals.geometry_blocks);

	xbox_geometry_cache_globals.predicted_geometry = data_new("xbox predicted geometry", k_maximum_predicted_geometry_blocks, sizeof(s_geometry_predict_datum), 0, THIS_FILE, 199, g_normal_allocation);
	match_assert(THIS_FILE, 200, xbox_geometry_cache_globals.predicted_geometry);

	xbox_geometry_cache_globals.cache = lruv_new(
		"xbox geometry cache",
		0,
		k_geometry_cache_page_size_bits,
		k_maximum_geometry_blocks,
		geometry_cache_delete_block_proc,
		geometry_cache_locked_block_proc,
		geometry_cache_usage_block_proc,
		THIS_FILE,
		210,
		g_normal_allocation);
	lruv_debug_register(xbox_geometry_cache_globals.cache);
	match_assert(THIS_FILE, 211, xbox_geometry_cache_globals.cache);

#ifdef OPENH2_NATIVE
	/* port: the console retains the status lines across rasterizer restarts. */
	if (!geometry_cache_status_lines[0].in_use)
#endif
		status_lines_initialize(geometry_cache_status_lines, &geometry_cache_debug_options.status, k_geometry_cache_status_line_count);
#ifdef OPENH2_NATIVE
	/* port: keep the existing usage lines in the same list. */
	if (!geometry_cache_usage_status_lines[0].in_use)
#endif
		status_lines_initialize(geometry_cache_usage_status_lines, &geometry_cache_debug_options.status, k_geometry_cache_usage_count);
}

void geometry_cache_delete(void)
{
	if (xbox_geometry_cache_globals.geometry_blocks)
	{
		data_dispose(xbox_geometry_cache_globals.geometry_blocks, THIS_FILE, 227);
		xbox_geometry_cache_globals.geometry_blocks = NULL;
	}

	if (xbox_geometry_cache_globals.predicted_geometry)
	{
		data_dispose(xbox_geometry_cache_globals.predicted_geometry, THIS_FILE, 233);
		xbox_geometry_cache_globals.predicted_geometry = NULL;
	}

	if (xbox_geometry_cache_globals.cache)
	{
		lruv_delete(xbox_geometry_cache_globals.cache, THIS_FILE, 239);
		lruv_debug_unregister(xbox_geometry_cache_globals.cache);
		xbox_geometry_cache_globals.cache = NULL;
	}
}

void geometry_cache_memory_initialize(e_map_memory_configuration memory_configuration)
{
	if (xbox_geometry_cache_globals.cache)
	{
		long page_count = k_geometry_cache_small_size;
		long allocation_size = 0;

		if (map_memory_configuration_is_coop_campaign(memory_configuration))
		{
			allocation_size = k_geometry_cache_large_size;
		}
		else if (map_memory_configuration_is_campaign(memory_configuration))
		{
			allocation_size = k_geometry_cache_small_size;
		}
		else
		{
			allocation_size = k_geometry_cache_large_size;
		}

		page_count = allocation_size / k_geometry_cache_page_size;
		allocation_size = page_count << k_geometry_cache_page_size_bits;

		xbox_geometry_cache_globals.cache_base_address = (char *)_physical_memory_malloc(_memory_stage_map_configuration, "geometry cache", allocation_size, FLAG(_physical_memory_minidump_bit), THIS_FILE, 274);
		match_assert(THIS_FILE, 275, xbox_geometry_cache_globals.cache_base_address != NULL);
		xbox_geometry_cache_globals.cache_size = allocation_size;

		lruv_resize(xbox_geometry_cache_globals.cache, page_count);
		lruv_set_hole_algorithm(xbox_geometry_cache_globals.cache, _lruv_hole_algorithm_blend);
	}
}

void geometry_cache_memory_dispose(void)
{
	if (xbox_geometry_cache_globals.cache)
	{
		lruv_resize(xbox_geometry_cache_globals.cache, 0);
		physical_memory_free(xbox_geometry_cache_globals.cache_base_address);
		xbox_geometry_cache_globals.cache_base_address = NULL;
	}
}

void geometry_cache_open(void)
{
	xbox_geometry_cache_globals.blocking_frame_count = 0;
	xbox_geometry_cache_globals.stab_reload_pending = false;
	xbox_geometry_cache_globals.stab_reload_time = 0;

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
	lruv_idle(xbox_geometry_cache_globals.cache);
	geometry_cache_flush();

	if (xbox_geometry_cache_globals.geometry_blocks)
	{
		data_make_invalid(xbox_geometry_cache_globals.geometry_blocks);
	}

	if (xbox_geometry_cache_globals.predicted_geometry)
	{
		data_make_invalid(xbox_geometry_cache_globals.predicted_geometry);
	}
}

bool geometry_cache_in_use(void)
{
	return xbox_geometry_cache_globals.cache_base_address != NULL;
}

bool geometry_cache_predict(geometry_block_info *block_info)
{
	bool result = false;

	match_assert(THIS_FILE, 441, block_info);

	if (geometry_block_info_valid(block_info))
	{
		match_assert(THIS_FILE, 445, block_info->flags.test(_geometry_block_cached_bit));

		if (block_info->runtime_section_data_valid)
		{
			if (block_info->runtime_cache_block_index != NONE)
			{
				lruv_block_touch(xbox_geometry_cache_globals.cache, block_info->runtime_cache_block_index);
				result = true;
			}
			else
			{
				block_info->runtime_section_data_valid = false;
				match_assert(THIS_FILE, 458, block_info->runtime_cache_block_index != NONE);
			}
		}
		else
		{
#ifdef DEBUG
			bool found = false;
			c_data_iterator<s_geometry_predict_datum> iterator;

			iterator.begin(xbox_geometry_cache_globals.predicted_geometry);
			while (iterator.next())
			{
				if (block_info == iterator.m_datum->block_info)
				{
					match_assert(THIS_FILE, 475, !found);
					found = true;
				}
			}

			match_vassert(THIS_FILE, 479, found == block_info->flags.test(_geometry_block_predicted_bit),
				"found==TEST_FLAG(block_info->flags, _geometry_block_predicted_bit)");
#endif

			if (geometry_cache_is_blocking() && game_state_is_blocking_due_to_shitty_hard_drive())
			{
				geometry_cache_block_load(block_info);
			}
			else if (!block_info->flags.test(_geometry_block_predicted_bit))
			{
				long predict_index = datum_new(xbox_geometry_cache_globals.predicted_geometry);

				if (predict_index != NONE)
				{
					s_geometry_predict_datum *predict = geometry_predict_datum_get(predict_index);

					predict->block_info = block_info;
					block_info->flags.set(_geometry_block_predicted_bit, true);
				}
				else
				{
					static unsigned long next_error_time = 0;

					if (system_milliseconds() > next_error_time)
					{
						error(_error_silent, "failed to predict geometry (out of space)");
						next_error_time = system_milliseconds() + k_geometry_cache_predict_error_interval_milliseconds;
					}
				}
			}
		}
	}

	return result;
}

void geometry_cache_block_for_one_frame(e_geometry_block_type block_type)
{
	xbox_geometry_cache_globals.blocking_block_type = block_type;
	xbox_geometry_cache_globals.blocking_frame_count = k_geometry_cache_block_frame_count;
	xbox_geometry_cache_globals.stab_reload_time = 0;
}

void geometry_cache_update_for_render(void)
{
	if (xbox_geometry_cache_globals.blocking_frame_count > 0)
	{
		xbox_geometry_cache_globals.blocking_frame_count--;
	}
}

bool geometry_cache_is_blocking(void)
{
	bool blocking = xbox_geometry_cache_globals.blocking_frame_count > 0 &&
		xbox_geometry_cache_globals.blocking_block_type != _geometry_block_type_screenshot;
	return blocking;
}

void geometry_cache_try_and_block_if_stabbed(void)
{
	if (geometry_cache_debug_options.stab_reload && xbox_geometry_cache_globals.stab_reload_pending)
	{
		if (!geometry_cache_is_blocking() && !cinematic_in_progress() && game_in_progress() && game_is_campaign() && !game_is_networked())
		{
			unsigned long time = system_milliseconds();

			if (xbox_geometry_cache_globals.stab_reload_time == 0 || time - xbox_geometry_cache_globals.stab_reload_time >= k_geometry_cache_stab_reload_interval_milliseconds)
			{
				long page_count = lruv_get_page_count(xbox_geometry_cache_globals.cache);
				long locked_page_count = lruv_get_locked_pages(xbox_geometry_cache_globals.cache, k_geometry_cache_locked_block_age);
				real locked_fraction = (real)locked_page_count / (real)page_count;

				if (locked_fraction < k_geometry_cache_stab_reload_maximum_locked_fraction)
				{
					hud_load(false);
					geometry_cache_flush();
					geometry_cache_block_for_one_frame(_geometry_block_type_all);
					xbox_geometry_cache_globals.stab_reload_time = time;
				}
			}
		}

		xbox_geometry_cache_globals.stab_reload_pending = false;
	}
}

void geometry_cache_idle(void)
{
	if (xbox_geometry_cache_globals.cache)
	{
		if (geometry_cache_debug_options.status)
		{
			long page_count = lruv_get_page_count(xbox_geometry_cache_globals.cache);
			c_static_array<long, k_geometry_cache_usage_count> usage_sizes;
			c_data_iterator<geometry_block_datum> iterator;

			usage_sizes.set_all(0);

			iterator.begin(xbox_geometry_cache_globals.geometry_blocks);
			while (iterator.next())
			{
				geometry_block_datum *geometry = iterator.get_datum();
				unsigned long group_tag = tag_get_group_tag(geometry->block_info->owner_tag_index);
				e_geometry_cache_usage usage = tag_to_usage(group_tag);

				if (geometry_cache_locked_block_proc(iterator.get_index()))
				{
					long size = geometry->block_info->geometry_block_size;

					usage_sizes[usage] = usage_sizes[usage] + size;
				}
			}

			for (e_geometry_cache_usage usage = _geometry_cache_usage_structure_bsp; usage < k_geometry_cache_usage_count; usage++)
			{
				char const *usage_name = geometry_cache_usage_get_string(usage);
				real megabytes = (real)usage_sizes[usage] / MEG;

				geometry_cache_usage_status_lines[usage].text.print("%s = %.2f", usage_name, megabytes);
			}

			if (page_count > 0)
			{
				long locked_page_count = lruv_get_locked_pages(xbox_geometry_cache_globals.cache, k_geometry_cache_locked_block_age);
				real locked_fraction = (real)locked_page_count / ((real)page_count);

				if (geometry_cache_debug_options.status)
				{
					long page_size = k_geometry_cache_page_size;
					long size = page_size * page_count;

					geometry_cache_status_lines[_geometry_cache_status_line_size].text.print("size= %d (%.2f megs)", page_count, (real)size / MEG);
					geometry_cache_status_lines[_geometry_cache_status_line_locked].text.print("locked= %d (%.2f%%)", locked_page_count, locked_fraction);
				}
			}

			{
				unsigned long time = system_milliseconds();
				long time_remaining = xbox_geometry_cache_globals.stab_reload_time;

				if (xbox_geometry_cache_globals.stab_reload_time)
				{
					time_remaining = xbox_geometry_cache_globals.stab_reload_time - time + k_geometry_cache_stab_reload_interval_milliseconds;
				}

				if (xbox_geometry_cache_globals.stab_reload_pending)
				{
					if (time_remaining > 0)
					{
						geometry_cache_status_lines[_geometry_cache_status_line_stab_reload].text.print("stab reload time: %d ms", time_remaining);
					}
					else
					{
						geometry_cache_status_lines[_geometry_cache_status_line_stab_reload].text.print("stab reload time: blocked on cache");
					}
				}
				else
				{
					if (time_remaining > 0)
					{
						geometry_cache_status_lines[_geometry_cache_status_line_stab_reload].text.print("stab reload time: (readying) %d ms", time_remaining);
					}
					else
					{
						geometry_cache_status_lines[_geometry_cache_status_line_stab_reload].text.print("stab reload time: ready");
					}
				}
			}
		}

		lruv_idle(xbox_geometry_cache_globals.cache);

		if (!has_cached_exception())
		{
			geometry_cache_predict_idle();
			geometry_cache_idle_profiling();
			geometry_cache_try_and_block_if_stabbed();
		}
	}
}

static void geometry_cache_predict_idle(void)
{
	s_data_array *data = xbox_geometry_cache_globals.predicted_geometry;

	if (data->valid && !async_busy_hint())
	{
		static bool last_prediction_empty = true;
		long incoming_count = geometry_cache_count_incoming();
		long const maximum_incoming_count = k_maximum_incoming_geometry_blocks;
		c_data_iterator<s_geometry_predict_datum> iterator;
		bool prediction_empty = xbox_geometry_cache_globals.predicted_geometry->actual_count == 0;

		if (!last_prediction_empty && prediction_empty && geometry_cache_debug_options.block_warning)
		{
			console_printf("finished prediction");
		}
		last_prediction_empty = prediction_empty;

		if (geometry_cache_debug_options.status)
		{
			geometry_cache_status_lines[_geometry_cache_status_line_predicted].text.print("predicted %d", xbox_geometry_cache_globals.predicted_geometry->actual_count);
		}

		iterator.begin(xbox_geometry_cache_globals.predicted_geometry);
		while (iterator.next() && incoming_count < maximum_incoming_count)
		{
			s_geometry_predict_datum *predict_datum = iterator.get_datum();

			match_assert(THIS_FILE, 422, predict_datum->block_info!=NULL);
			match_vassert(THIS_FILE, 423, predict_datum->block_info->flags.test(_geometry_block_predicted_bit),
				"TEST_FLAG(predict_datum->block_info->flags, _geometry_block_predicted_bit)");
			geometry_cache_block_predict(iterator.get_datum()->block_info);
			predict_datum->block_info->flags.set(_geometry_block_predicted_bit, false);
			datum_delete(xbox_geometry_cache_globals.predicted_geometry, iterator.get_index());
			incoming_count++;
		}
	}
}

static long geometry_cache_count_incoming(void)
{
	long count = 0;

	if (xbox_geometry_cache_globals.predicted_geometry->valid)
	{
		c_data_iterator<geometry_block_datum> iterator;

		iterator.begin(xbox_geometry_cache_globals.geometry_blocks);
		while (iterator.next())
		{
			if (!iterator.get_datum()->available)
			{
				count++;
			}
		}
	}

	return count;
}

static bool geometry_cache_block_predict(geometry_block_info *block_info)
{
	return _geometry_cache_block_query(block_info, FLAG(_geometry_cache_query_load_bit) | FLAG(_geometry_cache_query_predict_bit));
}

static char const *geometry_cache_usage_get_string(e_geometry_cache_usage usage)
{
	char const *string = "<unknown>";

	switch (usage)
	{
		case _geometry_cache_usage_structure_bsp:
			string = "structure bsp";
			break;
		case _geometry_cache_usage_structure_lightmap:
			string = "structure lightmap";
			break;
		case _geometry_cache_usage_other:
			string = "other";
			break;
	}

	return string;
}

static e_geometry_cache_usage tag_to_usage(unsigned long group_tag)
{
	e_geometry_cache_usage usage = _geometry_cache_usage_other;

	switch (group_tag)
	{
		case STRUCTURE_BSP_TAG:
			usage = _geometry_cache_usage_structure_bsp;
			break;
		case STRUCTURE_LIGHTMAP_TAG:
			usage = _geometry_cache_usage_structure_lightmap;
			break;
		default:
			usage = _geometry_cache_usage_other;
			break;
	}

	return usage;
}

void geometry_cache_block_new(geometry_block_info *block_info)
{
	match_assert(THIS_FILE, 693, block_info);

	block_info->runtime_cache_block_index = NONE;
	block_info->runtime_section_data_valid = false;
}

void geometry_cache_block_delete(geometry_block_info *block_info)
{
	match_assert(THIS_FILE, 705, block_info);

	if (block_info->flags.test(_geometry_block_predicted_bit))
	{
		c_data_iterator<s_geometry_predict_datum> iterator;
		iterator.begin(xbox_geometry_cache_globals.predicted_geometry);
		while (iterator.next())
		{
			if (block_info == iterator.get_datum()->block_info)
			{
				datum_delete(xbox_geometry_cache_globals.predicted_geometry, iterator.get_index());
				break;
			}
		}
	}

#ifdef DEBUG
	if (xbox_geometry_cache_globals.predicted_geometry->valid)
	{
		c_data_iterator<s_geometry_predict_datum> predicted_iterator;
		predicted_iterator.begin(xbox_geometry_cache_globals.predicted_geometry);
		while (predicted_iterator.next())
		{
			match_assert(THIS_FILE, 734, block_info!=predicted_iterator.m_datum->block_info);
		}
	}
#endif
	block_info->flags.set(_geometry_block_predicted_bit, false);

	if (block_info->runtime_cache_block_index != NONE)
	{
		lruv_block_delete(xbox_geometry_cache_globals.cache, block_info->runtime_cache_block_index);
		block_info->runtime_cache_block_index = NONE;
		block_info->runtime_section_data_valid = false;
	}
}

void geometry_cache_set_blocking(bool blocking)
{
	geometry_cache_debug_options.never_block = !blocking;
}

bool _geometry_cache_block_query(geometry_block_info *block_info, long flags)
{
	static profile_section profile_section_geometry_cache_block_query = { "geometry_cache_block_query", NONE, true };
	c_profile_section_scoped section(&profile_section_geometry_cache_block_query);
	bool result = false;

	if (block_info->runtime_section_data_valid)
	{
		lruv_block_touch(xbox_geometry_cache_globals.cache, block_info->runtime_cache_block_index);
		result = true;
	}
	else if (geometry_block_info_valid(block_info))
	{
		bool predicted = TEST_BIT(flags, _geometry_cache_query_predict_bit);
		bool blocking = TEST_BIT(flags, _geometry_cache_query_block_bit);
		bool load = TEST_BIT(flags, _geometry_cache_query_load_bit);
		bool important = TEST_BIT(flags, _geometry_cache_query_important_bit);
		bool request_only = false;
		bool structure_geometry = false;
		unsigned long group_tag = tag_get_group_tag(block_info->owner_tag_index);
		e_async_priority priority;

		switch (group_tag)
		{
			case STRUCTURE_BSP_TAG:
				structure_geometry = true;
				break;
			case STRUCTURE_LIGHTMAP_TAG:
				structure_geometry = true;
				break;
		}

		if (geometry_cache_debug_options.never_block)
		{
			blocking = false;
		}

		if (xbox_geometry_cache_globals.blocking_frame_count > 0 && load && !predicted && !blocking)
		{
			if (xbox_geometry_cache_globals.blocking_block_type == _geometry_block_type_screenshot)
			{
				blocking = true;
			}
			else if (xbox_geometry_cache_globals.blocking_block_type == _geometry_block_type_all)
			{
				request_only = true;
			}
			else if (xbox_geometry_cache_globals.blocking_block_type == _geometry_block_type_bsp_geometry && structure_geometry)
			{
				request_only = true;
			}

			if (xbox_geometry_cache_globals.blocking_frame_count == 1 && request_only)
			{
				blocking = true;
			}
		}

		if (request_only)
		{
			priority = _async_priority_important_non_blocking;
		}
		else if (blocking)
		{
			priority = _async_priority_blocking_render;
		}
		else if (important)
		{
			priority = _async_priority_very_important_non_blocking;
		}
		else if (predicted)
		{
			priority = _async_priority_predicted;
		}
		else
		{
			priority = _async_priority_important_non_blocking;
		}

		match_assert(THIS_FILE, 909, load || !blocking);
		match_assert(THIS_FILE, 912, xbox_geometry_cache_globals.cache_base_address != NULL);

		if (block_info->runtime_cache_block_index == NONE && load)
		{
			geometry_cache_start_loading_block(block_info, predicted, blocking, request_only, priority);
		}

		if (block_info->runtime_cache_block_index != NONE)
		{
			geometry_block_datum *geometry = geometry_block_datum_get(block_info->runtime_cache_block_index);
			bool volatile *available = &geometry->available;
			bool loaded = *available;

			lruv_block_touch(xbox_geometry_cache_globals.cache, block_info->runtime_cache_block_index);

			if (!loaded)
			{
				if (priority > geometry->priority)
				{
					async_task_change_priority(geometry->geometry_block_task_id, _async_priority_blocking_render);
					geometry->priority = priority;
				}

				if (blocking)
				{
					if (geometry_cache_debug_options.status)
					{
						geometry_cache_status_lines[_geometry_cache_status_line_blocked].text.print("block %s", tag_name_strip_path(tag_get_name(block_info->owner_tag_index)));
					}

					if (geometry_cache_debug_options.block_warning)
					{
						console_warning("%s", tag_get_name(block_info->owner_tag_index));
						error(_error_delayed, "geometry cache block: %s", tag_get_name(block_info->owner_tag_index));
					}

					geometry_cache_block_begin(block_info->owner_tag_index);
					async_yield_until_done_attributed(available, true, _yield_for_geometry_cache);
					geometry_cache_block_end(block_info->owner_tag_index);
				}
			}

			if (*available)
			{
				result = true;
			}
		}
		else if (!predicted && load)
		{
			xbox_geometry_cache_globals.stab_reload_pending = true;
		}

		if (!result)
		{
			if (blocking)
			{
				geometry_cache_report_stab(block_info);
			}
			else if (load && block_info->runtime_cache_block_index == NONE)
			{
				if (geometry_cache_debug_options.block_warning)
				{
					console_warning("precache failed: %s", tag_get_name(block_info->owner_tag_index));
					error(_error_delayed, "geometry cache precache failed: %s", tag_get_name(block_info->owner_tag_index));
				}
			}
		}

		if (!result && structure_geometry)
		{
			xbox_geometry_cache_globals.structure_block_pending_count++;
		}

		if (result)
		{
			long block_index = block_info->runtime_cache_block_index;
			unsigned long block_address = lruv_block_get_address(xbox_geometry_cache_globals.cache, block_index);
			byte const *base_address = (byte const *)xbox_geometry_cache_globals.cache_base_address + block_address + k_geometry_cache_page_size;

#ifdef DEBUG
			result = geometry_section_verify_block(block_info, block_info->geometry_block_size, base_address);
			if (!result)
			{
				match_vassert(THIS_FILE, 1020, false, g_temporary_string.print("%s has bad cached geometry:%p:%p", tag_get_name(block_info->owner_tag_index), block_info, base_address));
			}
#endif

			if (result && !block_info->runtime_section_data_valid)
			{
				geometry_section_reconstruct_from_block(block_info, block_info->geometry_block_size, base_address);
				block_info->runtime_section_data_valid = true;
			}
		}
	}

#ifdef DEBUG
	if (!result && geometry_cache_debug_options.debug_display)
	{
		c_static_string<256> string;

		string.print("geometry missing: %s", tag_name_strip_path(tag_get_name(block_info->owner_tag_index)));
		status_printf(string);
	}
#endif

	return result;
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

		if (data_mine_tracking_event(_event_file_upload))
		{
			data_mine_upload_file(tag_name, "d:\\geometry_stabbed.txt");
		}
	}
}

void geometry_cache_flush(void)
{
	if (xbox_geometry_cache_globals.cache)
	{
		IDirect3DDevice8_KickPushBuffer(global_d3d_device);
		IDirect3DDevice8_IsBusy(global_d3d_device);
		lruv_flush(xbox_geometry_cache_globals.cache);

		if (xbox_geometry_cache_globals.predicted_geometry->valid)
		{
			c_data_iterator<s_geometry_predict_datum> iterator;
			iterator.begin(xbox_geometry_cache_globals.predicted_geometry);
			while (iterator.next())
			{
				s_geometry_predict_datum *predict_datum = iterator.get_datum();

				match_assert(THIS_FILE, 1074, predict_datum->block_info!=NULL);
				match_vassert(THIS_FILE, 1075, predict_datum->block_info->flags.test(_geometry_block_predicted_bit),
					"TEST_FLAG(predict_datum->block_info->flags, _geometry_block_predicted_bit)");
				predict_datum->block_info->flags.set(_geometry_block_predicted_bit, false);
				datum_delete(xbox_geometry_cache_globals.predicted_geometry, iterator.get_index());
			}
		}
	}
}

void geometry_cache_flush_tag(long owner_tag_index)
{
	IDirect3DDevice8_KickPushBuffer(global_d3d_device);
	IDirect3DDevice8_IsBusy(global_d3d_device);

	if (xbox_geometry_cache_globals.geometry_blocks && xbox_geometry_cache_globals.geometry_blocks->valid)
	{
		c_data_iterator<geometry_block_datum> iterator;
		c_data_iterator<s_geometry_predict_datum> predict_iterator;

		iterator.begin(xbox_geometry_cache_globals.geometry_blocks);
		while (iterator.next())
		{
			geometry_block_datum *geometry = iterator.get_datum();

			if (geometry->block_info->owner_tag_index == owner_tag_index)
			{
				geometry_cache_block_delete(geometry->block_info);
			}
		}

		predict_iterator.begin(xbox_geometry_cache_globals.predicted_geometry);
		while (predict_iterator.next())
		{
			if (predict_iterator.get_datum()->block_info->owner_tag_index == owner_tag_index)
			{
				datum_delete(xbox_geometry_cache_globals.predicted_geometry, predict_iterator.get_index());
			}
		}
	}
}

void geometry_cache_get_base_address_and_size(void **base_address, long *size)
{
	match_assert(THIS_FILE, 1127, base_address);
	match_assert(THIS_FILE, 1128, size);

	if (xbox_geometry_cache_globals.cache_base_address && xbox_geometry_cache_globals.cache_size > 0)
	{
		*base_address = xbox_geometry_cache_globals.cache_base_address;
		*size = xbox_geometry_cache_globals.cache_size;
	}
}

void geometry_cache_clear_structure_block_pending_count(void)
{
	xbox_geometry_cache_globals.structure_block_pending_count = 0;
}

long geometry_cache_get_structure_block_pending_count(void)
{
	return xbox_geometry_cache_globals.structure_block_pending_count;
}

static unsigned char geometry_cache_usage_block_proc(long block_index)
{
	unsigned char page_usage = 0;
	geometry_block_datum *geometry = geometry_block_datum_get(block_index);
	unsigned long geometry_group_tag;

	match_assert(THIS_FILE, 1165, geometry->block_info);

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
	long block_age = lruv_block_get_age(xbox_geometry_cache_globals.cache, block_index);
	bool locked = false;

	if (block_age == 0)
	{
		locked = true;
	}
	else if (!geometry->available)
	{
		locked = true;
	}
	else if (block_age < k_geometry_cache_locked_block_age && geometry->block_info->runtime_section_data_valid)
	{
		unsigned long block_address = lruv_block_get_address(xbox_geometry_cache_globals.cache, block_index);
		byte const *base_address = (byte const *)xbox_geometry_cache_globals.cache_base_address + block_address + k_geometry_cache_page_size;

		locked = geometry_section_block_in_use(geometry->block_info, geometry->block_info->geometry_block_size, base_address);
	}

	return locked;
}

static void geometry_cache_delete_block_proc(long block_index)
{
	geometry_block_datum *geometry = geometry_block_datum_get(block_index);

	if (geometry->block_info)
	{
#ifdef DEBUG
		unsigned long start_time = system_milliseconds();
#endif

		if (lruv_block_touched(xbox_geometry_cache_globals.cache, block_index))
		{
			lruv_block_set_age(xbox_geometry_cache_globals.cache, block_index, 1);
		}

		while (geometry_cache_locked_block_proc(block_index))
		{
			async_idle();

			if (geometry->block_info->runtime_section_data_valid)
			{
				unsigned long block_address = lruv_block_get_address(xbox_geometry_cache_globals.cache, block_index);
				byte const *base_address = (byte const *)xbox_geometry_cache_globals.cache_base_address + block_address + k_geometry_cache_page_size;

				geometry_section_block_until_idle(geometry->block_info, geometry->block_info->geometry_block_size, base_address);
			}

			match_vassert(THIS_FILE, 1252, lruv_block_get_age(xbox_geometry_cache_globals.cache, block_index) != 0, "attempted to delete a block that was used this frame");
			match_vassert(THIS_FILE, 1253, system_milliseconds() - start_time <= k_geometry_cache_delete_timeout_milliseconds, "geometry cache spinlock on deletion!");
		}

		if (geometry->block_info->runtime_section_data_valid)
		{
			unsigned long block_address = lruv_block_get_address(xbox_geometry_cache_globals.cache, block_index);
			byte const *base_address = (byte const *)xbox_geometry_cache_globals.cache_base_address + block_address + k_geometry_cache_page_size;

			geometry_section_release_block(geometry->block_info, geometry->block_info->geometry_block_size, base_address);
			geometry->block_info->runtime_section_data_valid = false;
		}

		if (geometry->block_info)
		{
			unsigned long block_address = lruv_block_get_address(xbox_geometry_cache_globals.cache, block_index);
			long block_size = align_up(geometry->block_info->geometry_block_size, k_geometry_cache_page_size_bits);
			memory_set_protection(xbox_geometry_cache_globals.cache_base_address + block_address,
				block_size + 2 * k_geometry_cache_page_size, _memory_protection_readonly);
		}

		match_assert(THIS_FILE, 1282, geometry->block_info->runtime_cache_block_index==block_index);
		geometry->block_info->runtime_cache_block_index = NONE;
	}

	datum_delete(xbox_geometry_cache_globals.geometry_blocks, block_index);
}

static char const *geometry_cache_name_block_proc(char *buffer, long buffer_size, long block_index)
{
	geometry_block_datum *geometry = geometry_block_datum_get(block_index);

	match_assert(THIS_FILE, 1300, geometry->block_info);
	csstrnzcpy(buffer, tag_get_name(geometry->block_info->owner_tag_index), buffer_size);

	return buffer;
}

/* The cache keeps a read-only page on either side of the section data. */
static unsigned long geometry_cache_get_block_address(long block_index)
{
	return lruv_block_get_address(xbox_geometry_cache_globals.cache, block_index) + k_geometry_cache_page_size;
}

static long geometry_cache_allocate_block(long block_size, long minimum_age)
{
	long aligned_size = align_up(block_size, k_geometry_cache_page_size_bits);
	long block_index = lruv_block_new(xbox_geometry_cache_globals.cache, aligned_size + 2 * k_geometry_cache_page_size, minimum_age);

	if (block_index != NONE)
	{
		unsigned long block_address = lruv_block_get_address(xbox_geometry_cache_globals.cache, block_index);
		char *address = xbox_geometry_cache_globals.cache_base_address + block_address;
		memory_set_protection(address, k_geometry_cache_page_size, _memory_protection_readonly);
		address += k_geometry_cache_page_size;
		memory_set_protection(address, aligned_size, _memory_protection_readwrite);
		address += aligned_size;
		memory_set_protection(address, k_geometry_cache_page_size, _memory_protection_readonly);
	}

	return block_index;
}

static bool geometry_cache_start_loading_block(geometry_block_info *block_info, bool predicted, bool blocking, bool request_only, e_async_priority priority)
{
	bool result = false;

	if (geometry_cache_can_load_block(block_info))
	{
		match_vassert(THIS_FILE, 1369, block_info->geometry_block_offset != NONE && block_info->geometry_block_size > 0, "tried to load invalid geometry cache block");
		match_vassert(THIS_FILE, 1370, block_info->flags.test(_geometry_block_cached_bit), "geometry cache block has not been cached properly");

		bool important = blocking || request_only;
		long cache_block_index = geometry_cache_allocate_block(block_info->geometry_block_size, important ? 1 : k_geometry_cache_locked_block_age);
		if (cache_block_index != NONE)
		{
			unsigned long block_address = geometry_cache_get_block_address(cache_block_index);
			char *base_address = xbox_geometry_cache_globals.cache_base_address + block_address;
			long l_base_address = (long)base_address;
			long l_start = (long)xbox_geometry_cache_globals.cache_base_address;
			long l_end = l_start + (lruv_get_page_count(xbox_geometry_cache_globals.cache) << k_geometry_cache_page_size_bits);
			long new_geometry_index;
			geometry_block_datum *geometry;

			match_assert(THIS_FILE, 1385, xbox_geometry_cache_globals.cache_base_address != NULL);
			match_assert(THIS_FILE, 1386, l_base_address >= l_start);
			match_assert(THIS_FILE, 1387, (l_base_address + cache_file_round_up_read_size(block_info->geometry_block_size)) <= l_end);
			match_assert(THIS_FILE, 1388, physical_memory_range_writable(base_address, block_info->geometry_block_size));

			new_geometry_index = datum_new_at_index(xbox_geometry_cache_globals.geometry_blocks, cache_block_index);
			geometry = geometry_block_datum_get(new_geometry_index);
			match_assert(THIS_FILE, 1395, new_geometry_index==cache_block_index);

			geometry->block_info = block_info;
			geometry->block_info->runtime_cache_block_index = cache_block_index;
			geometry->block_info->runtime_section_data_valid = false;

			geometry->geometry_block_task_id = cache_file_read(
				block_info->owner_tag_index,
				block_info->geometry_block_offset,
				cache_file_round_up_read_size(block_info->geometry_block_size),
				base_address,
				&geometry->available,
				_async_category_cache_file_geometry,
				priority);
			match_assert(THIS_FILE, 1416, geometry->geometry_block_task_id != INVALID_ASYNC_TASK_ID);

			geometry->priority = priority;
			match_assert(THIS_FILE, 1420, geometry->priority == priority);

			result = true;
		}
	}

	return result;
}

static bool geometry_cache_can_load_block(geometry_block_info *block_info)
{
#ifdef OPENH2_NATIVE
	/* port: leave both protection pages outside the rounded transfer. */
	if (!block_info || !xbox_geometry_cache_globals.cache || !xbox_geometry_cache_globals.cache_base_address ||
		block_info->geometry_block_offset == NONE || !block_info->flags.test(_geometry_block_cached_bit))
		return false;

	long capacity = xbox_geometry_cache_globals.cache_size;
	long size = block_info->geometry_block_size;
	if (capacity <= 2 * k_geometry_cache_page_size || capacity > k_geometry_cache_large_size ||
		size <= 0 || size > capacity - 2 * k_geometry_cache_page_size)
		return false;

	long allocation = align_up(size, k_geometry_cache_page_size_bits);
	long transfer = cache_file_round_up_read_size(size);
	long offset = cache_file_offset_make_not_shared(block_info->geometry_block_offset);
	return allocation <= capacity - 2 * k_geometry_cache_page_size && transfer >= size &&
		transfer <= allocation && cache_file_round_up_read_size(offset) == offset;
#else
	bool result = true;

	return result;
#endif
}

void geometry_cache_list_print_string(char *buffer, long buffer_size, long block_index)
{
	geometry_block_datum *geometry = geometry_block_datum_get(block_index);

	csnzprintf(buffer, buffer_size, "%s", tag_get_name(geometry->block_info->owner_tag_index));
}

void geometry_cache_debug_render(void)
{
	if (true)
	{
		if (geometry_cache_debug_options.display_cache_graph)
		{
			lruv_render_page_usage(xbox_geometry_cache_globals.cache, "geometry cache:", geometry_lruv_render_page_usage_callback, 2, 100);
		}

		if (geometry_cache_debug_options.display_cache_list)
		{
			lruv_render_page_list(xbox_geometry_cache_globals.cache, "geometry list", geometry_cache_list_print_string);
		}
	}
}

static real_rgb_color const *geometry_lruv_render_page_usage_callback(long row, unsigned char page_usage)
{
	real_rgb_color const *color = NULL;

	switch (row)
	{
		case 0:
			if (TEST_BIT(page_usage, _lruv_cache_page_usage_allocated_bit))
			{
				if (TEST_BIT(page_usage, _geometry_cache_page_structure_bsp_bit))
				{
					color = global_real_rgb_red;
				}
				else if (TEST_BIT(page_usage, _geometry_cache_page_structure_lightmap_bit))
				{
					color = global_real_rgb_orange;
				}
				else if (TEST_BIT(page_usage, _lruv_cache_page_usage_allocated_bit))
				{
					color = global_real_rgb_yellow;
				}
			}
			else
			{
				color = global_real_rgb_grey;
			}
			break;
		case 1:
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
			break;
	}

	return color;
}

long geometry_cache_get_locked_size(void)
{
	long page_size = k_geometry_cache_page_size;
	long locked_page_count = lruv_get_locked_pages(xbox_geometry_cache_globals.cache, k_geometry_cache_locked_block_age);

	return page_size * locked_page_count;
}

static void geometry_cache_idle_profiling(void)
{
	long page_count = lruv_get_page_count(xbox_geometry_cache_globals.cache);

	if (geometry_cache_debug_options.status && page_count > 0)
	{
		long total_allocated_size = 0;
		long total_block_size = 0;
		c_data_iterator<geometry_block_datum> iterator;

		iterator.begin(xbox_geometry_cache_globals.geometry_blocks);
		while (iterator.next())
		{
			geometry_block_datum *geometry = iterator.get_datum();

			total_block_size += geometry->block_info->geometry_block_size;
			total_allocated_size += align_up(geometry->block_info->geometry_block_size, k_geometry_cache_page_size_bits);
		}

		if (total_allocated_size)
		{
			geometry_cache_status_lines[_geometry_cache_status_line_load].text.print(
				"geometry cache load: %d%% (%.1fk/%.1fk)",
				100 * total_block_size / total_allocated_size,
				total_block_size / 1024.0f,
				total_allocated_size / 1024.0f);
		}
		else
		{
			geometry_cache_status_lines[_geometry_cache_status_line_load].text.clear();
		}
	}
}
