#ifndef __PLAYERS_H__
#define __PLAYERS_H__
#pragma once

/* ---------- headers */

#include "memory/data.h"
#include "game/game.h"
#include "game/game_statistics.h"
#include "input/controllers.h"
#include "saved_games/player_profile.h"

/* ---------- constants */

enum
{
	k_number_of_users = 4,
	MAXIMUM_NUMBER_OF_LOCAL_PLAYERS = 4,
	k_maximum_multiplayer_players = 16
};

enum e_player_powerup
{
	_player_powerup_active_camouflage = 0,
	_player_powerup_full_spectrum_vision,
	NUMBER_OF_PLAYER_POWERUPS
};

/* players_get_respawn_failure */
enum e_player_respawn_failure
{
	_player_respawn_failure_none = 0,
	_player_respawn_failure_cinematic,
	_player_respawn_failure_waiting,
	_player_respawn_failure_combat,
	_player_respawn_failure_enemies,
	_player_respawn_failure_moving,
	_player_respawn_failure_vehicle,
	_player_respawn_failure_game_lost,
	k_player_respawn_failure_count
};

/* action_result of a player_datum */
enum
{
	_player_action_result_reload = 0,
	_player_action_result_pickup_powerup,
	_player_action_result_pickup_weapon,
	_player_action_result_exit_vehicle,
	_player_action_result_swap_for_grenades,
	_player_action_result_swap_for_powerup,
	_player_action_result_swap_for_weapon,
	_player_action_result_add_weapon_to_inventory,
	_player_action_result_enter_vehicle,
	_player_action_result_evict_from_vehicle,
	_player_action_result_touch_device,
	_player_action_result_flip_vehicle,
	NUMBER_OF_PLAYER_ACTION_RESULTS
};

/* ---------- forward declarations */

struct object_placement_data;
struct player_action;
struct s_player_configuration;
union real_euler_angles2d;
union real_point3d;
union real_rgb_color;
union real_vector3d;

/* ---------- types */

struct multiplayer_player_info
{
	real speed_multiplier;
	long teleporter_index;
	long state_message;                              /* game_engine_message */
	long state_message_data;
	long player_display_index;
	long player_display_count;
	long time_of_death;
	long special;
};

struct player_datum
{
	short identifier;
	short machine_index;
	short machine_user_index;
	char machine_controller_index;
	char controller_index;
	short user_index;
	short team_index;
	long action_object_index;
	short action_result;
	short action_seat_index;
	long respawn_timer;
	long respawn_penalty;
	long unit_index;
	long dead_unit_index;
	long failed_teleport_unit_index;
	short cluster_index;
	bool swapped_weapons;
	long aim_assist_unit_index;
	long aim_assist_timestamp;
	wchar_t name[MAXIMUM_PLAYER_NAME_LENGTH];
	char primary_color_index;
	short powerup_durations[NUMBER_OF_PLAYER_POWERUPS];
	multiplayer_player_info multiplayer;
	game_statistics statistics;
	long telefrag_timeout;
	long quit_out_of_game_time;
	bool is_blocking_teleporter;
	bool quit_out_of_game;
};

/* ---------- macros */

#define player_get(index) (DATUM_GET(player_data, index, player_datum))

#define USER_GET_UNIT_INDEX(user_index) \
	(players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE)
#define USER_INDEX_FROM_UNIT_INDEX(unit_index) \
	(player_index_from_unit_index(unit_index) == NONE ? NONE : player_get(player_index_from_unit_index(unit_index))->user_index)

#define player_try_and_get(index) ((player_datum *)datum_try_and_get(player_data, index))

/* ---------- prototypes */

void players_initialize(void);
void players_dispose(void);
void players_initialize_for_new_map(void);
void players_dispose_from_old_map(void);
void players_initialize_for_new_structure_bsp(void);
void players_dispose_from_old_structure_bsp(void);
long player_new(long machine_index, long machine_user_index, char machine_controller_index, bool local_player, s_player_configuration const *configuration);
long player_get_by_machine(long machine_index, long machine_user_index);
long players_count(void);
void player_delete(long player_index);
void player_build_aiming_vector_from_facing(long player_index, real_euler_angles2d const *desired_facing_angles, real_vector3d *aiming_vector);
short players_get_respawn_failure(void);
bool player_action_valid(player_action const *action);
void players_update_before_game(void);
void players_update_after_game(void);
bool players_all_are_dead(void);
bool players_any_are_dead(void);
bool players_any_are_in_the_air(void);
unsigned long const *players_get_combined_pvs_local(void);
unsigned long const *players_get_combined_pvs(void);
bool player_teleport(long player_index, long source_unit_index, real_point3d const *position);
long find_best_starting_location_index(long player_index);
bool player_handle_powerup(long player_index, short powerup_type, short duration_in_ticks);
void player_handle_powerup_minor(long player_index, short powerup_type, short minor_duration);
void test_player_teleport(long user_index, long source_user_index);
long players_first_active_user(void);
bool players_user_is_active(long user_index);
long player_index_from_user_index(long user_index);
long player_index_from_controller_index(char controller_index);
long players_next_active_user(long user_index);
void player_input_enable(bool enable);
long players_user_active_count(void);
long player_index_from_unit_index(long unit_index);
bool player_input_enabled(void);
void players_handle_deleted_object(long object_index);
void player_died(long player_index);
void players_debug_render(void);
long players_using_controller_count(void);
bool players_using_controller(char controller_index);
char players_first_active_controller(void);
char players_next_active_controller(char controller_index);
void players_remap_user_controllers(void);
void placement_data_set_change_color(object_placement_data *placement_data, real_rgb_color const *color);
bool unit_should_autopick_weapon(long unit_index, long weapon_index);

/* ---------- globals */

extern s_data_array *player_data;
extern bool debug_render_player_teleport;

#endif // __PLAYERS_H__
