/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_file_dynamic.h"
#include "cache/cache_file_verification.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#ifdef OPENH2_NATIVE
/* port: check cache transfers and fail required lookups with a shell error. */
#include "cache/cache_file_reads.h"
#include <stdexcept>
#endif
#include "cache/geometry_cache.h"
#include "cache/physical_memory_map.h"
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
#include "tag_files/files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#ifdef OPENH2_NATIVE
/* port: protect loaded tags through the native physical memory service. */
#include "xbox/physical_memory.h"
#else
#include <xtl.h>
#endif
#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\cache\\cache_files.cpp"

enum
{
	k_cache_file_structure_bsp_header_signature = 'sbsp',
	k_maximum_cache_file_size = 0x20800000,

	k_maximum_cache_file_tags = 10112,
	k_cache_file_debug_tag_name_buffer_size = 2560000,

	k_cache_file_shared_type_first_bit = 30,
	k_cache_file_shared_type_mask = 0xC0000000,

	k_estimated_dvd_megabytes_per_second = 4,
	k_milliseconds_per_second = 1000
};

static bool const k_tracked_build = true;

/* ---------- types */

struct s_cache_file_structure_bsp_header
{
	long total_size;
	void *structure_bsp;
	void *structure_lightmap;
	unsigned long signature;
};

#ifdef OPENH2_NATIVE
/* port: check the structures in the BSP transfer before binding tags. */
#include "structures/structure_audibility.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "cache/cache_file_structure_bsp.h"
#endif

/* ---------- prototypes */

static unsigned long cache_file_offset_get_bits(unsigned long offset);
static unsigned long cache_file_offset_set_bits(unsigned long offset, unsigned long bits);
static cache_file_tag_instance *cache_file_tag_instance_get(long tag_index);
static cache_file_tag_instance *cache_file_tag_instance_try_and_get_unsafe(long tag_index);
static long cache_files_get_structure_bsp_total_size(void);
static s_cache_file_tag_group const *cache_files_find_tag_group(unsigned long group_tag);
static long compare_cache_file_tag_groups(void const *key_val, void const *element, void const *compare_data);

/* ---------- globals */

char const *k_multiplayer_shared_scenario_tag = "scenarios\\shared\\shared\\shared";
char const *k_single_player_shared_scenario_tag = "scenarios\\shared\\shared\\single_player_shared";
char const *k_main_menu_scenario_tag = "scenarios\\ui\\mainmenu\\mainmenu";
char const *k_introduction_scenario_tag = "scenarios\\solo\\00a_introduction\\00a_introduction";
char const *k_cache_file_extension = ".map";

cache_file_tag_instance *global_tag_instances;

static struct
{
	bool tags_loaded;
	void *tag_cache_base_address;
	s_cache_file_header header;
	cache_file_tags_header *tags_header;
	s_cache_file_structure_bsp_header *structure_bsp_header;
	long debug_tag_name_offsets[k_maximum_cache_file_tags];
	char debug_tag_name_buffer[k_cache_file_debug_tag_name_buffer_size];
} g_cache_file_globals;

/* The tag loader reads these fields directly from the on-disk header. */
typedef char t_cache_file_tags_header_layout[
	offsetof(s_cache_file_header, tags_offset) == 0x10 &&
	offsetof(s_cache_file_header, tags_header_size) == 0x14 ? 1 : -1];
typedef char t_cache_file_tag_data_layout[
	offsetof(s_cache_file_header, tag_data_size) == 0x18 &&
	offsetof(s_cache_file_header, total_tags_size) == 0x1C ? 1 : -1];

/* ---------- code */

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
		match_assert(THIS_FILE, 99, 0);
	}

	return result;
}

static unsigned long cache_file_offset_get_bits(unsigned long offset)
{
	unsigned long bits = (offset & k_cache_file_shared_type_mask) >> k_cache_file_shared_type_first_bit;

	match_assert(THIS_FILE, 62, (bits >= 0) && (bits < 4));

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
		match_assert(THIS_FILE, 127, 0);
	}

	result = cache_file_offset_set_bits(offset, bits);

	return result;
}

static unsigned long cache_file_offset_set_bits(unsigned long offset, unsigned long bits)
{
	unsigned long result;

	match_assert(THIS_FILE, 71, (bits >= 0) && (bits < 4));

	result = (offset & ~k_cache_file_shared_type_mask) | (bits << k_cache_file_shared_type_first_bit);

	return result;
}

long cache_file_offset_make_not_shared(long offset)
{
	long result = cache_file_offset_set_shared_type(offset, _shared_resource_database_type_none);

	return result;
}

