/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/behavior.h"
#include "ai/squads.h"
#include "animations/animation_channel.h"
#include "animations/animation_constants.h"
#include "animations/animation_interpolation.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "data_mining/data_mining.h"
#include "effects/effects.h"
#include "effects/material_effect_definitions.h"
#include "effects/material_effects.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "game/player_control.h"
#include "game/player_training.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "interface/hud.h"
#include "interface/new_hud_dashlights.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_owner.h"
#include "objects/damage_reporting.h"
#include "objects/object_definitions.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "physics/havok_component.h"
#include "physics/physics_model_definitions.h"
#include "scenario/scenario.h"
#ifndef TAG_BUILD
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_object_constants.h"
#endif
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "..\\units\\unit_action_system.cpp"

static real const k_fire_timer_length = 0.3f;
#ifndef TAG_BUILD
static real const k_smash_forward_velocity = 0.3f;
#else
#define k_smash_forward_velocity (0.1f * k_smash_horizontal_velocity)
#endif
static real const k_unit_interpolation_time_short = 0.1f;
static real const k_unit_interpolation_time_medium = 0.2f;
static real const k_grenade_fumble_velocity_lower_bound = 0.6f;
static real const k_grenade_fumble_velocity_upper_bound = 1.4f;
static real const k_vehicle_seat_impulse_time = 0.2f;
static real const k_melee_dash_maximum_time = 2.0f;
static real const k_melee_dash_lunge_time = 0.15f;
static real const k_melee_airborne_dash_lunge_time = 0.22f;
static real const k_smash_default_key_time = 0.8f;

/* ---------- macros */

#define unit_action_state_get(unit_index, unit) ((s_unit_action_state *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &(unit)->unit.action_storage))

/* ---------- types */

struct s_unit_action_definition
{
	bool (*submit)(long unit_index, unit_action_request const *request);
	bool (*update)(long unit_index, long action_type);
	void (*finished)(long unit_index, long action_type);
	void (*interrupt)(long unit_index, long action_type);
};

struct s_unit_action_player_melee_strike
{
	string_id melee_action;
	e_unit_messages first_person_weapon_message;
	string_id first_person_weapon_attack_animation;
};

/* ---------- prototypes */

static void unit_action_posture_state_clear(long unit_index);
static bool unit_action_weapon_reload_submit_helper(long unit_index, unit_action_request const *request);
static bool unit_action_weapon_reload_submit(long unit_index, long weapon_set_index, long magazine_index);
static bool unit_action_weapon_reload_update_helper(long unit_index, long action_type);
static void unit_action_weapon_reload_interrupt_helper(long unit_index, long action_type);
static bool unit_action_weapon_reaction_submit_helper(long unit_index, unit_action_request const *request);
static bool unit_action_throw_grenade_submit(long unit_index, unit_action_request const *request);
static void unit_throw_grenade_move_to_hand(long unit_index);
static void unit_throw_grenade_release(long unit_index, bool premature, real_point3d const *predicted_aiming_origin, real_vector3d const *predicted_aiming_vector);
static bool unit_action_throw_grenade_update(long unit_index, long action_type);
static void unit_action_throw_grenade_interrupt(long unit_index, long action_type);
static bool unit_action_weapon_switch_submit(long unit_index, unit_action_request const *request);
static bool unit_action_weapon_put_away(long unit_index, bool immediate, bool silent, bool primary_weapon);
static void unit_action_weapon_put_away_end(long unit_index, bool primary_weapon);
static void unit_action_weapon_ready(long unit_index, string_id desired_mode, bool immediate, bool silent, bool primary_weapon);
static void unit_action_weapon_set_unarmed_animation(long unit_index, bool primary_weapon);
static bool unit_action_weapon_drop_submit(long unit_index, unit_action_request const *request);
static bool unit_action_weapon_pickup_submit(long unit_index, unit_action_request const *request);
static bool unit_action_weapon_trade_submit(long unit_index, unit_action_request const *request);
static bool unit_action_open_submit(long unit_index, unit_action_request const *request);
static bool unit_action_vehicle_animation_submit(long unit_index, string_id animation_name);
static void go_to_last_frame_of_open_animation(long unit_index);
static bool unit_action_close_submit(long unit_index, unit_action_request const *request);
static void go_to_last_frame_of_closing_animation(long unit_index);
static bool unit_action_ai_impulse_submit(long unit_index, unit_action_request const *request);
static bool unit_action_melee_ai_submit(long unit_index, unit_action_request const *request);
static bool unit_action_melee_animation(long unit_index, long animation_name, bool align_facing, real_vector2d const *alignment_vector, c_animation_channel const **animation_channel);
static bool unit_action_melee_player_submit(long unit_index, unit_action_request const *request);
static bool unit_action_melee_player_next_animation(long unit_index, long melee_player_type, long target_unit_index, bool melee_prediction_type);
static bool unit_action_melee_player_update(long unit_index, long action_type);
static void unit_action_melee_player_interrupt(long unit_index, long action_type);
static void unit_action_vehicle_entry_finished(long unit_index, long action_type);
static bool unit_action_vehicle_entry_update(long unit_index, long action_type);
static bool unit_action_vehicle_entry_submit(long unit_index, unit_action_request const *request);
static bool unit_action_enter_seat(long unit_index, long parent_unit_index, short seat_index, bool immediate, long action_type, bool *finished_reference, bool force_entry);
static bool unit_action_vehicle_exit_submit(long unit_index, unit_action_request const *request);
static bool unit_action_exit_seat(long unit_index);
static void unit_action_exit_seat_end(long unit_index, bool exit_to_standing);
static void unit_action_vehicle_exit_finished(long unit_index, long action_type);
static void unit_action_vehicle_exit_internal(long unit_index, bool exit_to_standing, bool kill);
static bool unit_action_vehicle_exit_immediate_submit(long unit_index, unit_action_request const *request);
static bool unit_action_vehicle_exit_update(long unit_index, long action_type);
static bool unit_action_vehicle_board_submit(long unit_index, unit_action_request const *request);
static bool unit_allowed_to_launch_board(long unit_index, long vehicle_unit_index, short destination_seat_index);
static void unit_action_vehicle_board_finished(long unit_index, long action_type);
static bool unit_action_vehicle_board_update(long unit_index, long action_type);
static bool unit_action_vehicle_ejection_submit(long unit_index, unit_action_request const *request);
static void unit_action_vehicle_ejection_finished(long unit_index, long action_type);
static void unit_action_vehicle_ejection_interrupt(long unit_index, long action_type);
static bool unit_action_vehicle_ejection_update(long unit_index, long action_type);
static bool unit_action_vehicle_flip_submit(long unit_index, unit_action_request const *request);
static bool unit_action_climb_attach_submit(long unit_index, unit_action_request const *request);
static void unit_action_climb_attach_finished(long unit_index, long action_type);
static bool unit_action_climb_detach_submit(long unit_index, unit_action_request const *request);
static void unit_action_climb_detach_finished(long unit_index, long action_type);
static bool unit_action_wall_lean_submit(long unit_index, unit_action_request const *request);
static bool unit_action_wall_lean_open_submit(long unit_index, unit_action_request const *request);
static bool unit_action_set_posture_submit(long unit_index, unit_action_request const *request);
static bool unit_action_posture_exit_submit(long unit_index, unit_action_request const *request);
static void unit_action_posture_exit_end(long unit_index);
static void unit_action_posture_exit_end(long unit_index, string_id mode_name, string_id state_name);
static void unit_action_posture_exit_finished(long unit_index, long action_type);
static bool unit_action_flight_posture_exit_submit(long unit_index, unit_action_request const *request);
static void unit_action_flight_posture_exit_finished(long unit_index, long action_type);
static bool unit_action_smash_submit(long unit_index, unit_action_request const *request);
static bool unit_action_smash_update(long unit_index, long action_type);
static bool unit_action_vault_submit(long unit_index, unit_action_request const *request);
static void unit_action_vault_finished(long unit_index, long action_type);
static bool unit_action_hoist_submit(long unit_index, unit_action_request const *request);
static void unit_action_hoist_finished(long unit_index, long action_type);
static bool unit_action_takeoff_submit(long unit_index, unit_action_request const *request);
static void unit_action_takeoff_finished(long unit_index, long action_type);
static bool unit_action_land_submit(long unit_index, unit_action_request const *request);
static void unit_action_land_finished(long unit_index, long action_type);
static bool unit_action_perch_submit(long unit_index, unit_action_request const *request);
static bool unit_action_perch_jump_submit(long unit_index, unit_action_request const *request);
static void unit_action_perch_jump_finished(long unit_index, long action_type);
static bool unit_action_leap_submit(long unit_index, unit_action_request const *request);
static void unit_action_leap_finished(long unit_index, long action_type);
static bool unit_action_resurrect_submit(long unit_index, unit_action_request const *request);
static bool unit_action_resurrect_update(long unit_index, long action_type);
static bool unit_action_emit_ai_submit(long vehicle_index, unit_action_request const *request);
static bool launch_emit_animation(long vehicle_index, s_unit_action_state *action_state);
static bool unit_action_emit_ai_update(long unit_index, long action_type);
static bool unit_action_berserk_submit(long unit_index, unit_action_request const *request);
static bool unit_action_berserk_update(long unit_index, long action_type);
static bool unit_action_flurry_submit(long unit_index, unit_action_request const *request);
static bool unit_action_deploy_turret_submit(long unit_index, unit_action_request const *request);
static bool unit_action_deploy_turret_update(long unit_index, long action_type);
static void deploy_turret(long unit_index);
static void unit_action_deploy_turret_finished(long unit_index, long action_type);
static void unit_align_facing(long unit_index, real_vector2d const *alignment_vector);
static void unit_align_facing_to_aiming(long unit_index);
static bool unit_action_set_posture(long unit_index, e_unit_posture posture_index, string_id mode_name, real_point3d const *position, real_vector3d const *alignment);
static bool unit_action_set_posture(long unit_index, e_unit_posture posture_index, string_id state_name, string_id mode_name, real_point3d const *position, real_vector3d const *alignment);
static bool unit_action_fix_pill(long unit_index, string_id mode_name, string_id state_name);
static void unit_action_send_message_to_first_person(long unit_index, e_unit_messages unit_message);

/* ---------- globals */

static s_unit_action_definition unit_action_weapon_reload_definition =
{
	unit_action_weapon_reload_submit_helper,
	unit_action_weapon_reload_update_helper,
	NULL,
	unit_action_weapon_reload_interrupt_helper
};

