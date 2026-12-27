#ifndef __GAME_ENGINE_INTERNAL_H__
#define __GAME_ENGINE_INTERNAL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "game/game_engine_ctf.h"
#include "game/game_engine_juggernaut.h"
#include "game/game_engine_king.h"
#include "game/game_engine_oddball.h"
#include "game/game_engine_slayer.h"
#include "game/game_engine_territories.h"
#include "game/game_engine_util.h"
#include "game/game_statborg.h"
#include "game/players.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum
{
	k_maximum_multiplayer_weapons = 8
};

/* s_game_engine_globals.flags */
enum
{
	_game_engine_dynamic_lighting_disabled_bit = 1,
	_game_engine_reduced_lighting_bit,
	_game_engine_minimal_lighting_bit,
	_game_engine_scoring_update_leaders_dirty_bit = 5
};

/* s_game_engine_globals.current_state */
enum e_game_engine_state
{
	_game_engine_state_invalid = 0,
	_game_engine_state_in_round,
	_game_engine_state_post_round,
	_game_engine_state_between_rounds,
	k_game_engine_state_count
};

enum e_garbage_collect_speed
{
	_garbage_collect_speed_normal = 0,
	_garbage_collect_speed_fast,
	k_garbage_collect_speed_count
};

enum e_game_engine_performance_flags
{
	_game_engine_restrict_object_creation_from_effects_bit = 0,
	k_game_engine_performance_flags_count
};

/* c_game_engine::test_flag */
enum e_game_engine_flag
{
	_game_engine_spawn_point_obeys_teams_bit = 0,
	_game_engine_show_kills_with_score_bit,
	NUMBER_OF_GAME_ENGINE_FLAGS
};

/* c_game_engine::test_trait */
enum e_game_engine_trait
{
	_game_trait_none = 0,
	_game_trait_invisible,
	_game_trait_extra_damage,
	_game_trait_damage_resistant
};

/* game_engine_get_game_object_definition_index */
enum e_game_engine_game_object
{
	_game_engine_game_object_ball = 0,
	_game_engine_game_object_flag,
	_game_engine_game_object_bomb,
	_game_engine_game_object_juggernaut_powerup,
	k_game_engine_game_object_count
};

/* c_game_engine::player_killed_player */
enum e_kill_announcement
{
	_kill_announcement_assassination = 0,
	_kill_announcement_splatter,
	_kill_announcement_stick,
	_kill_announcement_double_kill,
	_kill_announcement_triple_kill,
	_kill_announcement_killtacular,
	_kill_announcement_kill_frenzy,
	_kill_announcement_killtrocity,
	_kill_announcement_killimanjaro,
	_kill_announcement_killing_spree,
	_kill_announcement_running_riot,
	_kill_announcement_rampage,
	_kill_announcement_berserker,
	_kill_announcement_overkill,
	_kill_announcement_headshot
};

/* ---------- forward declarations */

struct s_game_engine_event_data;
struct s_game_engine_state_data;
struct s_spawn_influencer_proxy_collection;
struct s_static_spawn_zone;

/* ---------- types */

typedef c_flags<e_game_engine_performance_flags, unsigned short, k_game_engine_performance_flags_count> c_game_engine_performance_flags;

