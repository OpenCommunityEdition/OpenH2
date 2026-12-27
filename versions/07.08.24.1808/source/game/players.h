#ifndef __PLAYERS_H__
#define __PLAYERS_H__
#pragma once

/* ---------- headers */

#include "memory/data.h"
#include "game/game.h"
#include "input/controllers.h"
#include "saved_games/player_profile.h"

/* ---------- constants */

enum
{
	k_number_of_users = 4,
	MAXIMUM_NUMBER_OF_LOCAL_PLAYERS = 4,
	k_maximum_multiplayer_players = 16,
	k_shot_entries_per_player = 8
};

enum e_player_powerup
{
	_player_powerup_active_camouflage = 0,
	_player_powerup_full_spectrum_vision,
	k_player_powerup_count
};

/* Bit 6 is not used. */
enum e_player_flags
{
	_player_active_in_game_bit = 0,
	_player_left_game_bit,
	_player_blocking_teleporter_bit,
	_player_initial_spawn_bit,
	_player_action_suppress_primary_bit,
	_player_action_suppress_secondary_bit,
	_player_standing_in_teleporter_bit = 7,
	_player_unlicensed_bit,
	_player_standing_in_teleporter_teleported_bit,
	_player_griefer_boot_latch_bit,                  /* the button that boots a griefer is still down */
	_player_griefer_boot_ready_bit,                  /* it was up since the player died */
	_player_vehicle_entrance_ban_bit,
	_player_betrayed_by_griefer_bit,
	_player_play_coop_spawn_effect_bit,
	_player_sitting_out_bit
};

/* players_get_respawn_failure */
enum e_player_respawn_failure
{
	_player_respawn_failure_none = 0,
	_player_respawn_failure_editor,
	_player_respawn_failure_cinematic,
	_player_respawn_failure_waiting,
	_player_respawn_failure_combat,
	_player_respawn_failure_enemies,
	_player_respawn_failure_moving,
	_player_respawn_failure_vehicle,
	_player_respawn_failure_game_lost,
	k_player_respawn_failure_count
};

/* ---------- forward declarations */

enum e_controller_index;
enum string_id;
struct game_options;
struct object_placement_data;
struct unit_weapon_pickup_result;

/* ---------- types */

struct s_king_player_info
{
	short ticks_on_hill;
	short pad;
};

struct multiplayer_player_info
{
	real speed_multiplier;
	long player_display_index;
	short teleporter_index;
	char in_vehicle_timer;
	char without_unit_timer;
	char with_unit_timer;
	short player_display_count;
	short remaining_lives;
	long last_betrayer_player_index;
	long time_of_death;
	union
	{
		long target_player_index;                    /* slayer, kill in order */
		s_king_player_info king_player_info;
	};
};

struct s_player_shot_info
{
	short shot_id;
	byte damage_reporting_info;
	byte pad;
	long game_time;
};

struct player_datum
{
	short identifier;
	word flags;
	s_player_identifier player_identifier;
	long left_game_time;
	s_machine_identifier machine_identifier;
	short machine_index;
	short machine_user_index;
	e_controller_index machine_controller_index;
	e_controller_index controller_index;
	short user_index;
	short cluster_index;
	long unit_index;
	long dead_unit_index;
	long failed_teleport_unit_index;
	unsigned long latched_control_flags;             /* e_unit_control_flags */
	word latched_action_flags;                       /* e_player_action_flags */
	byte illegal_position_timer;
	char sword_exploit_timer;
	char melee_suppression_timer;
	s_player_configuration configuration;
	s_player_configuration desired_configuration;
	long respawn_timer;
	long respawn_penalty;
	long telefrag_timer;
	long respawn_timer_seconds;
	long aim_assist_object_index;
	long aim_assist_timestamp;
	short sprint_timer;
	short sprint_decay_timer;
	short vehicle_ban_timer;
	long cached_target_object_index;
	short cached_target_model_target_index;
	long cached_target_untargeted_ticks;
	long time_of_betrayal;
	long recently_spawned_timer;
	short powerup_durations[k_player_powerup_count];
	multiplayer_player_info multiplayer;
	byte unknown1BC[0x8];
	short friendly_fire_kills;
	byte unknown1C6[0x12];
	s_player_shot_info shot_info[k_shot_entries_per_player];
	short spawn_count;
	long text_chat_destination;                      /* 0: all, 2: the own team, named after the keys that set it */
};

