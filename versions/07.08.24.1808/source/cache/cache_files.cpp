/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "main/main_time.h" /* only for the number of its declarations: it decides the registers in some functions */
#endif

/* first: the winsock2.h in it does not like a windows.h before it */
#include "cseries/system_headers.h"

#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"
#include "cache/cache_file_dynamic.h"
#include "cache/cache_file_verification.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/geometry_cache.h"
#include "cache/physical_memory_map.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "decorators/decorators.h"
#include "game/game_globals.h"
#include "hs/hs.h"
#include "main/game_preferences.h"
#include "math/real_math.h"
#include "networking/network_event.h"
#include "networking/online/online_cheater.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "sound/sound_cache_file_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "..\\cache\\cache_files.cpp"

enum
{
	k_cache_file_structure_bsp_header_signature = 'sbsp',

	k_cache_file_shared_type_first_bit = 30,
	k_cache_file_shared_type_mask = 0xC0000000,

	k_estimated_dvd_megabytes_per_second = 4,
	k_milliseconds_per_second = 1000
};

static bool const k_tracked_build = true;

/* ---------- macros */

/* __fallthrough of sal.h: an empty loop in 2007, nothing in the header of Visual C++ 2005 */
#define fall_through do {} while (0)

/* ---------- types */

struct s_cache_file_structure_bsp_header
{
	long total_size;
	void *structure_bsp;
	void *structure_lightmap;
	unsigned long signature;
};

/* ---------- prototypes */

static unsigned long cache_file_offset_get_bits(unsigned long offset);
static unsigned long cache_file_offset_set_bits(unsigned long offset, unsigned long bits);
#ifndef TAG_BUILD
bool cache_file_load_tags(char const *name);
static bool cache_file_load_shared_tags(cache_file_tags_header *shared_tags_header, long maximum_size);
static cache_file_tag_instance *cache_file_tag_instance_try_and_get_unsafe(long tag_index);
static s_cache_file_tag_group const *cache_files_find_tag_group(unsigned long group_tag);
static long compare_cache_file_tag_groups(void const *key_val, void const *element, void const *compare_data);
#endif

/* ---------- globals */

char const *k_multiplayer_shared_scenario_tag = "scenarios\\shared\\shared\\shared";
char const *k_single_player_shared_scenario_tag = "scenarios\\shared\\shared\\single_player_shared";
char const *k_main_menu_scenario_tag = "scenarios\\ui\\mainmenu\\mainmenu";
char const *k_introduction_scenario_tag = "scenarios\\solo\\00a_introduction\\00a_introduction";
wchar_t const *k_cache_file_extension = L".map";

#ifndef TAG_BUILD
void *global_tag_cache_base_address;                 /* nothing reads it; the name is a guess */
cache_file_tag_instance *global_tag_instances;
s_cache_file_memory_globals g_cache_file_memory_globals;
#endif

/* ---------- code */

/* No tool calls this one: the name is a guess. */
void *cache_file_tag_instance_get_base_address(cache_file_tag_instance const *tag_instance)
{
	match_assert(THIS_FILE, 67, tag_instance);

	return tag_address_from_offset(tag_instance->offset_from_base_address);
}

e_shared_resource_database_type cache_file_offset_get_shared_type(long offset)
{
	e_shared_resource_database_type result = _shared_resource_database_type_none;
	unsigned long bits = cache_file_offset_get_bits(offset);

	switch (bits)
	{
	case 0:
		result = _shared_resource_database_type_none;
		break;
	case 1:
		result = _shared_resource_database_type_ui;
		break;
	case 2:
		result = _shared_resource_database_type_multiplayer;
		break;
	case 3:
		result = _shared_resource_database_type_single_player;
		break;
	default:
		match_assert(THIS_FILE, 113, 0);
	}

	return result;
}

static unsigned long cache_file_offset_get_bits(unsigned long offset)
{
	unsigned long bits = (offset & k_cache_file_shared_type_mask) >> k_cache_file_shared_type_first_bit;

	match_assert(THIS_FILE, 76, (bits >= 0) && (bits < 4));

	return bits;
}

long cache_file_offset_set_shared_type(long offset, e_shared_resource_database_type type)
{
	unsigned long bits = 0;
	long result;

	switch (type)
	{
	case _shared_resource_database_type_none:
		bits = 0;
		break;
	case _shared_resource_database_type_ui:
		bits = 1;
		break;
	case _shared_resource_database_type_multiplayer:
		bits = 2;
		break;
	case _shared_resource_database_type_single_player:
		bits = 3;
		break;
	default:
		match_assert(THIS_FILE, 141, 0);
	}

	result = cache_file_offset_set_bits(offset, bits);

	return result;
}

