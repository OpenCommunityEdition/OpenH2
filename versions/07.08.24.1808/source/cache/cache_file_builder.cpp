/* the programs of 2007 are Unicode programs */
#define UNICODE
#define _UNICODE

/* ---------- headers */

#define STATIC_STRING_HAS_VPRINT

#include "cseries/cseries.h"
#include "animations/animation_compression_stats.h"
#include "animations/animation_definitions.h"
#include "bitmaps/bitmap_extract.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_file_block_sizes.h"
#include "cache/cache_file_builder.h"
#include "ai/sector.h"
#include "architect/architect_directories.h"
#include "cache/cache_file_dynamic.h"
#include "cache/cache_file_resource_database.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/geometry_cache.h"
#include "cache/predicted_resources.h"
#include "cache/wdp.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/runtime_platform.h"
#include "cseries/sort.h"
#include "effects/particle_model_definitions.h"
#include "decorators/decorator_definitions.h"
#include "decorators/decorators.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_options.h"
#include "geometry/geometry_block.h"
#include "geometry/geometry_definitions_new.h"
#include "items/item_definitions.h"
#include "items/weapon_definitions.h"
#include "main/main_game.h"
#include "memory/array.h"
#include "memory/resource_database.h"
#include "models/render_model_definitions.h"
#include "objects/object_definitions.h"
#include "physics/collision_bsp_physics_definitions.h"
#include "physics/collision_model_definitions.h"
#include "physics/physics_model_definitions.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "render/weather_system_definitions.h"
#include "render/render_water.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shell/shell.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "sound/sound_effect_template_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/files.h"
#include "tag_files/string_id_constants.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_files_sync_host_target.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include "units/unit_definitions.h"

#include "cseries/atl_debug_memory.h"

#include <atlstr.h>
#include <direct.h>
#include <shlwapi.h>
#include <map>
#include <set>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "..\\cache\\cache_file_builder.cpp"

enum
{
	/* Where the xbox loads the tags. */
	k_tag_cache_base_address = 0
};

enum
{
	MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_SHARED = 10000,
	MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_TOTAL = FIRST_SHARED_TAG_INSTANCE_INDEX + MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_SHARED
};

enum
{
	/* what the tags of a shared map may take; the tags of a multiplayer scenario lie behind them. The name is ours. */
	k_shared_tags_size = 20 * MEG
};

enum
{
	k_maximum_simulation_definition_table_elements = 512
};

enum
{
	_tag_memory_tag_field = 0,
	_tag_memory_string,
	_tag_memory_padding,
	_tag_memory_tag_splat,
	_tag_memory_infidel,
	_tag_memory_bitmap,
	_tag_memory_low_detail_bitmap,
	_tag_memory_sound,
	_tag_memory_vertex_buffer,
	_tag_memory_geometry,
	_tag_memory_shared,
	_tag_memory_duplicate,
	_tag_memory_total,
	k_tag_memory_count
};

enum
{
	k_tag_memory_name_length = 1024,
	k_tag_memory_line_length = 230
};

enum
{
	BUILD_CACHE_FILE_SCRATCH_SIZE = 0x8000000
};

enum
{
	/* a larger block is reported */
	k_maximum_safe_geometry_block_size = 400 * 1024
};

enum
{
	k_maximum_string_id_storage = 0x60000
};

enum
{
	k_language_pack_buffer_size = 0x40000,
	k_max_strings_per_language = 0x8000
};

/* What becomes of a resource. The first is _add_resource_succeeded. */
enum e_add_shared_resource_result
{
	_add_shared_resource_failed = 0,
	_add_shared_resource_added,
	_add_shared_resource_duplicate,
	_add_shared_resource_shared
};

/* ---------- macros */

#define ALIGN_UP(value, bits) (((value) + MASK(bits)) & ~MASK(bits))
#define ADD_STRING_ID(array, name) (array).add_element(&(string_id const &)(name))
#define BYTES_TO_MEGABYTES(size) (size) / (real)MEG

/* ---------- types */

/* What is left of a block, a data and a reference in the cache file. */
struct s_cache_file_tag_block
{
	long count;
	unsigned long address;
};

struct s_cache_file_tag_data
{
	long size;
	unsigned long address;
};

struct s_cache_file_tag_reference
{
	unsigned long group_tag;
	long index;
};

/* What a tag takes in the cache file. */
struct tag_memory_instance
{
	long memory_usage[k_tag_memory_count];
};

/* What all blocks or data of a definition take in the tags of a group. */
struct tag_memory_block
{
	tag_block_definition const *block_definition;
	tag_data_definition const *data_definition;
	long tag_block_count;
	long tag_block_element_count;
	long tag_block_field_size;
	long tag_block_padding_size;
	long tag_data_count;
	long tag_data_size;
};

struct tag_memory_group
{
	unsigned long group_tag;
	array_template<tag_memory_block> blocks;
};

/* What the other cache files have already, by e_shared_resource_database_type, and what this one has. */
struct s_cache_file_sharing_globals
{
	e_scenario_type scenario_type;
	c_cache_file_resource_database databases[k_shared_resource_database_type_count];
	c_cache_file_resource_database duplicate_database;
	c_static_array<bool, k_shared_resource_database_type_count> database_valid;
};

/* Which tags of the shared maps the tags there need. The names of the members are ours, except the first and dependency_count. */
struct s_shared_tag_dependency_header
{
	long dependency_count;
};

struct s_shared_tag_dependency_range
{
	long first_dependency_index;
	long dependency_count;
};

struct s_shared_tag_dependency_info
{
	s_shared_tag_dependency_header *header;
	s_shared_tag_dependency_range *ranges;
	long *dependencies;
};

/* Collects the strings of all string lists, by language. */
class c_language_packer
{
public:
	static bool pack_languages(bool uses_shared_tags);
	static void write_language_packs(s_cache_file_header *header, bool uses_shared_tags);

private:
	static c_language_pack *m_language_packs[k_language_count];
};

/* Compares the sizes that the blocks of all tag groups have in the cache file with those of tag_group_redemption_list.h. */
class c_cache_file_block_size_verifier
{
public:
	c_cache_file_block_size_verifier();

	bool verify(void);
	void print_list(void);

private:
	void verify_group(tag_group const *group);
	void verify_block(tag_block_definition const *definition, long cache_file_element_size);
	void verify_children(tag_block_definition const *definition);

	std::map<CAtlStringW, long> m_sizes;
	std::set<tag_block_definition const *> m_verified_blocks;
	bool m_valid;
	bool m_print_list;
};

/* ---------- prototypes */

static unsigned long align_virtual_address(unsigned long address, long alignment_bits);
static byte *align_stream(byte *stream, short alignment_bits);
bool verify_cache_file_block_sizes(void);
bool build_cache_file_cull_tags(void);
static bool postprocess_animation_data(bool uses_shared_tags);
static bool __cdecl simulation_definition_sort_proc(void const *a, void const *b, void const *context);
bool build_simulation_definition_table(void);
bool build_object_predicted_resources(void);
bool build_shader_predicted_resources(void);
bool build_first_person_weapon_predicted_resources(void);
void dump_tag_memory(tag_memory_instance *instances);
void dump_sound_memory(void);
void dump_scenario_tags(void);
void build_cache_file_printf(char const *format, ...);
static bool shared_map_open(wchar_t const *cache_file_path, s_cache_file_header *header, HANDLE *out_file_handle);
static bool shared_map_read(HANDLE file_handle, long offset, long length, void *buffer);
static int __cdecl shared_tag_compare(void *context, void const *a, void const *b);
static bool shared_tags_load(s_shared_tag_list *shared_tags, s_shared_tag_list *unsorted_shared_tags, s_shared_tag_dependency_info *dependency_info);
static void build_cache_file_vprintf(char const *format, va_list arguments);
bool build_scenario_predicted_resources(void);
bool build_cache_file_strip_debug_geometry(void);
void dump_block_memory(void);
static bool can_share_definition(unsigned long group_tag, void const *definition);
static bool find_shared_block(long alignment_bits, void const *block, long block_size, unsigned long virtual_base_address, unsigned long *in_out_virtual_base_address);
static tag_memory_group *find_tag_memory_group(unsigned long group_tag);
static tag_memory_block *find_tag_memory_block(long tag_index, tag_block_definition const *block_definition);
static tag_memory_block *find_tag_memory_data(long tag_index, tag_data_definition const *data_definition);
static void attribute_tag_memory(long tag_index, long memory_type, long memory_size);
static void attribute_block_memory(tag_memory_block *block_memory, long element_count, long field_size);
static void attribute_block_padding(tag_memory_block *block_memory, long padding_size);
static void attribute_data_memory(tag_memory_block *block_memory, long data_size);
void dump_group_memory(void);
static e_shared_resource_database_type get_own_shared_resource_database_type(void);
static void build_cache_file_log_open(void);
static bool __cdecl tag_group_sort_proc(void const *a, void const *b, void const *context);
static bool shared_resource_database_read(e_shared_resource_database_type database_type, s_cache_file_header *header);
static bool shared_resource_database_write(s_cache_file_header const *header, e_shared_resource_database_type database_type);
static bool scenario_uses_shared_resource_database(e_shared_resource_database_type database_type);
static bool build_cache_file_begin_sharing(s_cache_file_header *header);
static bool build_cache_file_end_sharing(s_cache_file_header const *header);
static bool build_cache_file_process_all_structure_bsps(void);
static bool build_cache_file_add_string_ids(s_cache_file_header *header, char *scratch);
static bool build_cache_file_add_debug_tag_names(s_cache_file_header *header, s_shared_tag_dependency_info const *dependency_info, s_shared_tag_list const *shared_tags, char *scratch);
static bool build_cache_file_add_structure_bsps(void *scratch, long tag_instances_size, unsigned long virtual_base_address, long *out_maximum_structure_bsp_size);
bool build_cache_file_add_tags(s_cache_file_header *header, s_shared_tag_dependency_info const *dependency_info, s_shared_tag_list const *shared_tags, byte *scratch, byte *geometry_scratch, long *in_out_tag_instances_size, long maximum_structure_bsp_size, unsigned long virtual_base_address, bool uses_shared_tags);
static int __cdecl shared_tag_compare_index(void *context, void const *key, void const *datum);
static char const *shared_tag_get_name(s_shared_tag_list const *shared_tags, long shared_tag_absolute_index, unsigned long *group_tag, long *tag_index);
static void shared_tag_dependencies_mark(s_shared_tag_dependency_info const *dependency_info, bool *missing_tags, long missing_tags_size, long absolute_shared_tag_index);
static void shared_tag_dependencies_find_missing(s_shared_tag_dependency_info const *dependency_info, bool *missing_tags, long missing_tags_size);
static bool build_cache_file_add_shared_tag_dependency_graph(s_cache_file_header *header, void *scratch);
static long tag_block_get_dependencies(long *dependencies, long dependency_size, tag_block_definition const *definition, tag_block *block);
static bool build_cache_file_write_header_and_compress(s_cache_file_header *header);
static long add_resource_result_get_memory_type(long memory_type, long result);
static e_add_resource_result build_cache_file_add_shared_resource(void *context, void const *data, long data_size, long *out_offset);
static bool build_cache_file_add_geometry_block(void *scratch, long owner_tag_index, void *owner_structure, long owner_structure_size, tag_block_definition const *owner_block_definition, tag_block *tag_section, geometry_block_info *geometry_block, long *out_block_size);
bool build_cache_file_add_geometry_blocks(void *scratch, s_cache_file_header *header, bool uses_shared_tags);
static bool build_cache_file_add_animation_blocks(void);
static bool build_cache_file_add_bitmap_pixels(void *scratch, bool uses_shared_tags);
bool build_cache_file_add_sound_samples(void *scratch, bool uses_shared_tags);
static unsigned long tag_data_xor(tag_data const *data, unsigned long checksum);
static unsigned long build_cache_file_structure_checksum(void);
void build_cache_file_for_scenario(wchar_t **arguments);
void build_cache_file_for_scenario_and_sync(char **arguments);
void build_cache_file_for_scenario_and_run(char **arguments);
void build_cache_file_language_version(char **arguments);
void build_cache_file_language(char **arguments);

bool hs_scenario_postprocess(bool hack);
bool scenario_write_patch_file(long scenario_index, unsigned long checksum);
void predicted_resources_clear(tag_block *predicted_resources);
void predicted_resources_add_resource(tag_block *predicted_resources, short type, long tag_index, short resource_index);
void predicted_resources_add_resources_from_model_tag(tag_block *predicted_resources, long model_index, bool add_geometry, bool add_bitmaps);
void predicted_resources_add_resources_from_render_model_tag(tag_block *predicted_resources, long render_model_index, bool add_geometry, bool add_bitmaps);
void predicted_resources_add_resources_from_shader_tag(tag_block *predicted_resources, long shader_index);
void predicted_resources_add_resources_from_effect_tag(tag_block *predicted_resources, long effect_index);
void predicted_resources_add_resources_from_weapon_tag(tag_block *predicted_resources, long weapon_index);

/* ---------- globals */

static bool const k_tracked_build = true;

extern bool g_cache_file_build_in_progress;
extern geometry_vertex_buffer_interface const tag_vertex_buffer_interface;
extern tag_block_definition syntax_datum_block;
extern tag_block_definition predicted_resource_block;
extern tag_block_definition shader_postprocess_definition_new_block;
extern tag_block_definition shader_postprocess_level_of_detail_block;
extern tag_data_definition hs_string_data_definition;

char const *k_tag_memory_names[k_tag_memory_count] =
{
	"tag",
	"string",
	"padding",
	"tag splat",
	"infidel",
	"bitmap",
	"lowdetail",
	"sound",
	"vertices",
	"geometry",
	"shared",
	"duplicate",
	"total"
};

static array_template<tag_memory_group> tag_memory_groups;

static long sound_class_sizes[NUMBER_OF_SOUND_CLASSES];
static long sound_class_permutation_counts[NUMBER_OF_SOUND_CLASSES];
static tag_memory_instance tag_memory_instances[MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_TOTAL];
static s_file_reference log_file;
static bool log_file_open;
long total_string_size;
static long shared_block_size;
static byte *tags_stream;

static s_cache_file_sharing_globals sharing_globals;
static c_resource_database<unsigned long> shared_block_database;
static bool report_resource_database_size = true;

static char const *shared_resource_database_paths[k_shared_resource_database_type_count] =
{
	"bin\\ui_shared_resource_database.bin",
	"bin\\multiplayer_shared_resource_database.bin",
	"bin\\single_player_shared_resource_database.bin"
};

static char const *shared_resource_header_paths[k_shared_resource_database_type_count] =
{
	"bin\\ui_shared_resource_header.bin",
	"bin\\multiplayer_shared_resource_header.bin",
	"bin\\single_player_shared_resource_header.bin"
};

static char const *shared_resource_map_paths[k_shared_resource_database_type_count] =
{
	"maps\\mainmenu.map",
	"maps\\shared.map",
	"maps\\single_player_shared.map"
};

c_language_pack *c_language_packer::m_language_packs[k_language_count];
std::map<tag_block_definition const *, long> shared_tag_blocks;
std::map<tag_data_definition const *, long> shared_tag_data;
/* How often the blocks of a definition are in the cache file, and what they take. */
std::map<tag_block_definition const *, std::pair<long, long> > tag_block_memory;

/* ---------- code */

static unsigned long align_virtual_address(unsigned long address, long alignment_bits)
{
	unsigned long mask = MASK(alignment_bits);

	return (address + mask) & ~mask;
}

static byte *align_stream(byte *stream, short alignment_bits)
{
	unsigned long address = (unsigned long)stream;
	unsigned long mask = MASK(alignment_bits);

	if (address & mask)
	{
		address = (address | mask) + 1;
	}

	return (byte *)address;
}

/* A step of the build: reports how long it took and how large the file is now. */
#define BUILD_CACHE_FILE_REPORT_STEP(name) \
	build_cache_file_printf(name " %f seconds %d bytes\n", (system_milliseconds() - start_time) / 1000.0f, build_cache_file_size()); \
	fflush(stdout); \
	if (!success) \
	{ \
		goto build_finished; \
	}

#define BUILD_CACHE_FILE_STEP(name, step) \
	start_time = system_milliseconds(); \
	step; \
	BUILD_CACHE_FILE_REPORT_STEP(name)

