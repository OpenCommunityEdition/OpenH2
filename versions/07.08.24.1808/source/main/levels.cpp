/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "game/game_globals.h"
#ifndef TAG_BUILD
#include "interface/user_interface_guide.h"
#endif
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/map_manager.h"
#include "memory/crc.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "scenario/scenario.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <stddef.h>
#include <stdlib.h>
#include <windows.h>

/* ---------- constants */

#define THIS_FILE "..\\main\\levels.cpp"

enum
{
	k_maximum_campaign_levels = 20,
	k_maximum_multiplayer_levels = 50,
	k_maximum_level_patches = 64
};

/* ---------- types */

/* nothing in the tools fills these; the names are guesses */
struct s_level_patch
{
	e_map_id map_id;
	unsigned long checksum;
};

/* ---------- prototypes */

static s_campaign_runtime_level_definition const *levels_get_runtime_level_from_path(wchar_t const *path);
static s_multiplayer_ui_level_definition *levels_get_multiplayer_ui_level_internal(e_map_id map_id);

static s_ui_levels_definition *ui_get_level_definitions(void);
static s_runtime_levels_definition const *runtime_get_level_definitions(void);
static s_campaign_definition const *ui_global_get_campaign(long campaign_index);
static s_campaign_ui_level_definition const *ui_global_get_campaign_level(long level_index);
static s_multiplayer_ui_level_definition *ui_global_get_multiplayer_level(long level_index);
static s_campaign_runtime_level_definition *runtime_global_get_campaign_level(long level_index);

static void build_campaign_map_handles(s_data_array *map_handles, e_campaign_id campaign_id);
static void build_multiplayer_map_handles(s_data_array *map_handles);
static bool sort_level_indices(long a, long b, void const *compare_data);
static long compare_level_indices(long a, long b, void const *compare_data);
static void sort_and_build_level_handles(s_data_array *map_handles, e_map_id *map_ids, long map_count, bool multiplayer);
static int __cdecl sort_multiplayer_map(void const *a, void const *b);

/* ---------- globals */

s_data_array *g_multiplayer_map_handles = NULL;
s_data_array *g_single_player_map_handles = NULL;

static s_level_patch g_level_patches[k_maximum_level_patches];

/* ---------- code */

void levels_initialize(void)
{
	match_assert(THIS_FILE, 85, g_single_player_map_handles==NULL);
	g_single_player_map_handles = data_new("level handles", k_maximum_campaign_levels, sizeof(s_level_handle_datum), 0, THIS_FILE, 86, g_normal_allocation);
	match_assert(THIS_FILE, 87, g_single_player_map_handles!=NULL);

	match_assert(THIS_FILE, 89, g_multiplayer_map_handles==NULL);
	g_multiplayer_map_handles = data_new("multiplayer level handles", k_maximum_multiplayer_levels, sizeof(s_level_handle_datum), 0, THIS_FILE, 90, g_normal_allocation);
	match_assert(THIS_FILE, 91, g_multiplayer_map_handles!=NULL);

	for (unsigned long patch_index = 0; patch_index < k_maximum_level_patches; patch_index++)
	{
		g_level_patches[patch_index].map_id = _map_id_none;
		g_level_patches[patch_index].checksum = 0;
	}
}

void levels_dispose(void)
{
	if (g_multiplayer_map_handles)
	{
		data_dispose(g_multiplayer_map_handles, THIS_FILE, 107);
		g_multiplayer_map_handles = NULL;
	}

	if (g_single_player_map_handles)
	{
		data_dispose(g_single_player_map_handles, THIS_FILE, 113);
		g_single_player_map_handles = NULL;
	}
}

bool verify_patch_file_header(s_scenario_patch_file_header const *header)
{
	return header && header->version == k_scenario_patch_file_version && header->patch_count > 0;
}

bool verify_patch_file(s_scenario_patch_file *patch_file)
{
	bool valid = true;

	valid = valid && patch_file->version == k_scenario_patch_file_version;

	if (valid)
	{
		unsigned long saved_checksum = patch_file->checksum;
		unsigned long calculated_checksum = 0;

		patch_file->checksum = 0;
		crc_new(&calculated_checksum);
		crc_checksum_buffer(&calculated_checksum, patch_file, sizeof(s_scenario_patch_file));
		valid = saved_checksum == calculated_checksum;
		patch_file->checksum = saved_checksum;
	}

	return valid;
}