static unsigned long cache_file_offset_set_bits(unsigned long offset, unsigned long bits)
{
	unsigned long result;

	match_assert(THIS_FILE, 85, (bits >= 0) && (bits < 4));

	result = (offset & ~k_cache_file_shared_type_mask) | (bits << k_cache_file_shared_type_first_bit);

	return result;
}

long cache_file_offset_make_not_shared(long offset)
{
	long result = cache_file_offset_set_shared_type(offset, _shared_resource_database_type_none);

	return result;
}

wchar_t const *cache_files_map_directory(void)
{
#ifdef TAG_BUILD
	static wchar_t map_directory[MAX_PATH];

	swprintf_s(map_directory, NUMBEROF(map_directory), L"%s\\maps\\", architect_root_directory());
#else
	static wchar_t const *map_directory;

	map_directory = L"maps\\";
#endif

	return map_directory;
}

void cache_file_get_path(wchar_t const *scenario_name, wchar_t *cache_file_path, long cache_file_path_size)
{
	csnzprintf(cache_file_path, cache_file_path_size, L"%s%s%s", cache_files_map_directory(), scenario_name, k_cache_file_extension);
}

bool cache_file_header_verify(s_cache_file_header *header, char const *name, bool fatal)
{
	bool success = false;
	char const *failure_reason = "";
	s_file_last_modification_date current_date;

	get_current_file_time(&current_date);

	if (header->header_signature != k_cache_file_header_signature || header->footer_signature != k_cache_file_footer_signature)
	{
		failure_reason = "does not have valid signatures";
	}
	else if (header->size < 0)
	{
		failure_reason = "had a size out of range for any cache file";
	}
	else if (header->scenario_type < 0 || header->scenario_type >= k_scenario_type_count)
	{
		failure_reason = "had an invalid scenario type";
	}
	else if (csstrnlen(header->name, 32) >= 32)
	{
		failure_reason = "had a corrupt name";
	}
	else if (header->version != k_cache_file_version)
	{
		failure_reason = "is an old version";
	}
	else
	{
		success = true;
	}

	if (!success)
	{
#ifdef TAG_BUILD
		error(_error_log, c_string_resource(2546).c_str(), c_string_converter(name).get_wide(), c_string_converter(failure_reason).get_wide());
#else
		error(_error_log, "the cache file '%s' %s", name, failure_reason);
#endif
	}

	if (fatal)
	{
		match_vassert(THIS_FILE, 244, success, "cache_file_header_verify() fatally failed");
	}

	return success;
}

bool cache_file_header_verify_and_version(s_cache_file_header *header, char const *name, bool ignore_version, bool fatal)
{
	bool header_success = cache_file_header_verify(header, name, false);
	bool success = false;
	bool report_version = false;

	if (!header_success)
	{
	}
	else if (csstrnlen(header->build_number, 32) >= 32)
	{
	}
	else if (k_tracked_build && !shell_build_string_is_compatible(header->build_number))
	{
		if (ignore_version)
		{
			report_version = false;
		}
		else
		{
			report_version = true;
		}
	}
	else
	{
		success = true;
	}

	if (report_version)
	{
#ifdef TAG_BUILD
		error(_error_log, c_string_resource(2547).c_str(), c_string_converter(header->name.get_string()).get_wide(), c_string_converter(header->build_number.get_string()).get_wide());
#else
		error(_error_log, "the cache file '%s' belongs to an incompatible build (%s)", header->name.get_string(), header->build_number.get_string());
#endif
	}

	if (fatal)
	{
		match_vassert(THIS_FILE, 303, success, "cache_file_header_verify() fatally failed");
	}

	return success;
}

bool cache_file_tag_group_is_read_only(unsigned long group_tag)
{
	return group_tag != STRUCTURE_BSP_TAG &&
		group_tag != STRUCTURE_LIGHTMAP_TAG &&
		group_tag != BITMAP_GROUP_TAG &&
		group_tag != SOUND_DEFINITION_TAG &&
		group_tag != RENDER_MODEL_DEFINITION_TAG &&
		group_tag != PHYSICS_MODEL_DEFINITION_TAG &&
		group_tag != BIPED_DEFINITION_TAG &&
		group_tag != VEHICLE_DEFINITION_TAG &&
		group_tag != CREATURE_DEFINITION_TAG &&
		group_tag != COLLISION_MODEL_DEFINITION_TAG &&
		group_tag != DECORATOR_SET_DEFINITION_TAG &&
		group_tag != DECORATORS_DEFINITION_TAG &&
		group_tag != PARTICLE_MODEL_DEFINITION_TAG &&
		group_tag != SOUND_CACHE_FILE_GESTALT_TAG &&
		group_tag != MODEL_ANIMATION_GRAPH_TAG &&
		group_tag != WEATHER_SYSTEM_DEFINITION_TAG;
}