bool build_cache_file(char const *utf8_path, long minor_version, e_runtime_platform_type platform_type)
{
	bool map_disposed = true;
	bool success;
	unsigned long total_start_time = system_milliseconds();
	unsigned long start_time;
	game_options options;
	s_shared_tag_list *shared_tags = NULL;
	s_shared_tag_list *unsorted_shared_tags = NULL;
	bool uses_shared_tags = false;
	unsigned long tag_virtual_base_address = 0;
	long maximum_tags_size = NONE;
	bool builds_shared_tags = false;
	s_shared_tag_dependency_info dependency_info = { NULL };
	wchar_t const *name;
	wchar_t scenario_path[260];

	if (!MultiByteToWideChar(CP_UTF8, 0, utf8_path, -1, scenario_path, NUMBEROF(scenario_path)))
	{
		match_vassert(THIS_FILE, 514, false, "false");
	}

	void *scratch_allocation = match_malloc(THIS_FILE, 525, BUILD_CACHE_FILE_SCRATCH_SIZE + 31);
	byte *scratch = (byte *)ALIGN_UP((unsigned long)scratch_allocation, 5);
	void *geometry_scratch_allocation = match_malloc(THIS_FILE, 529, BUILD_CACHE_FILE_SCRATCH_SIZE + 31);
	byte *geometry_scratch = (byte *)ALIGN_UP((unsigned long)geometry_scratch_allocation, 5);

	match_assert(THIS_FILE, 532, !IsBadWritePtr(scratch, BUILD_CACHE_FILE_SCRATCH_SIZE));
	match_assert(THIS_FILE, 533, !IsBadWritePtr(geometry_scratch, BUILD_CACHE_FILE_SCRATCH_SIZE));
	match_assert(THIS_FILE, 534, scratch && geometry_scratch);
	match_assert(THIS_FILE, 535, !((unsigned long)scratch&31));
	match_assert(THIS_FILE, 536, !((unsigned long)geometry_scratch&31));

	if (PathIsRelativeW(scenario_path))
	{
		wchar_t absolute_path[260];

		GetCurrentDirectoryW(NUMBEROF(absolute_path), absolute_path);
		architect_set_root_directory(absolute_path);

		if (!wcsstr(absolute_path, L"\\tags\\"))
		{
			wcscat_s(absolute_path, NUMBEROF(absolute_path), L"\\tags\\");
		}

		csnzprintf(absolute_path, NUMBEROF(absolute_path), L"%s%s", absolute_path, scenario_path);
		architect_set_override_directory(absolute_path);
	}
	else
	{
		wchar_t base_path[260];
		wchar_t *base_path_tags;
		wchar_t *scenario_path_tags;

		architect_set_override_directory(scenario_path);
		wcscpy_s(base_path, NUMBEROF(base_path), scenario_path);
		base_path_tags = wcsstr(base_path, L"\\tags\\");

		if (base_path_tags)
		{
			*base_path_tags = 0;
			architect_set_root_directory(base_path);
		}

		scenario_path_tags = wcsstr(scenario_path, L"\\tags\\");

		if (scenario_path_tags)
		{
			wcsncpy_s(scenario_path, csstrnlen(scenario_path, NUMBEROF(scenario_path)), scenario_path_tags + 6, csstrnlen(scenario_path_tags, NUMBEROF(scenario_path)));
		}
	}

	name = tag_name_strip_path(scenario_path);
	g_cache_file_build_in_progress = true;
	runtime_platform_set_building_for_cache_file(true);
	error_specificy_subfolder(c_string_converter(name).get_utf8());
	build_cache_file_log_open();
	/* an original bug: the name of the language has wide characters */
	build_cache_file_printf("starting to build cache file language= %s minor version= %d\n", get_language_display_name(runtime_platform_get_language()), minor_version);
	_mkdir("maps");

	start_time = system_milliseconds();
	success = verify_cache_file_block_sizes();

	if (!success)
	{
		error(_error_log, c_string_resource(2576).c_str());
	}
	else
	{
		e_runtime_platform_type old_platform_type;
		geometry_vertex_buffer_interface const *old_vertex_buffer_interface;
		long wdp_result;
		unsigned long load_flags;
		char utf8_scenario_path[256];
		scenario *scenario_to_build;
		e_scenario_type scenario_type;
		long scenario_index;

		BUILD_CACHE_FILE_REPORT_STEP("verify_cache_file_block_sizes");

		csmemset(tag_memory_instances, 0, sizeof(tag_memory_instances));
		old_platform_type = set_runtime_platform_type(platform_type);
		old_vertex_buffer_interface = geometry_vertex_buffer_interface_set(&tag_vertex_buffer_interface);
		wdp_result = wdp_initialize();

		if (wdp_result < 0)
		{
			error(_error_log, "wdp_initialize returned %x.\n", wdp_result);
			goto build_failed;
		}

		load_flags = 0;
		SET_BIT(load_flags, _tag_load_without_children_bit, true);
		SET_BIT(load_flags, _tag_load_without_postprocess_bit, true);

		if (!WideCharToMultiByte(CP_UTF8, 0, scenario_path, -1, utf8_scenario_path, NUMBEROF(utf8_scenario_path), NULL, NULL))
		{
			error(_error_log, "### SCENARIO PATH CAN'T BE CONVERTED TO UTF-8.\n");
			goto build_failed;
		}

		scenario_index = tag_load(SCENARIO_GROUP_TAG, utf8_scenario_path, load_flags);

		if (scenario_index == NONE)
		{
			error(_error_log, "### FAILED TO LOAD SCENARIO TAG.\n");
			goto build_failed;
		}

		scenario_to_build = (scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
		scenario_type = scenario_to_build->type;
		tag_unload(scenario_index);

		if (scenario_type != _scenario_type_multiplayer)
		{
			error(_error_log, "### SCENARIO IS NOT MULTIPLAYER.\n");
			goto build_failed;
		}

		switch (scenario_type)
		{
		case _scenario_type_multiplayer_shared:
			builds_shared_tags = true;
			uses_shared_tags = false;
			tag_virtual_base_address = 0;
			maximum_tags_size = k_shared_tags_size;
			tag_groups_initialize_for_shared_tags(NULL);
			break;
		case _scenario_type_multiplayer:
			uses_shared_tags = true;
			tag_virtual_base_address = k_shared_tags_size;
			maximum_tags_size = NONE;
			shared_tags = (s_shared_tag_list *)match_malloc(THIS_FILE, 690, sizeof(s_shared_tag_list));

			if (!shared_tags)
			{
				error(_error_log, "### FAILED TO ALLOCATE MEMORY FOR SHARED TAG INDEX\n");
				goto build_failed;
			}

			unsorted_shared_tags = (s_shared_tag_list *)match_malloc(THIS_FILE, 697, sizeof(s_shared_tag_list));

			if (!unsorted_shared_tags)
			{
				error(_error_log, "### FAILED TO ALLOCATE MEMORY FOR SHARED TAG INDEX\n");
				goto build_failed;
			}

			csmemset(shared_tags, 0, sizeof(s_shared_tag_list));
			csmemset(unsorted_shared_tags, 0, sizeof(s_shared_tag_list));
			string_id_reset();

			if (!shared_tags_load(shared_tags, unsorted_shared_tags, &dependency_info))
			{
				csmemset(&dependency_info, 0, sizeof(dependency_info));
				error(_error_log, "### FAILED TO LOAD SHARED TAG INDEX AND DEPENDENCY INFO\n");
				goto build_failed;
			}

			tag_groups_initialize_for_shared_tags(shared_tags);
			break;
		default:
			uses_shared_tags = false;
			tag_virtual_base_address = 0;
			maximum_tags_size = NONE;
			break;
		}

		game_options_new(&options);
		options.game_mode = _game_mode_editor;
		csstrnzcpy(options.scenario_path, scenario_path, NUMBEROF(options.scenario_path));

		start_time = system_milliseconds();
		success = main_game_load_map(&options);

		if (!success)
		{
			error(_error_log, c_string_resource(2577).c_str());
			goto build_failed;
		}

		BUILD_CACHE_FILE_REPORT_STEP("scenario_load");
		BUILD_CACHE_FILE_STEP("game_initialize_for_new_map", game_initialize_for_new_map(&options));
		map_disposed = false;
		BUILD_CACHE_FILE_STEP("game_create_objects", game_create_objects());

		start_time = system_milliseconds();
		success = build_cache_file_process_all_structure_bsps();

		if (!success)
		{
			error(_error_category_environment, _error_log, c_string_resource(2578).c_str());
			goto build_failed;
		}

		BUILD_CACHE_FILE_REPORT_STEP("build_cache_file_process_all_structure_bsps");

		start_time = system_milliseconds();
		success = hs_scenario_postprocess(true);

		if (!success)
		{
			error(_error_category_design, _error_log, c_string_resource(2579).c_str());
			goto build_failed;
		}

		BUILD_CACHE_FILE_REPORT_STEP("hs_scenario_postprocess");
		BUILD_CACHE_FILE_STEP("game_dispose_from_old_structure_bsp", game_dispose_from_old_structure_bsp());
		BUILD_CACHE_FILE_STEP("game_dispose_from_old_map", game_dispose_from_old_map());
		map_disposed = true;
		BUILD_CACHE_FILE_STEP("build_cache_file_cull_tags", success = build_cache_file_cull_tags());
		BUILD_CACHE_FILE_STEP("postprocess_animation_data", success = postprocess_animation_data(uses_shared_tags));
		BUILD_CACHE_FILE_STEP("build_object_predicted_resources", success = build_object_predicted_resources());
		BUILD_CACHE_FILE_STEP("build_shader_predicted_resources", success = build_shader_predicted_resources());
		BUILD_CACHE_FILE_STEP("build_first_person_weapon_predicted_resources", success = build_first_person_weapon_predicted_resources());
		BUILD_CACHE_FILE_STEP("build_scenario_predicted_resources", success = build_scenario_predicted_resources());
		BUILD_CACHE_FILE_STEP("build_cache_file_strip_debug_geometry", success = build_cache_file_strip_debug_geometry());
		BUILD_CACHE_FILE_STEP("build_simulation_definition_table", build_simulation_definition_table());
		BUILD_CACHE_FILE_STEP("scenario_write_patch_file", success = scenario_write_patch_file(global_scenario_index, 0));

		{
			s_cache_file_header header;
			long tag_instances_size;
			long largest_structure_bsp_size = 0;

			csmemset(&header, 0, sizeof(header));
			header.name.set(c_string_converter(name).get_utf8());
			header.scenario_type = global_scenario_get()->type;
			header.header_signature = k_cache_file_header_signature;
			header.version = k_cache_file_version;
			header.footer_signature = k_cache_file_footer_signature;
			header.language = runtime_platform_get_language();
			header.tag_path.set(c_string_converter(scenario_path).get_utf8());
			header.minor_version_number = minor_version;
			get_current_file_time(&header.creation_date);

			if (k_tracked_build)
			{
				header.build_number.set(BUILD_STRING);
			}

			BUILD_CACHE_FILE_STEP("build_cache_file_prepare_sound_gestalt", success = cache_file_sound_definitions_create_gestalt(&header, uses_shared_tags));
			BUILD_CACHE_FILE_STEP("build_cache_file_begin_sharing", success = build_cache_file_begin_sharing(&header));
			BUILD_CACHE_FILE_STEP("build_cache_file_begin", success = build_cache_file_begin(name));
			BUILD_CACHE_FILE_STEP("build_cache_file_add_tags", success = build_cache_file_add_tags(&header, &dependency_info, unsorted_shared_tags, NULL, NULL, &tag_instances_size, 0, 0, uses_shared_tags));
			BUILD_CACHE_FILE_STEP("build_cache_file_add_sound_samples", success = build_cache_file_add_sound_samples(scratch, uses_shared_tags));
			BUILD_CACHE_FILE_STEP("build_cache_file_sound_gestalt", success = cache_file_sound_definitions_build_gestalt(&header, uses_shared_tags));
			BUILD_CACHE_FILE_STEP("build_cache_file_add_geometry_blocks", success = build_cache_file_add_geometry_blocks(scratch, &header, uses_shared_tags));
			BUILD_CACHE_FILE_STEP("build_cache_file_add_animation_blocks", success = build_cache_file_add_animation_blocks());
			BUILD_CACHE_FILE_STEP("build_cache_file_add_structure_bsps", success = build_cache_file_add_structure_bsps(scratch, tag_instances_size, tag_virtual_base_address, &largest_structure_bsp_size));
			BUILD_CACHE_FILE_STEP("build_cache_file_add_string_ids", success = build_cache_file_add_string_ids(&header, (char *)scratch));
			BUILD_CACHE_FILE_STEP("build_cache_file_add_debug_tag_names", success = build_cache_file_add_debug_tag_names(&header, &dependency_info, unsorted_shared_tags, (char *)scratch));
			BUILD_CACHE_FILE_STEP("language_packing",
				success = c_language_packer::pack_languages(uses_shared_tags);

				if (success)
				{
					c_language_packer::write_language_packs(&header, uses_shared_tags);
				});
			BUILD_CACHE_FILE_STEP("build_cache_file_add_bitmap_pixels", success = build_cache_file_add_bitmap_pixels(scratch, uses_shared_tags));

			if (builds_shared_tags)
			{
				BUILD_CACHE_FILE_STEP("build_cache_file_add_shared_tag_dependency_graph", success = build_cache_file_add_shared_tag_dependency_graph(&header, scratch));
			}
			else
			{
				header.shared_tag_dependencies_offset = NONE;
				header.shared_tag_dependencies_size = 0;
			}

			BUILD_CACHE_FILE_STEP("build_cache_file_add_tags",
				success = build_cache_file_add_tags(&header, &dependency_info, unsorted_shared_tags, scratch, geometry_scratch, &tag_instances_size, largest_structure_bsp_size, tag_virtual_base_address, uses_shared_tags);

				if (success && maximum_tags_size != NONE && cache_file_round_up_read_size(header.total_tags_size) > maximum_tags_size)
				{
					error(_error_log, "### TAG DATA SIZE EXCEEDS MAXIMUM FOR THIS CACHE FILE TYPE.\n");
					success = false;
				});
			BUILD_CACHE_FILE_STEP("build_cache_file_end_sharing", success = build_cache_file_end_sharing(&header));

			if (success && uses_shared_tags)
			{
				header.structure_checksum = build_cache_file_structure_checksum();
			}

			BUILD_CACHE_FILE_STEP("build_cache_file_write_header_and_compress", success = build_cache_file_write_header_and_compress(&header));

			build_cache_file_printf("successfully built cache file.\n");
			build_cache_file_printf("total time %f\n", (system_milliseconds() - total_start_time) / 1000.0f);
			build_cache_file_printf("\n");
			build_cache_file_printf("Respect the Rights of Others:\n");
			build_cache_file_printf("By making this custom map available, you acknowledge that you are solely\n");
			build_cache_file_printf("responsible for its content.  You agree that you have all necessary rights\n");
			build_cache_file_printf("to make this content publicly available and that it complies with all\n");
			build_cache_file_printf("applicable laws and does not violate the rights of any person or entity.\n");
		}

build_finished:
		dump_block_memory();
		dump_tag_memory(tag_memory_instances);
		dump_group_memory();
		dump_sound_memory();
		dump_scenario_tags();
		tag_memory_groups.clear();

		if (!success)
		{
			build_cache_file_cancel();
			error(_error_log, c_string_resource(2580).c_str());
		}

		wdp_dispose();

build_failed:
		if (dependency_info.header)
		{
			match_free(THIS_FILE, 1034, dependency_info.header);
			csmemset(&dependency_info, 0, sizeof(dependency_info));
		}

		if (!map_disposed)
		{
			if (game_get_active_structure_bsp_index() != NONE)
			{
				game_dispose_from_old_structure_bsp();
			}

			game_dispose_from_old_map();
		}

		file_close(&log_file);
		log_file_open = false;
		scenario_unload();
		geometry_vertex_buffer_interface_set(old_vertex_buffer_interface);
		set_runtime_platform_type(old_platform_type);
	}

	if (shared_tags)
	{
		match_free(THIS_FILE, 1060, shared_tags);
	}

	if (unsorted_shared_tags)
	{
		match_free(THIS_FILE, 1065, unsorted_shared_tags);
	}

	match_free(THIS_FILE, 1068, geometry_scratch_allocation);
	match_free(THIS_FILE, 1069, scratch_allocation);
	g_cache_file_build_in_progress = false;

	return success;
}

c_cache_file_block_size_verifier::c_cache_file_block_size_verifier() :
	m_print_list(false)
{
	for (long index = 0; index < number_of_cache_file_block_sizes; index++)
	{
		s_cache_file_block_size const *redemption_entry = &cache_file_block_sizes[index];

		match_vassert(THIS_FILE, 1125, redemption_entry->element_size_string, "redemption_entry->size_string");

		std::map<CAtlStringW, long>::const_iterator block_entry = m_sizes.find(redemption_entry->element_size_string);

		if (block_entry == m_sizes.end())
		{
			m_sizes[redemption_entry->element_size_string] = redemption_entry->cache_file_element_size;
		}
		else if (block_entry->second != redemption_entry->cache_file_element_size)
		{
			error(_error_log, c_string_resource(2582).c_str(), c_string_converter(redemption_entry->element_size_string).get_wide());
			match_vassert(THIS_FILE, 1141, false, "see previous error NOW!");
			m_valid = false;
		}
	}
}

bool c_cache_file_block_size_verifier::verify(void)
{
	m_valid = true;
	m_verified_blocks.clear();

	for (tag_group const *group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
	{
		verify_group(group);
	}

	return m_valid;
}

void c_cache_file_block_size_verifier::print_list(void)
{
	bool old_print_list = m_print_list;

	m_print_list = true;
	verify();
	m_print_list = old_print_list;
}

void c_cache_file_block_size_verifier::verify_group(tag_group const *group)
{
	if (!TEST_BIT(group->flags, _tag_group_is_not_in_cache_file_bit)
		&& TEST_BIT(group->header_block_definition->current_field_set->flags, _tag_field_set_shrinks_in_cache_file_bit)
		&& m_verified_blocks.find(group->header_block_definition) == m_verified_blocks.end())
	{
		long cache_file_element_size = group->header_block_definition->current_field_set->cache_file_element_size;

		/* the element of a group without children has the fields of its parents, too */
		if (group->child_count == 0)
		{
			for (unsigned long parent_tag = group->parent_tag; parent_tag != NONE; parent_tag = tag_group_get(parent_tag)->parent_tag)
			{
				cache_file_element_size -= match_assert_return(THIS_FILE, 1188, tag_group_get(parent_tag))->header_block_definition->current_field_set->cache_file_element_size;
			}
		}

		verify_block(group->header_block_definition, cache_file_element_size);
		verify_children(group->header_block_definition);
	}
}

void c_cache_file_block_size_verifier::verify_block(tag_block_definition const *definition, long cache_file_element_size)
{
	if (TEST_BIT(definition->current_field_set->flags, _tag_field_set_shrinks_in_cache_file_bit) && m_verified_blocks.find(definition) == m_verified_blocks.end())
	{
		if (!m_print_list)
		{
			std::map<CAtlStringW, long>::const_iterator block_entry = m_sizes.find(definition->current_field_set->element_size_string);

			if (block_entry == m_sizes.end() || block_entry->second != cache_file_element_size)
			{
				m_valid = false;
				error(_error_silent, c_string_resource(2583).c_str(), c_string_converter(definition->block_name).get_wide(), c_string_converter(definition->current_field_set->element_size_string).get_wide(), cache_file_element_size);
			}
		}
		else
		{
			error(_error_silent, c_string_resource(2584).c_str(), c_string_converter(definition->block_name).get_wide(), c_string_converter(definition->current_field_set->element_size_string).get_wide(), cache_file_element_size);
		}
	}
}

/* the blocks and structures in the fields of a block */
void c_cache_file_block_size_verifier::verify_children(tag_block_definition const *definition)
{
	if (TEST_BIT(definition->current_field_set->flags, _tag_field_set_shrinks_in_cache_file_bit) && m_verified_blocks.find(definition) == m_verified_blocks.end())
	{
		tag_field_scan_state scan_state;

		m_verified_blocks.insert(definition);
		tag_field_scan_state_new(&scan_state, definition->current_field_set->field_ptr, NULL);
		scan_state.flags = FLAG(_tag_field_scan_structs_bit);
		tag_field_scan_state_add_field_type(&scan_state, _field_block);
		tag_field_scan_state_add_field_type(&scan_state, _field_struct);

		while (tag_field_scan(&scan_state))
		{
			tag_block_definition const *child_definition = NULL;

			switch (scan_state.field->type)
			{
			case _field_block:
				child_definition = (tag_block_definition const *)scan_state.field->definition;
				break;
			case _field_struct:
				child_definition = ((tag_struct_definition const *)scan_state.field->definition)->struct_block_definition;
				break;
			default:
				match_unreachable(THIS_FILE, 1229);
				break;
			}

			if (child_definition)
			{
				verify_block(child_definition, child_definition->current_field_set->cache_file_element_size);
				verify_children(child_definition);
			}
		}
	}
}

/* Does the cache file have the structures that the game was compiled with? */
bool verify_cache_file_block_sizes(void)
{
	c_cache_file_block_size_verifier verifier;
	bool valid = verifier.verify();

	if (!valid)
	{
		/* the tab is an escape sequence that nobody noticed */
		error(_error_silent, c_string_resource(2581).c_str());
		verifier.print_list();
	}

	return valid;
}

bool build_cache_file_cull_tags(void)
{
	bool success = true;

	if (success)
	{
		tag_block_delete_all_elements(&global_scenario_get()->hs_source_files);
		tag_block_delete_all_elements(&global_scenario_get()->comments);
		tag_block_delete_all_elements(&global_scenario_get()->decorators);
	}

	return success;
}

/* Takes the animations out of the graphs that no seat, weapon or mode of the scenario uses. */
static bool postprocess_animation_data(bool uses_shared_tags)
{
	s_file_reference file;
	unsigned long error_code;
	bool success;

	create_report_file_reference(&file, "animation_postprocess.txt");
	success = file_create(&file);

	if (success)
	{
		success = file_open(&file, FLAG(_permission_write_bit), &error_code);
	}

	if (success)
	{
		tag_iterator iterator;
		long tag_index;
		scenario *scenario = global_scenario_get();

		file_printf(&file, "building list of unit seats and weapons...\r\n");

		array_template<string_id> weapon_array;
		array_template<string_id> seat_array;
		array_template<string_id> weapon_class_array;

		if (scenario->type == _scenario_type_main_menu)
		{
			ADD_STRING_ID(seat_array, _string_id_ui);
			ADD_STRING_ID(seat_array, _string_id_any);
			ADD_STRING_ID(seat_array, _string_id_combat);
			ADD_STRING_ID(seat_array, _string_id_patrol);
		}
		else
		{
			ADD_STRING_ID(seat_array, _string_id_any);
			ADD_STRING_ID(seat_array, _string_id_combat);
			ADD_STRING_ID(seat_array, _string_id_patrol);
			ADD_STRING_ID(seat_array, _string_id_combat);
			ADD_STRING_ID(seat_array, _string_id_asleep);
			ADD_STRING_ID(seat_array, _string_id_flee);
			ADD_STRING_ID(seat_array, _string_id_airborne);
			ADD_STRING_ID(seat_array, _string_id_crouch);
			ADD_STRING_ID(seat_array, _string_id_climb);
			ADD_STRING_ID(seat_array, _string_id_stunned);
			ADD_STRING_ID(seat_array, _string_id_patrol);
			ADD_STRING_ID(seat_array, _string_id_flaming);
			ADD_STRING_ID(seat_array, _string_id_flight);

			if (scenario->type != _scenario_type_multiplayer)
			{
				ADD_STRING_ID(seat_array, _string_id_perch_wall_left);
				ADD_STRING_ID(seat_array, _string_id_perch_wall_right);
				ADD_STRING_ID(seat_array, _string_id_perch_wall_center);
				ADD_STRING_ID(seat_array, _string_id_perch_wall_ceiling);
				ADD_STRING_ID(seat_array, _string_id_corner_cover_left);
				ADD_STRING_ID(seat_array, _string_id_corner_cover_right);
				ADD_STRING_ID(seat_array, _string_id_corner_cover_center);
				ADD_STRING_ID(seat_array, _string_id_corner_open_left);
				ADD_STRING_ID(seat_array, _string_id_corner_open_right);
				ADD_STRING_ID(seat_array, _string_id_vault);
				ADD_STRING_ID(seat_array, _string_id_hoist);
				ADD_STRING_ID(seat_array, _string_id_berserk);
			}
		}

		ADD_STRING_ID(weapon_array, _string_id_any);
		ADD_STRING_ID(weapon_class_array, _string_id_any);
		ADD_STRING_ID(weapon_class_array, _string_id_dual);
		ADD_STRING_ID(weapon_class_array, _string_id_unarmed);

		tag_iterator_new(&iterator, UNIT_DEFINITION_TAG);

		long unit_definition_index = tag_iterator_next(&iterator);

		while (unit_definition_index != NONE)
		{
			struct unit_definition *definition = (struct unit_definition *)tag_get(UNIT_DEFINITION_TAG, unit_definition_index);
			long seat_count = definition->unit.seats.count;

			for (long seat_index = 0; seat_index < seat_count; seat_index++)
			{
				unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1471, definition)->unit.seats, seat_index, unit_seat);

				seat_array.add_element(&seat->label);
				file_printf(&file, "FOUND SEAT: (%s) in %s\r\n", string_id_get_string_const(seat->label), tag_get_name(unit_definition_index));
			}

			unit_definition_index = tag_iterator_next(&iterator);
		}

		tag_iterator_new(&iterator, WEAPON_DEFINITION_TAG);

		long weapon_definition_index = tag_iterator_next(&iterator);

		while (weapon_definition_index != NONE)
		{
			struct weapon_definition *definition = (struct weapon_definition *)tag_get(WEAPON_DEFINITION_TAG, weapon_definition_index);

			weapon_array.add_element(&definition->weapon.weapon_name);
			weapon_class_array.add_element(&definition->weapon.weapon_class_name);
			file_printf(&file, "FOUND WEAPON: (%s) in %s\r\n", string_id_get_string_const(definition->weapon.weapon_name), tag_get_name(weapon_definition_index));
			weapon_definition_index = tag_iterator_next(&iterator);
		}

		file_printf(&file, "\nsearching model animation graphs for unused graph entries and animations...\r\n");

		long original_size = 0;
		long cached_size = 0;

		tag_iterator_new(&iterator, MODEL_ANIMATION_GRAPH_TAG);

		while (success && (tag_index = tag_iterator_next(&iterator)) != NONE)
		{
			if (uses_shared_tags && DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index) >= FIRST_SHARED_TAG_INSTANCE_INDEX)
			{
				break;
			}

			long old_size = tag_size(tag_index);
			char const *graph_name = tag_get_name(tag_index);

			file_printf(&file, "PROCESSING %s>>>\r\n", graph_name);

			c_model_animation_graph *graph = c_model_animation_graph::get_writable(tag_index);

			match_vassert(THIS_FILE, 1511, graph, "failed to locate c_model_animation_graph\n");
			graph->cull_graph_and_parents(tag_index, &file, &seat_array, &weapon_class_array, &weapon_array);

			long new_size = tag_size(tag_index);

			file_printf(&file, " [removed %i bytes]\r\n", old_size - new_size);
			original_size += old_size;
			cached_size += new_size;
		}

		build_cache_file_printf("done culling animations\n");
		build_cache_file_printf("*** original animation tag data %i bytes\n", original_size);
		build_cache_file_printf("*** cached animation tag data %i bytes\n", cached_size);
		build_cache_file_printf("*** model animation graph tags reduced by %i bytes\n", original_size - cached_size);
		file_close(&file);
	}

	build_cache_file_printf("*** writing animation compression stats...\n");
	animation_compression_write_statistics(false, NONE);
	build_cache_file_printf("*** finished writing animation compression stats..\n");

	return success;
}

