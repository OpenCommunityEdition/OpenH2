/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#ifdef OPENH2_NATIVE
/* port: verify level tables in loaded tag storage. */
#include "cache/cache_file_tag_blocks.h"
#include <stdexcept>
#endif
#include "cache/texture_cache.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "game/game_globals.h"
#include "interface/user_interface.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "memory/crc.h"
#include "memory/data.h"
#include "memory/secure_signature.h"
#include "memory/static_arrays.h"
#include "networking/online/online_content_download_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "scenario/scenario.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <stddef.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\main\\levels.cpp"

enum
{
	k_maximum_campaign_levels = 20,
	k_maximum_multiplayer_levels = 50,
	k_maximum_downloaded_map_checksums = 64,
	k_scenario_patch_block_size = 1024
};

/* ---------- types */

struct s_downloaded_map_checksum
{
	e_map_id map_id;
	unsigned long checksum;
};

typedef char t_scenario_patch_file_layout[
	sizeof(s_scenario_patch_file_header) == 8 && sizeof(s_scenario_patch_file) == 0x2D400 &&
	sizeof(s_scenario_patch_file) % k_scenario_patch_block_size == 0 &&
	offsetof(s_scenario_patch_file, map_checksum) == 0x10C && offsetof(s_scenario_patch_file, map_id) == 0x110 &&
	offsetof(s_scenario_patch_file, flags) == 0xC5C && offsetof(s_scenario_patch_file, bitmap_pixels) == 0xC70 ? 1 : -1];

/* ---------- prototypes */

static void handle_downloaded_maps(void);
static bool handle_downloaded_map(s_downloaded_content const *content);
static bool verify_downloaded_patch_signature(s_file_reference *file, s_downloaded_content const *content);
static bool apply_patch(s_downloaded_content const *content, s_scenario_patch_file *patch_file);
static void store_downloaded_map_checksum(e_map_id id, unsigned long checksum);

static s_campaign_runtime_level_definition const *levels_get_runtime_level_from_path(char const *path);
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
static s_downloaded_map_checksum g_downloaded_map_checksums[k_maximum_downloaded_map_checksums];

/* ---------- code */

void levels_initialize(void)
{
	match_assert(THIS_FILE, 69, g_single_player_map_handles==NULL);
	g_single_player_map_handles = data_new("level handles", k_maximum_campaign_levels, sizeof(s_level_handle_datum), 0, THIS_FILE, 70, g_normal_allocation);
	match_assert(THIS_FILE, 71, g_single_player_map_handles!=NULL);

	match_assert(THIS_FILE, 73, g_multiplayer_map_handles==NULL);
	g_multiplayer_map_handles = data_new("multiplayer level handles", k_maximum_multiplayer_levels, sizeof(s_level_handle_datum), 0, THIS_FILE, 74, g_normal_allocation);
	match_assert(THIS_FILE, 75, g_multiplayer_map_handles!=NULL);

	for (long index = 0; index < NUMBEROF(g_downloaded_map_checksums); index++)
	{
		g_downloaded_map_checksums[index].map_id = _map_id_none;
		g_downloaded_map_checksums[index].checksum = 0;
	}
}