#ifndef TAG_BUILD
s_cache_file_header const *cache_files_get_header(void)
{
	match_assert(THIS_FILE, 362, g_cache_file_memory_globals.header.header_signature == k_cache_file_header_signature);
	match_assert(THIS_FILE, 363, g_cache_file_memory_globals.header.version == k_cache_file_version);
	match_assert(THIS_FILE, 364, g_cache_file_memory_globals.header.footer_signature == k_cache_file_footer_signature);

	return &g_cache_file_memory_globals.header;
}

long cache_files_get_total_tags_size(void)
{
	return g_cache_file_memory_globals.tags_loaded ? cache_files_get_header()->total_tags_size : 0;
}

static bool cache_file_load_shared_tags(cache_file_tags_header *shared_tags_header, long maximum_size)
{
	bool success = false;
	s_cache_file_header header;

	if (!shared_cache_file_blocking_read(_shared_resource_database_type_multiplayer, NONE, 0, sizeof(header), &header, false))
	{
		error(_error_log, "failed to read the shared cache file header");
	}
	else
	{
		long tag_data_read_size = cache_file_round_up_read_size(header.total_tags_size);

		if (tag_data_read_size > maximum_size)
		{
			error(_error_log, "shared tag area too small, i guess you won't be enjoying this multiplayer map");
		}
		else if (!shared_cache_file_blocking_read(_shared_resource_database_type_multiplayer, NONE, header.tags_offset,
			cache_file_round_up_read_size(header.tags_header_size), shared_tags_header, false))
		{
			error(_error_log, "failed to read shared tag instance header and index");
		}
		else if (shared_tags_header->tag_count < FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			error(_error_log, "oh no!!! shared tags are missing!! YOU SHALL NOT PLAY!!!");
		}
		else if (!shared_cache_file_blocking_read(_shared_resource_database_type_multiplayer, NONE, header.tags_header_size + header.tags_offset,
			cache_file_round_up_read_size(header.tag_data_size), offset_pointer(shared_tags_header, tag_data_read_size - header.tag_data_size), false))
		{
			error(_error_log, "failed to read shared tag data");
		}
		else
		{
			long i;

			shared_tags_header->tag_groups = (s_cache_file_tag_group *)(shared_tags_header + 1);
			shared_tags_header->tag_instances = (cache_file_tag_instance *)&shared_tags_header->tag_groups[shared_tags_header->tag_group_count];

			if (g_cache_file_memory_globals.tags_header->tag_count >= FIRST_SHARED_TAG_INSTANCE_INDEX)
			{
				for (i = FIRST_SHARED_TAG_INSTANCE_INDEX; i < g_cache_file_memory_globals.tags_header->tag_count; i++)
				{
					if (g_cache_file_memory_globals.tags_header->tag_instances[i].tag_index != NONE)
					{
						long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(g_cache_file_memory_globals.tags_header->tag_instances[i].tag_index);

						match_assert(THIS_FILE, 466, absolute_index==i);
						match_assert(THIS_FILE, 467, absolute_index>=FIRST_SHARED_TAG_INSTANCE_INDEX);

						g_cache_file_memory_globals.tags_header->tag_instances[i].offset_from_base_address = shared_tags_header->tag_instances[absolute_index].offset_from_base_address;
						g_cache_file_memory_globals.tags_header->tag_instances[i].size = shared_tags_header->tag_instances[absolute_index].size;
					}
				}
			}

			success = true;
		}
	}

	return success;
}