static s_unit_action_definition unit_action_weapon_reaction_definition =
{
	unit_action_weapon_reaction_submit_helper,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_weapon_switch_definition =
{
	unit_action_weapon_switch_submit,
	unit_action_weapon_switch_update,
	unit_action_weapon_switch_finished,
	unit_action_weapon_switch_interrupt
};

static s_unit_action_definition unit_action_weapon_drop_definition =
{
	unit_action_weapon_drop_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_weapon_pickup_definition =
{
	unit_action_weapon_pickup_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_weapon_trade_definition =
{
	unit_action_weapon_trade_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_grenade_definition =
{
	unit_action_throw_grenade_submit,
	unit_action_throw_grenade_update,
	NULL,
	unit_action_throw_grenade_interrupt
};

static s_unit_action_definition unit_action_open_definition =
{
	unit_action_open_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_close_definition =
{
	unit_action_close_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_ai_impulse_definition =
{
	unit_action_ai_impulse_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_melee_ai_definition =
{
	unit_action_melee_ai_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_melee_player_definition =
{
	unit_action_melee_player_submit,
	unit_action_melee_player_update,
	NULL,
	unit_action_melee_player_interrupt
};

static s_unit_action_definition unit_action_vehicle_entry_definition =
{
	unit_action_vehicle_entry_submit,
	unit_action_vehicle_entry_update,
	unit_action_vehicle_entry_finished,
	NULL
};

static s_unit_action_definition unit_action_vehicle_exit_definition =
{
	unit_action_vehicle_exit_submit,
	unit_action_vehicle_exit_update,
	unit_action_vehicle_exit_finished,
	NULL
};

static s_unit_action_definition unit_action_vehicle_exit_immediate_definition =
{
	unit_action_vehicle_exit_immediate_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_vehicle_board_definition =
{
	unit_action_vehicle_board_submit,
	unit_action_vehicle_board_update,
	unit_action_vehicle_board_finished,
	NULL
};

static s_unit_action_definition unit_action_vehicle_ejection_definition =
{
	unit_action_vehicle_ejection_submit,
	unit_action_vehicle_ejection_update,
	unit_action_vehicle_ejection_finished,
	unit_action_vehicle_ejection_interrupt
};

static s_unit_action_definition unit_action_vehicle_flip_definition =
{
	unit_action_vehicle_flip_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_climb_attach_definition =
{
	unit_action_climb_attach_submit,
	NULL,
	unit_action_climb_attach_finished,
	NULL
};

static s_unit_action_definition unit_action_climb_detach_definition =
{
	unit_action_climb_detach_submit,
	NULL,
	unit_action_climb_detach_finished,
	NULL
};

static s_unit_action_definition unit_action_wall_lean_definition =
{
	unit_action_wall_lean_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_wall_lean_open_definition =
{
	unit_action_wall_lean_open_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_posture_definition =
{
	unit_action_set_posture_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_posture_exit_definition =
{
	unit_action_posture_exit_submit,
	NULL,
	unit_action_posture_exit_finished,
	NULL
};

static s_unit_action_definition unit_action_flight_posture_exit_definition =
{
	unit_action_flight_posture_exit_submit,
	NULL,
	unit_action_flight_posture_exit_finished,
	NULL
};

static s_unit_action_definition unit_action_smash_definition =
{
	unit_action_smash_submit,
	unit_action_smash_update,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_vault_definition =
{
	unit_action_vault_submit,
	NULL,
	unit_action_vault_finished,
	NULL
};

static s_unit_action_definition unit_action_hoist_definition =
{
	unit_action_hoist_submit,
	NULL,
	unit_action_hoist_finished,
	NULL
};

static s_unit_action_definition unit_action_takeoff_definition =
{
	unit_action_takeoff_submit,
	NULL,
	unit_action_takeoff_finished,
	NULL
};

static s_unit_action_definition unit_action_perch_definition =
{
	unit_action_perch_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_perch_jump_definition =
{
	unit_action_perch_jump_submit,
	NULL,
	unit_action_perch_jump_finished,
	NULL
};

static s_unit_action_definition unit_action_land_definition =
{
	unit_action_land_submit,
	NULL,
	unit_action_land_finished,
	NULL
};

static s_unit_action_definition unit_action_leap_definition =
{
	unit_action_leap_submit,
	NULL,
	unit_action_leap_finished,
	NULL
};

static s_unit_action_definition unit_action_resurrect_definition =
{
	unit_action_resurrect_submit,
	unit_action_resurrect_update,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_emit_ai_definition =
{
	unit_action_emit_ai_submit,
	unit_action_emit_ai_update,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_berserk_definition =
{
	unit_action_berserk_submit,
	unit_action_berserk_update,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_flurry_definition =
{
	unit_action_flurry_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_deploy_turret_definition =
{
	unit_action_deploy_turret_submit,
	unit_action_deploy_turret_update,
	unit_action_deploy_turret_finished,
	NULL
};

static s_unit_action_definition *unit_action_definitions[k_unit_action_count] =
{
	&unit_action_weapon_reload_definition,
	&unit_action_weapon_reload_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_switch_definition,
	&unit_action_weapon_drop_definition,
	&unit_action_weapon_reload_definition,
	&unit_action_weapon_reload_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_switch_definition,
	&unit_action_weapon_drop_definition,
	&unit_action_weapon_pickup_definition,
	&unit_action_weapon_trade_definition,
	&unit_action_grenade_definition,
	&unit_action_open_definition,
	&unit_action_close_definition,
	&unit_action_ai_impulse_definition,
	&unit_action_melee_ai_definition,
	&unit_action_melee_player_definition,
	&unit_action_vehicle_entry_definition,
	&unit_action_vehicle_exit_definition,
	&unit_action_vehicle_exit_immediate_definition,
	&unit_action_vehicle_board_definition,
	&unit_action_vehicle_ejection_definition,
	&unit_action_vehicle_flip_definition,
	&unit_action_climb_attach_definition,
	&unit_action_climb_detach_definition,
	&unit_action_wall_lean_definition,
	&unit_action_wall_lean_open_definition,
	&unit_action_posture_definition,
	&unit_action_posture_exit_definition,
	&unit_action_flight_posture_exit_definition,
	&unit_action_smash_definition,
	&unit_action_vault_definition,
	&unit_action_hoist_definition,
	&unit_action_takeoff_definition,
	&unit_action_perch_definition,
	&unit_action_perch_jump_definition,
	&unit_action_land_definition,
	&unit_action_leap_definition,
	&unit_action_resurrect_definition,
	&unit_action_emit_ai_definition,
	&unit_action_berserk_definition,
	&unit_action_flurry_definition,
	&unit_action_deploy_turret_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition
};

static profile_section profile_section_unit_action_submit = { "unit_action_submit", NONE, true };

static s_unit_action_player_melee_strike const k_melee_player_strikes[] =
{
	{ _string_id_melee_strike_1, _unit_message_melee_strike_1, _string_id_melee_strike_1 },
	{ _string_id_melee_strike_2, _unit_message_melee_strike_2, _string_id_melee_strike_2 },
	{ _string_id_melee_strike_3, _unit_message_melee_strike_3, _string_id_melee_strike_3 },
	{ _string_id_melee_strike_4, _unit_message_melee_strike_4, _string_id_melee_strike_4 }
};

static profile_section profile_section_unit_action_exit_seat_end = { "unit_action_exit_seat_end", NONE, true };

/* ---------- code */

bool unit_action_update(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool awake = false;

	for (long action_type = 0; action_type < k_unit_action_count; action_type++)
	{
		if (unit_action_state->executing_actions.test(action_type))
		{
			s_unit_action_definition const *action_definition = unit_action_definitions[action_type];

			match_assert(THIS_FILE, 283, action_definition);

			if (action_definition->update)
			{
				if (action_definition->update(unit_index, action_type))
				{
					awake = true;
				}
				else
				{
					unit_action_state->executing_actions.set(action_type, false);
				}
			}
		}
	}

	return awake;
}

bool unit_action_submit(long unit_index, long action_type)
{
	unit_action_request request;

	csmemset(&request, 0, sizeof(request));
	request.type = action_type;

	return unit_action_submit(unit_index, &request);
}

bool unit_action_submit(long unit_index, unit_action_request const *request)
{
	c_profile_section_scoped profile_scope_unit_action_submit(&profile_section_unit_action_submit);
	s_unit_action_definition const *action_definition;
	bool result = true;

	match_assert(THIS_FILE, 326, request);
	match_assert(THIS_FILE, 327, request->type>=0 && request->type<k_unit_action_count);

	action_definition = unit_action_definitions[request->type];

	match_assert(THIS_FILE, 330, action_definition);
	match_assert(THIS_FILE, 331, action_definition->submit);

	object_wake(unit_index);
	result = action_definition->submit(unit_index, request);

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->unit.player_index != NONE)
		{
			player_training_unit_submitted_action(unit->unit.player_index, unit_index, request->type, result);
		}
	}

	return result;
}

void unit_action_finished(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	s_unit_action_definition const *action_definition = unit_action_definitions[action_type];

	if (action_definition->finished)
	{
		action_definition->finished(unit_index, action_type);
	}

	unit_action_state->executing_actions.set(action_type, false);
}

void unit_action_interrupted(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	s_unit_action_definition const *action_definition = unit_action_definitions[action_type];

	if (action_definition->interrupt)
	{
		action_definition->interrupt(unit_index, action_type);
	}

	unit_action_state->executing_actions.set(action_type, false);
}

void unit_action_animation_event(long unit_index, long animation_name, long event_flags, long future_event_flags)
{
	if (TEST_BIT(event_flags, _animation_frame_event_primary_key_frame_bit))
	{
		switch (animation_name)
		{
		case _string_id_melee:
		case _string_id_leap_melee:
		case _string_id_melee_back:
		case _string_id_melee_lunge:
		case _string_id_melee_1sthit:
		case _string_id_melee_2ndhit:
		case _string_id_melee_3rdhit:
		case _string_id_melee_tackle:
		case _string_id_melee_airborne:
		case _string_id_melee_off_hand:
		case _string_id_melee_1sthit2idle:
		case _string_id_melee_2ndhit2idle:
		case _string_id_melee_lunge_airborne:
			if (unit_action_executing(unit_index, _unit_action_melee_ai))
			{
				unit_cause_ai_melee_attack(unit_index, _unit_melee_default);

				if (!TEST_BIT(future_event_flags, _animation_frame_event_primary_key_frame_bit))
				{
					unit_action_finished(unit_index, _unit_action_melee_ai);
				}
			}
			break;

		case _string_id_leap_land:
			unit_cause_ai_melee_attack(unit_index, _unit_melee_landing);
			break;

		case _string_id_melee_flurry:
			unit_cause_ai_melee_attack(unit_index, _unit_melee_flurry);
			break;
		}
	}
}

void unit_action_animation_finished(long unit_index, long animation_name, long *next_seat_ref, long *next_state_ref)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	long next_seat = _string_id_current;
	long next_state = _string_id_current;

	if (next_seat_ref)
	{
		next_seat = *next_seat_ref;
	}

	if (next_state_ref)
	{
		next_state = *next_state_ref;
	}

	if (unit_is_in_entering_state(unit_index))
	{
		unit_datum *local_unit = unit_get(unit_index);
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, local_unit, &match_assert_return(THIS_FILE, 467, local_unit)->object.animation_manager);
		string_id mode_name = animation_manager->get_mode_name();

		if (mode_name == _string_id_corner_cover_left || mode_name == _string_id_corner_cover_right || mode_name == _string_id_bunker_cover)
		{
			unit_action_finished(unit_index, _unit_action_wall_lean);
			next_seat = _string_id_current;
			next_state = _string_id_idle;
		}
		else if (mode_name == _string_id_vault)
		{
			unit_action_finished(unit_index, _unit_action_vault);
			next_seat = _string_id_combat;
			next_state = _string_id_airborne;
		}
		else if (mode_name == _string_id_hoist)
		{
			unit_action_finished(unit_index, _unit_action_hoist);
			next_seat = _string_id_combat;
			next_state = _string_id_idle;
		}
		else if (mode_name == _string_id_perch_wall_left ||
			mode_name == _string_id_perch_wall_right ||
			mode_name == _string_id_perch_wall_center ||
			mode_name == _string_id_perch_wall_ceiling)
		{
			unit_action_finished(unit_index, _unit_action_perch);
			next_seat = _string_id_current;
			next_state = _string_id_idle;
		}
		else
		{
			unit_action_finished(unit_index, _unit_action_vehicle_enter);
		}
	}
	else
	{
		switch (animation_name)
		{
		case _string_id_put_away:
			unit_action_finished(unit_index, _unit_action_primary_weapon_switch);
			break;

		case _string_id_put_away_left:
			unit_action_finished(unit_index, _unit_action_secondary_weapon_switch);
			break;

		case _string_id_attach:
			unit_action_finished(unit_index, _unit_action_climb_attach);
			next_seat = _string_id_climb;
			next_state = _string_id_idle;
			break;

		case _string_id_detach:
			unit_action_finished(unit_index, _unit_action_climb_detach);
			next_seat = _string_id_combat;
			next_state = _string_id_airborne;
			break;

		case _string_id_exit:
			if (unit_action_get_current_posture(unit_index) != _unit_posture_none)
			{
				if (unit_action_state->executing_actions.test(_unit_action_flight_posture_exit))
				{
					unit_action_finished(unit_index, _unit_action_flight_posture_exit);
					next_seat = _string_id_flight;
					next_state = _string_id_idle;
				}
				else if (unit_action_state->executing_actions.test(_unit_action_perch_jump))
				{
					unit_action_finished(unit_index, _unit_action_perch_jump);
					next_seat = _string_id_combat;
					next_state = _string_id_idle;
				}
				else
				{
					unit_action_finished(unit_index, _unit_action_posture_exit);
					next_seat = _string_id_combat;
					next_state = _string_id_airborne;
				}
			}
			else
			{
				unit_action_finished(unit_index, _unit_action_vehicle_exit);
				next_seat = _string_id_combat;
				next_state = _string_id_airborne;
			}
			break;

		case _string_id_ejection:
			unit_action_finished(unit_index, _unit_action_vehicle_ejection);
			break;

		case _string_id_board:
			unit_action_finished(unit_index, _unit_action_vehicle_board);
			break;

		case _string_id_takeoff:
			unit_action_finished(unit_index, _unit_action_takeoff);
			next_seat = _string_id_flight;
			next_state = _string_id_idle;
			break;

		case _string_id_deploy:
			unit_action_finished(unit_index, _unit_action_deploy_turret);
			next_seat = _string_id_combat;
			next_state = _string_id_idle;
			break;

		case _string_id_land:
			unit_action_finished(unit_index, _unit_action_land);
			next_seat = _string_id_combat;
			next_state = _string_id_idle;
			break;

		case _string_id_leap_start:
			unit_action_finished(unit_index, _unit_action_leap);
			next_state = _string_id_leap_airborne;
			break;

		case _string_id_resurrect_front:
		case _string_id_resurrect_back:
			unit_action_finished(unit_index, _unit_action_resurrect);
			next_state = _string_id_idle;
			next_seat = _string_id_combat;
			break;

		case _string_id_emitting:
			next_state = _string_id_idle;
			next_seat = _string_id_current;
			break;

		case _string_id_overheating:
			unit_action_submit(unit_index, _unit_action_primary_weapon_overheat_loop);
			break;

		case _string_id_overheating_left:
			unit_action_submit(unit_index, _unit_action_secondary_weapon_overheat_loop);
			break;

		case _string_id_overheated:
			unit_action_submit(unit_index, _unit_action_primary_weapon_overheat_loop);
			break;

		case _string_id_overheated_left:
			unit_action_submit(unit_index, _unit_action_secondary_weapon_overheat_loop);
			break;
		}
	}

	if (animation_name == _string_id_fire_2)
	{
		long weapon_index = unit_get_current_primary_weapon(unit_index);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

			if (weapon_definition->weapon.weapon_type == _weapon_type_plasma_pistol)
			{
				unit_action_submit(unit_index, _unit_action_primary_weapon_overheat_loop);
			}
		}
	}
	else if (animation_name == _string_id_fire_2_left)
	{
		long weapon_index = unit_get_current_secondary_weapon(unit_index);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

			if (weapon_definition->weapon.weapon_type == _weapon_type_plasma_pistol)
			{
				unit_action_submit(unit_index, _unit_action_secondary_weapon_overheat_loop);
			}
		}
	}

	if (next_seat_ref)
	{
		*next_seat_ref = next_seat;
	}

	if (next_state_ref)
	{
		*next_state_ref = next_state;
	}
}

void unit_action_handle_deleted_object(long unit_index, long deleted_object_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *action_state = unit_action_state_get(unit_index, unit);

	if (action_state->throw_object_index == deleted_object_index)
	{
		action_state->throw_object_index = NONE;
		action_state->throw_type_index = NONE;
	}

	if (action_state->smash_object_index == deleted_object_index)
	{
		action_state->smash_object_index = NONE;
	}
}

void unit_action_posture_evicted(long unit_index)
{
	unit_action_posture_exit_end(unit_index);
	unit_action_posture_state_clear(unit_index);
}

static void unit_action_posture_state_clear(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	unit_action_state->executing_actions.clear();
	unit_action_state->posture = _unit_posture_none;
}

bool unit_action_executing(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	match_assert(THIS_FILE, 772, action_type>=0 && action_type<k_unit_action_count);

	return unit_action_state->executing_actions.test(action_type);
}

bool unit_action_validate_animation(long unit_index, string_id animation_name, bool *combat_animation)
{
	bool result = false;

	if (combat_animation)
	{
		*combat_animation = false;
	}

	if (unit_animation_test_seat_and_impulse(unit_index, _string_id_current, animation_name))
	{
		result = true;
	}
	else if (unit_animation_test_seat_and_state(unit_index, _string_id_current, animation_name))
	{
		result = true;
	}
	else if (combat_animation)
	{
		string_id current_mode;
		string_id current_state;

		if (unit_animation_get_seat_and_state(unit_index, &current_mode, &current_state) && current_mode == _string_id_patrol)
		{
			if (unit_animation_test_seat_and_impulse(unit_index, _string_id_combat, animation_name))
			{
				result = true;
				*combat_animation = true;
			}
			else if (unit_animation_test_seat_and_state(unit_index, _string_id_combat, animation_name))
			{
				result = true;
				*combat_animation = true;
			}
		}
	}

	return result;
}

bool unit_action_validate_parallel_impulse(long unit_index, long impulse_name, e_unit_weapon_config weapon_config)
{
	bool result = unit_animation_validate_parallel_impulse(unit_index, impulse_name, weapon_config);

	return result;
}

c_enum<e_unit_posture, short, _unit_posture_none, k_unit_posture_count> unit_action_get_current_posture(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	return unit_action_state->posture;
}

long unit_action_get_grenade_throw_state(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *action_state = unit_action_state_get(unit_index, unit);

	return action_state->throw_state;
}

static bool unit_action_weapon_reload_submit_helper(long unit_index, unit_action_request const *request)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	long weapon_set_index;
	long magazine_index;
	bool result = false;

	switch (request->type)
	{
	case _unit_action_primary_weapon_primary_reload:
	case _unit_action_primary_weapon_secondary_reload:
		weapon_set_index = _unit_weapon_set_primary;
		break;

	case _unit_action_secondary_weapon_primary_reload:
	case _unit_action_secondary_weapon_secondary_reload:
		weapon_set_index = _unit_weapon_set_secondary;
		break;

	default:
		match_unreachable(THIS_FILE, 966);
		break;
	}

	switch (request->type)
	{
	case _unit_action_primary_weapon_primary_reload:
	case _unit_action_secondary_weapon_primary_reload:
		magazine_index = 0;
		break;

	case _unit_action_primary_weapon_secondary_reload:
	case _unit_action_secondary_weapon_secondary_reload:
		magazine_index = 1;
		break;

	default:
		match_unreachable(THIS_FILE, 982);
		break;
	}

	if (unit_action_weapon_reload_submit(unit_index, weapon_set_index, magazine_index))
	{
		unit_action_state->executing_actions.set(request->type, true);
		result = true;
	}

	return result;
}

static bool unit_action_weapon_reload_submit(long unit_index, long weapon_set_index, long magazine_index)
{
	long switch_weapon_action_index;
	string_id action_animation;
	e_unit_weapon_config weapon_config;
	long weapon_index;
	bool result = false;

	match_assert(THIS_FILE, 862, weapon_set_index>=0 && weapon_set_index<k_unit_weapon_set_count);
	match_assert(THIS_FILE, 863, magazine_index>=0 && magazine_index<MAXIMUM_NUMBER_OF_MAGAZINES_PER_WEAPON);

	if (weapon_set_index == _unit_weapon_set_primary)
	{
		switch_weapon_action_index = _unit_action_primary_weapon_switch;
		action_animation = magazine_index == 0 ? _string_id_reload_1 : _string_id_reload_2;
		weapon_config = k_unit_animation_current_weapon_config;
	}
	else
	{
		switch_weapon_action_index = _unit_action_secondary_weapon_switch;
		action_animation = magazine_index == 0 ? _string_id_reload_1_left : _string_id_reload_2_left;
		weapon_config = k_unit_animation_secondary_weapon_only;
	}

	if (!unit_animation_prevents_impulse(unit_index) &&
		!unit_acceleration_prevent_action(unit_index) &&
		!unit_action_executing(unit_index, _unit_action_grenade))
	{
		if (unit_action_executing(unit_index, switch_weapon_action_index) &&
			unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.desired_weapon_set.weapon_indices[weapon_set_index]) != NONE)
		{
			unit_action_interrupted(unit_index, switch_weapon_action_index);
		}

		unit_action_interrupted(unit_index, _unit_action_melee_ai);
		unit_action_interrupted(unit_index, _unit_action_melee_player);

		weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);

		if (weapon_index != NONE && weapon_reload(weapon_index, magazine_index))
		{
			unit_unzoom(unit_index, false);

			if (!weapon_magazine_starting_continuous_reload(weapon_index, (short)magazine_index))
			{
				unit_datum *unit;

				unit_animation_start_action(unit_index, action_animation, weapon_config, k_standard_interpolation_time, NULL);
				unit = unit_get(unit_index);

				if (unit->unit.player_index != NONE)
				{
					weapon_datum *weapon = weapon_get(weapon_index);

					data_mine_insert_equipment_event(_event_sp_game_weapon_reload, unit->unit.player_index, weapon->definition_index);
				}
			}

			result = true;
		}
	}

	return result;
}

static bool unit_action_weapon_reload_update_helper(long unit_index, long action_type)
{
	long current_weapon_index;
	short magazine_index;
	bool result = false;

	switch (action_type)
	{
	case _unit_action_primary_weapon_primary_reload:
	case _unit_action_primary_weapon_secondary_reload:
		current_weapon_index = unit_get_current_primary_weapon(unit_index);
		break;

	case _unit_action_secondary_weapon_primary_reload:
	case _unit_action_secondary_weapon_secondary_reload:
		current_weapon_index = unit_get_current_secondary_weapon(unit_index);
		break;

	default:
		match_unreachable(THIS_FILE, 1016);
		break;
	}

	switch (action_type)
	{
	case _unit_action_primary_weapon_primary_reload:
	case _unit_action_secondary_weapon_primary_reload:
		magazine_index = 0;
		break;

	case _unit_action_primary_weapon_secondary_reload:
	case _unit_action_secondary_weapon_secondary_reload:
		magazine_index = 1;
		break;

	default:
		match_unreachable(THIS_FILE, 1032);
		break;
	}

	if (current_weapon_index != NONE)
	{
		result = weapon_reloading(current_weapon_index, magazine_index);
	}

	return result;
}

static void unit_action_weapon_reload_interrupt_helper(long unit_index, long action_type)
{
	long current_weapon_index;

	switch (action_type)
	{
	case _unit_action_primary_weapon_primary_reload:
	case _unit_action_primary_weapon_secondary_reload:
		current_weapon_index = unit_get_current_primary_weapon(unit_index);
		break;

	case _unit_action_secondary_weapon_primary_reload:
	case _unit_action_secondary_weapon_secondary_reload:
		current_weapon_index = unit_get_current_secondary_weapon(unit_index);
		break;

	default:
		match_unreachable(THIS_FILE, 1063);
		break;
	}

	if (current_weapon_index != NONE)
	{
		weapon_stop_reload(current_weapon_index);
	}
}

static bool unit_action_weapon_reaction_submit_helper(long unit_index, unit_action_request const *request)
{
	string_id action_animation;
	e_unit_weapon_config weapon_config;
	real interpolation_time = k_standard_interpolation_time / 4.0f;

	switch (request->type)
	{
	case _unit_action_primary_weapon_primary_recoil:
	case _unit_action_primary_weapon_secondary_recoil:
		interpolation_time = 0.0f;
		weapon_config = k_unit_animation_current_weapon_config;
		break;

	case _unit_action_primary_weapon_primary_chamber:
	case _unit_action_primary_weapon_secondary_chamber:
	case _unit_action_primary_weapon_primary_charged:
	case _unit_action_primary_weapon_secondary_charged:
	case _unit_action_primary_weapon_overheat_enter:
	case _unit_action_primary_weapon_overheat_loop:
	case _unit_action_primary_weapon_overheat_exit:
		weapon_config = k_unit_animation_current_weapon_config;
		break;

	case _unit_action_secondary_weapon_primary_recoil:
	case _unit_action_secondary_weapon_secondary_recoil:
		interpolation_time = 0.0f;
		/* an original bug: this should be k_unit_animation_secondary_weapon_only like the actions below;
		   the recoil of the left weapon plays on the channel and with the animations of the right one */
		weapon_config = k_unit_animation_current_weapon_config;
		break;

	case _unit_action_secondary_weapon_primary_chamber:
	case _unit_action_secondary_weapon_secondary_chamber:
	case _unit_action_secondary_weapon_primary_charged:
	case _unit_action_secondary_weapon_secondary_charged:
	case _unit_action_secondary_weapon_overheat_enter:
	case _unit_action_secondary_weapon_overheat_loop:
	case _unit_action_secondary_weapon_overheat_exit:
		weapon_config = k_unit_animation_secondary_weapon_only;
		break;

	default:
		match_unreachable(THIS_FILE, 1127);
		break;
	}

	switch (request->type)
	{
	case _unit_action_primary_weapon_primary_recoil:
		action_animation = _string_id_fire_1;
		break;

	case _unit_action_primary_weapon_secondary_recoil:
		action_animation = _string_id_fire_2;
		break;

	case _unit_action_primary_weapon_primary_chamber:
		action_animation = _string_id_chamber_1;
		break;

	case _unit_action_primary_weapon_secondary_chamber:
		action_animation = _string_id_chamber_2;
		break;

	case _unit_action_primary_weapon_primary_charged:
		action_animation = _string_id_charged_1;
		break;

	case _unit_action_primary_weapon_secondary_charged:
		action_animation = _string_id_charged_2;
		break;

	case _unit_action_secondary_weapon_primary_recoil:
		action_animation = _string_id_fire_1_left;
		break;

	case _unit_action_secondary_weapon_secondary_recoil:
		action_animation = _string_id_fire_2_left;
		break;

	case _unit_action_secondary_weapon_primary_chamber:
		action_animation = _string_id_chamber_1_left;
		break;

	case _unit_action_secondary_weapon_secondary_chamber:
		action_animation = _string_id_chamber_2_left;
		break;

	case _unit_action_secondary_weapon_primary_charged:
		action_animation = _string_id_charged_1_left;
		break;

	case _unit_action_secondary_weapon_secondary_charged:
		action_animation = _string_id_charged_2_left;
		break;

	case _unit_action_primary_weapon_overheat_enter:
		action_animation = _string_id_overheating;
		break;

	case _unit_action_primary_weapon_overheat_loop:
		action_animation = _string_id_overheated;
		break;

	case _unit_action_primary_weapon_overheat_exit:
		action_animation = _string_id_o_h_exit;
		break;

	case _unit_action_secondary_weapon_overheat_enter:
		action_animation = _string_id_overheating_left;
		break;

	case _unit_action_secondary_weapon_overheat_loop:
		action_animation = _string_id_overheated_left;
		break;

	case _unit_action_secondary_weapon_overheat_exit:
		action_animation = _string_id_o_h_exit_left;
		break;

	default:
		match_unreachable(THIS_FILE, 1152);
		break;
	}

	return unit_animation_start_action(unit_index, action_animation, weapon_config, interpolation_time, NULL);
}

static bool unit_action_throw_grenade_submit(long unit_index, unit_action_request const *request)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	s_game_globals_grenade *grenade = NULL;
	long weapon_index = unit_get_current_primary_weapon(unit_index);
	bool result = false;

	if (unit->unit.current_grenade_index != NONE)
	{
		match_assert(THIS_FILE, 1529, unit->unit.current_grenade_index>=0 && unit->unit.current_grenade_index<k_unit_grenade_types_count);

		grenade = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), grenades, unit->unit.current_grenade_index, s_game_globals_grenade);
	}

	if (unit->object.object_identifier.get_type() == _object_type_biped &&
		!weapon_prevents_grenade_throwing(weapon_index) &&
		((!unit_animation_prevents_impulse(unit_index) && !unit_acceleration_prevent_action(unit_index)) || request->grenade.network_throw_immediate))
	{
		bool allow_throw = true;

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
			match_assert(THIS_FILE, 1547, parent_unit);
			unit_definition *parent_definition = unit_definition_get(parent_unit->definition_index);
			match_assert(THIS_FILE, 1549, parent_definition);
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1550, parent_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);
			object_marker garbage;
			match_assert(THIS_FILE, 1551, seat);

			if (!seat->flags.test(_unit_seat_allows_weapons_bit))
			{
				allow_throw = false;
			}

			if (seat->flags.test(_unit_seat_boarding_bit))
			{
				if (seat->boarding_grenade_marker == _string_id_empty_string ||
					object_get_markers_by_string_id(unit->object.parent_object_index, seat->boarding_grenade_marker, &garbage, 1) != 1)
				{
					allow_throw = false;
					grenade = NULL;
				}
			}
		}

		if (grenade && unit_get_grenade_count(unit_index, unit_get_current_grenade_type(unit_index)) > 0)
		{
			if (request->grenade.network_throw_immediate || !unit_action_state->executing_actions.test(_unit_action_grenade))
			{
				c_animation_channel const *animation_channel = NULL;
				bool overheated = unit_weapon_in_overheated_loop(unit_index, _unit_weapon_set_primary);

				unit_action_interrupted(unit_index, _unit_action_grenade);
				unit_action_interrupted(unit_index, _unit_action_primary_weapon_switch);
				unit_action_interrupted(unit_index, _unit_action_secondary_weapon_switch);
				unit_action_interrupted(unit_index, _unit_action_primary_weapon_primary_reload);
				unit_action_interrupted(unit_index, _unit_action_secondary_weapon_primary_reload);
				unit_action_interrupted(unit_index, _unit_action_melee_player);
				unit_action_submit(unit_index, _unit_action_secondary_weapon_drop);

				if (request->grenade.network_throw_immediate)
				{
					unit_action_state->throw_state = _throw_wind_up;
					unit_action_state->throw_ticks = 0;
					unit_action_state->throw_predicted = false;
					unit_throw_grenade_move_to_hand(unit_index);
					unit_throw_grenade_release(unit_index, false, &request->grenade.network_aiming_origin, &request->grenade.network_aiming_vector);
				}
				else
				{
					bool animation_started = false;

					if (overheated)
					{
						animation_started = unit_animation_start_action(unit_index, _string_id_throw_overheated, k_unit_animation_current_weapon_config, k_standard_interpolation_time / 2.0f, &animation_channel);
					}

					if (!overheated || !animation_started)
					{
						animation_started = unit_animation_start_action(unit_index, _string_id_throw_grenade, k_unit_animation_current_weapon_config, k_standard_interpolation_time / 2.0f, &animation_channel);
					}

					if (animation_started)
					{
						real primary_key_time;

						unit_action_state->throw_state = _throw_wind_up;
						unit_action_state->throw_ticks = 0;
						unit_action_state->throw_full_power_ticks = 0;
						unit_action_state->throw_predicted = request->grenade.network_predicted;

						match_assert(THIS_FILE, 1645, animation_channel);

						primary_key_time = animation_channel->get_primary_key_time();

						if (primary_key_time >= 0.0f)
						{
							unit_action_state->throw_full_power_ticks = (char)game_seconds_to_ticks_round(primary_key_time);
						}
						else
						{
							error(_error_silent, "unit %s grenade-throw animation with no keyframe", object_describe(unit_index));
						}

						if (unit->object.parent_object_index == NONE)
						{
							unit_align_facing_to_aiming(unit_index);
							unit_action_send_message_to_first_person(unit_index, overheated ? _unit_message_throw_grenade_overheated : _unit_message_throw_grenade);
							unit_unzoom(unit_index, false);
						}

						if (grenade->throwing_effect.index != NONE)
						{
							effect_new_from_object(grenade->throwing_effect.index, NULL, unit_index, 0.0f, 0.0f, NULL, NULL);
						}

						if (grenade->item.index != NONE)
						{
							object_definition_predict_low(grenade->item.index);
						}

#ifndef TAG_BUILD
						simulation_action_unit_grenade_initiate(unit_index);
#endif
						result = true;
					}
				}
			}
		}
#ifndef TAG_BUILD
		else if (allow_throw)
		{
			long user_index = user_index_from_unit_index(unit_index);

			if (user_index != NONE)
			{
				new_hud_pulse_dashlight(user_index, _hud_dashlight_no_grenades, 1, NONE);
			}
		}
#endif
	}

	if (result)
	{
		unit_action_state->executing_actions.set(_unit_action_grenade, true);
	}

	return result;
}

static void unit_throw_grenade_move_to_hand(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool grenade_in_hand = false;

	if (unit->unit.current_grenade_index != NONE)
	{
		s_game_globals_grenade *grenade = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), grenades, unit->unit.current_grenade_index, s_game_globals_grenade);
		bool has_ammo = true;

		match_assert(THIS_FILE, 1185, unit->unit.current_grenade_index>=0 && unit->unit.current_grenade_index<k_unit_grenade_types_count);

		if (unit->unit.player_index != NONE && cheat.infinite_ammo)
		{
			/* the player does not run out */
		}
#ifndef TAG_BUILD
		else if (unit->unit.actor_index != NONE && actor_has_unlimited_grenades(unit->unit.actor_index))
		{
			/* nor does the actor */
		}
#endif
		else if (unit_action_state->throw_predicted)
		{
			/* the host counts them */
		}
		else if (unit->unit.grenade_counts[unit->unit.current_grenade_index] > 0)
		{
			unit->unit.grenade_counts[unit->unit.current_grenade_index] -= 1;
#ifndef TAG_BUILD
			simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_grenade_counts_bit));
#endif
		}
		else
		{
			has_ammo = false;
		}

		if (grenade && has_ammo)
		{
			object_placement_data placement_data;
			s_damage_owner damage_owner;
			object_marker marker;
			long object_index;

			object_get_markers_by_string_id(unit_index, _string_id_left_hand, &marker, 1);

			damage_owner.damage_owner_object_index = unit_index;
			damage_owner.damage_owner_player_index = unit->unit.player_index;
			damage_owner.damage_owner_team_index = unit->unit.team_index;
			object_placement_data_new(&placement_data, grenade->projectile.index, unit_index, &damage_owner);
			SET_FLAG(placement_data.flags, _new_object_disable_automatic_deletion_outside_map_bit, true);
			unit_get_aiming_vector(unit_index, &placement_data.forward);
			normalize3d(perpendicular3d(&placement_data.forward, &placement_data.up));
			placement_data.position = marker.matrix.position;

			object_index = object_new(&placement_data);

			if (object_index != NONE)
			{
				object_attach_to_node(unit_index, object_index, marker.node_index);
				unit_action_state->throw_object_index = object_index;
				unit_action_state->throw_type_index = unit->unit.current_grenade_index;
				unit_action_state->throw_state = _throw_in_hand;
				grenade_in_hand = true;
			}
			else
			{
				error(_error_silent, "unit_throw_grenade_move_to_hand: couldn't create grenade");
			}
		}
	}

	if (!grenade_in_hand)
	{
		unit_action_state->throw_state = _throw_ending;
	}
}

static void unit_throw_grenade_release(long unit_index, bool premature, real_point3d const *predicted_aiming_origin, real_vector3d const *predicted_aiming_vector)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);

	if (unit_action_state->throw_object_index != NONE)
	{
		long grenade_index = unit_action_state->throw_object_index;
#ifndef TAG_BUILD
		short grenade_type = unit_action_state->throw_type_index;
#endif
		projectile_datum *grenade = projectile_get(grenade_index);
		string_id boarding_grenade_marker = _string_id_invalid;
		bool boarding = false;
		bool success = false;

		unit_action_state->throw_object_index = NONE;
		unit_action_state->throw_type_index = NONE;

		{
			bool deleted_when_deactivated = grenade->object.flags.test(_object_deleted_when_deactivated_bit);

			grenade->object.flags.set(_object_deleted_when_deactivated_bit, false);
			grenade->object.physics_flags.set(_object_was_in_local_physics_bit, false);
			object_detach(grenade_index);
			grenade->object.flags.set(_object_deleted_when_deactivated_bit, deleted_when_deactivated);
		}

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
			::unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
			unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1321, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

			if (parent_seat->flags.test(_unit_seat_boarding_bit))
			{
				boarding = true;
				boarding_grenade_marker = parent_seat->boarding_grenade_marker;
			}
		}

