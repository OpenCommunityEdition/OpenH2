#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#define cache_file_tag_instance_get cache_file_tag_instance_get_inline_unused
#define tag_block_get_address tag_block_get_address_inline_unused
#endif
#include "cache/cache_files.h"
#ifndef TAG_BUILD
#undef cache_file_tag_instance_get
#undef tag_get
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
#ifndef TAG_BUILD
#undef profile_enter
#undef profile_exit
#endif
#include "cseries/threads.h"
#ifndef TAG_BUILD
#include "data_mining/data_mining.h"
#include "effects/particle_model_definitions.h"
#endif
#ifndef TAG_BUILD
#define __DECORATORS_H__
#endif
#include "decorators/decorators.h"
#ifndef TAG_BUILD
#undef __DECORATORS_H__
#include "game/game_time.h"
#include "geometry/geometry_block.h"
#define geometry_section_index_buffer_delete geometry_section_index_buffer_delete_unused
#include "geometry/geometry_definitions_new.h"
#undef geometry_section_index_buffer_delete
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
#ifndef TAG_BUILD
#undef tag_block_get_address
#undef memcpy
#undef memset
#endif
#ifdef TAG_BUILD
#include <new>
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cache\\pc_geometry_cache.cpp"
#define CSERIES_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\cseries.h"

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

/* The lines of geometry_cache_status_lines and geometry_cache_usage_status_lines. */
enum
{
	_geometry_cache_status_line_size = 0,
	_geometry_cache_status_line_locked,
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

struct ID3D11Resource;
struct _iobuf;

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

struct s_decorator_cache_block_data
{
	char pad_00[0x10];
	tag_block decal_indices;
	char pad_18[0x38];
	tag_block sprite_indices;
};

class c_decorator_cache_block
{
public:
	void delete_decal_index_buffer(void);
	void delete_sprite_index_buffer(void);
	bool loaded_in_cache(void) const;
	s_decorator_cache_block_data const *get_data(void) const;

	char pad_00[0x2c];
	long decal_index_buffer;
	long sprite_index_buffer;
};

struct s_decorator_group
{
	char decorator_set_index;
};

class c_decorator_placement_definition
{
public:
	c_decorator_cache_block &get_decorator_cache_block(long index);
	s_decorator_group &get_decorator_group(long index);
	long get_group_count(void) const;

	char pad_00[0x10];
	long cache_block_count;
	char pad_14[0x1c];
};

static_assert(sizeof(c_decorator_placement_definition) == 0x30, "c_decorator_placement_definition");

class c_decorator_set_definition
{
public:
	void delete_index_buffer(void);
	bool loaded_in_cache(void) const;