bool cache_file_load_tags(char const *name)
{
	s_cache_file_header &header = g_cache_file_memory_globals.header;
	void *&base = g_cache_file_memory_globals.tag_cache_base_address;
	long &tag_virtual_base_address = g_cache_file_memory_globals.header.tag_virtual_base_address;
	long tag_index = NONE;
	bool success = cache_file_header_verify_and_version(&g_cache_file_memory_globals.header, name, g_cache_file_memory_globals.custom_map, false);

	if (success)
	{
		g_cache_file_memory_globals.header.total_tags_size = cache_file_round_up_read_size(g_cache_file_memory_globals.header.total_tags_size);
		base = _physical_memory_malloc(_memory_stage_level_initialize, "tag cache",
			tag_virtual_base_address + g_cache_file_memory_globals.header.total_tags_size, FLAG(_physical_memory_fixed_address_bit), THIS_FILE, 505);
		success = base != NULL;

		if (success)
		{
			csmemset(base, 0, g_cache_file_memory_globals.header.total_tags_size + tag_virtual_base_address);
			tag_address_set_base(base, tag_virtual_base_address + g_cache_file_memory_globals.header.total_tags_size);

			success = cache_file_blocking_read(NONE, header.tags_offset,
				cache_file_round_up_read_size(g_cache_file_memory_globals.header.tags_header_size),
				offset_pointer(base, tag_virtual_base_address));

			if (!success)
			{
				global_preferences_invalidate_maps();
				error(_error_log, "failed to read the tags header, instances, and names section");

				NETWORK_EVENT(_network_event_level_error, ("failed to read the tags header, instances, and names section [%s]", name));
			}
		}
		else
		{
			error(_error_log, "failed to allocate the physical memory for the tags");
		}
	}

	if (success)
	{
		success = cache_file_blocking_read(NONE,
			header.tags_offset + g_cache_file_memory_globals.header.tags_header_size,
			cache_file_round_up_read_size(g_cache_file_memory_globals.header.tag_data_size),
			offset_pointer(base,
				tag_virtual_base_address + g_cache_file_memory_globals.header.total_tags_size - g_cache_file_memory_globals.header.tag_data_size));

		if (!success)
		{
			global_preferences_invalidate_maps();
			error(_error_log, "failed to read the tag data section");

			NETWORK_EVENT(_network_event_level_error, ("failed to read the tag data section [%s]", name));
		}
	}

	if (success)
	{
		cache_file_tags_header *tags_header = (cache_file_tags_header *)offset_pointer(g_cache_file_memory_globals.tag_cache_base_address, g_cache_file_memory_globals.header.tag_virtual_base_address);

		success = success && tags_header->tag_instances != NULL;
		success = success && tags_header->tag_count > 0;
		success = success && tags_header->signature == k_cache_file_tags_header_signature;

		if (success)
		{
			g_cache_file_memory_globals.tags_header = tags_header;
		}
		else
		{
			global_preferences_invalidate_maps();
			error(_error_log, "tag header is invalid");

			NETWORK_EVENT(_network_event_level_error, ("tag header is invalid [%s]", name));
		}
	}

	if (success)
	{
		success = string_id_load_strings(&g_cache_file_memory_globals.header);

		if (!success)
		{
			NETWORK_EVENT(_network_event_level_error, ("failed to load the string ids [%s]", name));
		}
	}

	if (success)
	{
		long aligned_tag_name_read_size = cache_file_round_up_read_size(g_cache_file_memory_globals.header.debug_tag_name_data_size);

		match_assert(THIS_FILE, 602, aligned_tag_name_read_size<=sizeof(g_cache_file_memory_globals.debug_tag_name_buffer));

		success = cache_file_blocking_read(NONE, g_cache_file_memory_globals.header.debug_tag_name_data_offset,
			aligned_tag_name_read_size, g_cache_file_memory_globals.debug_tag_name_buffer);
	}

	if (success)
	{
		long aligned_tag_name_offset_read_size = cache_file_round_up_read_size(g_cache_file_memory_globals.header.debug_tag_name_count * sizeof(long));

		match_assert(THIS_FILE, 611, aligned_tag_name_offset_read_size<=sizeof(g_cache_file_memory_globals.debug_tag_name_offsets));

		success = cache_file_blocking_read(NONE, g_cache_file_memory_globals.header.debug_tag_name_index_offset,
			aligned_tag_name_offset_read_size, g_cache_file_memory_globals.debug_tag_name_offsets);
	}

	if (success)
	{
		g_cache_file_memory_globals.tags_header->tag_groups = (s_cache_file_tag_group *)(g_cache_file_memory_globals.tags_header + 1);
		g_cache_file_memory_globals.tags_header->tag_instances = (cache_file_tag_instance *)((s_cache_file_tag_group *)(g_cache_file_memory_globals.tags_header + 1) + g_cache_file_memory_globals.tags_header->tag_group_count);

		global_tag_instances = g_cache_file_memory_globals.tags_header->tag_instances;
		global_tag_cache_base_address = g_cache_file_memory_globals.tag_cache_base_address;

		if (g_cache_file_memory_globals.tags_header->tag_count >= FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			/* the tags of the shared map go in front of those of this one */
			if (!cache_file_load_shared_tags((cache_file_tags_header *)g_cache_file_memory_globals.tag_cache_base_address, g_cache_file_memory_globals.header.tag_virtual_base_address))
			{
				error(_error_log, "failed to load shared tag instances");
				success = false;
			}
		}

		g_cache_file_memory_globals.tags_loaded = true;
		tag_index = g_cache_file_memory_globals.tags_header->scenario_tag_index;
	}
	else
	{
		error(_error_log, "cache file header is invalid");
	}

	if (!success)
	{
		error(_error_log, "failed to load tags for cache file");

		if (g_cache_file_memory_globals.tag_cache_base_address != NULL)
		{
			match_physical_memory_free(THIS_FILE, 657, g_cache_file_memory_globals.tag_cache_base_address);
			g_cache_file_memory_globals.tag_cache_base_address = NULL;
		}

		cache_file_close();

		match_assert(THIS_FILE, 663, tag_index == NONE);
	}

	global_scenario_index = tag_index;

	if (global_scenario_index != NONE)
	{
		global_scenario = (scenario *)tag_get(SCENARIO_GROUP_TAG, global_scenario_index);
		global_game_globals = (s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, g_cache_file_memory_globals.tags_header->game_globals_tag_index);
		cache_file_sound_definitions_initialize_for_new_map();
		success = true;
	}

	return success;
}