#ifndef TAG_BUILD
		if (simulation_query_local_predictive_control(unit_index, _simulation_query_control_weapon))
		{
			real_point3d aiming_origin;
			real_vector3d aiming_vector;

			unit_get_camera_position(unit_index, &aiming_origin);
			aiming_vector = unit->unit.aiming_vector;
			simulation_request_unit_grenade_release(unit_index, grenade_type, &aiming_origin, &aiming_vector);
		}
		else
#endif
		if (unit_action_state->throw_predicted)
		{
			/* the host creates the grenade */
		}
		else if (boarding)
		{
			success = true;
		}
		else
		{
			real_vector3d initial_velocity;
			real_vector3d local_space_velocity;

			if (unit->unit.actor_index != NONE)
			{
				real_point3d origin;

				match_assert(THIS_FILE, 1373, grenade_index != NONE);

				/* the tools have no actors that aim: initial_velocity stays without a value */
				object_get_origin(grenade_index, &origin);
#ifndef TAG_BUILD
				actor_aim_grenade(unit->unit.actor_index, &origin, &initial_velocity);
#endif
			}
			else
			{
				real_point3d aiming_origin;
				real_vector3d aiming_vector;

				if (predicted_aiming_origin && predicted_aiming_vector)
				{
					aiming_origin = *predicted_aiming_origin;
					aiming_vector = *predicted_aiming_vector;
				}
				else
				{
					match_assert(THIS_FILE, 1394, predicted_aiming_origin==NULL);
					match_assert(THIS_FILE, 1395, predicted_aiming_vector==NULL);

					unit_get_camera_position(unit_index, &aiming_origin);
					aiming_vector = unit->unit.aiming_vector;
				}

				match_assert_valid_real_point3d(THIS_FILE, 1402, &aiming_origin);
				match_assert_valid_real_normal3d(THIS_FILE, 1403, &aiming_vector);

				if (unit->unit.player_index != NONE)
				{
					s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);
					real_point3d new_grenade_origin;
					real_vector3d forward = aiming_vector;
					real_vector3d up;
					real_vector3d left;

					if (normalize3d(cross_product3d(global_up3d, &forward, &left)) == 0.0f)
					{
						left = *global_up3d;
					}

					normalize3d(cross_product3d(&forward, &left, &up));
					point_from_line3d(&aiming_origin, &forward, (player_information->grenade_origin.i), &new_grenade_origin);
					point_from_line3d(&new_grenade_origin, &left, (player_information->grenade_origin.j), &new_grenade_origin);
					point_from_line3d(&new_grenade_origin, &up, (player_information->grenade_origin.k), &new_grenade_origin);
					object_set_position(grenade_index, &new_grenade_origin, NULL, NULL, NULL);
					premature = false;
				}

				scale_vector3d(&aiming_vector, unit_definition->unit.grenade_velocity, &initial_velocity);
			}

			if (premature)
			{
				real power_fraction;

				if (unit_action_state->throw_full_power_ticks > 0)
				{
					power_fraction = (real)unit_action_state->throw_ticks / unit_action_state->throw_full_power_ticks;
				}
				else
				{
					power_fraction = 1.0f;
				}

				if (power_fraction < 1.0f)
				{
					real fumble_speed = _real_random_range(get_random_seed_address(), "grenade-fumble-velocity", THIS_FILE, 1449, k_grenade_fumble_velocity_lower_bound, k_grenade_fumble_velocity_upper_bound);
					real_vector3d fumble_velocity;

					scale_vector3d(&unit->unit.aiming_vector, fumble_speed, &fumble_velocity);
					scale_vector3d(&initial_velocity, power_fraction, &initial_velocity);
					point_from_line3d((real_point3d *)&initial_velocity, &fumble_velocity, 1.0f - power_fraction, (real_point3d *)&initial_velocity);
				}
			}

			if (object_get_early_mover_local_space_velcotiy(unit_index, &local_space_velocity, true))
			{
				add_vectors3d(&local_space_velocity, &initial_velocity, &initial_velocity);
			}

			subtract_vectors3d(&initial_velocity, &grenade->object.translational_velocity, &initial_velocity);
			projectile_accelerate(grenade_index, &initial_velocity);

			{
				real_point3d camera_position;

				unit_get_camera_position(unit_index, &camera_position);
				success = object_force_inside_bsp(grenade_index, &camera_position, unit_index);
			}
		}

		if (success)
		{
#ifndef TAG_BUILD
			simulation_action_object_create(grenade_index);
#endif

			if (boarding)
			{
				object_marker marker;

				object_get_markers_by_string_id(unit->object.parent_object_index, boarding_grenade_marker, &marker, 1);
				projectile_set_as_boarding(grenade_index);
				projectile_attach(grenade_index, unit->object.parent_object_index, marker.node_index, &marker.matrix.position, NULL);
			}
		}
		else
		{
			object_delete(grenade_index);
		}

		unit_active_camouflage_ding(unit_index, 0.0f, 0.0f);
	}

	unit_action_state->throw_state = _throw_ending;
}

static bool unit_action_throw_grenade_update(long unit_index, long action_type)
{
	bool result = true;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	unit_action_state->throw_ticks += 1;

	switch (unit_action_state->throw_state)
	{
	case _throw_wind_up:
		if (unit_action_state->throw_ticks >= 2)
		{
			unit_throw_grenade_move_to_hand(unit_index);
		}
		break;

	case _throw_ending:
		if (!unit_animation_is_running_action(unit_index, _string_id_throw_grenade)
			&& !unit_animation_is_running_action(unit_index, _string_id_throw_overheated))
		{
			unit_action_state->throw_state = _throw_idle;
			result = false;
		}
		break;

	case _throw_in_hand:
		if (unit_action_state->throw_ticks >= unit_action_state->throw_full_power_ticks)
		{
			unit_throw_grenade_release(unit_index, false, NULL, NULL);
		}
		break;
	}

	return result;
}

static void unit_action_throw_grenade_interrupt(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	unit_throw_grenade_release(unit_index, true, NULL, NULL);
	unit_action_state->throw_state = _throw_idle;
}

static bool unit_action_weapon_switch_submit(long unit_index, unit_action_request const *request)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool primary_weapon = request->type == _unit_action_primary_weapon_switch;
	long weapon_set_index = primary_weapon ? _unit_weapon_set_primary : _unit_weapon_set_secondary;
	bool result = false;

	unit_verify_inventory(unit_index);

	if (request->weapon_switch.force_immediate_switch
		|| (unit->unit.desired_weapon_set.weapon_indices[weapon_set_index] != unit->unit.current_weapon_set.weapon_indices[weapon_set_index]
			&& !unit_animation_prevents_impulse(unit_index)
			&& !unit_acceleration_prevent_action(unit_index)
			&& !unit_action_executing(unit_index, _unit_action_grenade)))
	{
		long desired_weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.desired_weapon_set.weapon_indices[weapon_set_index]);

		if (unit->unit.desired_weapon_set.weapon_indices[weapon_set_index] == NONE
			|| (desired_weapon_index != NONE && unit_can_use_weapon(unit_index, desired_weapon_index)))
		{
			if (unit->unit.player_index != NONE && desired_weapon_index != NONE)
			{
				weapon_datum *weapon = weapon_get(desired_weapon_index);

				data_mine_insert_equipment_event(_event_sp_game_weapon_switch, unit->unit.player_index, weapon->definition_index);
			}

			unit_action_interrupted(unit_index, _unit_action_primary_weapon_primary_reload);
			unit_action_interrupted(unit_index, _unit_action_secondary_weapon_primary_reload);
			unit_action_interrupted(unit_index, _unit_action_melee_player);
			unit_action_interrupted(unit_index, _unit_action_grenade);

			if (unit_action_weapon_put_away(unit_index, request->weapon_switch.force_immediate_switch, request->weapon_switch.switch_silently, primary_weapon))
			{
				bool immediate_ready = request->weapon_switch.switch_silently;

				unit_action_weapon_ready(unit_index, _string_id_current, immediate_ready, request->weapon_switch.switch_silently, primary_weapon);
			}
			else
			{
				unit_action_state->executing_actions.set(primary_weapon ? _unit_action_primary_weapon_switch : _unit_action_secondary_weapon_switch, true);
			}

			unit_verify_inventory(unit_index);
			result = true;
		}
	}

	if (request->weapon_switch.force_immediate_switch
		&& unit->unit.desired_weapon_set.weapon_indices[weapon_set_index] == NONE)
	{
		match_assert(THIS_FILE, 2187, unit->unit.current_weapon_set.weapon_indices[weapon_set_index]==NONE);
	}

	return result;
}

static bool unit_action_weapon_put_away(long unit_index, bool immediate, bool silent, bool primary_weapon)
{
	long weapon_set_index = primary_weapon ? _unit_weapon_set_primary : _unit_weapon_set_secondary;
	long current_weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);
	bool finished = true;

	unit_verify_inventory(unit_index);

	if (current_weapon_index != NONE)
	{
		string_id animation_name = primary_weapon ? _string_id_put_away : _string_id_put_away_left;

		if (unit_animation_is_running_action(unit_index, animation_name) && !immediate)
		{
			finished = false;
		}
		else if (silent && immediate)
		{
			finished = true;
		}
		else if (weapon_put_away(current_weapon_index, silent, immediate))
		{
			unit_unzoom(unit_index, false);

			if (!silent)
			{
				unit_action_send_message_to_first_person(unit_index, primary_weapon ? _unit_message_put_away_primary : _unit_message_put_away_secondary);
			}

			if (unit_animation_start_action(
				unit_index,
				animation_name,
				primary_weapon ? k_unit_animation_current_weapon_config : k_unit_animation_secondary_weapon_only,
				k_standard_interpolation_time,
				NULL))
			{
				finished = immediate;
			}
			else
			{
				finished = true;
			}
		}

		if (finished)
		{
			unit_action_weapon_put_away_end(unit_index, primary_weapon);
		}
	}

	match_assert(THIS_FILE, 1895, !immediate || finished);

	return finished;
}

static void unit_action_weapon_put_away_end(long unit_index, bool primary_weapon)
{
	long weapon_set_index = primary_weapon ? _unit_weapon_set_primary : _unit_weapon_set_secondary;
	long current_weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);

	if (current_weapon_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		weapon_stop_reload(current_weapon_index);
		weapon_put_away(current_weapon_index, false, true);
		weapon_unready(current_weapon_index);
		item_hide_inventory(current_weapon_index);
		unit->unit.current_weapon_set.weapon_indices[weapon_set_index] = NONE;
		unit_action_send_message_to_first_person(unit_index, primary_weapon ? _unit_message_unready_primary : _unit_message_unready_secondary);
		unit_verify_inventory(unit_index);
	}
}

static void unit_action_weapon_ready(long unit_index, string_id desired_mode, bool immediate, bool silent, bool primary_weapon)
{
	unit_datum *unit = unit_get(unit_index);
	bool success = false;
	long weapon_set_index = primary_weapon ? _unit_weapon_set_primary : _unit_weapon_set_secondary;
	long other_weapon_set_index = primary_weapon ? _unit_weapon_set_secondary : _unit_weapon_set_primary;
	long desired_dual_wielding = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.desired_weapon_set.weapon_indices[other_weapon_set_index]) != NONE;
	bool unit_is_vehicle = TEST_MASK(FLAG(unit->object.object_identifier.get_type()), _object_mask_vehicle);
	long desired_inventory_index = unit->unit.desired_weapon_set.weapon_indices[weapon_set_index];
	long desired_weapon_index = NONE;

	unit_verify_inventory(unit_index);

	match_assert(THIS_FILE, 1961, unit->unit.current_weapon_set.weapon_indices[weapon_set_index]==NONE);

	if (desired_inventory_index != NONE)
	{
		for (long i = 0; i < k_unit_weapon_set_count; i++)
		{
			if (unit->unit.current_weapon_set.weapon_indices[i] == desired_inventory_index)
			{
				desired_inventory_index = NONE;
				break;
			}
		}
	}

	if (desired_inventory_index != NONE)
	{
		match_assert(THIS_FILE, 1981, desired_inventory_index>=0 && desired_inventory_index<k_maximum_weapons_per_unit);

		desired_weapon_index = unit->unit.weapon_object_indices[desired_inventory_index];
	}

	if (desired_weapon_index != NONE)
	{
		bool weapon_can_be_readied = true;
		weapon_datum *weapon = weapon_get(desired_weapon_index);
		weapon_definition *definition = weapon_definition_get(weapon->definition_index);
		bool animation_supported;
		string_id weapon_class_name = definition->weapon.weapon_class_name;

		if (desired_dual_wielding)
		{
			weapon_class_name = _string_id_dual;
		}

		animation_supported = unit_animation_test_weapon(unit_index, desired_mode, weapon_class_name, definition->weapon.weapon_name);

		if (animation_supported || unit_is_vehicle)
		{
			unit_animation_set_weapon(unit_index, weapon_class_name, definition->weapon.weapon_name, primary_weapon);
		}
		else if (unit->unit.parent_seat_index != NONE)
		{
			/* the seat has the animations */
		}
		else
		{
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2015, unit)->object.animation_manager);

			error(
				_error_category_animation,
				_error_silent,
				"unit %s weapon-class %s:%s:%s failed (cannot use '%s' from %s:%s:%s:%s)",
				tag_name_strip_path(tag_get_name(unit->definition_index)),
				string_id_get_string_const(desired_mode),
				string_id_get_string_const(weapon_class_name),
				string_id_get_string_const(definition->weapon.weapon_name),
				tag_name_strip_path(tag_get_name(weapon->definition_index)),
				string_id_get_string_const(animation_manager->get_mode_name()),
				string_id_get_string_const(animation_manager->get_weapon_class_name()),
				string_id_get_string_const(animation_manager->get_weapon_type_name()),
				string_id_get_string_const(animation_manager->get_state_name()));
			weapon_can_be_readied = false;
		}

		if (weapon_can_be_readied)
		{
			unit_show_weapon_from_inventory(desired_weapon_index, unit_index, primary_weapon ? _unit_hand_primary : _unit_hand_secondary);
			unit->unit.current_weapon_set.weapon_indices[weapon_set_index] = (char)desired_inventory_index;
			unit->unit.weapon_last_used_at_game_time[desired_inventory_index] = game_time_get();

			/* an original bug: this looks at the weapon in the other hand, so the wrong weapon decides about the overheated ready animation */
			bool weapon_overheated = unit_weapon_in_overheated_loop(unit_index, primary_weapon ? _unit_weapon_set_secondary : _unit_weapon_set_primary);

			weapon_ready(desired_weapon_index, silent, immediate);

			if (!silent)
			{
				e_unit_messages unit_message = _unit_message_ready_primary;

				if (primary_weapon)
				{
					unit_message = _unit_message_ready_primary;
					if (weapon_overheated)
					{
						unit_message = _unit_message_ready_primary_overheated;
					}
				}
				else
				{
					unit_message = _unit_message_ready_secondary;
					if (weapon_overheated)
					{
						/* an original bug: this should be _unit_message_ready_secondary_overheated, now the primary weapon plays the animation */
						unit_message = _unit_message_ready_primary_overheated;
					}
				}

				unit_action_send_message_to_first_person(unit_index, unit_message);
			}

			unit_unzoom(unit_index, false);
			aim_assist_targeting_clear(&unit->unit.aim_assist_data);

			if (immediate)
			{
				/* no animation */
			}
			else if (!desired_dual_wielding || !primary_weapon)
			{
				bool action_started = false;

				if (weapon_overheated)
				{
					action_started = unit_animation_start_action(
						unit_index,
						primary_weapon ? _string_id_ready_overheated : _string_id_ready_left_overheated,
						primary_weapon ? k_unit_animation_current_weapon_config : k_unit_animation_secondary_weapon_only,
						k_standard_interpolation_time,
						NULL);
				}

				if (!action_started)
				{
					unit_animation_start_action(
						unit_index,
						primary_weapon ? _string_id_ready : _string_id_ready_left,
						primary_weapon ? k_unit_animation_current_weapon_config : k_unit_animation_secondary_weapon_only,
						k_standard_interpolation_time,
						NULL);
				}
			}

			success = true;
		}

		unit_verify_inventory(unit_index);
	}

	if (!success)
	{
		unit_action_weapon_set_unarmed_animation(unit_index, primary_weapon);
	}
}

