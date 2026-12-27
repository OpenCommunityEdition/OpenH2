/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#ifndef TAG_BUILD
#include "cache/cache_files_windows.h"
#endif
#include "cache/geometry_cache.h"
#ifndef TAG_BUILD
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#endif
#include "cseries/cseries_windows.h"
#ifndef TAG_BUILD
#include "cseries/debug_memory.h"
#endif
#include "cseries/profile.h"
#include "cseries/threads.h"
#ifndef TAG_BUILD
#include "data_mining/data_mining.h"
#include "effects/particle_model_definitions.h"
#endif
#include "decorators/decorators.h"
#ifndef TAG_BUILD
#include "game/game_time.h"
#include "geometry/geometry_block.h"
#include "geometry/geometry_definitions_new.h"
#include "interface/terminal.h"
#endif
#include "main/console.h"
#ifndef TAG_BUILD
#include "math/color_math.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "memory/static_arrays.h"
#endif
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "rasterizer/rasterizer_globals.h"
#ifdef TAG_BUILD
#include "tag_files/tag_field_values.h"
#else
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "render/render_water.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_files.h"
#endif
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef TAG_BUILD
#include <new>
#endif

/* ---------- constants */

#define THIS_FILE "..\\cache\\pc_geometry_cache.cpp"

enum
{
	k_maximum_d3d_buffer_count = 100000,

	/* how long the buffers of the old map live on */
	k_old_buffers_frame_count = 100,
	k_old_buffers_milliseconds = 100000,
	k_old_buffers_sleep_milliseconds = 1000,

	k_debug_memory_line_count = 9
};

#ifndef TAG_BUILD
enum
{
	k_maximum_geometry_blocks = SHORT_MAX,

	k_geometry_cache_page_size_bits = 12,
	k_geometry_cache_page_size = 1 << k_geometry_cache_page_size_bits,
	k_geometry_cache_size = 128 * MEG,

	k_geometry_cache_locked_block_age = 5,
	k_geometry_cache_blocked_report_milliseconds = 3,
	k_geometry_cache_stabbed_report_interval_milliseconds = 10000,
	k_geometry_cache_stab_reload_interval_milliseconds = 60000,
	k_geometry_cache_delete_timeout_milliseconds = 30000
};

enum
{
	_geometry_cache_page_structure_bsp_bit = _lruv_cache_page_custom1_bit,
	_geometry_cache_page_structure_lightmap_bit = _lruv_cache_page_custom2_bit
};
#endif

/* The lines of geometry_cache_status_lines and geometry_cache_usage_status_lines, those of 2004. */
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

enum e_geometry_cache_usage
{
	_geometry_cache_usage_structure_bsp = 0,
	_geometry_cache_usage_structure_lightmap,
	_geometry_cache_usage_other,
	k_geometry_cache_usage_count
};

/* ---------- macros */

#ifndef TAG_BUILD
#define geometry_block_datum_get(index) (DATUM_GET(pc_geometry_cache_globals.geometry_blocks, (index), geometry_block_datum))
#endif

/* ---------- types */

/* The beginning of the structure in cseries/debug_memory.cpp. */
struct s_debug_memory_globals
{
	unsigned long header_signature;
	long current_heap_size;
	long current_nonheap_size;
	long largest_heap_size;
	long largest_nonheap_size;
};

#ifndef TAG_BUILD
struct geometry_block_datum :
	s_datum_header
{
	bool available;
	unsigned char priority;
	long geometry_block_task_id;
	geometry_block_info *block_info;
};

struct s_pc_geometry_cache_globals
{
	s_data_array *geometry_blocks;
	char *cache_base_address;
	long cache_base_address_allocation_size;
	s_lruv_cache *cache;
	long blocking_frame_count;
	e_geometry_block_type blocking_block_type;
	long structure_block_pending_count;
	unsigned long stab_reload_time;
	bool stab_reload_pending;
};
#endif

/* ---------- prototypes */

static unsigned long __stdcall geometry_cache_free_old_buffers(void *parameter);
#ifndef TAG_BUILD
static char const *geometry_cache_usage_get_string(e_geometry_cache_usage usage);
static e_geometry_cache_usage tag_to_usage(unsigned long group_tag);
static void geometry_cache_block_begin(long owner_tag_index);
static void geometry_cache_block_end(long owner_tag_index);
static void geometry_cache_report_stab(geometry_block_info *block_info);
static unsigned char geometry_cache_usage_block_proc(long block_index);
static bool geometry_cache_locked_block_proc(long block_index);
static void geometry_cache_delete_block_proc(long block_index);
static char const *geometry_cache_name_block_proc(char *buffer, long buffer_size, long block_index);
static unsigned long geometry_cache_block_get_offset(long block_index);
static long geometry_cache_block_allocate(long size, long minimum_age);
static bool geometry_cache_start_loading_block(geometry_block_info *block_info, bool blocking, bool request_only, e_async_priority priority);
static bool geometry_cache_can_load_block(geometry_block_info *block_info);
static real_rgb_color const *geometry_lruv_render_page_usage_callback(long row, unsigned char page_usage);
void geometry_section_create_index_buffer(geometry_section *section);
#endif

/* ---------- globals */

/* cseries/debug_memory.cpp; the names of the last two are ours */
extern s_debug_memory_globals debug_memory_globals;
extern bool debug_memory_display_lines;
extern s_status_line debug_memory_lines[k_debug_memory_line_count];

