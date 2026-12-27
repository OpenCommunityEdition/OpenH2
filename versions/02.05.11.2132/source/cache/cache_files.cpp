/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/physical_memory_map.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <stdio.h>
#include "cseries/cseries_platform.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\cache\\cache_files.cpp"
#define CACHE_FILE_STRUCTURE_BSP_HEADER_SIGNATURE k_cache_file_structure_bsp_header_signature

/* ---------- prototypes */

#ifndef TAG_BUILD
static cache_file_tag_instance *cache_file_tag_instance_get(long tag_index);
#endif

/* ---------- globals */

char const *k_cache_file_extension = ".map";

#ifndef TAG_BUILD
cache_file_tag_instance *global_tag_instances;

static struct
{
	bool tags_loaded;
	void *tag_cache_base_address;
	cache_file_header header;
	cache_file_tags_header *tags_header;
	cache_file_structure_bsp_header *structure_bsp_header;
} cache_file_globals;
#endif

/* ---------- code */

char *cache_files_map_directory(void)
{
#ifdef _XBOX
	static char *alternative_directories[] =
	{
		"d:\\maps_de\\",
		"d:\\maps_fr\\",
		"d:\\maps_es\\",
		"d:\\maps_it\\",
		"d:\\maps\\",
		NULL
	};
	file_reference directory_reference;
	char *map_directory;

	switch (XGetLanguage())
	{
	case XC_LANGUAGE_GERMAN:
		map_directory = "d:\\maps_de\\";
		break;
	case XC_LANGUAGE_FRENCH:
		map_directory = "d:\\maps_fr\\";
		break;
	case XC_LANGUAGE_SPANISH:
		map_directory = "d:\\maps_es\\";
		break;
	case XC_LANGUAGE_ITALIAN:
		map_directory = "d:\\maps_it\\";
		break;
	default:
		map_directory = "d:\\maps\\";
		break;
	}

	if (!file_exists(file_reference_create_from_path(&directory_reference, map_directory, true)))
	{
		long directory_index = 0;

		while (alternative_directories[directory_index])
		{
			if (file_exists(file_reference_create_from_path(&directory_reference, alternative_directories[directory_index], true)))
			{
				map_directory = alternative_directories[directory_index];
				break;
			}

			directory_index++;
		}

		if (!alternative_directories[directory_index])
		{
			match_vassert(THIS_FILE, 74, false, "no valid map directory exists");
		}
	}

	return map_directory;
#else
	return "maps\\";
#endif
}

void cache_file_get_path(char const *map_name, char *path)
{
	sprintf(path, "%s%s%s", cache_files_map_directory(), map_name, k_cache_file_extension);
}

bool cache_file_header_verify(cache_file_header *header, char const *name, bool fatal)
{
	file_last_modification_date current_date;

	get_current_file_time(&current_date);

	if (header->header_signature != k_cache_file_header_signature
		|| header->footer_signature != k_cache_file_footer_signature
		|| header->size < 0
		|| header->size > k_maximum_cache_file_size
		|| strlen(header->name) > sizeof(header->name) - 1)
	{
		if (fatal)
		{
			match_vassert(THIS_FILE, 108, false, csprintf(temporary, "'%s' does not appear to be a cache file", name));
		}
	}
	else if (header->version != k_cache_file_version)
	{
		if (fatal)
		{
			match_vassert(THIS_FILE, 112, false, csprintf(temporary, "the cache file '%s' is an old version", name));
		}
	}
	else if (strcmp(header->build_number, BUILD_STRING))
	{
		if (fatal)
		{
			match_vassert(THIS_FILE, 117, false, csprintf(temporary, "the cache file '%s' belongs to a different build (%s)", header->name, header->build_number));
		}
	}
	else if (file_compare_last_modification_dates(&header->slot_modification_date, &current_date) > 0)
	{
		if (fatal)
		{
			match_vassert(THIS_FILE, 122, false, "the cache file had a date later the current time");
		}
	}
	else
	{
		return true;
	}

	return false;
}

#ifndef TAG_BUILD
cache_file_header const *cache_files_get_header(void)
{
	match_assert(THIS_FILE, 163, cache_file_globals.header.header_signature == k_cache_file_header_signature);
	match_assert(THIS_FILE, 164, cache_file_globals.header.version == k_cache_file_version);
	match_assert(THIS_FILE, 165, cache_file_globals.header.footer_signature == k_cache_file_footer_signature);

	return &cache_file_globals.header;
}