char const *cache_files_map_directory(void)
{
	static char const *map_directory;

	map_directory = "d:\\maps\\";

	return map_directory;
}

void cache_file_get_path(char const *scenario_name, char *cache_file_path, long cache_file_path_size)
{
	csnzprintf(cache_file_path, cache_file_path_size, "%s%s%s", cache_files_map_directory(), scenario_name, k_cache_file_extension);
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
	else if (header->size < 0 || header->size > k_maximum_cache_file_size)
	{
		failure_reason = "had a size out of range for any cache file";
	}
	else if (header->scenario_type < 0 || header->scenario_type >= k_scenario_type_count)
	{
		failure_reason = "had an invalid scenario type";
	}
	else if (header->size > cache_file_get_maximum_size((e_scenario_type)header->scenario_type))
	{
		failure_reason = "was to large for its scenario type";
	}
	else if (strlen(header->name) >= 32)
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
		error(_error_log, "the cache file '%s' %s", name, failure_reason);
	}

	if (fatal)
	{
		match_vassert(THIS_FILE, 220, success, "cache_file_header_verify() fatally failed");
	}

	return success;
}

bool cache_file_header_verify_and_version(s_cache_file_header *header, char const *name, bool fatal)
{
	bool header_success = cache_file_header_verify(header, name, false);
	bool success = false;

	if (!header_success)
	{
	}
	else if (k_tracked_build && !shell_build_string_is_compatible(header->build_number))
	{
		error(_error_log, "the cache file '%s' belongs to an incompatible build (%s)", header->name.get_string(), header->build_number.get_string());
	}
	else
	{
		success = true;
	}

	if (fatal)
	{
		match_vassert(THIS_FILE, 248, success, "cache_file_header_verify() fatally failed");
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

s_cache_file_header const *cache_files_get_header(void)
{
	match_assert(THIS_FILE, 324, g_cache_file_globals.header.header_signature == k_cache_file_header_signature);
	match_assert(THIS_FILE, 325, g_cache_file_globals.header.version == k_cache_file_version);
	match_assert(THIS_FILE, 326, g_cache_file_globals.header.footer_signature == k_cache_file_footer_signature);

	return &g_cache_file_globals.header;
}

long cache_files_get_total_tags_size(void)
{
	return g_cache_file_globals.tags_loaded ? cache_files_get_header()->total_tags_size : 0;
}

#ifdef OPENH2_NATIVE
/* port: verify the disc transfers and level allocation before loading a scenario. */
static bool cache_file_tag_sections_valid(s_cache_file_header const *header, long remaining)
{
	long page_size = cache_file_round_up_read_size(1);
	long table = header->tags_header_size;
	long data = header->tag_data_size;
	long total = header->total_tags_size;

	if (header->tags_offset < (long)sizeof(*header) || header->tags_offset % page_size ||
		header->tags_offset > header->size || table < (long)sizeof(cache_file_tags_header) ||
		table % page_size || data <= 0 || data % page_size ||
		total <= 0 || total % k_physical_memory_page_size || total > remaining || table > total || data > total - table)
		return false;
	long available = header->size - header->tags_offset;
	if (table > available || data > available - table)
		return false;

	if (header->debug_tag_name_count <= 0 || header->debug_tag_name_count > k_maximum_cache_file_tags ||
		header->debug_tag_name_data_size <= 0 || header->debug_tag_name_data_size > k_cache_file_debug_tag_name_buffer_size)
		return false;

	return cache_file_read_fits(header, header->debug_tag_name_data_offset, header->debug_tag_name_data_size,
			sizeof(g_cache_file_globals.debug_tag_name_buffer)) &&
		cache_file_read_fits(header, header->debug_tag_name_index_offset, header->debug_tag_name_count * sizeof(long),
			sizeof(g_cache_file_globals.debug_tag_name_offsets));
}

/* port: verify the in-memory tables and both required tags before using them. */
static bool cache_file_tags_header_valid(s_cache_file_header const *header, cache_file_tags_header const *tags)
{
	unsigned long base = (unsigned long)tags;
	auto in_table = [base, header](void const *address, long count, unsigned long size)
	{
		unsigned long offset = (unsigned long)address - base;
		return count > 0 && !(offset % sizeof(long)) && offset >= sizeof(cache_file_tags_header) &&
			offset <= (unsigned long)header->tags_header_size && (unsigned long)count <= (header->tags_header_size - offset) / size;
	};
	if (tags->tag_count != header->debug_tag_name_count ||
		!in_table(tags->tag_groups, tags->tag_group_count, sizeof(s_cache_file_tag_group)) ||
		!in_table(tags->tag_instances, tags->tag_count, sizeof(cache_file_tag_instance)))
		return false;

	for (long index = 0; index < tags->tag_count; index++)
	{
		cache_file_tag_instance const *instance = tags->tag_instances + index;
		if (!instance->base_address)
			continue;

		unsigned long offset = (unsigned long)instance->base_address - base;
		if (DATUM_INDEX_TO_ABSOLUTE_INDEX(instance->tag_index) != index ||
			instance->size < 0 || instance->size > header->tag_data_size ||
			offset < (unsigned long)(header->total_tags_size - header->tag_data_size) ||
			offset > (unsigned long)(header->total_tags_size - instance->size))
			return false;
	}

	auto valid_tag = [tags](long tag_index, unsigned long group_tag, long minimum_size, long alignment)
	{
		long index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);
		if (index >= tags->tag_count)
			return false;

		cache_file_tag_instance const *instance = tags->tag_instances + index;
		return instance->tag_index == tag_index && instance->group_tag == group_tag &&
			instance->base_address && !((unsigned long)instance->base_address % alignment) && instance->size >= minimum_size;
	};
	return valid_tag(tags->scenario_tag_index, SCENARIO_GROUP_TAG, sizeof(scenario), alignof(scenario)) &&
		valid_tag(tags->game_globals_tag_index, GAME_GLOBALS_DEFINITION_TAG, sizeof(s_game_globals), alignof(s_game_globals));
}
#endif

bool scenario_tags_load(char const *name)
{
	long tag_index = NONE;
	bool success = false;
	s_scenario_verification_failure failure;

	cache_file_verification_initialize(name);
	if (cache_file_verify_scenario_name(name, &failure))
	{
		success = cache_file_open(name, &g_cache_file_globals.header);
	}
	else
	{
		error(_error_silent, "scenario %s is not in the list of safe scenarios to load", name);
		online_cheater_record_local_detection(&failure, sizeof(failure));
	}

#ifdef OPENH2_NATIVE
	/* port: send rejected headers through the same cleanup as failed reads. */
	success = success && cache_file_header_verify_and_version(&g_cache_file_globals.header, name, false) &&
		cache_file_tag_sections_valid(&g_cache_file_globals.header, physical_memory_get_remaining());
	if (success)
#else
	if (success && cache_file_header_verify_and_version(&g_cache_file_globals.header, name, false))
#endif
	{
		g_cache_file_globals.tag_cache_base_address = _physical_memory_malloc(_memory_stage_level_initialize, "tag cache",
			g_cache_file_globals.header.total_tags_size, FLAG(_physical_memory_fixed_address_bit), THIS_FILE, 380);
		success = g_cache_file_globals.tag_cache_base_address != NULL;

		if (!success)
		{
			error(_error_log, "failed to allocate the physical memory for the tags");
		}

#ifdef OPENH2_NATIVE
		/* port: only change protection on an allocated tag cache. */
		if (success)
			cache_files_enable_writes();
#else
		cache_files_enable_writes();
#endif

		if (success)
		{
			success = cache_file_blocking_read(NONE, g_cache_file_globals.header.tags_offset,
				cache_file_round_up_read_size(g_cache_file_globals.header.tags_header_size),
				g_cache_file_globals.tag_cache_base_address);

			if (success)
			{
				cache_file_verification_update(g_cache_file_globals.tag_cache_base_address, g_cache_file_globals.header.tags_header_size);
			}
			else
			{
				global_preferences_invalidate_maps();
				error(_error_log, "failed to read the tags header, instances, and names section");

				NETWORK_EVENT(_network_event_level_error, ("failed to read the tags header, instances, and names section [%s]", name));
			}
		}

		if (success)
		{
			void *tag_data = offset_pointer(g_cache_file_globals.tag_cache_base_address,
				g_cache_file_globals.header.total_tags_size - g_cache_file_globals.header.tag_data_size);
			success = cache_file_blocking_read(NONE,
				g_cache_file_globals.header.tags_offset + g_cache_file_globals.header.tags_header_size,
				cache_file_round_up_read_size(g_cache_file_globals.header.tag_data_size), tag_data);

			if (success)
			{
				cache_file_verification_update(tag_data, g_cache_file_globals.header.tag_data_size);
			}
			else
			{
				global_preferences_invalidate_maps();
				error(_error_log, "failed to read the tag data section");

				NETWORK_EVENT(_network_event_level_error, ("failed to read the tag data section [%s]", name));
			}
		}

		if (success)
		{
			cache_file_tags_header *tags_header = (cache_file_tags_header *)g_cache_file_globals.tag_cache_base_address;

			success = success && tags_header->tag_instances != NULL;
			success = success && tags_header->tag_count > 0;
			success = success && tags_header->signature == k_cache_file_tags_header_signature;
#ifdef OPENH2_NATIVE
			/* port: validate the TU table before binding it to the scenario. */
			success = success && cache_file_tags_header_valid(&g_cache_file_globals.header, tags_header);
#endif

			if (success)
			{
				g_cache_file_globals.tags_header = tags_header;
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
			success = string_id_load_strings(&g_cache_file_globals.header);

			if (!success)
			{
				NETWORK_EVENT(_network_event_level_error, ("failed to load the string ids [%s]", name));
			}
		}

		if (success)
		{
			long aligned_tag_name_read_size = cache_file_round_up_read_size(g_cache_file_globals.header.debug_tag_name_data_size);

			match_assert(THIS_FILE, 471, aligned_tag_name_read_size<=sizeof(g_cache_file_globals.debug_tag_name_buffer));

			success = cache_file_blocking_read(NONE, g_cache_file_globals.header.debug_tag_name_data_offset,
				aligned_tag_name_read_size, g_cache_file_globals.debug_tag_name_buffer);
		}

		if (success)
		{
			long aligned_tag_name_offset_read_size = cache_file_round_up_read_size(g_cache_file_globals.header.debug_tag_name_count * sizeof(long));

			match_assert(THIS_FILE, 480, aligned_tag_name_offset_read_size<=sizeof(g_cache_file_globals.debug_tag_name_offsets));

			success = cache_file_blocking_read(NONE, g_cache_file_globals.header.debug_tag_name_index_offset,
				aligned_tag_name_offset_read_size, g_cache_file_globals.debug_tag_name_offsets);
		}

		if (success)
		{
			global_tag_instances = g_cache_file_globals.tags_header->tag_instances;
			g_cache_file_globals.tags_loaded = true;
			tag_index = g_cache_file_globals.tags_header->scenario_tag_index;

			cache_files_disable_writes();
		}
	}

	if (!success)
	{
		error(_error_log, "failed to load tags for cache file");
#ifdef OPENH2_NATIVE
		/* port: clear the table before returning its storage. */
		g_cache_file_globals.tags_header = NULL;
#endif

		if (g_cache_file_globals.tag_cache_base_address != NULL)
		{
			physical_memory_free(g_cache_file_globals.tag_cache_base_address);
			g_cache_file_globals.tag_cache_base_address = NULL;
		}

		cache_file_close();
		cache_file_verification_dispose();
	}

	global_scenario_index = tag_index;

	if (global_scenario_index != NONE)
	{
		global_scenario = (scenario *)tag_get(SCENARIO_GROUP_TAG, global_scenario_index);
		global_game_globals = (s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, g_cache_file_globals.tags_header->game_globals_tag_index);
		success = true;
	}

	return success;
}

void scenario_tags_unload(void)
{
	cache_file_close();
	cache_file_verification_dispose();

	g_cache_file_globals.tags_loaded = false;
	global_tag_instances = NULL;

	physical_memory_free(g_cache_file_globals.tag_cache_base_address);
	g_cache_file_globals.tag_cache_base_address = NULL;

	csmemset(&g_cache_file_globals.header, 0, sizeof(g_cache_file_globals.header));
	g_cache_file_globals.tags_header = NULL;
	g_cache_file_globals.structure_bsp_header = NULL;
}

#ifdef OPENH2_NATIVE
/* port: the active BSP occupies the reserved space after the tag table. */
static bool cache_file_structure_bsp_reference_valid(scenario_structure_bsp_reference const *reference)
{
	s_cache_file_header const &header = g_cache_file_globals.header;
	long capacity = header.total_tags_size - header.tag_data_size - header.tags_header_size;
	if (!reference || !g_cache_file_globals.tags_loaded || !g_cache_file_globals.tag_cache_base_address ||
		g_cache_file_globals.structure_bsp_header ||
		reference->address != (byte *)g_cache_file_globals.tag_cache_base_address + header.tags_header_size ||
		reference->size < (long)sizeof(s_cache_file_structure_bsp_header) ||
		!cache_file_read_fits(&header, reference->offset, reference->size, capacity))
		return false;

	auto available = [](long tag_index, unsigned long group_tag)
	{
		cache_file_tag_instance const *instance = cache_file_tag_instance_try_and_get_unsafe(tag_index);
		return instance && instance->group_tag == group_tag && !instance->base_address && !instance->size;
	};
	return available(reference->structure_bsp.index, STRUCTURE_BSP_TAG) &&
		(reference->structure_lightmap.index == NONE || available(reference->structure_lightmap.index, STRUCTURE_LIGHTMAP_TAG));
}
#endif

bool scenario_structure_bsp_load(short structure_bsp_index, scenario_structure_bsp_reference *reference)
{
	bool success = false;
#ifdef OPENH2_NATIVE
	/* port: reject a bad destination or tag slot before changing protection. */
	if (!cache_file_structure_bsp_reference_valid(reference))
		return false;
#endif

	cache_files_enable_writes();

	if (cache_file_blocking_read(NONE, reference->offset, cache_file_round_up_read_size(reference->size), reference->address))
	{
		cache_file_verification_update(reference->address, reference->size);
		cache_file_verification_finish();

		s_scenario_verification_failure failure;
		if (!cache_file_verify_scenario_signature(&failure))
		{
			error(_error_silent, "modified content found, cheater being reported...");
			online_cheater_record_local_detection(&failure, sizeof(failure));
		}

		s_cache_file_structure_bsp_header *structure_bsp_header = (s_cache_file_structure_bsp_header *)reference->address;

#ifdef OPENH2_NATIVE
		/* port: bind both tags only after their data and cluster links are valid. */
		c_cache_file_structure_bsp data(structure_bsp_header, reference->size);
		if (structure_bsp_header->signature == k_cache_file_structure_bsp_header_signature &&
			structure_bsp_header->total_size == reference->size &&
			data.valid((structure_bsp const *)structure_bsp_header->structure_bsp) &&
			(reference->structure_lightmap.index == NONE ||
				data.contains((structure_lightmap const *)structure_bsp_header->structure_lightmap, 1)))
#else
		if (structure_bsp_header->signature == k_cache_file_structure_bsp_header_signature)
#endif
		{
			cache_file_tag_instance *tag_instance;

			g_cache_file_globals.structure_bsp_header = structure_bsp_header;

			tag_instance = cache_file_tag_instance_get(reference->structure_bsp.index);
			match_assert(THIS_FILE, 593, !tag_instance->base_address);
			match_assert(THIS_FILE, 594, tag_instance->group_tag==STRUCTURE_BSP_TAG);
			tag_instance->base_address = g_cache_file_globals.structure_bsp_header->structure_bsp;

			if (reference->structure_lightmap.index != NONE)
			{
				cache_file_tag_instance *tag_instance = cache_file_tag_instance_get(reference->structure_lightmap.index);

				match_assert(THIS_FILE, 604, !tag_instance->base_address);
				match_assert(THIS_FILE, 605, tag_instance->group_tag==STRUCTURE_LIGHTMAP_TAG);
				tag_instance->base_address = g_cache_file_globals.structure_bsp_header->structure_lightmap;
			}

			success = true;
		}
		else
		{
			error(_error_log, "structure bsp %d header signature was invalid when read from cache file", structure_bsp_index);
		}
	}
	else
	{
		error(_error_log, "failed to load structure bsp %d from cache file", structure_bsp_index);
	}

	cache_files_disable_writes();

	return success;
}

void scenario_structure_bsp_unload(short structure_bsp_index, scenario_structure_bsp_reference *reference)
{
	cache_file_tag_instance *tag_instance;

	cache_files_enable_writes();

	tag_instance = cache_file_tag_instance_get(reference->structure_bsp.index);
	match_assert(THIS_FILE, 638, tag_instance->base_address);
	match_assert(THIS_FILE, 639, tag_instance->group_tag==STRUCTURE_BSP_TAG);
	geometry_cache_flush_tag(reference->structure_bsp.index);
	tag_instance->base_address = NULL;

	if (reference->structure_lightmap.index != NONE)
	{
		cache_file_tag_instance *tag_instance = cache_file_tag_instance_get(reference->structure_lightmap.index);

		match_assert(THIS_FILE, 652, tag_instance->base_address);
		match_assert(THIS_FILE, 653, tag_instance->group_tag==STRUCTURE_LIGHTMAP_TAG);
		geometry_cache_flush_tag(reference->structure_lightmap.index);
		tag_instance->base_address = NULL;
	}

	g_cache_file_globals.structure_bsp_header = NULL;

	cache_files_disable_writes();
}

void tag_files_open(void)
{
	cache_files_initialize();
	dynamic_cache_file_initialize();
}

void tag_files_close(void)
{
	dynamic_cache_file_dispose();
	cache_files_dispose();
}

#ifdef OPENH2_NATIVE
/* port: required tag callers cannot continue with a missing definition. */
void *tag_get(unsigned long expected_group_tag, long tag_index)
{
	void *definition = tag_try_and_get_unsafe(expected_group_tag, tag_index);
	if (!definition)
		throw std::runtime_error("Missing required tag definition");
	return definition;
}
#elif defined(DEBUG)
void *tag_get(unsigned long expected_group_tag, long tag_index)
{
	cache_file_tag_instance *tag_instance = cache_file_tag_instance_get(tag_index);
	s_cache_file_tag_group const *group = cache_files_find_tag_group(tag_instance->group_tag);

	match_assert(THIS_FILE, 695, group);

	if (group->group_tag != expected_group_tag &&
		group->parent_group_tags[0] != expected_group_tag &&
		group->parent_group_tags[1] != expected_group_tag)
	{
		char group_tag_string[16];
		char instance_tag_string[16];

		match_vassert(THIS_FILE, 704, false, csnzprintf(temporary, sizeof(temporary),
			"expected tag group '%s' but got '%s' for %08x",
			tag_to_string(expected_group_tag, group_tag_string),
			tag_to_string(tag_instance->group_tag, instance_tag_string),
			tag_index));
	}

	match_vassert(THIS_FILE, 708, tag_instance->base_address, "can't call tag_get() on a cache file tag with a NULL base address");

	return tag_instance->base_address;
}
#endif

void *tag_try_and_get_unsafe(unsigned long expected_group_tag, long tag_index)
{
	cache_file_tag_instance *tag_instance = cache_file_tag_instance_try_and_get_unsafe(tag_index);
	void *base_address = NULL;

	if (tag_instance)
	{
		s_cache_file_tag_group const *group = cache_files_find_tag_group(tag_instance->group_tag);

#ifdef OPENH2_NATIVE
		/* port: an optional lookup can fail before the group is known. */
		if (!group)
			return NULL;
#endif
		match_assert(THIS_FILE, 724, group);

		if (group->group_tag == expected_group_tag ||
			group->parent_group_tags[0] == expected_group_tag ||
			group->parent_group_tags[1] == expected_group_tag)
		{
			base_address = tag_instance->base_address;
		}
	}

	return base_address;
}

char const *tag_get_name(long tag_index)
{
	long tag_name_index;
	long tag_name_offset;

	match_assert(THIS_FILE, 741, g_cache_file_globals.tags_loaded);

	tag_name_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);
	match_assert(THIS_FILE, 744, IN_RANGE(tag_name_index, 0, g_cache_file_globals.header.debug_tag_name_count-1));

	tag_name_offset = g_cache_file_globals.debug_tag_name_offsets[tag_name_index];
	match_assert(THIS_FILE, 747, IN_RANGE(tag_name_offset, 0, (long)NUMBEROF(g_cache_file_globals.debug_tag_name_buffer)-1));

	return &g_cache_file_globals.debug_tag_name_buffer[tag_name_offset];
}

char const *tag_get_name_safe(long tag_index)
{
	long tag_name_index;
	long tag_name_offset;

	match_assert(THIS_FILE, 755, g_cache_file_globals.tags_loaded);

	tag_name_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);
	if (!IN_RANGE(tag_name_index, 0, g_cache_file_globals.header.debug_tag_name_count - 1))
	{
		return NULL;
	}

	tag_name_offset = g_cache_file_globals.debug_tag_name_offsets[tag_name_index];
	if (!IN_RANGE(tag_name_offset, 0, (long)NUMBEROF(g_cache_file_globals.debug_tag_name_buffer) - 1))
	{
		return NULL;
	}

	return &g_cache_file_globals.debug_tag_name_buffer[tag_name_offset];
}