static bool __cdecl simulation_definition_sort_proc(void const *a, void const *b, void const *context)
{
	long const *definition_a = (long const *)a;
	long const *definition_b = (long const *)b;

	return *definition_a > *definition_b;
}

/* The table of the definitions that the simulation sends over the network: an index in it is shorter than the index of a tag. */
bool build_simulation_definition_table(void)
{
	bool success = false;
	scenario *scenario = global_scenario_try_and_get();

	if (scenario)
	{
		long table_size = 0;
		long definition_element_count = 0;
		long tag_index = NONE;
		unsigned long k_simulation_definition_tag_list[] = { WEAPON_DEFINITION_TAG, DAMAGE_EFFECT_DEFINITION_TAG, OBJECT_DEFINITION_TAG, PROJECTILE_DEFINITION_TAG, ITEM_DEFINITION_TAG };

		for (long group_index = 0; group_index < NUMBEROF(k_simulation_definition_tag_list); group_index++)
		{
			tag_iterator iterator;

			tag_iterator_new(&iterator, k_simulation_definition_tag_list[group_index]);

			while ((tag_index = tag_iterator_next(&iterator)) != NONE)
			{
				table_size++;
			}
		}

		if (table_size < k_maximum_simulation_definition_table_elements)
		{
			tag_block_resize(&scenario->simulation_definition_table, table_size);

			for (long group_index = 0; group_index < NUMBEROF(k_simulation_definition_tag_list); group_index++)
			{
				tag_iterator iterator;

				tag_iterator_new(&iterator, k_simulation_definition_tag_list[group_index]);

				while ((tag_index = tag_iterator_next(&iterator)) != NONE)
				{
					long *element = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1871, scenario)->simulation_definition_table, definition_element_count, long);

					*element = tag_index;
					definition_element_count++;
				}
			}

			match_assert(THIS_FILE, 1878, definition_element_count == table_size);
			qsort_elements(TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1881, scenario)->simulation_definition_table, 0, long), table_size, sizeof(long), simulation_definition_sort_proc, NULL);
			success = true;
		}
	}

	return success;
}

bool build_object_predicted_resources(void)
{
	tag_iterator iterator;
	long object_definition_index;
	bool success = true;

	tag_iterator_new(&iterator, OBJECT_DEFINITION_TAG);

	while ((object_definition_index = tag_iterator_next(&iterator)) != NONE)
	{
		struct object_definition *definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_definition_index);

		predicted_resources_clear(&definition->object.predicted_resources);
		predicted_resources_add_resources_from_model_tag(&definition->object.predicted_resources, definition->object.model.index, true, true);
	}

	return success;
}

bool build_shader_predicted_resources(void)
{
	tag_iterator iterator;
	long shader_index;
	bool success = true;

	tag_iterator_new(&iterator, SHADER_DEFINITION_TAG);

	while ((shader_index = tag_iterator_next(&iterator)) != NONE)
	{
		s_shader_definition *definition = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, shader_index);

		predicted_resources_clear(&definition->predicted_resources);
		predicted_resources_add_resources_from_shader_tag(&definition->predicted_resources, shader_index);
	}

	return success;
}

bool build_first_person_weapon_predicted_resources(void)
{
	tag_iterator iterator;
	long weapon_definition_index;
	bool success = true;

	tag_iterator_new(&iterator, WEAPON_DEFINITION_TAG);

	while ((weapon_definition_index = tag_iterator_next(&iterator)) != NONE)
	{
		struct weapon_definition *weapon_definition = (struct weapon_definition *)tag_get(WEAPON_DEFINITION_TAG, weapon_definition_index);

		predicted_resources_clear(&weapon_definition->weapon.predicted_resources);
		predicted_resources_add_resources_from_weapon_tag(&weapon_definition->weapon.predicted_resources, weapon_definition_index);

		for (long character_type = 0; character_type < weapon_definition->weapon.interface_definition.first_person.count; character_type++)
		{
			weapon_first_person_interface_definition *first_person = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1961, weapon_definition)->weapon.interface_definition.first_person, character_type, weapon_first_person_interface_definition);

			if (first_person->model.index != NONE)
			{
				predicted_resources_add_resources_from_render_model_tag(&weapon_definition->weapon.predicted_resources, first_person->model.index, true, false);
			}
		}

		predicted_resources_add_resources_from_effect_tag(&weapon_definition->weapon.predicted_resources, weapon_definition->weapon.ready_effect.index);
		predicted_resources_add_resources_from_effect_tag(&weapon_definition->weapon.predicted_resources, weapon_definition->weapon.overheated_effect.index);

		for (short barrel_index = 0; barrel_index < weapon_definition->weapon.barrels.count; barrel_index++)
		{
			weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1979, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);

			for (short firing_effect_index = 0; firing_effect_index < barrel_definition->firing_effects.count; firing_effect_index++)
			{
				barrel_firing_effect *firing_effect = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1985, barrel_definition)->firing_effects, firing_effect_index, barrel_firing_effect);

				predicted_resources_add_resources_from_effect_tag(&weapon_definition->weapon.predicted_resources, firing_effect->effects[_weapon_barrel_effect_firing_effect].index);
				predicted_resources_add_resources_from_effect_tag(&weapon_definition->weapon.predicted_resources, firing_effect->effects[_weapon_barrel_effect_overheated_effect].index);
				predicted_resources_add_resources_from_effect_tag(&weapon_definition->weapon.predicted_resources, firing_effect->effects[_weapon_barrel_effect_empty_effect].index);
			}
		}
	}

	return success;
}

/* one table for the tags of the scenario, one for each structure bsp */
void dump_tag_memory(tag_memory_instance *instances)
{
	s_file_reference file;
	unsigned long error_code;

	create_report_file_reference(&file, "tag_memory.txt");

	bool success = file_create(&file);

	if (success)
	{
		success = file_open(&file, FLAG(_permission_write_bit), &error_code);
	}

	if (success)
	{
		scenario *scenario = global_scenario_try_and_get();
		long pass_count = (scenario ? scenario->structure_bsp_references.count : 0) + 1;

		for (long pass_index = 0; pass_index < pass_count; pass_index++)
		{
			tag_group *group;
			tag_memory_instance overall_memory;

			csmemset(&overall_memory, 0, sizeof(overall_memory));

			for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
			{
				bool structure_bsp_group = group->group_tag == STRUCTURE_BSP_TAG || group->group_tag == STRUCTURE_LIGHTMAP_TAG;

				if ((pass_index == 0 && !structure_bsp_group) || (pass_index > 0 && structure_bsp_group))
				{
					tag_memory_instance group_memory;
					long tag_count = 0;

					csmemset(&group_memory, 0, sizeof(group_memory));

					if (group->child_count == 0)
					{
						tag_iterator iterator;
						long tag_index;

						tag_iterator_new(&iterator, group->group_tag);

						while ((tag_index = tag_iterator_next(&iterator)) != NONE)
						{
							bool dump_tag = true;

							if (structure_bsp_group)
							{
								scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5178, scenario)->structure_bsp_references, pass_index - 1, scenario_structure_bsp_reference);

								dump_tag = tag_index == reference->structure_bsp.index || tag_index == reference->structure_lightmap.index;
							}

							if (dump_tag)
							{
								match_assert(THIS_FILE, 5190, DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)>=0 && DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)<MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_TOTAL);
								tag_memory_instance *instance = &instances[DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)];
								long memory_type;

								if (tag_count == 0)
								{
									file_printf(&file, "%-100s", group->name);

									for (memory_type = 0; memory_type < k_tag_memory_count; memory_type++)
									{
										file_printf(&file, " % 9s", k_tag_memory_names[memory_type]);
									}

									file_printf(&file, "\r\n");
								}

								file_printf(&file, "% 100s", tag_get_name(tag_index));

								for (memory_type = 0; memory_type < k_tag_memory_count; memory_type++)
								{
									file_printf(&file, " % 9d", instance->memory_usage[memory_type]);
									group_memory.memory_usage[memory_type] += instance->memory_usage[memory_type];
									overall_memory.memory_usage[memory_type] += instance->memory_usage[memory_type];
								}

								file_printf(&file, "\r\n");
								tag_count++;
							}
						}
					}

					if (tag_count > 0)
					{
						char headerstring[k_tag_memory_name_length];
						long memory_type;

						csnzprintf(headerstring, sizeof(headerstring), "%s totals for %d tags", group->name, tag_count);
						file_printf(&file, "% 100s", headerstring);

						for (memory_type = 0; memory_type < k_tag_memory_count; memory_type++)
						{
							file_printf(&file, " % 9d", group_memory.memory_usage[memory_type]);
						}

						file_printf(&file, "\r\n\r\n");
					}
				}
			}

			char headerstring[k_tag_memory_name_length];
			long memory_type;
			long character_index;

			if (pass_index == 0)
			{
				csstrnzcpy(headerstring, "totals for scenario tags:", sizeof(headerstring));
			}
			else
			{
				scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5251, scenario)->structure_bsp_references, pass_index - 1, scenario_structure_bsp_reference);

				csnzprintf(headerstring, sizeof(headerstring), "totals for structure bsp #%d (%s):", pass_index - 1, reference->structure_bsp.name);
			}

			file_printf(&file, "%-100s", headerstring);

			for (memory_type = 0; memory_type < k_tag_memory_count; memory_type++)
			{
				file_printf(&file, " % 9s", k_tag_memory_names[memory_type]);
			}

			file_printf(&file, "\r\n");
			file_printf(&file, "% 100s", "");

			for (memory_type = 0; memory_type < k_tag_memory_count; memory_type++)
			{
				file_printf(&file, " % 9d", overall_memory.memory_usage[memory_type]);
			}

			file_printf(&file, "\r\n");

			for (character_index = 0; character_index < k_tag_memory_line_length; character_index++)
			{
				file_printf(&file, "=");
			}

			file_printf(&file, "\r\n\r\n");
		}

		file_close(&file);
	}
}

void dump_sound_memory(void)
{
	s_file_reference file;
	unsigned long error_code;

	create_report_file_reference(&file, "sound_memory.txt");

	bool success = file_create(&file);

	if (success)
	{
		success = file_open(&file, FLAG(_permission_write_bit), &error_code);
	}

	if (success)
	{
		file_printf(&file, "% 40s: % 9s % 18s\r\n", "sound class", "size", "permutations");

		for (long class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
		{
			if (sound_class_permutation_counts[class_index])
			{
				file_printf(&file, "% 40s: % 9d % 9d\r\n", sound_class_names[class_index], sound_class_sizes[class_index], sound_class_permutation_counts[class_index]);
			}
		}

		file_close(&file);
	}
}

void dump_scenario_tags(void)
{
	s_file_reference file;
	unsigned long error_code = 0;
	bool success = false;

	create_report_file_reference(&file, "scenario_tags.txt");

	success = file_create(&file);

	if (success)
	{
		success = file_open(&file, FLAG(_permission_write_bit), &error_code);
	}

	if (success)
	{
		tag_iterator iterator;
		long tag_index = NONE;
		unsigned long group_tag = NONE;
		tag_group *group = NULL;

		tag_iterator_new(&iterator, NONE);
		tag_index = tag_iterator_next(&iterator);

		while (tag_index != NONE)
		{
			match_assert(THIS_FILE, 5429, IN_RANGE(DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index), 0, MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_TOTAL-1));

			group_tag = tag_get_group_tag(tag_index);
			group = tag_group_get(group_tag);
			file_printf(&file, "%08x:%s.%s\r\n", tag_index, tag_get_name(tag_index), group->name);
			tag_index = tag_iterator_next(&iterator);
		}

		file_close(&file);
	}
}

void build_cache_file_printf(char const *format, ...)
{
	va_list arguments;

	va_start(arguments, format);
	build_cache_file_vprintf(format, arguments);
	va_end(arguments);
}

static bool shared_map_open(wchar_t const *cache_file_path, s_cache_file_header *header, HANDLE *out_file_handle)
{
	bool success;
	HANDLE file_handle;

	match_assert(THIS_FILE, 5681, cache_file_path);
	match_assert(THIS_FILE, 5682, header);
	match_assert(THIS_FILE, 5683, out_file_handle);

	success = false;
	file_handle = NULL;
	file_handle = CreateFileW(cache_file_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);

	if (file_handle == INVALID_HANDLE_VALUE || file_handle == NULL)
	{
		goto done;
	}

	{
		unsigned long bytes_read = 0;

		if (!ReadFile(file_handle, header, sizeof(*header), &bytes_read, NULL))
		{
			goto done;
		}
		else if (bytes_read != sizeof(*header))
		{
			goto done;
		}
	}

	*out_file_handle = file_handle;
	file_handle = NULL;
	success = true;

done:
	if (file_handle && file_handle != INVALID_HANDLE_VALUE)
	{
		CloseHandle(file_handle);
		file_handle = NULL;
	}

	if (!success)
	{
		*out_file_handle = NULL;
	}

	return success;
}

