#ifndef __UNIT_ACTION_SYSTEM_H__
#define __UNIT_ACTION_SYSTEM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum e_unit_action
{
	_unit_action_none = NONE,
	_unit_action_primary_weapon_primary_reload = 0,
	_unit_action_primary_weapon_secondary_reload,
	_unit_action_primary_weapon_primary_recoil,
	_unit_action_primary_weapon_secondary_recoil,
	_unit_action_primary_weapon_primary_chamber,
	_unit_action_primary_weapon_secondary_chamber,
	_unit_action_primary_weapon_primary_charged,
	_unit_action_primary_weapon_secondary_charged,
	_unit_action_primary_weapon_switch,
	_unit_action_primary_weapon_drop,
	_unit_action_secondary_weapon_primary_reload,
	_unit_action_secondary_weapon_secondary_reload,
	_unit_action_secondary_weapon_primary_recoil,
	_unit_action_secondary_weapon_secondary_recoil,
	_unit_action_secondary_weapon_primary_chamber,
	_unit_action_secondary_weapon_secondary_chamber,
	_unit_action_secondary_weapon_primary_charged,
	_unit_action_secondary_weapon_secondary_charged,
	_unit_action_secondary_weapon_switch,
	_unit_action_secondary_weapon_drop,
	_unit_action_weapon_pickup,
	_unit_action_weapon_trade,
	_unit_action_grenade,
	_unit_action_open,
	_unit_action_close,
	_unit_action_ai_impulse,
	_unit_action_melee_ai,
	_unit_action_melee_player,
	_unit_action_vehicle_enter,
	_unit_action_vehicle_exit,
	_unit_action_vehicle_exit_immediate,
	_unit_action_vehicle_board,
	_unit_action_vehicle_ejection,
	_unit_action_vehicle_flip,
	_unit_action_climb_attach,
	_unit_action_climb_detach,
	_unit_action_wall_lean,
	_unit_action_wall_lean_open,
	_unit_action_posture,
	_unit_action_posture_exit,
	_unit_action_flight_posture_exit,
	_unit_action_smash,
	_unit_action_vault,
	_unit_action_hoist,
	_unit_action_takeoff,
	_unit_action_perch,
	_unit_action_perch_jump,
	_unit_action_land,
	_unit_action_leap,
	_unit_action_resurrect,
	_unit_action_emit_ai,
	_unit_action_berserk,
	_unit_action_flurry,
	_unit_action_deploy_turret,
	_unit_action_primary_weapon_overheat_enter,
	_unit_action_primary_weapon_overheat_loop,
	_unit_action_primary_weapon_overheat_exit,
	_unit_action_secondary_weapon_overheat_enter,
	_unit_action_secondary_weapon_overheat_loop,
	_unit_action_secondary_weapon_overheat_exit,
	k_unit_action_count
};

/* s_unit_action_state.flags */
enum
{
	_unit_action_vehicle_exit_to_standing_bit = 0,
	_unit_action_vehicle_ejection_kill_bit,
	k_unit_action_flags_count
};

/* s_unit_action_state.throw_state */
enum
{
	_throw_idle = 0,
	_throw_wind_up,
	_throw_in_hand,
	_throw_ending,
	k_throw_state_count
};

enum e_unit_posture
{
	_unit_posture_none = 0,
	_unit_posture_climb,
	_unit_posture_vault,
	_unit_posture_takeoff,
	_unit_posture_land,
	_unit_posture_perch,
	_unit_posture_wall_lean,
	_unit_posture_wall_lean_open,
	k_unit_posture_count
};

enum
{
	_ai_impulse_interpolation_none = 0,
	_ai_impulse_interpolation_short,
	_ai_impulse_interpolation_long,
	k_ai_impulse_interpolation_count
};

enum
{
	_action_corner_none = 0,
	_action_corner_left,
	_action_corner_right,
	_action_bunker,
	k_action_corner_type_count
};

enum
{
	_action_smash_forward = 0,
	_action_smash_left,
	_action_smash_right,
	k_action_smash_direction_count
};

enum
{
	_perch_action_perch_left = 0,
	_perch_action_perch_right,
	_perch_action_perch_center,
	_perch_action_perch_ceiling,
	k_action_perch_direction_count
};

enum
{
	_unit_melee_direction_front = 0,
	_unit_melee_direction_back,
	_unit_melee_direction_offhand,
	_unit_melee_direction_tackle,
	k_unit_melee_direction_count
};

enum
{
	_unit_melee_player_type_none = 0,
	_unit_melee_player_type_strike,
	_unit_melee_player_type_dash,
	k_unit_melee_player_type_count
};

/* unit_action_request.resurrect.type */
enum
{
	_unit_resurrect_front = 0,
	_unit_resurrect_back,
	k_unit_resurrect_type_count
};

/* ---------- forward declarations */

enum e_unit_weapon_config;
enum string_id;
enum e_unit_messages;
struct s_unit_action_player_melee_strike;

/* ---------- types */