unsigned long tag_get_group_tag(long tag_index)
{
	cache_file_tag_instance *tag_instance = cache_file_tag_instance_get(tag_index);

	return tag_instance->group_tag;
}

unsigned long tag_groups_checksum(void)
{
	match_assert(THIS_FILE, 782, g_cache_file_globals.tags_loaded);

	return g_cache_file_globals.tags_header->tags_checksum;
}

unsigned long cache_files_get_checksum(void)
{
	return g_cache_file_globals.header.checksum;
}

long tag_loaded(unsigned long group_tag, char const *name)
{
	long tag_index = NONE;

	if (g_cache_file_globals.tags_loaded)
	{
		short absolute_index;

		match_assert(THIS_FILE, 802, global_tag_instances);

		for (absolute_index = 0; absolute_index < g_cache_file_globals.tags_header->tag_count; absolute_index++)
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
	return g_cache_file_globals.tags_loaded ? g_cache_file_globals.tag_cache_base_address : NULL;
}

cache_file_tags_header const *cache_file_globals_get_tags_header(void)
{
	return g_cache_file_globals.tags_header;
}

long cache_file_globals_get_tag_header_size(void)
{
	return g_cache_file_globals.header.tags_header_size;
}

void cache_files_enable_writes(void)
{
	match_assert(THIS_FILE, 849, ((dword)g_cache_file_globals.tag_cache_base_address)%k_physical_memory_page_size==0);
	match_assert(THIS_FILE, 850, g_cache_file_globals.header.total_tags_size%k_physical_memory_page_size==0);

	XPhysicalProtect(g_cache_file_globals.tag_cache_base_address, g_cache_file_globals.header.total_tags_size, PAGE_READWRITE);
}

void cache_files_disable_writes(void)
{
	long tag_count;
	long tag_index;

	match_assert(THIS_FILE, 861, ((dword)g_cache_file_globals.tag_cache_base_address)%k_physical_memory_page_size==0);
	match_assert(THIS_FILE, 862, g_cache_file_globals.header.total_tags_size%k_physical_memory_page_size==0);

	XPhysicalProtect(g_cache_file_globals.tag_cache_base_address, g_cache_file_globals.header.total_tags_size, PAGE_READONLY);

	for (tag_index = 0, tag_count = g_cache_file_globals.tags_header->tag_count; tag_index < tag_count; tag_index++)
	{
		cache_file_tag_instance *tag_instance = &g_cache_file_globals.tags_header->tag_instances[tag_index];
		bool read_only = cache_file_tag_group_is_read_only(tag_instance->group_tag);

		if (!read_only && tag_instance->base_address != NULL && tag_instance->size != 0)
		{
			cache_files_enable_write_range(tag_instance->base_address, tag_instance->size);
		}
	}

	/* Scripts typed into the console are compiled into the scenario. */
	{
		long scenario_index = g_cache_file_globals.tags_header->scenario_tag_index;
		::scenario *scenario = (::scenario *)g_cache_file_globals.tags_header->tag_instances[DATUM_INDEX_TO_ABSOLUTE_INDEX(scenario_index)].base_address;

		cache_files_enable_write_range(scenario->hs_syntax_datums.address, scenario->hs_syntax_datums.count * (long)sizeof(hs_syntax_node));
		cache_files_enable_write_range(scenario->hs_string_constants.address, scenario->hs_string_constants.size);
	}

	if (g_cache_file_globals.structure_bsp_header != NULL)
	{
		cache_files_enable_write_range(g_cache_file_globals.structure_bsp_header, cache_files_get_structure_bsp_total_size());
	}
}

bool valid_cache_files_address(void *address)
{
	return IN_RANGE(address, g_cache_file_globals.tag_cache_base_address,
		offset_pointer(g_cache_file_globals.tag_cache_base_address, g_cache_file_globals.header.total_tags_size));
}

void cache_files_enable_write_range(void *address, long size)
{
	void *base = address;
	void *top = offset_pointer(address, size);

	match_assert(THIS_FILE, 909, valid_cache_files_address(base)==valid_cache_files_address(top));

	if (valid_cache_files_address(base) && valid_cache_files_address(top))
	{
		XPhysicalProtect(address, size, PAGE_READWRITE);
	}
}

void tag_iterator_new(tag_iterator *iterator, unsigned long key_group_tag)
{
	iterator->iterator.absolute_index = 0;
	iterator->key_group_tag = key_group_tag;
}

long tag_iterator_next(tag_iterator *iterator)
{
	long result_tag_index = NONE;

	while (iterator->iterator.absolute_index < g_cache_file_globals.tags_header->tag_count)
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

				match_assert(THIS_FILE, 973, group);

				match = iterator->key_group_tag == group->group_tag ||
					iterator->key_group_tag == group->parent_group_tags[0] ||
					iterator->key_group_tag == group->parent_group_tags[1];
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

static cache_file_tag_instance *cache_file_tag_instance_get(long tag_index)
{
#ifdef OPENH2_NATIVE
	/* port: BSP binding requires a valid instance even before it has an address. */
	cache_file_tag_instance *instance = cache_file_tag_instance_try_and_get_unsafe(tag_index);
	if (!instance)
		throw std::runtime_error("Missing required tag instance");
	return instance;
#else
	short identifier = DATUM_INDEX_TO_IDENTIFIER(tag_index);
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);
	cache_file_tag_instance *tag_instance;

	match_assert(THIS_FILE, 1003, g_cache_file_globals.tags_loaded);
	match_assert(THIS_FILE, 1004, global_tag_instances);
	match_vassert(THIS_FILE, 1006, identifier != 0,
		csnzprintf(temporary, sizeof(temporary), "%08x is an invalid absolute tag index", tag_index));
	match_vassert(THIS_FILE, 1008, absolute_index >= 0 && absolute_index < g_cache_file_globals.tags_header->tag_count,
		csnzprintf(temporary, sizeof(temporary), "%08x is outside the range of valid tag indices", tag_index));

	tag_instance = &global_tag_instances[absolute_index];
	match_vassert(THIS_FILE, 1012, tag_instance->tag_index == tag_index,
		csnzprintf(temporary, sizeof(temporary), "tag index %08x should be %08x", tag_index, tag_instance->tag_index));

	return tag_instance;
#endif
}

static cache_file_tag_instance *cache_file_tag_instance_try_and_get_unsafe(long tag_index)
{
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);
	cache_file_tag_instance *tag_instance = NULL;

#ifdef OPENH2_NATIVE
	/* port: a datum must belong to the active table and include its identifier. */
	if (!g_cache_file_globals.tags_loaded || !g_cache_file_globals.tags_header || !global_tag_instances ||
		global_tag_instances != g_cache_file_globals.tags_header->tag_instances ||
		tag_index == NONE || !DATUM_INDEX_TO_IDENTIFIER(tag_index))
		return NULL;
#endif
	match_assert(THIS_FILE, 1023, g_cache_file_globals.tags_loaded);
	match_assert(THIS_FILE, 1024, global_tag_instances);

	if (absolute_index >= 0 && absolute_index < g_cache_file_globals.tags_header->tag_count &&
		tag_index == global_tag_instances[absolute_index].tag_index)
	{
		tag_instance = &global_tag_instances[absolute_index];
	}

	return tag_instance;
}

