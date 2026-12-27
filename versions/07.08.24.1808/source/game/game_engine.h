#ifndef __GAME_ENGINE_H__
#define __GAME_ENGINE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "text/unicode.h"

/* ---------- constants */

enum
{
	k_multiplayer_team_designator_count = k_multiplayer_team_count + 1,
	k_maximum_territories_flags = 8,
	k_maximum_candy_monitors = 100
};

/* game_engine_get_timer */
enum e_game_engine_timer
{
	_game_engine_timer_none = 0,
	_game_engine_timer_elapsed,
	_game_engine_timer_remaining,
	k_game_engine_timer_count
};

/* game_engine_interface_state.game_engine_type */
enum e_game_engine_interface_type
{
	_game_engine_interface_type_none = 0,
	_game_engine_interface_type_normal,
	_game_engine_interface_type_ctf,
	_game_engine_interface_type_assault
};

enum e_player_waypoint_action
{
	_player_waypoint_action_none = 0,
	_player_waypoint_action_firing,
	_player_waypoint_action_talking,
	_player_waypoint_action_taking_damage,
	_player_waypoint_action_ack_positive,
	_player_waypoint_action_ack_negative,
	k_player_waypoint_action_count
};

/* game_engine_get_player_value */
enum e_player_value
{
	_player_value_shield_vitality = 2
};

enum
{
	k_multiplayer_maximum_weapon_identifiers = 9
};

/* ---------- forward declarations */

enum string_id;
class c_game_statborg;
struct s_player_appearance;
union real_rgb_color;
struct s_player_configuration;
struct s_game_variant;
struct s_multiplayer_weapon_tracker;
struct s_waypoint_arrow_draw_data;
union real_point3d;

/* ---------- types */

struct s_player_waypoint_data
{
	bool last_living_location_valid;
	real_point3d last_living_location;
	short total_time_to_respawn_in_ticks;
	short current_time_to_respawn_in_ticks;
	char current_waypoint_action;
	char current_waypoint_action_timer;
	char next_waypoint_action;
};

struct s_simulation_player_netdebug_data
{
#ifdef TAG_BUILD
	long unused;                                     /* only its size is left of it in the tools */
#else
	bool is_host;
	byte pad1;
	word host_estimated_bps;
	word host_transmission_rate;
	word host_transmission_bps;
	word client_rtt_msec;
	word client_packet_rate;
	word client_bandwidth_bps;
	word client_packet_loss;
#endif
};

struct game_engine_interface_state
{
	long game_engine_type;
	bool has_teams;
	long score_max;
	wchar_t variant_name_string[32];
	bool timed_game;
	wchar_t time_left_string[8];
	real_rgb_color friendly_color;
	bool friendly_over_enemy;
	long friendly_player_index;
	long friendly_score;
	wchar_t friendly_score_string[8];
	bool enemy_score_available;
	long enemy_player_index;
	real_rgb_color enemy_color;
	long enemy_score;
	wchar_t enemy_score_string[8];
	bool arming_meter_available;
	real arming_meter_fraction;
	long territory_count;
	pixel32 territory_colors[k_maximum_territories_flags];
	real territory_thetas[k_maximum_territories_flags];
};

class c_candy_monitor_manager
{
public:
	struct s_candy_monitor
	{
		long spawned_object_index;
		short respawn_seconds;
		short abandoned_seconds;
	};

	void initialize_for_new_map();
	void initialize_for_new_round();
	void promote_to_simulation_authority();
	void update();
	void detach_object(long monitor_index, long object_index);
	bool object_is_monitored(long object_index);

private:
	long get_remapped_light_land_vehicle_from_setting_index(long definition_index, char setting_index, string_id *variant_name);
	long get_remapped_heavy_land_vehicle_from_setting_index(long definition_index, char setting_index, string_id *variant_name);
	long get_remapped_flying_vehicle_from_setting_index(long definition_index, char setting_index, string_id *variant_name);
	long get_remapped_turret_vehicle_from_setting_index(long definition_index, char setting_index, string_id *variant_name);
	long remap_vehicle_definition_by_classification(long definition_index, char classification, string_id *variant_name);
	long remap_equipment_definition_index(long definition_index);
	long remap_weapon_definition_index(long definition_index);
	void create_object(long monitor_index);
	long get_spawn_time_in_seconds(long monitor_index);

	c_static_array<s_candy_monitor, k_maximum_candy_monitors> m_candy_monitors;
};

/* ---------- prototypes */