bool levels_patch_checksum_matches(e_map_id id, unsigned long checksum)
{
	bool result = false;

	match_assert(THIS_FILE, 160, id!=_map_id_none);

	for (unsigned long patch_index = 0; patch_index < k_maximum_level_patches; patch_index++)
	{
		if (g_level_patches[patch_index].map_id == id)
		{
			result = g_level_patches[patch_index].checksum == checksum;
			break;
		}
		else if (g_level_patches[patch_index].map_id == _map_id_none)
		{
			break;
		}
	}

	return result;
}

void levels_initialize_for_new_map(void)
{
	data_make_valid(g_single_player_map_handles);
	data_make_valid(g_multiplayer_map_handles);

	build_campaign_map_handles(g_single_player_map_handles, _campaign_id_default);
	build_multiplayer_map_handles(g_multiplayer_map_handles);
}

void levels_dispose_from_old_map(void)
{
	data_make_invalid(g_single_player_map_handles);
	data_make_invalid(g_multiplayer_map_handles);
}

long levels_get_campaign_count(void)
{
	return 1;
}

s_campaign_definition const *levels_get_campaign_by_id(e_campaign_id campaign_id)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_campaign_definition const *result = NULL;

	if (ui_level_definitions != NULL)
	{
		/* the count is that of the levels, not of the campaigns */
		for (long i = 0; i < ui_level_definitions->campaign_levels.count; i++)
		{
			s_campaign_definition const *campaign = ui_global_get_campaign(i);

			match_assert(THIS_FILE, 412, campaign);

			if (campaign->campaign_id == campaign_id)
			{
				result = campaign;
				break;
			}
		}
	}

	return result;
}

s_campaign_ui_level_definition const *levels_get_ui_campaign_map(e_campaign_id campaign_id, e_map_id map_id)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_campaign_ui_level_definition const *result = NULL;

	if (ui_level_definitions != NULL)
	{
		for (long i = 0; i < ui_level_definitions->campaign_levels.count; i++)
		{
			s_campaign_ui_level_definition const *level = ui_global_get_campaign_level(i);

			match_assert(THIS_FILE, 438, level);

			if (level->map_id == map_id)
			{
				result = level;
				break;
			}
		}
	}

	return result;
}

s_campaign_runtime_level_definition const *levels_get_runtime_campaign_map(e_campaign_id campaign_id, e_map_id map_id)
{
	s_runtime_levels_definition const *runtime_level_definitions = runtime_get_level_definitions();
	s_campaign_runtime_level_definition const *result = NULL;

	if (runtime_level_definitions != NULL)
	{
		for (long i = 0; i < runtime_level_definitions->campaign_levels.count; i++)
		{
			s_campaign_runtime_level_definition const *level = runtime_global_get_campaign_level(i);

			match_assert(THIS_FILE, 465, level);

			if (level->map_id == map_id && level->campaign_id == campaign_id)
			{
				result = level;
				break;
			}
		}
	}

	return result;
}

e_campaign_id levels_get_campaign_id_from_path(wchar_t const *path)
{
	s_campaign_runtime_level_definition const *level_data = levels_get_runtime_level_from_path(path);
	e_campaign_id campaign_id = _campaign_id_none;

	if (level_data != NULL)
	{
		campaign_id = level_data->campaign_id;
	}

	return campaign_id;
}

static s_campaign_runtime_level_definition const *levels_get_runtime_level_from_path(wchar_t const *path)
{
	s_runtime_levels_definition const *runtime_level_definitions = runtime_get_level_definitions();
	s_campaign_runtime_level_definition const *result = NULL;

	if (runtime_level_definitions != NULL)
	{
		for (long i = 0; i < runtime_level_definitions->campaign_levels.count; i++)
		{
			s_campaign_runtime_level_definition const *level = runtime_global_get_campaign_level(i);

			wchar_t level_path[k_level_path_length];

			if (!MultiByteToWideChar(CP_UTF8, 0, level->scenario_file, -1, level_path, NUMBEROF(level_path)))
			{
				match_assert(THIS_FILE, 494, false);

				return NULL;
			}

			if (wcscmp(tag_name_strip_path(level_path), tag_name_strip_path(path)) == 0)
			{
				result = level;
				break;
			}
		}
	}

	return result;
}