static void unit_action_weapon_set_unarmed_animation(long unit_index, bool primary_weapon)
{
	unit_datum *unit = unit_get(unit_index);
	string_id weapon_class_name = _string_id_default;
	string_id weapon_type_name = _string_id_default;

	match_assert(THIS_FILE, 1908, !primary_weapon || unit_get_current_primary_weapon(unit_index)==NONE);
	match_assert(THIS_FILE, 1909, primary_weapon || unit_get_current_secondary_weapon(unit_index)==NONE);

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
		match_assert(THIS_FILE, 1915, parent_unit);
		unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
		match_assert(THIS_FILE, 1917, parent_unit_definition);
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1918, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);
		match_assert(THIS_FILE, 1919, seat);
		long parent_weapon_index = unit_get_current_primary_weapon(unit->object.parent_object_index);

		if (seat->flags.test(_unit_seat_gunner_bit)
			&& !seat->flags.test(_unit_seat_driver_bit)
			&& parent_weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(parent_weapon_index);
			weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

			weapon_class_name = weapon_definition->weapon.weapon_class_name;
			weapon_type_name = weapon_definition->weapon.weapon_name;
		}
	}

	unit_animation_set_weapon(unit_index, weapon_class_name, weapon_type_name, primary_weapon);
}

bool unit_action_weapon_switch_update(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	bool primary_weapon = action_type == _unit_action_primary_weapon_switch;
	long weapon_set_index = primary_weapon ? _unit_weapon_set_primary : _unit_weapon_set_secondary;
	bool result = true;

	if (unit->unit.desired_weapon_set.weapon_indices[weapon_set_index] == unit->unit.current_weapon_set.weapon_indices[weapon_set_index])
	{
		if (unit_animation_stop_action(unit_index, primary_weapon ? _string_id_put_away : _string_id_put_away_left))
		{
			long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);

			if (weapon_index != NONE)
			{
				weapon_send_message_to_unit(weapon_index, _unit_message_weapon_idle);
				weapon_stop_put_away(weapon_index);
			}
		}

		result = false;
	}
	else if (unit_animation_prevents_impulse(unit_index))
	{
		/* wait until the impulse is over */
	}
	else if (unit_action_weapon_put_away(unit_index, false, false, primary_weapon))
	{
		unit_action_weapon_ready(unit_index, _string_id_current, false, false, primary_weapon);
		result = false;
	}

	return result;
}

void unit_action_weapon_switch_interrupt(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool primary_weapon = action_type == _unit_action_primary_weapon_switch;

	if (unit_action_state->executing_actions.test(action_type))
	{
		if (unit_action_weapon_put_away(unit_index, true, false, primary_weapon))
		{
			unit_action_weapon_ready(unit_index, _string_id_current, false, false, primary_weapon);
		}
	}
}

void unit_action_weapon_switch_finished(long unit_index, long action_type)
{
	bool primary_weapon = action_type == _unit_action_primary_weapon_switch;

	if (unit_action_weapon_put_away(unit_index, true, false, primary_weapon))
	{
		unit_action_weapon_ready(unit_index, _string_id_current, false, false, primary_weapon);
	}
}

static bool unit_action_weapon_drop_submit(long unit_index, unit_action_request const *request)
{
	unit_datum *unit = unit_get(unit_index);
	bool primary_weapon = request->type == _unit_action_primary_weapon_drop;
	long weapon_set_index = primary_weapon ? _unit_weapon_set_primary : _unit_weapon_set_secondary;
	long current_inventory_index = unit->unit.current_weapon_set.weapon_indices[weapon_set_index];
	long current_weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);
	bool success = false;

	unit_verify_inventory(unit_index);

	if (current_weapon_index != NONE)
	{
		e_unit_drop_type drop_type;
		bool desire_new_weapon;

		if (!primary_weapon)
		{
			drop_type = _unit_drop_type_dual_secondary;
			desire_new_weapon = false;
		}
		else if (unit_is_dual_wielding(unit_index))
		{
			drop_type = _unit_drop_type_dual_primary;
			desire_new_weapon = !request->weapon_drop.dont_ready_next_weapon;
		}
		else
		{
			drop_type = _unit_drop_type_default;
			desire_new_weapon = !request->weapon_drop.dont_ready_next_weapon;
		}

		{
			long other_weapon_set_index = primary_weapon ? _unit_weapon_set_secondary : _unit_weapon_set_primary;
			long other_weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[other_weapon_set_index]);

			if (current_weapon_index != NONE && other_weapon_index != NONE)
			{
				if (weapon_get(current_weapon_index)->definition_index == weapon_get(other_weapon_index)->definition_index)
				{
					weapon_steal_goodies(other_weapon_index, current_weapon_index);
				}
			}
		}

		unit_action_interrupted(unit_index, _unit_action_primary_weapon_switch);
		unit_action_interrupted(unit_index, _unit_action_secondary_weapon_switch);
		unit_action_interrupted(unit_index, _unit_action_primary_weapon_primary_reload);
		unit_action_interrupted(unit_index, _unit_action_secondary_weapon_primary_reload);
		unit_action_interrupted(unit_index, _unit_action_melee_player);
		unit_action_interrupted(unit_index, _unit_action_grenade);

		unit_action_weapon_put_away_end(unit_index, primary_weapon);
		unit_inventory_drop_weapon(unit_index, (short)current_inventory_index, drop_type, desire_new_weapon);

		match_assert(THIS_FILE, 2357, unit->unit.desired_weapon_set.weapon_indices[weapon_set_index]!=current_inventory_index);

		unit_action_weapon_ready(unit_index, _string_id_current, false, false, primary_weapon);
		unit_verify_inventory(unit_index);

#ifndef TAG_BUILD
		if (current_weapon_index != NONE)
		{
			long user_index = user_index_from_unit_index(unit_index);

			if (user_index != NONE)
			{
				hud_dropped_weapon(user_index, weapon_get(current_weapon_index)->definition_index);
			}
		}

#endif
		success = true;
	}

	if (current_inventory_index != NONE)
	{
		match_assert(THIS_FILE, 2381, current_inventory_index >= 0 && current_inventory_index < _countof(unit->unit.weapon_object_indices));
		match_assert(THIS_FILE, 2382, unit->unit.weapon_object_indices[current_inventory_index]==NONE);
	}

	return success;
}

static bool unit_action_weapon_pickup_submit(long unit_index, unit_action_request const *request)
{
	unit_datum *unit = unit_get(unit_index);
	weapon_datum *weapon = weapon_get(request->weapon_pickup.weapon_index);
	bool success = false;

	unit_verify_inventory(unit_index);

	if (weapon->item.inventory_unit_index == NONE)
	{
		unit_weapon_pickup_result pickup_result;

		if (unit_can_pickup_weapon(unit_index, request->weapon_pickup.weapon_index, &pickup_result))
		{
			bool can_pick_up = false;

			switch (request->weapon_pickup.add_weapon_mode)
			{
			case _unit_add_weapon_normally:
			case _unit_add_weapon_silently:
				can_pick_up = pickup_result.can_pick_up[_unit_weapon_set_primary] && unit_get_current_primary_weapon(unit_index) == NONE;
				break;

			case _unit_add_weapon_as_primary_weapon:
				can_pick_up = pickup_result.can_pick_up[_unit_weapon_set_primary];
				break;

			case _unit_add_weapon_swap_for_primary_weapon:
				can_pick_up = pickup_result.can_swap_for_current[_unit_weapon_set_primary];
				break;

			case _unit_add_weapon_as_secondary_weapon:
				can_pick_up = pickup_result.can_pick_up[_unit_weapon_set_secondary];
				break;

			case _unit_add_weapon_swap_for_secondary_weapon:
				can_pick_up = pickup_result.can_swap_for_current[_unit_weapon_set_secondary];
				break;
			}

			if (can_pick_up)
			{
				unit_action_interrupted(unit_index, _unit_action_primary_weapon_switch);
				unit_action_interrupted(unit_index, _unit_action_secondary_weapon_switch);
				unit_action_interrupted(unit_index, _unit_action_primary_weapon_primary_reload);
				unit_action_interrupted(unit_index, _unit_action_secondary_weapon_primary_reload);
				unit_action_interrupted(unit_index, _unit_action_melee_player);
				unit_action_interrupted(unit_index, _unit_action_grenade);

				if (unit_add_weapon_to_inventory(unit_index, request->weapon_pickup.weapon_index, request->weapon_pickup.add_weapon_mode))
				{
#ifndef TAG_BUILD
					hud_picked_up_weapon(
						user_index_from_unit_index(unit_index),
						weapon->definition_index);
#endif
					unit_unzoom(unit_index, false);

					if (unit->unit.player_index != NONE)
					{
						data_mine_insert_equipment_event(_event_sp_game_weapon_pickup, unit->unit.player_index, weapon->definition_index);
					}

					success = true;
				}
			}
		}
	}

	return success;
}

static bool unit_action_weapon_trade_submit(long unit_index, unit_action_request const *request)
{
	unit_datum *unit = unit_get(unit_index);
	bool result = false;

	if (unit->unit.player_index == NONE)
	{
		player_datum *player = player_get(request->weapon_trade.player_index);
		long player_unit_index = player->unit_index;
		long weapon_index = unit_get_current_primary_weapon(unit_index);
		long player_weapon_index = unit_get_current_primary_weapon(player_unit_index);

		if (weapon_index != NONE)
		{
			unit_action_request local_request;

			local_request.type = _unit_action_primary_weapon_drop;
			local_request.weapon_drop.dont_ready_next_weapon = true;
			unit_action_weapon_drop_submit(unit_index, &local_request);

			result = unit_add_weapon_to_inventory(player_unit_index, weapon_index, _unit_add_weapon_swap_for_primary_weapon);

			if (result)
			{
				bool successful_trade = false;

				if (player_weapon_index != NONE)
				{
					successful_trade = unit_add_weapon_to_inventory(unit_index, player_weapon_index, _unit_add_weapon_as_primary_weapon);
				}

#ifndef TAG_BUILD
				if (unit->unit.actor_index != NONE)
				{
					if (successful_trade)
					{
						ai_handle_weapon_trade(unit->unit.actor_index, request->weapon_trade.player_index, weapon_index, player_weapon_index);
					}
					else
					{
						ai_handle_weapon_trade(unit->unit.actor_index, request->weapon_trade.player_index, weapon_index, NONE);
					}
				}
#endif
			}
			else if (weapon_index != NONE)
			{
				unit_add_weapon_to_inventory(unit_index, weapon_index, _unit_add_weapon_as_primary_weapon);
			}
		}
	}

	return result;
}

static bool unit_action_open_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;

	if (unit_action_vehicle_animation_submit(unit_index, _string_id_opening))
	{
		result = true;

		if (request->vehicle_open_or_close.immediate == true)
		{
			go_to_last_frame_of_open_animation(unit_index);

			unit_datum *unit = unit_get(unit_index);
			long child_object_index = unit->object.first_child_object_index;

			while (child_object_index != NONE)
			{
				go_to_last_frame_of_open_animation(child_object_index);

				object_datum *child_object = object_get(child_object_index);

				child_object_index = child_object->object.next_object_index;
			}
		}
		else if (request->vehicle_open_or_close.startup_only == true)
		{
			unit_datum *unit = unit_get(unit_index);
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2638, unit)->object.animation_manager);

			animation_manager->pause_state_channel(true);
		}
		else
		{
			unit_datum *unit = unit_get(unit_index);
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2644, unit)->object.animation_manager);

			animation_manager->pause_state_channel(false);
		}
	}

	return result;
}

static bool unit_action_vehicle_animation_submit(long unit_index, string_id animation_name)
{
	unit_datum *unit = unit_get(unit_index);
	bool result = unit_animation_start_action(unit_index, animation_name, k_unit_animation_current_weapon_config, 0.0f, NULL);
	long child_object_index = unit->object.first_child_object_index;

	while (child_object_index != NONE)
	{
		object_datum *child_object = object_get(child_object_index);

		if (child_object->object.flags.test(_object_created_with_parent_bit)
			&& TEST_MASK(FLAG(object_get_type(child_object_index)), _object_mask_unit)
			&& unit_action_vehicle_animation_submit(child_object_index, animation_name))
		{
			result = true;
		}

		child_object_index = child_object->object.next_object_index;
	}

	return result;
}

static void go_to_last_frame_of_open_animation(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2591, unit)->object.animation_manager);

	if (animation_manager->get_state_name() == _string_id_opening)
	{
		animation_manager->go_to_end_of_state_animation();
	}
}

static bool unit_action_close_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;

	if (unit_action_vehicle_animation_submit(unit_index, _string_id_closing))
	{
		result = true;

		if (request->vehicle_open_or_close.immediate == true)
		{
			go_to_last_frame_of_closing_animation(unit_index);

			unit_datum *unit = unit_get(unit_index);
			long child_object_index = unit->object.first_child_object_index;

			while (child_object_index != NONE)
			{
				go_to_last_frame_of_closing_animation(child_object_index);

				object_datum *child_object = object_get(child_object_index);

				child_object_index = child_object->object.next_object_index;
			}
		}
		else if (request->vehicle_open_or_close.startup_only == true)
		{
			unit_datum *unit = unit_get(unit_index);
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2679, unit)->object.animation_manager);

			animation_manager->pause_state_channel(true);
		}
		else
		{
			unit_datum *unit = unit_get(unit_index);
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2685, unit)->object.animation_manager);

			animation_manager->pause_state_channel(false);
		}
	}

	return result;
}

static void go_to_last_frame_of_closing_animation(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2603, unit)->object.animation_manager);

	if (animation_manager->get_state_name() == _string_id_closing)
	{
		animation_manager->go_to_end_of_state_animation();
	}
}

static bool unit_action_ai_impulse_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;
	bool combat_mode_only = false;

	if (unit_action_validate_animation(unit_index, request->ai_impulse.animation, &combat_mode_only))
	{
		real interpolation_time = 0.0f;

		switch (request->ai_impulse.interpolation_type)
		{
		case _ai_impulse_interpolation_short:
			interpolation_time = 0.1f;
			break;

		case _ai_impulse_interpolation_long:
			interpolation_time = 0.2f;
			break;
		}

		if (combat_mode_only)
		{
			unit_animation_set_seat_and_state(unit_index, _string_id_combat, _string_id_idle, interpolation_time, 0);
		}

		if (unit_animation_start_action(unit_index, request->ai_impulse.animation, k_unit_animation_current_weapon_config, interpolation_time, NULL))
		{
			unit_datum *unit = unit_get(unit_index);
			s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2742, unit)->unit.animation_storage);

			unit_animation->flags.set(_unit_animation_postpone_weapon_ik_until_interpolation_ends_bit, true);

			if (request->ai_impulse.valid_alignment && unit->object.parent_object_index == NONE)
			{
				unit_align_facing(unit_index, &request->ai_impulse.alignment);
			}

			result = true;
		}
	}

	return result;
}

static bool unit_action_melee_ai_submit(long unit_index, unit_action_request const *request)
{
	bool success = false;

	if (!unit_animation_prevents_impulse(unit_index) && !unit_acceleration_prevent_action(unit_index))
	{
		unit_datum *unit = unit_get(unit_index);
		s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		long current_state = unit_animation_get_state(unit_index);
		long melee_animation_action = NONE;
		bool airborne = false;

		if (unit->object.object_identifier.get_type() == _object_type_biped)
		{
			airborne = biped_in_airborne_state(unit_index);
		}

		if (current_state == _string_id_leap_airborne)
		{
			melee_animation_action = _string_id_leap_melee;
		}
		else if (airborne || current_state == _string_id_airborne)
		{
			melee_animation_action = _string_id_melee_airborne;
		}
		else
		{
			switch (request->melee_ai.melee_direction)
			{
			case _unit_melee_direction_front:
				melee_animation_action = _string_id_melee;
				break;

			case _unit_melee_direction_back:
				melee_animation_action = _string_id_melee_back;
				break;

			case _unit_melee_direction_offhand:
				melee_animation_action = _string_id_melee_off_hand;
				break;

			case _unit_melee_direction_tackle:
				melee_animation_action = _string_id_melee_tackle;
				break;
			}
		}

		if (unit_action_melee_animation(unit_index, melee_animation_action, true, request->melee_ai.align_facing ? &request->melee_ai.alignment_vector : NULL, NULL))
		{
			if (unit_definition->unit.flags.test(_unit_melee_attack_is_fatal_bit))
			{
				unit_animation_set_seat_and_state(unit_index, _string_id_current, _string_id_landing_dead, 0.0f, FLAG(_allow_default_state_bit));
			}

			unit_action_state->executing_actions.set(_unit_action_melee_ai, true);
			success = true;
		}
	}

	return success;
}

static bool unit_action_melee_animation(long unit_index, long animation_name, bool align_facing, real_vector2d const *alignment_vector, c_animation_channel const **animation_channel_reference)
{
	bool result = false;
	c_animation_channel const *animation_channel = NULL;

	if (unit_animation_start_action(unit_index, (string_id)animation_name, k_unit_animation_current_weapon_config, 0.0f, &animation_channel))
	{
		unit_datum *unit = unit_get(unit_index);

		if (!align_facing)
		{
			object_reset_interpolation(unit_index);
		}

		c_model_animation const *melee_animation = animation_channel->get_animation();
		match_assert(THIS_FILE, 2793, melee_animation);

		if (melee_animation->animation_type == _animation_base)
		{
			if (unit->object.parent_object_index != NONE)
			{
				/* the seat decides about the facing */
			}
			else if (alignment_vector)
			{
				unit_align_facing(unit_index, alignment_vector);
			}
			else
			{
				unit_align_facing_to_aiming(unit_index);
			}
		}

		result = true;
	}

	if (animation_channel_reference)
	{
		*animation_channel_reference = animation_channel;
	}

	return result;
}

s_unit_action_player_melee_strike const *unit_action_melee_player_choose_strike(long weapon_index)
{
	s_unit_action_player_melee_strike const *strike = NULL;
	long strike_indices[NUMBEROF(k_melee_player_strikes)];
	/* always 0 in the tools, which have no first person animations to look for the strikes in */
	long strike_count = 0;
#ifndef TAG_BUILD
	long strike_num;

	for (strike_num = 0; strike_num < NUMBEROF(k_melee_player_strikes); strike_num++)
	{
		if (weapon_get_deterministic_first_person_animation(weapon_index, k_melee_player_strikes[strike_num].first_person_weapon_attack_animation, NULL))
		{
			strike_indices[strike_count++] = strike_num;
		}
	}
#endif

	match_assert(THIS_FILE, 2911, strike_count<=NUMBEROF(strike_indices));

	if (strike_count > 0)
	{
#ifdef TAG_BUILD
		long strike_num;
#endif
		strike_num = _random_range(get_random_seed_address(), "melee-strike", THIS_FILE, 2916, 0, (short)strike_count);

		match_assert(THIS_FILE, 2918, strike_num>=0 && strike_num<strike_count && strike_num<NUMBEROF(strike_indices));

		strike = &k_melee_player_strikes[strike_indices[strike_num]];
	}

	return strike;
}

static bool unit_action_melee_player_submit(long unit_index, unit_action_request const *request)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	long current_weapon_index = unit_get_current_primary_weapon(unit_index);
	bool melee_allowed = true;
	bool success = false;

	match_assert(THIS_FILE, 3251, request->melee_player.melee_player_type>_unit_melee_player_type_none && request->melee_player.melee_player_type<k_unit_melee_player_type_count);

	if (current_weapon_index != NONE
		&& (weapon_prevents_melee_attack(current_weapon_index) || weapon_overcharged(current_weapon_index)))
	{
		melee_allowed = false;
	}

	if (unit_acceleration_prevent_action(unit_index) || unit_action_executing(unit_index, _unit_action_grenade))
	{
		melee_allowed = false;
	}

	if (unit_action_executing(unit_index, _unit_action_melee_player))
	{
		match_assert(THIS_FILE, 3272, unit_action_state->player_melee_state!=_unit_action_none);

		if (unit_action_state->player_melee_combo_tick != NONE
			&& unit_action_state->player_melee_tick >= unit_action_state->player_melee_combo_tick)
		{
			/* the next hit of the combo */
		}
		else
		{
			melee_allowed = false;
		}
	}

	if (game_is_multiplayer() && unit_action_executing(unit_index, _unit_action_vehicle_exit))
	{
		melee_allowed = false;
	}

	if (melee_allowed)
	{
		unit_action_interrupted(unit_index, _unit_action_primary_weapon_switch);
		unit_action_interrupted(unit_index, _unit_action_secondary_weapon_switch);
		unit_action_interrupted(unit_index, _unit_action_primary_weapon_primary_reload);
		unit_action_interrupted(unit_index, _unit_action_secondary_weapon_primary_reload);
		unit_action_submit(unit_index, _unit_action_secondary_weapon_drop);
		unit_unzoom(unit_index, false);

		if (unit_action_melee_player_next_animation(
			unit_index,
			request->melee_player.melee_player_type,
			request->melee_player.target_unit_index,
			request->melee_player.melee_prediction_type))
		{
#ifndef TAG_BUILD
			simulation_action_unit_melee_initiate(unit_index, request->melee_player.target_unit_index, request->melee_player.melee_player_type);
#endif
			success = true;
		}
	}

	return success;
}

