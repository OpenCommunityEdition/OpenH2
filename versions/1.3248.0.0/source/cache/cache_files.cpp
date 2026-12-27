#define CSERIES_ASSERT_ACTION_LOOP
#include "cseries/allocation.h"
#include "cache/cache_file_memory_globals.h"
#include "cseries/cseries_errors.h"
#include "memory/data.h"
#include "tag_files/files.h"
#include "sound/sound_cache_file_definitions.h"

#define TAG_GROUP_ACCESS_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\tag_files\\tag_group_access.h"

void *tag_address_from_offset(long offset_from_base_address);

#define strcmp strcmp_debug
#define IN_RANGE(value, begin, end) (PIN(value, begin, end) == (value))
#define match_unreachable(file, line) match_vassert(file, line, false, "unreachable")

template<typename t_type>
inline bool _tmpl_IN_RANGE(t_type value, t_type begin, t_type end)
{
	return IN_RANGE(value, begin, end);
}

typedef float real;

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cache\\cache_files.cpp"

enum
{
	k_cache_file_structure_bsp_header_signature = 'sbsp',

	k_cache_file_shared_type_first_bit = 30,
	k_cache_file_shared_type_mask = 0xC0000000,

	k_estimated_dvd_megabytes_per_second = 4,
	k_milliseconds_per_second = 1000
};

/* ---------- macros */

/* __fallthrough of sal.h: an empty loop in 2007, nothing in the header of Visual C++ 2005 */
#define fall_through do {} while (0)

enum e_scenario_type
{
	_scenario_type_invalid = NONE,
	_scenario_type_solo = 0,
	_scenario_type_multiplayer,
	_scenario_type_main_menu,
	_scenario_type_multiplayer_shared,
	_scenario_type_single_player_shared,
	k_scenario_type_count
};

enum e_cache_file_status
{
	_cache_file_not_loaded = 0,
	_cache_file_pending,
	_cache_file_loading,
	_cache_file_loaded,
	_cache_file_failed_to_load
};

enum e_cache_file_progress_type
{
	_cache_file_progress_completed = 0,
	_cache_file_megabytes_remaining
};

enum e_shared_resource_database_type
{
	_shared_resource_database_type_none = NONE,
	_shared_resource_database_type_first = 0,
	_shared_resource_database_type_ui = _shared_resource_database_type_first,
	_shared_resource_database_type_multiplayer,
	_shared_resource_database_type_single_player,
	_shared_resource_database_type_bitmap,
	_shared_resource_database_type_sound,
	_shared_resource_database_type_sound_gestalt,
	_shared_resource_database_type_sound_alternate,
	k_shared_resource_database_type_count
};

enum
{
	k_cache_file_header_signature = 'head',
	k_cache_file_footer_signature = 'foot',
	k_cache_file_version = 13
};

#define BIPED_DEFINITION_TAG 'bipd'
#define BITMAP_GROUP_TAG 'bitm'
#define COLLISION_MODEL_DEFINITION_TAG 'coll'
#define CREATURE_DEFINITION_TAG 'crea'
#define DECORATORS_DEFINITION_TAG 'DECP'
#define DECORATOR_SET_DEFINITION_TAG 'DECR'
#define PARTICLE_MODEL_DEFINITION_TAG 'PRTM'
#define PHYSICS_MODEL_DEFINITION_TAG 'phmo'
#define RENDER_MODEL_DEFINITION_TAG 'mode'
#define SOUND_CACHE_FILE_GESTALT_TAG 'ugh!'
#define SOUND_DEFINITION_TAG 'snd!'
#define STRUCTURE_BSP_TAG 'sbsp'
#define STRUCTURE_LIGHTMAP_TAG 'ltmp'
#define VEHICLE_DEFINITION_TAG 'vehi'
#define WEATHER_SYSTEM_DEFINITION_TAG 'weat'

/* ---------- types */

struct s_map_id;