/* rasterizer/dx9/rasterizer_dx9_main.cpp */
extern IDirect3DVertexBuffer9 *global_d3d_vertex_buffers[k_maximum_d3d_buffer_count];
extern IDirect3DIndexBuffer9 *global_d3d_index_buffers[k_maximum_d3d_buffer_count];
extern long global_d3d_vertex_buffer_count;
extern long global_d3d_index_buffer_count;
extern long g_index_buffer_next_index;
extern HANDLE g_rasterizer_loading_thread;

#ifndef TAG_BUILD
static unsigned long geometry_cache_block_start_time;
static s_pc_geometry_cache_globals pc_geometry_cache_globals;

/* The name is ours. */
static bool g_geometry_cache_index_buffers_created;
bool g_geometry_cache_flushing;
static bool geometry_cache_report_blocked_time;
#endif

geometry_cache_debug_options_definition geometry_cache_debug_options = { false, false, false, false, false, false, false };

/* The names are ours. */
static IDirect3DVertexBuffer9 **g_old_vertex_buffers;
static long g_old_vertex_buffer_count;
static IDirect3DIndexBuffer9 **g_old_index_buffers;
static long g_old_index_buffer_count;
static unsigned long g_old_buffers_start_milliseconds;
static bool g_geometry_cache_unused_flag;
static bool volatile g_free_old_buffers_running;
static HANDLE g_free_old_buffers_thread;

/* Nothing uses these two any more. */
s_status_line geometry_cache_status_lines[k_geometry_cache_status_line_count];
s_status_line geometry_cache_usage_status_lines[k_geometry_cache_usage_count];

#ifndef TAG_BUILD

/* ---------- inline code */

inline ENUM_POSTFIX_INCREMENT(e_geometry_cache_usage)

/* ---------- code */

void geometry_cache_new(void)
{
	status_lines_initialize(debug_memory_lines, &debug_memory_display_lines, k_debug_memory_line_count);

	pc_geometry_cache_globals.geometry_blocks = data_new("pc geometry", k_maximum_geometry_blocks, sizeof(geometry_block_datum), 0, THIS_FILE, 231, g_normal_allocation);
	match_assert(THIS_FILE, 232, pc_geometry_cache_globals.geometry_blocks);

	pc_geometry_cache_globals.cache = lruv_new(
		"pc geometry cache",
		0,
		k_geometry_cache_page_size_bits,
		k_maximum_geometry_blocks,
		geometry_cache_delete_block_proc,
		geometry_cache_locked_block_proc,
		geometry_cache_usage_block_proc,
		THIS_FILE,
		242,
		g_normal_allocation);
	match_assert(THIS_FILE, 243, pc_geometry_cache_globals.cache);

	status_lines_initialize(geometry_cache_status_lines, &geometry_cache_debug_options.status, k_geometry_cache_status_line_count);
	status_lines_initialize(geometry_cache_usage_status_lines, &geometry_cache_debug_options.status, k_geometry_cache_usage_count);
}

void geometry_cache_delete(void)
{
	if (pc_geometry_cache_globals.geometry_blocks)
	{
		data_dispose(pc_geometry_cache_globals.geometry_blocks, THIS_FILE, 258);
		pc_geometry_cache_globals.geometry_blocks = NULL;
	}

	if (pc_geometry_cache_globals.cache)
	{
		lruv_delete(pc_geometry_cache_globals.cache, THIS_FILE, 264);
		pc_geometry_cache_globals.cache = NULL;
	}
}

void geometry_cache_memory_initialize(e_map_memory_configuration memory_configuration)
{
	if (pc_geometry_cache_globals.cache && !pc_geometry_cache_globals.cache_base_address)
	{
		pc_geometry_cache_globals.cache_base_address = (char *)_physical_memory_malloc(_memory_stage_map_configuration, "geometry cache", k_geometry_cache_size, FLAG(_physical_memory_minidump_bit), THIS_FILE, 294);
		match_assert(THIS_FILE, 295, pc_geometry_cache_globals.cache_base_address != NULL);
		pc_geometry_cache_globals.cache_base_address_allocation_size = k_geometry_cache_size;

		lruv_resize(pc_geometry_cache_globals.cache, k_geometry_cache_size / k_geometry_cache_page_size);
		lruv_set_hole_algorithm(pc_geometry_cache_globals.cache, _lruv_hole_algorithm_blend);
	}
}

void geometry_cache_memory_dispose(void)
{
	if (pc_geometry_cache_globals.cache)
	{
		lruv_resize(pc_geometry_cache_globals.cache, 0);
		match_physical_memory_free(THIS_FILE, 317, pc_geometry_cache_globals.cache_base_address);
		pc_geometry_cache_globals.cache_base_address = NULL;
	}
}

void geometry_cache_open(void)
{
	pc_geometry_cache_globals.blocking_frame_count = 0;
	pc_geometry_cache_globals.stab_reload_pending = false;
	pc_geometry_cache_globals.stab_reload_time = 0;

	if (pc_geometry_cache_globals.geometry_blocks)
	{
		data_make_valid(pc_geometry_cache_globals.geometry_blocks);
	}
}