/* path is the s_map_id of the map here. */
bool scenario_tags_load_custom(wchar_t const *path, long attempt, bool *done)
{
	bool success;
	char name[] = "Custom Map";

	g_cache_file_memory_globals.custom_map = true;

	success = cache_file_open_secure((s_map_id const *)path, &g_cache_file_memory_globals.header, attempt, done);

	if (success && *done)
	{
		success = cache_file_load_tags(name);
	}

	return success;
}

bool scenario_tags_load(char const *name, long attempt, bool *done)
{
	bool success = true;

	if (attempt == 0)
	{
		s_cache_file_scenario_verify_failure failure;

		g_cache_file_memory_globals.custom_map = false;

		if (!cache_file_scenario_verify_name(name, &failure))
		{
			error(_error_silent, "scenario %s is not in the list of safe scenarios to load", name);
			online_cheater_caught(failure.type, failure.reason);
			success = false;
		}
	}

	success = success && cache_file_open(name, &g_cache_file_memory_globals.header, attempt, done);

	if (*done)
	{
		success = success && cache_file_load_tags(name);
	}

	return success;
}

void scenario_tags_unload(void)
{
	cache_file_close();

	g_cache_file_memory_globals.tags_loaded = false;
	global_tag_instances = NULL;
	global_tag_cache_base_address = NULL;

	cache_file_sound_definitions_dispose_from_old_map();

	match_physical_memory_free(THIS_FILE, 746, g_cache_file_memory_globals.tag_cache_base_address);
	g_cache_file_memory_globals.tag_cache_base_address = NULL;

	csmemset(&g_cache_file_memory_globals.header, 0, sizeof(g_cache_file_memory_globals.header));
	g_cache_file_memory_globals.tags_header = NULL;
	g_cache_file_memory_globals.structure_bsp_header = NULL;
}

/* the structure bsps are tags like all others now */
bool scenario_structure_bsp_load(short structure_bsp_index, scenario_structure_bsp_reference *reference, bool precache_geometry)
{
	g_cache_file_memory_globals.structure_bsp_header = NULL;

	if (precache_geometry)
	{
		geometry_cache_load_structure_bsp(structure_bsp_index, reference);
	}

	return true;
}

void scenario_structure_bsp_unload(short structure_bsp_index, scenario_structure_bsp_reference *reference)
{
	g_geometry_cache_flushing = false;
	g_cache_file_memory_globals.structure_bsp_header = NULL;
}

bool tag_files_open(void)
{
	bool success = cache_files_initialize();

	if (success)
	{
		dynamic_cache_file_initialize();
	}

	return success;
}

void tag_files_close(void)
{
	dynamic_cache_file_dispose();
	cache_files_dispose();
}

