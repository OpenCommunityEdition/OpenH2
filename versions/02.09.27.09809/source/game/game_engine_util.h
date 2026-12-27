#ifndef __GAME_ENGINE_UTIL_H__
#define __GAME_ENGINE_UTIL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum
{
	k_maximum_teleporters = 16
};

/* scenario_netpoint.type */
enum e_netpoint_type
{
	_netpoint_type_ctf_flag_spawn = 0,
	_netpoint_type_ctf_flag_return,
	_netpoint_type_assault_bomb_spawn,
	_netpoint_type_assault_bomb_return,
	_netpoint_type_oddball_spawn,
#ifdef TAG_BUILD
	_netpoint_type_unused,
	_netpoint_type_race_checkpoint,
	_netpoint_type_teleporter_source,
#else
	_netpoint_type_teleporter_source = 7,
#endif
	_netpoint_type_teleporter_destination,
#ifdef TAG_BUILD
	_netpoint_type_headhunter_bin,
	_netpoint_type_territories,
#else
	_netpoint_type_territories = 10,
#endif
	_netpoint_type_hill_first,
	_netpoint_type_hill_last = 18
};

/* scenario_netpoint.team_index */
enum
{
	_netpoint_team_none = NONE,
	_netpoint_team_neutral = 8
};

/* ---------- forward declarations */

enum e_game_variant_type;
enum string_id;
struct s_game_variant;
class c_game_engine;
struct s_game_engine_event_data;
struct s_rendered_geometry;
union real_point2d;
union real_point3d;
union real_rgb_color;

/* ---------- types */

class c_netgame_teleporter
{
public:
	bool initialize(long teleporter_index);
	void update_player_teleporter_flags();
	void update();

private:
	bool blocked(long player_index);

	long m_source_netpoint_index;
	long m_destination_netpoint_index;
	long m_recharge_ticks;
	long m_blocked_ticks;
};

/* ---------- prototypes */

s_game_variant *build_default_game_variant(s_game_variant *variant, e_game_variant_type variant_type);
bool game_engine_variant_is_valid(s_game_variant const *variant);
bool game_engine_variant_validate(s_game_variant *variant);
c_game_engine const *current_game_engine(void);
s_game_variant const *current_game_variant(void);
void game_engine_initialize_event(long event_type, long event, s_game_engine_event_data *event_data);
void game_engine_send_event(s_game_engine_event_data *event_data);
void game_engine_initialize_teleporters(void);
void game_engine_verify_current_map(void);
long random_item(long item_collection_index, string_id *variant_name);
long random_vehicle(long vehicle_collection_index, string_id *variant_name);
void game_engine_set_event_cause_player_and_team(long player_index, s_game_engine_event_data *event_data);
void game_engine_handle_event(s_game_engine_event_data const *event_data);
void game_engine_update_teleporters(void);
void game_engine_set_event_effect_player_and_team(long player_index, s_game_engine_event_data *event_data);
void handle_scenario_default_starting_equipment(long unit_index, long *frag_grenade_count, long *plasma_grenade_count);
void build_multiplayer_string(wchar_t const *raw_string, s_game_engine_event_data const *event_data, long buffer_size, wchar_t *buffer);
void game_engine_get_team_name(long team_index, c_static_wchar_string<256> *name);
long game_engine_get_game_object_definition_index(long game_object_index);
long game_engine_get_carried_multiplayer_weapon_index(long player_index, long multiplayer_type);
bool game_engine_point_within_disc(real_point3d const *point, real_point3d const *center, real radius, real lower_height, real upper_height);
long find_netpoints(real_point3d *center, real radius, real height, short type, short team_index, short identifier, long maximum_count, long *netpoint_indices);
void game_engine_render_ring(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry, real_point2d const *points, long point_count, real_point3d const *center, real radius, real length, real_rgb_color const *color, real height);
void game_engine_handle_time_messages(long player_index, long new_score);
long player_get_composite_score(long player_index);
void display_teleporter_blocked_message(long player_index);
void game_engine_get_scenario_string(string_id string, c_static_wchar_string<256> *text);

#endif // __GAME_ENGINE_UTIL_H__