static unsigned long __stdcall geometry_cache_free_old_buffers(void *parameter)
{
	long buffer_index;

	if (g_rasterizer_loading_thread)
	{
		while (g_free_old_buffers_running && WaitForSingleObject(g_rasterizer_loading_thread, k_old_buffers_sleep_milliseconds) == WAIT_TIMEOUT)
		{
		}

		if (g_free_old_buffers_running)
		{
			__int64 start_frame_index = rasterizer_globals.frame_index;

			while (rasterizer_globals.frame_index - start_frame_index < k_old_buffers_frame_count && g_free_old_buffers_running)
			{
				sleep(k_old_buffers_sleep_milliseconds);
			}
		}
	}
	else
	{
		while (system_milliseconds() - g_old_buffers_start_milliseconds < k_old_buffers_milliseconds && g_free_old_buffers_running)
		{
			sleep(k_old_buffers_sleep_milliseconds);
		}
	}

	for (buffer_index = 0; buffer_index < g_old_index_buffer_count; buffer_index++)
	{
		g_old_index_buffers[buffer_index]->Release();
		g_old_index_buffers[buffer_index] = NULL;
	}

	for (buffer_index = 0; buffer_index < g_old_vertex_buffer_count; buffer_index++)
	{
		g_old_vertex_buffers[buffer_index]->Release();
		g_old_vertex_buffers[buffer_index] = NULL;
	}

	delete[] g_old_index_buffers;
	delete[] g_old_vertex_buffers;
	g_free_old_buffers_running = false;

	return 0;
}

/* Nobody calls this one: the name is a guess. A thread frees the buffers of the old map when the new one has been drawn for a while. */
void geometry_cache_free_buffers(void)
{
	if (g_free_old_buffers_thread)
	{
		g_free_old_buffers_running = false;
		WaitForSingleObject(g_free_old_buffers_thread, INFINITE);
	}

	g_free_old_buffers_thread = NULL;
	g_free_old_buffers_running = true;

	if (global_d3d_index_buffer_count > 0 && global_d3d_vertex_buffer_count > 0)
	{
		g_old_buffers_start_milliseconds = system_milliseconds();
		g_old_index_buffer_count = global_d3d_index_buffer_count;
		g_old_vertex_buffer_count = global_d3d_vertex_buffer_count;
		g_old_index_buffers = NULL;
		g_old_vertex_buffers = NULL;

		if (global_d3d_index_buffer_count > 0)
		{
			g_old_index_buffers = new IDirect3DIndexBuffer9 *[global_d3d_index_buffer_count];
			csmemcpy(g_old_index_buffers, global_d3d_index_buffers, global_d3d_index_buffer_count * sizeof(global_d3d_index_buffers[0]));
		}

		if (global_d3d_vertex_buffer_count > 0)
		{
			g_old_vertex_buffers = new IDirect3DVertexBuffer9 *[global_d3d_vertex_buffer_count];
			csmemcpy(g_old_vertex_buffers, global_d3d_vertex_buffers, global_d3d_vertex_buffer_count * sizeof(global_d3d_vertex_buffers[0]));
		}

		g_free_old_buffers_thread = CreateThread(NULL, 0, geometry_cache_free_old_buffers, NULL, 0, NULL);
	}

	csmemset(global_d3d_index_buffers, 0, sizeof(global_d3d_index_buffers));
	csmemset(global_d3d_vertex_buffers, 0, sizeof(global_d3d_vertex_buffers));
	global_d3d_index_buffer_count = 0;
	global_d3d_vertex_buffer_count = 0;
	g_index_buffer_next_index = 0;
}

void geometry_cache_close(void)
{
	lruv_idle(pc_geometry_cache_globals.cache);
	geometry_cache_free_buffers();

	if (pc_geometry_cache_globals.cache)
	{
		g_geometry_cache_flushing = true;
		lruv_flush(pc_geometry_cache_globals.cache);
		g_geometry_cache_flushing = false;
	}

	if (pc_geometry_cache_globals.geometry_blocks)
	{
		data_make_invalid(pc_geometry_cache_globals.geometry_blocks);
	}
}

bool geometry_cache_in_use(void)
{
	return pc_geometry_cache_globals.cache_base_address != NULL;
}

void geometry_cache_block_for_one_frame(e_geometry_block_type block_type)
{
}

void geometry_cache_update_for_render(void)
{
	if (pc_geometry_cache_globals.blocking_frame_count > 0)
	{
		pc_geometry_cache_globals.blocking_frame_count--;
	}
}

bool geometry_cache_is_blocking(void)
{
	bool blocking = pc_geometry_cache_globals.blocking_frame_count > 0 && pc_geometry_cache_globals.blocking_block_type != _geometry_block_type_screenshot;

	return blocking;
}