void levels_dispose(void)
{
	if (g_multiplayer_map_handles)
	{
		data_dispose(g_multiplayer_map_handles, THIS_FILE, 91);
		g_multiplayer_map_handles = NULL;
	}

	if (g_single_player_map_handles)
	{
		data_dispose(g_single_player_map_handles, THIS_FILE, 97);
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

bool levels_verify_downloaded_map_checksum(e_map_id id, unsigned long checksum)
{
	bool valid = false;
	match_assert(THIS_FILE, 144, id!=_map_id_none);

	for (long index = 0; index < NUMBEROF(g_downloaded_map_checksums); index++)
	{
		if (g_downloaded_map_checksums[index].map_id == id)
		{
			valid = g_downloaded_map_checksums[index].checksum == checksum;
			break;
		}
		if (g_downloaded_map_checksums[index].map_id == _map_id_none)
		{
			break;
		}
	}
	return valid;
}

void levels_initialize_for_new_map(void)
{
#ifdef OPENH2_NATIVE
	/* port: downloaded levels fill existing slots. Check both tables before
	   patching slots or publishing either set of map handles. */
	s_game_globals const *game_globals = scenario_get_game_globals();
	if (!game_globals ||
		!cache_file_tag_block_valid<s_runtime_levels_definition>(game_globals->runtime_levels) ||
		!cache_file_tag_block_valid<s_ui_levels_definition>(game_globals->ui_levels))
		throw std::runtime_error("Invalid level definitions");

	s_runtime_levels_definition const *runtime = runtime_get_level_definitions();
	if (runtime && (runtime->campaign_levels.count > k_maximum_campaign_levels ||
		!cache_file_tag_block_valid<s_campaign_runtime_level_definition>(runtime->campaign_levels)))
		throw std::runtime_error("Invalid campaign levels");

	s_ui_levels_definition const *ui = ui_get_level_definitions();
	if (ui && (ui->multiplayer_levels.count > k_maximum_multiplayer_levels ||
		!cache_file_tag_block_valid<s_multiplayer_ui_level_definition>(ui->multiplayer_levels)))
		throw std::runtime_error("Invalid multiplayer levels");
#endif
	data_make_valid(g_single_player_map_handles);
	data_make_valid(g_multiplayer_map_handles);

	handle_downloaded_maps();

	build_campaign_map_handles(g_single_player_map_handles, _campaign_id_default);
	build_multiplayer_map_handles(g_multiplayer_map_handles);
}

static void handle_downloaded_maps(void)
{
	scenario *scenario = global_scenario_get();

	user_interface_set_bad_download_flag(false);

	if (scenario->type == _scenario_type_main_menu)
	{
		s_downloaded_content_find *find_handle;
		s_downloaded_content content;

		for (bool found = downloaded_content_find_first(&find_handle, &content); found; found = downloaded_content_find_next(find_handle, &content))
		{
			bool success = handle_downloaded_map(&content);

			if (!success)
			{
				user_interface_set_bad_download_flag(true);
			}
		}
	}
}

static bool handle_downloaded_map(s_downloaded_content const *content)
{
	bool success = false;
	s_file_reference file_reference;

	file_reference_create_from_path(&file_reference, content->content_dir.get_string(), true);
	file_reference_set_name(&file_reference, "patch_v3.lvl");

	if (file_exists(&file_reference))
	{
		unsigned long error;
		success = file_open(&file_reference, FLAG(_permission_read_bit), &error);
		if (success)
		{
			s_scenario_patch_file_header header;
			success = verify_downloaded_patch_signature(&file_reference, content);
			if (success)
			{
				success = file_read(&file_reference, sizeof(header), false, &header);
			}

			if (success)
			{
				success = verify_patch_file_header(&header);
				for (long index = 0; index < header.patch_count && success; index++)
				{
					s_scenario_patch_file patch;
					success = file_read(&file_reference, sizeof(patch), false, &patch);
					if (success)
					{
						success = verify_patch_file(&patch);
					}
					if (success)
					{
						success = apply_patch(content, &patch);
					}
				}
			}

			file_close(&file_reference);
		}
	}

	return success;
}

static bool verify_downloaded_patch_signature(s_file_reference *file, s_downloaded_content const *content)
{
	bool success = false;
	if (secure_signature_process_begin(FLAG(_secure_signature_content_bit)))
	{
		s_scenario_patch_file_header header;
		s_secure_signature signature;
		byte buffer[k_scenario_patch_block_size];

		if (file_read(file, sizeof(header), false, &header) &&
			secure_signature_process_update(sizeof(header), (byte *)&header))
		{
			long block_count = header.patch_count * sizeof(s_scenario_patch_file) / sizeof(buffer);
			success = true;
			for (long block_index = 0; block_index < block_count && success; block_index++)
			{
				success = file_read(file, sizeof(buffer), false, buffer);
				if (success)
				{
					success = secure_signature_process_update(sizeof(buffer), buffer);
				}
			}
		}

		bool finished = secure_signature_process_end(&signature);
		success = success && finished;
		if (success)
		{
			s_secure_signature expected_signature;
			char file_name[260];
			success = false;
			if (secure_signature_get_content_signature(content,
				file_reference_get_name(file, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), file_name), &expected_signature) &&
				csmemcmp(&signature, &expected_signature, sizeof(signature)) == 0)
			{
				success = true;
			}
		}
	}

	file_set_position(file, 0, false);
	return success;
}

static void store_downloaded_map_checksum(e_map_id id, unsigned long checksum)
{
	long index;
	for (index = 0; index < NUMBEROF(g_downloaded_map_checksums); index++)
	{
		if (g_downloaded_map_checksums[index].map_id == id || g_downloaded_map_checksums[index].map_id == _map_id_none)
		{
			break;
		}
	}

	if (index != NUMBEROF(g_downloaded_map_checksums) && index != NONE)
	{
		g_downloaded_map_checksums[index].map_id = id;
		g_downloaded_map_checksums[index].checksum = checksum;
	}
	else
	{
		error(_error_silent, "no more slots to store DLC map checksums!");
	}
}

static bool apply_patch(s_downloaded_content const *content, s_scenario_patch_file *patch_file)
{
	bool success = false;

	if (patch_file->scenario_type == _scenario_type_multiplayer)
	{
		s_multiplayer_ui_level_definition *level = NULL;

		success = true;

		if (success)
		{
			success = verify_patch_file(patch_file);
		}

		if (success)
		{
			level = levels_get_multiplayer_ui_level_internal(patch_file->map_id);

			if (level == NULL)
			{
				level = levels_get_multiplayer_ui_level_internal(_map_id_none);
			}

			if (level == NULL)
			{
				error(_error_silent, "apply_patch failed to find an empty slot");
				success = false;
			}
		}

		if (success && level != NULL)
		{
			tag_reference bitmap_tag = level->bitmap;

			cache_files_enable_write_range(level, sizeof(s_multiplayer_ui_level_definition));
			csmemset(level, 0, sizeof(s_multiplayer_ui_level_definition));

			csmemcpy(level->description, patch_file->description, sizeof(level->description));
			level->flags = patch_file->flags;
			level->map_id = patch_file->map_id;
			csmemcpy(level->maximum_teams, patch_file->maximum_teams, sizeof(level->maximum_teams));
			csmemcpy(level->name, patch_file->name, sizeof(level->name));
			csmemcpy(level->scenario_file, patch_file->scenario_file, sizeof(level->scenario_file));
			level->sort_order = patch_file->sort_order;
			level->bitmap = bitmap_tag;

			{
				struct bitmap_group *bitmap_group = bitmap_group_get(level->bitmap.index);
				bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, 0, bitmap_data);
				void *pixels = NULL;
				long pitch;

				texture_cache_bitmap_high_resolution_load(bitmap);
				texture_cache_bitmap_permanently_lock(bitmap);

				pixels = rasterizer_texture_lock(bitmap, _rasterizer_texture_lock_no_overwrite, &pitch);
				if (pixels != NULL)
				{
					void *destination_row = pixels;
					void const *source_row = patch_file->bitmap_pixels;

					for (long row = 0; row < k_level_bitmap_height; row++)
					{
						long row_size = sizeof(patch_file->bitmap_pixels[0]);

						csmemcpy(destination_row, source_row, row_size);
						source_row = offset_pointer(source_row, row_size);
						destination_row = offset_pointer(destination_row, pitch);
					}

					rasterizer_texture_unlock(bitmap);
				}
			}

			{
				c_static_string<260> path;

				path.print("%s\\%s", content->content_dir.get_string(), tag_name_strip_path(patch_file->scenario_file));
				csstrnzcpy(level->scenario_file, path.get_string(), sizeof(level->scenario_file));
			}

			store_downloaded_map_checksum(patch_file->map_id, patch_file->map_checksum);
		}
	}

	return success;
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

			if (level->map_id == map_id && level->campaign_id == campaign_id)
			{
				result = level;
				break;
			}
		}
	}

	return result;
}