struct unit_action_request
{
	long type;
	union
	{
		struct
		{
			bool force_immediate_switch;
			bool switch_silently;
		} weapon_switch;
		struct
		{
			bool dont_ready_next_weapon;
		} weapon_drop;
		struct
		{
			long weapon_index;
			short add_weapon_mode;
		} weapon_pickup;
		struct
		{
			long player_index;
		} weapon_trade;
		struct
		{
			bool network_predicted;
			bool network_throw_immediate;
			real_point3d network_aiming_origin;
			real_vector3d network_aiming_vector;
		} grenade;
		struct
		{
			bool immediate;
			bool startup_only;
		} vehicle_open_or_close;
		struct
		{
			char interpolation_type;
			string_id animation;
			bool valid_alignment;
			real_vector2d alignment;
		} ai_impulse;
		struct
		{
			short melee_direction;
			bool align_facing;
			real_vector2d alignment_vector;
		} melee_ai;
		struct
		{
			short melee_player_type;
			bool melee_prediction_type;
			long target_unit_index;
		} melee_player;
		struct
		{
			long vehicle_index;
			short seat_index;
			bool immediate;
			bool force_entry;
		} vehicle_enter;
		struct
		{
			bool exit_to_standing;
		} vehicle_exit;
		struct
		{
			bool kill;
			bool immediate;
		} vehicle_ejection;
		struct
		{
			long flipper_unit_index;
		} vehicle_flip;
		struct
		{
			real_point3d position;
			real_vector2d alignment;
			bool immediate;
		} climb_attach;
		struct
		{
			short type;
			real_vector3d alignment;
			real_point3d point;
		} climb_detach;
		struct
		{
			real_point3d point;
			real_vector3d alignment;
			short corner_type;
		} wall_lean;
		struct
		{
			e_unit_posture posture_index;
			string_id mode_name;
		} posture;
		struct
		{
			short smash_direction;
			long object_index;
		} smash;
		struct
		{
			real_point3d point;
			real_vector3d alignment;
		} vault;
		struct
		{
			real_point3d point;
			real_vector3d alignment;
		} hoist;
		struct
		{
			bool immediate;
		} takeoff;
		struct
		{
			short perch_type;
			real_point3d point;
			real_vector3d alignment;
		} perch;
		struct
		{
			real_point3d target_point;
		} perch_jump;
		struct
		{
			real_point3d point;
			real_vector3d alignment;
		} land;
		struct
		{
			bool align_facing;
			real_vector2d alignment_vector;
		} leap;
		struct
		{
			short thrash_ticks;
			short type;
		} resurrect;
		struct
		{
			short squad_index;
			short starting_location_index;
		} emit_ai;
		struct
		{
			bool alignment_valid;
			real_vector3d alignment;
		} deploy_turret;
	};
};

/* The action_storage block of a unit. */
struct s_unit_action_state
{
	unsigned long flags;
	c_static_flags<k_unit_action_count> executing_actions;
	char throw_state;
	bool throw_predicted;
	char throw_ticks;
	char throw_full_power_ticks;
	long throw_object_index;
	short throw_type_index;
	char smash_type;
	long smash_object_index;
	short smash_object_ticks;
	short resurrection_ticks;
	real_point3d perch_jump_target_point;
	long player_melee_state;                         /* the string id of the attack, _unit_action_none without one */
	bool player_melee_prediction;
	unsigned char player_melee_scale;
	char player_melee_tick;
	char player_melee_attack_tick;
	char player_melee_combo_tick;
	char player_melee_end_tick;
	c_enum<e_unit_posture, short, _unit_posture_none, k_unit_posture_count> posture;
	short emit_ai_ticks;
	short emit_ai_squad_index;
	short emit_ai_starting_location_index;
	short berserk_ticks;
	bool turret_deployed;
};

/* ---------- prototypes */

bool unit_action_update(long unit_index);
bool unit_action_submit(long unit_index, long action_type);
bool unit_action_submit(long unit_index, unit_action_request const *request);
void unit_action_finished(long unit_index, long action_type);
void unit_action_interrupted(long unit_index, long action_type);
void unit_action_animation_event(long unit_index, long animation_name, long event_flags, long future_event_flags);
void unit_action_animation_finished(long unit_index, long animation_name, long *next_seat_ref, long *next_state_ref);
void unit_action_handle_deleted_object(long unit_index, long deleted_object_index);
void unit_action_posture_evicted(long unit_index);
bool unit_action_executing(long unit_index, long action_type);
bool unit_action_validate_animation(long unit_index, string_id animation_name, bool *combat_animation);
bool unit_action_validate_parallel_impulse(long unit_index, long impulse_name, e_unit_weapon_config weapon_config);
c_enum<e_unit_posture, short, _unit_posture_none, k_unit_posture_count> unit_action_get_current_posture(long unit_index);
long unit_action_get_grenade_throw_state(long unit_index);
bool unit_action_weapon_switch_update(long unit_index, long action_type);
void unit_action_weapon_switch_interrupt(long unit_index, long action_type);
void unit_action_weapon_switch_finished(long unit_index, long action_type);
s_unit_action_player_melee_strike const *unit_action_melee_player_choose_strike(long weapon_index);
bool unit_weapon_in_overheated_loop(long unit_index, long weapon_slot);
void unit_handle_message_from_weapon(long user_index, long weapon_index, e_unit_messages unit_message, long weapon_slot);

#endif // __UNIT_ACTION_SYSTEM_H__