static bool unit_action_melee_player_next_animation(long unit_index, long melee_player_type, long target_unit_index, bool melee_prediction_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	long current_weapon_index = unit_get_current_primary_weapon(unit_index);
	bool unit_is_biped = TEST_MASK(FLAG(unit->object.object_identifier.get_type()), _object_mask_biped);
	string_id melee_action = _string_id_invalid;
	e_unit_messages unit_message = _unit_message_none;
	string_id fpw_attack_animation = _string_id_invalid;
	bool success = false;
	long previous_melee_action;

	if (unit_action_executing(unit_index, _unit_action_melee_player))
	{
		previous_melee_action = unit_action_state->player_melee_state;
	}
	else
	{
		previous_melee_action = NONE;
	}

	switch (previous_melee_action)
	{
	case NONE:
	case _string_id_melee_strike_1:
	case _string_id_melee_strike_2:
	case _string_id_melee_strike_3:
	case _string_id_melee_strike_4:
		if (melee_player_type == _unit_melee_player_type_dash)
		{
			if (unit_is_biped && biped_in_airborne_state(unit_index))
			{
				melee_action = _string_id_melee_dash_airborne;
				unit_message = _unit_message_melee_dash_airborne;
				fpw_attack_animation = _string_id_melee_dash_airborne;
			}
			else
			{
				melee_action = _string_id_melee_dash;
				unit_message = _unit_message_melee_dash;
				fpw_attack_animation = _string_id_melee_dash;
			}
		}
		else if (melee_player_type == _unit_melee_player_type_strike)
		{
			if (current_weapon_index != NONE)
			{
				s_unit_action_player_melee_strike const *strike = unit_action_melee_player_choose_strike(current_weapon_index);

				if (strike)
				{
					melee_action = strike->melee_action;
					unit_message = strike->first_person_weapon_message;
					fpw_attack_animation = strike->first_person_weapon_attack_animation;
				}
			}

#ifndef TAG_BUILD
			if (melee_action == _string_id_invalid
				&& current_weapon_index != NONE
				&& weapon_get_deterministic_first_person_animation(current_weapon_index, _string_id_melee_1sthit, NULL))
			{
				melee_action = _string_id_melee_1sthit;
				unit_message = _unit_message_melee_1sthit;
				fpw_attack_animation = _string_id_melee_1sthit;
			}
#endif

			if (melee_action == _string_id_invalid)
			{
				melee_action = _string_id_melee;
				unit_message = _unit_message_melee;
				fpw_attack_animation = _string_id_melee;
			}
		}
		break;

	case _string_id_melee_1sthit:
		if (melee_player_type == _unit_melee_player_type_strike)
		{
			melee_action = _string_id_melee_2ndhit;
			unit_message = _unit_message_melee_2ndhit;
			fpw_attack_animation = _string_id_melee_2ndhit;
		}
		else
		{
			melee_action = _string_id_melee_1sthit2idle;
			unit_message = _unit_message_melee_1sthit2idle;
		}
		break;

	case _string_id_melee_2ndhit:
		if (melee_player_type == _unit_melee_player_type_strike)
		{
			unit_message = _unit_message_melee_3rdhit;
			melee_action = _string_id_melee_3rdhit;
			fpw_attack_animation = _string_id_melee_3rdhit;
		}
		else
		{
			melee_action = _string_id_melee_2ndhit2idle;
			unit_message = _unit_message_melee_2ndhit2idle;
		}
		break;

	case _string_id_melee_dash:
		melee_action = _string_id_melee_lunge;
		unit_message = _unit_message_melee_lunge;
		fpw_attack_animation = _string_id_melee_lunge;
		break;

	case _string_id_melee_dash_airborne:
		melee_action = _string_id_melee_lunge_airborne;
		unit_message = _unit_message_melee_lunge_airborne;
		fpw_attack_animation = _string_id_melee_lunge_airborne;
		break;
	}

	if (melee_action != _string_id_invalid)
	{
		c_animation_channel const *third_person_animation_channel = NULL;

		if (unit_action_melee_animation(unit_index, melee_action, false, NULL, &third_person_animation_channel))
		{
			/* the unit has this attack */
		}
		else
		{
			switch (melee_action)
			{
			case _string_id_melee_strike_1:
				unit_action_melee_animation(unit_index, _string_id_melee, false, NULL, &third_person_animation_channel);
				break;

			case _string_id_melee_1sthit:
			case _string_id_melee_2ndhit:
			case _string_id_melee_3rdhit:
			case _string_id_melee_strike_2:
			case _string_id_melee_strike_3:
			case _string_id_melee_strike_4:
				if (!unit_action_melee_animation(unit_index, _string_id_melee_strike_1, false, NULL, &third_person_animation_channel))
				{
					unit_action_melee_animation(unit_index, _string_id_melee, false, NULL, &third_person_animation_channel);
				}
				break;
			}
		}

		match_assert(THIS_FILE, 3106, unit_message!=_unit_message_none);

		unit_action_send_message_to_first_person(unit_index, unit_message);

		if (melee_action == _string_id_melee_dash || melee_action == _string_id_melee_dash_airborne)
		{
			if (unit_is_biped)
			{
				s_aim_assist_targeting_result const *aim_assist_data = &unit->unit.aim_assist_data;

				if (aim_assist_data->primary_autoaim_level >= 1.0f
					&& aim_assist_data->object_index != NONE
					&& object_try_and_get_unsafe_and_verify_type(aim_assist_data->object_index, _object_mask_unit))
				{
					target_unit_index = aim_assist_data->object_index;
				}

				if (target_unit_index != NONE)
				{
					biped_dash(unit_index, target_unit_index, true);
				}
			}

			unit_action_state->player_melee_attack_tick = NONE;
			unit_action_state->player_melee_combo_tick = NONE;
			unit_action_state->player_melee_end_tick = (char)game_seconds_to_ticks_round(k_melee_dash_maximum_time);
			success = true;
		}
		else
		{
			c_model_animation const *animation = NULL;

#ifndef TAG_BUILD
			if (current_weapon_index != NONE && fpw_attack_animation != _string_id_invalid)
			{
				animation = weapon_get_deterministic_first_person_animation(current_weapon_index, fpw_attack_animation, NULL);
			}
#endif

			if (!animation && third_person_animation_channel)
			{
				animation = third_person_animation_channel->get_animation();
			}

			if (animation)
			{
				if (unit_is_biped && target_unit_index != NONE)
				{
					biped_dash(unit_index, target_unit_index, false);
				}

				long primary_key_frame = animation->get_primary_key_frame_index();
				long secondary_key_frame = animation->get_secondary_key_frame_index();
				long frame_count = animation->get_frame_count();

				if (primary_key_frame != NONE)
				{
					unit_action_state->player_melee_attack_tick = (char)game_seconds_to_ticks_round(primary_key_frame / (real)k_animation_frames_per_second);
				}
				else
				{
					unit_action_state->player_melee_attack_tick = NONE;
				}

				if (secondary_key_frame != NONE)
				{
					unit_action_state->player_melee_combo_tick = (char)game_seconds_to_ticks_round(secondary_key_frame / (real)k_animation_frames_per_second);
				}
				else
				{
					unit_action_state->player_melee_combo_tick = NONE;
				}

				unit_action_state->player_melee_end_tick = (char)game_seconds_to_ticks_round(frame_count / (real)k_animation_frames_per_second);
				success = true;
			}
		}

		if (success)
		{
			unit_action_state->executing_actions.set(_unit_action_melee_player, true);
			unit_action_state->player_melee_state = melee_action;
			unit_action_state->player_melee_prediction = melee_prediction_type;
			unit_action_state->player_melee_scale = 0;
			unit_action_state->player_melee_tick = 0;

			s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);

			if (player_information->run_forward_speed > 0.0f)
			{
				real scale = dot_product3d(&unit->object.forward, &unit->object.translational_velocity) / player_information->run_forward_speed;

				if (scale > 0.9f)
				{
					unit_action_state->player_melee_scale = 127;
				}
			}

			if (unit->object.object_identifier.get_type() == _object_type_biped)
			{
				biped_datum *biped = biped_get(unit_index);

				if (biped->biped.airborne_ticks > 15)
				{
					unit_action_state->player_melee_scale = UNSIGNED_CHAR_MAX;
				}
			}
		}
	}

	return success;
}

static bool unit_action_melee_player_update(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool executing = false;

	if (unit_action_state->player_melee_state != _unit_action_none)
	{
		bool dash_complete = false;

		if (unit_action_state->player_melee_tick == unit_action_state->player_melee_attack_tick)
		{
			unit_cause_player_melee_attack(
				unit_index,
				unit_action_state->player_melee_state,
				unit_action_state->player_melee_prediction,
				unit_action_state->player_melee_scale / 255.0f);
		}

		if (unit_action_state->player_melee_state == _string_id_melee_dash
			|| unit_action_state->player_melee_state == _string_id_melee_dash_airborne)
		{
			long lunge_time = game_seconds_to_ticks_round(
				unit_action_state->player_melee_state == _string_id_melee_dash_airborne
					? k_melee_airborne_dash_lunge_time
					: k_melee_dash_lunge_time);
			long time_to_target = biped_dash_time_to_target(unit_index);

			if (time_to_target < 0)
			{
				dash_complete = true;
			}
			else if (time_to_target <= lunge_time)
			{
				dash_complete = true;
			}
		}

		if (dash_complete)
		{
			/* the attack follows below */
		}

		unit_action_state->player_melee_tick += 1;

		if (unit_action_state->player_melee_tick < unit_action_state->player_melee_end_tick && !dash_complete)
		{
			executing = true;
		}
		else
		{
			executing = unit_action_melee_player_next_animation(unit_index, _unit_melee_player_type_none, NONE, unit_action_state->player_melee_prediction);
		}
	}

	if (!executing)
	{
		unit_action_state->executing_actions.set(_unit_action_melee_player, false);
		unit_action_state->player_melee_state = _unit_action_none;
	}

	return executing;
}

static void unit_action_melee_player_interrupt(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *action_state = unit_action_state_get(unit_index, unit);

	action_state->player_melee_state = _unit_action_none;
}

static void unit_action_vehicle_entry_finished(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
		match_assert(THIS_FILE, 3740, parent_unit);
		unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
		match_assert(THIS_FILE, 3742, parent_unit_definition);
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3743, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);
		match_assert(THIS_FILE, 3744, seat);

		object_set_hidden(unit_index, seat->flags.test(_unit_seat_invisible_bit));

		if (seat->flags.test(_unit_seat_invisible_under_major_damage_bit))
		{
			if (seat->invisible_seat_runtime_region_index != NONE)
			{
				bool invisible = false;
				long region_count;
				char *region_permutation_indices;
				object_region_information *region_information;

				object_get_region_information(unit->object.parent_object_index, &region_count, &region_permutation_indices, NULL, &region_information);

				if (seat->invisible_seat_runtime_region_index < region_count)
				{
					invisible = region_information[seat->invisible_seat_runtime_region_index].region_state < _model_state_major_damage;
				}
				else
				{
					error(_error_silent, "### ERROR invisible-seat-controller thingy too big or something!");
				}

				object_set_hidden(unit_index, invisible);
			}
			else
			{
				error(_error_silent, "### ERROR invisible-seat-controller thingy not found or something!");
			}
		}

		unit_seat_try_closing(unit->object.parent_object_index, unit->unit.parent_seat_index, false, false);
	}
	else
	{
		error(_error_silent, "### ERROR vehicle-entry action did not complete successfully");
	}
}

static bool unit_action_vehicle_entry_update(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);

	if (TEST_MASK(FLAG(object_get_type(unit_index)), _object_mask_biped) && game_ticks_to_seconds(unit->unit.impulse_vehicle_from_seat_ticks) < k_vehicle_seat_impulse_time)
	{
		biped_impulse_vehicle_seat(unit_index, _biped_seat_impulse_enter);
		unit->unit.impulse_vehicle_from_seat_ticks++;
	}

	return true;
}

static bool unit_action_vehicle_entry_submit(long unit_index, unit_action_request const *request)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool immediate_entry = false;
	bool result = false;

	if (unit_action_enter_seat(unit_index, request->vehicle_enter.vehicle_index, request->vehicle_enter.seat_index, request->vehicle_enter.immediate, request->type, &immediate_entry, request->vehicle_enter.force_entry))
	{
		if (immediate_entry)
		{
			unit_action_vehicle_entry_finished(unit_index, request->type);
		}
		else
		{
			unit_action_state->executing_actions.set(_unit_action_vehicle_enter, true);
			unit_seat_try_closing(unit->object.parent_object_index, unit->unit.parent_seat_index, false, true);
		}
		result = true;
	}

	return result;
}

static bool unit_action_enter_seat(long unit_index, long parent_unit_index, short seat_index, bool immediate, long action_type, bool *finished_reference, bool force_entry)
{
	bool finished = false;
	bool success = false;

	if (force_entry || unit_can_enter_seat(unit_index, parent_unit_index, seat_index, NULL, NULL))
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index == NONE)
		{
			if (unit_action_get_current_posture(unit_index))
			{
				unit_action_posture_evicted(unit_index);
			}

			if (TEST_MASK(FLAG(object_get_type(unit_index)), _object_mask_biped) && biped_get(unit_index)->biped.physics.is_sentinel_mode())
			{
				biped_enter_default_physics(unit_index);
			}

			unit_action_interrupted(unit_index, _unit_action_vehicle_exit);
			unit_action_interrupted(unit_index, _unit_action_vehicle_enter);
			unit_action_interrupted(unit_index, _unit_action_vehicle_ejection);
			if (action_type != _unit_action_vehicle_board)
			{
				unit_action_interrupted(unit_index, _unit_action_vehicle_board);
			}

			string_id entrance_animation = _string_id_invalid;

			if (!immediate)
			{
				entrance_animation = unit_get_best_seat_entrance_animation(unit_index, parent_unit_index, seat_index, NULL, NULL);
			}

			bool is_vehicle = TEST_MASK(FLAG(object_get_type(unit_index)), _object_mask_vehicle);
			unit_datum *parent_unit = unit_get(parent_unit_index);
			match_assert(THIS_FILE, 3521, parent_unit);
			unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
			match_assert(THIS_FILE, 3523, parent_unit_definition);
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3524, parent_unit_definition)->unit.seats, seat_index, unit_seat);
			match_assert(THIS_FILE, 3525, seat);
			real_matrix4x3 local_root_matrix;

			if (unit->unit.player_index != NONE)
			{
				object_definition_predict_all(unit->definition_index);
			}

			unit_prepare_to_change_seats(unit_index);

			{
				object_marker marker;
				real_matrix4x3 inverse_marker_matrix;
				real_matrix4x3 const *node_matrix = object_get_node_matrix(unit_index, MODEL_ROOT_NODE_INDEX);

				object_get_markers_by_string_id(parent_unit_index, seat->marker_name, &marker, 1);
				matrix4x3_inverse(&marker.matrix, &inverse_marker_matrix);
				matrix4x3_multiply(&inverse_marker_matrix, node_matrix, &local_root_matrix);
			}

			object_attach_to_marker(parent_unit_index, seat->marker_name, unit_index, _string_id_empty_string);
			match_assert(THIS_FILE, 3553, unit->object.parent_object_index==parent_unit_index);
			unit->unit.parent_seat_index = seat_index;
#ifndef TAG_BUILD
			simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_parent_vehicle_bit));
#endif
			match_vassert(THIS_FILE, 3566, distance3d(&unit->object.bounding_sphere_center, &parent_unit->object.bounding_sphere_center)<parent_unit->object.bounding_sphere_radius+5.0f, csnzprintf(temporary, sizeof(temporary), "unit %s attached to parent %s, go get butcher (bug 23356)", object_describe(unit_index), object_describe(parent_unit_index)));
			unit_update_driver_and_gunner(parent_unit_index);

			if (is_vehicle)
			{
			}
			else
			{
				unit_action_submit(unit_index, _unit_action_secondary_weapon_drop);

				long weapon_index = unit_get_current_primary_weapon(unit_index);

				if (weapon_index != NONE && !unit_can_use_weapon(unit_index, weapon_index))
				{
					if (weapon_must_be_readied(weapon_index) && !(game_is_multiplayer() && game_engine_disables_must_be_readied_bit()))
					{
						unit_action_request request;

						request.type = _unit_action_primary_weapon_drop;
						request.weapon_drop.dont_ready_next_weapon = true;
						unit_action_weapon_drop_submit(unit_index, &request);
					}
					else
					{
						unit_action_weapon_put_away_end(unit_index, true);
					}
					match_assert(THIS_FILE, 3606, unit_get_current_primary_weapon(unit_index)==NONE);
					weapon_index = NONE;
				}

				if (weapon_index == NONE)
				{
					unit_action_weapon_set_unarmed_animation(unit_index, true);
				}

				{
					string_id desired_mode = seat->label;
					string_id desired_state = entrance_animation != _string_id_invalid ? entrance_animation : _string_id_idle;

					unit_animation_set_seat_and_state(unit_index, desired_mode, desired_state, 0.0f, FLAG(_allow_default_state_bit));
				}
			}

			{
				real_quaternion new_quaternion;
				long original_node_orientation_count = 0;
				real_orientation *original_node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(unit_index, unit, &match_assert_return(THIS_FILE, 3630, unit)->object.original_node_orientations, sizeof(real_orientation), &original_node_orientation_count);

				matrix4x3_rotation_to_quaternion(&local_root_matrix, &new_quaternion);
				match_assert(THIS_FILE, 3634, MODEL_ROOT_NODE_INDEX<original_node_orientation_count);
				original_node_orientations[MODEL_ROOT_NODE_INDEX].translation = local_root_matrix.position;
				original_node_orientations[MODEL_ROOT_NODE_INDEX].rotation = new_quaternion;
			}

			if (entrance_animation == _string_id_invalid)
			{
				object_reset_interpolation(unit_index);
				unit->unit.seat_acceleration.i = 0.0f;
				unit->unit.seat_desired_acceleration.i = 0.0f;
				unit->unit.seat_acceleration.j = 0.0f;
				unit->unit.seat_desired_acceleration.j = 0.0f;
				unit->unit.seat_acceleration.k = 0.0f;
				unit->unit.seat_desired_acceleration.k = 0.0f;
				finished = true;
			}

			object_compute_node_matrices(unit_index);
#ifndef TAG_BUILD
			ai_handle_enter_vehicle(unit_index, parent_unit_index);
#endif
			game_engine_unit_entered_vehicle(unit_index, parent_unit_index);
			unit_unzoom(unit_index, false);
			unit_reset_seat_acceleration_data(unit_index);
			unit->unit.impulse_vehicle_from_seat_ticks = 0;

#ifndef TAG_BUILD
			if (unit->unit.actor_index != NONE)
			{
				actor_handle_vehicle_entry(unit->unit.actor_index, unit->object.parent_object_index);
			}

			if (unit->unit.player_index != NONE)
			{
				ai_player_handle_vehicle_entry(unit->unit.player_index, unit->object.parent_object_index);
			}
#endif

			if (unit->unit.player_index != NONE && seat->flags.test(_unit_seat_driver_bit))
			{
				player_datum *player = player_get(unit->unit.player_index);

				if (player->user_index != NONE)
				{
					player_control_set_facing(player->user_index, &parent_unit->unit.desired_facing_vector);
				}
			}

			success = true;

			if (force_entry)
			{
				long occupant_unit_index = unit_seat_get_occupant(parent_unit_index, seat_index);

				if (occupant_unit_index != unit_index && occupant_unit_index != NONE)
				{
					unit_action_request ejection_request;

					ejection_request.type = _unit_action_vehicle_ejection;
					ejection_request.vehicle_ejection.kill = false;
					ejection_request.vehicle_ejection.immediate = true;
					success = unit_action_submit(occupant_unit_index, &ejection_request);
				}
			}
		}
		else
		{
			error(_error_category_ai, _error_silent, "AI WARNING: Attempted to get into a vehicle when unit already has a parent");
		}
	}

	if (finished_reference)
	{
		*finished_reference = finished;
	}

	return success;
}

static bool unit_action_vehicle_exit_submit(long unit_index, unit_action_request const *request)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool result = false;

	if (!unit_action_executing(unit_index, _unit_action_vehicle_exit) &&
		!unit_action_executing(unit_index, _unit_action_vehicle_board) &&
		!unit_action_executing(unit_index, _unit_action_vehicle_ejection))
	{
		unit_action_interrupted(unit_index, _unit_action_vehicle_exit);
		unit_action_interrupted(unit_index, _unit_action_vehicle_enter);
		unit_action_interrupted(unit_index, _unit_action_vehicle_board);
		unit_action_interrupted(unit_index, _unit_action_vehicle_ejection);
		unit->unit.impulse_vehicle_from_seat_ticks = 0;

		if (unit_action_exit_seat(unit_index))
		{
			unit_action_state->executing_actions.set(_unit_action_vehicle_exit, true);
			SET_FLAG(unit_action_state->flags, _unit_action_vehicle_exit_to_standing_bit, request->vehicle_exit.exit_to_standing);
#ifndef TAG_BUILD
			if (unit->unit.actor_index != NONE)
			{
				actor_handle_vehicle_exit_start(unit->unit.actor_index);
			}
#endif
			result = true;
		}
	}

	return result;
}