static bool shared_map_read(HANDLE file_handle, long offset, long length, void *buffer)
{
	unsigned long bytes_read;

	match_assert(THIS_FILE, 5732, file_handle!=NULL && file_handle!=INVALID_HANDLE_VALUE);
	match_assert(THIS_FILE, 5733, buffer!=NULL);
	match_assert(THIS_FILE, 5734, offset>=0);
	match_assert(THIS_FILE, 5735, length>=0);

	if (SetFilePointer(file_handle, offset, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER)
	{
		return false;
	}

	bytes_read = 0;

	if (!ReadFile(file_handle, buffer, length, &bytes_read, NULL))
	{
		return false;
	}

	if (bytes_read != length)
	{
		return false;
	}

	return true;
}

/* by group, name and index */
static int __cdecl shared_tag_compare(void *context, void const *a, void const *b)
{
	s_shared_tag const *tag_a = (s_shared_tag const *)a;
	s_shared_tag const *tag_b = (s_shared_tag const *)b;
	int result;

	if (tag_a->group_tag < tag_b->group_tag)
	{
		return -1;
	}
	else if (tag_a->group_tag > tag_b->group_tag)
	{
		return 1;
	}

	result = csstricmp(tag_a->name, tag_b->name);

	if (result != 0)
	{
		return result;
	}

	if (tag_a->tag_index < tag_b->tag_index)
	{
		return -1;
	}
	else if (tag_a->tag_index > tag_b->tag_index)
	{
		return 1;
	}

	return 0;
}

/* Reads the strings, the dependencies and the names of the tags of shared.map. */
static bool shared_tags_load(s_shared_tag_list *shared_tags, s_shared_tag_list *unsorted_shared_tags, s_shared_tag_dependency_info *dependency_info)
{
	bool success = false;
	HANDLE file = NULL;
	s_cache_file_header header;
	cache_file_tags_header *tags_header = NULL;
	cache_file_tag_instance *tag_instances = NULL;
	char *tag_names = NULL;
	long *tag_name_offsets = NULL;
	long tags_header_size = 0;
	long tag_names_size = 0;
	long tag_name_offsets_size = 0;
	wchar_t const *cache_file_path = NULL;
	char *string_buffer = NULL;
	void *dependency_buffer = NULL;

	error(_error_delayed, "tag sharing: loading tag names from shared.map");

	wchar_t map_path[260] = { 0 };
	wchar_t const *tools_directory = architect_tools_directory();

	if (tools_directory)
	{
		_snwprintf_s(map_path, NUMBEROF(map_path), _TRUNCATE, L"%s\\%s", tools_directory, L"maps\\shared.map");
		cache_file_path = map_path;
	}
	else
	{
		cache_file_path = L"maps\\shared.map";
	}

	if (!shared_map_open(cache_file_path, &header, &file))
	{
		error(_error_delayed, "tag sharing: failed to open multiplayer shared map file");
		goto done;
	}

	if (header.string_id_buffers_offset == NONE)
	{
		error(_error_delayed, "multiplayer shared cache file doesn't have its string table!! AAAAaaaaggghh!!!");
		goto done;
	}

	if (header.string_id_count < 0 || header.string_id_count > 24576)
	{
		error(_error_log, "multiplayer shared cache file string count is suspect");
		goto done;
	}

	{
		long string_buffer_size = cache_file_round_up_read_size(128);

		string_buffer = (char *)match_malloc(THIS_FILE, 5817, string_buffer_size);

		if (!string_buffer)
		{
			error(_error_log, "failed to allocate buffer for shared strings");
			goto done;
		}

		for (long string_index = 0; string_index < header.string_id_count; string_index++)
		{
			csmemset(string_buffer, 0, string_buffer_size);

			if (!shared_map_read(file, header.string_id_buffers_offset + string_index * 128, string_buffer_size, string_buffer))
			{
				error(_error_log, "error reading shared tag dependency graph");
				goto done;
			}

			string_id_new(string_buffer);
		}
	}

	if (header.shared_tag_dependencies_offset == NONE)
	{
		error(_error_delayed, "multiplayer shared cache file doesn't have its tag dependency graph!! AAAAaaaaggghh!!!");
		goto done;
	}

	if (header.shared_tag_dependencies_size < 0 || header.shared_tag_dependencies_size > MEG)
	{
		error(_error_log, "multiplayer shared cache file tag dependency graph size is suspect");
		goto done;
	}

	dependency_buffer = match_malloc(THIS_FILE, 5855, cache_file_round_up_read_size(header.shared_tag_dependencies_size));

	if (!dependency_buffer)
	{
		error(_error_log, "failed to allocate buffer for shared tag dependencies");
		goto done;
	}

	dependency_info->header = (s_shared_tag_dependency_header *)dependency_buffer;

	if (!shared_map_read(file, header.shared_tag_dependencies_offset, cache_file_round_up_read_size(header.shared_tag_dependencies_size), dependency_info->header))
	{
		error(_error_log, "error reading shared tag dependency graph");
		goto done;
	}

	dependency_info->ranges = (s_shared_tag_dependency_range *)offset_pointer(dependency_info->header, sizeof(s_shared_tag_dependency_header));
	dependency_info->dependencies = (long *)offset_pointer(dependency_info->ranges, dependency_info->header->dependency_count * sizeof(s_shared_tag_dependency_range));

	tags_header_size = cache_file_round_up_read_size(header.tags_header_size);
	tags_header = (cache_file_tags_header *)debug_malloc(tags_header_size, 12, THIS_FILE, 5890, "physical memory", "_memory_stage_level_initialize", "shared tags header");

	if (!tags_header)
	{
		error(_error_delayed, "tag sharing: failed to allocate memory for tags header, size %d", tags_header_size);
		goto done;
	}

	tag_names_size = cache_file_round_up_read_size(header.debug_tag_name_data_size);
	tag_name_offsets_size = cache_file_round_up_read_size(header.debug_tag_name_count * sizeof(long));
	tag_names = (char *)debug_malloc(tag_names_size + tag_name_offsets_size, 12, THIS_FILE, 5905, "physical memory", "_memory_stage_level_initialize", "shared tags names");

	if (!tag_names)
	{
		error(_error_delayed, "tag sharing: failed to allocate memory for debug names, size %d + %d", tag_names_size, tag_name_offsets_size);
		goto done;
	}

	tag_name_offsets = (long *)offset_pointer(tag_names, tag_names_size);

	if (!shared_map_read(file, header.tags_offset, tags_header_size, tags_header))
	{
		error(_error_delayed, "tag sharing: failed to read tag instances");
		goto done;
	}

	if (tags_header->tag_count < FIRST_SHARED_TAG_INSTANCE_INDEX)
	{
		error(_error_delayed, "tag sharing: ruh roh, shared.map has no shared tags");
		goto done;
	}

	if (!shared_map_read(file, header.debug_tag_name_data_offset, tag_names_size, tag_names))
	{
		error(_error_delayed, "tag sharing: failed to read debug tag names");
		goto done;
	}

	if (!shared_map_read(file, header.debug_tag_name_index_offset, tag_name_offsets_size, tag_name_offsets))
	{
		error(_error_delayed, "tag sharing: failed to read debug tag name index");
		goto done;
	}

	tag_instances = (cache_file_tag_instance *)offset_pointer(tags_header, sizeof(cache_file_tags_header) + tags_header->tag_group_count * sizeof(s_cache_file_tag_group));
	shared_tags->count = 0;

	for (long i = FIRST_SHARED_TAG_INSTANCE_INDEX; i < tags_header->tag_count; i++)
	{
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_instances[i].tag_index);

		match_assert(THIS_FILE, 5948, absolute_index==i);
		match_assert(THIS_FILE, 5950, absolute_index<=header.debug_tag_name_count);
		match_vassert(THIS_FILE, 5951, shared_tags->count<NUMBEROF(shared_tags->tags), "shared_tags->count<_countof(shared_tags->entries)");

		s_shared_tag *entry = &shared_tags->tags[shared_tags->count++];

		entry->group_tag = tag_instances[i].group_tag;
		strncpy_s(entry->name, sizeof(entry->name), &tag_names[tag_name_offsets[absolute_index]], _TRUNCATE);
		entry->tag_index = tag_instances[i].tag_index;
	}

	csmemcpy(unsorted_shared_tags, shared_tags, sizeof(*unsorted_shared_tags));
	qsort_s(shared_tags->tags, shared_tags->count, sizeof(s_shared_tag), shared_tag_compare, NULL);
	success = true;
	dependency_buffer = NULL;

done:
	if (string_buffer)
	{
		match_free(THIS_FILE, 5968, string_buffer);
		string_buffer = NULL;
	}

	if (dependency_buffer)
	{
		match_free(THIS_FILE, 5974, dependency_buffer);
		dependency_buffer = NULL;
	}

	if (tags_header)
	{
		match_free(THIS_FILE, 5980, tags_header);
		tags_header = NULL;
		tag_instances = NULL;
	}

	if (tag_names)
	{
		match_free(THIS_FILE, 5987, tag_names);
		tag_names = NULL;
		tag_name_offsets = NULL;
	}

	/* an original bug: an or where an and was meant */
	if (file != NULL || file != INVALID_HANDLE_VALUE)
	{
		CloseHandle(file);
		file = NULL;
	}

	return success;
}

static void build_cache_file_vprintf(char const *format, va_list arguments)
{
	c_static_string<1024> buffer;

	buffer.clear();
	buffer.vprint(format, arguments);
	wprintf(c_string_resource(2601).c_str(), c_string_converter(buffer.get_string()).get_wide());

	if (log_file_open)
	{
		file_printf(&log_file, "%s\r\n", buffer.get_string());
	}
}

bool build_scenario_predicted_resources(void)
{
	scenario *scenario = global_scenario_get();

	if (scenario && scenario->type == _scenario_type_main_menu)
	{
		tag_iterator iterator;
		long bitmap_group_index;

		build_cache_file_printf("adding ui predicted resources...");
		tag_iterator_new(&iterator, BITMAP_GROUP_TAG);
		predicted_resources_clear(&scenario->predicted_ui_resources);

		while ((bitmap_group_index = tag_iterator_next(&iterator)) != NONE)
		{
			bitmap_group *group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, bitmap_group_index);

			for (short bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
			{
				predicted_resources_add_resource(&scenario->predicted_ui_resources, _predicted_resource_bitmap, bitmap_group_index, bitmap_index);
			}
		}

		build_cache_file_printf("done (%d predicted resources)\n", scenario->predicted_ui_resources.count);
	}

	return true;
}

/* what only the tools need: import information, errors, documentation */
bool build_cache_file_strip_debug_geometry(void)
{
	bool success = true;
	tag_iterator iterator;
	long tag_index;
	long saved_size = 0;

	build_cache_file_printf("stripping debug geometry...");

	tag_iterator_new(&iterator, RENDER_MODEL_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, tag_index);

		saved_size += tag_block_size(&render_model->import_info);
		saved_size += tag_block_size(&render_model->errors);
		tag_block_delete_all_elements(&render_model->import_info);
		tag_block_delete_all_elements(&render_model->errors);
	}

	tag_iterator_new(&iterator, COLLISION_MODEL_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, tag_index);

		saved_size += tag_block_size(&collision_model->import_info);
		saved_size += tag_block_size(&collision_model->errors);
		tag_block_delete_all_elements(&collision_model->import_info);
		tag_block_delete_all_elements(&collision_model->errors);
	}

	tag_iterator_new(&iterator, PHYSICS_MODEL_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, tag_index);

		saved_size += tag_block_size(&physics_model->import_info);
		saved_size += tag_block_size(&physics_model->errors);
		tag_block_delete_all_elements(&physics_model->import_info);
		tag_block_delete_all_elements(&physics_model->errors);
	}

	tag_iterator_new(&iterator, STRUCTURE_BSP_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);

		saved_size += tag_block_size(&structure->import_info);
		saved_size += tag_block_size(&structure->errors);
		tag_block_delete_all_elements(&structure->import_info);
		tag_block_delete_all_elements(&structure->errors);
	}

	tag_iterator_new(&iterator, STRUCTURE_LIGHTMAP_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		structure_lightmap *lightmap = (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, tag_index);

		saved_size += tag_block_size(&lightmap->errors);
		tag_block_delete_all_elements(&lightmap->errors);
	}

	tag_iterator_new(&iterator, SOUND_EFFECT_TEMPLATE_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		s_sound_effect_template_collection *collection = (s_sound_effect_template_collection *)tag_get(SOUND_EFFECT_TEMPLATE_DEFINITION_TAG, tag_index);

		saved_size += tag_block_size(&collection->templates);
		tag_block_delete_all_elements(&collection->templates);
		collection->input_effect_name = (string_id)NONE;
	}

	tag_iterator_new(&iterator, SHADER_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index);

		saved_size += tag_block_size(&shader->parameters);
		tag_block_resize(&shader->parameters, 0);
	}

	tag_iterator_new(&iterator, SHADER_TEMPLATE_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, tag_index);

		saved_size += tag_block_size(&shader_template->categories);
		saved_size += tag_block_size(&shader_template->properties);
		saved_size += tag_block_size(&shader_template->levels_of_detail);
		saved_size += shader_template->documentation.size;
		tag_block_resize(&shader_template->categories, 0);
		tag_block_resize(&shader_template->properties, 0);
		tag_block_resize(&shader_template->levels_of_detail, 0);
		tag_data_resize(&shader_template->documentation, 0);
	}

	tag_iterator_new(&iterator, SHADER_PASS_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		s_shader_pass_definition *shader_pass = (s_shader_pass_definition *)tag_get(SHADER_PASS_DEFINITION_TAG, tag_index);

		if (shader_pass->postprocess_definition.count > 0)
		{
			s_shader_pass_postprocess_definition_new *postprocess_definition = TAG_BLOCK_GET_ELEMENT(&shader_pass->postprocess_definition, 0, s_shader_pass_postprocess_definition_new);

			saved_size += tag_block_size(&shader_pass->parameters);
			saved_size += tag_block_size(&shader_pass->implementations);
			saved_size += shader_pass->documentation.size;
			saved_size += tag_block_size(&postprocess_definition->constants);
			saved_size += tag_block_size(&postprocess_definition->constant_info);
			tag_block_resize(&shader_pass->parameters, 0);
			tag_block_resize(&shader_pass->implementations, 0);
			tag_data_resize(&shader_pass->documentation, 0);
			tag_block_resize(&postprocess_definition->constants, 0);
			tag_block_resize(&postprocess_definition->constant_info, 0);
		}
	}

	build_cache_file_printf("saved %dkb...done\n", saved_size / 1024);

	return success;
}

/* the blocks and data that several tags of the cache file share, and what the blocks of each definition take */
void dump_block_memory(void)
{
	{
		s_file_reference file;
		unsigned long error_code;

		create_report_file_reference(&file, "shared_tag_memory.txt");

		bool success = file_create(&file);

		if (success)
		{
			success = file_open(&file, FLAG(_permission_write_bit), &error_code);
		}

		if (success)
		{
			file_printf(&file, "total shared block size: %.2f kB\r\n", shared_block_size / 1024.0f);

			for (std::map<tag_block_definition const *, long>::const_iterator iter = shared_tag_blocks.begin(), end = shared_tag_blocks.end(); iter != end; ++iter)
			{
				file_printf(&file, "% 40s block: % 9d\r\n", iter->first->name, iter->second);
			}

			for (std::map<tag_data_definition const *, long>::const_iterator iter = shared_tag_data.begin(), end = shared_tag_data.end(); iter != end; ++iter)
			{
				file_printf(&file, "% 40s data: % 9d\r\n", iter->first->name, iter->second);
			}

			file_close(&file);
		}
	}

	{
		s_file_reference file;
		unsigned long error_code;

		create_report_file_reference(&file, "block_memory.txt");

		bool success = file_create(&file);

		if (success)
		{
			success = file_open(&file, FLAG(_permission_write_bit), &error_code);
		}

		if (success)
		{
			file_printf(&file, "block\tcount\tsize\telement size\tactual element size\r\n");

			for (std::map<tag_block_definition const *, std::pair<long, long> >::const_iterator iter = tag_block_memory.begin(), end = tag_block_memory.end(); iter != end; ++iter)
			{
				file_printf(&file, "%s\t%d\t%d\t%d\t%f\r\n", iter->first->name, iter->second.first, iter->second.second, iter->first->current_field_set->element_size, iter->second.second / (real)iter->second.first);
			}

			file_close(&file);
		}
	}
}

/* Blocks and data with the same contents are in the cache file only once. The syntax and the strings of the scripts are written to at run time. */
static bool can_share_definition(unsigned long group_tag, void const *definition)
{
	bool can_share = cache_file_tag_group_is_read_only(group_tag);

	if (can_share && group_tag == SCENARIO_GROUP_TAG && (definition == &syntax_datum_block || definition == &hs_string_data_definition))
	{
		can_share = false;
	}

	return can_share;
}

static bool find_shared_block(long alignment_bits, void const *block, long block_size, unsigned long virtual_base_address, unsigned long *in_out_virtual_base_address)
{
	bool found = false;
	unsigned long block_virtual_address = 0;

	if (shared_block_database.find(block, block_size, &block_virtual_address))
	{
		shared_block_size += block_size;
		match_assert(THIS_FILE, 4387, block_virtual_address < virtual_base_address);
		*in_out_virtual_base_address = block_virtual_address;
		found = true;
	}
	else
	{
		/* never set; the name is ours */
		bool do_not_add = false;

		if (!do_not_add)
		{
			bool added = shared_block_database.add(block, block_size, &virtual_base_address, &block_virtual_address);

			match_assert(THIS_FILE, 4422, added || block_virtual_address==*in_out_virtual_base_address);
		}
	}

	return found;
}

/* Writes the elements of a block, and behind them the blocks and data in them. Returns the end of what is written. */
byte *cache_file_builder_stream_tag_block(long tag_index, tag_block *block, unsigned long flags, byte *stream, byte *stream_base_address, unsigned long *in_out_virtual_base_address)
{
	unsigned long group_tag = tag_get_group_tag(tag_index);
	tag_block_definition const *original_tag_block_definition = block->definition;
	byte *original_stream = stream;
	bool attribute_memory = TEST_BIT(flags, _cache_file_builder_stream_attribute_memory_bit);
	bool stream_children = !TEST_BIT(flags, _cache_file_builder_stream_without_children_bit);
	bool fixed_address = !TEST_BIT(flags, _cache_file_builder_stream_for_non_fixed_address_bit);

	match_assert(THIS_FILE, 4480, block && block->definition && block->definition->current_field_set);
	match_assert(THIS_FILE, 4481, stream && stream_base_address);
	match_assert(THIS_FILE, 4484, in_out_virtual_base_address && (TEST_BIT(flags, _cache_file_builder_stream_for_non_fixed_address_bit) || *in_out_virtual_base_address));

	if (block->definition->current_field_set->alignment_bits && !TEST_BIT(flags, _cache_file_builder_stream_for_non_fixed_address_bit))
	{
		void *aligned_address = align_pointer((void *)*in_out_virtual_base_address, block->definition->current_field_set->alignment_bits);

		stream = (byte *)offset_pointer(stream, pointer_difference((void *)*in_out_virtual_base_address, aligned_address));
		*in_out_virtual_base_address = (unsigned long)aligned_address;
	}

	unsigned long virtual_base_address = *in_out_virtual_base_address;
	long elements_size = 0;
	long padding_size = 0;
	long useless_padding_size = 0;
	long string_size = 0;
	long tag_splat_size = 0;

	/* set but not used; the name is ours */
	bool no_children = true;
	byte *stream_start = stream;
	tag_field_scan_state state;

	tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr, NULL);
	tag_field_scan_state_add_field_type(&state, _field_pad);
	tag_field_scan_state_add_field_type(&state, _field_useless_pad);
	tag_field_scan_state_add_field_type(&state, _field_string);
	tag_field_scan_state_add_field_type(&state, _field_long_string);

	while (tag_field_scan(&state))
	{
		switch (state.field->type)
		{
		case _field_pad:
		case _field_useless_pad:
			if (attribute_memory)
			{
				padding_size += tag_field_size(state.field);

				if (state.field->type == _field_useless_pad)
				{
					useless_padding_size += tag_field_size(state.field);
				}
			}
			break;

		case _field_string:
			string_size += tag_field_size(state.field) - sizeof(string_id);
			break;

		case _field_long_string:
			string_size += 256;
			break;
		}
	}

	padding_size *= block->count;
	useless_padding_size *= block->count;
	string_size *= block->count;
	total_string_size += string_size;

	long block_elements_size = block->count * block->definition->current_field_set->cache_file_element_size;

	stream += block_elements_size;
	stream = align_stream(stream, 2);
	elements_size += stream - stream_start;
	elements_size = align_up(elements_size, 2);

	for (long element_index = 0; element_index < block->count; element_index++)
	{
		byte *destination_element = stream_start + element_index * block->definition->current_field_set->cache_file_element_size;
		void *element = tag_block_get_element(block, element_index);
		tag_field_scan_state source_scan_state;
		long copy_size = 0;

		tag_field_scan_state_new(&source_scan_state, block->definition->current_field_set->field_ptr, element);
		tag_field_scan_state_add_all_field_types(&source_scan_state);

		while (tag_field_scan(&source_scan_state))
		{
			void *source = source_scan_state.address;
			void *destination = offset_pointer(destination_element, source_scan_state.field_cache_file_offset);

			switch (source_scan_state.field->type)
			{
			case _field_data:
				{
					tag_data *source_data = (tag_data *)source;
					s_cache_file_tag_data *dest_data = (s_cache_file_tag_data *)destination;

					if (source_data->definition)
					{
						if (!TEST_BIT(source_data->definition->flags, 2))
						{
							if (stream_children && source_data->size > 0 && tag_data_get_address(source_data))
							{
								bool shared = false;
								byte *data_stream = stream;
								unsigned long virtual_address = (stream - stream_base_address) + virtual_base_address;

								if (source_data->definition->alignment_bits)
								{
									void *aligned_address = align_pointer((void *)virtual_address, source_data->definition->alignment_bits);

									stream = (byte *)offset_pointer(stream, pointer_difference((void *)virtual_address, aligned_address));
									virtual_address = (unsigned long)aligned_address;
								}

								tag_data_definition const *data_definition = source_data->definition;

								if (data_definition->copy_data)
								{
									data_definition->copy_data(destination_element, tag_data_get_address(source_data), (void const *)virtual_address, source_data->size, true);
								}
								else
								{
									csmemcpy(stream, tag_data_get_address(source_data), source_data->size);
								}

								if (can_share_definition(group_tag, source_data->definition))
								{
									shared = find_shared_block(source_data->definition->alignment_bits, stream, source_data->size, virtual_address, &virtual_address);
								}

								if (shared)
								{
									shared_tag_data[source_data->definition] += source_data->size;
								}
								else
								{
									no_children = false;
									stream += source_data->size;
									stream = align_stream(stream, 2);
								}

								dest_data->address = virtual_address;
								dest_data->size = source_data->size;

								if (!shared && attribute_memory)
								{
									tag_memory_block *block_memory = find_tag_memory_data(tag_index, source_data->definition);

									attribute_tag_memory(tag_index, _tag_memory_tag_field, stream - data_stream);
									attribute_data_memory(block_memory, stream - data_stream);
								}
							}
							else
							{
								dest_data->size = source_data->size;
								dest_data->address = NULL;
							}

							match_assert(THIS_FILE, 4656, dest_data->address==NULL || (dword)dest_data->address>=(dword)k_tag_cache_base_address);
						}
						else
						{
							dest_data->size = 0;
							dest_data->address = NULL;
						}
					}
					else
					{
						source_data->offset_from_base_address = NONE;
					}

					copy_size += sizeof(s_cache_file_tag_data);
				}
				break;

			case _field_block:
				{
					tag_block *source_block = (tag_block *)source;
					s_cache_file_tag_block *dest_block = (s_cache_file_tag_block *)destination;

					if (stream_children && source_block->count > 0)
					{
						unsigned long virtual_address = (stream - stream_base_address) + virtual_base_address;

						match_vassert(THIS_FILE, 4684, virtual_address==(unsigned long)offset_pointer((void *)virtual_base_address, pointer_difference(stream_base_address, stream)), "virtual_address==offset_pointer(virtual_base_address, pointer_difference(stream_base_address, stream))");

						byte *block_stream = stream;

						stream = cache_file_builder_stream_tag_block(tag_index, source_block, flags, stream, stream, &virtual_address);

						if (block_stream != stream)
						{
							no_children = false;
						}

						dest_block->address = virtual_address;
						dest_block->count = source_block->count;
					}
					else
					{
						dest_block->address = NULL;
						dest_block->count = source_block->count;
					}

					copy_size += sizeof(s_cache_file_tag_block);
				}
				break;

			case _field_tag_reference:
				{
					tag_reference const *source_reference = (tag_reference const *)source;
					s_cache_file_tag_reference *dest_reference = (s_cache_file_tag_reference *)destination;

					match_assert(THIS_FILE, 4725, source_reference->index==NONE || ( DATUM_INDEX_TO_ABSOLUTE_INDEX(source_reference->index)>=0 && DATUM_INDEX_TO_ABSOLUTE_INDEX(source_reference->index)<MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_TOTAL));

					dest_reference->group_tag = source_reference->group_tag;
					dest_reference->index = source_reference->index;
					copy_size += sizeof(s_cache_file_tag_reference);
				}
				break;

			case _field_vertex_buffer:
				{
					rasterizer_vertex_buffer const *source_vertex_buffer = (rasterizer_vertex_buffer const *)source;
					rasterizer_vertex_buffer *dest_vertex_buffer = (rasterizer_vertex_buffer *)destination;

					*dest_vertex_buffer = *source_vertex_buffer;
					dest_vertex_buffer->count = 0;
					dest_vertex_buffer->hardware_format = NULL;
					dest_vertex_buffer->base_address = NULL;
					csmemset(&dest_vertex_buffer->local_d3d_vertex_buffer, 0, sizeof(dest_vertex_buffer->local_d3d_vertex_buffer));
					copy_size += sizeof(rasterizer_vertex_buffer);
				}
				break;

			default:
				{
					long cached_file_size = block->definition->current_field_set->cache_file_element_size - source_scan_state.field_cache_file_offset;
					long actual_field_size = tag_field_size(source_scan_state.field);
					long field_copy_size = MIN(cached_file_size, actual_field_size);

					if (source_scan_state.field->type == _field_pad && source_scan_state.field->id == 'algn')
					{
						match_assert(THIS_FILE, 4760, cached_file_size<=actual_field_size);
					}
					else
					{
						match_assert(THIS_FILE, 4764, field_copy_size==actual_field_size);
					}

					copy_size += field_copy_size;
					csmemcpy(destination, source, field_copy_size);
				}
				break;
			}
		}

		match_assert(THIS_FILE, 4778, copy_size==block->definition->current_field_set->cache_file_element_size);
	}

	if (fixed_address)
	{
		bool shared = false;

		if (can_share_definition(group_tag, block->definition))
		{
			long block_size = pointer_difference(stream_start, stream);
			unsigned long block_virtual_address = 0;

			shared = find_shared_block(original_tag_block_definition->current_field_set->alignment_bits, stream_start, block_size, virtual_base_address, &block_virtual_address);

			if (shared)
			{
				shared_tag_blocks[original_tag_block_definition] += block_size;
				match_assert(THIS_FILE, 4793, block_virtual_address < virtual_base_address);
				*in_out_virtual_base_address = block_virtual_address;
				stream = original_stream;
			}
		}

		if (!shared && attribute_memory)
		{
			tag_memory_block *block_memory = find_tag_memory_block(tag_index, original_tag_block_definition);

			attribute_tag_memory(tag_index, _tag_memory_tag_field, elements_size);
			attribute_block_memory(block_memory, block->count, elements_size);
			attribute_tag_memory(tag_index, _tag_memory_padding, padding_size);
			attribute_tag_memory(tag_index, _tag_memory_infidel, useless_padding_size);
			attribute_tag_memory(tag_index, _tag_memory_tag_splat, tag_splat_size);
			attribute_tag_memory(tag_index, _tag_memory_string, string_size);
			attribute_block_padding(block_memory, padding_size);

			tag_block_memory[original_tag_block_definition].first += block->count;
			tag_block_memory[original_tag_block_definition].second += elements_size;
		}
	}

	return stream;
}