#ifdef DEBUG
void *tag_get(unsigned long expected_group_tag, long tag_index)
{
	cache_file_tag_instance *tag_instance = cache_file_tag_instance_get(tag_index);
	s_cache_file_tag_group const *group = cache_files_find_tag_group(tag_instance->group_tag);

	match_assert(THIS_FILE, 885, group);

	if (group->group_tag != expected_group_tag &&
		group->parent_group_tags[0] != expected_group_tag &&
		group->parent_group_tags[1] != expected_group_tag)
	{
		char expected_group_string[16];
		char group_string[16];

		match_vassert(THIS_FILE, 894, false, csnzprintf(temporary, sizeof(temporary),
			"expected tag group '%s' but got '%s' for %08x",
			tag_to_string(expected_group_tag, expected_group_string),
			tag_to_string(tag_instance->group_tag, group_string),
			tag_index));
	}

	match_vassert(THIS_FILE, 898, tag_address_from_offset(tag_instance->offset_from_base_address), "can't call tag_get() on a cache file tag with a NULL base address");

	return cache_file_tag_instance_get_base_address(tag_instance);
}
#endif

void *tag_try_and_get_unsafe(unsigned long expected_group_tag, long tag_index)
{
	cache_file_tag_instance *tag_instance = cache_file_tag_instance_try_and_get_unsafe(tag_index);
	void *base_address = NULL;

	if (tag_instance)
	{
		s_cache_file_tag_group const *group = cache_files_find_tag_group(tag_instance->group_tag);

		match_assert(THIS_FILE, 914, group);

		if (group &&
			(group->group_tag == expected_group_tag ||
			group->parent_group_tags[0] == expected_group_tag ||
			group->parent_group_tags[1] == expected_group_tag))
		{
			base_address = cache_file_tag_instance_get_base_address(tag_instance);
		}
	}

	return base_address;
}

char const *tag_get_name(long tag_index)
{
	long tag_name_index;
	long tag_name_offset;

	match_assert(THIS_FILE, 932, g_cache_file_memory_globals.tags_loaded);

	tag_name_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);
	match_assert(THIS_FILE, 936, _tmpl_IN_RANGE<long>(tag_name_index, 0, g_cache_file_memory_globals.header.debug_tag_name_count-1));

	tag_name_offset = g_cache_file_memory_globals.debug_tag_name_offsets[tag_name_index];
	match_assert(THIS_FILE, 939, _tmpl_IN_RANGE<long>(tag_name_offset, 0, (long)NUMBEROF(g_cache_file_memory_globals.debug_tag_name_buffer)-1));

	return &g_cache_file_memory_globals.debug_tag_name_buffer[tag_name_offset];
}

char const *tag_get_name_safe(long tag_index)
{
	long tag_name_index;
	long tag_name_offset;

	match_assert(THIS_FILE, 947, g_cache_file_memory_globals.tags_loaded);

	tag_name_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);
	if (!IN_RANGE(tag_name_index, 0, g_cache_file_memory_globals.header.debug_tag_name_count - 1))
	{
		return NULL;
	}

	tag_name_offset = g_cache_file_memory_globals.debug_tag_name_offsets[tag_name_index];
	if (!IN_RANGE(tag_name_offset, 0, (long)NUMBEROF(g_cache_file_memory_globals.debug_tag_name_buffer) - 1))
	{
		return NULL;
	}

	return &g_cache_file_memory_globals.debug_tag_name_buffer[tag_name_offset];
}

unsigned long tag_groups_checksum(void)
{
	match_assert(THIS_FILE, 967, g_cache_file_memory_globals.tags_loaded);

	return g_cache_file_memory_globals.tags_header->tags_checksum;
}

unsigned long cache_files_get_checksum(void)
{
	return g_cache_file_memory_globals.header.checksum;
}

long tag_loaded(unsigned long group_tag, char const *name)
{
	long tag_index = NONE;

	if (g_cache_file_memory_globals.tags_loaded)
	{
		short absolute_index;

		match_assert(THIS_FILE, 987, global_tag_instances);

		for (absolute_index = 0; absolute_index < g_cache_file_memory_globals.tags_header->tag_count; absolute_index++)
		{
			if (group_tag == global_tag_instances[absolute_index].group_tag &&
				stricmp(name, tag_get_name(global_tag_instances[absolute_index].tag_index)) == 0)
			{
				tag_index = global_tag_instances[absolute_index].tag_index;
				break;
			}
		}
	}

	return tag_index;
}

void const *cache_file_globals_get_tag_cache_base_address(void)
{
	return g_cache_file_memory_globals.tags_loaded ? g_cache_file_memory_globals.tag_cache_base_address : NULL;
}