struct s_cache_file_tag_group
{
	unsigned long group_tag;
	unsigned long parent_group_tags[2];
};

struct cache_file_tag_instance
{
	unsigned long group_tag;
	long tag_index;
	long offset_from_base_address;
	long size;
};

void *cache_pointers_get(long index);

template<typename t_type>
struct c_cache_pointer
{
	long index;

	t_type *get() const
	{
		if (index == 0)
		{
			return NULL;
		}

		return (t_type *)cache_pointers_get(index);
	}
};

struct cache_file_tags_header
{
	c_cache_pointer<s_cache_file_tag_group> tag_groups;
	long tag_group_count;
	long tag_instances;
	long scenario_tag_index;
	long game_globals_tag_index;
	unsigned long tags_checksum;
	long tag_count;
	unsigned long signature;
};

struct tag_iterator
{
	void *datum;
	s_data_iterator iterator;
	unsigned long key_group_tag;
};

static_assert(sizeof(cache_file_tag_instance) == 16);
static_assert(sizeof(cache_file_tags_header) == 32);

/* ---------- prototypes */

typedef long (*bsearch_elements_compare_function)(void const *, void const *, void const *);
long bsearch_elements(void const *key, void const *base, long count, long element_size, bsearch_elements_compare_function compare, void const *compare_data);
char *tag_to_string(unsigned long tag, char *string);
bool cache_file_open_secure(s_map_id const *map_id, void *header, long attempt, bool *done);
bool cache_file_open(char const *name, void *header, long attempt, bool *done);
e_cache_file_status cache_files_get_file_status(char const *name);
real cache_files_individual_map_progress(char const *name);
real cache_file_map_progress_helper(e_scenario_type scenario_type, char const *map_name, e_cache_file_progress_type progress_type);
bool cache_file_load_tags(char const *name);
static unsigned long cache_file_offset_set_bits(unsigned long offset, unsigned long bits);
static cache_file_tag_instance *cache_file_tag_instance_try_and_get_unsafe(long tag_index);
static s_cache_file_tag_group const *cache_files_find_tag_group(unsigned long group_tag);
static long compare_cache_file_tag_groups(void const *key_val, void const *element, void const *compare_data);

/* ---------- globals */

char const *k_multiplayer_shared_scenario_tag = "scenarios\\shared\\shared\\shared";
char const *k_single_player_shared_scenario_tag = "scenarios\\shared\\shared\\single_player_shared";
char const *k_main_menu_scenario_tag = "scenarios\\ui\\mainmenu\\mainmenu";
char const *k_introduction_scenario_tag = "scenarios\\solo\\00a_introduction\\00a_introduction";
wchar_t const *k_cache_file_extension = L".map";

void *global_tag_cache_base_address;                 /* nothing reads it; the name is a guess */
cache_file_tag_instance *global_tag_instances;
s_cache_file_memory_globals g_cache_file_memory_globals;

/* ---------- code */

inline cache_file_tag_instance *cache_file_tag_instance_get(long tag_index)
{
	cache_file_tag_instance *tag_instance;

	match_assert(TAG_GROUP_ACCESS_H, 192, g_cache_file_memory_globals.tags_loaded);
	match_assert(TAG_GROUP_ACCESS_H, 193, global_tag_instances);

	short identifier = DATUM_INDEX_TO_IDENTIFIER(tag_index);
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);

	match_vassert(TAG_GROUP_ACCESS_H, 197, identifier != 0,
		csnzprintf(temporary, sizeof(temporary), "%08x is an invalid absolute tag index", tag_index));
	match_vassert(TAG_GROUP_ACCESS_H, 199, absolute_index >= 0 && absolute_index < g_cache_file_memory_globals.tags_header->tag_count,
		csnzprintf(temporary, sizeof(temporary), "%08x is outside the range of valid tag indices", tag_index));

	tag_instance = &global_tag_instances[absolute_index];
	match_vassert(TAG_GROUP_ACCESS_H, 205, tag_instance->tag_index == tag_index,
		csnzprintf(temporary, sizeof(temporary), "tag index %08x should be %08x", tag_index, tag_instance->tag_index));

	return tag_instance;
}