static tag_memory_group *find_tag_memory_group(unsigned long group_tag)
{
	tag_memory_group *group = NULL;

	for (long group_index = 0; group_index < tag_memory_groups.count; group_index++)
	{
		tag_memory_group *element = tag_memory_groups.get_element(group_index);

		if (element->group_tag == group_tag)
		{
			group = element;
			break;
		}
	}

	if (!group)
	{
		group = tag_memory_groups.get_new_element();
		group->group_tag = group_tag;
	}

	match_assert(THIS_FILE, 4886, group);

	return group;
}

static tag_memory_block *find_tag_memory_block(long tag_index, tag_block_definition const *block_definition)
{
	tag_memory_group *group = find_tag_memory_group(tag_get_group_tag(tag_index));
	tag_memory_block *block = NULL;

	match_assert(THIS_FILE, 4899, block_definition);

	for (long block_index = 0; block_index < group->blocks.count; block_index++)
	{
		tag_memory_block *element = group->blocks.get_element(block_index);

		if (element->block_definition == block_definition)
		{
			block = element;
			break;
		}
	}

	if (!block)
	{
		block = group->blocks.get_new_element();
		block->block_definition = block_definition;
	}

	match_assert(THIS_FILE, 4918, block);

	return block;
}

static tag_memory_block *find_tag_memory_data(long tag_index, tag_data_definition const *data_definition)
{
	tag_memory_group *group = find_tag_memory_group(tag_get_group_tag(tag_index));
	tag_memory_block *block = NULL;

	match_assert(THIS_FILE, 4930, data_definition);

	for (long block_index = 0; block_index < group->blocks.count; block_index++)
	{
		tag_memory_block *element = group->blocks.get_element(block_index);

		if (element->data_definition == data_definition)
		{
			block = element;
			break;
		}
	}

	if (!block)
	{
		block = group->blocks.get_new_element();
		block->data_definition = data_definition;
	}

	match_assert(THIS_FILE, 4949, block);

	return block;
}

static void attribute_tag_memory(long tag_index, long memory_type, long memory_size)
{
	tag_memory_instance *instance;

	match_assert(THIS_FILE, 4987, DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)>=0 && DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)<MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_TOTAL);
	instance = &tag_memory_instances[DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)];
	match_assert(THIS_FILE, 4991, memory_type>=0 && memory_type<k_tag_memory_count);
	match_assert(THIS_FILE, 4992, memory_size>=0 || memory_type==_tag_memory_tag_field || memory_type==_tag_memory_total);
	match_assert(THIS_FILE, 4993, instance->memory_usage[memory_type]>=0);

	instance->memory_usage[memory_type] += memory_size;
	match_assert(THIS_FILE, 4998, instance->memory_usage[memory_type]>=0);

	if (memory_type != _tag_memory_total)
	{
		attribute_tag_memory(tag_index, _tag_memory_total, memory_size);
	}

	/* the padding is a part of the fields */
	if (memory_type == _tag_memory_padding)
	{
		attribute_tag_memory(tag_index, _tag_memory_tag_field, -memory_size);
	}
}

static void attribute_block_memory(tag_memory_block *block_memory, long element_count, long field_size)
{
	match_assert(THIS_FILE, 5020, block_memory);

	block_memory->tag_block_count++;
	block_memory->tag_block_element_count += element_count;
	block_memory->tag_block_field_size += field_size;
}

static void attribute_block_padding(tag_memory_block *block_memory, long padding_size)
{
	match_assert(THIS_FILE, 5033, block_memory);
	match_assert(THIS_FILE, 5034, block_memory->tag_block_count>0);
	match_assert(THIS_FILE, 5035, block_memory->tag_block_field_size>=padding_size);

	block_memory->tag_block_padding_size += padding_size;
	block_memory->tag_block_field_size -= padding_size;
}

static void attribute_data_memory(tag_memory_block *block_memory, long data_size)
{
	match_assert(THIS_FILE, 5047, block_memory);

	block_memory->tag_data_count++;
	block_memory->tag_data_size += data_size;
}

/* one table for each group: its blocks and data */
void dump_group_memory(void)
{
	s_file_reference file;
	unsigned long error_code;

	create_report_file_reference(&file, "group_memory.txt");

	bool success = file_create(&file);

	if (success)
	{
		success = file_open(&file, FLAG(_permission_write_bit), &error_code);
	}

	if (success)
	{
		for (tag_group *group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
		{
			tag_memory_group *group_memory = find_tag_memory_group(group->group_tag);

			if (group_memory && group_memory->blocks.count > 0)
			{
				long total_count = 0;
				long total_element_count = 0;
				long total_size = 0;
				long total_padding_size = 0;

				file_printf(&file, "%-100s % 9s % 9s % 9s % 9s\r\n", group->name, "count", "elements", "size", "padding");

				for (long block_index = 0; block_index < group_memory->blocks.count; block_index++)
				{
					tag_memory_block *block_memory = group_memory->blocks.get_element(block_index);
					char const *name;
					long count;
					long element_count;
					long size;
					long padding_size;

					if (block_memory->block_definition)
					{
						name = block_memory->block_definition->name;
						count = block_memory->tag_block_count;
						element_count = block_memory->tag_block_element_count;
						size = block_memory->tag_block_field_size;
						padding_size = block_memory->tag_block_padding_size;
					}
					else
					{
						name = block_memory->data_definition->name;
						count = block_memory->tag_data_count;
						element_count = block_memory->tag_data_count;
						size = block_memory->tag_data_size;
						padding_size = 0;
					}

					file_printf(&file, "% 100s % 9d % 9d % 9d % 9d\r\n", name, count, element_count, size, padding_size);

					total_count += count;
					total_element_count += element_count;
					total_size += size;
					total_padding_size += padding_size;
				}

				file_printf(&file, "% 100s % 9d % 9d % 9d % 9d\r\n", "totals:", total_count, total_element_count, total_size, total_padding_size);
				file_printf(&file, "\r\n");
			}
		}

		file_close(&file);
	}
}

/* The shared cache file that a scenario of this type becomes itself. */
/* of the shared cache file that is built, if it is one */
static e_shared_resource_database_type get_own_shared_resource_database_type(void)
{
	e_shared_resource_database_type shared_type = _shared_resource_database_type_none;

	switch (sharing_globals.scenario_type)
	{
	case _scenario_type_main_menu:
		shared_type = _shared_resource_database_type_ui;
		break;
	case _scenario_type_multiplayer_shared:
		shared_type = _shared_resource_database_type_multiplayer;
		break;
	case _scenario_type_single_player_shared:
		shared_type = _shared_resource_database_type_single_player;
		break;
	}

	return shared_type;
}

static void build_cache_file_log_open(void)
{
	unsigned long error_code;

	create_report_file_reference(&log_file, "cache_file_build_results.txt");

	if (file_exists(&log_file))
	{
		file_delete(&log_file);
	}

	file_create(&log_file);

	if (file_open(&log_file, FLAG(_permission_write_bit), &error_code))
	{
		log_file_open = true;
	}
}

static bool __cdecl tag_group_sort_proc(void const *a, void const *b, void const *context)
{
	s_cache_file_tag_group const *tag_group_a = (s_cache_file_tag_group const *)a;
	s_cache_file_tag_group const *tag_group_b = (s_cache_file_tag_group const *)b;

	return tag_group_a->group_tag > tag_group_b->group_tag;
}

static bool shared_resource_database_read(e_shared_resource_database_type database_type, s_cache_file_header *header)
{
	char database_path[260];
	wchar_t database_path_wide[260];
	char header_path[260];
	wchar_t header_path_wide[260];
	char map_path[260];
	wchar_t map_path_wide[260];

	architect_get_tools_directory(database_path_wide, NUMBEROF(database_path_wide));
	sprintf_s(database_path, sizeof(database_path), "%S\\%s", database_path_wide, shared_resource_database_paths[database_type]);
	architect_get_tools_directory(header_path_wide, NUMBEROF(header_path_wide));
	sprintf_s(header_path, sizeof(header_path), "%S\\%s", header_path_wide, shared_resource_header_paths[database_type]);
	architect_get_tools_directory(map_path_wide, NUMBEROF(map_path_wide));
	sprintf_s(map_path, sizeof(map_path), "%S\\%s", map_path_wide, shared_resource_map_paths[database_type]);

	c_cache_file_resource_database *database = &sharing_globals.databases[database_type];
	bool success = true;
	s_file_reference header_file;
	unsigned long ignored_error_code;

	csmemset(header, 0, sizeof(*header));
	file_reference_create_from_path(&header_file, header_path, false);
	success = file_open(&header_file, FLAG(_permission_read_bit), &ignored_error_code);

	if (success)
	{
		success = file_read(&header_file, sizeof(*header), true, header);

		if (success)
		{
			success = success && header->version == k_cache_file_version;
			success = success && header->header_signature == k_cache_file_header_signature;
			success = success && header->footer_signature == k_cache_file_footer_signature;
		}
	}

	file_close(&header_file);

	if (success)
	{
		s_file_reference database_file;
		s_file_reference map_file;

		file_reference_create_from_path(&database_file, database_path, false);
		file_reference_create_from_path(&map_file, map_path, false);

		if (file_exists(&database_file) && file_exists(&map_file))
		{
			success = database->load(database_path, map_path);
		}
		else
		{
			success = false;
		}
	}

	return success;
}

static bool shared_resource_database_write(s_cache_file_header const *header, e_shared_resource_database_type database_type)
{
	char database_path[260];
	char header_path[260];

	architect_get_root_directory(database_path, NUMBEROF(database_path));
	sprintf_s(database_path, sizeof(database_path), "%s\\%s", database_path, shared_resource_database_paths[database_type]);
	architect_get_root_directory(header_path, NUMBEROF(header_path));
	sprintf_s(header_path, sizeof(header_path), "%s\\%s", header_path, shared_resource_header_paths[database_type]);

	c_cache_file_resource_database *database = &sharing_globals.databases[database_type];
	bool success = false;

	success = database->save(database_path);

	if (success)
	{
		s_file_reference file;

		file_reference_create_from_path(&file, header_path, false);
		success = file_create(&file);

		if (success)
		{
			unsigned long ignored_error_code;

			success = file_open(&file, FLAG(_permission_write_bit), &ignored_error_code);

			if (success)
			{
				success = file_write(&file, sizeof(*header), header);
			}

			file_close(&file);
		}
	}

	if (!success)
	{
		s_file_reference file;

		error(_error_log, c_string_resource(2599).c_str());
		file_reference_create_from_path(&file, database_path, false);
		file_delete(&file);
		file_reference_create_from_path(&file, header_path, false);
		file_delete(&file);
	}

	return success;
}

/* May a scenario of the present type use the resources of a shared cache file? */
static bool scenario_uses_shared_resource_database(e_shared_resource_database_type database_type)
{
	scenario *scenario = global_scenario_get();
	bool result = false;

	switch (sharing_globals.scenario_type)
	{
	case _scenario_type_solo:
		if (TEST_FLAG(scenario->flags, 4))
		{
			result = database_type == _shared_resource_database_type_ui
				|| database_type == _shared_resource_database_type_multiplayer;
		}
		else
		{
			result = database_type == _shared_resource_database_type_ui
				|| database_type == _shared_resource_database_type_multiplayer
				|| database_type == _shared_resource_database_type_single_player;
		}
		break;
	case _scenario_type_multiplayer:
		result = database_type == _shared_resource_database_type_ui
			|| database_type == _shared_resource_database_type_multiplayer;
		break;
	case _scenario_type_main_menu:
		result = false;
		break;
	case _scenario_type_multiplayer_shared:
		result = database_type == _shared_resource_database_type_ui;
		break;
	case _scenario_type_single_player_shared:
		result = database_type == _shared_resource_database_type_ui
			|| database_type == _shared_resource_database_type_multiplayer;
		break;
	default:
		match_unreachable(THIS_FILE, 2165);
		break;
	}

	return result;
}

static bool build_cache_file_begin_sharing(s_cache_file_header *header)
{
	s_cache_file_header shared_header[k_shared_resource_database_type_count];
	bool success = true;
	scenario *scenario = global_scenario_get();
	e_scenario_type scenario_type = scenario->type;

	sharing_globals.scenario_type = scenario_type;

	for (e_shared_resource_database_type database_type = _shared_resource_database_type_ui; database_type < k_shared_resource_database_type_count; database_type++)
	{
		sharing_globals.databases[database_type].create("shared resource database", 32000);

		if (scenario_uses_shared_resource_database(database_type))
		{
			sharing_globals.database_valid[database_type] = shared_resource_database_read(database_type, &shared_header[database_type]);
		}
		else
		{
			sharing_globals.database_valid[database_type] = false;
		}

		match_assert(THIS_FILE, 2232, !header->uses_shared_map[database_type]);
		csmemset(&header->shared_creation_dates[database_type], 0, sizeof(header->shared_creation_dates[database_type]));

		if (sharing_globals.database_valid[database_type])
		{
			header->uses_shared_map[database_type] = true;
			csmemcpy(&header->shared_creation_dates[database_type], &shared_header[database_type].creation_date, sizeof(header->shared_creation_dates[database_type]));
		}
	}

	sharing_globals.duplicate_database.create("duplicate resource database", 32000);
	shared_block_database.create("shared tag blocks", 192000, THIS_FILE, 2247, g_normal_allocation);

	return success;
}

static bool build_cache_file_end_sharing(s_cache_file_header const *header)
{
	bool success = true;

	for (e_shared_resource_database_type database_type = _shared_resource_database_type_ui; database_type < k_shared_resource_database_type_count; database_type++)
	{
		if (get_own_shared_resource_database_type() == database_type)
		{
			shared_resource_database_write(header, database_type);
		}

		sharing_globals.databases[database_type].dispose();
	}

	sharing_globals.duplicate_database.dispose();
	shared_block_database.dispose(THIS_FILE, 4323);

	return success;
}

static bool build_cache_file_process_all_structure_bsps(void)
{
	scenario *scenario = global_scenario_get();
	bool success = true;

	for (short structure_bsp_index = 0; success && structure_bsp_index < scenario->structure_bsp_references.count; structure_bsp_index++)
	{
		success = scenario_prepare_structure_bsp(structure_bsp_index);

		if (success)
		{
			if ((scenario->type == _scenario_type_solo || TEST_FLAG(scenario->flags, _scenario_dont_strip_pathfinding_bit))
				&& pathfinding_data_valid(global_scenario_index, structure_bsp_index))
			{
				scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1302, scenario)->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference);
				structure_bsp *bsp = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, reference->structure_bsp.index);

				if (!tag_block_resize(&bsp->pathfinding_data, 1)
					|| !duplicate_recursive_tag_block(&scenario->ai_pathfinding_data, structure_bsp_index, &bsp->pathfinding_data, 0))
				{
					error(_error_silent, c_string_resource(2585).c_str(), structure_bsp_index);
				}

				tag_block_resize(&bsp->debug_info, 0);
			}
		}

		if (success)
		{
			c_decorator_placement_definition::build_for_structure_bsp();
		}
	}

	if (success)
	{
		tag_block_delete_all_elements(&scenario->ai_pathfinding_data);
	}

	return success;
}

static bool build_cache_file_add_string_ids(s_cache_file_header *header, char *scratch)
{
	bool success = true;

	{
		char *string_buffers = scratch;
		char **string_pointers;
		long pointer_count;

		string_id_get_pointers(&string_pointers, &pointer_count);

		for (long string_index = 0; string_index < pointer_count; string_index++)
		{
			csstrnzcpy(string_buffers + string_index * 128, string_pointers[string_index], 128);
		}

		success = build_cache_file_add_resource(scratch, pointer_count * 128, &header->string_id_buffers_offset);
		header->string_id_count = pointer_count;
	}

	{
		long string_id_index_buffer[24576];
		char string_id_storage[k_maximum_string_id_storage];
		long storage_count = 0;
		char **string_pointers;
		long string_count;

		string_id_get_pointers(&string_pointers, &string_count);

		for (long string_index = 0; string_index < string_count; string_index++)
		{
			long storage_offset = storage_count;
			char const *string = string_pointers[string_index];
			char *destination = &string_id_storage[storage_offset];
			long length = strlen_debug(string);
			long size = MIN(length + 1, k_maximum_string_id_storage - storage_offset);

			string_id_index_buffer[string_index] = storage_offset;
			storage_count += length + 1;
			match_assert(THIS_FILE, 3784, storage_count < k_maximum_string_id_storage);
			csstrnzcpy(destination, string, size);
		}

		header->string_id_data_count = storage_count;
		success = build_cache_file_add_resource(string_id_index_buffer, string_count * sizeof(long), &header->string_id_index_offset);
		success = build_cache_file_add_resource(string_id_storage, storage_count, &header->string_id_data_offset);
	}

	return success;
}