static bool unit_action_exit_seat(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool result = false;

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		long parent_unit_index = unit->object.parent_object_index;
		long old_seat_index = unit->unit.parent_seat_index;

		unit_prepare_to_change_seats(unit_index);

		if (unit->object.object_identifier.get_type() == _object_type_vehicle)
		{
			unit_action_exit_seat_end(unit_index, false);
			result = true;
		}
		else if (unit_animation_set_seat_and_state(unit_index, _string_id_current, _string_id_exit, 0.0f, FLAG(_allow_default_state_bit)))
		{
			object_set_hidden(unit_index, false);
#ifndef TAG_BUILD
			simulation_action_unit_exit_vehicle(unit_index);
#endif
			result = true;
		}

		if (result)
		{
			unit_seat_try_opening(parent_unit_index, old_seat_index, false, false);
		}
	}

	return result;
}

static void unit_action_exit_seat_end(long unit_index, bool exit_to_standing)
{
	profile_enter(profile_section_unit_action_exit_seat_end);

	unit_datum *unit = unit_get(unit_index);
	bool is_vehicle = TEST_MASK(FLAG(unit->object.object_identifier.get_type()), _object_mask_vehicle);

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		long parent_unit_index = unit->object.parent_object_index;
		long old_seat_index = unit->unit.parent_seat_index;
		string_id desired_mode = _string_id_invalid;
		string_id desired_state = _string_id_invalid;

		if (!is_vehicle)
		{
			desired_mode = unit_animation_get_desired_seat(unit_index, false, true);
			desired_state = exit_to_standing ? _string_id_idle : _string_id_airborne;
		}

		unit_seat_try_opening(parent_unit_index, old_seat_index, false, false);
		unit->unit.last_vehicle_index = parent_unit_index;
		unit->unit.game_time_at_last_vehicle_exit = game_time_get();
		unit->unit.parent_seat_index = NONE;
		object_detach(unit_index);
		object_set_at_rest(unit_index, false);
		object_set_hidden(unit_index, false);
#ifndef TAG_BUILD
		simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_parent_vehicle_bit));
#endif

		if (!is_vehicle && unit_get_current_primary_weapon(unit_index) == NONE)
		{
			unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = (char)unit_weapon_next_index(unit_index, desired_mode, NONE, 0);
			unit_action_weapon_ready(unit_index, desired_mode, false, false, true);
		}

		if (!is_vehicle)
		{
			unit_action_fix_pill(unit_index, desired_mode, desired_state);
		}

		unit_update_driver_and_gunner(parent_unit_index);

		if (!is_vehicle && unit->object.object_identifier.get_type() == _object_type_biped)
		{
			biped_exit_seat_end(unit_index, parent_unit_index);
		}

		object_compute_node_matrices(unit_index);

#ifndef TAG_BUILD
		if (unit->unit.actor_index != NONE)
		{
			actor_handle_vehicle_exit(unit->unit.actor_index, parent_unit_index, (short)old_seat_index, false);
		}

		if (unit->unit.player_index != NONE)
		{
			ai_player_handle_vehicle_exit(unit->unit.player_index, parent_unit_index, (short)old_seat_index);
		}
#endif

		damage_handle_vehicle_exit(unit_index, parent_unit_index);
		unit_reset_seat_acceleration_data(unit_index);
	}

	profile_exit(profile_section_unit_action_exit_seat_end);
}

static void unit_action_vehicle_exit_finished(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool exit_to_standing = TEST_BIT(unit_action_state->flags, _unit_action_vehicle_exit_to_standing_bit);

	unit_action_vehicle_exit_internal(unit_index, exit_to_standing, false);
}

static void unit_action_vehicle_exit_internal(long unit_index, bool exit_to_standing, bool kill)
{
	unit_datum *unit = unit_get(unit_index);
	match_assert(THIS_FILE, 4038, unit);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 4040, unit_definition);
	render_model_definition *render_model = model_get_render_model(unit_definition->object.model.index);
	real_vector3d exit_velocity;
	real_matrix4x3 old_world_matrix;
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4046, unit)->object.animation_manager);
	c_animation_channel const *channel = animation_manager->get_animation_channel();

	animation_manager->animation_get_root_velocity(channel->get_animation_id(), channel->get_animation_time(), channel->playback_speed(), render_model, &exit_velocity);
	matrix4x3_transform_vector(object_get_world_matrix(unit_index, &old_world_matrix), &exit_velocity, &exit_velocity);
	unit_action_exit_seat_end(unit_index, exit_to_standing);
	add_vectors3d(&unit->object.translational_velocity, &exit_velocity, &unit->object.translational_velocity);

	if (kill)
	{
		unit_kill(unit_index);
	}
}

static bool unit_action_vehicle_exit_immediate_submit(long unit_index, unit_action_request const *request)
{
	unit_action_exit_seat_end(unit_index, false);

	return true;
}

static bool unit_action_vehicle_exit_update(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	bool result;

	if (game_is_multiplayer() && (unit->object.parent_object_index == NONE || unit->unit.parent_seat_index == NONE))
	{
		result = false;
	}
	else
	{
		string_id mode_name;
		string_id state_name;

		unit_animation_get_seat_and_state(unit_index, &mode_name, &state_name);

		if (state_name != _string_id_exit)
		{
			unit_action_exit_seat(unit_index);
		}

		if (TEST_MASK(FLAG(object_get_type(unit_index)), _object_mask_biped) && game_ticks_to_seconds(unit->unit.impulse_vehicle_from_seat_ticks) < k_vehicle_seat_impulse_time)
		{
			biped_impulse_vehicle_seat(unit_index, _biped_seat_impulse_exit);
			unit->unit.impulse_vehicle_from_seat_ticks++;
		}

		result = true;
	}

	return result;
}

static bool unit_action_vehicle_board_submit(long unit_index, unit_action_request const *request)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool result = false;

	if (unit->object.parent_object_index != NONE)
	{
		object_datum *parent_object = object_get(unit->object.parent_object_index);

		if (TEST_MASK(FLAG(parent_object->object.object_identifier.get_type()), _object_mask_unit))
		{
			long parent_unit_index = unit->object.parent_object_index;
			unit_datum *parent_unit = (unit_datum *)parent_object;
			match_assert(THIS_FILE, 4213, parent_unit);
			unit_definition const *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
			match_assert(THIS_FILE, 4215, parent_unit_definition);
			unit_seat *seat_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4216, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);
			match_assert(THIS_FILE, 4217, seat_definition);

			if (!unit_action_state->executing_actions.test(_unit_action_vehicle_board) &&
				seat_definition->flags.test(_unit_seat_boarding_bit) &&
				seat_definition->boarding_seat != NONE &&
				unit_allowed_to_launch_board(unit_index, parent_unit_index, seat_definition->boarding_seat))
			{
				unit_action_interrupted(unit_index, _unit_action_vehicle_exit);
				unit_action_interrupted(unit_index, _unit_action_vehicle_enter);
				unit_action_interrupted(unit_index, _unit_action_vehicle_board);
				unit_action_interrupted(unit_index, _unit_action_vehicle_ejection);

				if (unit_animation_start_action(unit_index, _string_id_board, k_unit_animation_current_weapon_config, 0.0f, NULL))
				{
					unit_action_state->executing_actions.set(_unit_action_vehicle_board, true);
					unit->unit.impulse_vehicle_from_seat_ticks = 0;
#ifndef TAG_BUILD
					simulation_action_unit_board_vehicle(unit_index);
#endif

					if (seat_definition->flags.test(_unit_seat_boarding_enter_seat_bit))
					{
						unit_seat *target_seat_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4248, parent_unit_definition)->unit.seats, seat_definition->boarding_seat, unit_seat);

						if (target_seat_definition->flags.test(_unit_seat_driver_bit))
						{
							unit_seat_try_opening(parent_unit_index, seat_definition->boarding_seat, false, false);

							if (unit->unit.player_index != NONE)
							{
								player_datum *player = player_get(unit->unit.player_index);

								if (player->user_index != NONE)
								{
									player_control_set_facing(player->user_index, &parent_unit->unit.desired_facing_vector);
								}
							}
						}
					}

					result = true;
				}
			}

			if (result)
			{
				unit_update_driver_and_gunner(parent_unit_index);
			}
		}
	}

	return result;
}

static bool unit_allowed_to_launch_board(long unit_index, long vehicle_unit_index, short destination_seat_index)
{
	bool result = true;
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.actor_index != NONE)
	{
		unit_datum *vehicle_unit = unit_get(vehicle_unit_index);
		unit_definition *vehicle_unit_definition = unit_definition_get(vehicle_unit->definition_index);
		short team_index = unit_get_team_index(unit_index);
		unit_datum *passenger_unit;
		unit_passenger_iterator passenger_iterator;

		unit_passenger_iterator_new(vehicle_unit_index, &passenger_iterator);

		while ((passenger_unit = unit_passenger_iterator_next(&passenger_iterator)) != NULL)
		{
			if (passenger_iterator.passenger_seat_index == destination_seat_index)
			{
				if (!game_team_is_enemy(team_index, unit_get_team_index(passenger_iterator.passenger_unit_index)))
				{
					result = false;
					break;
				}
			}
			else if (passenger_iterator.passenger_seat_index != NONE)
			{
				unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4172, vehicle_unit_definition)->unit.seats, passenger_iterator.passenger_seat_index, unit_seat);

				if (seat->flags.test(_unit_seat_boarding_bit) && seat->boarding_seat == destination_seat_index)
				{
					if (passenger_unit->unit.player_index != NONE)
					{
						result = false;
						break;
					}
					else if (unit_action_executing(passenger_iterator.passenger_unit_index, _unit_action_vehicle_board))
					{
						result = false;
						break;
					}
				}
			}
		}
	}

	return result;
}

static void unit_action_vehicle_board_finished(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		long parent_unit_index = unit->object.parent_object_index;
		unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
		match_assert(THIS_FILE, 4309, parent_unit);
		unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
		match_assert(THIS_FILE, 4311, parent_unit_definition);
		unit_seat *seat_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4312, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);
		match_assert(THIS_FILE, 4313, seat_definition);

		if (seat_definition->boarding_seat != NONE)
		{
			if (seat_definition->flags.test(_unit_seat_boarding_enter_seat_bit))
			{
				unit_evict_parent_seat_occupant(unit_index, false, true);
				unit_action_exit_seat_end(unit_index, true);
				unit_action_enter_seat(unit_index, parent_unit_index, seat_definition->boarding_seat, true, action_type, NULL, false);
				unit_action_vehicle_entry_finished(unit_index, action_type);
			}
			else
			{
				unit_action_exit_seat_end(unit_index, true);
			}
		}
		else
		{
			error(_error_silent, "WARNING: Tried to board from a non-boarding seat, or boarding seat has no target seat specified.");
		}
	}
	else
	{
		error(_error_silent, "WARNING: Tried to board when I wasn't in a vehicle!");
	}
}

static bool unit_action_vehicle_board_update(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);

	if (TEST_MASK(FLAG(object_get_type(unit_index)), _object_mask_biped) && game_ticks_to_seconds(unit->unit.impulse_vehicle_from_seat_ticks) < k_vehicle_seat_impulse_time)
	{
		biped_impulse_vehicle_seat(unit_index, _biped_seat_impulse_enter);
		unit->unit.impulse_vehicle_from_seat_ticks++;
	}

	e_unit_animation_key_frame_status keyframe_status = unit_animation_get_primary_key_frame_status(unit_index);

	if (keyframe_status != _unit_animation_key_frame_status_future)
	{
		unit_evict_parent_seat_occupant(unit_index, false, false);
	}

	return true;
}

static bool unit_action_vehicle_ejection_submit(long unit_index, unit_action_request const *request)
{
	bool success = false;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		long parent_object_index = unit->object.parent_object_index;

		if (request->vehicle_ejection.immediate)
		{
			unit_action_interrupted(unit_index, _unit_action_vehicle_ejection);
		}

		if (!unit_action_executing(unit_index, _unit_action_vehicle_ejection))
		{
			unit_action_interrupted(unit_index, _unit_action_vehicle_exit);
			unit_action_interrupted(unit_index, _unit_action_vehicle_enter);
			unit_action_interrupted(unit_index, _unit_action_vehicle_board);
			unit_action_interrupted(unit_index, _unit_action_melee_player);
			unit_action_interrupted(unit_index, _unit_action_melee_ai);
			unit_action_interrupted(unit_index, _unit_action_grenade);

			if (request->vehicle_ejection.immediate)
			{
				unit_action_finished(unit_index, _unit_action_vehicle_ejection);
				success = true;
			}
			else if (unit_animation_set_seat_and_state(unit_index, _string_id_current, _string_id_ejection, 0.0f, FLAG(_allow_default_state_bit)))
			{
				SET_FLAG(unit_action_state->flags, _unit_action_vehicle_ejection_kill_bit, request->vehicle_ejection.kill);
				unit_action_state->executing_actions.set(_unit_action_vehicle_ejection, true);
				success = true;
			}
		}

		if (success)
		{
			unit_update_driver_and_gunner(parent_object_index);
		}
	}

	return success;
}

static void unit_action_vehicle_ejection_finished(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool should_kill = TEST_BIT(unit_action_state->flags, _unit_action_vehicle_ejection_kill_bit);

	if (unit->unit.player_index != NONE)
	{
		player_notify_vehicle_ejection_finished(unit->unit.player_index);
	}

	unit_action_vehicle_exit_internal(unit_index, false, should_kill);

	if (TEST_MASK(FLAG(object_get_type(unit_index)), _object_mask_biped))
	{
		biped_datum *biped = biped_get(unit_index);

		biped->biped.flags.set(_biped_ejected_from_seat_bit, true);
	}
}

static void unit_action_vehicle_ejection_interrupt(long unit_index, long action_type)
{
}

static bool unit_action_vehicle_ejection_update(long unit_index, long action_type)
{
	bool result = unit_animation_is_running_action(unit_index, _string_id_ejection);

	if (!result)
	{
		unit_action_vehicle_ejection_finished(unit_index, action_type);
	}

	return result;
}

static bool unit_action_vehicle_flip_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);

	if (unit->object.object_identifier.get_type() == _object_type_vehicle)
	{
		vehicle_datum *vehicle = (vehicle_datum *)unit;

		if (vehicle_is_flipped(unit_index))
		{
			unit_datum *flipper_unit = NULL;
			long flipper_unit_index = request->vehicle_flip.flipper_unit_index;

			if (flipper_unit_index != NONE)
			{
				flipper_unit = unit_get(flipper_unit_index);
				flipper_unit->unit.last_vehicle_index = unit_index;
				flipper_unit->unit.game_time_at_last_vehicle_exit = game_time_get();
			}

			if (fabs(vehicle->object.forward.k) > 0.70710677f)
			{
				vehicle->vehicle.upending_type = _vehicle_upending_along_left + (vehicle->object.forward.k < 0.0f ? 1 : 0);
			}
			else if (flipper_unit_index != NONE)
			{
				real_vector3d acceleration;
				real_matrix4x3 flipper_matrix;
				real_matrix4x3 vehicle_matrix;

				vector_from_points3d(&object_get_world_matrix(flipper_unit_index, &flipper_matrix)->position, &object_get_world_matrix(unit_index, &vehicle_matrix)->position, &acceleration);
				cross_product3d(global_up3d, &acceleration, &acceleration);
				vehicle->vehicle.upending_type = _vehicle_upending_along_back + (dot_product3d(&acceleration, &vehicle->object.forward) > 0.0f ? 1 : 0);
			}
			else
			{
				vehicle->vehicle.upending_type = _vehicle_upending_along_back;
			}

			vehicle->vehicle.flags.set(_vehicle_upending_bit, true);
			vehicle->vehicle.upending_ticks = 0;

			{
				s_damage_owner flipper;

				damage_compute_damage_owner_from_object_index(request->vehicle_flip.flipper_unit_index, &flipper);
				object_set_damage_owner(unit_index, &flipper);
			}

			result = true;
		}
	}

	return result;
}

static bool unit_action_climb_attach_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	if (unit->object.parent_object_index == NONE)
	{
		if (request->climb_attach.immediate)
		{
			real_vector3d alignment;

			alignment.i = request->climb_attach.alignment.i;
			alignment.j = request->climb_attach.alignment.j;
			alignment.k = 0.0f;
			object_stop_having_parent(unit_index);
			if (normalize3d(&alignment) > 0.0f)
			{
				object_set_position(unit_index, NULL, &alignment, global_up3d, NULL);
			}
			biped_enter_climbing_physics(unit_index, &request->climb_attach.position);
			unit_action_posture_state_clear(unit_index);
			result = true;
		}
		else if (!unit_action_state->executing_actions.test(request->type))
		{
			real_vector3d alignment;

			alignment.i = request->climb_attach.alignment.i;
			alignment.j = request->climb_attach.alignment.j;
			alignment.k = 0.0f;
			if (unit_action_set_posture(unit_index, _unit_posture_climb, _string_id_attach, _string_id_climb, &request->climb_attach.position, &alignment))
			{
				unit_action_state->executing_actions.set(request->type, true);
				result = true;
			}
		}
	}

	return result;
}

static void unit_action_climb_attach_finished(long unit_index, long action_type)
{
	real_matrix4x3 world_root_matrix = *object_get_node_matrix(unit_index, MODEL_ROOT_NODE_INDEX);
	real_matrix4x3 animation_matrix;

	unit_action_posture_exit_end(unit_index, _string_id_climb, _string_id_idle);

	if (unit_animation_build_root_matrix_by_seat_and_state(unit_index, _string_id_climb, _string_id_idle, false, FLAG(_allow_weapon_change_bit) | FLAG(_allow_default_state_bit), &animation_matrix))
	{
		real_matrix4x3 inverse_animation_matrix;
		real_matrix4x3 new_matrix;

		matrix4x3_inverse(&animation_matrix, &inverse_animation_matrix);
		matrix4x3_multiply(&world_root_matrix, &inverse_animation_matrix, &new_matrix);
		biped_enter_climbing_physics(unit_index, &new_matrix.position);

		{
			unit_datum *unit = unit_get(unit_index);
			real_matrix4x3 object_matrix;
			real_matrix4x3 object_matrix_inverse;
			real_matrix4x3 relative_matrix;
			real_quaternion relative_quaternion;
			long original_node_orientation_count;
			real_orientation *original_node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(unit_index, unit, &match_assert_return(THIS_FILE, 4720, unit)->object.original_node_orientations, sizeof(real_orientation), &original_node_orientation_count);

			object_get_world_matrix(unit_index, &object_matrix);
			matrix4x3_inverse(&object_matrix, &object_matrix_inverse);
			matrix4x3_multiply(&object_matrix_inverse, &world_root_matrix, &relative_matrix);
			matrix4x3_rotation_to_quaternion(&relative_matrix, &relative_quaternion);
			match_assert(THIS_FILE, 4728, MODEL_ROOT_NODE_INDEX<original_node_orientation_count);
			original_node_orientations[MODEL_ROOT_NODE_INDEX].translation = relative_matrix.position;
			original_node_orientations[MODEL_ROOT_NODE_INDEX].rotation = relative_quaternion;
		}
	}
}

static bool unit_action_climb_detach_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	if (!unit_action_state->executing_actions.test(request->type))
	{
		if (unit_action_set_posture(unit_index, _unit_posture_climb, _string_id_detach, _string_id_climb, &request->climb_detach.point, &request->climb_detach.alignment))
		{
			unit_action_state->executing_actions.set(request->type, true);
			result = true;
		}
	}

	return result;
}

static void unit_action_climb_detach_finished(long unit_index, long action_type)
{
	unit_action_posture_exit_end(unit_index);
}

static bool unit_action_wall_lean_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	string_id mode_name = _string_id_invalid;
	string_id state_name = _string_id_invalid;
	real_point3d point;
	real_vector3d alignment;

	if (request->wall_lean.corner_type == _action_corner_none || unit_action_state->posture == _unit_posture_wall_lean_open)
	{
		string_id current_mode_name;
		string_id current_state_name;

		object_get_origin(unit_index, &point);
		object_get_orientation(unit_index, &alignment, NULL);
		state_name = _string_id_idle;

		if (unit_animation_get_seat_and_state(unit_index, &current_mode_name, &current_state_name))
		{
			switch (current_mode_name)
			{
			case _string_id_corner_open_left:
				mode_name = _string_id_corner_cover_left;
				break;
			case _string_id_corner_open_right:
				mode_name = _string_id_corner_cover_right;
				break;
			case _string_id_bunker_open:
				mode_name = _string_id_bunker_cover;
				break;
			}
		}
	}
	else
	{
		point = request->wall_lean.point;
		alignment = request->wall_lean.alignment;
		state_name = _string_id_enter;

		switch (request->wall_lean.corner_type)
		{
		case _action_corner_left:
			mode_name = _string_id_corner_cover_left;
			break;
		case _action_corner_right:
			mode_name = _string_id_corner_cover_right;
			break;
		case _action_bunker:
			mode_name = _string_id_bunker_cover;
			break;
		}
	}

	if (mode_name != _string_id_invalid)
	{
		result = unit_action_set_posture(unit_index, _unit_posture_wall_lean, state_name, mode_name, &point, &alignment);
	}

	return result;
}