cache_file_tags_header const *cache_file_globals_get_tags_header(void)
{
	return g_cache_file_memory_globals.tags_header;
}

long cache_file_globals_get_tag_header_size(void)
{
	return g_cache_file_memory_globals.header.tags_header_size;
}

bool valid_cache_files_address(void *address)
{
	return IN_RANGE(address, g_cache_file_memory_globals.tag_cache_base_address,
		offset_pointer(g_cache_file_memory_globals.tag_cache_base_address, g_cache_file_memory_globals.header.total_tags_size));
}

void tag_iterator_new(tag_iterator *iterator, unsigned long key_group_tag)
{
	iterator->iterator.absolute_index = 0;
	iterator->key_group_tag = key_group_tag;
}

long tag_iterator_next(tag_iterator *iterator)
{
	long result_tag_index = NONE;

	while (iterator->iterator.absolute_index < g_cache_file_memory_globals.tags_header->tag_count)
	{
		cache_file_tag_instance *instance = &global_tag_instances[iterator->iterator.absolute_index];

		iterator->iterator.absolute_index = iterator->iterator.absolute_index + 1;

		if (instance != NULL && instance->group_tag != NONE && instance->tag_index != NONE)
		{
			bool match;

			if (iterator->key_group_tag == NONE)
			{
				match = true;
			}
			else
			{
				s_cache_file_tag_group const *group = cache_files_find_tag_group(instance->group_tag);

				match_assert(THIS_FILE, 1061, group);

				match = group &&
					(iterator->key_group_tag == group->group_tag ||
					iterator->key_group_tag == group->parent_group_tags[0] ||
					iterator->key_group_tag == group->parent_group_tags[1]);
			}

			if (match)
			{
				iterator->iterator.index = instance->tag_index;
				result_tag_index = instance->tag_index;
				break;
			}
		}
	}

	return result_tag_index;
}

static cache_file_tag_instance *cache_file_tag_instance_try_and_get_unsafe(long tag_index)
{
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);
	cache_file_tag_instance *tag_instance = NULL;

	match_assert(THIS_FILE, 1091, g_cache_file_memory_globals.tags_loaded);
	match_assert(THIS_FILE, 1092, global_tag_instances);

	if (absolute_index >= 0 && absolute_index < g_cache_file_memory_globals.tags_header->tag_count &&
		tag_index == global_tag_instances[absolute_index].tag_index)
	{
		tag_instance = &global_tag_instances[absolute_index];
	}

	return tag_instance;
}

static s_cache_file_tag_group const *cache_files_find_tag_group(unsigned long group_tag)
{
	s_cache_file_tag_group const *group = NULL;

	if (g_cache_file_memory_globals.tags_header)
	{
		s_cache_file_tag_group key;
		long tag_group_index;

		key.group_tag = group_tag;
		key.parent_group_tags[0] = NONE;
		key.parent_group_tags[1] = NONE;

		tag_group_index = bsearch_elements(&key, g_cache_file_memory_globals.tags_header->tag_groups, g_cache_file_memory_globals.tags_header->tag_group_count,
			sizeof(s_cache_file_tag_group), compare_cache_file_tag_groups, NULL);

		if (tag_group_index != NONE)
		{
			group = &g_cache_file_memory_globals.tags_header->tag_groups[tag_group_index];
		}
	}

	return group;
}

static long compare_cache_file_tag_groups(void const *key_val, void const *element, void const *compare_data)
{
	s_cache_file_tag_group const *key = (s_cache_file_tag_group const *)key_val;
	s_cache_file_tag_group const *group = (s_cache_file_tag_group const *)element;

	return key->group_tag - group->group_tag;
}

#else

bool cache_file_blocking_read(long tag_index, long offset, long size, void *buffer)
{
	bool success = false;
	bool volatile completion_flag;
	long volatile bytes_read;

	cache_file_read_ex(tag_index, offset, size, buffer, &bytes_read, &completion_flag, _async_category_cache_misc, _async_priority_blocking_generic);
	async_yield_until_done(&completion_flag, false);

	if (bytes_read == size)
	{
		success = true;
	}
	else
	{
		error(_error_log, "### ERROR cache file blocking read failed (tag '%s', %d bytes from offset %d to address 0x%08X)",
			tag_index == NONE ? "none" : tag_get_name(tag_index), size, offset, buffer);
	}

	return success;
}

#endif

real cache_file_map_progress_estimated_megabytes_remaining(e_scenario_type scenario_type, char const *map_name)
{
	return cache_file_map_progress_helper(scenario_type, map_name, _cache_file_megabytes_remaining);
}