bool game_engine_has_teams(void);
void game_engine_multiplayer_weapon_picked_up(long weapon_index, long unit_index);
void game_engine_multiplayer_weapon_dropped(long weapon_index, long unit_index);
void game_engine_multiplayer_weapon_handle_player_change(long weapon_index);
bool game_engine_weapon_is_bomb(long weapon_index);
real game_engine_bomb_get_arming_theta(long weapon_index);
bool game_engine_allows_weapons_disabling_vehicle_usage(void);
bool game_engine_player_has_infinite_ammo(long player_index);
void game_engine_player_fired_weapon(long firing_player_index);
short game_engine_notify_shot_fired(long player_index, byte damage_reporting_info);
long game_engine_get_player_place(long player_index);
long game_engine_get_player_kills(long player_index);
long game_engine_get_player_deaths(long player_index);
long game_engine_get_player_assists(long player_index);
long game_engine_get_team_place(long team_index);
bool game_engine_allow_dynamic_lighting(void);
bool game_engine_running(void);
real game_engine_get_damage_multiplier(long attacker_player_index, long defender_player_index);
c_game_statborg *game_engine_get_statborg(void);
void game_engine_notify_shot_hit_player(long shooting_player_index, long shot_player_index, short shot_id);
real game_engine_get_player_value(long player_index, long value_type);
void game_engine_handle_deleted_object(long object_index);
void game_engine_spawn_monitor_detach(long monitor_index, long object_index);
void game_engine_player_damaged_player(long attacking_player_index, long damaged_player_index, bool friendly_fire);
bool game_engine_allow_weapon_pickup(long player_index, long weapon_index);
void game_engine_multiplayer_weapon_register(long weapon_index, short multiplayer_weapon_identifier);
void game_engine_unit_entered_vehicle(long unit_index, long vehicle_index);
bool game_engine_disables_must_be_readied_bit(void);
bool game_engine_suppress_render_scene(void);
void game_engine_render(void);
void game_engine_player_left(long player_index);
void game_engine_player_nearby_item(long player_index, long item_index);
void game_engine_set_player_waypoint_action(long player_index, char action);
void game_engine_user_has_new_unit_index(long user_index);
bool game_engine_should_spawn_player(long player_index);
void game_engine_update_player_sitting_out(void);
bool game_engine_player_is_dead_and_betrayed_by_griefer(long player_index, long *griefer_player_index);
void game_engine_boot_player(long booted_player_index);
void game_engine_player_activated(long player_index);
void game_engine_add_starting_equipment(long unit_index);
bool game_engine_get_change_colors(s_player_appearance *appearance, short team_index, real_rgb_color *colors);
void game_engine_player_added(long player_index);
void game_engine_player_deleted(long player_index);
void game_engine_player_rejoined(long player_index);
void game_engine_player_changed_names(long player_index, wchar_t const *old_name, wchar_t const *new_name);
void game_engine_player_changed_teams(long player_index, short old_team_index, short new_team_index);
void game_engine_player_changed_handicap_levels(long player_index, short old_handicap_level, short new_handicap_level);
void game_engine_player_prepare_to_change_team(long player_index, short team_index);
void game_engine_player_configuration_cleanup(long player_index, s_player_configuration *configuration);
void game_engine_player_indices_swapped(long player_absolute_index_a, long player_absolute_index_b);
void game_engine_player_changed_indices(long player_old_index, long player_new_index);
void game_engine_initialize(void);
void game_engine_dispose(void);
void game_engine_initialize_for_new_map(void);
void game_engine_dispose_from_old_map(void);
void game_engine_update(void);
void game_engine_update_after_game(void);
void game_engine_game_starting(void);
bool game_engine_team_is_enemy(short our_team, short other_team);
#ifdef TAG_BUILD
void game_engine_handle_tag_changes(void);
#endif
void game_engine_build_valid_team_mapping(void);
void game_engine_handle_new_team_mapping(void);
word game_engine_get_available_teams(void);
long game_engine_get_player_score(long player_index);
long game_engine_get_team_score(long team_index);
void game_engine_get_timer(long *timer_type, long *timer_seconds);
bool game_engine_team_designator_is_valid(long team_designator);
short game_engine_team_designator_to_team_index(long team_designator);
short game_engine_team_index_to_team_designator(long team_index);
void game_engine_get_place_string(long place, c_static_wchar_string<512> *string);
void game_engine_get_score_string(long score, c_static_wchar_string<512> *string);
bool game_engine_hud_should_render(long player_index);
real game_engine_hud_get_fade(long user_index);
void game_engine_render_before_ui(void);
void game_engine_render_ui(void);
void game_engine_garbage_collect(void);
long game_engine_get_type(void);
long match_game_type(long game_engine_type, long game_type_count, short const *game_type);
long game_engine_get_spawn_monitor_count(void);
bool game_engine_in_round(void);
void game_engine_end_round_with_winner(long winner_index, bool end_game);
bool game_engine_adjust_player_score(long player_index, long score_adjustment);
void game_engine_adjust_player_results_statistic(long player_index, bool pass_to_team, long statistic, long score_adjustment);
void game_engine_client_respond_to_new_state(long new_state);
void game_engine_player_killed(long killing_player_index, long dead_player_index, bool friendly_fire, byte damage_reporting_info);
bool game_engine_player_is_out(long player_index);
bool game_engine_player_is_out_of_lives(long player_index);
bool game_engine_team_is_out_of_lives(long team_index);
void game_engine_multiplayer_weapon_deregister(long weapon_index);
void game_engine_multiplayer_weapon_reset(long weapon_index, real_point3d const *position);
s_multiplayer_weapon_tracker const *game_engine_multiplayer_weapon_get(short multiplayer_weapon_identifier);
void game_engine_multiplayer_weapons_delete_all(void);
long game_engine_get_game_object_list(void);
void game_engine_render_nav_points(long user_index);
void game_engine_parse_utf_character(e_utf32 character, wchar_t *buffer, long size);
bool game_engine_hud_should_render_team_indicators(void);
bool game_engine_player_has_shield(long player_index);
bool game_engine_hud_get_state_message(long player_index, wchar_t *buffer, long buffer_length, bool for_hud_rendering);
bool game_engine_get_hud_interface_state(long user_index, game_engine_interface_state *state_data);
void game_engine_get_team_color(long team_index, real_rgb_color *color);
void game_engine_player_depower_active_camo(long player_index);
bool game_engine_hud_should_render_motion_sensor(long player_index);
bool game_engine_hud_should_render_messages(long player_index);
long game_engine_variant_get_simulation_protocol(s_game_variant const *variant);
bool game_engine_is_team_valid(long team_index);
bool game_engine_is_team_active(long team_index);
bool game_engine_is_team_ever_active(long team_index);
long game_engine_next_active_team(long input_team_index);
void game_engine_render_debug(void);
void game_engine_globals_set_simulation_entity(long entity_index);
long game_engine_globals_get_simulation_entity(void);
void game_engine_globals_set_statborg_simulation_entity(long entity_index);
long game_engine_globals_get_statborg_simulation_entity(void);
void game_engine_globals_set_player_entity(short absolute_player_index, long entity_index);
long game_engine_globals_get_player_entity(short absolute_player_index);
long game_engine_globals_get_simulation_entity_type(void);
void game_engine_globals_build_simulation_baseline(long state_data_size, void *state_data);
void game_engine_globals_build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data);
bool game_engine_globals_apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data);
void game_engine_globals_build_player_baseline(short player_absolute_index, long state_data_size, void *state_data);
void game_engine_globals_build_player_update(short player_absolute_index, unsigned long *update_mask, long state_data_size, void *state_data);
bool game_engine_globals_apply_player_update(short player_absolute_index, unsigned long update_mask, long state_data_size, void const *state_data);
void game_engine_globals_build_statborg_baseline(long state_data_size, void *state_data);
void game_engine_globals_build_statborg_update(unsigned long *update_mask, long state_data_size, void *state_data);
bool game_engine_globals_apply_statborg_update(unsigned long update_mask, long state_data_size, void const *state_data);
void game_engine_promote_to_simulation_authority(void);
void game_engine_detach_from_simulation(void);
void game_engine_fix_multiplayer_tags(void);
bool game_engine_build_player_nav_point(long player_index, s_waypoint_arrow_draw_data *arrow_data);
bool game_engine_game_object_has_fallen_too_far(long object_index);
void game_engine_respond_to_betrayal(long dead_player_index, long killing_player_index);
long game_engine_get_current_talker(long user_index);
bool game_engine_hud_should_not_fade_messages(long user_index);
bool game_engine_restricts_object_creation_from_effects(void);
void game_engine_get_universal_string(string_id string, c_static_wchar_string<512> *text);

/* ---------- globals */

extern real_point3d global_invalid_dead_point;

#endif // __GAME_ENGINE_H__