e_map_id levels_get_map_id_from_path(wchar_t const *path)
{
	s_campaign_runtime_level_definition const *level = levels_get_runtime_level_from_path(path);
	e_map_id result = _map_id_none;

	if (level != NULL)
	{
		result = level->map_id;
	}

	return result;
}

e_map_id levels_get_campaign_next_map_id(e_campaign_id campaign_id, e_map_id map_id)
{
	s_runtime_levels_definition const *runtime_level_definitions = runtime_get_level_definitions();
	e_map_id next_map_id = _map_id_none;

	if (runtime_level_definitions != NULL)
	{
		for (long map_index = 0; map_index < runtime_level_definitions->campaign_levels.count; map_index++)
		{
			s_campaign_runtime_level_definition const *campaign_level = runtime_global_get_campaign_level(map_index);

			match_assert(THIS_FILE, 553, campaign_level);

			if (campaign_level->campaign_id == campaign_id && campaign_level->map_id > map_id)
			{
				if (next_map_id == _map_id_none)
				{
					next_map_id = campaign_level->map_id;
				}
				else if (campaign_level->map_id < next_map_id)
				{
					next_map_id = campaign_level->map_id;
				}
			}
		}
	}

	return next_map_id;
}

e_map_id levels_get_campaign_highest_map_id(e_campaign_id campaign_id)
{
	s_runtime_levels_definition const *runtime_level_definitions = runtime_get_level_definitions();
	e_map_id result = _map_id_none;

	if (runtime_level_definitions != NULL)
	{
		for (long i = 0; i < runtime_level_definitions->campaign_levels.count; i++)
		{
			s_campaign_runtime_level_definition const *campaign_level = runtime_global_get_campaign_level(i);

			match_assert(THIS_FILE, 583, campaign_level);

			if (campaign_level->campaign_id == campaign_id && campaign_level->map_id != _map_id_none)
			{
				result = MAX(result, campaign_level->map_id);
			}
		}
	}

	return result;
}

e_map_id levels_get_default_multiplayer_map_id(void)
{
	e_map_id map_id = _map_id_none;
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();

	if (ui_level_definitions != NULL)
	{
		for (long i = 0; i < ui_level_definitions->multiplayer_levels.count; i++)
		{
			s_multiplayer_ui_level_definition const *multiplayer_level = ui_global_get_multiplayer_level(i);

			match_assert(THIS_FILE, 608, multiplayer_level);

			if (multiplayer_level->map_id != _map_id_none && (map_id == _map_id_none || multiplayer_level->map_id < map_id))
			{
				map_id = multiplayer_level->map_id;
			}
		}
	}

	return map_id;
}

static s_multiplayer_ui_level_definition *levels_get_multiplayer_ui_level_internal(e_map_id map_id)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_multiplayer_ui_level_definition *result = NULL;

	if (ui_level_definitions != NULL)
	{
		for (long i = 0; i < ui_level_definitions->multiplayer_levels.count; i++)
		{
			s_multiplayer_ui_level_definition *level = ui_global_get_multiplayer_level(i);

			match_assert(THIS_FILE, 636, level);

			if (level->map_id == map_id)
			{
				result = level;
				break;
			}
		}
	}

	return result;
}

bool levels_get_multiplayer_level_from_map_id(s_map_id const *map_id, s_multiplayer_map_level_definition *out_level_definition)
{
	map_descriptor *map_details;

	match_assert(THIS_FILE, 653, out_level_definition!=NULL);

	csmemset(out_level_definition, 0, sizeof(*out_level_definition));
	map_details = NULL;

	if (!g_map_manager.get_map_details(map_id, &map_details))
	{
		return false;
	}

	csmemcpy(out_level_definition->name, map_details->name, sizeof(map_details->name));
	csmemcpy(out_level_definition->scenario_file, map_details->file_path, sizeof(out_level_definition->scenario_file));
	csmemcpy(out_level_definition->maximum_teams, map_details->maximum_teams, sizeof(out_level_definition->maximum_teams));
#ifdef TAG_BUILD
	csmemcpy(out_level_definition->description, map_details->description, sizeof(out_level_definition->description));
#else
	if (user_interface_guide_get()->has_user_created_content_privilege())
	{
		csmemcpy(out_level_definition->description, map_details->description, sizeof(out_level_definition->description));
	}
#endif

	return true;
}