static bool unit_action_wall_lean_open_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;
	real_point3d point;
	real_vector3d alignment;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	string_id new_mode_name = _string_id_invalid;
	string_id new_state_name = _string_id_invalid;

	if (request->wall_lean.corner_type == _action_corner_none || unit_action_state->posture == _unit_posture_wall_lean)
	{
		string_id mode_name;
		string_id state_name;

		object_get_origin(unit_index, &point);
		object_get_orientation(unit_index, &alignment, NULL);
		new_state_name = _string_id_idle;

		if (unit_animation_get_seat_and_state(unit_index, &mode_name, &state_name))
		{
			switch (mode_name)
			{
			case _string_id_corner_cover_left:
				new_mode_name = _string_id_corner_open_left;
				break;
			case _string_id_corner_cover_right:
				new_mode_name = _string_id_corner_open_right;
				break;
			case _string_id_bunker_cover:
				new_mode_name = _string_id_bunker_open;
				break;
			}
		}
	}
	else
	{
		point = request->wall_lean.point;
		alignment = request->wall_lean.alignment;
		new_state_name = _string_id_enter;

		switch (request->wall_lean.corner_type)
		{
		case _action_corner_left:
			new_mode_name = _string_id_corner_open_left;
			break;
		case _action_corner_right:
			new_mode_name = _string_id_corner_open_right;
			break;
		case _action_bunker:
			new_mode_name = _string_id_bunker_open;
			break;
		}
	}

	if (new_mode_name != _string_id_invalid)
	{
		result = unit_action_set_posture(unit_index, _unit_posture_wall_lean_open, new_state_name, new_mode_name, &point, &alignment);
	}

	return result;
}

static bool unit_action_set_posture_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;
	real_point3d point;
	real_vector3d alignment;
	unit_datum *unit = unit_get(unit_index);

	object_get_origin(unit_index, &point);
	object_get_orientation(unit_index, &alignment, NULL);

	result = unit_action_set_posture(unit_index, request->posture.posture_index, request->posture.mode_name, &point, &alignment);

	return result;
}

static bool unit_action_posture_exit_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	if (unit_action_state->posture)
	{
		if (unit_animation_set_seat_and_state(unit_index, _string_id_current, _string_id_exit, k_unit_interpolation_time_short, 0))
		{
			result = true;
		}
		else
		{
			error(_error_category_ai, _error_silent, "AI WARNING: Failed to run exit animation for posture");
			unit_action_posture_exit_end(unit_index);
		}
	}

	return result;
}

static void unit_action_posture_exit_end(long unit_index)
{
	unit_action_posture_exit_end(unit_index, _string_id_combat, _string_id_idle);
}

static void unit_action_posture_exit_end(long unit_index, string_id mode_name, string_id state_name)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	if (unit->object.object_identifier.get_type() == _object_type_biped)
	{
		real_point3d world_root_position;
		real_matrix4x3 root_node_matrix;
		real_matrix4x3 *node_matrix = object_get_node_matrix(unit_index, MODEL_ROOT_NODE_INDEX);
		world_root_position = node_matrix->position;
		root_node_matrix = *node_matrix;

		{
			real_matrix4x3 pose_matrix;

			if (unit_animation_build_root_matrix_by_seat_and_state(unit_index, mode_name, state_name, false, FLAG(_allow_weapon_change_bit) | FLAG(_allow_default_state_bit), &pose_matrix))
			{
				real_matrix4x3 inverse_pose_matrix;
				real_matrix4x3 world_pill_matrix;
				real_vector3d forward;

				matrix4x3_inverse(&pose_matrix, &inverse_pose_matrix);
				matrix4x3_multiply(&root_node_matrix, &inverse_pose_matrix, &world_pill_matrix);
				forward = world_pill_matrix.forward;
				forward.k = 0.0f;
				if (normalize3d(&forward) > 0.0f)
				{
					object_set_position(unit_index, NULL, &forward, global_up3d, NULL);
				}
			}
		}

		biped_enter_default_physics(unit_index);
		unit_animation_set_seat_and_state(unit_index, mode_name, state_name, 0.0f, FLAG(_allow_default_state_bit));

		{
			real_matrix4x3 object_matrix;
			real_matrix4x3 object_matrix_inverse;
			real_matrix4x3 relative_matrix;
			real_quaternion relative_quaternion;
			long original_node_orientation_count;
			real_orientation *original_node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(unit_index, unit, &match_assert_return(THIS_FILE, 5078, unit)->object.original_node_orientations, sizeof(real_orientation), &original_node_orientation_count);

			object_get_world_matrix(unit_index, &object_matrix);
			matrix4x3_inverse(&object_matrix, &object_matrix_inverse);
			matrix4x3_multiply(&object_matrix_inverse, &root_node_matrix, &relative_matrix);
			matrix4x3_rotation_to_quaternion(&relative_matrix, &relative_quaternion);
			match_assert(THIS_FILE, 5086, MODEL_ROOT_NODE_INDEX<original_node_orientation_count);
			original_node_orientations[MODEL_ROOT_NODE_INDEX].translation = relative_matrix.position;
			original_node_orientations[MODEL_ROOT_NODE_INDEX].rotation = relative_quaternion;
		}
		object_compute_node_matrices(unit_index);
	}
	else
	{
		if (!unit->object.physics_flags.test(_object_connected_to_physics_bit))
		{
			object_reconnect_to_physics(unit_index);
		}
		unit_action_fix_pill(unit_index, _string_id_combat, _string_id_idle);
	}

	unit_action_state->posture = _unit_posture_none;
}

static void unit_action_posture_exit_finished(long unit_index, long action_type)
{
	unit_action_posture_exit_end(unit_index);
}

static bool unit_action_flight_posture_exit_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;

	if (unit_action_posture_exit_submit(unit_index, request))
	{
		unit_datum *unit = unit_get(unit_index);

		unit_action_state_get(unit_index, unit)->executing_actions.set(_unit_action_flight_posture_exit, true);
		result = true;
	}

	return result;
}

static void unit_action_flight_posture_exit_finished(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);

	unit_action_posture_exit_end(unit_index, _string_id_flight, _string_id_idle);

	if (unit->object.object_identifier.get_type() == _object_type_biped)
	{
		biped_enter_flying_physics(unit_index);
	}
}

static bool unit_action_smash_submit(long unit_index, unit_action_request const *request)
{
	bool result = true;
	string_id smash_animation = _string_id_invalid;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *action_state = unit_action_state_get(unit_index, unit);

	switch (request->smash.smash_direction)
	{
	case _action_smash_forward:
	case _action_smash_left:
		smash_animation = _string_id_smash_left;
		break;
	case _action_smash_right:
		smash_animation = _string_id_smash_right;
		break;
	default:
		result = false;
	}

	if (result)
	{
		c_animation_channel const *animation_channel = NULL;

		unit_action_interrupted(unit_index, _unit_action_primary_weapon_switch);
		unit_action_interrupted(unit_index, _unit_action_secondary_weapon_switch);
		unit_action_interrupted(unit_index, _unit_action_primary_weapon_primary_reload);
		unit_action_interrupted(unit_index, _unit_action_secondary_weapon_primary_reload);

		if (unit_animation_start_action(unit_index, smash_animation, k_unit_animation_current_weapon_config, k_standard_interpolation_time, &animation_channel))
		{
			match_assert(THIS_FILE, 5203, animation_channel);

			real primary_key_time = animation_channel->get_primary_key_time();

			action_state->smash_type = (char)request->smash.smash_direction;
			action_state->smash_object_index = request->smash.object_index;
			if (primary_key_time >= 0.0f)
			{
				action_state->smash_object_ticks = (short)game_seconds_to_ticks_round(primary_key_time);
			}
			else
			{
				action_state->smash_object_ticks = (short)game_seconds_to_ticks_round(k_smash_default_key_time);
			}
			action_state->executing_actions.set(_unit_action_smash, true);
			result = true;
		}
		else
		{
			unit_align_facing_to_aiming(unit_index);
			action_state->smash_type = (char)request->smash.smash_direction;
			action_state->smash_object_index = request->smash.object_index;
			action_state->smash_object_ticks = 2;
			action_state->executing_actions.set(_unit_action_smash, true);
			result = true;
		}
	}

	return result;
}

static bool unit_action_smash_update(long unit_index, long action_type)
{
	bool result = true;
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	unit_action_state->smash_object_ticks--;

	if (unit_action_state->smash_object_index == NONE)
	{
		result = false;
	}
	else if (unit_action_state->smash_object_ticks <= 0)
	{
		object_datum *obstacle = object_try_and_get(unit_action_state->smash_object_index);

		if (obstacle)
		{
			object_definition *obstacle_definition = object_definition_get(obstacle->definition_index);
			real_vector3d forward;
			real_vector3d velocity_offset;
			long object_index = object_get_ultimate_parent(unit_action_state->smash_object_index);

			obstacle = object_get(object_index);

			forward = unit->object.forward;
			forward.k = 0.0f;

			if (normalize3d(&forward) != 0.0f)
			{
				static real const k_smash_horizontal_velocity = 3.0f;
				static real const k_smash_vertical_velocity = 1.5f;

				real_point3d obstacle_position;
				real_point3d unit_position;
				real_vector3d unit_to_obstacle;
				real_vector3d left;

				left.i = -forward.j;
				left.j = forward.i;
				left.k = 0.0f;

				object_get_origin(unit_action_state->smash_object_index, &obstacle_position);
				object_get_origin(unit_index, &unit_position);
				vector_from_points3d(&unit_position, &obstacle_position, &unit_to_obstacle);

				if (dot_product3d(&unit_to_obstacle, &forward) > 0.0f)
				{
					real_vector3d direction;

					switch (unit_action_state->smash_type)
					{
						case _action_smash_forward:
							scale_vector3d(&forward, k_smash_horizontal_velocity, &velocity_offset);
							break;

						case _action_smash_left:
							scale_vector3d(&left, k_smash_horizontal_velocity, &velocity_offset);
							point_from_line3d((real_point3d *)&velocity_offset, &forward, k_smash_forward_velocity, (real_point3d *)&velocity_offset);
							break;

						case _action_smash_right:
							scale_vector3d(&left, -k_smash_horizontal_velocity, &velocity_offset);
							point_from_line3d((real_point3d *)&velocity_offset, &forward, k_smash_forward_velocity, (real_point3d *)&velocity_offset);
							break;
					}

					velocity_offset.k = k_smash_vertical_velocity;
					direction = velocity_offset;

					if (normalize3d(&direction) != 0.0f)
					{
						if (unit_definition->unit.obstacle_smash_damage.index != NONE)
						{
							s_damage_data damage_data;

							damage_data_new(&damage_data, unit_index);
							damage_data.damage_reporting_info = damage_reporting_info_build(_damage_reporting_type_melee, _damage_reporting_modifier_none);
							damage_data.scale = 1.0f;
							damage_compute_damage_owner_from_object_index(unit_index, &damage_data.damage_owner);
							damage_data.collision_damage_object_index = unit_index;
							damage_data.definition_index = unit_definition->unit.obstacle_smash_damage.index;
							damage_data.origin = unit_position;
							damage_data.epicenter = damage_data.origin;
							damage_data.direction = velocity_offset;
							normalize3d(&damage_data.direction);
							damage_data.aoe_force_direction = damage_data.direction;

							object_cause_damage_simple(&damage_data, unit_action_state->smash_object_index);
						}
						else
						{
							error(_error_silent, "unit action smash can not execute because unit %s does not have a obstacle smash damage effect defined", object_describe(unit_index));
						}

						if ((FLAG(unit_definition->object.type) & _object_mask_biped) && obstacle->object.havok_component_index != NONE)
						{
							biped_definition *biped_definition = (::biped_definition *)tag_get(BIPED_DEFINITION_TAG, unit->definition_index);
							s_model_definition *model_definition = model_definition_get(biped_definition->object.model.index);

							if (model_definition->physics_model.index != NONE)
							{
								c_havok_component *havok_component = havok_component_get(obstacle->object.havok_component_index);
								c_global_material_type material_type = k_global_material_type_default;
								long target_rigid_body_index = havok_component->get_object_postion_controlling_rigid_body_index();

								if (target_rigid_body_index != NONE && havok_component->get_physics_model_rigid_body_index_count(target_rigid_body_index) > 0)
								{
									long obstacle_physics_model_rigid_body_index = havok_component->get_physics_model_rigid_body_index(target_rigid_body_index, 0);

									if (obstacle_physics_model_rigid_body_index != NONE)
									{
										real_vector3d normal;

										scale_vector3d(&direction, -1.0f, &normal);
										physics_model_compute_best_material_rigid_body(model_definition->physics_model.index, obstacle_physics_model_rigid_body_index, &material_type);
										material_effect_new(
											biped_definition->object.material_effects.index,
											unit_index,
											_material_effect_collision_medium,
											(e_sweetener_size)MIN(obstacle_definition->object.sweetener_size, biped_definition->object.sweetener_size),
											material_type,
											&unit_position,
											global_down3d,
											&normal,
											&unit->object.location,
											1.0f);
									}
								}
							}
						}
					}
				}
			}
		}

		result = false;
	}

	return result;
}

static bool unit_action_vault_submit(long unit_index, unit_action_request const *request)
{
	bool result = unit_action_set_posture(unit_index, _unit_posture_vault, _string_id_vault, &request->vault.point, &request->vault.alignment);

	return result;
}

static void unit_action_vault_finished(long unit_index, long action_type)
{
	unit_action_posture_exit_end(unit_index);
}

static bool unit_action_hoist_submit(long unit_index, unit_action_request const *request)
{
	bool result = unit_action_set_posture(unit_index, _unit_posture_climb, _string_id_hoist, &request->hoist.point, &request->hoist.alignment);

	return result;
}

static void unit_action_hoist_finished(long unit_index, long action_type)
{
	unit_action_posture_exit_end(unit_index);
}

static bool unit_action_takeoff_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;

	if (request->takeoff.immediate)
	{
		if (unit_animation_set_seat_and_state(unit_index, _string_id_flight, _string_id_idle, k_unit_interpolation_time_medium, 0))
		{
			biped_enter_flying_physics(unit_index);
			result = true;
		}
	}
	else
	{
		real_point3d origin;
		real_vector3d forward;

		object_get_origin(unit_index, &origin);
		object_get_orientation(unit_index, &forward, NULL);
		result = unit_action_set_posture(unit_index, _unit_posture_takeoff, _string_id_takeoff, _string_id_flight, &origin, &forward);
	}

	return result;
}

static void unit_action_takeoff_finished(long unit_index, long action_type)
{
	unit_action_posture_exit_end(unit_index, _string_id_flight, _string_id_idle);
	biped_enter_flying_physics(unit_index);
}

static bool unit_action_land_submit(long unit_index, unit_action_request const *request)
{
	bool result = unit_action_set_posture(unit_index, _unit_posture_land, _string_id_land, _string_id_flight, &request->land.point, &request->land.alignment);

	if (object_get_type(unit_index) == _object_type_biped)
	{
		string_id mode_name;
		string_id state_name;

		unit_animation_get_seat_and_state(unit_index, &mode_name, &state_name);

		if (!result || state_name != _string_id_land)
		{
			if (unit_animation_set_seat_and_state(unit_index, _string_id_combat, _string_id_idle, 8.0f, 0))
			{
				unit_action_posture_state_clear(unit_index);
				biped_enter_ground_physics(unit_index);
				result = true;
			}
			else
			{
				result = false;
			}
		}
	}

	return result;
}

static void unit_action_land_finished(long unit_index, long action_type)
{
	unit_action_posture_exit_end(unit_index, _string_id_combat, _string_id_idle);

	if (object_get_type(unit_index) == _object_type_biped)
	{
		biped_enter_ground_physics(unit_index);
	}
}

static bool unit_action_perch_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;
	string_id mode_name = _string_id_invalid;

	switch (request->perch.perch_type)
	{
		case _perch_action_perch_left:
			mode_name = _string_id_perch_wall_left;
			break;

		case _perch_action_perch_right:
			mode_name = _string_id_perch_wall_right;
			break;

		case _perch_action_perch_center:
			mode_name = _string_id_perch_wall_center;
			break;

		case _perch_action_perch_ceiling:
			mode_name = _string_id_perch_wall_ceiling;
			break;
	}

	if (mode_name != _string_id_invalid)
	{
		string_id state_name;
		c_character_physics_component::e_mode movement_type = biped_get_movement_type(unit_index);

		if (movement_type == c_character_physics_component::_mode_climbing || movement_type == c_character_physics_component::_mode_posture)
		{
			state_name = _string_id_idle;
		}
		else
		{
			state_name = _string_id_enter;
		}

		result = unit_action_set_posture(unit_index, _unit_posture_perch, state_name, mode_name, &request->perch.point, &request->perch.alignment);
	}

	return result;
}

static bool unit_action_perch_jump_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;

	if (unit_action_posture_exit_submit(unit_index, request))
	{
		unit_datum *unit = unit_get(unit_index);
		s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

		unit_action_state->executing_actions.set(_unit_action_perch_jump, true);
		unit_action_state->perch_jump_target_point = request->perch_jump.target_point;
		result = true;
	}

	return result;
}

static void unit_action_perch_jump_finished(long unit_index, long action_type)
{
	unit_action_posture_exit_end(unit_index, _string_id_combat, _string_id_idle);

	real_vector3d aim_vector;
	real_point3d origin;
	real result_velocity;
	real minimum_velocity;
	bool success = false;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	object_get_origin(unit_index, &origin);
	success = projectile_aim_ballistic(1.0f, 1.0f, &origin, &unit_action_state->perch_jump_target_point, &minimum_velocity, NULL, NULL, false, &aim_vector, &result_velocity, NULL, NULL, NULL, NULL);
	minimum_velocity += 0.01f;
	success = projectile_aim_ballistic(minimum_velocity, 1.0f, &origin, &unit_action_state->perch_jump_target_point, NULL, NULL, NULL, false, &aim_vector, &result_velocity, NULL, NULL, NULL, NULL);

	if (success)
	{
		scale_vector3d(&aim_vector, result_velocity, &aim_vector);
		object_set_velocities(unit_index, &aim_vector, NULL);
	}
}

static bool unit_action_leap_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;

	if (!unit_animation_prevents_impulse(unit_index))
	{
		unit_datum *unit = unit_get(unit_index);
		bool airborne = false;

		if (unit->object.object_identifier.get_type() == _object_type_biped)
		{
			airborne = biped_in_airborne_state(unit_index);
		}

		if (!airborne && unit_animation_set_seat_and_state(unit_index, _string_id_current, _string_id_leap_start, k_unit_interpolation_time_short, 0))
		{
			if (request->leap.align_facing)
			{
				unit_align_facing(unit_index, &request->leap.alignment_vector);
			}

			result = true;
		}
	}

	return result;
}

static void unit_action_leap_finished(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->object.object_identifier.get_type() == _object_type_biped)
	{
		biped_jump(unit_index);
	}
}

static bool unit_action_resurrect_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	object_marker marker;
	real_matrix4x3 object_matrix;

	object_get_world_matrix(unit_index, &object_matrix);

	if (unit->object.object_identifier.get_type() == _object_type_biped)
	{
		biped_enter_ground_physics(unit_index);
	}

	/* the tools do not start the animations: result stays false */
#ifndef TAG_BUILD
	switch (request->resurrect.type)
	{
		case _unit_resurrect_front:
			result = object_get_markers_by_string_id(unit_index, _string_id_infection_front, &marker, 1) > 0 &&
				unit_animation_set_seat_and_state(unit_index, _string_id_combat, _string_id_thrash_front, k_unit_interpolation_time_short, 0);
			break;

		case _unit_resurrect_back:
			result = object_get_markers_by_string_id(unit_index, _string_id_infection_back, &marker, 1) > 0 &&
				unit_animation_set_seat_and_state(unit_index, _string_id_combat, _string_id_thrash_back, k_unit_interpolation_time_short, 0);
			break;
	}

#endif
	if (result)
	{
		real_vector3d desired_forward;
		real_vector3d desired_up;
		real_vector3d left;

		if (unit->object.parent_object_index == NONE)
		{
			scale_vector3d(&marker.matrix.up, -1.0f, &desired_forward);
			desired_up = object_matrix.up;
			cross_product3d(&desired_up, &desired_forward, &left);

			if (normalize3d(&left) <= 0.0f)
			{
				desired_up = *global_up3d;
				left = *global_left3d;
			}

			cross_product3d(&left, &desired_up, &desired_forward);
			object_set_position(unit_index, NULL, &desired_forward, &desired_up, NULL);
		}

		{
			real_matrix4x3 new_object_matrix;
			real_point3d new_position;
			real_quaternion new_orientation;
			long original_node_orientation_count;
			real_orientation *original_node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(unit_index, unit, &match_assert_return(THIS_FILE, 5837, unit)->object.original_node_orientations, sizeof(real_orientation), &original_node_orientation_count);
			real_quaternion object_orientation;
			real_quaternion new_object_orientation_inverse;

			match_assert(THIS_FILE, 5839, MODEL_ROOT_NODE_INDEX<original_node_orientation_count);

			matrix4x3_from_point_and_vectors(&new_object_matrix, &object_matrix.position, &desired_forward, &desired_up);
			matrix4x3_transform_point(&object_matrix, &original_node_orientations[MODEL_ROOT_NODE_INDEX].translation, &new_position);
			matrix4x3_inverse_transform_point(&new_object_matrix, &new_position, &new_position);
			matrix4x3_rotation_to_quaternion(&object_matrix, &object_orientation);
			matrix4x3_rotation_to_quaternion(&new_object_matrix, &new_object_orientation_inverse);
			quaternion_inverse(&new_object_orientation_inverse);
			quaternions_multiply(&object_orientation, &original_node_orientations[MODEL_ROOT_NODE_INDEX].rotation, &new_orientation);
			quaternions_multiply(&new_object_orientation_inverse, &new_orientation, &new_orientation);
			original_node_orientations[MODEL_ROOT_NODE_INDEX].translation = new_position;
			original_node_orientations[MODEL_ROOT_NODE_INDEX].rotation = new_orientation;
		}

		unit_action_state->resurrection_ticks = request->resurrect.thrash_ticks;

		if (unit_action_state->resurrection_ticks <= 0)
		{
			unit_action_state->resurrection_ticks = game_seconds_integer_to_ticks(2);
		}

		unit_action_state->executing_actions.set(_unit_action_resurrect, true);
	}

	return result;
}