void geometry_cache_idle(void)
{
	if (debug_memory_display_lines)
	{
		debug_memory_lines[0].text.print("======================================");
		debug_memory_lines[1].text.print("total heap size (largest):  %.1f (%.1f) megs",
			(real)debug_memory_globals.current_heap_size / MEG, (real)debug_memory_globals.largest_heap_size / MEG);
		debug_memory_lines[2].text.print("total nonheap size (largest):  %.1f (%.1f) megs",
			(real)debug_memory_globals.current_nonheap_size / MEG, (real)debug_memory_globals.largest_nonheap_size / MEG);
		debug_memory_lines[3].text.print("--------------------------------------");
		debug_memory_lines[4].text.print("total geometry cache size:  %.1f megs",
			(real)(lruv_get_page_count(pc_geometry_cache_globals.cache) * k_geometry_cache_page_size) / MEG);
		debug_memory_lines[8].text.print("======================================");
	}
	else
	{
		for (long line_index = 0; line_index < k_debug_memory_line_count; line_index++)
		{
			debug_memory_lines[line_index].text.clear();
		}
	}

	if (pc_geometry_cache_globals.cache)
	{
		if (geometry_cache_debug_options.status)
		{
			long page_count = lruv_get_page_count(pc_geometry_cache_globals.cache);
			c_static_array<long, k_geometry_cache_usage_count> usage_sizes;
			c_data_iterator<geometry_block_datum> iterator;

			usage_sizes.set_all(0);

			iterator.begin(pc_geometry_cache_globals.geometry_blocks);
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
				long locked_page_count = lruv_get_locked_pages(pc_geometry_cache_globals.cache, k_geometry_cache_locked_block_age);
				real locked_fraction = (real)locked_page_count / ((real)page_count);

				if (geometry_cache_debug_options.status)
				{
					long page_size = k_geometry_cache_page_size;
					long size = page_size * page_count;

					geometry_cache_status_lines[_geometry_cache_status_line_size].text.print("geometry size= %d (%.2f megs)", page_count, (real)size / MEG);
					geometry_cache_status_lines[_geometry_cache_status_line_locked].text.print("geometry locked= %d (%.2f%%)", locked_page_count, locked_fraction);
				}
			}

			{
				unsigned long time = system_milliseconds();
				long time_remaining = pc_geometry_cache_globals.stab_reload_time;

				if (pc_geometry_cache_globals.stab_reload_time)
				{
					time_remaining = pc_geometry_cache_globals.stab_reload_time - time + k_geometry_cache_stab_reload_interval_milliseconds;
				}

				if (pc_geometry_cache_globals.stab_reload_pending)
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

		lruv_idle(pc_geometry_cache_globals.cache);
	}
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
	match_assert(THIS_FILE, 722, block_info);

	block_info->runtime_cache_block_index = NONE;
}

void geometry_cache_block_delete(geometry_block_info *block_info)
{
	match_assert(THIS_FILE, 735, block_info);

	block_info->flags.set(_geometry_block_predicted_bit, false);

	if (block_info->runtime_cache_block_index != NONE)
	{
		lruv_block_delete(pc_geometry_cache_globals.cache, block_info->runtime_cache_block_index);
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
	c_profile_section_scoped profile_scope_geometry_cache_block_query(&profile_section_geometry_cache_block_query);
	bool result = false;

	if (block_info->runtime_section_data_valid)
	{
		lruv_block_touch(pc_geometry_cache_globals.cache, block_info->runtime_cache_block_index);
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

		if (pc_geometry_cache_globals.blocking_frame_count > 0 && load && !predicted && !blocking)
		{
			if (pc_geometry_cache_globals.blocking_block_type == _geometry_block_type_screenshot)
			{
				blocking = true;
			}
			else if (pc_geometry_cache_globals.blocking_block_type == _geometry_block_type_all)
			{
				request_only = true;
			}
			else if (pc_geometry_cache_globals.blocking_block_type == _geometry_block_type_bsp_geometry && structure_geometry)
			{
				request_only = true;
			}

			if (pc_geometry_cache_globals.blocking_frame_count == 1 && request_only)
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

		match_assert(THIS_FILE, 923, load || !blocking);
		match_assert(THIS_FILE, 926, pc_geometry_cache_globals.cache_base_address != NULL);

		if (block_info->runtime_cache_block_index == NONE && load)
		{
			geometry_cache_start_loading_block(block_info, blocking, request_only, priority);
		}

		if (block_info->runtime_cache_block_index != NONE)
		{
			geometry_block_datum *geometry = geometry_block_datum_get(block_info->runtime_cache_block_index);
			bool loaded = async_test_completion_flag(&geometry->available);

			lruv_block_touch(pc_geometry_cache_globals.cache, block_info->runtime_cache_block_index);

			if (!loaded)
			{
				if (priority > geometry->priority && geometry->geometry_block_task_id != INVALID_ASYNC_TASK_ID)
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
					async_yield_until_done_attributed(&geometry->available, true, _yield_for_geometry_cache);
					geometry_cache_block_end(block_info->owner_tag_index);
				}
			}

			if (async_test_completion_flag(&geometry->available))
			{
				result = true;
			}
		}
		else if (!predicted && load)
		{
			pc_geometry_cache_globals.stab_reload_pending = true;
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
			pc_geometry_cache_globals.structure_block_pending_count++;
		}

		if (result)
		{
			long cache_block_offset = geometry_cache_block_get_offset(block_info->runtime_cache_block_index);
			byte const *base_address;

			match_assert(THIS_FILE, 1026, cache_block_offset >= 0);
			match_assert(THIS_FILE, 1027, cache_block_offset < pc_geometry_cache_globals.cache_base_address_allocation_size);

			base_address = (byte const *)pc_geometry_cache_globals.cache_base_address + cache_block_offset;

			result = geometry_section_verify_block(block_info, block_info->geometry_block_size, base_address);
			if (!result)
			{
				match_vassert(THIS_FILE, 1044, false, g_temporary_string.print("%s has bad cached geometry:%p:%p", tag_get_name(block_info->owner_tag_index), block_info, base_address));
			}

			if (result && !block_info->runtime_section_data_valid)
			{
				geometry_section_reconstruct_from_block(block_info, block_info->geometry_block_size, base_address, TEST_BIT(flags, _geometry_cache_query_sound_bit));
				block_info->runtime_section_data_valid = true;
			}
		}
	}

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
			"geometry_stabbed.txt",
			tag_name,
			block_info->geometry_block_size,
			pc_geometry_cache_globals.cache,
			scenario_debug_to_file,
			geometry_cache_name_block_proc);
		last_stabbed_time = system_milliseconds();

		if (data_mine_tracking_event(_event_file_upload))
		{
			data_mine_upload_file(tag_name, "geometry_stabbed.txt");
		}
	}
}

void geometry_cache_flush(void)
{
}