#ifdef OPENH2_NATIVE
/* port: ordinary tags own their data. The BSP and lightmap share a separate transfer. */
bool cache_file_tag_contains(long tag_index, void const *address, long count, unsigned long element_size)
{
	cache_file_tag_instance const *instance = cache_file_tag_instance_try_and_get_unsafe(tag_index);
	if (!instance || instance->tag_index != tag_index || !instance->base_address || !address || count < 1 || !element_size)
		return false;

	void const *base = instance->base_address;
	long size = instance->size;
	if (instance->group_tag == STRUCTURE_BSP_TAG || instance->group_tag == STRUCTURE_LIGHTMAP_TAG)
	{
		s_cache_file_structure_bsp_header const *header = g_cache_file_globals.structure_bsp_header;
		if (!header || header->total_size <= (long)sizeof(*header) ||
			base != (instance->group_tag == STRUCTURE_BSP_TAG ? header->structure_bsp : header->structure_lightmap))
			return false;
		base = header + 1;
		size = header->total_size - sizeof(*header);
	}
	unsigned long offset = (unsigned long)address - (unsigned long)base;
	return size > 0 && offset < (unsigned long)size && (unsigned long)count <= (size - offset) / element_size;
}
#endif

static long cache_files_get_structure_bsp_total_size(void)
{
	return g_cache_file_globals.structure_bsp_header ? g_cache_file_globals.structure_bsp_header->total_size : 0;
}