void scenario_tags_load(char const *name)
{
	char const *scenario_name = tag_name_strip_path(name);
	long scenario_tag_index = NONE;

	if (cache_file_open(scenario_name, &cache_file_globals.header)
		&& cache_file_header_verify(&cache_file_globals.header, name, true))
	{
		bool completion_flag;

		cache_file_globals.tag_cache_base_address = _physical_memory_malloc(
			_memory_stage_level_initialize,
			"tag cache",
			k_tag_cache_size,
			FLAG(_physical_memory_fixed_address_bit),
			THIS_FILE,
			185);
		cache_file_read(
			NONE,
			cache_file_globals.header.tags_offset,
			cache_file_round_up_read_size(cache_file_globals.header.tags_size),
			cache_file_globals.tag_cache_base_address,
			&completion_flag,
			_async_priority_generic_blocking);
		async_yield_until_done(&completion_flag, false);

		cache_file_globals.tags_header = (cache_file_tags_header *)cache_file_globals.tag_cache_base_address;
		match_vassert(THIS_FILE, 214, cache_file_globals.tags_header->signature == k_cache_file_tags_header_signature,
			csprintf(temporary, "signature is '%c%c%c%c', should be '%c%c%c%c'",
				((char *)&cache_file_globals.tags_header->signature)[3],
				((char *)&cache_file_globals.tags_header->signature)[2],
				((char *)&cache_file_globals.tags_header->signature)[1],
				((char *)&cache_file_globals.tags_header->signature)[0],
				(char)(k_cache_file_tags_header_signature >> 24),
				(char)(k_cache_file_tags_header_signature >> 16),
				(char)(k_cache_file_tags_header_signature >> 8),
				(char)k_cache_file_tags_header_signature));

		global_tag_instances = cache_file_globals.tags_header->tag_instances;
		tags_header_register_vertex_buffers(cache_file_globals.tags_header);
		cache_file_globals.tags_loaded = true;
		scenario_tag_index = cache_file_globals.tags_header->scenario_tag_index;
		string_id_load_strings(&cache_file_globals.header);
	}

	global_scenario_index = scenario_tag_index;

	if (global_scenario_index != NONE)
	{
		global_scenario = (scenario *)tag_get(SCENARIO_GROUP_TAG, global_scenario_index);
		global_game_globals = (s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, tag_loaded(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals"));
	}
}

void scenario_tags_unload(void)
{
	cache_file_close();
	tags_header_deregister_vertex_buffers(cache_file_globals.tags_header);
	cache_file_globals.tags_loaded = false;
	global_tag_instances = NULL;
	physical_memory_free(cache_file_globals.tag_cache_base_address);
	cache_file_globals.tag_cache_base_address = NULL;
	csmemset(&cache_file_globals.header, 0, sizeof(cache_file_globals.header));
}

bool scenario_structure_bsp_load(scenario_structure_bsp_reference *reference)
{
	{
		bool completion_flag;

		cache_file_read(
			NONE,
			reference->offset,
			cache_file_round_up_read_size(reference->size),
			reference->address,
			&completion_flag,
			_async_priority_blocking_bsp_switch);
		async_yield_until_done(&completion_flag, true);
	}

	cache_file_globals.structure_bsp_header = (cache_file_structure_bsp_header *)reference->address;
	match_assert(THIS_FILE, 284, cache_file_globals.structure_bsp_header->signature==CACHE_FILE_STRUCTURE_BSP_HEADER_SIGNATURE);
	structure_bsp_header_register_vertex_buffers(cache_file_globals.structure_bsp_header);

	{
		cache_file_tag_instance *tag_instance = cache_file_tag_instance_get(reference->structure_bsp.index);

		match_assert(THIS_FILE, 294, !tag_instance->base_address);
		match_assert(THIS_FILE, 295, tag_instance->group_tag==STRUCTURE_BSP_TAG);
		tag_instance->base_address = cache_file_globals.structure_bsp_header->structure_bsp;
	}

	if (reference->structure_lightmap.index != NONE)
	{
		cache_file_tag_instance *tag_instance = cache_file_tag_instance_get(reference->structure_lightmap.index);

		match_assert(THIS_FILE, 305, !tag_instance->base_address);
		match_assert(THIS_FILE, 306, tag_instance->group_tag==STRUCTURE_LIGHTMAP_TAG);
		tag_instance->base_address = cache_file_globals.structure_bsp_header->structure_lightmap;
	}

	return true;
}

void scenario_structure_bsp_unload(scenario_structure_bsp_reference *reference)
{
	structure_bsp_header_deregister_vertex_buffers(cache_file_globals.structure_bsp_header);

	{
		cache_file_tag_instance *tag_instance = cache_file_tag_instance_get(reference->structure_bsp.index);

		match_assert(THIS_FILE, 327, tag_instance->base_address);
		match_assert(THIS_FILE, 328, tag_instance->group_tag==STRUCTURE_BSP_TAG);
		tag_instance->base_address = NULL;
	}

	if (reference->structure_lightmap.index != NONE)
	{
		cache_file_tag_instance *tag_instance = cache_file_tag_instance_get(reference->structure_lightmap.index);

		match_assert(THIS_FILE, 338, tag_instance->base_address);
		match_assert(THIS_FILE, 339, tag_instance->group_tag==STRUCTURE_LIGHTMAP_TAG);
		tag_instance->base_address = NULL;
	}

	cache_file_globals.structure_bsp_header = NULL;
}

void tag_files_open(void)
{
	cache_files_initialize();
}

void tag_files_close(void)
{
	cache_files_dispose();
}

#ifdef DEBUG
void *tag_get(unsigned long expected_group_tag, long tag_index)
{
	cache_file_tag_instance *tag_instance = cache_file_tag_instance_get(tag_index);
	char expected_group_string[16];
	char instance_group_string[16];

	if (tag_instance->group_tag != expected_group_tag
		&& tag_instance->parent_group_tags[0] != expected_group_tag
		&& tag_instance->parent_group_tags[1] != expected_group_tag)
	{
		match_vassert(THIS_FILE, 380, false,
			csprintf(temporary, "expected tag group '%s' but got '%s' for %08x",
				tag_to_string(expected_group_tag, expected_group_string),
				tag_to_string(tag_instance->group_tag, instance_group_string),
				tag_index));
	}

	match_vassert(THIS_FILE, 384, tag_instance->base_address, csprintf(temporary, "can't get() a tag with a base address!"));

	return tag_instance->base_address;
}
#endif

char *tag_get_name(long tag_index)
{
	cache_file_tag_instance *tag_instance = cache_file_tag_instance_get(tag_index);

	return tag_instance->name;
}

unsigned long tag_get_group_tag(long tag_index)
{
	cache_file_tag_instance *tag_instance = cache_file_tag_instance_get(tag_index);

	return tag_instance->group_tag;
}

unsigned long tag_groups_checksum(void)
{
	match_assert(THIS_FILE, 409, cache_file_globals.tags_loaded);

	return cache_file_globals.tags_header->tags_checksum;
}

unsigned long cache_files_get_checksum(void)
{
	return cache_file_globals.header.checksum;
}

long tag_loaded(unsigned long group_tag, char const *name)
{
	long tag_index = NONE;

	if (cache_file_globals.tags_loaded)
	{
		short absolute_index;

		match_assert(THIS_FILE, 428, global_tag_instances);

		for (absolute_index = 0; absolute_index < cache_file_globals.tags_header->tag_count; absolute_index++)
		{
			if (group_tag == global_tag_instances[absolute_index].group_tag && csstricmp(name, global_tag_instances[absolute_index].name) == 0)
			{
				tag_index = global_tag_instances[absolute_index].tag_index;
				break;
			}
		}
	}

	return tag_index;
}

void cache_files_enable_writes(void)
{
	XPhysicalProtect(cache_file_globals.tag_cache_base_address, k_tag_cache_size, PAGE_READWRITE);
}

void cache_files_disable_writes(void)
{
	XPhysicalProtect(cache_file_globals.tag_cache_base_address, k_tag_cache_size, PAGE_READONLY);
	XPhysicalProtect(
		cache_file_globals.tags_header->vertex_buffers,
		cache_file_globals.tags_header->vertex_buffer_count * sizeof(D3DVertexBuffer),
		PAGE_READWRITE);

	if (cache_file_globals.structure_bsp_header)
	{
		XPhysicalProtect(
			cache_file_globals.structure_bsp_header->vertex_buffers,
			cache_file_globals.structure_bsp_header->vertex_buffer_count * sizeof(D3DVertexBuffer),
			PAGE_READWRITE);
	}
}

void tag_iterator_new(tag_iterator *iterator, unsigned long key_group_tag)
{
	iterator->iterator.absolute_index = 0;
	iterator->key_group_tag = key_group_tag;
}

long tag_iterator_next(tag_iterator *iterator)
{
	long tag_index = NONE;

	while (iterator->iterator.absolute_index < cache_file_globals.tags_header->tag_count)
	{
		cache_file_tag_instance *instance = &global_tag_instances[iterator->iterator.absolute_index];

		iterator->iterator.absolute_index = iterator->iterator.absolute_index + 1;

		if (instance != NULL
			&& (iterator->key_group_tag == NONE
				|| iterator->key_group_tag == instance->group_tag
				|| iterator->key_group_tag == instance->parent_group_tags[0]
				|| iterator->key_group_tag == instance->parent_group_tags[1]))
		{
			iterator->iterator.index = instance->tag_index;
			tag_index = instance->tag_index;
			break;
		}
	}

	return tag_index;
}

static cache_file_tag_instance *cache_file_tag_instance_get(long tag_index)
{
	cache_file_tag_instance *tag_instance;
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);

	match_assert(THIS_FILE, 520, cache_file_globals.tags_loaded);
	match_assert(THIS_FILE, 521, global_tag_instances);
	match_vassert(THIS_FILE, 524, absolute_index >= 0 && absolute_index < cache_file_globals.tags_header->tag_count,
		csprintf(temporary, "i don't think %08x is a tag index", tag_index));

	tag_instance = &global_tag_instances[absolute_index];
	match_vassert(THIS_FILE, 528, !DATUM_INDEX_TO_IDENTIFIER(tag_index) || tag_instance->tag_index == tag_index,
		csprintf(temporary, "i don't think %08x is a tag index", tag_index));

	return tag_instance;
}
#endif