void geometry_cache_flush_tag(long owner_tag_index)
{
	if (pc_geometry_cache_globals.geometry_blocks && pc_geometry_cache_globals.geometry_blocks->valid)
	{
		c_data_iterator<geometry_block_datum> iterator;

		iterator.begin(pc_geometry_cache_globals.geometry_blocks);
		while (iterator.next())
		{
			geometry_block_datum *geometry = iterator.get_datum();

			if (geometry->block_info->owner_tag_index == owner_tag_index)
			{
				geometry_cache_block_delete(geometry->block_info);
			}
		}
	}
}

void geometry_cache_clear_structure_block_pending_count(void)
{
	pc_geometry_cache_globals.structure_block_pending_count = 0;
}

long geometry_cache_get_structure_block_pending_count(void)
{
	return pc_geometry_cache_globals.structure_block_pending_count;
}

static unsigned char geometry_cache_usage_block_proc(long block_index)
{
	unsigned char page_usage = 0;
	geometry_block_datum *geometry = geometry_block_datum_get(block_index);
	unsigned long geometry_group_tag;

	match_assert(THIS_FILE, 1140, geometry->block_info);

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
	long block_age = lruv_block_get_age(pc_geometry_cache_globals.cache, block_index);
	bool locked = false;

	if (block_age == 0)
	{
		locked = true;
	}
	else if (!async_test_completion_flag(&geometry->available))
	{
		locked = true;
	}
	else if (geometry->block_info->runtime_section_data_valid)
	{
		unsigned long block_address = lruv_block_get_address(pc_geometry_cache_globals.cache, block_index);
		byte const *base_address = (byte const *)pc_geometry_cache_globals.cache_base_address + block_address;

		locked = geometry_section_block_in_use(geometry->block_info, geometry->block_info->geometry_block_size, base_address);
	}

	return locked;
}

static void geometry_cache_delete_block_proc(long block_index)
{
	geometry_block_datum *geometry = geometry_block_datum_get(block_index);

	if (geometry->block_info)
	{
		unsigned long start_time = system_milliseconds();

		if (lruv_block_touched(pc_geometry_cache_globals.cache, block_index))
		{
			lruv_block_set_age(pc_geometry_cache_globals.cache, block_index, 1);
		}

		while (geometry_cache_locked_block_proc(block_index))
		{
			async_idle();

			if (geometry->block_info->runtime_section_data_valid)
			{
				unsigned long block_address = lruv_block_get_address(pc_geometry_cache_globals.cache, block_index);
				byte const *base_address = (byte const *)pc_geometry_cache_globals.cache_base_address + block_address;

				geometry_section_block_until_idle(geometry->block_info, geometry->block_info->geometry_block_size, base_address);
			}

			match_vassert(THIS_FILE, 1231, lruv_block_get_age(pc_geometry_cache_globals.cache, block_index) != 0, "attempted to delete a block that was used this frame");
			match_vassert(THIS_FILE, 1232, system_milliseconds() - start_time <= k_geometry_cache_delete_timeout_milliseconds, "geometry cache spinlock on deletion!");
		}

		if (geometry->block_info->runtime_section_data_valid)
		{
			long cache_block_offset = lruv_block_get_address(pc_geometry_cache_globals.cache, block_index);
			byte const *base_address;

			match_assert(THIS_FILE, 1239, cache_block_offset >= 0);
			match_assert(THIS_FILE, 1240, cache_block_offset < pc_geometry_cache_globals.cache_base_address_allocation_size);

			base_address = (byte const *)pc_geometry_cache_globals.cache_base_address + cache_block_offset;
			geometry_section_release_block(geometry->block_info, geometry->block_info->geometry_block_size, base_address);
			geometry->block_info->runtime_section_data_valid = false;
		}

		geometry->block_info->runtime_cache_block_index = NONE;
	}

	datum_delete(pc_geometry_cache_globals.geometry_blocks, block_index);
}

static char const *geometry_cache_name_block_proc(char *buffer, long buffer_size, long block_index)
{
	geometry_block_datum *geometry = geometry_block_datum_get(block_index);

	match_assert(THIS_FILE, 1270, geometry->block_info);
	csstrnzcpy(buffer, tag_get_name(geometry->block_info->owner_tag_index), buffer_size);

	return buffer;
}

static unsigned long geometry_cache_block_get_offset(long block_index)
{
	return lruv_block_get_address(pc_geometry_cache_globals.cache, block_index);
}

static long geometry_cache_block_allocate(long size, long minimum_age)
{
	return lruv_block_new(pc_geometry_cache_globals.cache, size, minimum_age);
}