s_multiplayer_ui_level_definition const *levels_get_multiplayer_ui_level(e_map_id map_id)
{
	return levels_get_multiplayer_ui_level_internal(map_id);
}

static s_ui_levels_definition *ui_get_level_definitions(void)
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_ui_levels_definition *result = GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, ui_levels, 0, s_ui_levels_definition);

	return result;
}

static s_runtime_levels_definition const *runtime_get_level_definitions(void)
{
	s_runtime_levels_definition const *result = NULL;
	scenario *scenario = global_scenario_try_and_get();

	if (scenario != NULL)
	{
		s_game_globals *game_globals = scenario_get_game_globals();

		if (game_globals != NULL)
		{
			result = GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, runtime_levels, 0, s_runtime_levels_definition const);
		}
	}

	return result;
}

static s_campaign_definition const *ui_global_get_campaign(long campaign_index)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_campaign_definition const *result = NULL;

	if (ui_level_definitions != NULL && ui_level_definitions->campaigns.count > 0)
	{
		result = TAG_BLOCK_GET_ELEMENT(&ui_level_definitions->campaigns, campaign_index, s_campaign_definition);
	}

	return result;
}

static s_campaign_ui_level_definition const *ui_global_get_campaign_level(long level_index)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_campaign_ui_level_definition const *result = NULL;

	if (ui_level_definitions != NULL && ui_level_definitions->campaign_levels.count > 0)
	{
		result = TAG_BLOCK_GET_ELEMENT(&ui_level_definitions->campaign_levels, level_index, s_campaign_ui_level_definition);
	}

	return result;
}

static s_multiplayer_ui_level_definition *ui_global_get_multiplayer_level(long level_index)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_multiplayer_ui_level_definition *result = NULL;

	if (ui_level_definitions != NULL && ui_level_definitions->multiplayer_levels.count > 0)
	{
		result = TAG_BLOCK_GET_ELEMENT(&ui_level_definitions->multiplayer_levels, level_index, s_multiplayer_ui_level_definition);
	}

	return result;
}

static s_campaign_runtime_level_definition *runtime_global_get_campaign_level(long level_index)
{
	s_runtime_levels_definition const *runtime_level_definitions = runtime_get_level_definitions();
	s_campaign_runtime_level_definition *result = NULL;

	if (runtime_level_definitions != NULL && runtime_level_definitions->campaign_levels.count > 0)
	{
		result = TAG_BLOCK_GET_ELEMENT(&runtime_level_definitions->campaign_levels, level_index, s_campaign_runtime_level_definition);
	}

	return result;
}

s_data_array *levels_get_campaign_map_handles(e_campaign_id campaign_id)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_data_array *result = NULL;

	if (ui_level_definitions != NULL)
	{
		result = g_single_player_map_handles;
	}

	return result;
}

s_data_array *levels_get_multiplayer_map_handles(void)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_data_array *result = NULL;

	if (ui_level_definitions != NULL)
	{
		result = g_multiplayer_map_handles;
	}

	return result;
}

static void build_campaign_map_handles(s_data_array *map_handles, e_campaign_id campaign_id)
{
	s_runtime_levels_definition const *runtime_level_definitions = runtime_get_level_definitions();
	e_map_id levels[k_maximum_campaign_levels];
	long count = 0;

	if (runtime_level_definitions != NULL)
	{
		for (long i = 0; i < runtime_level_definitions->campaign_levels.count; i++)
		{
			s_campaign_runtime_level_definition const *campaign_level = runtime_global_get_campaign_level(i);

			match_assert(THIS_FILE, 831, campaign_level);

			if (campaign_level->campaign_id == campaign_id && campaign_level->map_id != _map_id_none)
			{
				levels[count] = campaign_level->map_id;
				count++;
			}
		}
	}

	sort_and_build_level_handles(map_handles, levels, count, false);
}