static bool build_cache_file_add_debug_tag_names(s_cache_file_header *header, s_shared_tag_dependency_info const *dependency_info, s_shared_tag_list const *shared_tags, char *scratch)
{
	bool success = true;
	c_static_array<long, MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_TOTAL> tag_name_offsets;
	tag_name_offsets.set_all(NONE);
	bool missing_dependencies[MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_SHARED] = { false };
	char *storage;
	long storage_count;
	long tag_index;
	tag_iterator iterator;

	if (shared_tags)
	{
		shared_tag_dependencies_find_missing(dependency_info, missing_dependencies, NUMBEROF(missing_dependencies));
	}

	storage = scratch;
	storage_count = 0;
	tag_iterator_new(&iterator, NONE);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		char const *name = tag_get_name(tag_index);
		long length = strlen_debug(name);
		long absolute_tag_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);

		header->debug_tag_name_count = MAX(absolute_tag_index + 1, header->debug_tag_name_count);
		tag_name_offsets[absolute_tag_index] = storage_count;
		csstrnzcpy(storage + storage_count, name, MIN(length + 1, 256));
		storage_count += length + 1;
	}

	if (shared_tags)
	{
		for (long i = 0; i < NUMBEROF(missing_dependencies); i++)
		{
			if (missing_dependencies[i])
			{
				match_assert(THIS_FILE, 3845, tag_name_offsets[i+FIRST_SHARED_TAG_INSTANCE_INDEX]==NONE);

				char const *name;
				unsigned long group_tag;
				long tag_index;

				name = shared_tag_get_name(shared_tags, i + FIRST_SHARED_TAG_INSTANCE_INDEX, &group_tag, &tag_index);
				long length = strlen_debug(name);
				long absolute_tag_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);

				match_assert(THIS_FILE, 3855, absolute_tag_index==i+FIRST_SHARED_TAG_INSTANCE_INDEX);
				header->debug_tag_name_count = MAX(absolute_tag_index + 1, header->debug_tag_name_count);
				tag_name_offsets[absolute_tag_index] = storage_count;
				csstrnzcpy(storage + storage_count, name, MIN(length + 1, 256));
				storage_count += length + 1;
			}
		}
	}

	success = build_cache_file_add_resource(scratch, storage_count, &header->debug_tag_name_data_offset);
	header->debug_tag_name_data_size = storage_count;

	if (success)
	{
		success = build_cache_file_add_resource(tag_name_offsets.get_elements(), header->debug_tag_name_count * sizeof(long), &header->debug_tag_name_index_offset);
	}

	return success;
}

static void stream_tag(long tag_index, bool for_cache_file, byte *stream, long *out_size, unsigned long *in_out_virtual_base_address)
{
	byte *stream_end = cache_file_builder_stream_tag_block(tag_index, tag_get_root_block(tag_index), for_cache_file ? 1 : 0, stream, stream, in_out_virtual_base_address);
	long size = stream_end - stream;

	*out_size = size;
}

/* The structure bsps are tags like the others now. */
static bool build_cache_file_add_structure_bsps(void *scratch, long tag_instances_size, unsigned long virtual_base_address, long *out_maximum_structure_bsp_size)
{
	scenario *scenario = global_scenario_get();
	bool success = true;

	*out_maximum_structure_bsp_size = 0;

	for (short reference_index = 0; reference_index < scenario->structure_bsp_references.count; reference_index++)
	{
		scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3619, scenario)->structure_bsp_references, reference_index, scenario_structure_bsp_reference);

		reference->size = 0;
		reference->offset = 0;
		reference->address = NULL;
	}

	return success;
}

/* Without a scratch buffer only the size of the tag instances is computed. The tags of the shared maps are not in the file, only their instances. */
bool build_cache_file_add_tags(s_cache_file_header *header, s_shared_tag_dependency_info const *dependency_info, s_shared_tag_list const *shared_tags, byte *scratch, byte *geometry_scratch, long *in_out_tag_instances_size, long maximum_structure_bsp_size, unsigned long virtual_base_address, bool uses_shared_tags)
{
	byte *stream = scratch;
	cache_file_tags_header *tags_header = NULL;
	s_cache_file_tag_group *tag_groups = NULL;
	long tag_group_count = 0;
	bool missing_dependencies[MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_SHARED] = { false };
	cache_file_tag_instance *tag_instances = NULL;
	long tag_count = 0;
	bool success = true;

	tags_header = (cache_file_tags_header *)stream;
	stream = (byte *)offset_pointer(stream, sizeof(cache_file_tags_header));
	stream = align_stream(stream, 2);

	if (uses_shared_tags)
	{
		shared_tag_dependencies_find_missing(dependency_info, missing_dependencies, NUMBEROF(missing_dependencies));
	}

	if (success)
	{
		tag_groups = (s_cache_file_tag_group *)stream;

		for (tag_group *group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
		{
			if (scratch)
			{
				tag_groups[tag_group_count].group_tag = group->group_tag;
				tag_groups[tag_group_count].parent_group_tags[0] = group->parent_tag;
				tag_groups[tag_group_count].parent_group_tags[1] = group->parent_tag == NONE ? NONE : match_assert_return(THIS_FILE, 2435, tag_group_get(group->parent_tag))->parent_tag;
			}

			tag_group_count++;
		}

		if (scratch)
		{
			qsort_elements(tag_groups, tag_group_count, sizeof(s_cache_file_tag_group), tag_group_sort_proc, NULL);
		}

		stream = (byte *)offset_pointer(stream, tag_group_count * sizeof(s_cache_file_tag_group));
		stream = align_stream(stream, 2);
	}

	if (success)
	{
		tag_iterator iterator;
		long tag_index;

		tag_count = 0;
		tag_instances = (cache_file_tag_instance *)stream;
		tag_iterator_new(&iterator, NONE);

		while ((tag_index = tag_iterator_next(&iterator)) != NONE)
		{
			long absolute_tag_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);

			while (tag_count < absolute_tag_index)
			{
				if (scratch)
				{
					csmemset(&tag_instances[tag_count], 0, sizeof(cache_file_tag_instance));
					tag_instances[tag_count].group_tag = NONE;
					tag_instances[tag_count].tag_index = NONE;
				}

				tag_count++;
			}

			match_assert(THIS_FILE, 2475, DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)==tag_count);

			if (scratch)
			{
				csmemset(&tag_instances[tag_count], 0, sizeof(cache_file_tag_instance));
			}

			tag_count++;
		}

		if (uses_shared_tags)
		{
			for (long i = 0; i < NUMBEROF(missing_dependencies); i++)
			{
				if (missing_dependencies[i])
				{
					while (tag_count <= i + FIRST_SHARED_TAG_INSTANCE_INDEX)
					{
						if (scratch)
						{
							csmemset(&tag_instances[tag_count], 0, sizeof(cache_file_tag_instance));
							tag_instances[tag_count].group_tag = NONE;
							tag_instances[tag_count].tag_index = NONE;
						}

						tag_count++;
					}
				}
			}
		}

		stream = (byte *)offset_pointer(stream, tag_count * sizeof(cache_file_tag_instance));
		stream = align_stream(stream, 2);
	}

	if (success)
	{
		tag_iterator iterator;
		long tag_index;

		tag_iterator_new(&iterator, NONE);

		while ((tag_index = tag_iterator_next(&iterator)) != NONE)
		{
			long index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);

			match_assert(THIS_FILE, 2518, index<tag_count);

			if (scratch)
			{
				cache_file_tag_instance *instance = &tag_instances[index];

				instance->group_tag = tag_get_group_tag(tag_index);
				instance->tag_index = tag_index;
			}
			else
			{
				match_assert(THIS_FILE, 2529, DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)>=0 && DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)<MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_TOTAL);
			}
		}

		if (uses_shared_tags && scratch)
		{
			for (long i = 0; i < NUMBEROF(missing_dependencies); i++)
			{
				if (missing_dependencies[i])
				{
					match_assert(THIS_FILE, 2539, i+FIRST_SHARED_TAG_INSTANCE_INDEX<tag_count);

					cache_file_tag_instance *instance = &tag_instances[i + FIRST_SHARED_TAG_INSTANCE_INDEX];

					shared_tag_get_name(shared_tags, i + FIRST_SHARED_TAG_INSTANCE_INDEX, &instance->group_tag, &instance->tag_index);
				}
			}
		}

		stream = align_stream(stream, 2);
		*in_out_tag_instances_size = stream - scratch;
		*in_out_tag_instances_size = align_virtual_address(*in_out_tag_instances_size, 12);
		stream = (byte *)offset_pointer(scratch, *in_out_tag_instances_size);
	}

	if (scratch)
	{
		long total_size;

		csmemset(tags_header, 0, sizeof(*tags_header));
		tags_header->tag_groups = (s_cache_file_tag_group *)((byte *)tag_groups - scratch);
		tags_header->tag_group_count = tag_group_count;
		tags_header->tag_instances = (cache_file_tag_instance *)((byte *)tag_instances - scratch);
		tags_header->tag_count = tag_count;
		tags_header->tags_checksum = tag_groups_checksum();
		tags_header->signature = k_cache_file_tags_header_signature;
		tags_header->scenario_tag_index = global_scenario_index;
		tags_header->game_globals_tag_index = tag_loaded(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals");
		match_assert(THIS_FILE, 2569, tags_header->game_globals_tag_index!=NONE);

		build_cache_file_printf("tag headers and names are %3.2fM\n", BYTES_TO_MEGABYTES(*in_out_tag_instances_size));

		if (success)
		{
			tag_iterator iterator;
			long streamed_tag_count;

			build_cache_file_printf("streaming tags");
			tag_iterator_new(&iterator, NONE);
			tags_stream = stream;
			streamed_tag_count = 0;

			for (long instance_index = 0; instance_index < tag_count; instance_index++)
			{
				if (uses_shared_tags && instance_index >= FIRST_SHARED_TAG_INSTANCE_INDEX)
				{
					break;
				}

				cache_file_tag_instance *instance = &tag_instances[instance_index];

				if (instance->tag_index == NONE)
				{
				}
				else
				{
					long stream_offset;
					unsigned long virtual_address;
					long size;

					streamed_tag_count++;
					stream_offset = stream - scratch;

					if (streamed_tag_count % 100 == 0)
					{
						build_cache_file_printf(".");
					}

					virtual_address = maximum_structure_bsp_size + virtual_base_address + stream_offset;

					if (instance->group_tag == PHYSICS_MODEL_DEFINITION_TAG)
					{
						physics_model_breakdown_hack(instance->tag_index);
					}

					stream_tag(instance->tag_index, true, stream, &size, &virtual_address);
					stream += size;
					stream = align_stream(stream, 2);
					instance->base_address = (void *)virtual_address;
					instance->size = stream - scratch - stream_offset;

					if (instance->group_tag == PHYSICS_MODEL_DEFINITION_TAG)
					{
						physics_model_fixup(instance->tag_index, false);
					}
				}
			}

			total_size = stream - scratch;
			total_size = align_virtual_address(total_size, 12);
			stream = (byte *)offset_pointer(scratch, total_size);
			build_cache_file_printf("done\n");
		}

		if (success)
		{
			long offset;

			build_cache_file_printf("writing tags...");

			if (build_cache_file_add_resource(scratch, total_size, &offset))
			{
				build_cache_file_printf("done (%d tags for %3.2fM)\n", tag_count, BYTES_TO_MEGABYTES(total_size));
				header->tags_offset = offset;
				header->tags_header_size = *in_out_tag_instances_size;
				header->tag_data_size = total_size - *in_out_tag_instances_size;
				header->total_tags_size = total_size + maximum_structure_bsp_size;
				header->tag_virtual_base_address = virtual_base_address;
			}
			else
			{
				build_cache_file_printf("FAILED!\n");
				success = false;
			}
		}

		build_cache_file_printf("total tag size is %3.2fM\n", BYTES_TO_MEGABYTES((total_size + maximum_structure_bsp_size)));
	}

	return success;
}

static int __cdecl shared_tag_compare_index(void *context, void const *key, void const *datum)
{
	long absolute_tag_index = *(long const *)key;
	s_shared_tag const *entry = (s_shared_tag const *)datum;

	if (DATUM_INDEX_TO_ABSOLUTE_INDEX(entry->tag_index) == absolute_tag_index)
	{
		return 0;
	}

	return absolute_tag_index < DATUM_INDEX_TO_ABSOLUTE_INDEX(entry->tag_index) ? -1 : 1;
}

/* Finds the name of a tag of the shared maps. */
static char const *shared_tag_get_name(s_shared_tag_list const *shared_tags, long shared_tag_absolute_index, unsigned long *group_tag, long *tag_index)
{
	s_shared_tag const *entry = (s_shared_tag const *)bsearch_s(&shared_tag_absolute_index, shared_tags->tags, shared_tags->count, sizeof(s_shared_tag), shared_tag_compare_index, NULL);

	if (!entry)
	{
		*group_tag = NONE;

		return "shared tag name lost";
	}
	else
	{
		match_vassert(THIS_FILE, 2298, DATUM_INDEX_TO_ABSOLUTE_INDEX(entry->tag_index) == shared_tag_absolute_index, "DATUM_INDEX_TO_ABSOLUTE_INDEX(entry->index)==shared_tag_absolute_index");
		*group_tag = entry->group_tag;
		*tag_index = entry->tag_index;

		return entry->name;
	}
}

/* Marks a tag of the shared maps and all that it needs. */
static void shared_tag_dependencies_mark(s_shared_tag_dependency_info const *dependency_info, bool *missing_tags, long missing_tags_size, long absolute_shared_tag_index)
{
	long first_dependency_index;
	long end_dependency_index;

	match_assert(THIS_FILE, 2311, absolute_shared_tag_index>=FIRST_SHARED_TAG_INSTANCE_INDEX);
	match_assert(THIS_FILE, 2312, absolute_shared_tag_index-FIRST_SHARED_TAG_INSTANCE_INDEX<dependency_info->header->dependency_count);
	missing_tags[absolute_shared_tag_index - FIRST_SHARED_TAG_INSTANCE_INDEX] = true;
	first_dependency_index = dependency_info->ranges[absolute_shared_tag_index - FIRST_SHARED_TAG_INSTANCE_INDEX].first_dependency_index;
	end_dependency_index = first_dependency_index + dependency_info->ranges[absolute_shared_tag_index - FIRST_SHARED_TAG_INSTANCE_INDEX].dependency_count;

	if (first_dependency_index == NONE || end_dependency_index == first_dependency_index)
	{
		return;
	}

	for (long dependency_index = first_dependency_index; dependency_index < end_dependency_index; dependency_index++)
	{
		long dependency_absolute_tag_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(dependency_info->dependencies[dependency_index]);

		match_assert(THIS_FILE, 2330, dependency_absolute_tag_index>=FIRST_SHARED_TAG_INSTANCE_INDEX);

		if (!missing_tags[dependency_absolute_tag_index - FIRST_SHARED_TAG_INSTANCE_INDEX])
		{
			shared_tag_dependencies_mark(dependency_info, missing_tags, missing_tags_size, dependency_absolute_tag_index);
		}
	}
}

/* Marks the tags of the shared maps that the loaded ones need, but that are not loaded themselves. */
static void shared_tag_dependencies_find_missing(s_shared_tag_dependency_info const *dependency_info, bool *missing_tags, long missing_tags_size)
{
	long missing_tag_index;
	tag_iterator iterator;
	long tag_index;

	match_assert(THIS_FILE, 2345, missing_tags_size==MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_SHARED);

	for (missing_tag_index = 0; missing_tag_index < missing_tags_size; missing_tag_index++)
	{
		missing_tags[missing_tag_index] = false;
	}

	tag_iterator_new(&iterator, NONE);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		long absolute_tag_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);

		if (absolute_tag_index < FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			continue;
		}

		if (!missing_tags[absolute_tag_index - FIRST_SHARED_TAG_INSTANCE_INDEX])
		{
			shared_tag_dependencies_mark(dependency_info, missing_tags, missing_tags_size, absolute_tag_index);
		}
	}

	tag_iterator_new(&iterator, NONE);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		long absolute_tag_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);

		if (absolute_tag_index < FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			continue;
		}

		missing_tags[absolute_tag_index - FIRST_SHARED_TAG_INSTANCE_INDEX] = false;
	}
}

/* Writes which tags every shared tag needs. */
static bool build_cache_file_add_shared_tag_dependency_graph(s_cache_file_header *header, void *scratch)
{
	s_shared_tag_dependency_header *dependency_header = (s_shared_tag_dependency_header *)scratch;
	s_shared_tag_dependency_range *ranges = (s_shared_tag_dependency_range *)offset_pointer(scratch, sizeof(s_shared_tag_dependency_header));
	long *dependencies = (long *)offset_pointer(ranges, MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_SHARED * sizeof(s_shared_tag_dependency_range));
	long dependency_size = BUILD_CACHE_FILE_SCRATCH_SIZE - sizeof(s_shared_tag_dependency_header) - MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_SHARED * sizeof(s_shared_tag_dependency_range);
	tag_iterator iterator;
	long tag_index;
	long fill_index;
	long dependency_index;

	dependency_size = (unsigned long)dependency_size / sizeof(long);
	match_assert(THIS_FILE, 2810, dependency_size>0);
	tag_iterator_new(&iterator, NONE);
	tag_index = tag_iterator_next(&iterator);
	fill_index = 0;
	dependency_index = 0;

	/* an original bug: at a tag that is not shared it goes round forever */
	while (tag_index != NONE)
	{
		if (DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index) < FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			continue;
		}

		long actual_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index) - FIRST_SHARED_TAG_INSTANCE_INDEX;

		match_assert(THIS_FILE, 2826, actual_index>=0);
		match_assert(THIS_FILE, 2827, actual_index<MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_SHARED);

		while (fill_index < actual_index)
		{
			ranges[fill_index].first_dependency_index = NONE;
			ranges[fill_index].dependency_count = 0;
			fill_index++;
		}

		match_assert(THIS_FILE, 2836, fill_index==actual_index);

		if (tag_get_group_tag(tag_index) == SOUND_DEFINITION_TAG)
		{
			ranges[actual_index].first_dependency_index = NONE;
			ranges[actual_index].dependency_count = 0;
		}
		else
		{
			long dependency_count;

			match_assert(THIS_FILE, 2847, dependency_index<dependency_size);
			dependency_count = tag_block_get_dependencies(&dependencies[dependency_index], dependency_size - dependency_index, tag_group_get(tag_get_group_tag(tag_index))->header_block_definition, tag_get_root_block(tag_index));
			match_assert(THIS_FILE, 2853, dependency_count>=0);

			if (dependency_count == 0)
			{
				ranges[actual_index].first_dependency_index = NONE;
				ranges[actual_index].dependency_count = 0;
			}
			else
			{
				ranges[actual_index].first_dependency_index = dependency_index;
				ranges[actual_index].dependency_count = dependency_count;
				dependency_index += dependency_count;
				match_assert(THIS_FILE, 2865, dependency_index<=dependency_size);
			}
		}

		fill_index++;
		tag_index = tag_iterator_next(&iterator);
	}

	build_cache_file_printf("writing %d dependencies for %d shared tags...", dependency_index, fill_index);
	dependency_header->dependency_count = fill_index;
	csmemmove(&ranges[fill_index], dependencies, dependency_index * sizeof(long));

	long file_offset = NONE;
	long size = sizeof(s_shared_tag_dependency_header);

	size += fill_index * sizeof(s_shared_tag_dependency_range);
	size += dependency_index * sizeof(long);

	if (build_cache_file_add_resource(scratch, size, &file_offset))
	{
		build_cache_file_printf("done (%3.2fM)\n", BYTES_TO_MEGABYTES(size));
		header->shared_tag_dependencies_offset = file_offset;
		header->shared_tag_dependencies_size = size;

		return true;
	}

	return false;
}

