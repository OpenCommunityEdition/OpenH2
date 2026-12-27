#ifndef __LEVELS_H__
#define __LEVELS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/crypto_windows.h"

/* ---------- constants */

enum e_campaign_id
{
	_campaign_id_none = NONE,
	_campaign_id_default = 1
};

/* The other ids come from the scenarios. */
enum e_map_id
{
	_map_id_use_scenario_path = -2,
	_map_id_none = NONE,
	_map_id_first = 1,
	_map_id_first_coop = 105
};

/* ---------- types */

/* One of the maps in the user's folder. The name of the type is ours, an assertion of c_map_manager has `in_map_id`. */
struct s_map_id
{
	wchar_t map_name[32];
	crypto_hash hash;
};

/* What levels_get_campaign_map_handles and levels_get_multiplayer_map_handles return. */
struct s_level_handle_datum
{
	short identifier;
	bool requires_unlock;
	e_map_id map_id;
};

/* ---------- forward declarations */

struct s_campaign_definition;
struct s_campaign_runtime_level_definition;
struct s_campaign_ui_level_definition;
struct s_multiplayer_map_level_definition;
struct s_multiplayer_ui_level_definition;
struct s_data_array;
struct s_scenario_patch_file;
struct s_scenario_patch_file_header;

/* ---------- prototypes */

bool verify_patch_file_header(s_scenario_patch_file_header const *header);
bool verify_patch_file(s_scenario_patch_file *patch_file);
void levels_initialize(void);
void levels_dispose(void);
bool levels_patch_checksum_matches(e_map_id id, unsigned long checksum);
void levels_initialize_for_new_map(void);
void levels_dispose_from_old_map(void);
long levels_get_campaign_count(void);
s_campaign_definition const *levels_get_campaign_by_id(e_campaign_id campaign_id);
s_campaign_ui_level_definition const *levels_get_ui_campaign_map(e_campaign_id campaign_id, e_map_id map_id);
s_campaign_runtime_level_definition const *levels_get_runtime_campaign_map(e_campaign_id campaign_id, e_map_id map_id);
e_campaign_id levels_get_campaign_id_from_path(wchar_t const *path);
e_map_id levels_get_map_id_from_path(wchar_t const *path);
e_map_id levels_get_campaign_next_map_id(e_campaign_id campaign_id, e_map_id map_id);
e_map_id levels_get_campaign_highest_map_id(e_campaign_id campaign_id);
e_map_id levels_get_default_multiplayer_map_id(void);
s_multiplayer_ui_level_definition const *levels_get_multiplayer_ui_level(e_map_id map_id);
bool levels_get_multiplayer_level_from_map_id(s_map_id const *map_id, s_multiplayer_map_level_definition *out_level_definition);
s_data_array *levels_get_campaign_map_handles(e_campaign_id campaign_id);
s_data_array *levels_get_multiplayer_map_handles(void);
char const *levels_get_path(e_campaign_id campaign_id, e_map_id map_id);

#endif // __LEVELS_H__