__declspec(noinline) void *cache_file_tag_instance_get_base_address(cache_file_tag_instance const *tag_instance)
{
	match_assert(THIS_FILE, 66, tag_instance);

	return tag_address_from_offset(tag_instance->offset_from_base_address);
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
		match_assert(THIS_FILE, 152, 0);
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
	else if (header->engine != 1)
	{
		failure_reason = "is not built for this specific halo engine";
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
		error(_error_log, "the cache file '%s' %s", name, failure_reason);
	}

	if (fatal)
	{
		match_vassert(THIS_FILE, 343, success, "cache_file_header_verify() fatally failed");
	}

	return success;
}

bool cache_file_header_verify_and_version(s_cache_file_header *header, char const *name, bool ignore_version, bool fatal)
{
	bool header_success = cache_file_header_verify(header, name, false);
	bool success = false;

	if (header_success && csstrnlen(header->build_number, 32) < 32)
	{
		success = true;
	}

	if (fatal)
	{
		match_vassert(THIS_FILE, 398, success, "cache_file_header_verify() fatally failed");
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
		group_tag != WEATHER_SYSTEM_DEFINITION_TAG;
}

s_cache_file_header const *cache_files_get_header(void)
{
	match_assert(THIS_FILE, 511, g_cache_file_memory_globals.header);
	s_cache_file_header *header = g_cache_file_memory_globals.header;

	match_assert(THIS_FILE, 514, header->header_signature == k_cache_file_header_signature);
	match_assert(THIS_FILE, 515, header->version == k_cache_file_version);
	match_assert(THIS_FILE, 516, header->footer_signature == k_cache_file_footer_signature);

	return header;
}

long cache_files_get_total_tags_size(void)
{
	return g_cache_file_memory_globals.tags_loaded ? cache_files_get_header()->total_tags_size : 0;
}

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
		g_cache_file_memory_globals.custom_map = false;
	}

	success = success && cache_file_open(name, &g_cache_file_memory_globals.header, attempt, done);

	if (*done)
	{
		success = success && cache_file_load_tags(name);
	}

	return success;
}

__declspec(noinline) void *tag_get(unsigned long expected_group_tag, long tag_index)
{
	cache_file_tag_instance *tag_instance = cache_file_tag_instance_get(tag_index);
	s_cache_file_tag_group const *group = cache_files_find_tag_group(tag_instance->group_tag);

	match_assert(THIS_FILE, 1026, group);

	if (group->group_tag != expected_group_tag &&
		group->parent_group_tags[0] != expected_group_tag &&
		group->parent_group_tags[1] != expected_group_tag)
	{
		char expected_group_string[16];
		char group_string[16];

		match_vassert(THIS_FILE, 1035, false, csnzprintf(temporary, sizeof(temporary),
			"expected tag group '%s' but got '%s' for %08x",
			tag_to_string(expected_group_tag, expected_group_string),
			tag_to_string(tag_instance->group_tag, group_string),
			tag_index));
	}

	match_vassert(THIS_FILE, 1039, tag_address_from_offset(tag_instance->offset_from_base_address), "can't call tag_get() on a cache file tag with a NULL base address");

	return tag_address_from_offset(tag_instance->offset_from_base_address);
}