e_campaign_id levels_get_campaign_id_from_path(char const *path)
{
	s_campaign_runtime_level_definition const *level_data = levels_get_runtime_level_from_path(path);
	e_campaign_id campaign_id = _campaign_id_none;

	if (level_data != NULL)
	{
		campaign_id = level_data->campaign_id;
	}

	return campaign_id;
}

static s_campaign_runtime_level_definition const *levels_get_runtime_level_from_path(char const *path)
{
	s_runtime_levels_definition const *runtime_level_definitions = runtime_get_level_definitions();
	s_campaign_runtime_level_definition const *result = NULL;

	if (runtime_level_definitions != NULL)
	{
		for (long i = 0; i < runtime_level_definitions->campaign_levels.count; i++)
		{
			s_campaign_runtime_level_definition const *level = runtime_global_get_campaign_level(i);

			if (strcmp_debug(tag_name_strip_path(level->scenario_file), tag_name_strip_path(path)) == 0)
			{
				result = level;
				break;
			}
		}
	}

	return result;
}

e_map_id levels_get_map_id_from_path(char const *path)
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
			s_multiplayer_ui_level_definition const *level_data = ui_global_get_multiplayer_level(i);

			if (level_data->map_id != _map_id_none && (map_id == _map_id_none || level_data->map_id < map_id))
			{
				map_id = level_data->map_id;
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

			if (level->map_id == map_id)
			{
				result = level;
				break;
			}
		}
	}

	return result;
}

s_multiplayer_ui_level_definition const *levels_get_multiplayer_ui_level(e_map_id map_id)
{
	return levels_get_multiplayer_ui_level_internal(map_id);
}

static s_ui_levels_definition *ui_get_level_definitions(void)
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_ui_levels_definition *result = game_globals->ui_levels.count ? TAG_BLOCK_GET_ELEMENT(&game_globals->ui_levels, 0, s_ui_levels_definition) : NULL;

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
			result = game_globals->runtime_levels.count ? TAG_BLOCK_GET_ELEMENT(&game_globals->runtime_levels, 0, s_runtime_levels_definition) : NULL;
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
	e_map_id map_ids[k_maximum_multiplayer_levels];
	long count = 0;
	c_static_stack<long, k_maximum_multiplayer_levels> unlockable_levels;

	if (ui_level_definitions != NULL)
	{
		for (long i = 0; i < ui_level_definitions->multiplayer_levels.count; i++)
		{
			s_multiplayer_ui_level_definition const *multiplayer_level = ui_global_get_multiplayer_level(i);

			if (multiplayer_level->map_id != _map_id_none)
			{
				map_ids[count] = multiplayer_level->map_id;
				count++;

				if (multiplayer_level->flags.test(_multiplayer_ui_level_requires_unlock_bit))
				{
					unlockable_levels.push_back(multiplayer_level->map_id);
				}
			}
		}
	}

	sort_and_build_level_handles(map_handles, map_ids, count, true);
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

		match_assert(THIS_FILE, 877, datum_index != NONE);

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