/* The tags that a block refers to, those of its children included. Three blocks hold tag indices that are no references. */
static long tag_block_get_dependencies(long *dependencies, long dependency_size, tag_block_definition const *definition, tag_block *block)
{
	long dependency_index;

	match_assert(THIS_FILE, 2695, dependency_size>=0);
	dependency_index = 0;

	if (definition == &shader_postprocess_definition_new_block)
	{
		for (long definition_index = 0; definition_index < block->count; definition_index++)
		{
			s_shader_postprocess_definition_new const *postprocess_definition = TAG_BLOCK_GET_ELEMENT(block, definition_index, s_shader_postprocess_definition_new);

			for (long bitmap_index = 0; bitmap_index < postprocess_definition->bitmaps.count; bitmap_index++)
			{
				s_shader_postprocess_bitmap_new const *bitmap = postprocess_definition->get_bitmap(bitmap_index);

				if (bitmap->bitmap_group_index != NONE)
				{
					dependencies[dependency_index] = bitmap->bitmap_group_index;
					dependency_index++;
				}
			}
		}
	}
	else if (definition == &shader_postprocess_level_of_detail_block)
	{
		for (long level_index = 0; level_index < block->count; level_index++)
		{
			s_shader_postprocess_level_of_detail const *level_of_detail = TAG_BLOCK_GET_ELEMENT(block, level_index, s_shader_postprocess_level_of_detail);

			for (long bitmap_index = 0; bitmap_index < level_of_detail->bitmaps.count; bitmap_index++)
			{
				s_shader_postprocess_bitmap const *bitmap = TAG_BLOCK_GET_ELEMENT(&level_of_detail->bitmaps, bitmap_index, s_shader_postprocess_bitmap);

				if (bitmap->bitmap_group_index != NONE)
				{
					dependencies[dependency_index] = bitmap->bitmap_group_index;
					dependency_index++;
				}
			}
		}
	}
	else if (definition == &predicted_resource_block)
	{
		for (long resource_index = 0; resource_index < block->count; resource_index++)
		{
			predicted_resource const *resource = TAG_BLOCK_GET_ELEMENT(block, resource_index, predicted_resource);

			if (resource->tag_index != NONE)
			{
				dependencies[dependency_index] = resource->tag_index;
				dependency_index++;
			}
		}
	}

	for (long element_index = 0; element_index < block->count; element_index++)
	{
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, definition->current_field_set->field_ptr, (byte *)tag_block_get_address(block) + element_index * definition->current_field_set->element_size);
		tag_field_scan_state_add_field_type(&state, _field_block);
		tag_field_scan_state_add_field_type(&state, _field_tag_reference);

		while (tag_field_scan(&state))
		{
			match_assert(THIS_FILE, 2757, state.field);

			switch (state.field->type)
			{
			case _field_block:
				match_assert(THIS_FILE, 2761, dependency_index<dependency_size);
				dependency_index += tag_block_get_dependencies(&dependencies[dependency_index], dependency_size - dependency_index, (tag_block_definition const *)state.field->definition, (tag_block *)state.address);
				break;
			case _field_tag_reference:
			{
				tag_reference const *reference;

				match_assert(THIS_FILE, 2771, dependency_index<dependency_size);
				reference = (tag_reference const *)state.address;
				match_assert(THIS_FILE, 2773, reference->index==NONE || reference->group_tag!=NONE);

				if (reference->group_tag != NONE && reference->index != NONE)
				{
					dependencies[dependency_index] = reference->index;
					dependency_index++;
				}
				break;
			}
			default:
				match_halt(THIS_FILE, 2784);
				break;
			}
		}
	}

	return dependency_index;
}

static bool build_cache_file_write_header_and_compress(s_cache_file_header *header)
{
	bool success = true;

	header->size = build_cache_file_size();
	header->checksum = build_cache_file_checksum();

	if (success)
	{
		build_cache_file_printf("compressing %.2fM...", BYTES_TO_MEGABYTES(header->size));
		header->compressed[0] = true;

		if (build_cache_file_end(header))
		{
			build_cache_file_printf("done\n");
		}
		else
		{
			build_cache_file_printf("FAILED!\n");
			success = false;
		}
	}

	return success;
}

/* where the memory of a resource is counted */
static long add_resource_result_get_memory_type(long resource_memory_type, long result)
{
	long memory_type = resource_memory_type;

	switch (result)
	{
	case _add_shared_resource_failed:
	case _add_shared_resource_added:
		break;
	case _add_shared_resource_duplicate:
		memory_type = _tag_memory_duplicate;
		break;
	case _add_shared_resource_shared:
		memory_type = _tag_memory_shared;
		break;
	default:
		match_unreachable(THIS_FILE, 4974);
		break;
	}

	return memory_type;
}

/* Writes a resource, unless a shared cache file or this one has it already. */
static e_add_resource_result build_cache_file_add_shared_resource(void *context, void const *data, long data_size, long *out_offset)
{
	long result_offset = NONE;
	bool success = true;
	long result = _add_shared_resource_failed;
	long found_database_type = NONE;
	e_shared_resource_database_type own_type = get_own_shared_resource_database_type();

	for (e_shared_resource_database_type database_type = _shared_resource_database_type_ui; database_type < k_shared_resource_database_type_count; database_type++)
	{
		if ((own_type == database_type || sharing_globals.database_valid[database_type]) && result_offset == NONE)
		{
			sharing_globals.databases[database_type].find(data, data_size, &result_offset);

			if (result_offset != NONE)
			{
				found_database_type = database_type;
				break;
			}
		}
	}

	if (result_offset == NONE && own_type == _shared_resource_database_type_none)
	{
		sharing_globals.duplicate_database.find(data, data_size, &result_offset);
	}

	if (result_offset != NONE)
	{
		if (found_database_type == NONE || found_database_type == own_type)
		{
			result = _add_shared_resource_duplicate;
		}
		else
		{
			result = _add_shared_resource_shared;
		}
	}
	else
	{
		result = _add_shared_resource_added;
		success = build_cache_file_add_resource(data, data_size, &result_offset);

		if (success)
		{
			c_cache_file_resource_database *database = NULL;

			if (own_type != _shared_resource_database_type_none)
			{
				database = &sharing_globals.databases[own_type];
			}
			else
			{
				database = &sharing_globals.duplicate_database;
			}

			if (own_type != _shared_resource_database_type_none)
			{
				result_offset = cache_file_offset_set_shared_type(result_offset, own_type);
			}

			long offset_from_find_or_add = NONE;

			bool added = database->add(data, data_size, &result_offset, &offset_from_find_or_add);

			if (added)
			{
				long verify_offset;
				bool found = database->find(data, data_size, &verify_offset);

				match_assert(THIS_FILE, 5529, offset_from_find_or_add == result_offset);
				match_assert(THIS_FILE, 5531, found);
				match_assert(THIS_FILE, 5532, verify_offset == result_offset);
			}
			else if (report_resource_database_size)
			{
				error(_error_silent, c_string_resource(2600).c_str());
				report_resource_database_size = false;
			}
		}
	}

	/* what lies in the file itself is not marked as shared */
	if (get_own_shared_resource_database_type() != _shared_resource_database_type_none
		&& get_own_shared_resource_database_type() != _shared_resource_database_type_multiplayer
		&& get_own_shared_resource_database_type() == cache_file_offset_get_shared_type(result_offset))
	{
		result_offset = cache_file_offset_set_shared_type(result_offset, _shared_resource_database_type_none);
	}

	if (success)
	{
		*out_offset = result_offset;
	}

	return (e_add_resource_result)result;
}

/* Writes what the geometry cache loads for a section; out_block_size is 0 when it has nothing. */
static bool build_cache_file_add_geometry_block(void *scratch, long owner_tag_index, void *owner_structure, long owner_structure_size, tag_block_definition const *owner_block_definition, tag_block *tag_section, geometry_block_info *geometry_block, long *out_block_size)
{
	bool success = false;
	long block_size = 0;
	long block_offset;
	long result = _add_shared_resource_failed;

	match_assert(THIS_FILE, 3411, owner_tag_index!=NONE);
	match_assert(THIS_FILE, 3412, owner_structure);
	match_assert(THIS_FILE, 3413, owner_structure_size>=sizeof(struct tag_block));
	match_assert(THIS_FILE, 3414, tag_section);
	match_assert(THIS_FILE, 3415, geometry_block);
	match_assert(THIS_FILE, 3416, out_block_size);

	if (geometry_block_info_valid(geometry_block))
	{
		match_assert(THIS_FILE, 3421, geometry_block->geometry_block_offset==NONE);
		block_size = geometry_section_stream_to_block(owner_tag_index, tag_section, geometry_block, (byte *)scratch);

		if (block_size > k_maximum_safe_geometry_block_size)
		{
			error(_error_category_geometry, _error_silent, c_string_resource(2597).c_str(),
				c_string_converter(tag_get_name(owner_tag_index)).get_wide(),
				c_string_converter(tag_group_get(tag_get_group_tag(owner_tag_index))->name).get_wide(),
				block_size / 1024.0f,
				c_string_converter(tag_section->definition->block_name).get_wide());
		}

		result = build_cache_file_add_shared_resource(NULL, scratch, block_size, &block_offset);

		if (result != _add_shared_resource_failed)
		{
			geometry_block->geometry_block_offset = block_offset;
			geometry_block->geometry_block_size = block_size;
			geometry_block->flags.set(_geometry_block_cached_bit, true);
			geometry_block_link(owner_tag_index, owner_structure, owner_structure_size, owner_block_definition, tag_section, geometry_block);
			success = true;
		}
	}
	else
	{
		success = true;
	}

	*out_block_size = block_size;

	if (success)
	{
		long memory_type = add_resource_result_get_memory_type(_tag_memory_geometry, result);

		attribute_tag_memory(owner_tag_index, memory_type, block_size);
	}

	return success;
}

bool build_cache_file_add_geometry_blocks(void *scratch, s_cache_file_header *header, bool uses_shared_tags)
{
	scenario *scenario = global_scenario_get();
	long structure_bsp_index;
	bool success = true;
	long geometry_block_count = 0;
	long geometry_block_size = 0;
	long start_offset = NONE;
	long end_offset = NONE;

	build_cache_file_printf("adding geometry...");
	start_offset = build_cache_file_get_offset();
	match_assert(THIS_FILE, 2913, start_offset>0);

	{
		tag_iterator iterator;
		long tag_index;

		tag_iterator_new(&iterator, RENDER_MODEL_DEFINITION_TAG);

		while ((tag_index = tag_iterator_next(&iterator)) != NONE)
		{
			if (uses_shared_tags && DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index) >= FIRST_SHARED_TAG_INSTANCE_INDEX)
			{
				break;
			}

			render_model_definition *definition = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, tag_index);

			for (long section_index = 0; section_index < definition->sections.count; section_index++)
			{
				render_model_section *section = TAG_BLOCK_GET_ELEMENT(&definition->sections, section_index, render_model_section);

				long block_size;

				section->pad02 = 0;

				if (build_cache_file_add_geometry_block(scratch, tag_index, section, sizeof(*section), definition->sections.definition, &section->section_data, &section->block_info, &block_size))
				{
					if (block_size > 0)
					{
						geometry_block_count++;
						geometry_block_size += block_size;
					}
				}
				else
				{
					build_cache_file_printf("failed to add model geometry to cache file.\n");
					success = false;
					break;
				}
			}

			if (definition->prt_info.count > 0)
			{
				struct prt_info *prt = TAG_BLOCK_GET_ELEMENT(&definition->prt_info, 0, struct prt_info);
				long block_size;

				if (build_cache_file_add_geometry_block(scratch, tag_index, prt, sizeof(*prt), definition->prt_info.definition, &prt->vertex_buffers, &prt->block_info, &block_size))
				{
					if (block_size > 0)
					{
						geometry_block_count++;
						geometry_block_size += block_size;
					}
				}
				else
				{
					build_cache_file_printf("failed to add prt info to cache file.\n");
					success = false;
					break;
				}
			}
		}
	}

	for (structure_bsp_index = 0; success && structure_bsp_index < scenario->structure_bsp_references.count; structure_bsp_index++)
	{
		scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3001, scenario)->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference);

		{
			structure_bsp *structure_bsp = (struct structure_bsp *)tag_get(STRUCTURE_BSP_TAG, reference->structure_bsp.index);

			for (long cluster_index = 0; success && cluster_index < structure_bsp->clusters.count; cluster_index++)
			{
				structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3010, structure_bsp)->clusters, cluster_index, structure_cluster);
				long block_size;

				if (build_cache_file_add_geometry_block(scratch, reference->structure_bsp.index, cluster, sizeof(*cluster), structure_bsp->clusters.definition, &cluster->cluster_data, &cluster->block_info, &block_size))
				{
					if (block_size > 0)
					{
						geometry_block_count++;
						geometry_block_size += block_size;
					}
				}
				else
				{
					build_cache_file_printf("failed to add structure geometry to cache file.\n");
					success = false;
					break;
				}
			}

		}

		{
			long definition_index;
			structure_bsp *structure_bsp = (struct structure_bsp *)tag_get(STRUCTURE_BSP_TAG, reference->structure_bsp.index);

			for (definition_index = 0; definition_index < structure_bsp->instanced_geometry_definitions.count; definition_index++)
			{
				structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_definitions, definition_index, structure_instanced_geometry_definition);
				long block_size;

				if (build_cache_file_add_geometry_block(scratch, reference->structure_bsp.index, definition, offsetof(structure_instanced_geometry_definition, geometry_checksum), structure_bsp->instanced_geometry_definitions.definition, &definition->render_data, &definition->block_info, &block_size))
				{
					if (block_size > 0)
					{
						geometry_block_count++;
						geometry_block_size += block_size;
					}
				}
				else
				{
					build_cache_file_printf("failed to add instanced geometry %d to cache file.\n", definition_index);
					success = false;
					break;
				}
			}

		}

		if (reference->structure_lightmap.index != NONE)
		{
			structure_lightmap *lightmap = (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, reference->structure_lightmap.index);

			for (long group_index = 0; success && group_index < lightmap->groups.count; group_index++)
			{
				structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, group_index, structure_lightmap_group);

				for (long bucket_index = 0; bucket_index < group->geometry_buckets.count; bucket_index++)
				{
					lightmap_vertex_buffer_bucket *bucket = TAG_BLOCK_GET_ELEMENT(&group->geometry_buckets, bucket_index, lightmap_vertex_buffer_bucket);
					long block_size;

					if (build_cache_file_add_geometry_block(scratch, reference->structure_lightmap.index, bucket, sizeof(*bucket), group->geometry_buckets.definition, &bucket->bucket_data, &bucket->block_info, &block_size))
					{
						if (block_size > 0)
						{
							geometry_block_count++;
							geometry_block_size += block_size;
						}
					}
					else
					{
						build_cache_file_printf("failed to add lightmap geometry bucket to cache file.\n");
						success = false;
						break;
					}
				}
			}
		}

		{
			structure_bsp *structure_bsp = (struct structure_bsp *)tag_get(STRUCTURE_BSP_TAG, reference->structure_bsp.index);
			c_decorator_placement_definition *placement = TAG_BLOCK_GET_ELEMENT(&structure_bsp->decorator_placement, 0, c_decorator_placement_definition);
			long block_size;

			for (long cache_block_index = 0; cache_block_index < placement->get_cache_block_count(); cache_block_index++)
			{
				c_decorator_cache_block *cache_block = &placement->get_decorator_cache_block(cache_block_index);

				if (build_cache_file_add_geometry_block(scratch, reference->structure_bsp.index, cache_block, sizeof(*cache_block), placement->get_cache_block_definition(), &cache_block->get_cache_data_block(), &cache_block->get_geometry_block_info(), &block_size))
				{
					if (block_size > 0)
					{
						geometry_block_count++;
						geometry_block_size += block_size;
					}
				}
				else
				{
					build_cache_file_printf("failed to add decorator cache block to cache file for bsp %d\n", structure_bsp_index);
					success = false;
					break;
				}
			}

		}

		{
			structure_bsp *structure_bsp = (struct structure_bsp *)tag_get(STRUCTURE_BSP_TAG, reference->structure_bsp.index);

			if (structure_bsp->water_definitions.count > 0)
			{
				s_water_definition *water = TAG_BLOCK_GET_ELEMENT(&structure_bsp->water_definitions, 0, s_water_definition);
				long block_size;

				if (build_cache_file_add_geometry_block(scratch, reference->structure_bsp.index, water, sizeof(*water), structure_bsp->water_definitions.definition, &water->section, &water->block_info, &block_size))
				{
					if (block_size > 0)
					{
						geometry_block_count++;
						geometry_block_size += block_size;
					}
				}
				else
				{
					build_cache_file_printf("failed to add water to cache file.\n");
					success = false;
				}
			}
		}
	}

	{
		tag_iterator iterator;
		long tag_index;

		tag_iterator_new(&iterator, WEATHER_SYSTEM_DEFINITION_TAG);

		while ((tag_index = tag_iterator_next(&iterator)) != NONE)
		{
			if (uses_shared_tags && DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index) >= FIRST_SHARED_TAG_INSTANCE_INDEX)
			{
				break;
			}

			long block_size;
			c_weather_system *weather_system = (c_weather_system *)tag_get(WEATHER_SYSTEM_DEFINITION_TAG, tag_index);

			if (weather_system->get_particle_system_block()->count > 0)
			{
				c_particle_system_lite *particle_system = TAG_BLOCK_GET_ELEMENT(weather_system->get_particle_system_block(), 0, c_particle_system_lite);

				if (build_cache_file_add_geometry_block(scratch, tag_index, particle_system, sizeof(*particle_system), weather_system->get_particle_system_block()->definition, &particle_system->get_cache_data_block(), &particle_system->get_geometry_block_info(), &block_size))
				{
					if (block_size > 0)
					{
						geometry_block_count++;
						geometry_block_size += block_size;
					}
				}
				else
				{
					build_cache_file_printf("failed to add weather system to cache file\n");
					success = false;
					break;
				}
			}
		}
	}

	{
		tag_iterator iterator;
		long tag_index;

		tag_iterator_new(&iterator, DECORATOR_SET_DEFINITION_TAG);

		while ((tag_index = tag_iterator_next(&iterator)) != NONE)
		{
			if (uses_shared_tags && DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index) >= FIRST_SHARED_TAG_INSTANCE_INDEX)
			{
				break;
			}

			c_decorator_set_definition *decorator_set = c_decorator_set_definition::get_writable(tag_index);
			long block_size;

			if (build_cache_file_add_geometry_block(scratch, tag_index, decorator_set, sizeof(*decorator_set), (*tag_get_root_block(tag_index)).definition, &decorator_set->get_cache_data_block(), &decorator_set->get_geometry_block_info(), &block_size))
			{
				if (block_size > 0)
				{
					geometry_block_count++;
					geometry_block_size += block_size;
				}
			}
			else
			{
				build_cache_file_printf("failed to add decorator set to cache file\n");
				success = false;
				break;
			}
		}
	}

	{
		tag_iterator iterator;
		long tag_index;

		tag_iterator_new(&iterator, PARTICLE_MODEL_DEFINITION_TAG);

		while ((tag_index = tag_iterator_next(&iterator)) != NONE)
		{
			if (uses_shared_tags && DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index) >= FIRST_SHARED_TAG_INSTANCE_INDEX)
			{
				break;
			}

			c_particle_model_definition *particle_model = c_particle_model_definition::get_writable(tag_index);
			long block_size;

			if (build_cache_file_add_geometry_block(scratch, tag_index, particle_model, sizeof(*particle_model), (*tag_get_root_block(tag_index)).definition, &particle_model->get_cache_data_block(), &particle_model->get_geometry_block_info(), &block_size))
			{
				if (block_size > 0)
				{
					geometry_block_count++;
					geometry_block_size += block_size;
				}
			}
			else
			{
				build_cache_file_printf("failed to add particle_model to cache file\n");
				success = false;
				break;
			}
		}
	}

	long gestalt_index = NONE;

	if (!uses_shared_tags)
	{
		s_sound_globals_definition *sound_globals = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), sound_globals, 0, s_sound_globals_definition);

		match_assert(THIS_FILE, 3327, sound_globals);

		if (sound_globals)
		{
			gestalt_index = sound_globals->runtime_gestalt_sound_definition_index;
		}
	}
	else
	{
		gestalt_index = header->custom_sound_gestalt_index;
	}

	if (gestalt_index != NONE)
	{
		s_sound_cache_file_gestalt_definition *gestalt = (s_sound_cache_file_gestalt_definition *)tag_get(SOUND_CACHE_FILE_GESTALT_TAG, gestalt_index);

		for (long extra_info_index = 0; extra_info_index < gestalt->extra_infos.count; extra_info_index++)
		{
			s_cache_file_sound_definition_extra_info *extra_info = TAG_BLOCK_GET_ELEMENT(&gestalt->extra_infos, extra_info_index, s_cache_file_sound_definition_extra_info);
			long block_size;

			if (build_cache_file_add_geometry_block(scratch, gestalt_index, extra_info, sizeof(*extra_info), gestalt->extra_infos.definition, &extra_info->encoded_dialogue_section, &extra_info->block_info, &block_size))
			{
				if (block_size > 0)
				{
					geometry_block_count++;
					geometry_block_size += block_size;
				}
			}
			else
			{
				build_cache_file_printf("failed to add sound encoded dialogue set to cache file\n");
				success = false;
				break;
			}
		}
	}

	build_cache_file_printf("added %d for %3.2fM\n", geometry_block_count, BYTES_TO_MEGABYTES(geometry_block_size));
	end_offset = build_cache_file_get_offset();
	match_assert(THIS_FILE, 3378, end_offset>0);
	match_assert(THIS_FILE, 3379, end_offset>=start_offset);

	if (start_offset == end_offset)
	{
		header->geometry_data_offset = NONE;
		header->geometry_data_size = 0;
	}
	else
	{
		header->geometry_data_offset = start_offset;
		header->geometry_data_size = end_offset - start_offset;
		build_cache_file_printf("marked region at offset %d length %d for fast geometry load\n", header->geometry_data_offset, header->geometry_data_size);
	}

	return success;
}