	char pad_00[0x28];
	tag_block indices;
	char pad_30[0x3c];
	long hardware_index_buffer;
};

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

class c_geometry_cache_profile_scope
{
public:
	c_geometry_cache_profile_scope(wchar_t const *name);
	~c_geometry_cache_profile_scope();
};
#endif

/* ---------- prototypes */

#ifndef TAG_BUILD
cache_file_tag_instance *cache_file_tag_instance_get(long tag_index);
void *tag_get(unsigned long group_tag, long tag_index);
void *tag_block_get_address(tag_block const *block);
void geometry_section_index_buffer_delete(geometry_section *section);
void rasterizer_deallocate_index_buffer(void *hardware_format);
void scenario_debug_to_file(_iobuf *file);
void tag_address_set_geometry_cache(void *address, long size);
void profile_enter(wchar_t const *name);
void profile_exit(void);

extern "C" __declspec(dllimport) HANDLE __stdcall CreateThread(void *thread_attributes, unsigned __int64 stack_size, unsigned long (__stdcall *start_address)(void *parameter), void *parameter, unsigned long creation_flags, unsigned long *thread_id);

inline void *operator new[](unsigned __int64 size, char const *file, long line, long alignment_bits) noexcept
{
	return debug_malloc(size, alignment_bits, file, line, NULL, NULL, NULL);
}

inline void operator delete[](void *pointer, char const *file, long line, long alignment_bits) noexcept
{
	debug_free(pointer, file, line);
}

template<typename t_element>
static inline void track_delete_array_internal(char const *file, long line, t_element *ptr)
{
	if (ptr)
	{
		long *offset_pointer = (long *)ptr - 1;

		match_assert(CSERIES_H, 2127, offset_pointer);
		debug_free(ptr, file, line);
	}
}

inline c_geometry_cache_profile_scope::c_geometry_cache_profile_scope(wchar_t const *name)
{
	profile_enter(name);
}

inline c_geometry_cache_profile_scope::~c_geometry_cache_profile_scope()
{
	profile_exit();
}

static unsigned long __stdcall geometry_cache_free_old_buffers(void *parameter);
static unsigned char geometry_cache_usage_block_proc(long block_index);
static bool geometry_cache_locked_block_proc(long block_index);
static void geometry_cache_delete_block_proc(long block_index);
static char const *geometry_cache_name_block_proc(char *buffer, long buffer_size, long block_index);
static bool geometry_cache_start_loading_block(geometry_block_info *block_info, bool predicted, bool blocking, bool request_only, long priority);
static real_rgb_color const *geometry_lruv_render_page_usage_callback(long row, unsigned char page_usage);
void geometry_cache_free_index_buffers(void);
void geometry_section_create_index_buffer(geometry_section *section);
#endif

/* ---------- globals */

/* cseries/debug_memory.cpp; the names of the last two are ours */
extern s_debug_memory_globals debug_memory_globals;
extern bool debug_memory_display_lines;
extern s_status_line debug_memory_lines[k_debug_memory_line_count];

/* rasterizer/dx11/rasterizer_dx11_main.cpp */
extern ID3D11Resource *g_index_buffers[k_maximum_d3d_buffer_count];
extern void (*rasterizer_texture_release_callback)(void *hardware_format);
extern long global_d3d_index_buffer_count;
extern long g_index_buffer_next_index;
extern HANDLE g_rasterizer_loading_thread;

#ifndef TAG_BUILD
extern c_static_string<256> g_temporary_string;

static unsigned long geometry_cache_block_start_time;
static s_pc_geometry_cache_globals pc_geometry_cache_globals;

/* The name is ours. */
static bool g_geometry_cache_index_buffers_created;
bool g_geometry_cache_flushing;
static bool geometry_cache_report_blocked_time;
#endif

geometry_cache_debug_options_definition geometry_cache_debug_options = { false, false, false, false, false, false, false };

/* The names are ours. */
static ID3D11Resource **g_old_index_buffers;
static long g_old_index_buffer_count;
static unsigned long g_old_buffers_start_milliseconds;
static bool g_geometry_cache_unused_flag;
static bool volatile g_free_old_buffers_running;
static HANDLE g_free_old_buffers_thread;

/* Nothing uses these two any more. */
s_status_line geometry_cache_status_lines[k_geometry_cache_status_line_count];
s_status_line geometry_cache_usage_status_lines[k_geometry_cache_usage_count];

#ifndef TAG_BUILD

/* ---------- code */

void geometry_cache_new(void)
{
	status_lines_initialize(debug_memory_lines, &debug_memory_display_lines, k_debug_memory_line_count);

	pc_geometry_cache_globals.geometry_blocks = data_new("pc geometry", k_maximum_geometry_blocks, sizeof(geometry_block_datum), 0, THIS_FILE, 233, g_normal_allocation);
	match_assert(THIS_FILE, 234, pc_geometry_cache_globals.geometry_blocks);

	pc_geometry_cache_globals.cache = lruv_new(
		"pc geometry cache",
		0,
		k_geometry_cache_page_size_bits,
		k_maximum_geometry_blocks,
		geometry_cache_delete_block_proc,
		geometry_cache_locked_block_proc,
		geometry_cache_usage_block_proc,
		THIS_FILE,
		244,
		g_normal_allocation);
	match_assert(THIS_FILE, 245, pc_geometry_cache_globals.cache);

	status_lines_initialize(geometry_cache_status_lines, &geometry_cache_debug_options.status, k_geometry_cache_status_line_count);
	status_lines_initialize(geometry_cache_usage_status_lines, &geometry_cache_debug_options.status, k_geometry_cache_usage_count);
}

void geometry_cache_delete(void)
{
	if (pc_geometry_cache_globals.geometry_blocks)
	{
		data_dispose(pc_geometry_cache_globals.geometry_blocks, THIS_FILE, 260);
		pc_geometry_cache_globals.geometry_blocks = NULL;
	}

	if (pc_geometry_cache_globals.cache)
	{
		lruv_delete(pc_geometry_cache_globals.cache, THIS_FILE, 266);
		pc_geometry_cache_globals.cache = NULL;
	}
}

void geometry_cache_memory_initialize(e_map_memory_configuration memory_configuration)
{
	if (pc_geometry_cache_globals.cache && !pc_geometry_cache_globals.cache_base_address)
	{
		pc_geometry_cache_globals.cache_base_address = (char *)debug_malloc(k_geometry_cache_size, 12, THIS_FILE, 299, "physical memory", "_memory_stage_map_configuration", "geometry cache");
		tag_address_set_geometry_cache(pc_geometry_cache_globals.cache_base_address, k_geometry_cache_size);
		match_assert(THIS_FILE, 302, pc_geometry_cache_globals.cache_base_address != NULL);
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
		debug_free(pc_geometry_cache_globals.cache_base_address, THIS_FILE, 327);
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
		if (rasterizer_texture_release_callback)
		{
			rasterizer_texture_release_callback(g_old_index_buffers[buffer_index]);
		}
		rasterizer_deallocate_index_buffer(g_old_index_buffers[buffer_index]);
		g_old_index_buffers[buffer_index] = NULL;
	}

	track_delete_array_internal(THIS_FILE, 406, g_old_index_buffers);
	g_old_index_buffers = NULL;
	g_free_old_buffers_running = false;

	return 0;
}

void geometry_cache_free_buffers(void)
{
	if (g_free_old_buffers_thread)
	{
		g_free_old_buffers_running = false;
		WaitForSingleObject(g_free_old_buffers_thread, INFINITE);
	}

	g_free_old_buffers_thread = NULL;
	g_free_old_buffers_running = true;

	g_old_buffers_start_milliseconds = system_milliseconds();
	g_old_index_buffer_count = global_d3d_index_buffer_count;
	g_old_index_buffers = NULL;

	if (global_d3d_index_buffer_count > 0)
	{
		g_old_index_buffers = new (THIS_FILE, 456, 0) ID3D11Resource *[global_d3d_index_buffer_count];
		memcpy(g_old_index_buffers, g_index_buffers, global_d3d_index_buffer_count * sizeof(g_index_buffers[0]));
	}

	g_free_old_buffers_thread = CreateThread(NULL, 0, geometry_cache_free_old_buffers, NULL, 0, NULL);

	memset(g_index_buffers, 0, sizeof(g_index_buffers));
	global_d3d_index_buffer_count = 0;
	g_index_buffer_next_index = 0;
}

void geometry_cache_free_index_buffers(void)
{
	for (long buffer_index = 0; buffer_index < global_d3d_index_buffer_count; buffer_index++)
	{
		if (g_index_buffers[buffer_index])
		{
			if (rasterizer_texture_release_callback)
			{
				rasterizer_texture_release_callback(g_index_buffers[buffer_index]);
			}
			rasterizer_deallocate_index_buffer(g_index_buffers[buffer_index]);
			g_index_buffers[buffer_index] = NULL;
		}
	}

	global_d3d_index_buffer_count = 0;
	g_index_buffer_next_index = 0;
}

void geometry_cache_close(void)
{
	lruv_idle(pc_geometry_cache_globals.cache);
	geometry_cache_free_index_buffers();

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

/* Nobody calls this one: the name is a guess. A thread frees the buffers of the old map when the new one has been drawn for a while. */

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
		for (long line_index = 0; line_index < k_debug_memory_line_count - 1; line_index++)
		{
			debug_memory_lines[line_index].text.clear();
		}
	}