class c_game_engine
{
public:
	virtual long get_type() const;
	virtual bool initialize_for_new_map() const;
	virtual void dispose_from_old_map() const;
	virtual bool initialize_for_new_round() const;
	virtual bool validate_team_designator_for_new_map(long team_designator) const;
	virtual void player_added(long player_index) const;
	virtual void player_activated(long player_index) const;
	virtual void player_left(long player_index) const;
	virtual void player_rejoined(long player_index) const;
	virtual void player_changed_indices(long player_old_index, long player_new_index) const;
	virtual void player_changed_teams(long player_index) const;
	virtual void game_ending() const;
	virtual void game_starting() const;
	virtual void render(long player_index) const;
	virtual void render_nav_points(long user_index) const;
	virtual void player_update(long player_index) const;
	virtual bool allow_weapon_pickup(long player_index, long weapon_index) const;
	virtual void player_nearby_multiplayer_weapon(long player_index, long weapon_index) const;
	virtual void update() const;
	virtual real get_desired_player_speed(long player_index) const;
	virtual long object_get_emblem_player(long object_index) const;
	virtual void multiplayer_weapon_register(long weapon_index) const;
	virtual void multiplayer_weapon_deregister(long weapon_index) const;
	virtual void multiplayer_weapon_picked_up(long weapon_index, long unit_index) const;
	virtual void multiplayer_weapon_dropped(long weapon_index, long unit_index) const;
	virtual long get_time_left_in_ticks(long time_left, bool during_update, bool allow_overtime) const;
	virtual long get_primary_team_index() const;
	virtual bool team_is_enemy(short our_team, short other_team) const;
	virtual void score_header_string(c_static_wchar_string<512> *text) const;
	virtual void player_damaged_player(long attacking_player_index, long damaged_player_index, bool friendly_fire) const;
	virtual void player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const;
	virtual long player_killed_player_get_kill_message(long killing_player_index, long dead_player_index, bool friendly_fire) const;
	virtual void build_starting_location_influencers(long player_index, s_spawn_influencer_proxy_collection *influencers) const;
	virtual bool static_spawn_zone_is_valid_for_player(long player_index, s_static_spawn_zone const *spawn_zone) const;
	virtual bool test_flag(long flag) const;
	virtual bool test_trait(long player_index, long trait) const;
	virtual void prepare_for_new_state(long new_state) const;
	virtual long get_player_state_index(long player_index, bool *state_is_overridable) const;
	virtual bool should_purge_multiplayer_item(long item_index) const;
	virtual long get_simulation_entity_type() const;
	virtual void promote_to_simulation_authority() const;
	virtual void build_global_baseline(s_game_engine_state_data *state_data) const;
	virtual void build_global_update(dword update_mask, dword *actual_update_mask, s_game_engine_state_data *state_data) const;
	virtual bool apply_global_update(dword update_mask, s_game_engine_state_data const *state_data) const;
	virtual void build_simulation_baseline(long state_data_size, void *state_data) const;
	virtual void build_simulation_update(dword *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_simulation_update(dword update_mask, long state_data_size, void const *state_data) const;
	virtual void build_player_baseline(short player_absolute_index, long state_data_size, void *state_data) const;
	virtual void build_player_update(short player_absolute_index, dword *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_player_update(short player_absolute_index, dword update_mask, long state_data_size, void const *state_data) const;
	virtual long parse_multiplayer_string_token(wchar_t const *token, long token_length, s_game_engine_event_data const *event, wchar_t *destination, long available_characters_to_write) const;
};

struct s_multiplayer_weapon_tracker
{
	long weapon_index;
	short multiplayer_weapon_identifier;
	long owner_unit_index;
	long owner_player_index;
};

struct s_game_engine_score_list
{
	long player_indices[16];
	short team_indices[8];
	char player_compound_ranks[16];
	char team_compound_ranks[8];
	short player_count;
	short team_count;
};

struct s_game_engine_globals
{
	unsigned long flags;
	word allowable_team_designators;
	word initial_teams;
	word valid_team_designators;
	word valid_teams;
	word active_teams;
	word ever_active_teams;
	short initial_team_or_player_count;
	c_static_array<short, k_multiplayer_team_designator_count> team_designator_to_team_index;
	long simulation_entity_index;
	long statborg_simulation_entity_index;
	c_static_array<long, k_maximum_players> player_simulation_entity_indices;
	short current_state;
	short round_index;
	long round_start_time;
	s_game_engine_score_list round_scoring_list;
	short round_timer_in_seconds;
	real fade_to_black_amount[k_number_of_users];
	byte fade_to_black_cache_latch;
	byte fade_to_black_cache_latch_failure_count[k_number_of_users];
	short out_of_round_timer;

	/* The globals of the current game engine. */
	union
	{
		s_slayer_globals slayer_globals;
		s_juggernaut_globals juggernaut_globals;
		s_ctf_globals ctf_globals;
		s_oddball_globals oddball_globals;
		s_territories_globals territories_globals;
		s_king_globals king_globals;
	};

	c_game_statborg stats;
	c_static_array<s_player_waypoint_data, k_maximum_players> player_waypoint_data;
	long last_netdebug_update_time;
#ifndef TAG_BUILD
	s_simulation_player_netdebug_data player_netdebug_data[k_maximum_players];
#endif
	c_candy_monitor_manager candy_monitor_manager;
	c_static_array<c_netgame_teleporter, k_maximum_teleporters> teleporters;
	long teleporter_count;
	long game_engine_state_timer;
	long desired_state;
	bool game_engine_has_handled_game_end;
	long garbage_collect_speed;
	c_game_engine_performance_flags performance_flags;
	long game_engine_index;
	long multiplayer_weapon_count;
	c_static_array<s_multiplayer_weapon_tracker, k_maximum_multiplayer_weapons> multiplayer_weapons;
};

/* ---------- globals */

extern s_game_engine_globals *game_engine_globals;

#endif // __GAME_ENGINE_INTERNAL_H__