static bool geometry_cache_start_loading_block(geometry_block_info *block_info, bool blocking, bool request_only, e_async_priority priority)
{
	bool result = false;

	if (geometry_cache_can_load_block(block_info))
	{
		long cache_block_index;
		bool important;

		match_vassert(THIS_FILE, 1315, block_info->geometry_block_offset != NONE && block_info->geometry_block_size > 0, "tried to load invalid geometry cache block");
		match_vassert(THIS_FILE, 1316, block_info->flags.test(_geometry_block_cached_bit), "geometry cache block has not been cached properly");

		important = blocking || request_only;
		cache_block_index = geometry_cache_block_allocate(cache_file_round_up_read_size(block_info->geometry_block_size), important ? 1 : k_geometry_cache_locked_block_age);
		if (cache_block_index != NONE)
		{
			unsigned long block_address = geometry_cache_block_get_offset(cache_block_index);
			char *base_address = pc_geometry_cache_globals.cache_base_address + block_address;
			long l_base_address = (long)base_address;
			long l_start = (long)pc_geometry_cache_globals.cache_base_address;
			long l_end = l_start + (lruv_get_page_count(pc_geometry_cache_globals.cache) << k_geometry_cache_page_size_bits);
			long new_geometry_index;
			geometry_block_datum *geometry;

			match_assert(THIS_FILE, 1335, pc_geometry_cache_globals.cache_base_address != NULL);
			match_assert(THIS_FILE, 1336, l_base_address >= l_start);
			match_assert(THIS_FILE, 1337, (l_base_address + cache_file_round_up_read_size(block_info->geometry_block_size)) <= l_end);

			new_geometry_index = datum_new_at_index(pc_geometry_cache_globals.geometry_blocks, cache_block_index);
			geometry = geometry_block_datum_get(new_geometry_index);
			match_assert(THIS_FILE, 1345, new_geometry_index==cache_block_index);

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
			match_assert(THIS_FILE, 1367, geometry->geometry_block_task_id==INVALID_ASYNC_TASK_ID);

			geometry->priority = priority;
			match_assert(THIS_FILE, 1371, geometry->priority == priority);

			result = true;
		}
	}

	return result;
}

static bool geometry_cache_can_load_block(geometry_block_info *block_info)
{
	bool result = true;

	return result;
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
			lruv_render_page_usage(pc_geometry_cache_globals.cache, "geometry cache:", geometry_lruv_render_page_usage_callback, 2, 100);
		}

		if (geometry_cache_debug_options.display_cache_list)
		{
			lruv_render_page_list(pc_geometry_cache_globals.cache, "geometry list", geometry_cache_list_print_string);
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
	long locked_page_count = lruv_get_locked_pages(pc_geometry_cache_globals.cache, k_geometry_cache_locked_block_age);

	return page_size * locked_page_count;
}

/* The names of these three are ours. The buffers of the hardware are made when the structure has been loaded. */
void geometry_section_create_index_buffer(geometry_section *section)
{
	if (section)
	{
		if (section->indices.count != 0)
		{
			if (section->index_buffer == NULL)
			{
				void const *indices = tag_block_get_address(&section->indices);

				geometry_section_index_buffer_new(section);
				rasterizer_index_buffer_new(section->indices.count, indices, &section->index_buffer->hardware_index_buffer);
			}
		}
		else
		{
			section->index_buffer = NULL;
		}
	}
}

void geometry_cache_load_structure_bsp(short structure_bsp_index, scenario_structure_bsp_reference *reference)
{
	if (!is_dedicated_server())
	{
		structure_bsp *bsp = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, reference->structure_bsp.index);
		c_decorator_placement_definition *placement_definition;
		structure_lightmap *lightmap;
		structure_lightmap_group *lightmap_group;
		long index;

		if (bsp->water_definitions.count > 0)
		{
			s_water_definition *water_definition = TAG_BLOCK_GET_ELEMENT(&bsp->water_definitions, 0, s_water_definition);

			if (water_definition->block_info.geometry_block_size > 0)
			{
				geometry_cache_block_load(&water_definition->block_info);
				geometry_section_create_index_buffer(TAG_BLOCK_GET_ELEMENT(&water_definition->section, 0, geometry_section));
			}
		}

		placement_definition = TAG_BLOCK_GET_ELEMENT(&bsp->decorator_placement, 0, c_decorator_placement_definition);
		if (placement_definition)
		{
			for (index = 0; index < placement_definition->get_cache_block_count(); index++)
			{
				c_decorator_cache_block &cache_block = placement_definition->get_decorator_cache_block(index);

				if (cache_block.loaded_in_cache())
				{
					cache_block.create_decal_index_buffer();
					cache_block.create_sprite_index_buffer();
				}
			}

			scenario *current_scenario = global_scenario_get();

			for (index = 0; index < placement_definition->get_group_count(); index++)
			{
				s_decorator_group &group = placement_definition->get_decorator_group(index);
				c_decorator_set_definition *decorator_set = (c_decorator_set_definition *)c_decorator_set_definition::get(TAG_BLOCK_GET_ELEMENT(&current_scenario->decorator_palette, group.decorator_set_index, tag_reference)->index);

				if (decorator_set->loaded_in_cache())
				{
					decorator_set->create_index_buffer();
				}
			}
		}

		for (index = 0; index < bsp->clusters.count; index++)
		{
			geometry_block_info *block_info = &TAG_BLOCK_GET_ELEMENT(&bsp->clusters, index, structure_cluster)->block_info;

			if (block_info->geometry_block_size > 0)
			{
				geometry_cache_block_load(block_info);
			}
		}

		for (index = 0; index < bsp->instanced_geometry_instances.count; index++)
		{
			structure_instanced_geometry_instance *instance = TAG_BLOCK_GET_ELEMENT(&bsp->instanced_geometry_instances, index, structure_instanced_geometry_instance);
			structure_instanced_geometry_definition *instance_definition = TAG_BLOCK_GET_ELEMENT(&bsp->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);

			match_assert(THIS_FILE, 1687, instance_definition);

			geometry_block_info *block_info = &instance_definition->block_info;

			if (block_info->geometry_block_size > 0)
			{
				geometry_cache_block_load(block_info);
			}
		}

		lightmap = (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, reference->structure_lightmap.index);
		lightmap_group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
		match_assert(THIS_FILE, 1705, lightmap_group);

		for (index = 0; index < lightmap_group->instance_bucket_references.count; index++)
		{
			lightmap_bucket_reference *bucket_reference = TAG_BLOCK_GET_ELEMENT(&lightmap_group->instance_bucket_references, index, lightmap_bucket_reference);
			lightmap_vertex_buffer_bucket *bucket = TAG_BLOCK_GET_ELEMENT(&lightmap_group->geometry_buckets, bucket_reference->bucket_index, lightmap_vertex_buffer_bucket);

			geometry_cache_block_load(&bucket->block_info);
		}

		for (index = 0; index < lightmap_group->scenery_object_bucket_references.count; index++)
		{
			lightmap_bucket_reference *bucket_reference = TAG_BLOCK_GET_ELEMENT(&lightmap_group->scenery_object_bucket_references, index, lightmap_bucket_reference);
			lightmap_vertex_buffer_bucket *bucket = TAG_BLOCK_GET_ELEMENT(&lightmap_group->geometry_buckets, bucket_reference->bucket_index, lightmap_vertex_buffer_bucket);

			geometry_cache_block_load(&bucket->block_info);
		}

		for (index = 0; index < lightmap_group->geometry_buckets.count; index++)
		{
			lightmap_vertex_buffer_bucket *bucket = TAG_BLOCK_GET_ELEMENT(&lightmap_group->geometry_buckets, index, lightmap_vertex_buffer_bucket);

			geometry_cache_block_load(&bucket->block_info);
		}

		g_geometry_cache_index_buffers_created = true;
	}
}