void *tag_try_and_get_unsafe(unsigned long expected_group_tag, long tag_index)
{
	cache_file_tag_instance *tag_instance = cache_file_tag_instance_try_and_get_unsafe(tag_index);
	void *base_address = NULL;

	if (tag_instance)
	{
		s_cache_file_tag_group const *group = cache_files_find_tag_group(tag_instance->group_tag);

		match_assert(THIS_FILE, 1055, group);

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

	match_assert(THIS_FILE, 1087, g_cache_file_memory_globals.tags_loaded);

	tag_name_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);
	match_assert(THIS_FILE, 1091, _tmpl_IN_RANGE<long>(tag_name_index, 0, g_cache_file_memory_globals.header->debug_tag_name_count-1));

	tag_name_offset = g_cache_file_memory_globals.debug_tag_name_offsets[tag_name_index];
	match_assert(THIS_FILE, 1094, g_cache_file_memory_globals.debug_tag_name_strings_buffer.valid_index(tag_name_offset));

	return g_cache_file_memory_globals.debug_tag_name_strings_buffer.get_element(tag_name_offset);
}

char const *tag_get_name_safe(long tag_index)
{
	long tag_name_index;
	long tag_name_offset;

	match_assert(THIS_FILE, 1102, g_cache_file_memory_globals.tags_loaded);

	tag_name_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);
	if (!IN_RANGE(tag_name_index, 0, g_cache_file_memory_globals.header->debug_tag_name_count - 1))
	{
		return NULL;
	}

	tag_name_offset = g_cache_file_memory_globals.debug_tag_name_offsets[tag_name_index];
	if (!g_cache_file_memory_globals.debug_tag_name_strings_buffer.valid_index(tag_name_offset))
	{
		return NULL;
	}

	return g_cache_file_memory_globals.debug_tag_name_strings_buffer.get_element(tag_name_offset);
}

unsigned long tag_group_get_parent_group_tag(unsigned long group_tag)
{
	s_cache_file_tag_group const *group = cache_files_find_tag_group(group_tag);
	return group ? group->parent_group_tags[0] : NONE;
}

unsigned long tag_groups_checksum(void)
{
	match_assert(THIS_FILE, 1130, g_cache_file_memory_globals.tags_loaded);

	return g_cache_file_memory_globals.tags_header->tags_checksum;
}

unsigned long cache_files_get_checksum(void)
{
	return g_cache_file_memory_globals.header ? g_cache_file_memory_globals.header->checksum : 0;
}