static bool unit_action_resurrect_update(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool result = false;
	string_id mode_name;
	string_id state_name;

	unit_animation_get_seat_and_state(unit_index, &mode_name, &state_name);

	if (state_name != _string_id_thrash_front && state_name != _string_id_thrash_back)
	{
		/* something else has taken over */
	}
	else if (unit_action_state->resurrection_ticks > 0)
	{
		unit_action_state->resurrection_ticks -= 1;

		if (unit_action_state->resurrection_ticks > 0)
		{
			result = true;
		}
		else
		{
			unit_animation_set_seat_and_state(unit_index, _string_id_combat, _string_id_resurrect_front, k_unit_interpolation_time_short, 0);
		}
	}

	return result;
}

static bool unit_action_emit_ai_submit(long vehicle_index, unit_action_request const *request)
{
	unit_datum *unit = unit_get(vehicle_index);
	s_unit_action_state *action_state = unit_action_state_get(vehicle_index, unit);
	string_id seat_name;
	string_id state_name;
	bool result = false;

	match_assert(THIS_FILE, 5956, request->emit_ai.squad_index!=NONE);

	action_state->emit_ai_squad_index = request->emit_ai.squad_index;
	action_state->emit_ai_starting_location_index = request->emit_ai.starting_location_index;
	action_state->emit_ai_ticks = NONE;

	unit_animation_get_seat_and_state(vehicle_index, &seat_name, &state_name);

	if (state_name == _string_id_closing)
	{
		result = unit_action_vehicle_animation_submit(vehicle_index, _string_id_opening);
	}
	else
	{
		result = launch_emit_animation(vehicle_index, action_state);
	}

	if (result)
	{
		action_state->executing_actions.set(_unit_action_emit_ai, true);
	}

	return result;
}

static bool launch_emit_animation(long vehicle_index, s_unit_action_state *action_state)
{
	c_animation_channel const *animation_channel = NULL;
	bool result = false;

	if (unit_animation_start_action(vehicle_index, _string_id_emitting, k_unit_animation_current_weapon_config, 0.0f, &animation_channel))
	{
		real primary_key_time;

		match_assert(THIS_FILE, 5931, animation_channel);

		primary_key_time = animation_channel->get_primary_key_time();

		if (primary_key_time >= 0.0f)
		{
			action_state->emit_ai_ticks = game_seconds_to_ticks_round(primary_key_time);
		}
		else
		{
			action_state->emit_ai_ticks = game_seconds_integer_to_ticks(3);
		}

		result = true;
	}

	return result;
}

static bool unit_action_emit_ai_update(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 5990, unit)->object.animation_manager);
	string_id seat_name;
	string_id state_name;
	bool result = true;

	unit_animation_get_seat_and_state(unit_index, &seat_name, &state_name);

	if (state_name == _string_id_opening && !animation_manager->paused() && !animation_manager->get_animation_channel()->paused())
	{
		/* wait until it is open */
	}
	else if (state_name != _string_id_emitting && unit_action_state->emit_ai_ticks <= 0)
	{
		result = launch_emit_animation(unit_index, unit_action_state);
	}
	else if (unit_action_state->emit_ai_ticks > 0)
	{
		unit_action_state->emit_ai_ticks--;

		if (unit_action_state->emit_ai_ticks <= 0)
		{
			match_assert(THIS_FILE, 6015, unit_action_state->emit_ai_squad_index != NONE);

#ifndef TAG_BUILD
			if (!unit->object.damage_flags.test(_object_dead_bit))
			{
				squad_create(unit_action_state->emit_ai_squad_index, unit_action_state->emit_ai_starting_location_index, 1, true, false);
			}
#endif

			unit_action_state->emit_ai_squad_index = NONE;
			unit_action_state->emit_ai_starting_location_index = NONE;
			result = false;
		}
	}

	return result;
}

static bool unit_action_berserk_submit(long unit_index, unit_action_request const *request)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool success = false;

	unit_action_state->berserk_ticks = 0;

	if (unit_animation_set_seat_and_state(unit_index, _string_id_berserk, _string_id_berserk, k_unit_interpolation_time_medium, 0))
	{
		success = true;
	}
	else if (unit_animation_set_seat_and_state(unit_index, _string_id_combat, _string_id_berserk, k_unit_interpolation_time_medium, 0))
	{
		success = true;
	}

	if (success)
	{
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 6068, unit)->object.animation_manager);
		c_animation_channel const *animation_channel = animation_manager->get_animation_channel();
		real primary_key_time;

		match_assert(THIS_FILE, 6072, animation_channel);

		primary_key_time = animation_channel->get_primary_key_time();

		if (primary_key_time >= 0.0f)
		{
			unit_action_state->berserk_ticks = game_seconds_to_ticks_round(primary_key_time);
		}
		else
		{
			real animation_duration = animation_channel->get_animation_duration();

			unit_action_state->berserk_ticks = game_seconds_to_ticks_round(animation_duration / 3.0f);
		}
	}

	unit_action_state->executing_actions.set(_unit_action_berserk, true);

	return true;
}

static bool unit_action_berserk_update(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool result = true;

	unit_action_state->berserk_ticks--;

	if (unit_action_state->berserk_ticks <= 0)
	{
		long weapon_index = unit_get_current_primary_weapon(unit_index);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			match_assert(THIS_FILE, 6107, weapon);
			weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
			match_assert(THIS_FILE, 6109, weapon_definition);

			if (!weapon_definition->weapon.flags.test(_weapon_melee_only_bit))
			{
				/* the actors choose no weapon in the tools */
				long new_weapon_definition_index = NONE;

#ifndef TAG_BUILD
				if (unit->unit.actor_index != NONE)
				{
					new_weapon_definition_index = actor_handle_berserk_weapon_change(unit->unit.actor_index);

					if (new_weapon_definition_index != NONE)
					{
						object_placement_data placement_data;
						long new_weapon_index;

						object_placement_data_new(&placement_data, new_weapon_definition_index, unit_index, NULL);
						new_weapon_index = object_new(&placement_data);

						if (new_weapon_index != NONE)
						{
							unit_add_weapon_to_inventory(unit_index, new_weapon_index, _unit_add_weapon_swap_for_primary_weapon);
						}
						else
						{
							new_weapon_definition_index = NONE;
						}
					}
				}

#endif
				if (new_weapon_definition_index == NONE)
				{
					unit_action_request request;

					request.type = _unit_action_primary_weapon_drop;
					request.weapon_drop.dont_ready_next_weapon = true;
					result = unit_action_weapon_drop_submit(unit_index, &request);
				}
			}
		}

		result = false;
	}

	return result;
}

static bool unit_action_flurry_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;

	if (unit_animation_set_seat_and_state(unit_index, _string_id_combat, _string_id_melee_flurry, k_unit_interpolation_time_medium, 0))
	{
		result = true;
	}

	return result;
}

static bool unit_action_deploy_turret_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *action_state = unit_action_state_get(unit_index, unit);

	if (unit_animation_set_seat_and_state(unit_index, _string_id_combat, _string_id_deploy, k_unit_interpolation_time_medium, 0))
	{
		action_state->executing_actions.set(_unit_action_deploy_turret, true);
		action_state->turret_deployed = false;

		if (request->deploy_turret.alignment_valid)
		{
			real_vector2d alignment2d = *(real_vector2d const *)&request->deploy_turret.alignment;

			if (normalize2d(&alignment2d) > 0.0f)
			{
				unit_align_facing(unit_index, &alignment2d);
			}
		}

		result = true;
	}

	return result;
}

static bool unit_action_deploy_turret_update(long unit_index, long action_type)
{
	string_id state_name;
	string_id mode_name;
	bool finished = false;

	unit_animation_get_seat_and_state(unit_index, &mode_name, &state_name);

	if (state_name == _string_id_deploy)
	{
		switch (unit_animation_get_primary_key_frame_status(unit_index))
		{
			/* the original has this jump in front of the case; it is never reached */
			break;

			case _unit_animation_key_frame_status_past:
				deploy_turret(unit_index);
				finished = true;
				break;
		}
	}
	else
	{
		finished = true;
	}

	return !finished;
}

/* empty in the tools */
static void deploy_turret(long unit_index)
{
#ifndef TAG_BUILD
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *action_state = unit_action_state_get(unit_index, unit);
	long weapon_index = NONE;

	weapon_index = unit_get_current_primary_weapon(unit_index);

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		match_assert(THIS_FILE, 6201, weapon);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 6203, weapon_definition);

		if (weapon_definition->weapon.deployed_vehicle.index != NONE)
		{
			real_point3d position;
			object_marker marker;
			bool position_valid = false;
			real_vector3d forward;
			real_vector3d up;
			unit_action_request request;

			if (object_get_markers_by_string_id(weapon_index, _string_id_vehicle_root, &marker, 1) > 0)
			{
				struct collision_result collision_result;
				real_point3d collision_origin;
				real_vector3d collision_vector;

				position = marker.matrix.position;
				forward = marker.matrix.forward;
				up = marker.matrix.up;
				point_from_line3d(&position, global_up3d, 0.2f, &collision_origin);
				scale_vector3d(global_up3d, -1.0f, &collision_vector);

				if (collision_test_vector(
					FLAG(_collision_test_structure_bit) |
					FLAG(_collision_test_instanced_geometry_bit) |
					FLAG(_collision_test_objects_bit) |
					FLAG(_collision_test_ignore_nonpathfindable_objects_bit) |
					FLAG(_collision_test_front_facing_surfaces_bit),
					&collision_origin, &collision_vector, NONE, NONE, &collision_result))
				{
					position = collision_result.point;
					up = *global_up3d;
					forward.k = 0.0f;

					if (normalize3d(&forward) == 0.0f)
					{
						forward = *global_forward3d;
					}

					position_valid = true;
				}
				else
				{
					real_point3d unit_origin;

					object_get_origin(unit_index, &unit_origin);
					object_get_orientation(unit_index, &forward, &up);
					position = marker.matrix.position;
					position.z = unit_origin.z;
					position_valid = true;
				}
			}

			if (!position_valid)
			{
				real_point3d unit_origin;

				object_get_origin(weapon_index, &position);
				object_get_origin(unit_index, &unit_origin);
				object_get_orientation(unit_index, &forward, &up);
				position.z = unit_origin.z;
			}

			request.type = _unit_action_primary_weapon_drop;
			request.weapon_drop.dont_ready_next_weapon = true;

			if (unit_action_weapon_drop_submit(unit_index, &request))
			{
				object_placement_data placement_data;
				unit_datum *unit = unit_get(unit_index);
				long turret_index;

				object_placement_data_new(&placement_data, weapon_definition->weapon.deployed_vehicle.index, NONE, NULL);
				placement_data.position = position;
				placement_data.forward = forward;
				placement_data.up = up;
				turret_index = object_new(&placement_data);

				if (turret_index != NONE && unit->unit.actor_index != NONE)
				{
					unit_action_request open_request;

					open_request.type = _unit_action_open;
					open_request.vehicle_open_or_close.immediate = false;
					unit_action_open_submit(turret_index, &open_request);
					ai_handle_deployed_turret(unit->unit.actor_index, turret_index);
					object_delete(weapon_index);
				}
			}
		}
	}

	action_state->turret_deployed = true;
#endif
}

static void unit_action_deploy_turret_finished(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *action_state = unit_action_state_get(unit_index, unit);

	if (!action_state->turret_deployed)
	{
		deploy_turret(unit_index);
	}
}

static void unit_align_facing(long unit_index, real_vector2d const *alignment_vector)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->object.parent_object_index == NONE)
	{
		match_assert_valid_real_normal2d(THIS_FILE, 6399, alignment_vector);
		set_real_vector3d(&unit->object.forward, alignment_vector->i, alignment_vector->j, 0.0f);
		unit->object.up = *global_up3d;
		match_assert_valid_real_vector3d_axes2(THIS_FILE, 6403, &unit->object.forward, &unit->object.up);
	}
}

static void unit_align_facing_to_aiming(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	real_vector2d aiming_alignment = *(real_vector2d *)&unit->unit.aiming_vector;

	if (normalize2d(&aiming_alignment) > 0.0f)
	{
		unit_align_facing(unit_index, &aiming_alignment);
	}
}

static bool unit_action_set_posture(long unit_index, e_unit_posture posture_index, string_id mode_name, real_point3d const *position, real_vector3d const *alignment)
{
	return unit_action_set_posture(unit_index, posture_index, _string_id_enter, mode_name, position, alignment);
}

static bool unit_action_set_posture(long unit_index, e_unit_posture posture_index, string_id state_name, string_id mode_name, real_point3d const *position, real_vector3d const *alignment)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	match_assert(THIS_FILE, 6462, posture_index>_unit_posture_none && posture_index<k_unit_posture_count);

	result = unit_animation_set_seat_and_state(unit_index, mode_name, state_name, k_unit_interpolation_time_short, 0);

	if (!result)
	{
		result = unit_animation_set_seat_and_state(unit_index, mode_name, _string_id_idle, k_unit_interpolation_time_short, 0);
	}

	if (result)
	{
		object_stop_having_parent(unit_index);

		if (unit->object.object_identifier.get_type() != _object_type_biped)
		{
			if (unit->object.physics_flags.test(_object_connected_to_physics_bit))
			{
				object_disconnect_from_physics(unit_index);
				object_set_velocities(unit_index, global_zero_vector3d, global_zero_vector3d);
			}

			object_set_position(unit_index, position, alignment, global_up3d, NULL);
		}
		else
		{
			real_matrix4x3 object_matrix;
			real_vector3d alignment2d = *alignment;

			alignment2d.k = 0.0f;
			object_get_world_matrix(unit_index, &object_matrix);
			biped_enter_posture_physics(unit_index, position);

			if (normalize3d(&alignment2d) > 0.0f)
			{
				object_set_position(unit_index, NULL, &alignment2d, global_up3d, NULL);
			}

			{
				long original_node_orientation_count;
				real_point3d new_position;
				real_quaternion new_orientation;
				real_orientation *original_node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(unit_index, unit, &match_assert_return(THIS_FILE, 6513, unit)->object.original_node_orientations, sizeof(real_orientation), &original_node_orientation_count);
				real_matrix4x3 new_object_matrix;
				real_quaternion object_orientation;
				real_quaternion new_object_orientation_inverse;

				match_assert(THIS_FILE, 6516, MODEL_ROOT_NODE_INDEX<original_node_orientation_count);

				matrix4x3_from_point_and_vectors(&new_object_matrix, position, alignment, global_up3d);
				matrix4x3_transform_point(&object_matrix, &original_node_orientations[MODEL_ROOT_NODE_INDEX].translation, &new_position);
				matrix4x3_inverse_transform_point(&new_object_matrix, &new_position, &new_position);
				matrix4x3_rotation_to_quaternion(&object_matrix, &object_orientation);
				matrix4x3_rotation_to_quaternion(&new_object_matrix, &new_object_orientation_inverse);
				quaternion_inverse(&new_object_orientation_inverse);
				quaternions_multiply(&object_orientation, &original_node_orientations[MODEL_ROOT_NODE_INDEX].rotation, &new_orientation);
				quaternions_multiply(&new_object_orientation_inverse, &new_orientation, &new_orientation);
				original_node_orientations[MODEL_ROOT_NODE_INDEX].translation = new_position;
				original_node_orientations[MODEL_ROOT_NODE_INDEX].rotation = new_orientation;
			}
		}

		unit_action_state->posture = posture_index;
	}

	return result;
}

static bool unit_action_fix_pill(long unit_index, string_id mode_name, string_id state_name)
{
	real_point3d default_root_node_translation;
	real_matrix4x3 default_root_node_inverse_matrix;
	real_quaternion default_root_node_rotation;
	render_model_node *root_node;
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 6563, unit->object.parent_object_index == NONE);

	{
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		match_assert(THIS_FILE, 6569, unit_definition);
		render_model_definition *render_model = model_get_render_model(unit_definition->object.model.index);

		root_node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, MODEL_ROOT_NODE_INDEX, render_model_node);
		match_assert(THIS_FILE, 6573, root_node);
		default_root_node_inverse_matrix = root_node->default_inverse_matrix;
		default_root_node_translation = root_node->default_translation;
		default_root_node_rotation = root_node->default_rotation;

		{
			real_point3d new_position;
			real_matrix4x3 *root_node_matrix = object_get_node_matrix(unit_index, MODEL_ROOT_NODE_INDEX);
			new_position = root_node_matrix->position;
			real_matrix4x3 matrix;
			real_vector3d forward_vector;

			new_position.z -= default_root_node_translation.z;
			matrix4x3_multiply(root_node_matrix, &default_root_node_inverse_matrix, &matrix);
			forward_vector = matrix.forward;
			forward_vector.k = 0.0f;

			if (normalize3d(&forward_vector) == 0.0f)
			{
				forward_vector = *global_forward3d;
			}

			object_set_position(unit_index, &new_position, &forward_vector, global_up3d, NULL);
		}

		if (mode_name != _string_id_invalid && state_name != _string_id_invalid)
		{
			unit_animation_set_seat_and_state(unit_index, mode_name, state_name, 0.0f, FLAG(_allow_default_state_bit));
		}

		{
			long original_node_orientation_count;
			real_orientation *original_node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(unit_index, unit, &match_assert_return(THIS_FILE, 6610, unit)->object.original_node_orientations, sizeof(real_orientation), &original_node_orientation_count);

			match_assert(THIS_FILE, 6612, MODEL_ROOT_NODE_INDEX<original_node_orientation_count);

			original_node_orientations[MODEL_ROOT_NODE_INDEX].translation = default_root_node_translation;
			original_node_orientations[MODEL_ROOT_NODE_INDEX].rotation = default_root_node_rotation;
		}

		object_compute_node_matrices(unit_index);
	}

	return true;
}

void unit_handle_message_from_weapon(long user_index, long weapon_index, e_unit_messages unit_message, long weapon_slot)
{
	long unit_index = player_get_unit_index_from_user_index(user_index);

	if (unit_index != NONE)
	{
		switch (unit_message)
		{
			case _unit_message_weapon_overheating:
				unit_action_submit(unit_index, weapon_slot ? _unit_action_secondary_weapon_overheat_enter : _unit_action_primary_weapon_overheat_enter);
				break;

			case _unit_message_weapon_overheated_exit:
				unit_action_submit(unit_index, weapon_slot ? _unit_action_secondary_weapon_overheat_exit : _unit_action_primary_weapon_overheat_exit);
				break;

			case _unit_message_weapon_primary_fire:
			case _unit_message_weapon_secondary_fire:
			case _unit_message_weapon_primary_misfire:
			case _unit_message_weapon_secondary_misfire:
			{
				unit_datum *unit = unit_get(unit_index);

				if (weapon_slot == _unit_weapon_set_primary)
				{
					unit->unit.primary_fire_timer = game_seconds_to_ticks_round(k_fire_timer_length);
				}
				else
				{
					unit->unit.secondary_fire_timer = game_seconds_to_ticks_round(k_fire_timer_length);
				}
				break;
			}
		}
	}
#ifndef TAG_BUILD

	first_person_weapon_handle_message(user_index, weapon_index, unit_message, weapon_slot);
#endif
}

static void unit_action_send_message_to_first_person(long unit_index, e_unit_messages unit_message)
{
	/* the tools have no first person weapons that take the message */
#ifndef TAG_BUILD
	long user_index = user_index_from_unit_index(unit_index);
#endif
	long weapon_slot;
#ifndef TAG_BUILD
	long weapon_index;
#endif

	switch (unit_message)
	{
		case _unit_message_put_away_secondary:
		case _unit_message_ready_secondary:
		case _unit_message_unready_secondary:
			weapon_slot = _unit_weapon_set_secondary;
			break;

		default:
			weapon_slot = _unit_weapon_set_primary;
			break;
	}
#ifndef TAG_BUILD

	weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_slot]);
	first_person_weapon_handle_message(user_index, weapon_index, unit_message, weapon_slot);
#endif
}

bool unit_weapon_in_overheated_loop(long unit_index, long weapon_slot)
{
	bool overheated = false;
	long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_slot]);

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);

		overheated = weapon->weapon.flags.test(_weapon_overheated_bit) && !weapon->weapon.flags.test(_weapon_overheated_exit_bit);
	}

	return overheated;
}