void geometry_cache_unload_structure_bsp(short structure_bsp_index, scenario_structure_bsp_reference *reference)
{
	if (!is_dedicated_server())
	{
		structure_bsp *bsp = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, reference->structure_bsp.index);
		c_decorator_placement_definition *placement_definition = TAG_BLOCK_GET_ELEMENT(&bsp->decorator_placement, 0, c_decorator_placement_definition);
		tag_iterator iterator;
		long particle_model_index;
		long index;

		if (placement_definition)
		{
			for (index = 0; index < placement_definition->get_cache_block_count(); index++)
			{
				c_decorator_cache_block &cache_block = placement_definition->get_decorator_cache_block(index);

				cache_block.delete_decal_index_buffer();
				cache_block.delete_sprite_index_buffer();
			}

			scenario *current_scenario = global_scenario_get();

			for (index = 0; index < placement_definition->get_group_count(); index++)
			{
				s_decorator_group &group = placement_definition->get_decorator_group(index);
				c_decorator_set_definition *decorator_set = (c_decorator_set_definition *)c_decorator_set_definition::get(TAG_BLOCK_GET_ELEMENT(&current_scenario->decorator_palette, group.decorator_set_index, tag_reference)->index);

				decorator_set->delete_index_buffer();
			}
		}

		if (bsp->water_definitions.count > 0)
		{
			s_water_definition *water_definition = TAG_BLOCK_GET_ELEMENT(&bsp->water_definitions, 0, s_water_definition);

			if (water_definition->block_info.geometry_block_size > 0)
			{
				geometry_section *section = TAG_BLOCK_GET_ELEMENT(&water_definition->section, 0, geometry_section);

				match_assert(THIS_FILE, 1821, section);

				if (section->index_buffer)
				{
					rasterizer_index_buffer_delete(section->index_buffer->hardware_index_buffer);
					geometry_section_index_buffer_delete(&section->index_buffer);
				}
			}
		}

		tag_iterator_new(&iterator, PARTICLE_MODEL_DEFINITION_TAG);
		while ((particle_model_index = tag_iterator_next(&iterator)) != NONE)
		{
			c_particle_model_definition *particle_model = (c_particle_model_definition *)tag_get(PARTICLE_MODEL_DEFINITION_TAG, particle_model_index);

			particle_model->delete_index_buffer();
		}

		g_geometry_cache_index_buffers_created = false;
	}
}

#else

/* ---------- code */

/* The tools have the geometry of every model in memory: there is nothing to cache. */
void geometry_cache_new(void)
{
	status_lines_initialize(debug_memory_lines, &debug_memory_display_lines, k_debug_memory_line_count);
}

void geometry_cache_delete(void)
{
}

void geometry_cache_memory_initialize(e_map_memory_configuration memory_configuration)
{
}

void geometry_cache_memory_dispose(void)
{
}

void geometry_cache_open(void)
{
}

/* Nobody calls this one: the name is a guess. A thread frees the buffers of the old map when the new one has been drawn for a while. */
void geometry_cache_free_buffers(void)
{
	if (g_free_old_buffers_thread)
	{
		g_free_old_buffers_running = false;
		WaitForSingleObject(g_free_old_buffers_thread, INFINITE);
	}

	g_free_old_buffers_thread = NULL;
	g_free_old_buffers_running = true;

	if (global_d3d_index_buffer_count > 0 && global_d3d_vertex_buffer_count > 0)
	{
		g_old_buffers_start_milliseconds = system_milliseconds();
		g_old_index_buffer_count = global_d3d_index_buffer_count;
		g_old_vertex_buffer_count = global_d3d_vertex_buffer_count;
		g_old_index_buffers = NULL;
		g_old_vertex_buffers = NULL;

		if (global_d3d_index_buffer_count > 0)
		{
			g_old_index_buffers = new IDirect3DIndexBuffer9 *[global_d3d_index_buffer_count];
			csmemcpy(g_old_index_buffers, global_d3d_index_buffers, global_d3d_index_buffer_count * sizeof(global_d3d_index_buffers[0]));
		}

		if (global_d3d_vertex_buffer_count > 0)
		{
			g_old_vertex_buffers = new IDirect3DVertexBuffer9 *[global_d3d_vertex_buffer_count];
			csmemcpy(g_old_vertex_buffers, global_d3d_vertex_buffers, global_d3d_vertex_buffer_count * sizeof(global_d3d_vertex_buffers[0]));
		}

		g_free_old_buffers_thread = CreateThread(NULL, 0, geometry_cache_free_old_buffers, NULL, 0, NULL);
	}

	csmemset(global_d3d_index_buffers, 0, sizeof(global_d3d_index_buffers));
	csmemset(global_d3d_vertex_buffers, 0, sizeof(global_d3d_vertex_buffers));
	global_d3d_index_buffer_count = 0;
	global_d3d_vertex_buffer_count = 0;
	g_index_buffer_next_index = 0;
}