long tag_loaded(unsigned long group_tag, char const *name)
{
	long tag_index = NONE;

	if (g_cache_file_memory_globals.tags_loaded)
	{
		short absolute_index;

		match_assert(THIS_FILE, 1152, global_tag_instances);

		for (absolute_index = 0; absolute_index < g_cache_file_memory_globals.tags_header->tag_count; absolute_index++)
		{
			if (group_tag == global_tag_instances[absolute_index].group_tag &&
				csstricmp(name, tag_get_name(global_tag_instances[absolute_index].tag_index)) == 0)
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
	return g_cache_file_memory_globals.header ? g_cache_file_memory_globals.header->tags_header_size : 0;
}

bool valid_cache_files_address(void *address)
{
	long size = cache_files_get_total_tags_size();
	byte const *base = (byte const *)cache_file_globals_get_tag_cache_base_address();
	return address >= base && address <= base + size - 1;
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

				match_assert(THIS_FILE, 1238, group);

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

	match_assert(THIS_FILE, 1268, g_cache_file_memory_globals.tags_loaded);
	match_assert(THIS_FILE, 1269, global_tag_instances);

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

		tag_group_index = bsearch_elements(&key, g_cache_file_memory_globals.tags_header->tag_groups.get(), g_cache_file_memory_globals.tags_header->tag_group_count,
			sizeof(s_cache_file_tag_group), compare_cache_file_tag_groups, NULL);

		if (tag_group_index != NONE)
		{
			group = &g_cache_file_memory_globals.tags_header->tag_groups.get()[tag_group_index];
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

real cache_file_map_progress(e_scenario_type scenario_type, char const *map_name)
{
	return cache_file_map_progress_helper(scenario_type, map_name, _cache_file_progress_completed);
}

real cache_file_map_progress_estimated_megabytes_remaining(e_scenario_type scenario_type, char const *map_name)
{
	return cache_file_map_progress_helper(scenario_type, map_name, _cache_file_megabytes_remaining);
}

long cache_file_map_progress_estimated_miliseconds_remaining(e_scenario_type scenario_type, char const *map_name)
{
	return (long)cache_file_map_progress_helper(scenario_type, map_name, _cache_file_megabytes_remaining) / k_estimated_dvd_megabytes_per_second * k_milliseconds_per_second;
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
				match_unreachable(THIS_FILE, 1427);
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

/* ---------- map lifetime */

extern c_normal_allocation *g_normal_allocation;
void debug_free(void *pointer, char const *file, long line);
void cache_file_close(void);
void cache_file_sound_definitions_dispose_from_old_map(void);

void scenario_tags_unload(void)
{
	g_cache_file_memory_globals.header = NULL;
	cache_file_close();

	if (g_cache_file_memory_globals.debug_tag_name_offsets.count())
	{
		g_normal_allocation->c_normal_allocation::deallocate(g_cache_file_memory_globals.debug_tag_name_offsets.begin(), THIS_FILE, 923);
		g_cache_file_memory_globals.debug_tag_name_offsets.clear();
	}

	if (g_cache_file_memory_globals.debug_tag_name_strings_buffer.count())
	{
		g_normal_allocation->c_normal_allocation::deallocate(g_cache_file_memory_globals.debug_tag_name_strings_buffer.begin(), THIS_FILE, 929);
		g_cache_file_memory_globals.debug_tag_name_strings_buffer.clear();
	}

	g_cache_file_memory_globals.tags_loaded = false;
	global_tag_instances = NULL;
	global_tag_cache_base_address = NULL;

	cache_file_sound_definitions_dispose_from_old_map();

	debug_free(g_cache_file_memory_globals.tag_cache_base_address, THIS_FILE, 939);
	g_cache_file_memory_globals.tag_cache_base_address = NULL;
	g_cache_file_memory_globals.tags_header = NULL;
}

struct scenario_structure_bsp_reference
{
	long offset;
	long size;
	long address;
	unsigned long unused;
	tag_reference structure_bsp;
	tag_reference structure_lightmap;
};

extern bool g_geometry_cache_flushing;
void geometry_cache_load_structure_bsp(short structure_bsp_index, scenario_structure_bsp_reference *reference);
void geometry_cache_unload_structure_bsp(short structure_bsp_index, scenario_structure_bsp_reference *reference);
void geometry_cache_unload_tag(long tag_index);

bool scenario_structure_bsp_load(short structure_bsp_index, scenario_structure_bsp_reference *reference, bool precache_geometry)
{
	if (precache_geometry)
	{
		geometry_cache_load_structure_bsp(structure_bsp_index, reference);
	}

	return true;
}

void scenario_structure_bsp_unload(short structure_bsp_index, scenario_structure_bsp_reference *reference)
{
	g_geometry_cache_flushing = true;
	geometry_cache_unload_structure_bsp(structure_bsp_index, reference);
	geometry_cache_unload_tag(reference->structure_bsp.index);
	if (reference->structure_lightmap.index != NONE)
	{
		geometry_cache_unload_tag(reference->structure_lightmap.index);
	}
	g_geometry_cache_flushing = false;
}

/* ---------- shared resources */

inline unsigned long tag_get_group_tag(long tag_index)
{
	return cache_file_tag_instance_get(tag_index)->group_tag;
}

e_shared_resource_database_type cache_file_sound_get_shared_type(long tag_index)
{
	e_shared_resource_database_type type = _shared_resource_database_type_none;

	if (tag_index != NONE)
	{
		match_assert(THIS_FILE, 451, tag_get_group_tag(tag_index)==SOUND_DEFINITION_TAG);
		sound_definition const *sound = (sound_definition const *)tag_get(SOUND_DEFINITION_TAG, tag_index);
		type = _shared_resource_database_type_sound;
		if (sound_class_get(sound)->is_multilingual())
		{
			type = _shared_resource_database_type_sound_gestalt;
		}
		else if (TEST_BIT(sound->flags, 11))
		{
			type = _shared_resource_database_type_sound_alternate;
		}
	}

	return type;
}

e_shared_resource_database_type cache_file_tag_get_shared_type(long tag_index)
{
	e_shared_resource_database_type type = _shared_resource_database_type_none;

	if (tag_index != NONE)
	{
		switch (tag_get_group_tag(tag_index))
		{
		case BITMAP_GROUP_TAG:
			type = _shared_resource_database_type_bitmap;
			break;
		case SOUND_DEFINITION_TAG:
			type = cache_file_sound_get_shared_type(tag_index);
			break;
		case SOUND_CACHE_FILE_GESTALT_TAG:
			type = _shared_resource_database_type_sound_gestalt;
			break;
		}
	}

	return type;
}

e_shared_resource_database_type cache_file_offset_get_shared_type(long offset, long tag_index)
{
	e_shared_resource_database_type type = cache_file_tag_get_shared_type(tag_index);

	if (type != _shared_resource_database_type_none)
	{
		return type;
	}
	else
	{
		unsigned long bits = ((unsigned long)offset & k_cache_file_shared_type_mask) >> k_cache_file_shared_type_first_bit;
		switch (bits)
		{
		case 0:
			type = _shared_resource_database_type_none;
			break;
		case 1:
			type = _shared_resource_database_type_ui;
			break;
		case 2:
			type = _shared_resource_database_type_multiplayer;
			break;
		case 3:
			type = _shared_resource_database_type_single_player;
			break;
		default:
			match_assert(THIS_FILE, 124, 0);
		}
	}

	return type;
}

long cache_file_offset_make_not_shared(long offset, long tag_index)
{
	if (cache_file_tag_get_shared_type(tag_index) == _shared_resource_database_type_none)
	{
		offset = cache_file_offset_set_shared_type(offset, _shared_resource_database_type_none);
	}

	return offset;
}

/* ---------- compression blocks */

long s_cache_file_compression_info::get_block_index(long uncompressed_offset) const
{
	match_assert(THIS_FILE, 1474, uncompressed_offset >= 0);
	return (uncompressed_offset - m_base_offset) / m_block_size;
}

long s_cache_file_compression_info::get_block_offset(long uncompressed_offset) const
{
	match_assert(THIS_FILE, 1483, uncompressed_offset >= 0);
	return (uncompressed_offset - m_base_offset) % m_block_size;
}

s_cache_file_compression_block const *s_cache_file_compression_info::get_block(long uncompressed_offset) const
{
	long block_index = get_block_index(uncompressed_offset);
	return &m_blocks[block_index];
}

unsigned long s_cache_file_compression_info::get_blocks_size() const
{
	return m_block_count * (unsigned long)sizeof(s_cache_file_compression_block);
}

bool s_cache_file_compression_info::allocate_blocks(c_allocation_base *allocation)
{
	m_blocks = (s_cache_file_compression_block *)allocation->allocate(get_blocks_size(), THIS_FILE, 1500, "cache compression blocks", NULL, NULL);
	return m_blocks != NULL;
}

void s_cache_file_compression_info::free_blocks(c_allocation_base *allocation)
{
	if (m_blocks)
	{
		allocation->deallocate(m_blocks, THIS_FILE, 1508);
		m_blocks = NULL;
	}
}

bool s_cache_file_header::initialize_compression()
{
	bool success = true;

	compression_info.m_blocks = NULL;
	if (is_compressed())
	{
		success = compression_info.allocate_blocks(g_normal_allocation);
	}

	return success;
}

void s_cache_file_header::dispose_compression()
{
	if (is_compressed())
	{
		compression_info.free_blocks(g_normal_allocation);
	}
}

bool shared_resource_database_type_is_resource_file(e_shared_resource_database_type type)
{
	return type >= _shared_resource_database_type_bitmap && type <= _shared_resource_database_type_sound_alternate;
}