static s_cache_file_tag_group const *cache_files_find_tag_group(unsigned long group_tag)
{
	s_cache_file_tag_group const *group = NULL;

	if (g_cache_file_globals.tags_header)
	{
		s_cache_file_tag_group key;
		long tag_group_index;

		key.group_tag = group_tag;
		key.parent_group_tags[0] = NONE;
		key.parent_group_tags[1] = NONE;

		tag_group_index = bsearch_elements(&key, g_cache_file_globals.tags_header->tag_groups, g_cache_file_globals.tags_header->tag_group_count,
			sizeof(s_cache_file_tag_group), compare_cache_file_tag_groups, NULL);

		if (tag_group_index != NONE)
		{
			group = &g_cache_file_globals.tags_header->tag_groups[tag_group_index];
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

long cache_file_read(long tag_index, long offset, long size, void *buffer, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority)
{
	return cache_file_read_ex(tag_index, offset, size, buffer, NULL, completion_flag_reference, category, priority);
}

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
		case _scenario_type_multiplayer:
		case _scenario_type_single_player_shared:
			progress += shared_progress * 200.0f;
			total += 200.0f;
		case _scenario_type_multiplayer_shared:
			progress += main_menu_progress * 80.0f;
			total += 80.0f;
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
				match_unreachable(THIS_FILE, 1219);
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