static unsigned long __stdcall geometry_cache_free_old_buffers(void *parameter)
{
	long buffer_index;

	if (g_rasterizer_loading_thread)
	{
		while (g_free_old_buffers_running && WaitForSingleObject(g_rasterizer_loading_thread, k_old_buffers_sleep_milliseconds) == WAIT_TIMEOUT)
		{
		}

		if (g_free_old_buffers_running)
		{
			__int64 start_frame_index = rasterizer_globals.frame_index;

			while (rasterizer_globals.frame_index - start_frame_index < k_old_buffers_frame_count && g_free_old_buffers_running)
			{
				sleep(k_old_buffers_sleep_milliseconds);
			}
		}
	}
	else
	{
		while (system_milliseconds() - g_old_buffers_start_milliseconds < k_old_buffers_milliseconds && g_free_old_buffers_running)
		{
			sleep(k_old_buffers_sleep_milliseconds);
		}
	}

	for (buffer_index = 0; buffer_index < g_old_index_buffer_count; buffer_index++)
	{
		g_old_index_buffers[buffer_index]->Release();
		g_old_index_buffers[buffer_index] = NULL;
	}

	for (buffer_index = 0; buffer_index < g_old_vertex_buffer_count; buffer_index++)
	{
		g_old_vertex_buffers[buffer_index]->Release();
		g_old_vertex_buffers[buffer_index] = NULL;
	}

	delete[] g_old_index_buffers;
	delete[] g_old_vertex_buffers;
	g_free_old_buffers_running = false;

	return 0;
}

void geometry_cache_close(void)
{
}

bool geometry_cache_in_use(void)
{
	return false;
}

void geometry_cache_block_for_one_frame(e_geometry_block_type block_type)
{
}

void geometry_cache_update_for_render(void)
{
}

bool geometry_cache_is_blocking(void)
{
	return false;
}

void geometry_cache_idle(void)
{
	if (debug_memory_display_lines)
	{
		tag_iterator iterator;
		long tag_index;
		long animation_size;

		debug_memory_lines[0].text.print("======================================");
		debug_memory_lines[1].text.print("total heap size (largest):  %.1f (%.1f) megs",
			(real)debug_memory_globals.current_heap_size / MEG, (real)debug_memory_globals.largest_heap_size / MEG);
		debug_memory_lines[2].text.print("total nonheap size (largest):  %.1f (%.1f) megs",
			(real)debug_memory_globals.current_nonheap_size / MEG, (real)debug_memory_globals.largest_nonheap_size / MEG);

		animation_size = 0;
		tag_iterator_new(&iterator, MODEL_ANIMATION_GRAPH_TAG);
		while ((tag_index = tag_iterator_next(&iterator)) != NONE)
		{
			animation_size += tag_size(tag_index);
		}

		debug_memory_lines[6].text.print("total animation size: %.1f megs", (real)animation_size / MEG);
		debug_memory_lines[8].text.print("======================================");
	}
	else
	{
		for (long line_index = 0; line_index < k_debug_memory_line_count; line_index++)
		{
			debug_memory_lines[line_index].text.clear();
		}
	}
}

void geometry_cache_block_new(geometry_block_info *block_info)
{
	match_assert(THIS_FILE, 722, block_info);

	block_info->runtime_cache_block_index = NONE;
	block_info->runtime_section_data_valid = false;
}

void geometry_cache_block_delete(geometry_block_info *block_info)
{
	match_assert(THIS_FILE, 735, block_info);

	block_info->runtime_cache_block_index = NONE;
}

/* Nobody calls this one nor the two behind _geometry_cache_block_query: the names follow the order of 2004. */
void geometry_cache_set_blocking(bool blocking)
{
}

bool _geometry_cache_block_query(geometry_block_info *block_info, long flags)
{
	static profile_section profile_section_geometry_cache_block_query = { "geometry_cache_block_query", NONE, true };
	c_profile_section_scoped profile_scope_geometry_cache_block_query(&profile_section_geometry_cache_block_query);
	bool result = false;

	result = true;

	return result;
}

void geometry_cache_flush(void)
{
}

void geometry_cache_flush_tag(long owner_tag_index)
{
}

void geometry_cache_clear_structure_block_pending_count(void)
{
}

long geometry_cache_get_structure_block_pending_count(void)
{
	return 0;
}

void geometry_cache_debug_render(void)
{
}

long geometry_cache_get_locked_size(void)
{
	return 0;
}

void geometry_cache_list_print_string(char *buffer, long buffer_size, long block_index)
{
}

/* Nobody calls these two and nothing reads the flag. The names are ours. */
void geometry_cache_set_unused_flag(void)
{
	g_geometry_cache_unused_flag = true;
}

void geometry_cache_unused_nothing(void)
{
}

#endif