	if (pc_geometry_cache_globals.cache)
	{
		if (geometry_cache_debug_options.status)
		{
			long page_count = lruv_get_page_count(pc_geometry_cache_globals.cache);
			struct s_geometry_cache_usage_sizes
			{
				void set_all(long value)
				{
					for (long index = 0; index < k_geometry_cache_usage_count; index++)
					{
						m_storage[index] = value;
					}
				}

				bool valid(unsigned __int64 index) const
				{
					return index <= k_geometry_cache_usage_count - 1;
				}

				long &operator[](unsigned __int64 index)
				{
					match_assert(STATIC_ARRAYS_H, 32, valid(index));
					return m_storage[index];
				}

				long m_storage[k_geometry_cache_usage_count];
			};
			s_geometry_cache_usage_sizes usage_sizes;
			c_data_iterator<geometry_block_datum> iterator;

			usage_sizes.set_all(0);

			iterator.begin(pc_geometry_cache_globals.geometry_blocks);
			while (iterator.next())
			{
				geometry_block_datum *geometry = iterator.get_datum();
				unsigned long group_tag = cache_file_tag_instance_get(geometry->block_info->owner_tag_index)->group_tag;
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

				if (geometry_cache_locked_block_proc(iterator.get_index()))
				{
					usage_sizes[usage] += geometry->block_info->geometry_block_size;
				}
			}

			for (long usage = _geometry_cache_usage_structure_bsp; usage < k_geometry_cache_usage_count; usage++)
			{
				char const *usage_name = "<unknown>";

				switch (usage)
				{
					case _geometry_cache_usage_structure_bsp:
						usage_name = "structure bsp";
						break;
					case _geometry_cache_usage_structure_lightmap:
						usage_name = "structure lightmap";
						break;
					case _geometry_cache_usage_other:
						usage_name = "other";
						break;
				}

				real megabytes = (real)usage_sizes[usage] / MEG;

				geometry_cache_usage_status_lines[usage].text.print("%s = %.2f", usage_name, megabytes);
			}

			if (page_count > 0)
			{
				long locked_page_count = lruv_get_locked_pages(pc_geometry_cache_globals.cache, k_geometry_cache_locked_block_age);

				if (geometry_cache_debug_options.status)
				{
					geometry_cache_status_lines[_geometry_cache_status_line_size].text.print("geometry size= %d (%.2f megs)", page_count, (real)(page_count * k_geometry_cache_page_size) / MEG);
					geometry_cache_status_lines[_geometry_cache_status_line_locked].text.print("geometry locked= %d (%.2f%%)", locked_page_count, (real)locked_page_count / (real)page_count);
				}
			}

			{
				unsigned long time = system_milliseconds();
				long time_remaining = pc_geometry_cache_globals.stab_reload_time - time + k_geometry_cache_stab_reload_interval_milliseconds;

				if (!pc_geometry_cache_globals.stab_reload_time)
				{
					time_remaining = 0;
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

void geometry_cache_block_new(geometry_block_info *block_info)
{
	match_assert(THIS_FILE, 758, block_info);

	block_info->runtime_cache_block_index = NONE;
}

void geometry_cache_block_delete(geometry_block_info *block_info)
{
	match_assert(THIS_FILE, 771, block_info);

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
	c_geometry_cache_profile_scope profile_scope(L"geometry_cache_block_query");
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
		unsigned long group_tag = cache_file_tag_instance_get(block_info->owner_tag_index)->group_tag;
		long priority;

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

		match_assert(THIS_FILE, 957, load || !blocking);
		match_assert(THIS_FILE, 960, pc_geometry_cache_globals.cache_base_address != NULL);

		if (block_info->runtime_cache_block_index == NONE && load)
		{
			geometry_cache_start_loading_block(block_info, predicted, blocking, request_only, priority);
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
					async_task_change_priority(geometry->geometry_block_task_id, (e_async_priority)_async_priority_blocking_render);
					geometry->priority = (unsigned char)priority;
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

					geometry_cache_block_start_time = system_milliseconds();
					async_yield_until_done_attributed(&geometry->available, true, _yield_for_geometry_cache);
					{
						long owner_tag_index = block_info->owner_tag_index;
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
				static unsigned long last_stabbed_time = 0;

				if (system_milliseconds() - last_stabbed_time > k_geometry_cache_stabbed_report_interval_milliseconds)
				{
					char const *tag_name = tag_get_name(block_info->owner_tag_index);

					terminal_printf(global_real_argb_yellow, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
					error(_error_silent, "YOU GOT STABBED!!!! (this time you really are screwed)");
					terminal_printf(global_real_argb_yellow, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
					c_report_directory report_directory;
					char const *subpath = report_directory.get_path("geometry_stabbed.txt");
					lruv_debug_to_file(
						subpath,
						tag_name,
						block_info->geometry_block_size,
						pc_geometry_cache_globals.cache,
						scenario_debug_to_file,
						geometry_cache_name_block_proc);
					last_stabbed_time = system_milliseconds();
				}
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
			long cache_block_offset = lruv_block_get_address(pc_geometry_cache_globals.cache, block_info->runtime_cache_block_index);
			byte const *base_address;

			match_assert(THIS_FILE, 1052, cache_block_offset >= 0);
			match_assert(THIS_FILE, 1053, cache_block_offset < pc_geometry_cache_globals.cache_base_address_allocation_size);

			base_address = (byte const *)pc_geometry_cache_globals.cache_base_address + cache_block_offset;

			result = geometry_section_verify_block(block_info, block_info->geometry_block_size, base_address);
			if (!result)
			{
				match_vassert(THIS_FILE, 1070, false, g_temporary_string.print("%s has bad cached geometry:%p:%p", tag_get_name(block_info->owner_tag_index), block_info, base_address));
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

static unsigned char geometry_cache_usage_block_proc(long block_index)
{
	unsigned char page_usage = 0;
	geometry_block_datum *geometry = geometry_block_datum_get(block_index);
	unsigned long geometry_group_tag;

	match_assert(THIS_FILE, 1166, geometry->block_info);

	geometry_group_tag = cache_file_tag_instance_get(geometry->block_info->owner_tag_index)->group_tag;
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
		long block_address = lruv_block_get_address(pc_geometry_cache_globals.cache, block_index);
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
				long block_address = lruv_block_get_address(pc_geometry_cache_globals.cache, block_index);
				byte const *base_address = (byte const *)pc_geometry_cache_globals.cache_base_address + block_address;

				geometry_section_block_until_idle(geometry->block_info, geometry->block_info->geometry_block_size, base_address);
			}

			match_vassert(THIS_FILE, 1257, lruv_block_get_age(pc_geometry_cache_globals.cache, block_index) != 0, "attempted to delete a block that was used this frame");
			match_vassert(THIS_FILE, 1258, system_milliseconds() - start_time <= k_geometry_cache_delete_timeout_milliseconds, "geometry cache spinlock on deletion!");
		}

		if (geometry->block_info->runtime_section_data_valid)
		{
			long cache_block_offset = lruv_block_get_address(pc_geometry_cache_globals.cache, block_index);
			byte const *base_address;

			match_assert(THIS_FILE, 1265, cache_block_offset >= 0);
			match_assert(THIS_FILE, 1266, cache_block_offset < pc_geometry_cache_globals.cache_base_address_allocation_size);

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

	match_assert(THIS_FILE, 1296, geometry->block_info);
	csstrnzcpy(buffer, tag_get_name(geometry->block_info->owner_tag_index), buffer_size);

	return buffer;
}

static bool geometry_cache_start_loading_block(geometry_block_info *block_info, bool predicted, bool blocking, bool request_only, long priority)
{
	bool result = false;
	long cache_block_index;
	bool important;

	match_vassert(THIS_FILE, 1341, block_info->geometry_block_offset != NONE && block_info->geometry_block_size > 0, "tried to load invalid geometry cache block");
	match_vassert(THIS_FILE, 1342, block_info->flags.test(_geometry_block_cached_bit), "geometry cache block has not been cached properly");

	important = blocking || request_only;
	cache_block_index = lruv_block_new(pc_geometry_cache_globals.cache, cache_file_round_up_read_size(block_info->geometry_block_size), important ? 1 : k_geometry_cache_locked_block_age);
	if (cache_block_index != NONE)
	{
		long block_address = lruv_block_get_address(pc_geometry_cache_globals.cache, cache_block_index);
		char *base_address = pc_geometry_cache_globals.cache_base_address + block_address;
		unsigned __int64 l_base_address = (unsigned __int64)base_address;
		unsigned __int64 l_start = (unsigned __int64)pc_geometry_cache_globals.cache_base_address;
		unsigned __int64 l_end = l_start + (lruv_get_page_count(pc_geometry_cache_globals.cache) << k_geometry_cache_page_size_bits);
		long new_geometry_index;
		geometry_block_datum *geometry;

		match_assert(THIS_FILE, 1361, pc_geometry_cache_globals.cache_base_address != NULL);
		match_assert(THIS_FILE, 1362, l_base_address >= l_start);
		match_assert(THIS_FILE, 1363, (l_base_address + cache_file_round_up_read_size(block_info->geometry_block_size)) <= l_end);

		new_geometry_index = datum_new_at_index(pc_geometry_cache_globals.geometry_blocks, cache_block_index);
		geometry = geometry_block_datum_get(new_geometry_index);
		match_assert(THIS_FILE, 1371, new_geometry_index==cache_block_index);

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
			(e_async_priority)priority);

		geometry->priority = (unsigned char)priority;

		result = true;
	}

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
			if (section->run_time_dx9_index_buffer == NULL)
			{
				void const *indices = tag_block_get_address(&section->indices);

				geometry_section_index_buffer_new(section);
				rasterizer_index_buffer_new(section->indices.count, indices, &section->run_time_dx9_index_buffer->ib);
			}
		}
		else
		{
			section->run_time_dx9_index_buffer = NULL;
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

			if (water_definition->section.count > 0)
			{
				match_vassert(THIS_FILE, 1645, water_definition->block_info.geometry_block_size > 0, "water_definition->cache_block.geometry_block_size>0");
				geometry_cache_block_load(&water_definition->block_info);
				geometry_section_create_index_buffer(TAG_BLOCK_GET_ELEMENT(&water_definition->section, 0, geometry_section));
			}
		}

		placement_definition = TAG_BLOCK_GET_ELEMENT(&bsp->decorator_placement, 0, c_decorator_placement_definition);
		if (placement_definition)
		{
			for (index = 0; index < placement_definition->cache_block_count; index++)
			{
				c_decorator_cache_block &cache_block = placement_definition->get_decorator_cache_block(index);

				if (cache_block.loaded_in_cache())
				{
					if (cache_block.get_data()->decal_indices.count > 0)
					{
						void *indices = TAG_BLOCK_GET_ELEMENT(&cache_block.get_data()->decal_indices, 0, short);
						if (indices)
						{
							rasterizer_index_buffer_new(cache_block.get_data()->decal_indices.count, indices, &cache_block.decal_index_buffer);
						}
					}

					if (cache_block.get_data()->sprite_indices.count > 0)
					{
						void *indices = TAG_BLOCK_GET_ELEMENT(&cache_block.get_data()->sprite_indices, 0, short);
						if (indices)
						{
							rasterizer_index_buffer_new(cache_block.get_data()->sprite_indices.count, indices, &cache_block.sprite_index_buffer);
						}
					}
				}
			}

			scenario *current_scenario = global_scenario_get();

			for (index = 0; index < placement_definition->get_group_count(); index++)
			{
				s_decorator_group &group = placement_definition->get_decorator_group(index);
				c_decorator_set_definition *decorator_set = (c_decorator_set_definition *)tag_get(DECORATOR_SET_DEFINITION_TAG, TAG_BLOCK_GET_ELEMENT(&current_scenario->decorator_palette, group.decorator_set_index, tag_reference)->index);

				if (decorator_set->loaded_in_cache() && decorator_set->indices.count > 0)
				{
					void const *indices = tag_block_get_address(&decorator_set->indices);
					if (indices)
					{
						rasterizer_index_buffer_new(decorator_set->indices.count, indices, &decorator_set->hardware_index_buffer);
					}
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

			match_assert(THIS_FILE, 1710, instance_definition);

			geometry_block_info *block_info = &instance_definition->block_info;

			if (block_info->geometry_block_size > 0)
			{
				geometry_cache_block_load(block_info);
			}
		}

		lightmap = (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, reference->structure_lightmap.index);
		lightmap_group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
		match_assert(THIS_FILE, 1727, lightmap_group);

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
		long index;

		if (placement_definition)
		{
			for (index = 0; index < placement_definition->cache_block_count; index++)
			{
				c_decorator_cache_block &cache_block = placement_definition->get_decorator_cache_block(index);

				cache_block.delete_decal_index_buffer();
				cache_block.delete_sprite_index_buffer();
			}

			scenario *current_scenario = global_scenario_get();

			for (index = 0; index < placement_definition->get_group_count(); index++)
			{
				s_decorator_group &group = placement_definition->get_decorator_group(index);
				c_decorator_set_definition *decorator_set = (c_decorator_set_definition *)tag_get(DECORATOR_SET_DEFINITION_TAG, TAG_BLOCK_GET_ELEMENT(&current_scenario->decorator_palette, group.decorator_set_index, tag_reference)->index);

				decorator_set->delete_index_buffer();
			}
		}

		if (bsp->water_definitions.count > 0)
		{
			s_water_definition *water_definition = TAG_BLOCK_GET_ELEMENT(&bsp->water_definitions, 0, s_water_definition);

			if (water_definition->section.count > 0)
			{
				match_vassert(THIS_FILE, 1837, water_definition->block_info.geometry_block_size > 0, "water_definition->cache_block.geometry_block_size>0");

				geometry_section *section = TAG_BLOCK_GET_ELEMENT(&water_definition->section, 0, geometry_section);

				match_assert(THIS_FILE, 1842, section);

				if (section->run_time_dx9_index_buffer)
				{
					rasterizer_index_buffer_delete(section->run_time_dx9_index_buffer->ib);
					section->run_time_dx9_index_buffer->ib = NONE;
					geometry_section_index_buffer_delete(section);
				}
			}
		}

		g_geometry_cache_index_buffers_created = false;
	}
}

#else

/* ---------- code */

/* The tools have the geometry of every model in memory: there is nothing to cache. */

void geometry_cache_open(void)
{
}

/* Nobody calls this one: the name is a guess. A thread frees the buffers of the old map when the new one has been drawn for a while. */

void geometry_cache_update_for_render(void)
{
}

bool geometry_cache_is_blocking(void)
{
	return false;
}

/* Nobody calls this one nor the two behind _geometry_cache_block_query: the names follow the order of 2004. */

void geometry_cache_debug_render(void)
{
}

long geometry_cache_get_locked_size(void)
{
	return 0;
}

/* Nobody calls these two and nothing reads the flag. The names are ours. */

#endif