long cache_file_map_progress_estimated_miliseconds_remaining(e_scenario_type scenario_type, char const *map_name)
{
	return (long)cache_file_map_progress_helper(scenario_type, map_name, _cache_file_megabytes_remaining) / k_estimated_dvd_megabytes_per_second * k_milliseconds_per_second;
}

real cache_file_map_progress(e_scenario_type scenario_type, char const *map_name)
{
	return cache_file_map_progress_helper(scenario_type, map_name, _cache_file_progress_completed);
}

real cache_file_map_progress_helper(e_scenario_type scenario_type, char const *map_name, e_cache_file_progress_type progress_type)
{
	real individual_scale = 100.0f;
	real progress = 0.0f;
	e_cache_file_status individual_status = cache_files_get_file_status(map_name);
	real individual_progress = cache_files_individual_map_progress(map_name);
	real main_menu_progress = cache_files_individual_map_progress(k_main_menu_scenario_tag);
	real shared_progress = cache_files_individual_map_progress(k_multiplayer_shared_scenario_tag);
	real single_player_shared_progress = cache_files_individual_map_progress(k_single_player_shared_scenario_tag);

	if (strcmp(map_name, k_introduction_scenario_tag) == 0)
	{
		individual_scale = 90.0f;
	}
	else if (scenario_type == _scenario_type_solo)
	{
		individual_scale = 280.0f;
	}
	else if (scenario_type == _scenario_type_multiplayer)
	{
		individual_scale = 100.0f;
	}

	{
		e_cache_file_status main_menu_status = cache_files_get_file_status(k_main_menu_scenario_tag);
		e_cache_file_status shared_status = cache_files_get_file_status(k_multiplayer_shared_scenario_tag);
		e_cache_file_status single_player_shared_status = cache_files_get_file_status(k_single_player_shared_scenario_tag);

		if (main_menu_status == _cache_file_failed_to_load)
		{
			main_menu_progress = 1.0f;
		}

		if (shared_status == _cache_file_failed_to_load)
		{
			shared_progress = 1.0f;
		}

		if (single_player_shared_status == _cache_file_failed_to_load)
		{
			single_player_shared_progress = 1.0f;
		}
	}

	/* The introduction does not use the shared map. */
	if (strcmp(map_name, k_introduction_scenario_tag) == 0)
	{
		single_player_shared_progress = 1.0f;
	}

	{
		real total = 0.0f;

		switch (scenario_type)
		{
		case _scenario_type_solo:
			progress += single_player_shared_progress * 500.0f;
			total += 500.0f;
			fall_through;
		case _scenario_type_multiplayer:
			fall_through;
		case _scenario_type_single_player_shared:
			progress += shared_progress * 200.0f;
			total += 200.0f;
			fall_through;
		case _scenario_type_multiplayer_shared:
			progress += main_menu_progress * 80.0f;
			total += 80.0f;
			fall_through;
		case _scenario_type_main_menu:
			progress += individual_progress * individual_scale;
			total += individual_scale;
			break;
		}

		if (total >= 0.0f)
		{
			switch (progress_type)
			{
			case _cache_file_progress_completed:
				progress = progress / total;
				break;
			case _cache_file_megabytes_remaining:
				progress = total - progress;
				break;
			default:
				match_unreachable(THIS_FILE, 1256);
				break;
			}
		}
		else
		{
			progress = 1.0f;
		}
	}

	if (progress_type == _cache_file_progress_completed)
	{
		progress = PIN(progress, 0.0f, 1.0f);
	}

	if (individual_status == _cache_file_failed_to_load)
	{
		progress = 0.0f;
	}

	return progress;
}

unsigned long compute_realtime_checksum(char *buffer, int len)
{
	/* The checksum of an odd number of quadwords starts with this. */
	byte xor_code[8] = { 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80 };

	__asm
	{
		mov ecx, len
		shr ecx, 3
		mov ebx, buffer
		pxor mm2, mm2
		test ecx, 1
		je even_count
		movq mm2, xor_code
	even_count:
		mov eax, 0
		test ecx, ecx
		je done
	next_quadword:
		prefetchnta [ebx + ecx * 8 - 264]
		pxor mm2, [ebx + ecx * 8 - 8]
		dec ecx
		jne next_quadword
	done:
		movq mm0, mm2
		punpckhdq mm0, mm0
		pxor mm0, mm2
		movd eax, mm0
		emms
	}
}