/* the animations stay in their tags */
static bool build_cache_file_add_animation_blocks(void)
{
	bool success = true;

	return success;
}

static bool build_cache_file_add_bitmap_pixels(void *scratch, bool uses_shared_tags)
{
	bool success = true;
	long bitmap_count = 0;
	long total_size = 0;
	long specific_count[k_texture_size_count] = { 0 };
	long specific_size[k_texture_size_count] = { 0 };
	long tag_index;
	tag_iterator iterator;

	build_cache_file_printf("adding bitmaps...");
	tag_iterator_new(&iterator, BITMAP_GROUP_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE && success)
	{
		if (uses_shared_tags && DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index) >= FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			break;
		}

		long wdp_result;
		bitmap_group *bitmap_group = (struct bitmap_group *)tag_get(BITMAP_GROUP_TAG, tag_index);
		char const *name = tag_get_name(tag_index);

		wdp_result = wdp_set_encoder_options(bitmap_group->wdp_color_compression_quality, bitmap_group->wdp_alpha_compression_quality, bitmap_group->wdp_overlap, bitmap_group->wdp_color_subsampling);

		if (wdp_result < 0)
		{
			build_cache_file_printf("wdp_set_encoder_options failed on %s.\n", name);
			success = false;
			break;
		}

		for (long bitmap_index = 0; bitmap_index < bitmap_group->bitmaps.count; bitmap_index++)
		{
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4029, bitmap_group)->bitmaps, bitmap_index, bitmap_data);
			long bitmap_size = 0;
			long result;

			SET_BIT(bitmap->flags, _bitmap_cached_bit, true);

			if (TEST_BIT(bitmap_group->flags, _bitmap_group_unused_bit))
			{
				SET_BIT(bitmap->flags, _bitmap_unknown13_bit, true);
			}

			result = bitmap_write_to_cache(bitmap, NULL, scratch, BUILD_CACHE_FILE_SCRATCH_SIZE, build_cache_file_add_shared_resource);
			success = success && result != _add_shared_resource_failed;

			if (success)
			{
				long memory_type;

				bitmap->base_address = NULL;
				memory_type = add_resource_result_get_memory_type(_tag_memory_bitmap, result);
				bitmap_count++;
				build_cache_file_printf("\radding bitmaps...%d", bitmap_count);

				for (long texture_size = 0; texture_size < k_texture_size_count; texture_size++)
				{
					long pixels_size = bitmap->pixels_size[texture_size];

					if (pixels_size > 0)
					{
						bitmap_size += pixels_size;
						total_size += pixels_size;
						specific_count[texture_size]++;
						specific_size[texture_size] += pixels_size;
					}
				}

				attribute_tag_memory(tag_index, memory_type, bitmap_size);
			}
			else
			{
				build_cache_file_printf("failed to add bitmap to cache file.\n");
				success = false;
				break;
			}
		}

		if (tag_data_get_address(&bitmap_group->pixel_data))
		{
			match_free(THIS_FILE, 4085, tag_data_get_address(&bitmap_group->pixel_data));
		}

		bitmap_group->pixel_data.offset_from_base_address = NONE;
		bitmap_group->pixel_data.size = 0;
	}

	build_cache_file_printf("\radding bitmaps...added %d for %3.2fM. standard:%ld (%3.2fM) medium:%ld (%3.2fM)\n",
		bitmap_count, BYTES_TO_MEGABYTES(total_size),
		specific_count[_texture_size_standard], BYTES_TO_MEGABYTES(specific_size[_texture_size_standard]),
		specific_count[_texture_size_medium], BYTES_TO_MEGABYTES(specific_size[_texture_size_medium]));

	return success;
}

bool build_cache_file_add_sound_samples(void *scratch, bool uses_shared_tags)
{
	bool success = true;
	long permutation_count = 0;
	long total_size = 0;
	tag_iterator iterator;
	long tag_index;
	s_file_reference file;
	unsigned long error_code = 0;
	bool file_opened = false;

	create_report_file_reference(&file, "sound_tags.txt");
	file_opened = file_create(&file);

	if (file_opened)
	{
		file_opened = file_open(&file, FLAG(_permission_write_bit), &error_code);
	}

	if (!file_opened)
	{
		error(_error_silent, c_string_resource(2598).c_str());
	}

	build_cache_file_printf("adding sounds...");
	tag_iterator_new(&iterator, SOUND_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		if (uses_shared_tags && DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index) >= FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			break;
		}

		sound_definition *sound = (sound_definition *)tag_get(SOUND_DEFINITION_TAG, tag_index);
		char const *name = tag_get_name(tag_index);
		long sound_size = 0;
		long sound_permutation_count = 0;

		if (tag_file_open(SOUND_DEFINITION_TAG, name, NULL, NULL, true, NULL))
		{
			for (short pitch_range_index = 0; pitch_range_index < sound->pitch_ranges.count; pitch_range_index++)
			{
				s_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(sound, pitch_range_index);

				for (short permutation_index = 0; permutation_index < pitch_range->permutations.count; permutation_index++)
				{
					s_sound_permutation *permutation = sound_pitch_range_get_permutation(pitch_range, permutation_index);
					bool added = false;

					for (long chunk_index = 0; chunk_index < permutation->chunks.count; chunk_index++)
					{
						s_sound_permutation_chunk *chunk = sound_permutation_get_chunk(permutation, chunk_index);

						if (tag_file_read(chunk->file_offset, chunk->get_sample_size(), false, scratch))
						{
							long result = build_cache_file_add_shared_resource(NULL, scratch, chunk->get_sample_size(), (long *)&chunk->file_offset);

							if (result != _add_shared_resource_failed)
							{
								long memory_type;

								added = true;
								memory_type = add_resource_result_get_memory_type(_tag_memory_sound, result);

								total_size += chunk->get_sample_size();
								sound_size += cache_file_round_up_read_size(chunk->get_sample_size());
								attribute_tag_memory(tag_index, memory_type, chunk->get_sample_size());
							}
							else
							{
								build_cache_file_printf("failed to add sound to cache file.\n");
								success = false;
							}
						}
						else
						{
							build_cache_file_printf("failed to load sound for adding to cache file.\n");
							success = false;
						}
					}

					if (file_opened && added)
					{
						file_printf(&file, "%s:%s:%s\r\n", name, string_id_get_string_const(pitch_range->name), string_id_get_string_const(permutation->import_name));
					}

					sound_permutation_count++;
					permutation_count++;
					build_cache_file_printf("\radding sounds...%d", permutation_count);
				}
			}
		}
		else
		{
			build_cache_file_printf("failed to load sound tag for adding to cache file.\n");
			success = false;
		}

		sound_class_permutation_counts[sound->class_index] += sound_permutation_count;
		sound_class_sizes[sound->class_index] += sound_size;
	}

	if (file_opened)
	{
		file_close(&file);
	}

	build_cache_file_printf("\radding sounds done (%d sound permutations for %3.2fM)\n", permutation_count, BYTES_TO_MEGABYTES(total_size));

	return success;
}

bool c_language_packer::pack_languages(bool uses_shared_tags)
{
	build_cache_file_printf("...packing languages...\n");

	for (long language = 0; language < k_language_count; language++)
	{
		m_language_packs[language] = new c_language_pack();

		s_string_reference **string_references = m_language_packs[language]->get_string_references_address();
		utf8 **string_data = m_language_packs[language]->get_string_data_address();

		*string_references = (s_string_reference *)new byte[k_language_pack_buffer_size];
		*string_data = (utf8 *)new byte[k_language_pack_buffer_size];

		if (!*string_references || !*string_data)
		{
			error(_error_log, c_string_resource(2602).c_str());

			return false;
		}
	}

	tag_iterator iterator;
	long tag_index;

	tag_iterator_new(&iterator, MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		if (uses_shared_tags && DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index) >= FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			break;
		}

		s_multilingual_unicode_string_list_group_header *list = (s_multilingual_unicode_string_list_group_header *)tag_get(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_index);

		for (long li = 0; li < k_language_count; li++)
		{
			list->language_pack_offsets[li].start_index = (short)m_language_packs[li]->get_num_of_strings();
		}

		for (long string_index = 0; string_index < list->string_references.count; string_index++)
		{
			s_multilingual_unicode_string_reference *reference = &((s_multilingual_unicode_string_reference *)tag_block_get_address(&list->string_references))[string_index];

			for (long li = 0; li < k_language_count; li++)
			{
				long offset = reference->offsets[li];

				if (offset >= 0 && offset < list->text_data.size)
				{
					utf8 const *string = (utf8 const *)((byte *)tag_data_get_address(&list->text_data) + offset);

					m_language_packs[li]->add_string(reference->id, string);
					match_assert(THIS_FILE, 6067, m_language_packs[li]->get_num_of_strings() < k_max_strings_per_language);
				}
			}
		}

		for (long li = 0; li < k_language_count; li++)
		{
			list->language_pack_offsets[li].string_count = (short)(m_language_packs[li]->get_num_of_strings() - list->language_pack_offsets[li].start_index);
		}

		tag_block_resize(&list->string_references, 0);
		tag_data_resize(&list->text_data, 0);
	}

	return true;
}

/* A multiplayer scenario has a table of its own for the language packs: the globals are in the shared map. */
void c_language_packer::write_language_packs(s_cache_file_header *header, bool uses_shared_tags)
{
	bool success;
	c_language_pack packs[k_language_count];

	build_cache_file_printf("...writing language packs to cache...\n");

	for (long language = 0; language < k_language_count; language++)
	{
		if (m_language_packs[language] && m_language_packs[language]->get_string_data() && m_language_packs[language]->get_string_references())
		{
			long string_ref_offset = 0;

			success = build_cache_file_add_resource(m_language_packs[language]->get_string_references(), m_language_packs[language]->get_num_of_strings() * sizeof(s_string_reference), &string_ref_offset);

			if (!success)
			{
				error(_error_log, c_string_resource(2603).c_str());
				return;
			}

			if (get_own_shared_resource_database_type() == _shared_resource_database_type_multiplayer)
			{
				string_ref_offset = cache_file_offset_set_shared_type(string_ref_offset, _shared_resource_database_type_multiplayer);
			}

			m_language_packs[language]->set_string_reference_cache_offset(string_ref_offset);

			s_string_reference **string_references = m_language_packs[language]->get_string_references_address();

			delete [] *string_references;
			*string_references = NULL;

			long string_data_offset = 0;

			success = build_cache_file_add_resource(m_language_packs[language]->get_string_data(), m_language_packs[language]->get_string_data_size(), &string_data_offset);

			if (!success)
			{
				error(_error_log, c_string_resource(2603).c_str());
				return;
			}

			if (get_own_shared_resource_database_type() == _shared_resource_database_type_multiplayer)
			{
				string_data_offset = cache_file_offset_set_shared_type(string_data_offset, _shared_resource_database_type_multiplayer);
			}

			m_language_packs[language]->set_string_data_cache_offset(string_data_offset);

			utf8 **string_data = m_language_packs[language]->get_string_data_address();

			delete [] *string_data;
			*string_data = NULL;

			build_cache_file_printf("%s: #of strings: %ld string data size: %ld\n", get_language_display_name((e_language)language),
				m_language_packs[language]->get_num_of_strings(), m_language_packs[language]->get_string_data_size());

			if (!uses_shared_tags)
			{
				s_game_globals *game_globals = scenario_get_game_globals();

				game_globals->language_packs[language] = *m_language_packs[language];
			}
		}

		if (uses_shared_tags)
		{
			packs[language] = *m_language_packs[language];
		}

		delete m_language_packs[language];
		m_language_packs[language] = NULL;
	}

	if (uses_shared_tags)
	{
		success = build_cache_file_add_resource(packs, sizeof(packs), &header->language_packs_offset);

		if (!success)
		{
			error(_error_log, c_string_resource(2603).c_str());
			return;
		}

		header->language_packs_size = sizeof(packs);
	}
	else
	{
		header->language_packs_offset = NONE;
		header->language_packs_size = 0;
	}
}

static unsigned long tag_data_xor(tag_data const *data, unsigned long checksum)
{
	unsigned long truncated_size = data->size & ~MASK(2);
	unsigned long count;
	unsigned long const *values;

	match_assert(THIS_FILE, 6202, (int)truncated_size == data->size);
	count = truncated_size / sizeof(unsigned long);
	values = (unsigned long const *)tag_data_get_pointer(data, 0, truncated_size);

	for (unsigned long index = 0; index < count; index++)
	{
		checksum ^= values[index];
	}

	return checksum;
}

/* Over the MOPP codes of the tags that are not in the shared map. */
static unsigned long build_cache_file_structure_checksum(void)
{
	unsigned long checksum = 0;
	tag_iterator iterator;
	long tag_index;

	tag_iterator_new(&iterator, STRUCTURE_BSP_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		long absolute_tag_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);

		if (absolute_tag_index >= FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			continue;
		}

		structure_bsp *bsp = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);

		checksum = tag_data_xor(&bsp->structure_physics.mopp_code, checksum);
		checksum = tag_data_xor(&bsp->structure_physics.breakable_surface_mopp_code, checksum);

		for (long cluster_index = 0; cluster_index < bsp->clusters.count; cluster_index++)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6245, bsp)->clusters, cluster_index, structure_cluster);

			checksum = tag_data_xor(&cluster->collision_mopp_code, checksum);

			if (cluster->cluster_data.count)
			{
				structure_cluster_data const *cluster_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6251, cluster)->cluster_data, 0, structure_cluster_data);

				if (cluster_data)
				{
					checksum = tag_data_xor(&cluster_data->section.visibility_mopp_code, checksum);
				}
			}
		}
	}

	tag_iterator_new(&iterator, PHYSICS_MODEL_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		long absolute_tag_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);

		if (absolute_tag_index >= FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			continue;
		}

		s_physics_model_definition const *physics_model = (s_physics_model_definition const *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, tag_index);

		checksum = tag_data_xor(&physics_model->mopp_codes, checksum);
	}

	tag_iterator_new(&iterator, COLLISION_MODEL_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		long absolute_tag_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);

		if (absolute_tag_index >= FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			continue;
		}

		collision_model_definition const *collision_model = (collision_model_definition const *)tag_get(COLLISION_MODEL_DEFINITION_TAG, tag_index);

		for (long region_index = 0; region_index < collision_model->regions.count; region_index++)
		{
			collision_model_region const *region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, region_index, collision_model_region);

			for (long permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
			{
				collision_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, collision_model_permutation);

				for (long physics_index = 0; physics_index < permutation->bsp_physics.count; physics_index++)
				{
					s_collision_bsp_physics_definition const *physics = TAG_BLOCK_GET_ELEMENT(&permutation->bsp_physics, physics_index, s_collision_bsp_physics_definition);

					checksum = tag_data_xor(&physics->mopp_code_data, checksum);
				}
			}
		}
	}

	tag_iterator_new(&iterator, RENDER_MODEL_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		long absolute_tag_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);

		if (absolute_tag_index >= FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			continue;
		}

		render_model_definition const *render_model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, tag_index);

		for (long section_index = 0; section_index < render_model->sections.count; section_index++)
		{
			render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

			for (long section_data_index = 0; section_data_index < section->section_data.count; section_data_index++)
			{
				render_model_section_data const *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, section_data_index, render_model_section_data);

				checksum = tag_data_xor(&section_data->section.visibility_mopp_code, checksum);
			}
		}
	}

	tag_iterator_new(&iterator, STRUCTURE_LIGHTMAP_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		long absolute_tag_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);

		if (absolute_tag_index >= FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			continue;
		}

		structure_lightmap const *lightmap = (structure_lightmap const *)tag_get(STRUCTURE_LIGHTMAP_TAG, tag_index);

		for (long group_index = 0; group_index < lightmap->groups.count; group_index++)
		{
			structure_lightmap_group const *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, group_index, structure_lightmap_group);

			for (long cluster_index = 0; cluster_index < group->clusters.count; cluster_index++)
			{
				lightmap_geometry_section const *cluster = TAG_BLOCK_GET_ELEMENT(&group->clusters, cluster_index, lightmap_geometry_section);

				for (long section_data_index = 0; section_data_index < cluster->section_data.count; section_data_index++)
				{
					geometry_section const *section_data = TAG_BLOCK_GET_ELEMENT(&cluster->section_data, section_data_index, geometry_section);

					checksum = tag_data_xor(&section_data->visibility_mopp_code, checksum);
				}
			}

			for (long poop_definition_index = 0; poop_definition_index < group->poop_definitions.count; poop_definition_index++)
			{
				lightmap_geometry_section const *poop_definition = TAG_BLOCK_GET_ELEMENT(&group->poop_definitions, poop_definition_index, lightmap_geometry_section);

				for (long section_data_index = 0; section_data_index < poop_definition->section_data.count; section_data_index++)
				{
					geometry_section const *section_data = TAG_BLOCK_GET_ELEMENT(&poop_definition->section_data, section_data_index, geometry_section);

					checksum = tag_data_xor(&section_data->visibility_mopp_code, checksum);
				}
			}
		}
	}

	return checksum;
}

void build_cache_file_for_scenario(char **arguments)
{
	build_cache_file(arguments[0], 0, _runtime_platform_not_xbox);
}

void build_cache_file_for_scenario(wchar_t **arguments)
{
	char argv_char[260];

	if (!WideCharToMultiByte(CP_UTF8, 0, arguments[0], -1, argv_char, sizeof(argv_char), NULL, NULL))
	{
		match_vassert(THIS_FILE, 361, false, "false");
	}

	build_cache_file(argv_char, 0, _runtime_platform_not_xbox);
}

void build_cache_file_for_scenario_and_sync(char **arguments)
{
	match_vassert(THIS_FILE, 371, false, "build and sync with Xbox not supported on PC version");
}

void build_cache_file_for_scenario_and_run(char **arguments)
{
	match_vassert(THIS_FILE, 377, false, "build and run on Xbox not supported on PC version");
}

void build_cache_file_language_version(char **arguments)
{
	char const *language_string = arguments[0];
	char const *minor_version_string = arguments[1];
	char const *scenario_name = arguments[2];
	long minor_version = atoi(minor_version_string);
	wchar_t language_string_wide[260];

	if (!MultiByteToWideChar(CP_UTF8, 0, language_string, -1, language_string_wide, NUMBEROF(language_string_wide)))
	{
		match_vassert(THIS_FILE, 411, false, "false");
	}

	if (runtime_platform_set_language_by_name(language_string_wide))
	{
		build_cache_file(scenario_name, minor_version, _runtime_platform_not_xbox);
	}
	else
	{
		error(_error_silent, c_string_resource(2575).c_str(), c_string_converter(language_string).get_wide());
	}
}

void build_cache_file_language(char **arguments)
{
	char const *language_string = arguments[0];
	char const *scenario_name = arguments[1];
	wchar_t language_string_wide[260];

	if (!MultiByteToWideChar(CP_UTF8, 0, language_string, -1, language_string_wide, NUMBEROF(language_string_wide)))
	{
		match_vassert(THIS_FILE, 439, false, "false");
	}

	if (runtime_platform_set_language_by_name(language_string_wide))
	{
		build_cache_file(scenario_name, 0, _runtime_platform_not_xbox);
	}
	else
	{
		error(_error_silent, c_string_resource(2575).c_str(), c_string_converter(language_string).get_wide());
	}
}