static void build_multiplayer_map_handles(s_data_array *map_handles)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	e_map_id levels[k_maximum_multiplayer_levels];
	long count = 0;
	c_static_stack<long, k_maximum_multiplayer_levels> unlockable_levels;

	if (ui_level_definitions != NULL)
	{
		for (long i = 0; i < ui_level_definitions->multiplayer_levels.count; i++)
		{
			s_multiplayer_ui_level_definition const *multiplayer_level = ui_global_get_multiplayer_level(i);

			match_assert(THIS_FILE, 877, multiplayer_level);

			if (multiplayer_level->map_id != _map_id_none)
			{
				levels[count] = multiplayer_level->map_id;
				count++;

				if (multiplayer_level->flags.test(_multiplayer_ui_level_requires_unlock_bit))
				{
					unlockable_levels.push_back(multiplayer_level->map_id);
				}
			}
		}
	}

	sort_and_build_level_handles(map_handles, levels, count, true);
	qsort_4byte(unlockable_levels.get_elements(), unlockable_levels.count(), sort_level_indices, NULL);

	{
		c_data_iterator<s_level_handle_datum> map_iterator;

		map_iterator.begin(map_handles);
		while (map_iterator.next())
		{
			s_level_handle_datum *level_handle = map_iterator.get_datum();

			if (bsearch_4byte(level_handle->map_id, unlockable_levels.get_elements(), unlockable_levels.count(), compare_level_indices, NULL) != NONE)
			{
				level_handle->requires_unlock = true;
			}
		}
	}
}

static bool sort_level_indices(long a, long b, void const *compare_data)
{
	bool result = a > b;

	return result;
}

static long compare_level_indices(long a, long b, void const *compare_data)
{
	return a - b;
}

static void sort_and_build_level_handles(s_data_array *map_handles, e_map_id *map_ids, long map_count, bool multiplayer)
{
	if (multiplayer)
	{
		qsort(map_ids, map_count, sizeof(e_map_id), sort_multiplayer_map);
	}
	else
	{
		qsort_4byte(map_ids, map_count, sort_level_indices, NULL);
	}

	data_delete_all(map_handles);

	for (long i = 0; i < map_count; i++)
	{
		long datum_index = datum_new(map_handles);

		match_assert(THIS_FILE, 935, datum_index != NONE);

		if (datum_index != NONE)
		{
			s_level_handle_datum *level_handle = DATUM_GET(map_handles, datum_index, s_level_handle_datum);

			level_handle->map_id = map_ids[i];
		}
	}
}

char const *levels_get_path(e_campaign_id campaign_id, e_map_id map_id)
{
	char const *path = NULL;

	if (campaign_id == _campaign_id_none)
	{
		s_multiplayer_ui_level_definition const *level_data = levels_get_multiplayer_ui_level(map_id);

		if (level_data != NULL)
		{
			path = level_data->scenario_file;
		}
	}
	else
	{
		s_campaign_runtime_level_definition const *level_data = levels_get_runtime_campaign_map(campaign_id, map_id);

		if (level_data != NULL)
		{
			path = level_data->scenario_file;
		}
	}

	return path;
}

static int __cdecl sort_multiplayer_map(void const *a, void const *b)
{
	e_map_id id_a = *(e_map_id const *)a;
	e_map_id id_b = *(e_map_id const *)b;
	s_multiplayer_ui_level_definition const *level_data_a = levels_get_multiplayer_ui_level(id_a);
	s_multiplayer_ui_level_definition const *level_data_b = levels_get_multiplayer_ui_level(id_b);
	int result;

	match_assert(THIS_FILE, 984, level_data_a && level_data_b);

	if (level_data_a->sort_order > level_data_b->sort_order)
	{
		result = 1;
	}
	else if (level_data_a->sort_order < level_data_b->sort_order)
	{
		result = -1;
	}
	else
	{
		result = 0;
	}

	return result;
}