struct s_player_information
{
	s_player_identifier identifier;
	s_player_configuration configuration;
};

class c_player_in_game_iterator
{
public:
	void begin(void);
	bool next(void);
	player_datum *get_datum(void);
	long get_index(void);

private:
	c_data_iterator<player_datum> m_player_iterator;
};

class c_player_with_unit_iterator
{
public:
	void begin(void);
	bool next(void);
	player_datum *get_datum(void);
	long get_index(void);

private:
	c_data_iterator<player_datum> m_player_iterator;
};

/* ---------- macros */

#define player_get(index) (DATUM_GET(player_data, index, player_datum))

#define USER_GET_UNIT_INDEX(user_index) player_get_unit_index_from_user_index(user_index)

#define player_try_and_get(index) ((player_datum *)datum_try_and_get(player_data, index))

/* ---------- forward declarations */

struct game_player_options;
struct player_action;
union real_euler_angles2d;
union real_point3d;
union real_vector3d;
struct s_clan_identifier;
struct s_machine_identifier;
struct s_persistent_campaign_player;
struct s_player_action_context;
struct s_player_appearance;
struct s_player_configuration;
struct s_player_identifier;
struct s_player_information;
struct s_player_interaction;
struct simulation_update;

/* ---------- prototypes */

void players_initialize(void);
void players_dispose(void);
void players_initialize_for_new_map(void);
void players_dispose_from_old_map(void);
void players_initialize_for_new_structure_bsp(void);
void players_dispose_from_old_structure_bsp(void);
void player_positions_initialize(void);
void player_positions_dispose(void);
void player_positions_initialize_for_new_map(void);
void player_positions_dispose_from_old_map(void);
void player_positions_initialize_for_new_structure_bsp(void);
void player_positions_dispose_from_old_structure_bsp(void);
void player_positions_detach_from_map(void);
long player_new(long player_array_index, game_player_options const *options);
void player_set_configuration(long player_index, s_player_configuration const *configuration_data);
void player_left_game(long player_index);
void player_rejoined_game(long player_index, game_player_options const *options);
void player_swap(long player1_index, long player2_index);
void player_delete(long player_index);
void players_get_machines(unsigned long *machine_valid_mask, s_machine_identifier *machine_identifiers);
void players_set_machines(unsigned long new_machine_valid_mask, s_machine_identifier const *new_machine_identifiers);
bool players_get_local_machine(s_machine_identifier *local_machine_identifier);
void players_set_local_machine(s_machine_identifier const *local_machine_identifier);
s_machine_identifier const *players_get_machine_identifier(long machine_index);
void player_build_aiming_vector_from_facing(long player_index, real_euler_angles2d const *desired_facing_angles, real_vector3d *aiming_vector);
bool player_compute_emblem_function_value(long player_index, string_id function_name, real *function_value);
bool player_appearance_compute_emblem_function_value(s_player_appearance const *player_appearance, string_id function_name, real *function_value);
short players_get_respawn_failure(void);
void player_interaction_clear(s_player_interaction *interaction);
bool player_interaction_valid(s_player_interaction const *interaction);
void player_action_context_clear(s_player_action_context *action_context);
bool player_action_context_valid(s_player_action_context const *action_context);
void player_action_clear(player_action *action);
bool player_action_valid(player_action const *action);
void players_update_before_game(struct simulation_update const *update);
void players_update_after_game(struct simulation_update const *update);
long player_index_from_absolute_player_index(long player_index);
long player_try_and_get_player_index_from_absolute_player_index(long absolute_player_index);
bool players_all_are_dead(void);
bool players_any_are_dead(void);
bool players_any_are_near_death(long *dangerous_object_index);
bool players_any_are_in_the_air(long *dangerous_object_index);
unsigned long const *players_get_combined_pvs_local(void);
unsigned long const *players_get_combined_pvs(void);
void player_input_mostly_inhibit(bool inhibit);
bool player_teleport(long player_index, long source_unit_index, real_point3d const *position);
void player_over_shield_screen_effect(long player_index);
void player_active_camo_screen_effect(long player_index);
void player_health_pack_screen_effect(long player_index);
bool player_active_camouflage_on(void);
bool player_flashlight_on(void);
long find_best_starting_location_index(long player_index, long unit_definition_index, bool use_seed, bool predicted_spawn);
bool player_spawn(long player_index);
#ifdef DEBUG
bool player_spawn_in_editor(long player_index);
#endif
void players_compute_combined_pvs(unsigned long *combined_pvs, bool local_only, long *activation_reason);
void player_find_action_context(long player_index, s_player_action_context *out_action_context);
bool player_interaction_exists(long player_index, unsigned long object_type_mask, s_player_interaction const *interaction);
bool player_handle_powerup(long player_index, short powerup_type, short duration_in_ticks);
void player_handle_powerup_minor(long player_index, short powerup_type, short minor_duration);
void player_suppress_action(long player_index, bool action_type);
void players_validate_configuration(void);
bool player_data_is_valid(void);
s_persistent_campaign_player const *players_get_persistent_campaign_player_from_player_index(long player_index);
bool players_arm_unit_from_persistent_campaign_data(s_persistent_campaign_player const *campaign_player, long unit_index);
void test_player_teleport(long user_index, long source_user_index);
char const *player_identifier_get_string(s_player_identifier const *player_id);
bool player_identifier_is_guest(s_player_identifier const *player_id);
void player_identifier_build_fake(s_player_identifier *player_id, long fake_index);
bool player_identifier_is_fake(s_player_identifier const *player_id);
char const *clan_identifier_get_string(s_clan_identifier const *clan_id);
void clan_identifier_invalidate(s_clan_identifier *clan_id);
bool clan_identifier_is_valid(s_clan_identifier const *clan_id);
void player_configuration_initialize(s_player_configuration *player_data);
void player_information_initialize(s_player_information *player_data);
long players_first_active_user(void);
bool players_user_is_active(long user_index);
long player_index_from_user_index(long user_index);
long player_get_unit_index_from_user_index(long user_index);
long player_index_from_controller_index(e_controller_index controller_index);
long players_next_active_user(long user_index);
void player_input_enable(bool enable);
long players_user_active_count(void);
void players_initialize_for_saved_game(long game_state_proc_flags);
long player_index_from_unit_index(long unit_index);
long user_index_from_unit_index(long unit_index);
void player_set_unlicensed(long user_index);
void player_appearance_initialize(s_player_appearance *player_appearance);
bool player_appearance_valid(s_player_appearance const *player_appearance);
bool player_input_enabled(void);
void player_copy_object_appearance(long player_index, long object_index);
void player_set_unit_index(long player_index, long unit_index);
void players_detach_from_map(void);
void players_build_persistent_player_options(game_options *options);
void players_store_persistent_campaign_data_on_game_won(game_options *options);
void player_setup_object_appearance(long player_index, object_placement_data *out_placement_data);
void players_handle_deleted_object(long object_index);
void player_died(long player_index);
void player_handle_weapon_added(long player_index, short weapon_inventory_index);
void player_handle_weapon_put_away(long player_index, short weapon_set_index);
void player_approve_pickup_weapon(long player_index, long weapon_index, unit_weapon_pickup_result *pickup_result);
void player_notify_vehicle_ejection_finished(long player_index);
void players_debug_render(void);

/* ---------- globals */

extern s_data_array *player_data;
extern bool disable_player_rotation;
extern real player_rotation_scale;
extern bool debug_render_player_teleport;
extern bool debug_render_players;
extern long override_player_character_type;

/* ---------- inline code */

inline long player_get_unit_index_from_user_index(long user_index)
{
	return players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE;
}

inline long user_index_from_unit_index(long unit_index)
{
	long player_index = player_index_from_unit_index(unit_index);

	return player_index == NONE ? NONE : player_get(player_index)->user_index;
}

#endif // __PLAYERS_H__
