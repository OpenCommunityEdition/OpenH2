/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "cseries/sort.h" /* only for the number of its declarations: it decides the registers in some functions */
#endif
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "animations/animation_constants.h"
#include "animations/animation_interpolation.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "data_mining/data_mining.h"
#include "devices/device_machines.h"
#include "effects/effects.h"
#include "effects/material_effects.h"
#include "effects/player_effects.h"
#include "game/aim_assist.h"
#include "game/campaign.h"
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
#include "items/equipment.h"
#include "items/item_definitions.h"
#include "items/items.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_models.h"
#include "networking/network_event.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/damage_reporting.h"
#include "objects/lights.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_usage.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "physics/havok_constants.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_object_constants.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "test/web_functions.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/emotion_animation.h"
#include "units/lipsync_animation.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/unit_internal.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "..\\units\\units.cpp"

static real const k_fire_timer_length = 0.3f;
static real const k_unit_dead_garbage_time = 10.0f;
static real const k_maximum_tossed_item_speed = 4.0f;
static real const k_melee_suppression_time = 0.5f;
static real const k_active_camo_frequency_modulator = 0.0f;
static real const k_active_camo_frequency_modulator_bias = 0.25f;

/* In the order of the player information of the game globals. */
enum
{
	_active_camouflage_sound_on = 0,
	_active_camouflage_sound_off,
	_active_camouflage_sound_error,
	_active_camouflage_sound_ready,
	_active_camouflage_sound_flashlight_on,
	_active_camouflage_sound_flashlight_off,
	_active_camouflage_sound_ice_cream,
	k_number_of_active_camouflage_sounds
};

enum
{
	k_unit_vehicle_enter_animation_count = 5
};

enum
{
	k_maximum_seats_per_unit = 64
};

/* unit_update_driver_and_gunner first looks for those who sit in a seat, then for those who are boarding one. */
enum
{
	_control_pass_seated = 0,
	_control_pass_boarding,
	k_control_pass_count
};

/* The melee attack of a player tests a grid of vectors, this many to each side of the center. */
#define PLAYER_MELEE_VECTORS_PER_SIDE 2

#define MAXIMUM_RUN_BLINDLY_ANGLE (45.0f * k_degrees_to_radians)
#define MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY (360.0f * k_degrees_to_radians)
#define MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION (MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY / 10.0f)
#define RUN_BLINDLY_BOUNDS_FRACTION 0.3f

/* Kills that are further apart than this, in seconds, do not belong to the same spree. */
#define MAXIMUM_KILLING_SPREE_INTERVAL 4.0f

/* Damage that accelerates at least this much throws the dead through the air. */
#define MINIMUM_FLYING_DEATH_ACCELERATION 10.0f

/* What damage leaves of an active camouflage that is still switched on. */
#define MINIMUM_ACTIVE_CAMOUFLAGE 0.05f

/* ---------- macros */

/* the control flags from the trigger of the primary weapon up */
#define k_unit_control_weapon_flags ((FLAG_64(k_unit_control_flags_count) - 1) & ~(FLAG_64(_unit_control_primary_weapon_primary_trigger_bit) - 1))

#undef TEST_FLAG
#define TEST_FLAG(flags, bit) ((flags).test(bit))

/* ---------- types */

struct euler_axis_plan;
struct starting_weapon_info;

struct euler_axis_plan
{
	bool stopped;
	real initial_p;
	real initial_v;
	real accel_a;
	real accel_t;
	real coast_t;
	real decel_a;
	real decel_t;
};

/* ---------- prototypes */

static bool unit_vectors_are_valid(long unit_index);
static short unit_arbiter_active_camouflage_duration(void);
static bool unit_update_control(long unit_index);
static void unit_update_vision_mode(long unit_index);
static void unit_arbiter_set_active_camouflage(long unit_index, bool active);
static void unit_arbiter_active_camouflage_play_sound(long unit_index, short sound_index);
static bool unit_update_weapons(long unit_index);
static void unit_correct_dual_wield_state(long unit_index);
static bool unit_update_seats(long unit_index);
static bool unit_update_aiming(long unit_index);
static bool unit_should_clip_to_aiming_bounds(long unit_index);
static bool unit_in_third_person_seat(long unit_index);
static bool unit_update_damage(long unit_index);
static void unit_update_active_camouflage(long unit_index);
static void unit_update_team_index(long unit_index);
static void unit_euler_axis_buildplan(real current_location, real current_velocity, real velocity_limit, real acceleration_limit, euler_axis_plan *plan);
static void unit_euler_axis_couple(euler_axis_plan *plan1, euler_axis_plan *plan2, real velocity_limit, real acceleration_limit);
static bool unit_euler_axis_doplan(euler_axis_plan *plan, real delta_t, real current_location, real *out_location, real current_velocity, real *out_velocity);
static void unit_consider_nearby_seats(long unit_index, long parent_unit_index, long *best_unit_index, short *best_seat_index, short *best_seat_type, real *best_seat_distance, bool *best_seat_driver);
static bool unit_test_seat_entrance_markers(long unit_index, long parent_unit_index, short seat_index);
static bool unit_can_use_seat_entry_marker(long unit_index, long parent_unit_index, short seat_index, real_point3d const *entry_marker_position, real_vector3d const *entry_marker_forward);
static bool unit_seat_is_being_boarded(long unit_index, short destination_seat_index);
static bool unit_apply_ping(long unit_index, long ping_type, short body_part, real_vector3d const *damage_vector);
static long unit_compute_ping_type(long unit_index, bool died, bool died_flying, bool died_airborne, bool ignore_hard_pings, bool force_hard_pings, real shield_damage, real body_damage);
static void unit_died(long unit_index, long death_acceleration_node_index, real_vector3d const *death_acceleration, bool created_dead, bool about_to_be_destroyed);
static bool units_debug_can_select_unit(long unit_index);
static void unit_add_initial_weapons(long unit_index);
static long unit_create_starting_weapon(long unit_index, starting_weapon_info const *weapon_info, bool infinite_supply);
static void unit_delete_all_weapons_internal(long unit_index);
static short unit_first_free_weapon_index(long unit_index);
static void unit_seat_acceleration_update(long unit_index);
static void unit_update_illumination(long unit_index);
static long unit_get_weapon(unit_datum *unit, short inventory_index);
static void unit_take_item(long unit_index, long item_index);
static void unit_drop_item(long unit_index, long item_index, e_unit_drop_type drop_type);
static void unit_inventory_set_weapon_index(long unit_index, short inventory_index, long weapon_index, e_unit_drop_type drop_type);
static void unit_drop_grenades(long unit_index);
static void unit_drop_all_hidden_inventory_weapons(long unit_index);
static void unit_melee_sound(long unit_index, long damage_definition_index, c_global_material_type material_type, real_point3d const *position, real_vector3d const *normal);
static void unit_align_facing(long unit_index, real_vector2d const *alignment_vector);
static void unit_flame_to_death(long unit_index);
static void unit_running_blind(long unit_index, real_vector3d *run_vector);
static void unit_update_predicted_vehicle(long unit_index);
static void unit_update_predicted_controller(long unit_index);
static bool unit_get_acceleration_origin_and_data(long unit_index, real_matrix4x3 *origin, unit_seat_acceleration *acceleration_data);

/* ---------- globals */

bool debug_objects_unit_camera = false;
bool debug_objects_unit_acceleration = false;
bool debug_objects_unit_emotion = false;
bool debug_objects_unit_lipsync_verbose = false;
bool debug_objects_unit_lipsync = false;
bool debug_objects_unit_state = false;
bool debug_objects_unit_firing = false;
bool debug_objects_unit_mouth_apeture = false;
bool debug_objects_unit_seats = false;
bool debug_objects_unit_vectors = false;
bool debug_boarding_force_enemy = false;
bool debug_player_melee_attack = false;
bool debug_damage_taken = false;
bool debug_unit_illumination = false;
bool debug_unit_animations = false;
bool debug_unit_all_animations = false;
real debug_unit_active_camo_frequency_modulator = k_active_camo_frequency_modulator;
real debug_unit_active_camo_frequency_modulator_bias = k_active_camo_frequency_modulator_bias;

static string_id unit_vehicle_enter_animation_names[k_unit_vehicle_enter_animation_count] =
{
	_string_id_enter,
	_string_id_enter_a,
	_string_id_enter_b,
	_string_id_enter_c,
	_string_id_enter_d
};

static profile_section unit_fix_position_section = { "unit_fix_position", NONE, true };
static profile_section unit_update_section = { "unit_update", NONE, true };

static profile_section unit_damage_aftermath = { "unit_damage_aftermath", NONE, true };

static profile_section profile_section_unit_died = { "unit_died", NONE, true };
static profile_section profile_section_unit_detach_from_parent = { "unit_detach_from_parent", NONE, true };

/* ---------- code */

#ifdef DEBUG
void unit_verify_vectors(long unit_index, char const *debugstring)
{
	if (!unit_vectors_are_valid(unit_index))
	{
		unit_datum *unit = unit_get(unit_index);

		error(_error_silent, "**** unit_verify_vectors: problems with %s at location %s", object_describe(unit_index), debugstring);
		error(_error_silent, "  object: pos %f %f %f, fwd %f %f %f, up %f %f %f",
			unit->object.relative_position.x, unit->object.relative_position.y, unit->object.relative_position.z,
			unit->object.forward.i, unit->object.forward.j, unit->object.forward.k,
			unit->object.up.i, unit->object.up.j, unit->object.up.k);
		error(_error_silent, "  desired facing %f %f %f, aiming %f %f %f, looking %f %f %f",
			unit->unit.desired_facing_vector.i, unit->unit.desired_facing_vector.j, unit->unit.desired_facing_vector.k,
			unit->unit.desired_aiming_vector.i, unit->unit.desired_aiming_vector.j, unit->unit.desired_aiming_vector.k,
			unit->unit.desired_looking_vector.i, unit->unit.desired_looking_vector.j, unit->unit.desired_looking_vector.k);
		error(_error_silent, "  aiming vector %f %f %f velocity %f %f %f",
			unit->unit.aiming_vector.i, unit->unit.aiming_vector.j, unit->unit.aiming_vector.k,
			unit->unit.aiming_velocity.i, unit->unit.aiming_velocity.j, unit->unit.aiming_velocity.k);
		error(_error_silent, "  looking vector %f %f %f velocity %f %f %f",
			unit->unit.looking_vector.i, unit->unit.looking_vector.j, unit->unit.looking_vector.k,
			unit->unit.looking_velocity.i, unit->unit.looking_velocity.j, unit->unit.looking_velocity.k);
		error(_error_silent, "  warning, hex dump follows...");
		error(_error_silent, "  object: pos %08X %08X %08X, fwd %08X %08X %08X, up %08X %08X %08X",
			*(long *)&unit->object.relative_position.x, *(long *)&unit->object.relative_position.y, *(long *)&unit->object.relative_position.z,
			*(long *)&unit->object.forward.i, *(long *)&unit->object.forward.j, *(long *)&unit->object.forward.k,
			*(long *)&unit->object.up.i, *(long *)&unit->object.up.j, *(long *)&unit->object.up.k);
		error(_error_silent, "  desired facing %08X %08X %08X, aiming %08X %08X %08X, looking %08X %08X %08X",
			*(long *)&unit->unit.desired_facing_vector.i, *(long *)&unit->unit.desired_facing_vector.j, *(long *)&unit->unit.desired_facing_vector.k,
			*(long *)&unit->unit.desired_aiming_vector.i, *(long *)&unit->unit.desired_aiming_vector.j, *(long *)&unit->unit.desired_aiming_vector.k,
			*(long *)&unit->unit.desired_looking_vector.i, *(long *)&unit->unit.desired_looking_vector.j, *(long *)&unit->unit.desired_looking_vector.k);
		error(_error_silent, "  aiming vector %08X %08X %08X velocity %08X %08X %08X",
			*(long *)&unit->unit.aiming_vector.i, *(long *)&unit->unit.aiming_vector.j, *(long *)&unit->unit.aiming_vector.k,
			*(long *)&unit->unit.aiming_velocity.i, *(long *)&unit->unit.aiming_velocity.j, *(long *)&unit->unit.aiming_velocity.k);
		error(_error_silent, "  looking vector %08X %08X %08X velocity %08X %08X %08X",
			*(long *)&unit->unit.looking_vector.i, *(long *)&unit->unit.looking_vector.j, *(long *)&unit->unit.looking_vector.k,
			*(long *)&unit->unit.looking_velocity.i, *(long *)&unit->unit.looking_velocity.j, *(long *)&unit->unit.looking_velocity.k);

		match_vassert(THIS_FILE, 645, unit_vectors_are_valid(unit_index), "unit_verify_vectors FAILURE, see above for details");
	}
}
#endif

static bool unit_vectors_are_valid(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool valid = true;

	valid = valid && valid_real_normal3d(&unit->unit.desired_facing_vector);
	valid = valid && valid_real_normal3d(&unit->unit.desired_aiming_vector);
	valid = valid && valid_real_normal3d(&unit->unit.desired_looking_vector);
	valid = valid && valid_real_vector3d_axes2(&unit->object.forward, &unit->object.up);
	valid = valid && valid_real_normal3d(&unit->unit.aiming_vector);
	valid = valid && valid_real_normal3d(&unit->unit.looking_vector);

	return valid;
}

bool unit_can_access_object(long unit_index, long object_index)
{
	collision_result collision;
	real_point3d object_position;
	real_point3d unit_camera_position;
	bool collision_found;

	object_get_origin(object_index, &object_position);
	unit_get_camera_position(unit_index, &unit_camera_position);

	collision_log_begin_user(THIS_FILE, 931, _collision_user_units);
	collision_found = collision_test_line(_collision_test_for_unit_access_obstruction_flags, &unit_camera_position, &object_position, object_get_ultimate_parent(unit_index), object_index, &collision);
	collision_log_end_user(THIS_FILE, 990);

	return !collision_found;
}

static short unit_arbiter_active_camouflage_duration(void)
{
	real scale = 1.0f;

	switch (game_difficulty_level_get())
	{
	case _campaign_difficulty_level_hard:
		scale = 0.75f;
		break;
	case _campaign_difficulty_level_impossible:
		scale = 0.5f;
		break;
	}

	return (short)game_seconds_to_ticks_round(scale * 8.0f);
}

real unit_arbiter_active_camouflage_meter(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	switch (unit->unit.arbiter_active_camouflage_state)
	{
	case _arbiter_active_camouflage_active:
		return 1.0f - (real)unit->unit.arbiter_active_camouflage_timer / unit_arbiter_active_camouflage_duration();
	case _arbiter_active_camouflage_recharging:
		return (real)unit->unit.arbiter_active_camouflage_timer / game_seconds_to_ticks_round(10.0f);
	}

	return 0.0f;
}

static void unit_arbiter_active_camouflage_play_sound(long unit_index, short sound_index)
{
	match_assert(THIS_FILE, 1411, sound_index>=0 && sound_index<k_number_of_active_camouflage_sounds);

	s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);
	match_assert(THIS_FILE, 1414, player_information);
	long sound_definition_index = (&player_information->active_camouflage_on_sound)[sound_index].index;

	if (sound_definition_index != NONE)
	{
		c_game_sound_impulse_parameters(sound_definition_index, 1.0f).submit_unattached_object_sound(unit_index, _string_id_head);
	}
}

bool unit_post_update(long unit_index, unit_animation_control_data const *control_data)
{
	bool awake = false;

	awake |= unit_action_update(unit_index);
	awake |= unit_animation_update(unit_index, control_data);

	return awake;
}

void unit_control(long unit_index, unit_control_data const *control_data)
{
	unit_datum *unit = unit_get(unit_index);

	unit_control_verify(control_data);

	unit->unit.throttle = control_data->throttle;
	unit->unit.primary_trigger = control_data->primary_trigger;
	unit->unit.secondary_trigger = control_data->secondary_trigger;
	unit->unit.aiming_speed = (char)control_data->aiming_speed;
	if (control_data->weapon_set.set_identifier == unit->unit.desired_weapon_set.set_identifier)
	{
		unit->unit.desired_weapon_set = control_data->weapon_set;
	}
	if (control_data->grenade_index != NONE)
	{
		unit->unit.desired_grenade_index = (char)control_data->grenade_index;
	}
	unit->unit.desired_zoom_level = (char)control_data->zoom_level;
	unit->unit.control_flags = control_data->control_flags;
	unit->unit.desired_looking_vector = control_data->looking_vector;
	unit->unit.desired_aiming_vector = control_data->aiming_vector;
	unit->unit.desired_facing_vector = control_data->facing_vector;
	unit->unit.desired_animation_seat = (string_id)control_data->animation_seat;
	unit->unit.gaze_position = control_data->gaze_position;
	csmemcpy(&unit->unit.aim_assist_data, control_data->aim_assist_data, sizeof(unit->unit.aim_assist_data));

	unit_verify_vectors(unit_index, "unit-control");
}

void unit_control_clear(unit_control_data *data)
{
	csmemset(data, 0, sizeof(unit_control_data));
	data->animation_seat = _string_id_combat;
	data->aiming_speed = _unit_aiming_speed_alert;
	data->weapon_set.set_identifier = NONE;
	data->weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
	data->weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
	data->grenade_index = NONE;
	data->zoom_level = NONE;
	data->facing_vector = *global_forward3d;
	data->aiming_vector = *global_forward3d;
	data->looking_vector = *global_forward3d;
	aim_assist_targeting_clear((s_aim_assist_targeting_result *)data->aim_assist_data);
	unit_control_verify(data);
}

#ifdef DEBUG
void unit_control_verify(unit_control_data const *control_data)
{
	match_assert(THIS_FILE, 2438, control_data);
	match_assert(THIS_FILE, 2439, control_data->throttle.i>=-1.0f && control_data->throttle.i<=+1.0f);
	match_assert(THIS_FILE, 2440, control_data->throttle.j>=-1.0f && control_data->throttle.j<=+1.0f);
	match_assert(THIS_FILE, 2441, control_data->throttle.k>=-1.0f && control_data->throttle.k<=+1.0f);
	match_assert(THIS_FILE, 2442, control_data->aiming_speed>=0 && control_data->aiming_speed<k_unit_aiming_speeds_count);
	match_assert(THIS_FILE, 2443, VALID_BITS(control_data->control_flags, k_unit_control_flags_count));
	match_assert_valid_real_normal3d(THIS_FILE, 2444, &control_data->facing_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 2445, &control_data->aiming_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 2446, &control_data->looking_vector);
	match_assert_valid_real_point3d(THIS_FILE, 2447, &control_data->gaze_position);
	match_assert(THIS_FILE, 2448, control_data->weapon_set.weapon_indices[_unit_weapon_set_primary]==NONE || (control_data->weapon_set.weapon_indices[_unit_weapon_set_primary]>=0 && control_data->weapon_set.weapon_indices[_unit_weapon_set_primary]<k_maximum_weapons_per_unit));
	match_assert(THIS_FILE, 2449, control_data->weapon_set.weapon_indices[_unit_weapon_set_secondary]==NONE || (control_data->weapon_set.weapon_indices[_unit_weapon_set_secondary]>=0 && control_data->weapon_set.weapon_indices[_unit_weapon_set_secondary]<k_maximum_weapons_per_unit));
	match_assert(THIS_FILE, 2450, control_data->weapon_set.weapon_indices[_unit_weapon_set_primary]==NONE || (control_data->weapon_set.weapon_indices[_unit_weapon_set_primary]!=control_data->weapon_set.weapon_indices[_unit_weapon_set_secondary]));
	match_assert(THIS_FILE, 2451, control_data->grenade_index==NONE || (control_data->grenade_index>=0 && control_data->grenade_index<k_unit_grenade_types_count));
	match_assert(THIS_FILE, 2452, control_data->zoom_level==NONE || (control_data->zoom_level>=0));
	match_assert_valid_real(THIS_FILE, 2453, control_data->primary_trigger);
	match_assert_valid_real(THIS_FILE, 2454, control_data->secondary_trigger);
	match_assert(THIS_FILE, 2455, aim_assist_targeting_valid((const s_aim_assist_targeting_result *) control_data->aim_assist_data));
}
#endif

void unit_persistent_control(long unit_index, long persistent_control_timer, unsigned __int64 persistent_control_flags)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 2468, VALID_BITS(persistent_control_flags, k_unit_control_flags_count));

	unit->unit.persistent_control_timer = persistent_control_timer;
	unit->unit.persistent_control_flags = persistent_control_flags;
}

bool unit_is_in_entering_state(long unit_index)
{
	bool result = false;
	unit_datum const *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2521, unit)->object.animation_manager);
	string_id current_state = animation_manager->get_state_name();

	for (long enter_index = 0; !result && enter_index < k_unit_vehicle_enter_animation_count; enter_index++)
	{
		if (unit_vehicle_enter_animation_names[enter_index] == current_state)
		{
			result = true;
		}
	}

	return result;
}

bool unit_is_in_seat_transition(long unit_index)
{
	bool result = unit_is_in_entering_state(unit_index);

	if (!result)
	{
		unit_datum const *unit = unit_get(unit_index);
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2542, unit)->object.animation_manager);
		string_id current_state = animation_manager->get_state_name();

		if (current_state == _string_id_ejection
			|| current_state == _string_id_exit
			|| current_state == _string_id_board)
		{
			result = true;
		}
	}

	return result;
}

long unit_get_ultimate_weapon_control_unit_index(long unit_index)
{
	long weapon_control_unit_index = NONE;
	unit_datum *unit = NULL;

	match_assert(THIS_FILE, 2562, unit_index != NONE);

	unit = unit_get(unit_index);
	while (unit->unit.weapon_control_unit_index != NONE)
	{
		weapon_control_unit_index = unit->unit.weapon_control_unit_index;
		unit = unit_get(unit->unit.weapon_control_unit_index);
	}

	return weapon_control_unit_index;
}

long unit_get_ultimate_motion_control_unit_index(long unit_index)
{
	long motion_control_unit_index = NONE;
	unit_datum *unit = NULL;

	match_assert(THIS_FILE, 2581, unit_index != NONE);

	unit = unit_get(unit_index);
	/* The original tests the unit that controls the weapon here. */
	while (unit->unit.weapon_control_unit_index != NONE)
	{
		motion_control_unit_index = unit->unit.motion_control_unit_index;
		unit = unit_get(unit->unit.motion_control_unit_index);
	}

	return motion_control_unit_index;
}

void unit_euler_axis_buildplan(
	real current_location,
	real current_velocity,
	real velocity_limit,
	real acceleration_limit,
	euler_axis_plan *plan)
{
#ifdef DEBUG
	plan->accel_a = REAL_MAX;
	plan->accel_t = REAL_MAX;
	plan->coast_t = REAL_MAX;
	plan->decel_a = REAL_MAX;
	plan->decel_t = REAL_MAX;
#endif
	plan->initial_p = current_location;
	plan->initial_v = current_velocity;
	plan->stopped = fabs(plan->initial_p) < 0.001f && fabs(plan->initial_v) < 0.001f;

	if (plan->stopped)
	{
		plan->accel_a = 0.0f;
		plan->accel_t = 0.0f;
		plan->coast_t = 0.0f;
		plan->decel_a = 0.0f;
		plan->decel_t = 0.0f;
	}
	else
	{
		real stop_t = fabs(plan->initial_v) / acceleration_limit;
		bool stop_by_accelerating = plan->initial_v > 0.0f;

		if ((stop_t / 2.0f) * plan->initial_v / 2.0f + plan->initial_p < 0.0f)
		{
			/* a place for a breakpoint */
			if (fabs(current_location - 0.0) < 0.001f && fabs(current_velocity + 0.063256) < _real_epsilon)
			{
			}

			unit_euler_axis_buildplan(-current_location, -current_velocity, velocity_limit, acceleration_limit, plan);
			plan->initial_p *= -1.0f;
			plan->initial_v *= -1.0f;
			plan->accel_a *= -1.0f;
			plan->decel_a *= -1.0f;
		}
		else
		{
			real estimated_p = (plan->initial_v / 2.0f) * stop_t + plan->initial_p;

			if (estimated_p < 0.0f)
			{
				match_assert(THIS_FILE, 2807, plan->initial_p > -1e-03f);
				match_assert(THIS_FILE, 2808, plan->initial_v < 0);

				plan->accel_a = 0.0f;
				plan->accel_t = 0.0f;
				plan->decel_a = plan->initial_v * plan->initial_v / (2.0f * plan->initial_p);
				plan->decel_t = -plan->initial_v / plan->decel_a;
				plan->coast_t = 0.0f;
			}
			else
			{
				real t;
				real allowed_t;
				real actual_t;

				if (stop_by_accelerating)
				{
					t = square_root(estimated_p / acceleration_limit);
				}
				else
				{
					real a = -acceleration_limit;
					real b = 2.0f * plan->initial_v;
					real c = estimated_p;
					real disc = b * b - 4.0f * a * c;
					real t0;
					real t1;

					match_assert(THIS_FILE, 2859, disc >= 0);

					t0 = (-b - square_root(disc)) / (2.0f * a);
					t1 = (-b + square_root(disc)) / (2.0f * a);

					if (t0 >= 0.0f && (t1 < 0.0f || t0 < t1))
					{
						t = t0;
					}
					else
					{
						t = MAX(0.0f, t1);
					}
				}

				match_assert(THIS_FILE, 2874, t >= 0);

				if (velocity_limit > 0.0f)
				{
					if (stop_by_accelerating)
					{
						allowed_t = velocity_limit / acceleration_limit;
					}
					else
					{
						allowed_t = (velocity_limit + plan->initial_v) / acceleration_limit;
					}

					allowed_t = MAX(0.0f, allowed_t);
					actual_t = MIN(t, allowed_t);
				}
				else
				{
					allowed_t = actual_t = t;
				}

				plan->accel_a = -acceleration_limit;
				plan->decel_a = acceleration_limit;

				if (stop_by_accelerating)
				{
					plan->accel_t = actual_t + stop_t;
					plan->decel_t = actual_t;
				}
				else
				{
					plan->accel_t = actual_t;
					plan->decel_t = actual_t + stop_t;
				}

				if (actual_t < t)
				{
					real coasting_vel = plan->accel_a * plan->accel_t + plan->initial_v;
					real extra_d = coasting_vel * 2.0f * (t - actual_t) - (t - actual_t) * acceleration_limit * (t - actual_t);

					match_assert(THIS_FILE, 2959, coasting_vel < 0);
					plan->coast_t = extra_d / coasting_vel;
					match_assert(THIS_FILE, 2961, plan->coast_t >= 0);
					match_assert(THIS_FILE, 2962, plan->coast_t + actual_t >= t);
				}
				else
				{
					plan->coast_t = 0.0f;
				}
			}
		}

		match_assert(THIS_FILE, 2971, REAL_MAX != plan->accel_a);
		match_assert(THIS_FILE, 2972, REAL_MAX != plan->accel_t);
		match_assert(THIS_FILE, 2973, REAL_MAX != plan->coast_t);
		match_assert(THIS_FILE, 2974, REAL_MAX != plan->decel_a);
		match_assert(THIS_FILE, 2975, REAL_MAX != plan->decel_t);
	}
}

void unit_euler_axis_couple(
	euler_axis_plan *plan1,
	euler_axis_plan *plan2,
	real velocity_limit,
	real acceleration_limit)
{
	euler_axis_plan *adjust_plan = NULL;
	real t_extension;

	if (!plan1->stopped && !plan2->stopped)
	{
		real complete_t1 = plan1->accel_t + plan1->coast_t + plan1->decel_t;
		real complete_t2 = plan2->accel_t + plan2->coast_t + plan2->decel_t;

		if (plan1->accel_t > 0.0f && complete_t1 < complete_t2)
		{
			adjust_plan = plan1;
			t_extension = complete_t2 - complete_t1;
		}
		else if (plan2->accel_t > 0.0f && complete_t2 < complete_t1)
		{
			adjust_plan = plan2;
			t_extension = complete_t1 - complete_t2;
		}
	}

	if (adjust_plan)
	{
		real a;
		real b;
		real c;
		real disc;
		real t_chop;

		match_assert(THIS_FILE, 3052, t_extension > 0);

		a = acceleration_limit;
		b = (adjust_plan->coast_t + t_extension) * acceleration_limit;
		c = -t_extension * fabs(adjust_plan->accel_a * adjust_plan->accel_t + adjust_plan->initial_v);
		disc = b * b - 4.0f * a * c;
		match_assert(THIS_FILE, 3074, disc >= 0);

		t_chop = (-b + square_root(disc)) / (2.0f * a);
		t_chop = MIN(t_chop, MIN(adjust_plan->accel_t, adjust_plan->decel_t));
		if (t_chop > 0.0f)
		{
			real new_coasting_vel = (adjust_plan->accel_t - t_chop) * adjust_plan->accel_a + adjust_plan->initial_v;

			if (fabs(new_coasting_vel) < _real_epsilon)
			{
				adjust_plan->stopped = true;
				adjust_plan->accel_t = 0.0f;
				adjust_plan->decel_t = 0.0f;
				adjust_plan->coast_t = 0.0f;
			}
			else
			{
				real dist_before = 2.0f * new_coasting_vel * t_chop + adjust_plan->accel_a * t_chop * t_chop;
				real new_coast_time = dist_before / new_coasting_vel;

				adjust_plan->accel_t -= t_chop;
				adjust_plan->decel_t -= t_chop;
				adjust_plan->coast_t = new_coast_time;
				match_assert(THIS_FILE, 3106, (adjust_plan->accel_t >= 0) && (adjust_plan->decel_t >= 0));
			}
		}
	}
}

bool unit_euler_axis_doplan(
	euler_axis_plan *plan,
	real delta_t,
	real current_location,
	real *out_location,
	real current_velocity,
	real *out_velocity)
{
	bool stopped = plan->stopped;
	real cur_location = current_location;
	real cur_velocity = current_velocity;

	if (!stopped)
	{
		real cur_t = delta_t;
		real t;

		if (cur_t > 0.0f && plan->accel_t > 0.0f)
		{
			t = MIN(cur_t, plan->accel_t);
			cur_location = cur_velocity * t + plan->accel_a * t * t / 2.0f + cur_location;
			cur_velocity = plan->accel_a * t + cur_velocity;
			cur_t -= t;
		}

		if (cur_t > 0.0f && plan->coast_t > 0.0f)
		{
			t = MIN(cur_t, plan->coast_t);
			cur_location = cur_velocity * t + cur_location;
			cur_t -= t;
		}

		if (cur_t > 0.0f && plan->decel_t > 0.0f)
		{
			t = MIN(cur_t, plan->decel_t);
			cur_location = cur_velocity * t + plan->decel_a * t * t / 2.0f + cur_location;
			cur_velocity = plan->decel_a * t + cur_velocity;
			cur_t -= t;
		}

		if (cur_t > 0.0f)
		{
			stopped = true;
		}
	}

	*out_location = cur_location;
	*out_velocity = cur_velocity;

	return stopped;
}

void unit_euler_aiming_update(
	real_matrix4x3 const *orientation,
	real_vector3d *aiming_vector,
	real_vector3d const *desired_aiming_vector,
	real dt,
	real_vector3d *aiming_velocity,
	real_rectangle2d const *aiming_bounds,
	real angular_velocity_limit,
	real angular_acceleration_limit)
{
	bool hit_target;
	bool circular_yaw;
	real current_velocity_magnitude;
	real_vector3d achievable_desired_aiming_vector;
	real_vector3d relative_aiming_vector;
	real_vector3d relative_desired_aiming_vector;
	real_vector3d relative_final_vector;
	real_euler_angles2d aiming_angles;
	real_euler_angles2d relative_angles;
	real_euler_angles2d end_aiming_angles;
	real_euler_angles2d desired_aiming_angles;
	real_euler_angles2d angular_velocity;
	real_euler_angles2d end_angular_velocity;
	euler_axis_plan yaw_plan;
	euler_axis_plan pitch_plan;

	match_assert(THIS_FILE, 3228, angular_velocity_limit >= 0.0f);
	match_assert(THIS_FILE, 3229, (angular_acceleration_limit > 0.0f) && (angular_acceleration_limit < 10000.0f));
	match_assert(THIS_FILE, 3230, dt>0.0f);

	if (orientation)
	{
		matrix4x3_inverse_transform_normal(orientation, aiming_vector, &relative_aiming_vector);
		matrix4x3_inverse_transform_normal(orientation, desired_aiming_vector, &relative_desired_aiming_vector);
	}
	else
	{
		relative_aiming_vector = *aiming_vector;
		relative_desired_aiming_vector = *desired_aiming_vector;
	}

	circular_yaw = aiming_bounds->x1 - aiming_bounds->x0 - 2.0f * _pi > -_real_epsilon;
	euler_angles2d_from_vector3d(&aiming_angles, &relative_aiming_vector);
	euler_angles2d_from_vector3d(&desired_aiming_angles, &relative_desired_aiming_vector);

	{
		bool achievable = true;

		if (circular_yaw)
		{
			if (desired_aiming_angles.yaw < aiming_bounds->x0)
			{
				desired_aiming_angles.yaw += 2.0f * _pi;
				match_assert(THIS_FILE, 3260, desired_aiming_angles.yaw <= aiming_bounds->x1);
			}
			else if (desired_aiming_angles.yaw > aiming_bounds->x1)
			{
				desired_aiming_angles.yaw -= 2.0f * _pi;
				match_assert(THIS_FILE, 3265, desired_aiming_angles.yaw >= aiming_bounds->x0);
			}
		}
		else
		{
			if (desired_aiming_angles.yaw < aiming_bounds->x0)
			{
				desired_aiming_angles.yaw = aiming_bounds->x0;
				achievable = false;
			}
			else if (desired_aiming_angles.yaw > aiming_bounds->x1)
			{
				desired_aiming_angles.yaw = aiming_bounds->x1;
				achievable = false;
			}
		}

		if (desired_aiming_angles.pitch < aiming_bounds->y0)
		{
			desired_aiming_angles.pitch = aiming_bounds->y0;
			achievable = false;
		}
		else if (desired_aiming_angles.pitch > aiming_bounds->y1)
		{
			desired_aiming_angles.pitch = aiming_bounds->y1;
			achievable = false;
		}

		if (achievable)
		{
			achievable_desired_aiming_vector = *desired_aiming_vector;
		}
		else
		{
			vector3d_from_euler_angles2d(&achievable_desired_aiming_vector, &desired_aiming_angles);
			if (orientation)
			{
				matrix4x3_transform_normal(orientation, &achievable_desired_aiming_vector, &achievable_desired_aiming_vector);
				normalize3d(&achievable_desired_aiming_vector);
			}
		}
	}

	{
		real_vector3d velocity_axis = *aiming_velocity;

		current_velocity_magnitude = normalize3d(&velocity_axis);
		if (current_velocity_magnitude != 0.0f)
		{
			real_vector3d rotated_aiming_vector = relative_aiming_vector;
			real_euler_angles2d rotated_aiming_angles;
			real rotation_angle = current_velocity_magnitude * dt;

			rotate_vector_about_axis(&rotated_aiming_vector, &velocity_axis, sine(rotation_angle), cosine(rotation_angle));
			euler_angles2d_from_vector3d(&rotated_aiming_angles, &rotated_aiming_vector);
			angular_velocity.yaw = (rotated_aiming_angles.yaw - aiming_angles.yaw) / dt;
			angular_velocity.pitch = (rotated_aiming_angles.pitch - aiming_angles.pitch) / dt;
		}
		else
		{
			angular_velocity.yaw = 0.0f;
			angular_velocity.pitch = 0.0f;
		}
	}

	relative_angles.yaw = aiming_angles.yaw - desired_aiming_angles.yaw;
	relative_angles.pitch = aiming_angles.pitch - desired_aiming_angles.pitch;
	if (circular_yaw)
	{
		if (relative_angles.yaw > _pi)
		{
			relative_angles.yaw -= 2.0f * _pi;
		}
		else if (relative_angles.yaw < -_pi)
		{
			relative_angles.yaw += 2.0f * _pi;
		}
	}

	unit_euler_axis_buildplan(relative_angles.yaw, angular_velocity.yaw, angular_velocity_limit, angular_acceleration_limit, &yaw_plan);
	unit_euler_axis_buildplan(relative_angles.pitch, angular_velocity.pitch, angular_velocity_limit, angular_acceleration_limit, &pitch_plan);
	unit_euler_axis_couple(&yaw_plan, &pitch_plan, angular_velocity_limit, angular_acceleration_limit);

	{
		bool hit_yaw = unit_euler_axis_doplan(&yaw_plan, dt, relative_angles.yaw, &relative_angles.yaw, angular_velocity.yaw, &end_angular_velocity.yaw);
		bool hit_pitch = unit_euler_axis_doplan(&pitch_plan, dt, relative_angles.pitch, &relative_angles.pitch, angular_velocity.pitch, &end_angular_velocity.pitch);

		hit_target = hit_yaw && hit_pitch;
	}

	if (hit_target)
	{
		*aiming_vector = achievable_desired_aiming_vector;
		*aiming_velocity = *global_zero_vector3d;
	}
	else
	{
		end_aiming_angles.yaw = desired_aiming_angles.yaw + relative_angles.yaw;
		end_aiming_angles.pitch = desired_aiming_angles.pitch + relative_angles.pitch;

		if (circular_yaw)
		{
			if (end_aiming_angles.yaw < aiming_bounds->x0)
			{
				end_aiming_angles.yaw += 2.0f * _pi;
				match_assert(THIS_FILE, 3383, end_aiming_angles.yaw <= aiming_bounds->x1);
			}
			else if (end_aiming_angles.yaw > aiming_bounds->x1)
			{
				end_aiming_angles.yaw -= 2.0f * _pi;
				match_assert(THIS_FILE, 3388, end_aiming_angles.yaw >= aiming_bounds->x0);
			}
		}
		else
		{
			end_aiming_angles.yaw = PIN(end_aiming_angles.yaw, aiming_bounds->x0, aiming_bounds->x1);
		}

		end_aiming_angles.pitch = PIN(end_aiming_angles.pitch, aiming_bounds->y0, aiming_bounds->y1);

		match_assert(THIS_FILE, 3397, (end_aiming_angles.yaw >= aiming_bounds->x0 - _real_epsilon) && (end_aiming_angles.yaw <= aiming_bounds->x1 + _real_epsilon));
		match_assert(THIS_FILE, 3398, (end_aiming_angles.pitch >= aiming_bounds->y0 - _real_epsilon) && (end_aiming_angles.pitch <= aiming_bounds->y1 + _real_epsilon));

		vector3d_from_euler_angles2d(&relative_final_vector, &end_aiming_angles);

		{
			real_euler_angles2d further_angles;
			real_vector3d further_vector;
			real dot;
			real aiming_velocity_magnitude;

			further_angles.yaw = (dt * end_angular_velocity.yaw) + end_aiming_angles.yaw;
			further_angles.pitch = (dt * end_angular_velocity.pitch) + end_aiming_angles.pitch;
			vector3d_from_euler_angles2d(&further_vector, &further_angles);

			dot = dot_product3d(&relative_final_vector, &further_vector);
			dot = PIN(dot, -1.0f, 1.0f);
			cross_product3d(&relative_final_vector, &further_vector, aiming_velocity);
			normalize3d(aiming_velocity);

			aiming_velocity_magnitude = arccosine(dot) / dt;
			aiming_velocity_magnitude = MIN(aiming_velocity_magnitude, angular_velocity_limit);
			scale_vector3d(aiming_velocity, aiming_velocity_magnitude, aiming_velocity);
		}

		if (orientation)
		{
			matrix4x3_transform_normal(orientation, &relative_final_vector, aiming_vector);
			normalize3d(aiming_vector);
		}
		else
		{
			*aiming_vector = relative_final_vector;
		}
	}

	match_assert_valid_real_normal3d(THIS_FILE, 3440, aiming_vector);
}

bool unit_has_animation_to_enter_seat(long unit_index, long vehicle_index, short seat_index)
{
	unit_datum *vehicle = unit_get(vehicle_index);
	unit_definition *vehicle_definition = unit_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 3452, vehicle_definition);
	bool success = false;

	if (seat_index >= 0 && seat_index < vehicle_definition->unit.seats.count)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.object_identifier.get_type() == _object_type_vehicle)
		{
			success = true;
		}
		else
		{
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3467, vehicle_definition)->unit.seats, seat_index, unit_seat);

			if (unit_animation_test_seat(unit_index, seat->label))
			{
				success = true;
			}
		}
	}

	return success;
}

short unit_get_zoom_level(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	return unit->unit.current_zoom_level;
}

long unit_seat_get_occupant(long unit_index, short seat_index)
{
	long result = NONE;
	unit_datum const *parent_unit = unit_get(unit_index);
	long child_object_index = parent_unit->object.first_child_object_index;

	while (child_object_index != NONE)
	{
		object_datum const *child_object = object_get(child_object_index);

		if (TEST_MASK(FLAG(child_object->object.object_identifier.get_type()), _object_mask_unit))
		{
			unit_datum const *child_unit = (unit_datum const *)child_object;

			if (child_unit->unit.parent_seat_index == seat_index)
			{
				result = child_object_index;
				break;
			}
		}

		child_object_index = child_object->object.next_object_index;
	}

	return child_object_index;
}

unit_seat *unit_get_current_seat(long unit_index)
{
	unit_seat *result = NULL;
	unit_datum const *unit = unit_get(unit_index);

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		object_datum const *parent_object = object_get(unit->object.parent_object_index);

		if (TEST_MASK(FLAG(parent_object->object.object_identifier.get_type()), _object_mask_unit))
		{
			unit_datum const *parent_unit = (unit_datum const *)parent_object;
			unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
			match_assert(THIS_FILE, 4286, parent_unit_definition);

			result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4288, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);
		}
	}

	return result;
}

bool unit_set_seat(long unit_index, string_id name)
{
	bool result = false;

	if (unit_animation_set_seat_and_state(unit_index, name, _string_id_current, 0.0f, FLAG(_allow_default_state_bit)))
	{
		result = true;
	}

	return result;
}

void unit_check_ping_thresholds(long unit_index, real shield_damage, real body_damage, long *ping_type)
{
	unit_datum const *unit = unit_get(unit_index);
	bool ai_override_parameters = false;

	match_assert(THIS_FILE, 4600, ping_type);

	*ping_type = _unit_ping_none;

#ifndef TAG_BUILD
	if (unit->unit.actor_index != NONE)
	{
		actor_datum const *actor = actor_get(unit->unit.actor_index);
		character_vitality_properties const *vitality_properties = character_definition_vitality_properties_get(actor->meta.character_definition_index);

		if (vitality_properties)
		{
			ai_override_parameters = true;

			if (shield_damage > vitality_properties->hard_ping_with_shields_threshold ||
				body_damage > vitality_properties->hard_ping_no_shields_threshold)
			{
				*ping_type = _unit_ping_hard;
			}
			else if (shield_damage > vitality_properties->soft_ping_with_shields_threshold ||
				body_damage > vitality_properties->soft_ping_no_shields_threshold)
			{
				*ping_type = _unit_ping_soft;
			}
		}
	}
#endif


	if (!ai_override_parameters)
	{
		unit_definition const *unit_definition = unit_definition_get(unit->definition_index);
		match_assert(THIS_FILE, 4632, unit_definition);

		if (body_damage > unit_definition->unit.hard_ping_threshold)
		{
			*ping_type = _unit_ping_hard;
		}
		else if (body_damage > unit_definition->unit.soft_ping_threshold || shield_damage > unit_definition->unit.soft_ping_threshold)
		{
			*ping_type = _unit_ping_soft;
		}
	}
}

void unit_get_head_position(long unit_index, real_point3d *head_position)
{
	object_marker head_marker;

	object_get_markers_by_string_id(unit_index, _string_id_head, &head_marker, 1);
	*head_position = head_marker.matrix.position;
}

void unit_get_body_position(long unit_index, real_point3d *body_position)
{
	object_marker body_marker;

	object_get_markers_by_string_id(unit_index, _string_id_body, &body_marker, 1);
	*body_position = body_marker.matrix.position;
}

void unit_get_aiming_vector(long unit_index, real_vector3d *aiming_vector)
{
	*aiming_vector = unit_get(unit_index)->unit.aiming_vector;
}

void unit_get_looking_vector(long unit_index, real_vector3d *looking_vector)
{
	*looking_vector = unit_get(unit_index)->unit.looking_vector;
}

void unit_get_facing_vector(long unit_index, real_vector3d *facing_vector)
{
	object_get_orientation(unit_index, facing_vector, NULL);
}

long unit_get_current_backpack_weapon(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	long backpack_weapon_index = NONE;
	long weapon_num;

	for (weapon_num = 0; weapon_num < k_maximum_weapons_per_unit; weapon_num++)
	{
		if (weapon_num != unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] &&
			weapon_num != unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary] &&
			unit->unit.weapon_object_indices[weapon_num] != NONE)
		{
			backpack_weapon_index = unit->unit.weapon_object_indices[weapon_num];
			break;
		}
	}

	return backpack_weapon_index;
}

short unit_inventory_next_grenade(long unit_index, short current_index, short delta)
{
	unit_datum *unit = unit_get(unit_index);
	short next_index = NONE;
	short index;

	if (current_index == NONE)
	{
		current_index = 0;
	}

	match_assert(THIS_FILE, 6266, current_index>=0 && current_index<k_unit_grenade_types_count);

	index = current_index;
	do
	{
		if (unit->unit.grenade_counts[index] > 0)
		{
			next_index = index;
			if (index != current_index || delta == 0)
			{
				break;
			}
		}

		if (delta < 0)
		{
			index = index == 0 ? k_unit_grenade_types_count - 1 : index - 1;
		}
		else
		{
			index = index == k_unit_grenade_types_count - 1 ? 0 : index + 1;
		}
	} while (index != current_index);

	return next_index;
}

bool unit_is_busy(long unit_index)
{
	return unit_animation_prevents_impulse(unit_index);
}

static bool units_debug_can_select_unit(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool can_select = false;

	if (unit->unit.player_index == NONE &&
		!unit->object.damage_flags.test(_object_dead_bit) &&
		!unit->object.flags.test(_object_created_with_parent_bit))
	{
		can_select = true;
	}

	return can_select;
}

bool unit_can_see_point(long unit_index, real_point3d const *point, real theta)
{
	bool visible = false;

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		real_point3d head_position;
		real_vector3d unit_to_point;

		unit_get_head_position(unit_index, &head_position);
		vector_from_points3d(&head_position, point, &unit_to_point);
		normalize3d(&unit_to_point);

		if (dot_product3d(&unit_to_point, &unit->unit.looking_vector) > cosine(theta))
		{
			visible = true;
		}
	}

	return visible;
}

bool unit_driven_by_ai(long unit_index)
{
	unit_datum *driver_unit = unit_get(unit_index);

	if (driver_unit->unit.motion_control_unit_index != NONE)
	{
		driver_unit = unit_get(driver_unit->unit.motion_control_unit_index);
	}

	return driver_unit->unit.actor_index != NONE;
}

bool unit_gunned_by_ai(long unit_index)
{
	unit_datum *gunner_unit = unit_get(unit_index);

	if (gunner_unit->unit.weapon_control_unit_index != NONE)
	{
		gunner_unit = unit_get(gunner_unit->unit.weapon_control_unit_index);
	}

	return gunner_unit->unit.actor_index != NONE;
}

bool unit_is_hard_pinging(long unit_index)
{
	bool is_hard_pinging = false;

	if (unit_animation_get_state(unit_index) == _string_id_h_ping)
	{
		is_hard_pinging = true;
	}

	return is_hard_pinging;
}

bool unit_is_soft_pinging(long unit_index)
{
	return unit_animation_is_running_damage_overlay(unit_index);
}

bool unit_is_dying(long unit_index)
{
	string_id unit_state = unit_animation_get_state(unit_index);

	return unit_state == _string_id_airborne_dead || unit_state == _string_id_landing_dead;
}

void unit_detach_from_parent(long object_index)
{
	c_profile_section_scoped profile_scope_unit_detach_from_parent(&profile_section_unit_detach_from_parent);
	unit_datum *unit = unit_get(object_index);

	if (unit->object.parent_object_index != NONE)
	{
		if (unit->unit.parent_seat_index != NONE)
		{
			unit_action_submit(object_index, _unit_action_vehicle_exit_immediate);
		}
		else
		{
			real_vector3d detach_velocity;

			{
				real_point3d parent_origin;
				real_point3d unit_origin;

				object_get_origin(unit->object.parent_object_index, &parent_origin);
				object_get_origin(object_index, &unit_origin);
				vector_from_points3d(&parent_origin, &unit_origin, &detach_velocity);
			}

			if (normalize3d(&detach_velocity) == 0.0f)
			{
				detach_velocity = unit->object.forward;
			}
			scale_vector3d(&detach_velocity, 0.6f, &detach_velocity);

			object_detach(object_index);

			{
				real_point3d new_position = unit->object.relative_position;
				real_vector3d new_velocity;

				scenario_ensure_point_within_world(&new_position);
				add_vectors3d(&detach_velocity, &unit->object.translational_velocity, &new_velocity);
				object_set_position(object_index, &new_position, NULL, NULL, NULL);
				object_set_velocities(object_index, &new_velocity, global_zero_vector3d);
			}

			object_set_hidden(object_index, false);
		}
	}
}

bool unit_seat_filled(long parent_object_index, short seat_index)
{
	return unit_seat_get_occupant(parent_object_index, seat_index) != NONE;
}

bool unit_seat_allow_noncombatants(long vehicle_index, short seat_index)
{
	unit_datum *vehicle = unit_get(vehicle_index);
	unit_definition *vehicle_definition = unit_definition_get(vehicle->definition_index);
	bool allow_noncombatants = false;

	if (seat_index >= 0 && seat_index < vehicle_definition->unit.seats.count)
	{
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, seat_index, unit_seat);

		allow_noncombatants = seat->flags.test(_unit_seat_allow_noncombatants_bit);
	}

	return allow_noncombatants;
}

long unit_get_current_equipment(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	return unit->unit.equipment_object_index;
}

bool unit_add_grenade_to_inventory(long unit_index, long equipment_index)
{
	equipment_datum *equipment = equipment_get(equipment_index);
	equipment_definition *equipment_definition = equipment_definition_get(equipment->definition_index);
	match_assert(THIS_FILE, 7071, equipment_definition);
	unit_datum *unit = unit_get(unit_index);
	bool success = false;
	s_game_globals_grenade *grenade = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), grenades, equipment_definition->equipment.grenade_type, s_game_globals_grenade);

	match_assert(THIS_FILE, 7079, equipment_definition->equipment.powerup_type==_equipment_powerup_grenade);

	if (grenade && unit->unit.grenade_counts[equipment_definition->equipment.grenade_type] < grenade->maximum_count)
	{
		if (unit->unit.player_index != NONE)
		{
			player_training_notify_grenade_pickup(unit->unit.player_index);
		}

#ifndef TAG_BUILD
		if (game_is_predicted())
		{
			simulation_request_pickup_equipment(unit->unit.player_index, equipment_index);
		}
		else
#endif
		{
			unit->unit.grenade_counts[equipment_definition->equipment.grenade_type] += 1;
#ifndef TAG_BUILD
			simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_grenade_counts_bit));
			simulation_action_pickup_equipment(unit_index, equipment->definition_index);
#endif

			if (user_index_from_unit_index(unit_index) != NONE)
			{
				equipment_handle_pickup(equipment_index);
			}

			object_delete(equipment_index);
			success = true;
		}
	}

	return success;
}

void unit_set_desired_grenade_type(long unit_index, short grenade_type)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 7126, (grenade_type >= 0) && (grenade_type < k_unit_grenade_types_count));

	unit->unit.desired_grenade_index = (char)grenade_type;
	unit->unit.current_grenade_index = (char)grenade_type;
}

short unit_add_grenade_type_to_inventory(long unit_index, short grenade_type, short grenade_count)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 7139, grenade_count>=0);
	match_assert(THIS_FILE, 7140, (grenade_type >= 0) && (grenade_type < k_unit_grenade_types_count));

	unit->unit.grenade_counts[grenade_type] += grenade_count;
	unit_set_desired_grenade_type(unit_index, grenade_type);

	return unit->unit.grenade_counts[grenade_type];
}

bool unit_add_equipment_to_inventory(long unit_index, long equipment_index, short mode)
{
	equipment_datum *equipment = equipment_get(equipment_index);
	equipment_definition *equipment_definition = equipment_definition_get(equipment->definition_index);
	match_assert(THIS_FILE, 7156, equipment_definition);
	unit_datum *unit = unit_get(unit_index);
	bool success = false;

	match_assert(THIS_FILE, 7163, equipment_definition->equipment.powerup_type!=_equipment_powerup_none);
	match_assert(THIS_FILE, 7164, equipment_definition->equipment.powerup_type!=_equipment_powerup_grenade);

	if (mode == _unit_add_weapon_silently)
	{
		unit_delete_current_equipment(unit_index);
	}

	if (unit->unit.equipment_object_index == NONE)
	{
		if (user_index_from_unit_index(unit_index) != NONE)
		{
			equipment_handle_pickup(equipment_index);
		}

		unit_take_item(unit_index, equipment_index);
		unit->unit.equipment_object_index = equipment_index;
		success = true;
	}

	return success;
}

void unit_drop_current_equipment(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.equipment_object_index != NONE)
	{
		if (game_is_predicted())
		{
		}
		else
		{
			unit_drop_item(unit_index, unit->unit.equipment_object_index, _unit_drop_type_default);
			unit->unit.equipment_object_index = NONE;
		}
	}
}

void unit_delete_current_equipment(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.equipment_object_index != NONE)
	{
		object_delete(unit->unit.equipment_object_index);
		unit->unit.equipment_object_index = NONE;
	}
}

bool unit_has_weapon_definition_index(long unit_index, long weapon_definition_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool success = false;

	for (long inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
	{
		long weapon_index = unit->unit.weapon_object_indices[inventory_index];

		if (weapon_index != NONE && weapon_get(weapon_index)->definition_index == weapon_definition_index)
		{
			success = true;
			break;
		}
	}

	return success;
}

static short unit_first_free_weapon_index(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	short first_free_weapon_index = NONE;

	for (long inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
	{
		long weapon_index = unit->unit.weapon_object_indices[inventory_index];

		if (weapon_index == NONE)
		{
			first_free_weapon_index = (short)inventory_index;
			break;
		}
	}

	return first_free_weapon_index;
}

bool unit_is_dual_wielding(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool dual_fisting = false;

	if (unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] != NONE
		&& unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary] != NONE)
	{
		dual_fisting = true;
	}

	return dual_fisting;
}

short unit_get_grenade_count(long unit_index, short grenade_type)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 8239, grenade_type==NONE || (grenade_type>=0 && grenade_type<k_unit_grenade_types_count));

	if (grenade_type != NONE)
	{
		return unit->unit.grenade_counts[grenade_type];
	}
	else
	{
		return 0;
	}
}

short unit_get_current_grenade_type(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 8256, unit->unit.current_grenade_index==NONE || (unit->unit.current_grenade_index>=0 && unit->unit.current_grenade_index<k_unit_grenade_types_count));

	return unit->unit.current_grenade_index;
}

void unit_prepare_to_change_seats(long unit_index)
{
	unit_action_interrupted(unit_index, _unit_action_primary_weapon_switch);
	unit_action_interrupted(unit_index, _unit_action_secondary_weapon_switch);
	unit_action_interrupted(unit_index, _unit_action_primary_weapon_primary_reload);
	unit_action_interrupted(unit_index, _unit_action_secondary_weapon_primary_reload);
	unit_action_interrupted(unit_index, _unit_action_melee_player);
	unit_action_submit(unit_index, _unit_action_secondary_weapon_drop);
	unit_animation_stop_parallel_impulses(unit_index);
}

static void unit_update_illumination(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (debug_unit_illumination && unit->unit.player_index != NONE)
	{
		static long last_time = NONE;
		long current_time = game_time_get();

		if (game_ticks_to_seconds((real)(current_time - last_time)) >= 1.0f)
		{
			error(_error_silent, "player illumination: self %.2f ambient %.2f", unit->unit.self_illumination, unit->unit.ambient_illumination);
			last_time = current_time;
		}
	}
}

static long unit_get_weapon(unit_datum *unit, short inventory_index)
{
	long weapon_index = NONE;

	if (inventory_index != NONE)
	{
		match_assert(THIS_FILE, 8436, inventory_index>=0 && inventory_index<k_maximum_weapons_per_unit);
		weapon_index = unit->unit.weapon_object_indices[inventory_index];
	}

	return weapon_index;
}

static void unit_take_item(long unit_index, long item_index)
{
	item_in_unit_inventory(item_index, unit_index);
	item_hide_inventory(item_index);
}

void unit_inventory_cycle_weapon_set_identifier(long unit_index)
{
	if (!game_is_predicted())
	{
		unit_datum *unit = unit_get(unit_index);
		word new_identifier = (word)((unit->unit.current_weapon_set.set_identifier + 1) & 0xF);

		if (new_identifier == (word)NONE)
		{
			new_identifier = 0;
		}

		unit->unit.current_weapon_set.set_identifier = new_identifier;
		unit->unit.desired_weapon_set.set_identifier = new_identifier;
#ifndef TAG_BUILD
		simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_desired_weapon_bit));
#endif
	}
}

void unit_handle_deleted_player(long unit_index, long deleted_player_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.predicted_player_index == deleted_player_index)
	{
		unit->unit.predicted_player_index = NONE;
	}
}

short unit_get_team_index(long unit_index)
{
	unit_datum *unit = unit_try_and_get(unit_index);
	short team_index = NONE;

	if (unit)
	{
		team_index = unit->unit.team_index;
	}

	return team_index;
}

void unit_set_mouth_aperture(long unit_index, real aperture)
{
	interpolate_scalar(&unit_get(unit_index)->unit.mouth_aperture, aperture, 0.3f);
}

short unit_inventory_get_must_be_readied_weapon(long unit_index)
{
	short result = NONE;
	unit_datum *unit = unit_get(unit_index);

	for (long inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
	{
		long weapon_index = unit->unit.weapon_object_indices[inventory_index];

		if (weapon_index != NONE && weapon_must_be_readied(weapon_index))
		{
			result = (short)inventory_index;
			break;
		}
	}

	return result;
}

static void unit_align_facing(long unit_index, real_vector2d const *alignment_vector)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->object.parent_object_index == NONE)
	{
		match_assert_valid_real_normal2d(THIS_FILE, 9607, alignment_vector);

		set_real_vector3d(&unit->object.forward, alignment_vector->i, alignment_vector->j, 0.0f);
		unit->object.up = *global_up3d;

		match_assert_valid_real_vector3d_axes2(THIS_FILE, 9611, &unit->object.forward, &unit->object.up);
	}
}

bool unit_has_weapon_with_flag(long unit_index, e_weapon_flags flag)
{
	unit_datum *unit = unit_get(unit_index);
	bool result = false;

	for (long inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
	{
		long weapon_index = unit->unit.weapon_object_indices[inventory_index];

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);

			if (weapon->weapon.flags.test(flag))
			{
				result = true;
				break;
			}
		}
	}

	return result;
}

void unit_start_flaming_to_death(long unit_index, long attacker_object_index)
{
	unit_datum *unit = unit_get(unit_index);

	unit_action_submit(unit_index, _unit_action_primary_weapon_drop);
	unit->unit.flags.set(_unit_ignore_hard_pings_bit, true);
	unit->object.damage_flags.set(_object_cannot_take_damage_bit, true);
	unit->object.damage_flags.set(_object_dead_bit, false);
	object_update_collision_culling(unit_index);

	if (unit->unit.flaming_death_delay == 0)
	{
		real delay_seconds = _real_random_range(get_random_seed_address(), "flaming-death-time", THIS_FILE, 9662, 2.0f, 5.0f);
		short delay = (short)game_seconds_to_ticks_round(delay_seconds);

		unit->unit.flaming_death_delay = PIN(delay, 1, UNSIGNED_CHAR_MAX);
		unit->unit.flaming_death_attacker_object_index = attacker_object_index;
		unit_start_running_blindly(unit_index);
	}
}

static void unit_running_blind(long unit_index, real_vector3d *run_vector)
{
	unit_datum *unit = unit_get(unit_index);
	bool actor_controlled = false;

#ifndef TAG_BUILD
	if (unit->unit.actor_index != NONE && actor_get_running_blind_vector(unit->unit.actor_index, run_vector))
	{
		actor_controlled = true;
	}
	else
	{
		*run_vector = *global_forward3d;
	}
#endif

	match_assert_valid_real_normal3d(THIS_FILE, 9786, run_vector);

	{
		real positive_angle_allowed = 1.0f;
		real negative_angle_allowed = 1.0f;
		real angular_acceleration_this_tick;

		if (actor_controlled)
		{
			real positive_angle_bounds_dist = MAXIMUM_RUN_BLINDLY_ANGLE - unit->unit.run_blindly_angle;
			real negative_angle_bounds_dist = MAXIMUM_RUN_BLINDLY_ANGLE + unit->unit.run_blindly_angle;

			positive_angle_allowed = MIN(positive_angle_allowed, positive_angle_bounds_dist / (MAXIMUM_RUN_BLINDLY_ANGLE * RUN_BLINDLY_BOUNDS_FRACTION));
			negative_angle_allowed = MIN(negative_angle_allowed, negative_angle_bounds_dist / (MAXIMUM_RUN_BLINDLY_ANGLE * RUN_BLINDLY_BOUNDS_FRACTION));
		}

		{
			real positive_velocity_bounds_dist = MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY - unit->unit.run_blindly_angular_velocity;
			real negative_velocity_bounds_dist = MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY + unit->unit.run_blindly_angular_velocity;

			positive_angle_allowed = MIN(positive_angle_allowed, positive_velocity_bounds_dist / (MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY * RUN_BLINDLY_BOUNDS_FRACTION));
			negative_angle_allowed = MIN(negative_angle_allowed, negative_velocity_bounds_dist / (MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY * RUN_BLINDLY_BOUNDS_FRACTION));
		}

		if (positive_angle_allowed < negative_angle_allowed)
		{
			if (positive_angle_allowed < -1.0f)
			{
				angular_acceleration_this_tick = -MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION;
			}
			else
			{
				real max_allowed = MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION * MIN(1.0f, positive_angle_allowed);

				angular_acceleration_this_tick = _real_random_range(get_random_seed_address(), "run-blindly-angle", THIS_FILE, 9823, -MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION, max_allowed);
			}
		}
		else
		{
			if (negative_angle_allowed < -1.0f)
			{
				angular_acceleration_this_tick = MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION;
			}
			else
			{
				real min_allowed = -MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION * MIN(1.0f, negative_angle_allowed);

				angular_acceleration_this_tick = _real_random_range(get_random_seed_address(), "run-blindly-angle", THIS_FILE, 9836, min_allowed, MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION);
			}
		}

		unit->unit.run_blindly_angular_velocity += angular_acceleration_this_tick;
		unit->unit.run_blindly_angle += game_tick_length() * unit->unit.run_blindly_angular_velocity;

		if (unit->unit.run_blindly_angle < -_pi)
		{
			unit->unit.run_blindly_angle += 2.0f * _pi;
		}
		else if (unit->unit.run_blindly_angle > _pi)
		{
			unit->unit.run_blindly_angle -= 2.0f * _pi;
		}

		rotate_vector_about_axis(run_vector, global_up3d, sine(unit->unit.run_blindly_angle), cosine(unit->unit.run_blindly_angle));
	}

	match_assert_valid_real_normal3d(THIS_FILE, 9855, run_vector);
}

bool unit_is_flying_through_air(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool flying_through_air = false;

	if (unit->object.object_identifier.get_type() == _object_type_biped)
	{
		flying_through_air = biped_in_airborne_state(unit_index);
	}

	return flying_through_air;
}

void unit_create_reflexive_damage(long unit_index, long damage_effect_index)
{
	unit_datum *owner_unit = unit_get(unit_index);

	if (game_is_predicted())
	{
		long user_index = user_index_from_unit_index(unit_index);

		if (user_index != NONE)
		{
			s_damage_owner damage_owner = { NONE, NONE, NONE, 0 };
			real_vector3d direction = { 0.0f };

			negate_vector3d(&owner_unit->unit.aiming_vector, &direction);
			player_effect_start(user_index, damage_effect_index, &damage_owner, &direction, 1.0f, 1.0f, false);
		}
	}
	else
	{
		s_damage_data damage_data;

		damage_data_new(&damage_data, damage_effect_index);
		SET_FLAG(damage_data.flags, _damage_from_weapon_bit, true);
		negate_vector3d(&owner_unit->unit.aiming_vector, &damage_data.direction);
		damage_data.epicenter = owner_unit->object.bounding_sphere_center;
		damage_data.origin = damage_data.epicenter;
		object_cause_damage_simple(&damage_data, unit_index);
	}
}

void unit_passenger_iterator_new(long unit_index, unit_passenger_iterator *iterator)
{
	unit_datum *unit = unit_get(unit_index);

	iterator->unit_index = unit_index;
	iterator->passenger_unit_index = NONE;
	iterator->passenger_seat_index = NONE;
	iterator->next_child_index = unit->object.first_child_object_index;
}

unit_datum *unit_passenger_iterator_next(unit_passenger_iterator *iterator)
{
	unit_datum *result = NULL;

	while (iterator->next_child_index != NONE)
	{
		long child_object_index = iterator->next_child_index;
		object_datum *child_object = object_get(child_object_index);

		iterator->next_child_index = child_object->object.next_object_index;

		if (FLAG(child_object->object.object_identifier.get_type()) & _object_mask_unit)
		{
			result = (unit_datum *)child_object;
			iterator->passenger_unit_index = child_object_index;
			iterator->passenger_seat_index = result->unit.parent_seat_index;
			break;
		}
	}

	return result;
}

void unit_show_weapon_from_inventory(long weapon_index, long unit_index, e_unit_hand hand)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 10134, unit_definition);
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 10138, weapon_definition);
	string_id hand_node;
	string_id gun_handle_node;
	object_marker gun_marker;

	if (hand == _unit_hand_primary)
	{
		hand_node = unit_definition->unit.right_hand_node;
	}
	else
	{
		hand_node = unit_definition->unit.left_hand_node;
	}

	gun_handle_node = unit_definition->unit.preferred_gun_node;

	if (gun_handle_node == _string_id_invalid ||
		gun_handle_node == _string_id_empty_string ||
		!object_get_local_markers_by_string_id(weapon_index, gun_handle_node, &gun_marker, 1))
	{
		gun_handle_node = weapon_definition->weapon.weapon_handle_node;
	}

	item_show_inventory(weapon_index, unit_index, hand_node, gun_handle_node);
}

#ifdef DEBUG
void unit_verify_inventory(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	long inventory_index;
	long weapon_set_index;
	unsigned long current_weapon_flags = 0;

	match_assert(THIS_FILE, 10176, unit->unit.current_weapon_set.set_identifier==unit->unit.desired_weapon_set.set_identifier);

	for (weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
	{
		if (unit->unit.current_weapon_set.weapon_indices[weapon_set_index] != NONE)
		{
			long weapon_inventory_index = unit->unit.current_weapon_set.weapon_indices[weapon_set_index];

			SET_BIT(current_weapon_flags, weapon_inventory_index, true);
			match_assert(THIS_FILE, 10185, weapon_inventory_index>=0 && weapon_inventory_index<k_maximum_weapons_per_unit);
			match_assert(THIS_FILE, 10186, unit->unit.weapon_object_indices[weapon_inventory_index]!=NONE);
		}

		if (unit->unit.desired_weapon_set.weapon_indices[weapon_set_index] != NONE)
		{
			match_assert(THIS_FILE, 10191, unit->unit.desired_weapon_set.weapon_indices[weapon_set_index]>=0 && unit->unit.desired_weapon_set.weapon_indices[weapon_set_index]<k_maximum_weapons_per_unit);
		}
	}

	for (inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
	{
		if (unit->unit.weapon_object_indices[inventory_index] != NONE)
		{
			weapon_datum *weapon = weapon_get(unit->unit.weapon_object_indices[inventory_index]);

			match_assert(THIS_FILE, 10203, TEST_FLAG(weapon->item.flags, _item_in_unit_inventory_bit));
			match_assert(THIS_FILE, 10204, TEST_FLAG(weapon->item.flags, _item_hidden_in_unit_inventory_bit)==!TEST_BIT(current_weapon_flags, inventory_index));
			match_assert(THIS_FILE, 10205, weapon->item.inventory_unit_index==unit_index);
		}
	}
}
#endif

void unit_set_aiming_vector(long unit_index, real_vector3d const *aiming_vector)
{
	unit_datum *unit = unit_get(unit_index);

	unit->unit.desired_aiming_vector = *aiming_vector;
	unit->unit.desired_looking_vector = *aiming_vector;
}

void unit_set_desired_weapon_set(long unit_index, s_unit_weapon_set const *weapon_set)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 10232, game_is_distributed());
	match_assert(THIS_FILE, 10233, game_is_predicted());
	match_assert(THIS_FILE, 10236, weapon_set);
	match_assert(THIS_FILE, 10237, weapon_set->weapon_indices[_unit_weapon_set_primary]==NONE || (weapon_set->weapon_indices[_unit_weapon_set_primary]>=0 && weapon_set->weapon_indices[_unit_weapon_set_primary]<k_maximum_weapons_per_unit));
	match_assert(THIS_FILE, 10238, weapon_set->weapon_indices[_unit_weapon_set_secondary]==NONE || (weapon_set->weapon_indices[_unit_weapon_set_secondary]>=0 && weapon_set->weapon_indices[_unit_weapon_set_secondary]<k_maximum_weapons_per_unit));
	match_assert(THIS_FILE, 10239, weapon_set->weapon_indices[_unit_weapon_set_primary]==NONE || (weapon_set->weapon_indices[_unit_weapon_set_primary]!=weapon_set->weapon_indices[_unit_weapon_set_secondary]));

	unit->unit.desired_weapon_set = *weapon_set;
	unit->unit.current_weapon_set.set_identifier = unit->unit.desired_weapon_set.set_identifier;
}

void unit_detach_simulation_entity(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	unit->unit.predicted_vehicle_index = NONE;
	unit->unit.predicted_seat_index = NONE;
	unit->unit.predicted_player_index = NONE;
	unit->unit.predicted_simulation_actor_index = NONE;
}

void unit_set_weapon_state(long unit_index, long inventory_index, long rounds_loaded, long rounds_inventory, real age)
{
	unit_datum *unit = unit_get(unit_index);
	long weapon_index;

	match_assert(THIS_FILE, 10473, game_is_distributed());
	match_assert(THIS_FILE, 10474, game_is_predicted());
	match_assert(THIS_FILE, 10477, inventory_index>=0 && inventory_index<k_maximum_weapons_per_unit);

	weapon_index = unit->unit.weapon_object_indices[inventory_index];

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition const *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 10483, weapon_definition);

		weapon->weapon.age = age;

		if (weapon_definition->weapon.magazines.count > 0)
		{
			weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10489, weapon_definition)->weapon.magazines, _weapon_magazine_primary, weapon_magazine_definition);
			weapon_magazine *magazine = &weapon->weapon.magazines[_weapon_magazine_primary];

			magazine->rounds_loaded = PIN(rounds_loaded, 0, magazine_definition->rounds_loaded_maximum);
			magazine->rounds_inventory = PIN(rounds_inventory, 0, magazine_definition->rounds_inventory_maximum);
		}
	}
}

void unit_set_grenade_counts(long unit_index, char const *grenade_counts)
{
	unit_datum *unit = unit_get(unit_index);

	for (long grenade_index = 0; grenade_index < k_unit_grenade_types_count; grenade_index++)
	{
		unit->unit.grenade_counts[grenade_index] = grenade_counts[grenade_index];
	}
}

static void unit_update_predicted_vehicle(long unit_index)
{
	if (game_is_predicted())
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index != NONE &&
			unit->unit.parent_seat_index != NONE &&
			(unit->object.parent_object_index != unit->unit.predicted_vehicle_index ||
				unit->unit.parent_seat_index != unit->unit.predicted_seat_index))
		{
			if (unit_action_executing(unit_index, _unit_action_vehicle_board) && unit->unit.predicted_vehicle_index == NONE)
			{
				unit_action_interrupted(unit_index, _unit_action_vehicle_board);
			}

			if (!unit_action_executing(unit_index, _unit_action_vehicle_exit) &&
				!unit_action_executing(unit_index, _unit_action_vehicle_exit_immediate) &&
				!unit_action_executing(unit_index, _unit_action_vehicle_ejection))
			{
				unit_action_submit(unit_index, _unit_action_vehicle_exit_immediate);
			}
		}

		if (unit->object.parent_object_index == NONE && unit->unit.predicted_vehicle_index != NONE)
		{
			unit_action_request request;

			match_assert(THIS_FILE, 10552, unit->unit.predicted_seat_index!=NONE);

			request.type = _unit_action_vehicle_enter;
			request.vehicle_enter.vehicle_index = unit->unit.predicted_vehicle_index;
			request.vehicle_enter.seat_index = unit->unit.predicted_seat_index;

			if (unit_action_executing(unit_index, _unit_action_vehicle_board))
			{
				request.vehicle_enter.immediate = true;
			}
			else
			{
				request.vehicle_enter.immediate = false;
			}

			request.vehicle_enter.force_entry = true;
			unit_action_submit(unit_index, &request);
		}
	}
}

static void unit_update_predicted_controller(long unit_index)
{
#ifndef TAG_BUILD
	if (game_is_predicted())
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->unit.player_index != unit->unit.predicted_player_index)
		{
			if (unit->unit.player_index != NONE)
			{
				simulation_request_player_detach(unit_index);
			}

			if (unit->unit.predicted_player_index != NONE && player_try_and_get(unit->unit.predicted_player_index))
			{
				simulation_request_player_attach(unit_index, unit->unit.predicted_player_index);
			}
		}

		if (unit->unit.simulation_actor_index != unit->unit.predicted_simulation_actor_index)
		{
			if (unit->unit.simulation_actor_index != NONE)
			{
				simulation_request_actor_delete(unit_index);
			}

			if (unit->unit.predicted_simulation_actor_index != NONE)
			{
				simulation_request_actor_create(unit_index, unit->unit.predicted_simulation_actor_index);
			}
		}
	}
#endif
}

void unit_notify_sound_ending(long unit_index, long sound_index)
{
	unit_lipsync_notify_sound_ending(unit_index, sound_index);
}

static bool unit_get_acceleration_origin_and_data(long unit_index, real_matrix4x3 *origin, unit_seat_acceleration *acceleration_data)
{
	unit_datum *unit;
	bool valid_flag;

	match_assert(THIS_FILE, 10796, unit_index!= NONE);
	match_assert(THIS_FILE, 10797, origin);
	match_assert(THIS_FILE, 10798, acceleration_data);

	unit = unit_get(unit_index);
	valid_flag = false;
	origin->scale = 1.0f;

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
		unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
		match_assert(THIS_FILE, 10811, parent_unit_definition);
		unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10813, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);
		match_assert(THIS_FILE, 10817, parent_seat);
		object_marker seat_marker;

		if (object_get_markers_by_string_id(unit->object.parent_object_index, parent_seat->marker_name, &seat_marker, 1))
		{
			*origin = seat_marker.matrix;
			object_get_origin(unit->object.parent_object_index, &origin->position);
			*acceleration_data = parent_seat->acceleration;
			valid_flag = true;
		}
	}
	else
	{
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);

		object_get_origin(unit_index, &origin->position);
		origin->forward = unit->object.forward;
		origin->up = unit->object.up;
		match_assert(THIS_FILE, 10839, unit_definition);
		*acceleration_data = unit_definition->unit.acceleration;
		valid_flag = true;
	}

	return valid_flag;
}

real unit_compute_boost_fraction(long unit_index)
{
	real fraction = 0.0f;
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.boost_time > 0.0f)
	{
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		match_assert(THIS_FILE, 10864, unit_definition);

		if (unit->unit.boost_dead_time == 0.0f)
		{
			if (unit->unit.boost_time < unit_definition->unit.boost_rise_time)
			{
				fraction = unit->unit.boost_time / unit_definition->unit.boost_rise_time;
			}
			else
			{
				fraction = 1.0f;
			}
		}
		else if (unit->unit.boost_time > unit->unit.boost_dead_time)
		{
			fraction = (unit->unit.boost_time - unit->unit.boost_dead_time) / unit_definition->unit.boost_fall_time;
		}
		else
		{
			fraction = 0.0f;
		}
	}

	return fraction;
}

bool unit_is_boosting(long unit_index)
{
	bool is_boosting = false;
	real boost_fraction = unit_compute_boost_fraction(unit_index);

	if (boost_fraction > 0.0f)
	{
		is_boosting = true;
	}

	return is_boosting;
}

real unit_get_open_amount(long unit_index)
{
	real open_amount = 1.0f;

	if (unit_index != NONE)
	{
		unit_datum const *unit = unit_get(unit_index);
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 10984, unit)->object.animation_manager);
		string_id current_state = animation_manager->get_state_name();

		if (current_state == _string_id_opening)
		{
			open_amount = animation_manager->get_state_animation_fractional_time();
		}
		else if (current_state == _string_id_closing)
		{
			open_amount = 1.0f - animation_manager->get_state_animation_fractional_time();
		}
	}

	return open_amount;
}

bool unit_new(long unit_index, object_placement_data *data, bool *out_of_memory)
{
	unit_datum *unit = unit_get(unit_index);
	long unit_definition_index = unit->definition_index;
	unit_definition *unit_definition = unit_definition_get(unit_definition_index);
	bool success = true;

	unit->unit.equipment_object_index = NONE;
	csmemset(unit->unit.weapon_object_indices, NONE, sizeof(unit->unit.weapon_object_indices));
	unit->unit.desired_weapon_set.set_identifier = 0;
	unit->unit.current_weapon_set.set_identifier = 0;
	unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
	unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
	unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
	unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
	unit->unit.current_grenade_index = NONE;
	unit->unit.desired_grenade_index = NONE;
	unit->unit.current_zoom_level = NONE;
	unit->unit.desired_zoom_level = NONE;
	unit->unit.player_index = NONE;
	unit->unit.last_player_index = NONE;
	unit->unit.actor_index = NONE;
	unit->unit.simulation_actor_index = NONE;
	unit->unit.parent_seat_index = NONE;
	unit->unit.motion_control_unit_index = NONE;
	unit->unit.weapon_control_unit_index = NONE;
	unit->unit.predicted_vehicle_index = NONE;
	unit->unit.predicted_seat_index = NONE;
	unit->unit.predicted_player_index = NONE;
	unit->unit.predicted_simulation_actor_index = NONE;
	unit->unit.persistent_control_timer = 0;
	unit->unit.delayed_damage_category = 0;
	unit->unit.delayed_damage_timer = 0;
	unit->unit.delayed_damage_peak = 0.0f;
	unit->unit.delayed_damage_owner_object_index = NONE;
	unit->unit.time_of_death = NONE;
	unit->unit.last_vehicle_index = NONE;
	unit->unit.game_time_at_last_vehicle_exit = NONE;
	unit->unit.impulse_vehicle_from_seat_ticks = 0;
	unit->unit.fake_squad_index = NONE;
	unit->unit.flaming_death_delay = 0;
	unit->unit.flaming_death_attacker_object_index = NONE;
	unit->unit.killing_spree_count = 0;
	unit->unit.killing_spree_last_time = NONE;
	unit->unit.left_eye_node = NONE;
	unit->unit.right_eye_node = NONE;
	unit->unit.boost_time = 0.0f;
	unit->unit.boost_dead_time = 0.0f;

	aim_assist_targeting_clear(&unit->unit.aim_assist_data);

	for (long attacker_index = 0; attacker_index < NUMBEROF(unit->unit.attackers); attacker_index++)
	{
		unit->unit.attackers[attacker_index].game_time_stamp = NONE;
		unit->unit.attackers[attacker_index].damage_inflicted = 0.0f;
		unit->unit.attackers[attacker_index].damage_owner_object_index = NONE;
		unit->unit.attackers[attacker_index].damage_owner_player_index = NONE;
		unit->unit.attacker_damage_reporting_infos[attacker_index] = damage_reporting_info_build(_damage_reporting_type_unknown, _damage_reporting_modifier_none);
	}

	success = success && object_has_animation_manager(unit_index);
	if (success)
	{
		long animation_storage_offset = offsetof(unit_datum, unit.animation_storage);
		long speech_storage_offset = offsetof(unit_datum, unit.speech_storage);
		long action_storage_offset = offsetof(unit_datum, unit.action_storage);

		success = success && object_header_block_allocate(unit_index, (short)animation_storage_offset, sizeof(s_unit_animation), 0);
		success = success && object_header_block_allocate(unit_index, (short)speech_storage_offset, sizeof(s_unit_speech), 0);
		success = success && object_header_block_allocate(unit_index, (short)action_storage_offset, sizeof(s_unit_action_state), 0);

		if (success)
		{
			unit = unit_get(unit_index);

			s_unit_action_state *action_state = (s_unit_action_state *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.action_storage);
			action_state->throw_object_index = NONE;
			action_state->throw_type_index = NONE;
			action_state->smash_object_index = NONE;
			action_state->player_melee_state = _unit_action_none;

			s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 436, unit)->unit.animation_storage);
			unit_animation->forced_animation_mode_name = _string_id_invalid;
			unit_animation_reset(unit_index);

			s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);
			unit_speech->dialogue_index = NONE;
			unit_speech->last_speech_finished_time = NONE;
			unit_dialogue_setup(unit_index, data->variant_name);

			match_assert_valid_real_normal3d(THIS_FILE, 445, &unit->object.forward);

			unit->unit.desired_looking_vector = unit->unit.looking_vector = unit->object.forward;
			unit->unit.desired_aiming_vector = unit->unit.aiming_vector = unit->object.forward;
			unit->unit.desired_facing_vector = unit->object.forward;
			unit->unit.desired_animation_seat = _string_id_combat;

			match_assert(THIS_FILE, 451, unit_definition);

			if (unit_definition->unit.grenade_type >= 0 && unit_definition->unit.grenade_type < k_unit_grenade_types_count
				&& unit_definition->unit.grenade_count >= 0)
			{
				unit->unit.grenade_counts[unit_definition->unit.grenade_type] = (char)unit_definition->unit.grenade_count;
			}

			unit->object.flags.set(_object_static_lighting_recompute_bit, true);

			unit->unit.team_index = data->creator_team_index;
			if (game_is_campaign() && (unit->unit.team_index == _campaign_team_default || unit->unit.team_index == NONE))
			{
				unit->unit.team_index = unit_definition->unit.default_team;
			}

			unit_animation_set_seat_and_state(unit_index, _string_id_default, _string_id_default, 0.0f, FLAG(_allow_default_state_bit));

			unit->unit.left_eye_node = (char)model_find_node(unit_definition->object.model.index, _string_id_eye_left);
			unit->unit.right_eye_node = (char)model_find_node(unit_definition->object.model.index, _string_id_eye_right);
		}
		else
		{
			error(_error_category_objects, _error_silent, "unit '%s' unable to allocate unit memory blocks", tag_get_name(unit_definition_index));
			*out_of_memory = true;
		}
	}
	else
	{
		error(_error_category_objects, _error_silent, "unit '%s' has no animation graph and cannot be created", tag_get_name(unit_definition_index));
	}

	return success;
}

/* new in 2007, the name is made up: true when one of the lines from a biped to an item is not blocked by the structure */
bool unit_can_reach_item(long unit_index, long item_index)
{
	bool result = true;

	if (TEST_BIT(_object_mask_biped, object_get_type(unit_index)) && TEST_BIT(_object_mask_item, object_get_type(item_index)))
	{
		unsigned long const collision_flags = FLAG(_collision_test_structure_bit) | FLAG(_collision_test_front_facing_surfaces_bit) |
			FLAG(_collision_test_ignore_invisible_surfaces_bit) | FLAG(_collision_test_allow_early_out_bit);
		real height;
		real width;
		real_point3d unit_upper_positions[3];
		real_point3d unit_lower_positions[3];
		real_point3d weapon_positions[3];
		collision_result collision;

		biped_get_physics_pill(unit_index, &unit_lower_positions[0], &height, &width);
		unit_upper_positions[0] = unit_lower_positions[0];
		unit_upper_positions[0].z += height;
		item_get_ground_point(item_index, &weapon_positions[0]);

		collision_log_begin_user(THIS_FILE, 682, _collision_user_units);

		if (collision_test_line(collision_flags, &unit_upper_positions[0], &weapon_positions[0], unit_index, item_index, &collision) &&
			collision_test_line(collision_flags, &unit_lower_positions[0], &weapon_positions[0], unit_index, item_index, &collision))
		{
			real_vector3d right;
			real_vector3d unit_to_item;

			vector_from_points3d(&unit_lower_positions[0], &weapon_positions[0], &unit_to_item);
			cross_product3d(&unit_to_item, global_up3d, &right);

			if (normalize3d(&right) == 0.0f)
			{
				right = *global_right3d;
			}

			real unit_offset = 0.075f;

			point_from_line3d(&unit_lower_positions[0], &right, unit_offset, &unit_lower_positions[1]);
			point_from_line3d(&unit_lower_positions[0], &right, -unit_offset, &unit_lower_positions[2]);
			point_from_line3d(&unit_upper_positions[0], &right, unit_offset, &unit_upper_positions[1]);
			point_from_line3d(&unit_upper_positions[0], &right, -unit_offset, &unit_upper_positions[2]);

			collision_result weapon_collision;
			real weapon_offset = 0.05f;
			unsigned long const weapon_collision_flags = FLAG(_collision_test_structure_bit) | FLAG(_collision_test_front_facing_surfaces_bit) |
				FLAG(_collision_test_ignore_invisible_surfaces_bit) | FLAG(_collision_test_try_to_keep_location_valid_bit);

			point_from_line3d(&weapon_positions[0], &right, weapon_offset, &weapon_positions[1]);
			point_from_line3d(&weapon_positions[0], &right, -weapon_offset, &weapon_positions[2]);

			if (collision_test_line(weapon_collision_flags, &weapon_positions[0], &weapon_positions[1], unit_index, item_index, &weapon_collision))
			{
				weapon_positions[1] = weapon_collision.point;
			}

			if (collision_test_line(weapon_collision_flags, &weapon_positions[0], &weapon_positions[2], unit_index, item_index, &weapon_collision))
			{
				weapon_positions[2] = weapon_collision.point;
			}

			if (collision_test_line(collision_flags, &unit_upper_positions[1], &weapon_positions[1], unit_index, item_index, &collision) &&
				collision_test_line(collision_flags, &unit_upper_positions[2], &weapon_positions[2], unit_index, item_index, &collision) &&
				collision_test_line(collision_flags, &unit_lower_positions[1], &weapon_positions[1], unit_index, item_index, &collision) &&
				collision_test_line(collision_flags, &unit_lower_positions[2], &weapon_positions[2], unit_index, item_index, &collision))
			{
				result = false;
			}
		}

		collision_log_end_user(THIS_FILE, 755);
	}

	return result;
}

void unit_kill(long unit_index)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		unit->object.damage_flags.set(_object_die_act_of_god_bit, true);
		object_wake(unit_index);
	}
}

void unit_kill_silent(long unit_index)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		unit->object.damage_flags.set(_object_die_act_of_god_silent_bit, true);
		object_wake(unit_index);
	}
}

void unit_kill_no_statistics(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	unit->object.damage_flags.set(_object_die_act_of_god_no_statistics_bit, true);
	object_wake(unit_index);
}

static bool unit_in_third_person_seat(long unit_index)
{
	bool third_person_seat = false;

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index != NONE)
		{
			object_datum *parent_object = object_get(unit->object.parent_object_index);

			if (FLAG(parent_object->object.object_identifier.get_type()) & _object_mask_unit)
			{
				unit_datum *parent_unit = (unit_datum *)parent_object;
				unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&_assert_return(unit_definition_get(parent_unit->definition_index), "((struct unit_definition *)tag_get((UNIT_DEFINITION_TAG), ((parent_unit->definition_index))))", THIS_FILE, 777)->unit.seats, unit->unit.parent_seat_index, unit_seat);

				third_person_seat = seat->flags.test(_unit_seat_third_person_on_enter_bit);
			}
		}
	}

	return third_person_seat;
}

static bool unit_should_clip_to_aiming_bounds(long unit_index)
{
	bool clip = true;
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.player_index != NONE
		&& (unit->object.parent_object_index == NONE || unit_in_third_person_seat(unit_index)))
	{
		clip = false;
	}

	return clip;
}

static bool unit_update_control(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 811, unit_definition);
	bool awake = false;

	unit_update_predicted_controller(unit_index);

	if (unit->unit.player_index != NONE)
	{
		player_datum *player = player_get(unit->unit.player_index);

		match_assert(THIS_FILE, 823, player->unit_index==unit_index);
	}

	if (unit->unit.flags.test(_unit_running_blindly_bit))
	{
		unit_running_blind(unit_index, &unit->unit.desired_facing_vector);
		unit->unit.desired_aiming_vector = unit->unit.desired_facing_vector;
		unit->unit.desired_looking_vector = unit->unit.desired_facing_vector;
		unit->unit.throttle = *global_forward3d;
		unit->unit.control_flags = 0;
		awake = true;
	}
	else if (unit->unit.flags.test(_unit_actively_controlled_bit))
	{
		awake = true;
	}
	else
	{
		real_vector3d forward_vector;

		object_get_orientation(unit_index, &forward_vector, NULL);
		unit->unit.desired_looking_vector = forward_vector;
		unit->unit.desired_aiming_vector = forward_vector;
		unit->unit.desired_facing_vector = forward_vector;
		unit->unit.throttle = *global_zero_vector3d;
		unit->unit.control_flags = 0;
	}

	if (!unit_definition->unit.flags.test(_unit_simple_creature_bit))
	{
		bool possessed_by_recording = unit->unit.flags.test(_unit_possessed_by_recording_bit);

		if (unit->unit.persistent_control_timer > 0)
		{
			unit->unit.control_flags |= unit->unit.persistent_control_flags;
			if (TEST_BIT_64(unit->unit.persistent_control_flags, _unit_control_primary_weapon_primary_trigger_bit))
			{
				long wildfire_ticks = game_seconds_to_ticks_round(0.25f);

				SET_BIT_64(unit->unit.control_flags, _unit_control_primary_weapon_primary_trigger_bit, unit->unit.persistent_control_timer % wildfire_ticks == 0);
				unit->unit.primary_trigger = 1.0f;
			}
			else
			{
				unit->unit.primary_trigger = 0.0f;
			}

			unit->unit.persistent_control_timer--;
			if (unit->unit.persistent_control_timer == 0)
			{
				unit->unit.persistent_control_flags = 0;
			}
			awake = true;
		}

		if (!possessed_by_recording)
		{
			if (unit->unit.motion_control_unit_index != NONE && !unit->object.damage_flags.test(_object_dead_bit))
			{
				unit_datum *driver_unit = unit_get(unit->unit.motion_control_unit_index);
				string_id driver_animation_state = unit_animation_get_state(unit->unit.motion_control_unit_index);
				bool enable_control = true;

				if (unit_is_in_entering_state(unit->unit.motion_control_unit_index))
				{
					e_unit_animation_key_frame_status key_frame_status = unit_animation_get_primary_key_frame_status(unit->unit.motion_control_unit_index);

					if (driver_unit->unit.player_index != NONE && player_input_enabled())
					{
						enable_control = key_frame_status != _unit_animation_key_frame_status_future;
					}
					else
					{
						enable_control = key_frame_status == _unit_animation_key_frame_status_past;
					}
				}
				else if (driver_animation_state == _string_id_exit || driver_animation_state == _string_id_ejection)
				{
					e_unit_animation_key_frame_status key_frame_status = unit_animation_get_primary_key_frame_status(unit->unit.motion_control_unit_index);

					enable_control = key_frame_status == _unit_animation_key_frame_status_future;
				}

				if (enable_control)
				{
					match_assert_valid_real_normal3d(THIS_FILE, 931, &driver_unit->unit.desired_facing_vector);

					unit->unit.control_flags |= driver_unit->unit.control_flags & (FLAG_64(_unit_control_primary_weapon_primary_trigger_bit) - 1);
					unit->unit.desired_facing_vector = driver_unit->unit.desired_facing_vector;
					unit->unit.throttle = driver_unit->unit.throttle;
				}
				awake = true;
			}

			if (unit->unit.weapon_control_unit_index != NONE && !unit->object.damage_flags.test(_object_dead_bit)
				&& unit_animation_allows_gunner_control(unit_index))
			{
				unit_datum *gunner_unit = unit_get(unit->unit.weapon_control_unit_index);
				string_id gunner_animation_state = unit_animation_get_state(unit->unit.weapon_control_unit_index);
				bool entering_seat = false;
				bool exiting_seat = false;
				bool enable_aiming;
				bool enable_weapon;

				if (unit_is_in_entering_state(unit->unit.weapon_control_unit_index))
				{
					e_unit_animation_key_frame_status key_frame_status = unit_animation_get_primary_key_frame_status(unit->unit.weapon_control_unit_index);

					entering_seat = key_frame_status == _unit_animation_key_frame_status_future || key_frame_status == _unit_animation_key_frame_status_none;
				}
				else if (gunner_animation_state == _string_id_exit || gunner_animation_state == _string_id_ejection)
				{
					e_unit_animation_key_frame_status key_frame_status = unit_animation_get_primary_key_frame_status(unit->unit.weapon_control_unit_index);

					exiting_seat = key_frame_status == _unit_animation_key_frame_status_past || key_frame_status == _unit_animation_key_frame_status_none;
				}

				if (gunner_unit->unit.player_index != NONE && player_input_enabled())
				{
					enable_aiming = !exiting_seat;
					enable_weapon = !exiting_seat && !entering_seat;
				}
				else
				{
					enable_aiming = !exiting_seat && !entering_seat && !possessed_by_recording;
					enable_weapon = !exiting_seat && !entering_seat;
				}

				if (enable_aiming)
				{
					match_assert_valid_real_normal3d(THIS_FILE, 990, &gunner_unit->unit.desired_aiming_vector);

					unit->unit.desired_aiming_vector = gunner_unit->unit.desired_aiming_vector;
					unit->unit.desired_looking_vector = unit->unit.desired_aiming_vector;
				}

				if (enable_weapon)
				{
					unit->unit.control_flags |= gunner_unit->unit.control_flags & k_unit_control_weapon_flags;
					unit->unit.control_flags |= gunner_unit->unit.control_flags & FLAG_64(_unit_control_melee_attack_bit);
					unit->unit.primary_trigger = gunner_unit->unit.primary_trigger;
				}
				awake = true;
			}

			if (TEST_MASK(unit->unit.control_flags, k_unit_control_weapon_flags))
			{
				unit->unit.weapon_control_last_active_time = game_time_get();
				awake = true;
			}
		}
	}

	{
		bool const vehicle_tricking = unit->object.object_identifier.get_type() == _object_type_vehicle && vehicle_is_running_trick(unit_index);
		bool const unit_control_boost = vehicle_tricking || TEST_BIT_64(unit->unit.control_flags, _unit_control_boost_bit);

		if (unit_definition->unit.flags.test(_unit_has_boost_bit))
		{
			if (unit_control_boost || unit->unit.boost_time > 0.0f)
			{
				if (unit->unit.boost_dead_time == 0.0f)
				{
					real maximum_boost_rise_and_peak_time = unit_definition->unit.boost_rise_time + unit_definition->unit.boost_peak_time;

					if (unit_control_boost && (unit->unit.boost_time += game_tick_length()) < maximum_boost_rise_and_peak_time)
					{
					}
					else
					{
						real boost_fall_time;
						real boost_dead_time;

						if (unit->unit.boost_time < maximum_boost_rise_and_peak_time)
						{
							if (unit->unit.boost_time < unit_definition->unit.boost_rise_time)
							{
								boost_fall_time = unit_definition->unit.boost_fall_time * unit->unit.boost_time / unit_definition->unit.boost_rise_time;
							}
							else
							{
								boost_fall_time = unit_definition->unit.boost_fall_time;
							}
							boost_dead_time = (unit->unit.boost_time + boost_fall_time) * unit_definition->unit.boost_dead_time / (maximum_boost_rise_and_peak_time + unit_definition->unit.boost_fall_time);
						}
						else
						{
							boost_fall_time = unit_definition->unit.boost_fall_time;
							boost_dead_time = unit_definition->unit.boost_dead_time;
						}

						if (unit_driven_by_ai(unit_index))
						{
							boost_dead_time = 0.0001f;
						}

						unit->unit.boost_time = boost_fall_time + boost_dead_time;
						unit->unit.boost_dead_time = boost_dead_time;
					}
				}
				else
				{
					if ((unit->unit.boost_time -= game_tick_length()) <= 0.0f)
					{
						unit->unit.boost_time = 0.0f;
						unit->unit.boost_dead_time = 0.0f;
					}
				}
				awake = true;
			}
		}
	}

	return awake;
}

bool unit_fix_position(long unit_index, long line_of_site_object_index, real_point3d const *new_position, real_point3d *final_position, real minimum_xy_radius, real max_radius_fudge_factor, bool fix_below_new_position)
{
	object_header_datum *object_header = object_header_get(unit_index);
	unit_datum *unit = unit_get(unit_index);
	real_point3d fixed_position;
	bool success = false;

	profile_enter(unit_fix_position_section);

	if (havok_rigid_bodies_are_active())
	{
		bool const not_in_map = object_header->cluster_index == NONE;
		bool const havok_component_exists = unit->object.havok_component_index != NONE;

		if (not_in_map && !havok_component_exists)
		{
			match_assert(THIS_FILE, 1247, unit->object.havok_component_index==NONE);
			unit->object.havok_component_index = havok_component_new(unit_index);
			havok_component_construct_rigid_bodies(unit->object.havok_component_index);
		}

		if (unit->object.parent_object_index == NONE && unit->object.havok_component_index != NONE)
		{
			c_havok_component *havok_component = havok_component_get(unit->object.havok_component_index);
			long rigid_body_index = havok_component->get_object_postion_controlling_rigid_body_index();

			if (rigid_body_index != NONE)
			{
				real_point3d start_position;
				short const max_iteration_count = 3;
				real_point3d const *position_to_raycast_from = NULL;
				long object_to_ignore_in_raycasts = NONE;
				real_point3d ultimate_parent_center_of_mass;
				real_vector3d center_of_mass_offset;
				real_point3d center_of_mass;
				real_point3d unit_origin;
				location location;

				object_get_origin(unit_index, &unit_origin);
				object_get_center_of_mass(unit_index, &center_of_mass);
				vector_from_points3d(&unit_origin, &center_of_mass, &center_of_mass_offset);

				start_position = new_position ? *new_position : unit_origin;

				if (unit->unit.player_index != NONE && line_of_site_object_index != NONE
					&& line_of_site_object_index == object_get_ultimate_parent(line_of_site_object_index))
				{
					object_to_ignore_in_raycasts = line_of_site_object_index;
					position_to_raycast_from = object_get_center_of_mass(object_to_ignore_in_raycasts, &ultimate_parent_center_of_mass);
				}

				for (short iteration_index = 0; iteration_index < max_iteration_count; iteration_index++)
				{
					if (havok_component->rigid_body_calculate_fixed_position(rigid_body_index,
						object_header->type == _object_type_biped ? _havok_group_bipeds : _havok_group_vehicles,
						&start_position, &center_of_mass_offset, &fixed_position, &location, minimum_xy_radius, max_radius_fudge_factor,
						fix_below_new_position, position_to_raycast_from, object_to_ignore_in_raycasts))
					{
						if (final_position)
						{
							*final_position = fixed_position;
						}

						success = true;
						break;
					}

					max_radius_fudge_factor *= 2.0f;
				}

				if (not_in_map && !havok_component_exists)
				{
					if (object_header->cluster_index == NONE)
					{
						havok_component_delete(unit->object.havok_component_index);
						unit->object.havok_component_index = NONE;
					}
					else if (unit->object.physics_flags.test(_object_connected_to_physics_bit))
					{
						havok_component_get(unit->object.havok_component_index)->connect_to_havok_world();
					}
				}

				if (success)
				{
					object_set_position(unit_index, &fixed_position, NULL, NULL, &location);
					object_set_at_rest(unit_index, false);
				}
			}
		}
	}
	else
	{
#ifndef TAG_BUILD
		match_vassert(THIS_FILE, 1340, false, "Trying to fix the position of a unit while havok rigid bodies aren't active. WTF?");
#endif
		error(_error_silent, "Trying to fix the position of a unit while havok rigid bodies aren't active.  Most likely this is during an xsync.");

		if (new_position)
		{
			object_set_position(unit_index, new_position, NULL, NULL, NULL);
			if (final_position)
			{
				*final_position = *new_position;
			}
		}
	}

	match_assert(THIS_FILE, 1355, !success||(object_header_get(unit_index)->cluster_index!=NONE&&TEST_BIT(object_header_get(unit_index)->flags, _object_header_connected_to_map_bit)&&unit->object.havok_component_index!=NONE));

	profile_exit(unit_fix_position_section);

	return success;
}

static void unit_arbiter_set_active_camouflage(long unit_index, bool active)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.player_index != NONE)
	{
		player_datum *player = player_get(unit->unit.player_index);

		if (player->configuration.appearance.player_character_type == _player_character_type_dervish || ice_cream_flavor_available(_ice_cream_flavor_envy))
		{
			if (active)
			{
				if (unit->unit.parent_seat_index == NONE && unit->unit.arbiter_active_camouflage_state == _arbiter_active_camouflage_ready)
				{
					unit->unit.arbiter_active_camouflage_state = _arbiter_active_camouflage_active;
					unit->unit.arbiter_active_camouflage_timer = unit_arbiter_active_camouflage_duration();
					unit->unit.flags.set(_unit_active_camouflaged_bit, true);
					unit->unit.active_camouflage_regrowth = game_seconds_to_ticks_real(0.05f);
					unit_arbiter_active_camouflage_play_sound(unit_index, _active_camouflage_sound_on);
				}
				else
				{
					unit_arbiter_active_camouflage_play_sound(unit_index, _active_camouflage_sound_error);
				}
			}
			else if (unit->unit.arbiter_active_camouflage_state == _arbiter_active_camouflage_active)
			{
				unit->unit.arbiter_active_camouflage_state = _arbiter_active_camouflage_recharging;
				unit->unit.arbiter_active_camouflage_timer = (short)game_seconds_to_ticks_round(10.0f);
				unit->unit.flags.set(_unit_active_camouflaged_bit, false);
				unit->unit.active_camouflage_regrowth = game_seconds_to_ticks_real(0.1f);
				unit_arbiter_active_camouflage_play_sound(unit_index, _active_camouflage_sound_off);
			}
		}
	}
}

static void unit_update_active_camouflage(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool active_camouflage_updated = false;

	if (unit->unit.actor_index != NONE
		&& ice_cream_flavor_available(_ice_cream_flavor_assassin)
		&& game_team_is_enemy(_campaign_team_player, unit->unit.team_index))
	{
		unit->unit.flags.set(_unit_active_camouflaged_bit, true);
	}

	if (unit->unit.flags.test(_unit_active_camouflaged_bit))
	{
		if ((unit->unit.active_camouflage += game_tick_length() * unit->unit.active_camouflage_regrowth) > 1.0f)
		{
			unit->unit.active_camouflage = 1.0f;
			active_camouflage_updated = true;
		}
	}
	else
	{
		if ((unit->unit.active_camouflage -= game_tick_length() * unit->unit.active_camouflage_regrowth) < 0.0f)
		{
			unit->unit.active_camouflage = 0.0f;
			active_camouflage_updated = true;
		}
	}


#ifndef TAG_BUILD
	if (active_camouflage_updated)
	{
		simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_active_camouflage_bit));
	}
#endif

	if (unit->unit.flags.test(_unit_super_camouflaged_bit))
	{
		if ((unit->unit.active_camouflage_super_amount += game_tick_length() * (1.0f / 3.0f)) > 1.0f)
		{
			unit->unit.active_camouflage_super_amount = 1.0f;
		}
	}
	else
	{
		if ((unit->unit.active_camouflage_super_amount -= game_tick_length() * (1.0f / 3.0f)) < 0.0f)
		{
			unit->unit.active_camouflage_super_amount = 0.0f;
		}
	}
}

bool unit_compute_function_value(long unit_index, string_id function, real *value, bool *active)
{
	unit_datum *unit = unit_get(unit_index);
	real magnitude = 0.0f;
	bool exists = true;

	match_assert(THIS_FILE, 2241, value);
	match_assert(THIS_FILE, 2242, active);

	switch (function)
	{
	case _string_id_driver_seat_power:
		magnitude = unit->unit.seat_power[_powered_seat_driver];
		break;
	case _string_id_gunner_seat_power:
		magnitude = unit->unit.seat_power[_powered_seat_gunner];
		break;
	case _string_id_aiming_change:
		magnitude = (real)unit->unit.aiming_change / 255.0f;
		break;
	case _string_id_horizontal_aiming_change:
		magnitude = (real)unit->unit.horizontal_aiming_change / 255.0f;
		break;
	case _string_id_mouth_aperture:
		magnitude = unit->unit.mouth_aperture;
		break;
	case _string_id_integrated_light_power:
		magnitude = unit->unit.integrated_light_power;
		break;
	case _string_id_can_blink:
		magnitude = !unit->object.damage_flags.test(_object_dead_bit) && !unit->unit.flags.test(_unit_cannot_blink_bit) ? 1.0f : 0.0f;
		break;
	case _string_id_driver_seat_occupied:
		magnitude = unit->unit.motion_control_unit_index == NONE && !unit->unit.flags.test(_unit_actively_controlled_bit) ? 0.0f : 1.0f;
		break;
	case _string_id_gunner_seat_occupied:
		magnitude = unit->unit.weapon_control_unit_index != NONE ? 1.0f : 0.0f;
		break;
	case _string_id_crouch:
		magnitude = unit->unit.crouch;
		break;
	case _string_id_active_camouflage:
		magnitude = unit->unit.active_camouflage;
		if (magnitude > 0.0f && debug_unit_active_camo_frequency_modulator != 0.0f)
		{
			real t = game_ticks_to_seconds((real)game_time_get());

			magnitude *= (1.0f - cosine(k_2pi * t * debug_unit_active_camo_frequency_modulator)) * 0.5f;
			if (debug_unit_active_camo_frequency_modulator_bias > 0.0f)
			{
				magnitude = PIN((2.0f * magnitude - 1.0f) * debug_unit_active_camo_frequency_modulator_bias + magnitude, 0.0f, 1.0f);
			}
		}
		break;
	case _string_id_boost:
		magnitude = unit_compute_boost_fraction(unit_index);
		break;
	case _string_id_unit_open:
		magnitude = unit_get_open_amount(unit_index);
		break;
	case _string_id_unit_closed:
		magnitude = 1.0f - unit_get_open_amount(unit_index);
		break;
	case _string_id_vertical_thrust:
		magnitude = unit->unit.throttle.k;
		break;
	default:
		exists = false;
		break;
	}

	if (exists)
	{
		magnitude = PIN(magnitude, 0.0f, 1.0f);
		*value = magnitude;
		*active = magnitude > 0.0f;
	}
	else
	{
		string_id weapon_function = _string_id_empty_string;

		switch (function)
		{
		case _string_id_barrel_spin:
			weapon_function = _string_id_barrel_spin;
			break;
		case _string_id_weapon_illumination:
			weapon_function = _string_id_illumination;
			break;
		}

		if (weapon_function != _string_id_empty_string)
		{
			long weapon_object_index = unit_get_weapon(unit, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]);

			if (weapon_object_index != NONE)
			{
				exists = weapon_compute_function_value(weapon_object_index, weapon_function, value, active);
			}
		}
	}

	return exists;
}

string_id unit_get_best_seat_entrance_animation(long unit_index, long parent_unit_index, short seat_index, real_point3d *seat_marker_pos, real_point3d *animation_start_pos)
{
	unit_datum *unit = unit_get(unit_index);
	unit_datum *parent_unit = unit_get(parent_unit_index);
	unit_definition const *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
	match_assert(THIS_FILE, 2605, parent_unit_definition);
	unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2607, parent_unit_definition)->unit.seats, seat_index, unit_seat);
	string_id entrance_animation = _string_id_invalid;
	real closest_enter_distance = k_real_max;
	real_matrix4x3 entrance_animation_root_matrix;
	bool use_default_weapon = !parent_seat->flags.test(_unit_seat_allows_weapons_bit);
	object_marker seat_marker;
	real_matrix4x3 entrance_matrix;

	if (object_get_markers_by_string_id(parent_unit_index, parent_seat->marker_name, &seat_marker, 1) != 0)
	{
		if (seat_marker_pos != NULL)
		{
			*seat_marker_pos = seat_marker.matrix.position;
		}

		for (long enter_index = 0; enter_index < k_unit_vehicle_enter_animation_count; enter_index++)
		{
			if (unit_animation_build_root_matrix_by_seat_and_state(unit_index, parent_seat->label, unit_vehicle_enter_animation_names[enter_index], use_default_weapon, FLAG(_allow_weapon_change_bit), &entrance_animation_root_matrix))
			{
				matrix4x3_multiply(&seat_marker.matrix, &entrance_animation_root_matrix, &entrance_matrix);

				real squared_entrance_distance = distance_squared3d(&unit->object.bounding_sphere_center, &entrance_matrix.position);
				if (squared_entrance_distance < closest_enter_distance || entrance_animation == NONE)
				{
					closest_enter_distance = squared_entrance_distance;
					entrance_animation = unit_vehicle_enter_animation_names[enter_index];
					if (animation_start_pos != NULL)
					{
						*animation_start_pos = entrance_matrix.position;
					}
				}
			}
		}
	}

	return entrance_animation;
}

bool unit_is_sprinting(long unit_index)
{
	bool is_sprinting = false;
	unit_datum *unit = unit_get(unit_index);

	if (unit->object.object_identifier.get_type() == _object_type_biped)
	{
		biped_datum *biped = (biped_datum *)unit;

		is_sprinting = biped->biped.flags.test(_biped_sprinting_bit);
	}

	return is_sprinting;
}

void unit_get_all_seats_internal(long unit_index, unit_seat_source *seat_array, short *seat_count, short max_number_of_seats)
{
	object_datum const *object = object_get(unit_index);

	if (*seat_count < max_number_of_seats)
	{
		if (TEST_MASK(FLAG(object_get_type(unit_index)), _object_mask_unit) && !object->object.damage_flags.test(_object_dead_bit))
		{
			unit_definition const *unit_definition = unit_definition_get(object->definition_index);
			match_assert(THIS_FILE, 4051, unit_definition);

			for (long seat_index = 0; seat_index < unit_definition->unit.seats.count && *seat_count < max_number_of_seats; seat_index++)
			{
				seat_array[*seat_count].seat_index = (short)seat_index;
				seat_array[*seat_count].unit_index = unit_index;
				seat_array[*seat_count].seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4057, unit_definition)->unit.seats, seat_index, unit_seat);
				*seat_count += 1;
			}
		}

		if (*seat_count < max_number_of_seats)
		{
			long child_object_index = object->object.first_child_object_index;

			while (child_object_index != NONE)
			{
				object_datum const *child_object = object_get(child_object_index);

				if (TEST_MASK(FLAG(child_object->object.object_identifier.get_type()), _object_mask_unit) &&
					child_object->object.flags.test(_object_created_with_parent_bit))
				{
					unit_get_all_seats_internal(child_object_index, seat_array, seat_count, max_number_of_seats);
				}

				child_object_index = child_object->object.next_object_index;
			}
		}
	}
}

short unit_get_all_seats(long unit_index, unit_seat_source *seat_array, short max_number_of_seats)
{
	short index = 0;

	unit_get_all_seats_internal(unit_index, seat_array, &index, max_number_of_seats);

	return index;
}

static long unit_compute_ping_type(long unit_index, bool died, bool died_flying, bool died_airborne, bool ignore_hard_pings, bool force_hard_pings, real shield_damage, real body_damage)
{
	unit_datum const *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	long ping_type = _unit_ping_none;

	if (died)
	{
		if (died_flying)
		{
			ping_type = _unit_ping_death_flying;
		}
		else if (died_airborne)
		{
			ping_type = _unit_ping_death_airborne;
		}
		else if (match_assert_return(THIS_FILE, 4674, unit_definition)->unit.hard_death_threshold > 0.0f &&
			unit->object.current_body_damage + body_damage > match_assert_return(THIS_FILE, 4675, unit_definition)->unit.hard_death_threshold)
		{
			ping_type = _unit_ping_death_hard;
		}
		else
		{
			ping_type = _unit_ping_death_soft;
		}
	}
	else if (unit->object.damage_flags.test(_object_dead_bit))
	{
		/* the dead do not flinch */
	}
	else
	{
		unit_check_ping_thresholds(unit_index, shield_damage, body_damage, &ping_type);

		if (force_hard_pings)
		{
			ping_type = _unit_ping_hard;
		}
		else if (ignore_hard_pings)
		{
			ping_type = MIN(ping_type, _unit_ping_soft);
		}

		if (unit->unit.flags.test(_unit_ignore_hard_pings_bit) ||
			ice_cream_flavor_available(_ice_cream_flavor_ghost) ||
			unit->unit.player_index != NONE)
		{
			ping_type = MIN(ping_type, _unit_ping_soft);
		}
	}

	return ping_type;
}

void unit_damage_aftermath_compute(long unit_index, long being_damaged_flags, s_damage_data const *damage_data, s_damage_aftermath_result_data *result_data)
{
	unit_datum const *unit = unit_get(unit_index);
	unit_definition const *unit_definition = unit_definition_get(unit->definition_index);
	bool const is_biped = TEST_MASK(FLAG(object_get_type(unit_index)), _object_mask_biped);
	s_damage_effect_definition const *damage_effect_definition = damage_effect_definition_get(result_data->damage_definition_index);
	damage_definition const *damage_definition = &damage_effect_definition->damage;
	bool died = TEST_BIT(result_data->flags, _object_damage_aftermath_body_depleted_bit);
	bool died_flying = false;
	bool died_airborne = false;

	died_flying = died && damage_definition->instantaneous_acceleration >= MINIMUM_FLYING_DEATH_ACCELERATION;

	if (died)
	{
		died_airborne = unit_animation_test_seat_and_state(unit_index, _string_id_current, _string_id_airborne_dead);
		died_airborne = died_airborne && is_biped && biped_in_airborne_state(unit_index);
	}

	if (damage_definition->side_effect == _damage_side_effect_emp && is_biped)
	{
		biped_definition const *biped_definition = (::biped_definition const *)tag_get(BIPED_DEFINITION_TAG, unit->definition_index);

		if (biped_definition->biped.flags.test(_biped_dead_physics_when_stunned_bit))
		{
			biped_stun(unit_index);
		}
	}

	{
		bool disable_all_pings = false;
		bool ignore_hard_pings = false;
		bool force_hard_pings = false;

		result_data->ping_type = _unit_ping_none;

		if (TEST_BIT(damage_data->flags, _damage_silent_bit) ||
			TEST_BIT(damage_definition->flags, _damage_does_not_ping_units_bit) ||
			unit->unit.flags.test(_unit_impervious_bit))
		{
			disable_all_pings = true;
		}

		if ((TEST_MASK(FLAG(object_get_type(unit_index)), _object_mask_biped) && biped_get(unit_index)->biped.physics.get_mode() == c_character_physics_component::_mode_flying) ||
			TEST_MASK(FLAG(object_get_type(unit_index)), _object_mask_vehicle))
		{
			ignore_hard_pings = true;
		}
		else if (TEST_BIT(being_damaged_flags, _object_being_damaged_region_destroyed_bit) ||
			TEST_BIT(being_damaged_flags, _object_being_damaged_force_hard_ping_bit))
		{
			force_hard_pings = true;
		}
		else
		{
			if (unit->unit.player_index != NONE)
			{
				ignore_hard_pings = true;
			}

			if (unit_definition->unit.flags.test(_unit_resists_pings_bit) && !TEST_BIT(damage_definition->flags, _damage_pings_resistant_units_bit))
			{
				ignore_hard_pings = true;
			}

			if (unit->unit.flags.test(_unit_ignore_hard_pings_bit))
			{
				ignore_hard_pings = true;
			}

			if (unit->unit.flaming_death_delay > 0)
			{
				ignore_hard_pings = true;
			}
		}

		if (TEST_BIT(damage_definition->flags, _damage_forces_hard_ping_if_body_damaged_bit))
		{
			force_hard_pings = true;
		}

		if (!disable_all_pings)
		{
			result_data->ping_type = unit_compute_ping_type(
				unit_index,
				died,
				died_flying,
				died_airborne,
				ignore_hard_pings,
				force_hard_pings,
				unit->object.current_shield_damage + result_data->shield_damage,
				unit->object.current_body_damage + result_data->body_damage);
		}
	}
}

void unit_record_damage(long unit_index, real damage, short damage_category, bool died, long damage_owner_player_index, short damage_owner_team_index, long damage_owner_object_index, unsigned char damage_reporting_info)
{
	unit_datum *unit = unit_get(unit_index);
	bool attacker_exists = false;
	long timestamp = game_time_get();

	for (long attacker_index = 0; attacker_index < k_maximum_unit_attackers; attacker_index++)
	{
		if ((damage_owner_player_index != NONE && unit->unit.attackers[attacker_index].damage_owner_player_index == damage_owner_player_index) ||
			(damage_owner_object_index != NONE && unit->unit.attackers[attacker_index].damage_owner_object_index == damage_owner_object_index))
		{
			unit->unit.attackers[attacker_index].damage_inflicted = unit->unit.attackers[attacker_index].damage_inflicted + damage;
			unit->unit.attackers[attacker_index].game_time_stamp = timestamp;
			unit->unit.attacker_damage_reporting_infos[attacker_index] = damage_reporting_info;
			attacker_exists = true;
		}
	}

	if (!attacker_exists)
	{
		short most_important_attacker_index;
		short best_new_attacker_index = NONE;

		for (long attacker_index = 0; attacker_index < k_maximum_unit_attackers; attacker_index++)
		{
			if (unit->unit.attackers[attacker_index].game_time_stamp == NONE)
			{
				best_new_attacker_index = (short)attacker_index;
				break;
			}
		}

		if (best_new_attacker_index == NONE)
		{
			most_important_attacker_index = 0;

			for (long attacker_index = 1; attacker_index < k_maximum_unit_attackers; attacker_index++)
			{
				if (unit->unit.attackers[attacker_index].damage_inflicted > unit->unit.attackers[most_important_attacker_index].damage_inflicted)
				{
					most_important_attacker_index = (short)attacker_index;
				}
			}

			best_new_attacker_index = NONE;

			for (long attacker_index = 0; attacker_index < k_maximum_unit_attackers; attacker_index++)
			{
				if (attacker_index != most_important_attacker_index)
				{
					if (best_new_attacker_index == NONE ||
						unit->unit.attackers[attacker_index].game_time_stamp < unit->unit.attackers[best_new_attacker_index].game_time_stamp)
					{
						best_new_attacker_index = (short)attacker_index;
					}
				}
			}

			match_assert(THIS_FILE, 5478, best_new_attacker_index!=NONE);
		}

		unit->unit.attackers[best_new_attacker_index].damage_owner_object_index = damage_owner_object_index;
		unit->unit.attackers[best_new_attacker_index].damage_owner_player_index = damage_owner_player_index;
		unit->unit.attackers[best_new_attacker_index].damage_inflicted = damage;
		unit->unit.attackers[best_new_attacker_index].game_time_stamp = timestamp;
		unit->unit.attacker_damage_reporting_infos[best_new_attacker_index] = damage_reporting_info;
	}

	if (died && damage_owner_team_index != NONE && game_team_is_enemy(unit->unit.team_index, damage_owner_team_index))
	{
		unit_datum *enemy_unit = NULL;
		long enemy_unit_index = NONE;

		if (damage_owner_player_index != NONE)
		{
			player_datum const *player = player_try_and_get(damage_owner_player_index);

			if (player && player->unit_index != NONE)
			{
				enemy_unit_index = player->unit_index;
				enemy_unit = unit_get(player->unit_index);
			}
		}

		if (!enemy_unit)
		{
			enemy_unit_index = damage_owner_object_index;
			enemy_unit = unit_try_and_get(damage_owner_object_index);
		}

		if (enemy_unit)
		{
			if (damage_category == _damage_category_vehicle)
			{
				if (enemy_unit->unit.motion_control_unit_index != NONE)
				{
					enemy_unit_index = enemy_unit->unit.motion_control_unit_index;
					enemy_unit = unit_get(enemy_unit->unit.motion_control_unit_index);
				}
			}
			else
			{
				if (enemy_unit->unit.weapon_control_unit_index != NONE)
				{
					enemy_unit_index = enemy_unit->unit.weapon_control_unit_index;
					enemy_unit = unit_get(enemy_unit->unit.weapon_control_unit_index);
				}
			}

			if (!enemy_unit->object.damage_flags.test(_object_dead_bit))
			{
				long current_time = game_time_get();

				if (enemy_unit->unit.killing_spree_last_time == NONE ||
					game_ticks_to_seconds((real)(current_time - enemy_unit->unit.killing_spree_last_time)) > MAXIMUM_KILLING_SPREE_INTERVAL)
				{
					enemy_unit->unit.killing_spree_count = 0;
				}

				enemy_unit->unit.killing_spree_count += 1;
				enemy_unit->unit.killing_spree_last_time = current_time;
#ifndef TAG_BUILD

				if (ai_handle_killing_spree(enemy_unit_index, enemy_unit->unit.killing_spree_count))
				{
					enemy_unit->unit.killing_spree_count = 0;
				}
#endif
			}
		}
	}
}

void unit_resurrect(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation;

	object_resurrect(unit_index);

	unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 5696, unit)->unit.animation_storage);
	unit_animation->flags.set(_unit_animation_ignore_translation_bit, false);

	if (TEST_BIT(_object_mask_biped, unit->object.object_identifier.get_type()))
	{
		biped_resurrect(unit_index);
	}
}

void unit_get_camera_position(long unit_index, real_point3d *camera_position)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);

	if (unit->object.parent_object_index == NONE &&
		!unit->object.damage_flags.test(_object_dead_bit) &&
		unit->object.object_identifier.get_type() == _object_type_biped)
	{
		biped_get_sight_position(unit_index, _unit_estimate_none, NULL, NULL, NULL, camera_position);
	}
	else if (unit->object.parent_object_index == NONE)
	{
		bool gun_camera_position = false;

		if (unit->unit.weapon_control_unit_index != NONE)
		{
			unit_datum *gunner_unit = unit_get(unit->unit.weapon_control_unit_index);

			if (gunner_unit->unit.parent_seat_index != NONE)
			{
				match_assert(THIS_FILE, 5775, unit_definition);
				unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5777, unit_definition)->unit.seats, gunner_unit->unit.parent_seat_index, unit_seat);
				object_marker camera_marker;

				object_get_markers_by_string_id(unit_index, seat->marker_name, &camera_marker, 1);
				*camera_position = camera_marker.matrix.position;
				gun_camera_position = true;
			}
		}

		if (!gun_camera_position)
		{
			object_marker head_marker;

			object_get_markers_by_string_id(unit_index, _string_id_head, &head_marker, 1);
			*camera_position = head_marker.matrix.position;
		}
	}
	else
	{
		object_get_center_of_mass(unit->object.parent_object_index, camera_position);

		if (unit->unit.parent_seat_index != NONE)
		{
			unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
			::unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
			match_assert(THIS_FILE, 5803, parent_unit_definition);
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5805, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

			object_marker camera_marker;

			if (parent_unit->object.object_identifier.get_type() != _object_type_vehicle || seat->camera.marker_name != _string_id_empty_string)
			{
				object_get_markers_by_string_id(unit->object.parent_object_index, seat->camera.marker_name, &camera_marker, 1);
				*camera_position = camera_marker.matrix.position;
			}
		}
	}
}

long unit_get_aiming_unit_index(long unit_index)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
			unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
			match_assert(THIS_FILE, 5959, parent_unit_definition);
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5960, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);
			long child_index;

			if (seat->flags.test(_unit_seat_invisible_bit) || seat->flags.test(_unit_seat_gunner_bit))
			{
				unit_index = unit->object.parent_object_index;
			}

			child_index = parent_unit->object.first_child_object_index;
			while (child_index != NONE)
			{
				unit_datum *child_unit = unit_try_and_get(child_index);

				if (child_unit)
				{
					unit_definition *child_unit_definition = unit_definition_get(child_unit->definition_index);

					if (child_unit_definition->unit.flags.test(_unit_turret_is_primary_gun_bit) && child_unit->object.flags.test(_object_created_with_parent_bit))
					{
						unit_index = child_index;
						break;
					}
				}

				child_index = object_get(child_index)->object.next_object_index;
			}
		}
	}

	return unit_index;
}

bool unit_adjust_first_person_camera(long unit_index, real_vector3d *aiming_vector)
{
	unit_datum *unit = unit_get(unit_index);
	bool adjusted = false;

	if (unit->unit.player_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
		unit_definition const *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
		match_assert(THIS_FILE, 6038, parent_unit_definition);
		unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6039, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

		if (!parent_seat->flags.test(_unit_seat_third_person_camera_bit))
		{
			real_vector3d parent_unit_forward;
			real_vector3d parent_unit_up;
			real_matrix4x3 unit_matrix;

			object_get_orientation(unit->object.parent_object_index, &parent_unit_forward, &parent_unit_up);

			cross_product3d(&parent_unit_up, global_right3d, &unit_matrix.forward);
			if (normalize3d(&unit_matrix.forward) == 0.0f)
			{
				cross_product3d(&parent_unit_up, global_down3d, &unit_matrix.forward);
				normalize3d(&unit_matrix.forward);
			}

			matrix4x3_rotation_from_vectors(&unit_matrix, &unit_matrix.forward, &parent_unit_up);
			matrix4x3_transform_normal(&unit_matrix, aiming_vector, aiming_vector);
			adjusted = true;
		}
	}

	return adjusted;
}

bool unit_clip_vector_to_aiming_screen_bounds(long unit_index, real_vector3d *vector, bool use_looking_screen)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 6073, unit)->unit.animation_storage);
	bool clipped = false;
	real_rectangle2d const *bounds;
	bool needs_clipping;

	match_assert_valid_real_normal3d(THIS_FILE, 6078, vector);

	if (use_looking_screen)
	{
		needs_clipping = unit_animation->flags.test(_unit_animation_looking_with_euler_screen_bit);
		bounds = &unit_animation->looking_screen_bounds;
	}
	else
	{
		needs_clipping = unit_animation->flags.test(_unit_animation_aiming_with_euler_screen_bit);
		bounds = &unit_animation->aiming_screen_bounds;
	}

	if (needs_clipping)
	{
		real_vector3d relative_forward;
		real_vector3d relative_up;
		real_euler_angles2d relative_aiming_angles;
		real_matrix4x3 matrix;

		object_get_orientation(unit_index, &relative_forward, &relative_up);

		if (use_looking_screen)
		{
			real_vector3d relative_left;

			relative_forward = unit->unit.aiming_vector;
			match_assert_valid_real_normal3d(THIS_FILE, 6109, &relative_forward);

			cross_product3d(&relative_up, &relative_forward, &relative_left);
			cross_product3d(&relative_forward, &relative_left, &relative_up);
			if (normalize3d(&relative_up) == 0.0f)
			{
				perpendicular3d(&relative_forward, &relative_up);
				normalize3d(&relative_up);
			}
		}

		match_assert_valid_real_vector3d_axes2(THIS_FILE, 6125, &relative_forward, &relative_up);

		{
			real_vector3d relative_vector;

			matrix4x3_from_point_and_vectors(&matrix, global_origin3d, &relative_forward, &relative_up);
			match_assert_valid_real_matrix4x3(THIS_FILE, 6132, &matrix);

			matrix4x3_inverse_transform_normal(&matrix, vector, &relative_vector);
			match_assert_valid_real_vector3d(THIS_FILE, 6134, &relative_vector);
			euler_angles2d_from_vector3d(&relative_aiming_angles, &relative_vector);
		}

		match_assert_valid_real(THIS_FILE, 6137, relative_aiming_angles.pitch);
		match_assert_valid_real(THIS_FILE, 6138, relative_aiming_angles.yaw);

		if (relative_aiming_angles.yaw < bounds->x0)
		{
			relative_aiming_angles.yaw = bounds->x0;
			clipped = true;
		}
		else if (relative_aiming_angles.yaw > bounds->x1)
		{
			relative_aiming_angles.yaw = bounds->x1;
			clipped = true;
		}

		if (relative_aiming_angles.pitch < bounds->y0)
		{
			relative_aiming_angles.pitch = bounds->y0;
			clipped = true;
		}
		else if (relative_aiming_angles.pitch > bounds->y1)
		{
			relative_aiming_angles.pitch = bounds->y1;
			clipped = true;
		}

		if (clipped)
		{
			real_vector3d relative_vector;

			match_assert_valid_real(THIS_FILE, 6169, relative_aiming_angles.pitch);
			match_assert_valid_real(THIS_FILE, 6170, relative_aiming_angles.yaw);

			vector3d_from_euler_angles2d(&relative_vector, &relative_aiming_angles);
			match_assert_valid_real_vector3d(THIS_FILE, 6173, &relative_vector);
			matrix4x3_transform_normal(&matrix, &relative_vector, vector);
			match_assert_valid_real_vector3d(THIS_FILE, 6175, vector);
		}
	}

	return clipped;
}

long unit_inventory_get_weapon(long unit_index, short inventory_index)
{
	unit_datum *unit = unit_get(unit_index);

	return unit_get_weapon(unit, inventory_index);
}

long unit_get_active_primary_weapon(long unit_index, long *gunner_unit_index_ref)
{
	long result = unit_get_current_primary_weapon(unit_index);

	if (result != NONE)
	{
		if (gunner_unit_index_ref)
		{
			*gunner_unit_index_ref = unit_index;
		}
	}
	else
	{
		unit_datum *unit = unit_get(unit_index);
		long child_object_index = unit->object.first_child_object_index;

		while (child_object_index != NONE)
		{
			object_datum *child_object = object_get(child_object_index);

			if (TEST_BIT(_object_mask_unit, child_object->object.object_identifier.get_type()))
			{
				unit_datum *child_unit = (unit_datum *)child_object;
				struct unit_definition *unit_definition = unit_definition_get(child_unit->definition_index);
				match_assert(THIS_FILE, 6219, unit_definition);

				if (unit_definition->unit.flags.test(_unit_turret_is_primary_gun_bit))
				{
					result = unit_get_active_primary_weapon(child_object_index, gunner_unit_index_ref);
					if (result != NONE)
					{
						break;
					}
				}
			}

			child_object_index = child_object->object.next_object_index;
		}
	}

	return result;
}

bool unit_controllable(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	return unit->unit.flags.test(_unit_controllable_bit);
}

void unit_set_controllable(long unit_index, bool controllable)
{
	unit_datum *unit = unit_get(unit_index);

	unit->unit.flags.set(_unit_controllable_bit, controllable);
}

void unit_set_possessed(long unit_index, bool possessed)
{
	unit_datum *unit = unit_get(unit_index);

	unit->unit.flags.set(_unit_possessed_by_recording_bit, possessed);
}

bool unit_unsuspecting(long unit_index, real_vector3d const *attacker_direction)
{
	unit_datum *unit = unit_try_and_get(unit_index);
	bool unsuspecting = false;

	match_assert(THIS_FILE, 6380, attacker_direction!=NULL);

	if (unit && unit->object.object_identifier.get_type() == _object_type_biped)
	{
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		match_assert(THIS_FILE, 6386, unit_definition);
		string_id current_seat = _string_id_invalid;
		string_id current_state = _string_id_invalid;

		unit_animation_get_seat_and_state(unit_index, &current_seat, &current_state);

		if (unit_definition->unit.flags.test(_unit_never_unsuspecting_bit))
		{
		}
		else if (current_seat == _string_id_asleep)
		{
			unsuspecting = true;
		}
		else
		{
			unsuspecting = dot_product2d((real_vector2d const *)attacker_direction, (real_vector2d const *)&unit->unit.looking_vector) > 0.0f;
		}
	}

	return unsuspecting;
}

bool unit_is_overcharging_weapon(long unit_index)
{
	long weapon_set_index;
	bool overcharged = false;

	for (weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
	{
		long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);

		if (weapon_index != NONE)
		{
			overcharged = overcharged || weapon_overcharged(weapon_index);
		}
	}

	return overcharged;
}

bool unit_does_not_show_readied_weapon(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 6435, unit_definition);

	return unit_definition->unit.flags.test(_unit_does_not_show_readied_weapon_bit);
}

long units_debug_get_next_unit(long unit_index)
{
	long next_unit_index = NONE;

	if (unit_index != NONE)
	{
		c_object_iterator<unit_datum> iterator;

		iterator.begin(_object_mask_unit, 0);
		while (iterator.next())
		{
			if (iterator.get_index() == unit_index)
			{
				break;
			}
		}

		while (iterator.next())
		{
			if (units_debug_can_select_unit(iterator.get_index()))
			{
				next_unit_index = iterator.get_index();
				break;
			}
		}
	}

	if (next_unit_index == NONE)
	{
		c_object_iterator<unit_datum> iterator;

		iterator.begin(_object_mask_unit, 0);
		while (iterator.next())
		{
			if (units_debug_can_select_unit(iterator.get_index()))
			{
				next_unit_index = iterator.get_index();
				break;
			}
		}
	}

	return next_unit_index;
}

long units_debug_get_closest_unit(long unit_index)
{
	long next_unit_index = NONE;
	real next_unit_distance = k_real_max;
	c_object_iterator<unit_datum> iterator;

	iterator.begin(_object_mask_unit, 0);
	while (iterator.next())
	{
		if (iterator.get_index() != unit_index && units_debug_can_select_unit(iterator.get_index()))
		{
			real_point3d current_origin;
			real_point3d other_origin;
			real distance;

			if (unit_index != NONE)
			{
				object_get_origin(unit_index, &current_origin);
				object_get_origin(iterator.get_index(), &other_origin);
				distance = distance3d(&current_origin, &other_origin);
			}
			else
			{
				distance = 0.0f;
			}

			if (distance < next_unit_distance)
			{
				next_unit_index = iterator.get_index();
				next_unit_distance = distance;
			}
		}
	}

	return next_unit_index;
}

void unit_debug_ninja_rope(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	real const length = 25.0f;
	real_point3d point;
	real_vector3d vector;
	collision_result collision;

	unit_get_camera_position(unit_index, &point);
	scale_vector3d(&unit->unit.aiming_vector, length, &vector);

	collision_log_begin_user(THIS_FILE, 6565, _collision_user_debugging);

	if (collision_test_vector(FLAG(_collision_test_structure_bit) | FLAG(_collision_test_back_facing_surfaces_bit), &point, &vector, object_get_ultimate_parent(unit_index), NONE, &collision) &&
		collision.plane.n.k > 0.95f)
	{
		collision.point.z += 0.25f;
		object_set_position(object_get_ultimate_parent(unit_index), &collision.point, NULL, NULL, NULL);
	}

	collision_log_end_user(THIS_FILE, 6574);
}

bool any_unit_is_dangerous(long *dangerous_object_index)
{
	c_object_iterator<unit_datum> iterator;

	iterator.begin(_object_mask_unit, FLAG(_object_header_active_bit));
	while (iterator.next())
	{
		long unit_index = iterator.get_index();
		unit_datum *unit = iterator.get_datum();
		string_id current_state = unit_animation_get_state(unit_index);

		if (unit_action_executing(unit_index, _unit_action_grenade) ||
			unit_action_executing(unit_index, _unit_action_melee_ai) ||
			unit_action_executing(unit_index, _unit_action_melee_player))
		{
			*dangerous_object_index = iterator.get_index();
			return true;
		}

		if (current_state == _string_id_landing_dead || current_state == _string_id_airborne_dead)
		{
			s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 6604, unit)->unit.animation_storage);

			if (!unit_animation->flags.test(_unit_animation_ignore_translation_bit))
			{
				c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 6608, unit)->object.animation_manager);

				if (!animation_manager->paused())
				{
					*dangerous_object_index = iterator.get_index();
					return true;
				}
			}
		}
	}

	return false;
}

bool unit_calculate_is_in_illegal_position(long unit_index)
{
	long ulitimate_parent_object_index = object_get_ultimate_parent(unit_index);
	object_header_datum *object_header = DATUM_GET(object_header_data, ulitimate_parent_object_index, object_header_datum);
	object_datum *object = object_get(ulitimate_parent_object_index);
	bool illegal_position = false;

	if (object_header->cluster_index != NONE &&
		TEST_BIT(object_header->flags, _object_header_active_bit) &&
		TEST_BIT(object_header->flags, _object_header_connected_to_map_bit) &&
		object->object.physics_flags.test(_object_connected_to_physics_bit) &&
		object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(object->object.havok_component_index);
		long rigid_body_index = havok_component->get_object_postion_controlling_rigid_body_index();

		if (rigid_body_index != NONE &&
			!havok_component->get_rigid_body_is_fixed(rigid_body_index) &&
			!havok_component->get_rigid_body_is_keyframed(rigid_body_index))
		{
			real_point3d center_of_mass;

			havok_component->get_rigid_body_center_of_mass(rigid_body_index, &center_of_mass);
			if (collision_test_point(
				FLAG(_collision_test_structure_bit) |
				FLAG(_collision_test_instanced_geometry_bit) |
				FLAG(_collision_test_front_facing_surfaces_bit) |
				FLAG(_collision_test_ignore_invisible_surfaces_bit) |
				FLAG(_collision_test_allow_early_out_bit),
				&center_of_mass, ulitimate_parent_object_index, unit_index))
			{
				illegal_position = true;
			}
		}
	}

	return illegal_position;
}

bool unit_seat_is_driver(long vehicle_index, short seat_index)
{
	unit_datum *vehicle = unit_get(vehicle_index);
	unit_definition *vehicle_definition = unit_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 6811, vehicle_definition);
	bool driver = false;

	if (seat_index >= 0 && seat_index < vehicle_definition->unit.seats.count)
	{
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6816, vehicle_definition)->unit.seats, seat_index, unit_seat);

		driver = seat->flags.test(_unit_seat_driver_bit);
	}

	return driver;
}

bool unit_seat_is_gunner(long vehicle_index, short seat_index)
{
	unit_datum *vehicle = unit_get(vehicle_index);
	unit_definition *vehicle_definition = unit_definition_get(vehicle->definition_index);
	bool gunner = false;

	if (seat_index >= 0 && seat_index < match_assert_return(THIS_FILE, 6833, vehicle_definition)->unit.seats.count)
	{
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6835, vehicle_definition)->unit.seats, seat_index, unit_seat);

		gunner = seat->flags.test(_unit_seat_gunner_bit);
	}

	return gunner;
}

/* new in 2007; the name is made up after the flag */
bool unit_seat_allows_noncombatants(long vehicle_index, short seat_index)
{
	unit_datum *vehicle = unit_get(vehicle_index);
	unit_definition *vehicle_definition = unit_definition_get(vehicle->definition_index);
	bool allows_noncombatants = false;

	if (seat_index >= 0 && seat_index < match_assert_return(THIS_FILE, 6852, vehicle_definition)->unit.seats.count)
	{
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6854, vehicle_definition)->unit.seats, seat_index, unit_seat);

		allows_noncombatants = seat->flags.test(_unit_seat_allow_noncombatants_bit);
	}

	return allows_noncombatants;
}

void unit_update_driver_and_gunner(long parent_object_index)
{
	unit_datum *parent_unit = unit_get(parent_object_index);
	unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
	match_assert(THIS_FILE, 6868, parent_unit_definition);
#ifndef TAG_BUILD
	long original_driver_index = parent_unit->unit.motion_control_unit_index;
#endif
	long pass_index;

	parent_unit->unit.motion_control_unit_index = NONE;
	parent_unit->unit.weapon_control_unit_index = NONE;

	if (parent_unit_definition->unit.flags.test(_unit_turret_receives_parent_gunner_bit)
		&& parent_unit->object.parent_object_index != NONE
		&& parent_unit->unit.actor_index == NONE
		&& TEST_BIT(_object_mask_unit, object_get_type(parent_unit->object.parent_object_index)))
	{
		parent_unit->unit.weapon_control_unit_index = parent_unit->object.parent_object_index;
	}

	for (pass_index = 0; pass_index < k_control_pass_count; pass_index++)
	{
		long child_object_index = parent_unit->object.first_child_object_index;

		while (child_object_index != NONE)
		{
			object_datum *child_object = object_get(child_object_index);

			if (TEST_BIT(_object_mask_unit, child_object->object.object_identifier.get_type()))
			{
				unit_datum *child_unit = (unit_datum *)child_object;

				if (child_unit->unit.parent_seat_index != NONE)
				{
					unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6907, parent_unit_definition)->unit.seats, child_unit->unit.parent_seat_index, unit_seat);
					bool boarding_seat = seat->flags.test(_unit_seat_boarding_bit);

					if (!boarding_seat || seat->flags.test(_unit_seat_boarding_enter_seat_bit))
					{
						bool seat_is_driver = seat->flags.test(_unit_seat_driver_bit);
						bool seat_is_gunner = seat->flags.test(_unit_seat_gunner_bit);
						bool can_control;

						if (seat->flags.test(_unit_seat_player_only_gunner_bit) && child_unit->unit.player_index != NONE)
						{
							seat_is_gunner = true;
						}

						if (pass_index == _control_pass_seated)
						{
							can_control = !boarding_seat && !unit_action_executing(child_object_index, _unit_action_vehicle_ejection);
						}
						else
						{
							can_control = boarding_seat && unit_action_executing(child_object_index, _unit_action_vehicle_board);
						}

						if (boarding_seat && seat->boarding_seat != NONE)
						{
							unit_seat *seat_to_board = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6938, parent_unit_definition)->unit.seats, seat->boarding_seat, unit_seat);

							if (seat_to_board->flags.test(_unit_seat_driver_bit))
							{
								seat_is_driver = true;
							}
							if (seat_to_board->flags.test(_unit_seat_gunner_bit))
							{
								seat_is_gunner = true;
							}
						}

						if (can_control)
						{
							if (seat_is_driver
								&& !parent_unit->unit.flags.test(_unit_actively_controlled_bit)
								&& parent_unit->unit.motion_control_unit_index == NONE)
							{
								parent_unit->unit.motion_control_unit_index = child_object_index;

								if (seat_is_gunner && parent_unit->unit.weapon_control_unit_index == NONE)
								{
									parent_unit->unit.weapon_control_unit_index = child_object_index;
								}
							}
							else if (seat_is_gunner
								&& (parent_unit->unit.weapon_control_unit_index == NONE
									|| parent_unit->unit.weapon_control_unit_index == parent_unit->unit.motion_control_unit_index))
							{
								parent_unit->unit.weapon_control_unit_index = child_object_index;
							}
						}
					}
				}
				else
				{
					unit_definition *child_unit_definition = unit_definition_get(child_unit->definition_index);

					if (child_unit_definition->unit.flags.test(_unit_turret_controls_parent_gunner_bit)
						&& (parent_unit->unit.weapon_control_unit_index == NONE
							|| parent_unit->unit.weapon_control_unit_index == parent_unit->unit.motion_control_unit_index))
					{
						parent_unit->unit.weapon_control_unit_index = child_object_index;
					}
				}

				unit_update_driver_and_gunner(child_object_index);
			}

			child_object_index = child_object->object.next_object_index;
		}
	}

#ifndef TAG_BUILD
	if (original_driver_index != parent_unit->unit.motion_control_unit_index)
	{
		ai_vehicle_handle_driver_change(parent_object_index);
	}
#endif
}

static long unit_create_starting_weapon(long unit_index, starting_weapon_info const *weapon_info, bool infinite_supply)
{
	long weapon_index = NONE;

	if (weapon_info->weapon.index != NONE)
	{
		object_placement_data placement_data;

		object_placement_data_new(&placement_data, weapon_info->weapon.index, unit_index, NULL);
		weapon_index = object_new(&placement_data);
		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

			if (weapon_definition->weapon.magazines.count > 0)
			{
				weapon_set_initial_rounds(weapon_index, 0, weapon_info->rounds_loaded, weapon_info->rounds_total);
			}

			if (infinite_supply)
			{
				weapon->item.flags.set(_item_infinite_supply_bit, true);
			}
		}
	}

	return weapon_index;
}

bool unit_put_away_weapon(long unit_index, short weapon_set_index, bool immediate)
{
	unit_datum *unit = unit_get(unit_index);
	bool success = false;

	match_assert(THIS_FILE, 7646, weapon_set_index>=0 && weapon_set_index<k_unit_weapon_set_count);

	if (unit->unit.current_weapon_set.weapon_indices[weapon_set_index] != NONE
		&& unit->unit.desired_weapon_set.weapon_indices[weapon_set_index] != NONE)
	{
		unit_action_request request;

		unit->unit.desired_weapon_set.weapon_indices[weapon_set_index] = NONE;

		csmemset(&request, 0, sizeof(request));
		request.type = weapon_set_index == _unit_weapon_set_primary ? _unit_action_primary_weapon_switch : _unit_action_secondary_weapon_switch;
		request.weapon_switch.force_immediate_switch = immediate;
		if (unit_action_submit(unit_index, &request))
		{
			if (weapon_set_index != _unit_weapon_set_primary)
			{
				unit_inventory_cycle_weapon_set_identifier(unit_index);
			}
			if (unit->unit.player_index != NONE)
			{
				player_handle_weapon_put_away(unit->unit.player_index, weapon_set_index);
			}
			success = true;
		}
	}

	return success;
}

/* this and the next one are new in 2007, their names are made up */
bool unit_is_in_vehicle(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_datum *parent_unit = unit->object.parent_object_index != NONE ? unit_get(unit->object.parent_object_index) : NULL;

	if (parent_unit && parent_unit->object.object_identifier.get_type() == _object_type_vehicle)
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool unit_is_in_flying_vehicle(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_datum *parent_unit = unit->object.parent_object_index != NONE ? unit_get(unit->object.parent_object_index) : NULL;

	if (parent_unit && parent_unit->object.object_identifier.get_type() == _object_type_vehicle)
	{
		long vehicle_index = unit->object.parent_object_index;
		vehicle_datum *vehicle = vehicle_get(vehicle_index);
		vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

		return vehicle_definition->vehicle.type == _vehicle_type_human_plane || vehicle_definition->vehicle.type == _vehicle_type_alien_fighter;
	}
	else
	{
		return false;
	}
}

bool unit_can_use_weapon_in_seat(long unit_index, long desired_seat, long weapon_index)
{
	unit_datum *unit = unit_get(unit_index);
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	long current_seat;
	bool current_seat_disallows_weapons;
	bool can_use_weapon;

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
		unit_definition const *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
		unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7802, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

		current_seat = parent_seat->label;
		current_seat_disallows_weapons = !parent_seat->flags.test(_unit_seat_allows_weapons_bit);
	}
	else
	{
		current_seat = _string_id_current;
		current_seat_disallows_weapons = false;
	}

	if (desired_seat == NONE || desired_seat == _string_id_current || desired_seat == _string_id_invalid)
	{
		desired_seat = current_seat;
	}

	if (TEST_BIT(_object_mask_vehicle, unit->object.object_identifier.get_type()))
	{
		can_use_weapon = true;
	}
	else if (current_seat_disallows_weapons)
	{
		can_use_weapon = false;
	}
	else
	{
		match_assert(THIS_FILE, 7836, weapon_definition);
		can_use_weapon = unit_animation_test_weapon(unit_index, (string_id)desired_seat, weapon_definition->weapon.weapon_class_name, weapon_definition->weapon.weapon_name);
	}

	if (unit->unit.player_index != NONE && weapon_definition->weapon.flags.test(_weapon_cannot_be_used_by_player_bit))
	{
		can_use_weapon = false;
	}

	return can_use_weapon;
}

short unit_weapon_next_index(long unit_index, long desired_seat, short current_index, short delta)
{
	unit_datum *unit = unit_get(unit_index);
	short selected_weapon_index = NONE;
	bool selected_weapon_must_be_readied = false;
	long selected_weapon_last_used_at_game_time = 0;
	short inventory_index;

	if (current_index == NONE)
	{
		current_index = 0;
	}
	else
	{
		match_assert(THIS_FILE, 8160, current_index>=0 && current_index<k_maximum_weapons_per_unit);
		current_index = (current_index + delta + k_maximum_weapons_per_unit) % k_maximum_weapons_per_unit;
	}

	inventory_index = current_index;
	do
	{
		match_vassert(THIS_FILE, 8167, inventory_index >= 0 && inventory_index < NUMBEROF(unit->unit.weapon_object_indices), "inventory_index >= 0 && inventory_index < _countof(unit->unit.weapon_object_indices)");

		if (unit->unit.weapon_object_indices[inventory_index] != NONE
			&& unit_can_use_weapon_in_seat(unit_index, desired_seat, unit->unit.weapon_object_indices[inventory_index])
			&& inventory_index != unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary])
		{
			long current_weapon_last_used_at_game_time = unit->unit.weapon_last_used_at_game_time[inventory_index];
			bool current_weapon_must_be_readied = weapon_must_be_readied(unit->unit.weapon_object_indices[inventory_index]);
			bool select_weapon = false;

			if (selected_weapon_index == NONE)
			{
				select_weapon = true;
			}
			else if (selected_weapon_must_be_readied)
			{
			}
			else if (current_weapon_must_be_readied)
			{
				select_weapon = true;
			}
			else if (delta == 0)
			{
				select_weapon = current_weapon_last_used_at_game_time > selected_weapon_last_used_at_game_time;
			}

			if (select_weapon)
			{
				selected_weapon_index = inventory_index;
				selected_weapon_last_used_at_game_time = current_weapon_last_used_at_game_time;
				selected_weapon_must_be_readied = current_weapon_must_be_readied;
			}
		}

		if (delta < 0)
		{
			inventory_index = (inventory_index + k_maximum_weapons_per_unit - 1) % k_maximum_weapons_per_unit;
		}
		else
		{
			inventory_index = (inventory_index + 1) % k_maximum_weapons_per_unit;
		}
	}
	while (inventory_index != current_index);

	return selected_weapon_index;
}

static void unit_seat_acceleration_update(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool dead_on_ground;
	real_matrix4x3 origin;
	unit_seat_acceleration acceleration_data;

	unit->unit.flags.set(_unit_acceleration_detach_unit_bit, false);
	unit->unit.flags.set(_unit_acceleration_prevent_actions_bit, false);

	dead_on_ground = unit->object.damage_flags.test(_object_dead_bit) && !unit_is_flying_through_air(unit_index);
	if (unit_get_acceleration_origin_and_data(unit_index, &origin, &acceleration_data) && !dead_on_ground)
	{
		real game_ticks_per_second = (real)game_tick_rate();
		real_vector3d left;
		real_vector3d new_velocity;
		real_vector3d acceleration;
		real x_accel_scale;
		real y_accel_scale;
		real z_accel_scale;

		cross_product3d(&origin.up, &origin.forward, &left);

		new_velocity.i = (origin.position.x - unit->unit.seat_last_position.x) * game_ticks_per_second;
		new_velocity.j = (origin.position.y - unit->unit.seat_last_position.y) * game_ticks_per_second;
		new_velocity.k = (origin.position.z - unit->unit.seat_last_position.z) * game_ticks_per_second;
		acceleration.i = (new_velocity.i - unit->unit.seat_last_velocity.i) * game_ticks_per_second;
		acceleration.j = (new_velocity.j - unit->unit.seat_last_velocity.j) * game_ticks_per_second;
		acceleration.k = (new_velocity.k - unit->unit.seat_last_velocity.k) * game_ticks_per_second;

		unit->unit.seat_desired_acceleration.i = dot_product3d(&acceleration, &origin.forward) * acceleration_data.scale.i;
		unit->unit.seat_desired_acceleration.j = dot_product3d(&acceleration, &left) * acceleration_data.scale.j;
		unit->unit.seat_desired_acceleration.k = dot_product3d(&acceleration, &origin.up) * acceleration_data.scale.k;

		x_accel_scale = fabs(unit->unit.seat_desired_acceleration.i);
		y_accel_scale = fabs(unit->unit.seat_desired_acceleration.j);
		z_accel_scale = fabs(unit->unit.seat_desired_acceleration.k);

		if (acceleration_data.action_limit > 0.0f
			&& (x_accel_scale > acceleration_data.action_limit
				|| y_accel_scale > acceleration_data.action_limit
				|| z_accel_scale > acceleration_data.action_limit))
		{
			unit->unit.flags.set(_unit_acceleration_prevent_actions_bit, true);
		}

		if (acceleration_data.attachment_limit > 0.0f
			&& unit->object.parent_object_index != NONE
			&& unit->unit.parent_seat_index != NONE)
		{
			if (game_is_multiplayer() && game_is_predicted())
			{
			}
			else if (x_accel_scale > acceleration_data.attachment_limit
				|| y_accel_scale > acceleration_data.attachment_limit
				|| z_accel_scale > acceleration_data.attachment_limit)
			{
				unit->unit.flags.set(_unit_acceleration_detach_unit_bit, true);
			}
		}

		unit->unit.seat_last_position = origin.position;
		unit->unit.seat_last_velocity = new_velocity;
	}
	else
	{
		unit->unit.seat_desired_acceleration.k = 0.0f;
		unit->unit.seat_desired_acceleration.j = 0.0f;
		unit->unit.seat_desired_acceleration.i = 0.0f;
	}

	{
		real old_weight = 0.7f;
		real new_weight = 0.3f;

		if (unit->unit.flags.test(_unit_acceleration_clear_bit))
		{
			old_weight = 0.95f;
			new_weight = 0.05f;
			unit->unit.flags.set(_unit_acceleration_clear_bit, false);
		}

		unit->unit.seat_acceleration.i = old_weight * unit->unit.seat_acceleration.i + new_weight * unit->unit.seat_desired_acceleration.i;
		unit->unit.seat_acceleration.j = old_weight * unit->unit.seat_acceleration.j + new_weight * unit->unit.seat_desired_acceleration.j;
		unit->unit.seat_acceleration.k = old_weight * unit->unit.seat_acceleration.k + new_weight * unit->unit.seat_desired_acceleration.k;
	}
}

void unit_toss_item(long unit_index, long item_index, string_id drop_marker, real toss_scale)
{
	unit_datum *unit = unit_get(unit_index);
	item_datum *item = item_get(item_index);

	if (drop_marker == _string_id_invalid || drop_marker == _string_id_empty_string)
	{
		object_marker marker;

		if (object_get_markers_by_string_id(unit_index, _string_id_drop, &marker, 1))
		{
			drop_marker = _string_id_drop;
		}
		else
		{
			drop_marker = _string_id_right_hand;
		}
	}

	object_attach_to_marker(unit_index, drop_marker, item_index, _string_id_empty_string);
	object_detach(item_index);
	item_maintain_z_up(item_index);

	{
		real_vector3d unit_velocity;
		real_vector3d item_velocity;
		real toss_velocity = (_real_random_range(get_random_seed_address(), "item-toss-magnitude", THIS_FILE, 8625, 0.8f, 1.2f));

		item->object.translational_velocity = *global_zero_vector3d;
		item->object.angular_velocity = *global_zero_vector3d;

		_random_vector_in_cone3d(get_random_seed_address(), "item-toss-vector", THIS_FILE, 8630, &unit->unit.aiming_vector, 0.0f, (_pi / 8.0f) * toss_scale, &item_velocity);
		scale_vector3d(&item_velocity, toss_scale * toss_velocity, &item_velocity);

		object_get_velocities(unit_index, &unit_velocity, NULL);
		add_vectors3d(&item_velocity, &unit_velocity, &item_velocity);

		if (!unit->object.physics_flags.test(_object_was_in_local_physics_bit))
		{
			limit3d(&item_velocity, k_maximum_tossed_item_speed);
		}

		item->item.ignore_object_index = unit_index;
		item_accelerate(item_index, &item_velocity, false);
	}

	{
		real_point3d center_of_mass;

		if (object_force_inside_bsp(item_index, object_get_center_of_mass(unit_index, &center_of_mass), unit_index))
		{
		}
#ifndef TAG_BUILD
		else if (simulation_query_object_is_predicted(item_index))
		{
		}
#endif
		else if (game_is_campaign())
		{
			object_delete(item_index);
		}
	}
}

static void unit_melee_sound(long unit_index, long damage_definition_index, c_global_material_type material_type, real_point3d const *position, real_vector3d const *normal)
{
	long weapon_index = unit_get_current_primary_weapon(unit_index);

	if (weapon_index != NONE && weapon_is_melee_only(weapon_index))
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

		if (weapon_definition->object.material_effects.index != NONE)
		{
			long parent_object_index = object_get_ultimate_parent(weapon_index);
			object_datum *parent_object = object_get(parent_object_index);

			material_effect_new(weapon_definition->object.material_effects.index, unit_index, _material_effect_impact, _small_sweetener, material_type, position, &parent_object->object.forward, normal, &parent_object->object.location, 1.0f);
		}
	}
	else
	{
		s_global_material_definition *material = global_get_material(material_type);
		match_assert(THIS_FILE, 8992, material);
		tag_reference *melee_sound_reference = &material->sweeteners.melee_sound;
		tag_reference *melee_effect_reference = &material->sweeteners.melee_effect;

		if (melee_sound_reference->index != NONE)
		{
			object_impulse_sound_new(unit_index, melee_sound_reference->index, NONE, global_origin3d, global_forward3d, 1.0f);
		}

		if (melee_effect_reference->index != NONE)
		{
			error(_error_silent, "melee effects are not implemented, let a programmer know you want to use them");
		}

		if (damage_definition_index != NONE)
		{
			s_damage_effect_definition *damage_effect_definition = damage_effect_definition_get(damage_definition_index);
			match_assert(THIS_FILE, 9012, damage_effect_definition);

			if (damage_effect_definition->sound.index != NONE)
			{
				object_impulse_sound_new(unit_index, damage_effect_definition->sound.index, NONE, global_origin3d, global_forward3d, 1.0f);
			}
		}
	}
}

void unit_cause_ai_melee_attack(long unit_index, short melee_type)
{
	if (!game_is_predicted())
	{
		unit_datum *unit = unit_get(unit_index);
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		long damage_definition_index;

		switch (melee_type)
		{
		case _unit_melee_landing:
			damage_definition_index = unit_definition->unit.landing_melee_damage.index;
			break;
		case _unit_melee_flurry:
			damage_definition_index = unit_definition->unit.flurry_melee_damage.index;
			break;
		default:
			damage_definition_index = unit_definition->unit.melee_damage.index;

#ifndef TAG_BUILD
			if (unit->unit.actor_index != NONE)
			{
				character_weapon_properties *weapon_properties = actor_weapon_properties_get(unit->unit.actor_index);

				if (weapon_properties && weapon_properties->melee_damage.index != NONE)
				{
					damage_definition_index = weapon_properties->melee_damage.index;
				}
			}
#endif

			if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
			{
				unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
				::unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
				unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 9068, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

				if (parent_seat->flags.test(_unit_seat_boarding_bit))
				{
					damage_definition_index = unit_definition->unit.boarding_melee_damage.index;
				}
			}
			else
			{
				long current_weapon_index = unit_get_current_primary_weapon(unit_index);

				if (current_weapon_index != NONE)
				{
					weapon_datum *weapon = weapon_get(current_weapon_index);
					weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

					if (weapon_definition->weapon.flags.test(_weapon_non_players_use_melee_damage_bit))
					{
						damage_definition_index = weapon_definition->weapon.melee_attack_damage.index;
					}
				}
			}
			break;
		}

		if (damage_definition_index != NONE)
		{
			real_point3d melee_origin;
			real_vector3d melee_direction = unit->object.forward;

			switch (melee_type)
			{
			case _unit_melee_landing:
				object_get_origin(unit_index, &melee_origin);
				point_from_line3d(&melee_origin, global_up3d, 0.1f, &melee_origin);
				break;
			case _unit_melee_default:
				{
					object_marker marker;

					if (object_get_markers_by_string_id(unit_index, _string_id_melee, &marker, 1) == 1)
					{
						collision_result collision;

						melee_origin = marker.matrix.position;
						melee_direction = marker.matrix.forward;

						collision_log_begin_user(THIS_FILE, 9120, _collision_user_bipeds);

						if (collision_test_line(_collision_test_for_melee_obstruction_flags, &unit->object.bounding_sphere_center, &melee_origin, unit_index, NONE, &collision))
						{
							melee_origin = unit->object.bounding_sphere_center;
						}

						collision_log_end_user(THIS_FILE, 9129);
						break;
					}
					else
					{
						do {} while (0);
					}
				}
			default:
				melee_origin = unit->object.bounding_sphere_center;
				break;
			}

			{
				long primary_damage_object_index = NONE;
				s_damage_data damage_data;

				damage_data_new(&damage_data, damage_definition_index);
				object_get_location(unit_index, &damage_data.location);
				damage_compute_damage_owner_from_object_index(unit_index, &damage_data.damage_owner);
				damage_data.damage_reporting_info = damage_reporting_info_build(_damage_reporting_type_melee, _damage_reporting_modifier_none);
				damage_data.origin = melee_origin;
				damage_data.epicenter = unit->object.bounding_sphere_center;
				damage_data.damage_creating_object_index = unit_index;
				damage_data.area_of_effect_forward = melee_direction;
				primary_damage_object_index = area_of_effect_cause_damage(&damage_data, unit_index);

				if (primary_damage_object_index != NONE)
				{
					damage_data.global_material_type = object_get_default_material(primary_damage_object_index);
				}

				if (global_get_material(damage_data.global_material_type))
				{
					unit_melee_sound(unit_index, damage_definition_index, damage_data.global_material_type, &melee_origin, global_up3d);
				}
			}
		}
	}
}

void unit_cause_player_melee_damage(long unit_index, long damage_definition_index, s_unit_player_melee_damage_target const *damage_target)
{
	unit_datum *unit = unit_get(unit_index);
	s_damage_data damage_data;

	match_assert(THIS_FILE, 9515, damage_target);

	damage_data_new(&damage_data, damage_definition_index);
	damage_data.damage_reporting_info = damage_target->damage_reporting_info;
	damage_data.damage_creating_object_index = unit_index;
	damage_data.flags |= FLAG(_damage_area_of_effect_bit);
	damage_data.location = unit->object.location;
	damage_compute_damage_owner_from_object_index(unit_index, &damage_data.damage_owner);
	unit_get_head_position(unit_index, &damage_data.origin);
	damage_data.epicenter = unit->object.bounding_sphere_center;
	damage_data.direction = unit->unit.aiming_vector;
	damage_data.aoe_force_direction = unit->unit.aiming_vector;
	damage_data.global_material_type = damage_target->global_material_type;
	damage_data.scale = damage_target->scale;

	if (damage_target->object_index != NONE)
	{
		object_datum *target_object = object_get(damage_target->object_index);

		if (target_object->object.object_identifier.get_type() == _object_type_machine)
		{
			machine_try_to_open_with_damage(damage_target->object_index);
		}

		object_cause_damage_simple(&damage_data, damage_target->object_index);
	}
	else if (damage_target->breakable_surface_index != NONE)
	{
		breakable_surface_damage(damage_target->instanced_geometry_instance_index, damage_target->breakable_surface_index, &damage_data, damage_target->surface_index);
	}

	unit_arbiter_set_active_camouflage(unit_index, false);
}

/* it is empty in the tools */
void unit_start_running_blindly(long unit_index)
{
#ifndef TAG_BUILD
	unit_datum *unit = unit_get(unit_index);

	if (!unit->unit.flags.test(_unit_running_blindly_bit))
	{
		real_vector3d initial_run_vector;
		real angle_deviation;

		unit->unit.flags.set(_unit_running_blindly_bit, true);

		if (unit->unit.actor_index != NONE && actor_get_running_blind_vector(unit->unit.actor_index, &initial_run_vector))
		{
			unit->unit.run_blindly_angle = 0.0f;
			angle_deviation = 25.0f * k_degrees_to_radians;
		}
		else
		{
			real_euler_angles2d angles;

			euler_angles2d_from_vector3d(&angles, &unit->object.forward);

			if (angles.yaw > _pi)
			{
				angles.yaw -= 2.0f * _pi;
			}

			unit->unit.run_blindly_angle = angles.yaw;
			angle_deviation = 100.0f * k_degrees_to_radians;
		}

		unit->unit.run_blindly_angle += _real_random_range(get_random_seed_address(), "run-blindly-angle", THIS_FILE, 9707, -angle_deviation, angle_deviation);
	}
#endif
}

void unit_stop_running_blindly(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	unit->unit.flags.set(_unit_running_blindly_bit, false);
}

static void unit_flame_to_death(long unit_index)
{
	if (!game_is_predicted())
	{
		unit_datum *unit = unit_get(unit_index);
		s_game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, s_game_globals_falling_damage);

		unit_stop_running_blindly(unit_index);
		unit->unit.flags.set(_unit_ignore_hard_pings_bit, false);
		unit->object.damage_flags.set(_object_cannot_take_damage_bit, false);

		if (falling_damage && falling_damage->flaming_death_damage.index != NONE)
		{
			object_datum *attacker_object = object_try_and_get(unit->unit.flaming_death_attacker_object_index);
			s_damage_data damage;

			damage_data_new(&damage, falling_damage->flaming_death_damage.index);
			object_cause_damage_simple(&damage, unit_index);
		}

		if (!unit->object.damage_flags.test(_object_dead_bit))
		{
			error(_error_silent, "WARNING: %s tried to die from flaming to death but couldn't", tag_name_strip_path(tag_get_name(unit->definition_index)));
			unit->object.damage_flags.set(_object_die_act_of_god_bit, true);
			object_wake(unit_index);
		}
	}
}

static void unit_correct_dual_wield_state(long unit_index)
{
	match_assert(THIS_FILE, 11048, unit_index != NONE);

	if (unit_is_dual_wielding(unit_index))
	{
		long primary_weapon_index = unit_get_current_primary_weapon(unit_index);
		long secondary_weapon_index = unit_get_current_secondary_weapon(unit_index);

		match_assert(THIS_FILE, 11055, primary_weapon_index != NONE);
		match_assert(THIS_FILE, 11056, secondary_weapon_index != NONE);

		if (!weapon_can_be_dual_wielded(primary_weapon_index) || !weapon_can_be_dual_wielded(secondary_weapon_index))
		{
			unit_action_submit(unit_index, _unit_action_secondary_weapon_drop);
		}
	}
}

void unit_set_prefer_tight_camera_track(long unit_index, bool setting)
{
	unit_datum *unit = unit_try_and_get(unit_index);

	if (unit)
	{
		unit->unit.flags.set(_unit_desires_tight_camera_track_bit, setting);
	}
}

bool unit_desires_tight_camera_track(long unit_index)
{
	bool result = false;
	unit_datum *unit = unit_try_and_get(unit_index);

	if (unit)
	{
		result = unit->unit.flags.test(_unit_desires_tight_camera_track_bit);
	}

	return result;
}

void c_multi_unit_passenger_iterator::begin(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool continue_iterating;

	/* start at the unit that the others were created with */
	do
	{
		continue_iterating = false;

		if (unit->object.parent_object_index != NONE && unit->object.flags.test(_object_created_with_parent_bit))
		{
			object_datum *object = object_get(unit->object.parent_object_index);

			if (FLAG(object->object.object_identifier.get_type()) & _object_mask_unit)
			{
				unit_index = unit->object.parent_object_index;
				unit = unit_get(unit_index);
				continue_iterating = true;
			}
		}
	}
	while (continue_iterating);

	m_primary_unit_index = unit_index;
	m_current_unit_index = m_primary_unit_index;
	m_next_child_index = unit->object.first_child_object_index;
}

bool c_multi_unit_passenger_iterator::next()
{
	bool result = false;

	if (m_primary_unit_index == m_current_unit_index)
	{
		while (m_next_child_index != NONE)
		{
			long child_object_index = m_next_child_index;
			object_datum *child_object = object_get(child_object_index);

			m_next_child_index = child_object->object.next_object_index;

			if (FLAG(child_object->object.object_identifier.get_type()) & _object_mask_unit)
			{
				unit_datum *child_unit = (unit_datum *)child_object;

				result = true;
				m_passenger_unit_index = child_object_index;
				m_passenger_seat_index = child_unit->unit.parent_seat_index;
				m_passenger_parent_unit_index = child_object->object.parent_object_index;
				break;
			}
		}

		if (!result)
		{
			unit_datum *unit = unit_get(m_primary_unit_index);
			long child_unit_index = unit->object.first_child_object_index;

			while (child_unit_index != NONE)
			{
				object_datum *object = object_get(child_unit_index);

				if ((FLAG(object->object.object_identifier.get_type()) & _object_mask_unit) &&
					object->object.flags.test(_object_created_with_parent_bit))
				{
					break;
				}

				child_unit_index = object->object.next_object_index;
			}

			m_current_unit_index = child_unit_index;

			if (m_current_unit_index != NONE)
			{
				unit_datum *current_unit = unit_get(m_current_unit_index);

				m_next_child_index = current_unit->object.first_child_object_index;
			}
		}
	}

	if (m_primary_unit_index != m_current_unit_index)
	{
		while (m_current_unit_index != NONE)
		{
			while (m_next_child_index != NONE)
			{
				long child_object_index = m_next_child_index;
				object_datum *child_object = object_get(child_object_index);

				m_next_child_index = child_object->object.next_object_index;

				if (FLAG(child_object->object.object_identifier.get_type()) & _object_mask_unit)
				{
					unit_datum *child_unit = (unit_datum *)child_object;

					result = true;
					m_passenger_unit_index = child_object_index;
					m_passenger_seat_index = child_unit->unit.parent_seat_index;
					m_passenger_parent_unit_index = child_object->object.parent_object_index;
					break;
				}
			}

			if (!result)
			{
				unit_datum *current_unit = unit_get(m_current_unit_index);
				long child_unit_index = current_unit->object.next_object_index;

				while (child_unit_index != NONE)
				{
					object_datum *object = object_get(child_unit_index);

					if ((FLAG(object->object.object_identifier.get_type()) & _object_mask_unit) &&
						object->object.flags.test(_object_created_with_parent_bit))
					{
						break;
					}

					child_unit_index = object->object.next_object_index;
				}

				m_current_unit_index = child_unit_index;

				if (m_current_unit_index != NONE)
				{
					current_unit = unit_get(m_current_unit_index);
					m_next_child_index = current_unit->object.first_child_object_index;
				}
			}
			else
			{
				break;
			}
		}
	}

	return result;
}

void unit_set_predicted_vehicle(long unit_index, long vehicle_index, short seat_index)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 10262, game_is_predicted());
#ifndef TAG_BUILD
	match_assert(THIS_FILE, 10264, simulation_query_object_is_predicted(unit_index));
#endif

	if (vehicle_index == NONE)
	{
		match_assert(THIS_FILE, 10268, seat_index==NONE);
	}
	else
	{
		unit_datum *parent_unit = unit_get(vehicle_index);
		unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
		match_assert(THIS_FILE, 10274, parent_unit_definition);

		match_assert(THIS_FILE, 10276, seat_index>=0 && seat_index<parent_unit_definition->unit.seats.count);
	}

	unit->unit.predicted_vehicle_index = vehicle_index;
	unit->unit.predicted_seat_index = seat_index;
	unit_update_predicted_vehicle(unit_index);
}

void unit_set_predicted_controller(long unit_index, long player_index, long simulation_actor_index)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 10299, game_is_predicted());
#ifndef TAG_BUILD
	match_assert(THIS_FILE, 10301, simulation_query_object_is_predicted(unit_index));
#endif
	match_assert(THIS_FILE, 10303, player_index==NONE || simulation_actor_index==NONE);

	unit->unit.predicted_player_index = player_index;
	unit->unit.predicted_simulation_actor_index = simulation_actor_index;
	unit_update_predicted_controller(unit_index);
}

void unit_active_camouflage_enable(long unit_index, real transition_time, bool super_camouflage)
{
	unit_datum *unit = unit_get(unit_index);

	unit->unit.flags.set(_unit_active_camouflaged_bit, true);

	if (super_camouflage)
	{
		unit->unit.flags.set(_unit_super_camouflaged_bit, true);
	}

	unit->unit.active_camouflage_regrowth = transition_time * 0.25f;
#ifndef TAG_BUILD
	simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_active_camouflage_bit));
#endif
}

void unit_active_camouflage_disable(long unit_index, real transition_time)
{
	unit_datum *unit = unit_get(unit_index);

	unit->unit.flags.set(_unit_active_camouflaged_bit, false);
	unit->unit.flags.set(_unit_super_camouflaged_bit, false);
	unit->unit.active_camouflage_regrowth = transition_time * 0.25f;
#ifndef TAG_BUILD
	simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_active_camouflage_bit));
#endif
}

void unit_active_camouflage_ding(long unit_index, real ding_amount, real transition_time)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.arbiter_active_camouflage_state != _arbiter_active_camouflage_ready)
	{
		unit_arbiter_set_active_camouflage(unit_index, false);
	}
	else
	{
		if (transition_time == 0.0f)
		{
			transition_time = 0.25f;
		}

		unit->unit.active_camouflage_regrowth = MIN(transition_time, unit->unit.active_camouflage_regrowth);
		unit->unit.active_camouflage = unit->unit.active_camouflage - ding_amount;

		if (unit->unit.flags.test(_unit_active_camouflaged_bit) && unit->unit.active_camouflage < MINIMUM_ACTIVE_CAMOUFLAGE)
		{
			unit->unit.active_camouflage = MINIMUM_ACTIVE_CAMOUFLAGE;
		}

#ifndef TAG_BUILD
		simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_active_camouflage_bit));
#endif

	}
}

/* The result is always false, whether an occupant was evicted or not. */
bool unit_evict_parent_seat_occupant(long unit_index, bool kill_occupant, bool immediate)
{
	unit_datum *unit = unit_get(unit_index);
	bool success = false;

	if (unit->object.parent_object_index != NONE)
	{
		object_datum *parent_object = object_get(unit->object.parent_object_index);

		if (FLAG(parent_object->object.object_identifier.get_type()) & _object_mask_unit)
		{
			long parent_unit_index = unit->object.parent_object_index;
			unit_datum *parent_unit = (unit_datum *)parent_object;
			unit_definition const *parent_unit_definition = unit_definition_get(parent_unit->definition_index);

			if (unit->unit.parent_seat_index != NONE)
			{
				match_assert(THIS_FILE, 10738, parent_unit_definition);
				unit_seat *seat_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10740, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);
				match_assert(THIS_FILE, 10741, seat_definition);

				if (seat_definition->boarding_seat != NONE)
				{
					long occupant_index = unit_seat_get_occupant(unit->object.parent_object_index, seat_definition->boarding_seat);

					if (occupant_index != NONE && occupant_index != unit_index)
					{
						unit_action_request ejection_request;

						ejection_request.type = _unit_action_vehicle_ejection;
						ejection_request.vehicle_ejection.kill = kill_occupant;
						ejection_request.vehicle_ejection.immediate = immediate;
						success = unit_action_submit(occupant_index, &ejection_request);
					}
				}
			}

			if (success)
			{
				unit_update_driver_and_gunner(parent_unit_index);
			}
		}
	}

	return false;
}

void unit_reset_seat_acceleration_data(long unit_index)
{
	unit_datum *unit;
	real_matrix4x3 origin;
	unit_seat_acceleration acceleration_data;

	match_assert(THIS_FILE, 10774, unit_index!=NONE);

	unit = unit_get(unit_index);

	if (unit_get_acceleration_origin_and_data(unit_index, &origin, &acceleration_data))
	{
		unit->unit.seat_last_position.x = origin.position.x;
		unit->unit.seat_last_position.y = origin.position.y;
		unit->unit.seat_last_position.z = origin.position.z;
	}

	unit->unit.seat_last_velocity.i = 0.0f;
	unit->unit.seat_last_velocity.j = 0.0f;
	unit->unit.seat_last_velocity.k = 0.0f;
}

bool unit_acceleration_prevent_action(long unit_index)
{
	unit_datum *unit;

	match_assert(THIS_FILE, 10850, unit_index!=NONE);

	unit = unit_get(unit_index);

	return unit->unit.flags.test(_unit_acceleration_prevent_actions_bit);
}

void unit_seat_try_opening(long unit_index, long seat_index, bool immediate, bool start_only)
{
	if (unit_index != NONE && seat_index != NONE)
	{
		unit_datum *parent_unit = unit_get(unit_index);
		unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
		match_assert(THIS_FILE, 10928, parent_unit_definition);
		unit_seat *seat_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10930, parent_unit_definition)->unit.seats, seat_index, unit_seat);

		if (seat_definition->flags.test(_unit_seat_occupant_causes_open_close_bit))
		{
			unit_action_request request;

			csmemset(&request, 0, sizeof(request));
			request.type = _unit_action_open;
			request.vehicle_open_or_close.immediate = immediate;
			request.vehicle_open_or_close.startup_only = start_only;
			unit_action_submit(unit_index, &request);
		}
	}
}

void unit_seat_try_closing(long unit_index, long seat_index, bool immediate, bool start_only)
{
	if (unit_index != NONE && seat_index != NONE)
	{
		unit_datum *parent_unit = unit_get(unit_index);
		unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
		match_assert(THIS_FILE, 10958, parent_unit_definition);
		unit_seat *seat_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10960, parent_unit_definition)->unit.seats, seat_index, unit_seat);

		if (seat_definition->flags.test(_unit_seat_occupant_causes_open_close_bit))
		{
			unit_action_request request;

			csmemset(&request, 0, sizeof(request));
			request.type = _unit_action_close;
			request.vehicle_open_or_close.immediate = immediate;
			request.vehicle_open_or_close.startup_only = start_only;
			unit_action_submit(unit_index, &request);
		}
	}
}

real unit_get_weapon_dual_error_theta(long unit_index, long weapon_index)
{
	real theta = 1.0f;

	if (unit_index != NONE && weapon_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit_get_current_primary_weapon(unit_index) == weapon_index)
		{
			if (unit->unit.secondary_fire_timer > 0)
			{
				real secondary_fire_time = game_ticks_to_seconds(unit->unit.secondary_fire_timer);

				theta = secondary_fire_time / k_fire_timer_length;
				theta = PIN(theta, 0.0f, 1.0f);
			}
			else
			{
				theta = 0.0f;
			}
		}
		else
		{
			if (unit->unit.primary_fire_timer > 0)
			{
				real primary_fire_time = game_ticks_to_seconds(unit->unit.primary_fire_timer);

				theta = primary_fire_time / k_fire_timer_length;
				theta = PIN(theta, 0.0f, 1.0f);
			}
			else
			{
				theta = 0.0f;
			}
		}
	}

	return theta;
}

static void unit_update_vision_mode(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.player_index != NONE && game_is_campaign())
	{
		player_datum *player = player_get(unit->unit.player_index);

		if (player->configuration.appearance.player_character_type == _player_character_type_dervish || ice_cream_flavor_available(_ice_cream_flavor_envy))
		{
			if (TEST_BIT_64(unit->unit.control_flags, _unit_control_vision_mode_bit))
			{
				if (unit->unit.arbiter_active_camouflage_state != _arbiter_active_camouflage_active)
				{
					unit_arbiter_set_active_camouflage(unit_index, true);
				}
				unit->unit.flags.toggle(_unit_vision_mode_on_bit);
			}

			if (unit->unit.arbiter_active_camouflage_timer > 0)
			{
				unit->unit.arbiter_active_camouflage_timer -= 1;
				if (unit->unit.arbiter_active_camouflage_timer == 0)
				{
					switch (unit->unit.arbiter_active_camouflage_state)
					{
					case _arbiter_active_camouflage_active:
						unit_arbiter_set_active_camouflage(unit_index, false);
						break;
					case _arbiter_active_camouflage_recharging:
						unit_arbiter_active_camouflage_play_sound(unit_index, _active_camouflage_sound_ready);
						unit->unit.arbiter_active_camouflage_state = _arbiter_active_camouflage_ready;
						break;
					}
				}
			}
		}
		else
		{
			if (TEST_BIT_64(unit->unit.control_flags, _unit_control_vision_mode_bit))
			{
				if (unit->unit.flags.test(_unit_integrated_light_on_bit))
				{
					unit_arbiter_active_camouflage_play_sound(unit_index, _active_camouflage_sound_flashlight_on);
					unit->unit.flags.set(_unit_integrated_light_on_bit, false);
				}
				else
				{
					unit_arbiter_active_camouflage_play_sound(unit_index, _active_camouflage_sound_flashlight_off);
					unit->unit.flags.set(_unit_integrated_light_on_bit, true);
					unit->unit.integrated_light_battery = 4.0f;
				}
			}

			if (unit->unit.flags.test(_unit_integrated_light_on_bit))
			{
				if (unit->unit.integrated_light_battery > 0.0f)
				{
					unit->unit.integrated_light_battery -= game_tick_length();
					if (unit->unit.integrated_light_battery <= 0.0f)
					{
						unit->unit.integrated_light_battery = 0.0f;
					}
				}

				if (unit->object.parent_object_index != NONE || unit->object.damage_flags.test(_object_dead_bit)
					|| (!game_can_use_flashlights() && unit->unit.integrated_light_battery == 0.0f))
				{
					unit->unit.flags.set(_unit_integrated_light_on_bit, false);
				}

				if (unit->unit.integrated_light_power != 1.0f)
				{
					unit->unit.integrated_light_power += 1.0f / game_seconds_to_ticks_round(0.2f);
					if (unit->unit.integrated_light_power > 1.0f)
					{
						unit->unit.integrated_light_power = 1.0f;
					}
				}
			}
			else if (unit->unit.integrated_light_power != 0.0f)
			{
				if ((unit->unit.integrated_light_power -= 1.0f / game_seconds_to_ticks_round(0.8f)) < 0.0f)
				{
					unit->unit.integrated_light_power = 0.0f;
				}
			}
		}
	}
}

static bool unit_update_seats(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition const *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 1714, unit_definition);
	bool awake = false;

	if (!unit_definition->unit.flags.test(_unit_simple_creature_bit))
	{
		unit_update_predicted_vehicle(unit_index);
		unit_seat_acceleration_update(unit_index);

		if (unit->unit.flags.test(_unit_acceleration_detach_unit_bit)
			&& !game_is_predicted()
			&& unit->object.parent_object_index != NONE
			&& unit->unit.parent_seat_index != NONE)
		{
			unit->unit.flags.set(_unit_acceleration_detach_unit_bit, false);
			unit_action_submit(unit_index, _unit_action_vehicle_exit_immediate);
		}

		for (long powered_seat_index = 0; powered_seat_index < unit_definition->unit.powered_seats.count; powered_seat_index++)
		{
			powered_seat_definition *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1742, unit_definition)->unit.powered_seats, powered_seat_index, powered_seat_definition);
			bool powered = false;

			switch (powered_seat_index)
			{
			case _powered_seat_driver:
				powered = unit->unit.motion_control_unit_index != NONE || unit->unit.flags.test(_unit_actively_controlled_bit);
				break;
			case _powered_seat_gunner:
				powered = unit->unit.weapon_control_unit_index != NONE
					&& unit->unit.weapon_control_unit_index != unit->unit.motion_control_unit_index;
				break;
			}

			if (unit->object.damage_flags.test(_object_dead_bit))
			{
				powered = false;
			}

			if (powered)
			{
				if (unit->unit.seat_power[powered_seat_index] != 1.0f)
				{
					if (seat->powerup_time > 0.0f)
					{
						unit->unit.seat_power[powered_seat_index] += 1.0f / game_seconds_to_ticks_real(seat->powerup_time);
					}
					else
					{
						unit->unit.seat_power[powered_seat_index] = 1.0f;
					}

					if (unit->unit.seat_power[powered_seat_index] > 1.0f)
					{
						unit->unit.seat_power[powered_seat_index] = 1.0f;
					}
					awake = true;
				}
			}
			else
			{
				if (unit->unit.seat_power[powered_seat_index] != 0.0f)
				{
					if (seat->powerup_time > 0.0f)
					{
						/* an original bug: powerdown_time is meant, which nothing reads */
						unit->unit.seat_power[powered_seat_index] -= 1.0f / game_seconds_to_ticks_real(seat->powerup_time);
					}
					else
					{
						unit->unit.seat_power[powered_seat_index] = 0.0f;
					}

					if (unit->unit.seat_power[powered_seat_index] < 0.0f)
					{
						unit->unit.seat_power[powered_seat_index] = 0.0f;
					}
					awake = true;
				}
			}
		}
	}

	return awake;
}

static bool unit_update_aiming(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	bool awake = false;

	unit_verify_vectors(unit_index, "unit-update-aiming");

	if (!unit_definition->unit.flags.test(_unit_has_no_aiming_bit) && !unit->object.damage_flags.test(_object_dead_bit))
	{
		real_vector3d last_aiming_vector = unit->unit.aiming_vector;
		real_vector3d last_looking_vector = unit->unit.looking_vector;
		real modifier = unit->unit.aiming_speed == _unit_aiming_speed_casual ? unit_definition->unit.casual_aiming_modifier : 1.0f;
		s_unit_animation *unit_animation_datum = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1831, unit)->unit.animation_storage);

		{
			real angular_velocity_limit = modifier * unit_definition->unit.aiming_velocity_maximum;
			real angular_acceleration_limit = modifier * unit_definition->unit.aiming_acceleration_maximum;
			real aiming_change;
			real horizontal_aiming_change;

			if (angular_velocity_limit == 0.0f && angular_acceleration_limit == 0.0f)
			{
				match_assert_valid_real_normal3d(THIS_FILE, 1842, &unit->unit.desired_aiming_vector);
				unit->unit.aiming_vector = unit->unit.desired_aiming_vector;
				if (unit_should_clip_to_aiming_bounds(unit_index))
				{
					unit_clip_vector_to_aiming_screen_bounds(unit_index, &unit->unit.aiming_vector, false);
				}
				unit->unit.aiming_velocity = *global_zero_vector3d;
				unit_verify_vectors(unit_index, "unit-update-aim-set");
			}
			else if (unit_animation_datum->flags.test(_unit_animation_aiming_with_euler_screen_bit))
			{
				real_matrix4x3 object_matrix;

				object_matrix.scale = 1.0f;
				object_get_orientation(unit_index, &object_matrix.forward, &object_matrix.up);
				cross_product3d(&object_matrix.up, &object_matrix.forward, &object_matrix.left);
				object_matrix.position = *global_origin3d;
				unit_euler_aiming_update(&object_matrix, &unit->unit.aiming_vector, &unit->unit.desired_aiming_vector, game_tick_length(),
					&unit->unit.aiming_velocity, &unit_animation_datum->aiming_screen_bounds, angular_velocity_limit, angular_acceleration_limit);
				unit_verify_vectors(unit_index, "unit-update-aim-euler");
			}
			else
			{
				angular_accelerate_to_position(&unit->unit.aiming_vector, &unit->unit.desired_aiming_vector, game_tick_length(),
					&unit->unit.aiming_velocity, angular_velocity_limit, angular_acceleration_limit);
				unit_verify_vectors(unit_index, "unit-update-aim-3d");
			}

			if (0.0f == unit_definition->unit.aiming_velocity_maximum)
			{
				aiming_change = 0.0f;
				horizontal_aiming_change = 0.0f;
			}
			else
			{
				real_vector3d from;
				real_vector3d to;

				aiming_change = angle_between_vectors3d(&unit->unit.aiming_vector, &last_aiming_vector)
					/ (game_tick_length() * unit_definition->unit.aiming_velocity_maximum);
				aiming_change = PIN(aiming_change, 0.0f, 1.0f);

				from = last_aiming_vector;
				to = unit->unit.aiming_vector;
				from.k = 0.0f;
				to.k = 0.0f;
				normalize3d_with_default(&from, global_up3d);
				normalize3d_with_default(&to, global_up3d);
				horizontal_aiming_change = angle_between_vectors3d(&from, &to)
					/ (game_tick_length() * unit_definition->unit.aiming_velocity_maximum);
				horizontal_aiming_change = PIN(horizontal_aiming_change, 0.0f, 1.0f);
			}

			unit->unit.aiming_change = (unsigned char)(aiming_change * 255.0f);
			unit->unit.horizontal_aiming_change = (unsigned char)(horizontal_aiming_change * 255.0f);
			match_assert_valid_real_normal3d(THIS_FILE, 1911, &unit->unit.aiming_vector);
		}

		{
			real angular_velocity_limit = modifier * unit_definition->unit.looking_velocity_maximum;
			real angular_acceleration_limit = modifier * unit_definition->unit.looking_acceleration_maximum;

			if (angular_velocity_limit == 0.0f && angular_acceleration_limit == 0.0f)
			{
				unit->unit.looking_vector = unit->unit.desired_looking_vector;
				unit_clip_vector_to_aiming_screen_bounds(unit_index, &unit->unit.looking_vector, true);
				unit->unit.looking_velocity = *global_zero_vector3d;
				unit_verify_vectors(unit_index, "unit-update-look-set");
			}
			else if (unit_animation_datum->flags.test(_unit_animation_looking_with_euler_screen_bit))
			{
				real_matrix4x3 object_matrix;

				object_matrix.scale = 1.0f;
				object_get_orientation(unit_index, &object_matrix.forward, &object_matrix.up);
				object_matrix.forward = unit->unit.aiming_vector;
				cross_product3d(&object_matrix.up, &object_matrix.forward, &object_matrix.left);
				cross_product3d(&object_matrix.forward, &object_matrix.left, &object_matrix.up);
				object_matrix.position = *global_origin3d;
				unit_euler_aiming_update(&object_matrix, &unit->unit.looking_vector, &unit->unit.desired_looking_vector, game_tick_length(),
					&unit->unit.looking_velocity, &unit_animation_datum->looking_screen_bounds, angular_velocity_limit, angular_acceleration_limit);
				unit_verify_vectors(unit_index, "unit-update-look-euler");
			}
			else
			{
				angular_accelerate_to_position(&unit->unit.looking_vector, &unit->unit.desired_looking_vector, game_tick_length(),
					&unit->unit.looking_velocity, angular_velocity_limit, angular_acceleration_limit);
				unit_verify_vectors(unit_index, "unit-update-look-3d");
			}

			match_assert_valid_real_normal3d(THIS_FILE, 1967, &unit->unit.looking_vector);
		}

		if (!realcmp(last_aiming_vector.i, unit->unit.aiming_vector.i)
			|| !realcmp(last_aiming_vector.j, unit->unit.aiming_vector.j)
			|| !realcmp(last_aiming_vector.k, unit->unit.aiming_vector.k)
			|| !realcmp(last_looking_vector.i, unit->unit.looking_vector.i)
			|| !realcmp(last_looking_vector.j, unit->unit.looking_vector.j)
			|| !realcmp(last_looking_vector.k, unit->unit.looking_vector.k))
		{
			awake = true;
			object_set_requires_motion(unit_index);
		}

		unit_verify_vectors(unit_index, "unit-update-postaiming");
	}

	return awake;
}

static bool unit_update_damage(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool awake = false;

	if (unit->unit.movement_stun_ticks > 0)
	{
		unit->unit.movement_stun_ticks -= 1;
		if (unit->unit.movement_stun_ticks == 0)
		{
			unit->unit.movement_stun = 0.0f;
		}
		awake = true;
	}

	if (unit->unit.delayed_damage_timer > 0)
	{
		unit->unit.delayed_damage_timer -= 1;
		if (unit->unit.delayed_damage_timer == 0)
		{
#ifndef TAG_BUILD
			ai_handle_damage(unit_index, unit->unit.delayed_damage_owner_object_index, unit->unit.delayed_damage_category, unit->unit.delayed_damage_peak, NULL, true);
#endif
			unit->unit.delayed_damage_category = 0;
			unit->unit.delayed_damage_owner_object_index = NONE;
			unit->unit.delayed_damage_peak = 0.0f;
		}
		awake = true;
	}

	if (unit->unit.flaming_death_delay > 0)
	{
		unit->unit.flaming_death_delay -= 1;
		if (unit->unit.flaming_death_delay == 0)
		{
			unit_flame_to_death(unit_index);
		}
		awake = true;
	}

	return awake;
}

static void unit_update_team_index(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (!unit->object.damage_flags.test(_object_dead_bit))
	{
		if (unit->unit.player_index != NONE)
		{
			player_datum *player = player_get(unit->unit.player_index);

			unit->unit.team_index = player->configuration.team_index;
		}
#ifndef TAG_BUILD
		else if (unit->unit.actor_index != NONE)
		{
			actor_datum *actor = actor_get(unit->unit.actor_index);

			unit->unit.team_index = actor->meta.team_index;
		}
#endif
		else if (unit->object.object_identifier.get_type() == _object_type_vehicle)
		{
			c_multi_unit_passenger_iterator passenger_iterator;
			short passenger_team_index = NONE;
			short boarder_team_index = NONE;

			passenger_iterator.begin(unit_index);
			while (passenger_iterator.next() && (passenger_team_index == NONE || boarder_team_index == NONE))
			{
				unit_datum *passenger = unit_get(passenger_iterator.m_passenger_unit_index);

				if (passenger_iterator.m_passenger_seat_index != NONE && passenger_iterator.m_passenger_parent_unit_index != NONE)
				{
					unit_datum *passenger_parent = unit_get(passenger_iterator.m_passenger_parent_unit_index);
					unit_definition *passenger_parent_def = unit_definition_get(passenger_parent->definition_index);
					match_assert(THIS_FILE, 2148, passenger_parent_def);
					unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2150, passenger_parent_def)->unit.seats, passenger_iterator.m_passenger_seat_index, unit_seat);

					if (seat->flags.test(_unit_seat_boarding_bit))
					{
						boarder_team_index = passenger->unit.team_index;
					}
					else
					{
						passenger_team_index = passenger->unit.team_index;
					}
				}
			}

			if (passenger_team_index == NONE && boarder_team_index == NONE)
			{
				unit->unit.team_index = NONE;
			}
			else if (passenger_team_index != boarder_team_index && boarder_team_index != NONE)
			{
				unit->unit.team_index = NONE;
			}
			else
			{
				unit->unit.team_index = passenger_team_index;
			}
		}
	}
}

void unit_adjust_projectile_ray(
	long unit_index,
	real_point3d *origin,
	real_vector3d *forward,
	real_vector3d *inherited_velocity,
	real_point3d *first_person_weapon_offset,
	bool offset_origin,
	bool offset_aim,
	bool verify_origin)
{
	unit_datum *unit = unit_get(unit_index);
	real_point3d camera_position;

	if (offset_origin || verify_origin)
	{
		unit_get_camera_position(unit_index, &camera_position);
	}

	if (offset_aim)
	{
		*forward = unit->unit.aiming_vector;
	}

	if (offset_origin)
	{
		real_vector3d camera_to_origin;

		vector_from_points3d(&camera_position, origin, &camera_to_origin);
		point_from_line3d(&camera_position, forward, (dot_product3d(&camera_to_origin, forward)), origin);
	}

	if (first_person_weapon_offset)
	{
		real_vector3d up;
		real_vector3d left;

		cross_product3d(global_up3d, forward, &left);
		if (normalize3d(&left) == 0.0f)
		{
			left = *global_left3d;
		}
		cross_product3d(forward, &left, &up);
		normalize3d(&up);

		point_from_line3d(origin, forward, first_person_weapon_offset->x, origin);
		point_from_line3d(origin, &left, first_person_weapon_offset->y, origin);
		point_from_line3d(origin, &up, first_person_weapon_offset->z, origin);
	}

	if (verify_origin)
	{
		real_point3d good_point;

		if (collision_find_good_projectile_point(&camera_position, origin, &good_point, object_get_root_object(unit_index), NONE))
		{
			*origin = good_point;
		}
	}

	object_get_velocities(object_get_ultimate_parent(unit_index), inherited_velocity, NULL);
}

bool unit_can_zoom(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool can_zoom = true;

	if (unit->object.parent_object_index != NONE)
	{
		can_zoom = false;
	}
	else if (unit_action_executing(unit_index, _unit_action_melee_ai) || unit_action_executing(unit_index, _unit_action_melee_player))
	{
		can_zoom = false;
	}
	else if (unit_action_executing(unit_index, _unit_action_grenade))
	{
		can_zoom = false;
	}
	else if (unit_action_executing(unit_index, _unit_action_primary_weapon_switch) || unit_action_executing(unit_index, _unit_action_secondary_weapon_switch))
	{
		can_zoom = false;
	}
	else if (unit_action_executing(unit_index, _unit_action_primary_weapon_primary_reload)
		|| unit_action_executing(unit_index, _unit_action_primary_weapon_secondary_reload)
		|| unit_action_executing(unit_index, _unit_action_secondary_weapon_primary_reload)
		|| unit_action_executing(unit_index, _unit_action_secondary_weapon_secondary_reload))
	{
		can_zoom = false;
	}

	if (can_zoom)
	{
		for (long weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
		{
			long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);

			if (weapon_index != NONE && weapon_reloading(weapon_index, NONE))
			{
				can_zoom = false;
				break;
			}
		}
	}

	return can_zoom;
}

void unit_unzoom(long unit_index, bool unzoom_binoculars_only)
{
	unit_datum *unit = unit_get(unit_index);
	long user_index = user_index_from_unit_index(unit_index);
	long current_weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]);
	bool current_weapon_zooms = current_weapon_index == NONE ? false : weapon_can_zoom(current_weapon_index);
	bool was_zoomed = false;

	if (unzoom_binoculars_only && current_weapon_zooms)
	{
		/* it is the weapon that zooms */
	}
	else
	{
		was_zoomed = unit->unit.current_zoom_level != NONE;
		unit->unit.current_zoom_level = NONE;
		unit->unit.desired_zoom_level = NONE;
		unit->unit.integrated_night_vision_power = 0.0f;
		player_control_unzoom(user_index);
	}

	if (user_index != NONE && was_zoomed)
	{
		long zoom_out_sound_index = NONE;

		if (current_weapon_zooms && !unzoom_binoculars_only)
		{
			if (current_weapon_index != NONE)
			{
				weapon_definition *weapon_definition = weapon_definition_get(weapon_get(current_weapon_index)->definition_index);

				zoom_out_sound_index = weapon_definition->weapon.zoom_out_sound.index;
			}
		}
		else
		{
			s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);

			zoom_out_sound_index = player_information->binoculars_zoom_out_sound.index;
		}

		if (zoom_out_sound_index != NONE)
		{
			unspatialized_impulse_sound_new(zoom_out_sound_index, 1.0f);
		}
	}
}

real unit_get_zoom_magnification(long unit_index, short zoom_level)
{
	real magnification = 1.0f;
	long weapon_index = unit_get_current_primary_weapon(unit_index);

	if (weapon_index != NONE && weapon_can_zoom(weapon_index))
	{
		magnification = weapon_get_zoom_magnification(weapon_index, zoom_level);
	}
	else
	{
		bool weapon_disables_binoculars = false;

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

			weapon_disables_binoculars = weapon_definition->weapon.flags.test(_weapon_forces_no_binoculars_bit);
		}

		if (!weapon_disables_binoculars)
		{
			s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);

			if (zoom_level != NONE)
			{
				long zoom_level_count = player_information->binoculars_zoom_level_count;
				real magnification_t = zoom_level_count == 1 ? 1.0f : (real)zoom_level / (real)(zoom_level_count - 1);

				magnification = (player_information->binoculars_zoom_level_max - player_information->binoculars_zoom_level_min) * magnification_t + player_information->binoculars_zoom_level_min;
			}
		}
	}

	return magnification;
}

short unit_rotate_zoom_level(long unit_index, short zoom_level)
{
	long primary_weapon_index = unit_get_current_primary_weapon(unit_index);
	bool weapon_disables_binoculars = false;
	short new_zoom_level = NONE;

	if (primary_weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(primary_weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 3730, weapon_definition);

		weapon_disables_binoculars = weapon_definition->weapon.flags.test(_weapon_forces_no_binoculars_bit);
	}

	if (primary_weapon_index != NONE && weapon_is_zoomable(primary_weapon_index))
	{
		new_zoom_level = weapon_rotate_zoom_level(primary_weapon_index, zoom_level);
	}
	else if (!weapon_disables_binoculars)
	{
		s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);
		match_assert(THIS_FILE, 3747, player_information);

		if (player_information->binoculars_zoom_level_count > 0 && zoom_level + 1 < player_information->binoculars_zoom_level_count)
		{
			new_zoom_level = zoom_level + 1;
		}
	}

	return new_zoom_level;
}

real unit_get_field_of_view(long unit_index, real default_field_of_view, short zoom_level)
{
	real field_of_view = default_field_of_view;
	real magnification = unit_get_zoom_magnification(unit_index, zoom_level);

	if (magnification != 1.0f)
	{
		real zoomed_field_of_view = default_field_of_view / magnification;

		if (zoomed_field_of_view > 0.01f * _pi && zoomed_field_of_view < 0.99f * _pi)
		{
			field_of_view = zoomed_field_of_view;
		}
	}

	return field_of_view;
}

void unit_render_debug(long unit_index)
{
#ifdef TAG_BUILD
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
#else
	unit_definition *unit_definition = NULL;
	unit_datum *unit = unit_get(unit_index);
	unit_definition = unit_definition_get(unit->definition_index);
#endif
	long const k_string_size = 512;
	char tempstring[k_string_size];

	if (debug_objects_unit_vectors)
	{
		real_point3d head_position;
		real_point3d body_position;

		unit_get_camera_position(unit_index, &head_position);
		object_get_origin(unit_index, &body_position);
		body_position.z += 0.1f;

		render_debug_vector(true, &head_position, &unit->unit.looking_vector, 1.3f * unit->object.bounding_sphere_radius, global_real_argb_blue);
		render_debug_vector(true, &head_position, &unit->unit.aiming_vector, 1.2f * unit->object.bounding_sphere_radius, global_real_argb_red);
		render_debug_vector(true, &body_position, &unit->unit.desired_facing_vector, 1.1f * unit->object.bounding_sphere_radius, global_real_argb_green);
		render_debug_vector(true, &body_position, &unit->object.forward, 1.0f * unit->object.bounding_sphere_radius, global_real_argb_white);
	}

	if (debug_objects_unit_seats)
	{
		match_assert(THIS_FILE, 3870, unit_definition);

		for (long seat_index = 0; seat_index < unit_definition->unit.seats.count; seat_index++)
		{
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3874, unit_definition)->unit.seats, seat_index, unit_seat);
			long const k_considered_entry_marker_count = 4;
			object_marker entry_markers[k_considered_entry_marker_count];
			long entry_marker_count = object_get_markers_by_string_id(unit_index, seat->entry_marker, entry_markers, k_considered_entry_marker_count);

			for (long entry_marker_index = 0; entry_marker_index < entry_marker_count; entry_marker_index++)
			{
				object_marker *marker = &entry_markers[entry_marker_index];

				render_debug_string_at_point(&marker->matrix.position, string_id_get_string_const(seat->label), global_real_argb_red);
				render_debug_vector(true, &marker->matrix.position, &marker->matrix.forward, seat->entry_radius, global_real_argb_red);
				render_debug_sphere(true, &marker->matrix.position, seat->entry_radius, global_real_argb_red);
				render_debug_cone_outline(true, &marker->matrix.position, &marker->matrix.forward, seat->entry_radius, seat->entry_marker_cone_angle, global_real_argb_red);
			}
		}
	}

	if (debug_objects_unit_mouth_apeture)
	{
		real_point3d head_point;

		unit_get_head_position(unit_index, &head_point);
		render_debug_string_at_point(&head_point, csnzprintf(tempstring, k_string_size, "%.2f", unit->unit.mouth_aperture), global_real_argb_orange);
	}

	if (debug_objects_unit_firing)
	{
		real_point3d head_point;
		long weapon_index = unit_get_current_primary_weapon(unit_index);
		bool unit_firing = false;
		bool weapon_user_busy = false;
		bool weapon_firing = false;

		unit_get_head_position(unit_index, &head_point);

		unit_firing = TEST_BIT_64(unit->unit.control_flags, _unit_control_primary_weapon_primary_trigger_bit);
		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);

			weapon_firing = weapon->weapon.control_flags.test(_weapon_control_primary_trigger_bit);
			weapon_user_busy = weapon->weapon.control_flags.test(_weapon_control_user_busy_bit);
		}

		render_debug_string_at_point(
			&head_point,
			csnzprintf(tempstring, k_string_size, "%s %s %s", unit_firing ? "unit-fire" : "", weapon_firing ? "weapon-fire" : "", weapon_user_busy ? "weapon-user-busy" : ""),
			global_real_argb_blue);
	}

	if (debug_objects_unit_state)
	{
		unit_animation_render_debug(unit_index);
	}

	if (debug_objects_unit_lipsync_verbose)
	{
		lipsync_animation_render_debug(unit_index, true);
	}
	else if (debug_objects_unit_lipsync)
	{
		lipsync_animation_render_debug(unit_index, false);
	}

	if (debug_objects_unit_emotion)
	{
		emotion_animation_render_debug(unit_index);
	}

	if (debug_objects_unit_acceleration
		&& (!realcmp(unit->unit.seat_acceleration.i, 0.0f) || !realcmp(unit->unit.seat_acceleration.j, 0.0f) || !realcmp(unit->unit.seat_acceleration.k, 0.0f)))
	{
		real_matrix4x3 origin;
		unit_seat_acceleration acceleration_data;

		if (unit_get_acceleration_origin_and_data(unit_index, &origin, &acceleration_data))
		{
			real_point3d head_point;
			real x_accel_scale;
			real y_accel_scale;
			real z_accel_scale;
			real top_scale;
			real_argb_color const *color;

			unit_get_head_position(unit_index, &head_point);

			x_accel_scale = fabs(unit->unit.seat_acceleration.i);
			y_accel_scale = fabs(unit->unit.seat_acceleration.j);
			z_accel_scale = fabs(unit->unit.seat_acceleration.k);
			top_scale = MAX(MAX(x_accel_scale, y_accel_scale), z_accel_scale);

			color = global_real_argb_blue;
			if (acceleration_data.action_limit != 0.0f && top_scale >= acceleration_data.action_limit)
			{
				color = global_real_argb_yellow;
			}
			if (acceleration_data.attachment_limit != 0.0f && top_scale >= acceleration_data.attachment_limit)
			{
				color = global_real_argb_red;
			}

			csnzprintf(tempstring, k_string_size, "accel= i:%.02f  j:%.02f  k:%.02f \r\nscale= %.02f\r\n",
				unit->unit.seat_acceleration.i, unit->unit.seat_acceleration.j, unit->unit.seat_acceleration.k, top_scale);
			render_debug_string_at_point(&head_point, tempstring, color);
		}
	}

	if (debug_objects_unit_camera)
	{
		real_point3d camera_position;

		unit_get_camera_position(unit_index, &camera_position);
		render_debug_point(true, &camera_position, 0.2f, global_real_argb_cyan);
	}
}

void unit_render_debug_indicator(long unit_index, real_argb_color const *color)
{
	/* the address of the color sets indicators of different colors apart */
	real_point3d camera;
	real_point3d bounding_center;
	real bounding_radius;
	real_point3d point0;
	real_point3d point1;
	real_point3d point2;
	real_vector3d offset;
	real angle = fmod(game_ticks_to_seconds((real)game_time_get()) * 15.0f + (real)(unsigned long)color, 360.0f) * k_degrees_to_radians;

	unit_get_camera_position(unit_index, &camera);
	object_get_bounding_sphere(unit_index, &bounding_center, &bounding_radius);

	set_real_vector3d(&offset, 0.2f, 0.0f, 0.0f);
	rotate_vector_about_axis(&offset, global_up3d, sine(angle), cosine(angle));

	point0 = camera;
	point0.z = MAX(point0.z, 0.75f * bounding_radius + bounding_center.z);
	point_from_line3d(&point0, global_up3d, 0.2f, &point1);
	point_from_line3d(&point1, &offset, 1.0f, &point1);
	scale_vector3d(&offset, -2.0f, &offset);
	point_from_line3d(&point1, &offset, 1.0f, &point2);

	render_debug_triangle(true, &point0, &point1, &point2, color);
	render_debug_triangle(true, &point0, &point2, &point1, color);
}

static bool unit_can_use_seat_entry_marker(long unit_index, long parent_unit_index, short seat_index, real_point3d const *entry_marker_position, real_vector3d const *entry_marker_forward)
{
	bool entry_point_valid = false;
	unit_datum const *unit = unit_get(unit_index);
	unit_datum const *parent_unit = unit_get(parent_unit_index);
	unit_definition const *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
	match_assert(THIS_FILE, 4308, parent_unit_definition);
	unit_seat const *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4310, parent_unit_definition)->unit.seats, seat_index, unit_seat);
	real_vector3d unit_to_entry;
	real entry_distance;
	real_point3d unit_camera_position;

	unit_get_camera_position(unit_index, &unit_camera_position);
	vector_from_points3d(&unit_camera_position, entry_marker_position, &unit_to_entry);
	entry_distance = normalize3d(&unit_to_entry);

	match_assert(THIS_FILE, 4319, parent_seat);

	if (entry_distance < parent_seat->entry_radius)
	{
		real facing_angle = angle_between_normals3d(&unit->unit.aiming_vector, &unit_to_entry);
		real entry_angle = _pi - angle_between_normals3d(entry_marker_forward, &unit_to_entry);

		if (facing_angle <= parent_seat->entry_marker_facing_angle && entry_angle <= parent_seat->entry_marker_cone_angle)
		{
			real_vector3d unit_velocity;
			real_vector3d parent_unit_velocity;
			real_vector3d relative_velocity;
			real speed;

			object_get_velocities(unit_index, &unit_velocity, NULL);
			object_get_velocities(parent_unit_index, &parent_unit_velocity, NULL);
			subtract_vectors3d(&unit_velocity, &parent_unit_velocity, &relative_velocity);
			speed = magnitude3d(&relative_velocity);

			if (speed <= parent_seat->entry_maximum_relative_velocity)
			{
				entry_point_valid = true;
			}
		}
	}

	return entry_point_valid;
}

static bool unit_seat_is_being_boarded(long unit_index, short destination_seat_index)
{
	bool result = false;
	unit_datum const *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	c_multi_unit_passenger_iterator passenger_iterator;

	passenger_iterator.begin(unit_index);
	while (passenger_iterator.next() && !result)
	{
		if (passenger_iterator.m_passenger_parent_unit_index == unit_index && passenger_iterator.m_passenger_seat_index != NONE)
		{
			match_assert(THIS_FILE, 4365, unit_definition);
			unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4366, unit_definition)->unit.seats, passenger_iterator.m_passenger_seat_index, unit_seat);

			if (seat->flags.test(_unit_seat_boarding_bit))
			{
				if (seat->boarding_seat == destination_seat_index)
				{
					result = true;
				}
			}
		}
	}

	return result;
}

bool unit_can_enter_seat(long unit_index, long parent_unit_index, short seat_index, long *occupant_unit_index_reference, bool *boarding_seat_reference)
{
	unit_datum const *parent_unit = unit_get(parent_unit_index);
	unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
	match_assert(THIS_FILE, 4401, parent_unit_definition);
	unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4403, parent_unit_definition)->unit.seats, seat_index, unit_seat);
	unit_datum const *unit = unit_get(unit_index);
	bool seat_is_occupied = false;
	long occupant_unit_index = NONE;
	bool can_enter_seat = true;
	bool boarding_seat = seat->flags.test(_unit_seat_boarding_bit);
	long boarding_seat_destination_seat_index = boarding_seat ? seat->boarding_seat : NONE;
	bool boarding_seat_destination_occupied_by_enemy = false;
	bool boarding_seat_already_contested = false;
	bool enemy_in_other_seat = false;
	c_multi_unit_passenger_iterator passenger_iterator;

	if (unit_index == parent_unit_index)
	{
		can_enter_seat = false;
	}

	if (unit->unit.player_index != NONE && parent_unit->unit.flags.test(_unit_not_enterable_by_player_bit))
	{
		can_enter_seat = false;
	}

	if (unit->unit.player_index == NONE && seat->flags.test(_unit_seat_not_for_non_player_bit))
	{
		can_enter_seat = false;
	}

	if (unit->unit.player_index != NONE && seat->flags.test(_unit_seat_not_for_player_bit))
	{
		can_enter_seat = false;
	}

	passenger_iterator.begin(parent_unit_index);
	while (passenger_iterator.next())
	{
		unit_datum const *child_unit = unit_get(passenger_iterator.m_passenger_unit_index);

		if (passenger_iterator.m_passenger_seat_index == seat_index &&
			passenger_iterator.m_passenger_parent_unit_index == parent_unit_index)
		{
			seat_is_occupied = true;
			occupant_unit_index = passenger_iterator.m_passenger_unit_index;
		}
		else if (boarding_seat &&
			child_unit->unit.parent_seat_index == boarding_seat_destination_seat_index &&
			passenger_iterator.m_passenger_parent_unit_index == parent_unit_index)
		{
			boarding_seat_destination_occupied_by_enemy = debug_boarding_force_enemy || game_team_is_enemy(unit->unit.team_index, child_unit->unit.team_index);
			if (boarding_seat_destination_occupied_by_enemy)
			{
				boarding_seat_already_contested = unit->unit.actor_index == NONE && unit_seat_is_being_boarded(parent_unit_index, (short)boarding_seat_destination_seat_index);
			}
		}
		else if (child_unit->unit.parent_seat_index != NONE &&
			unit->unit.team_index != NONE &&
			(debug_boarding_force_enemy || game_team_is_enemy(unit->unit.team_index, child_unit->unit.team_index)))
		{
			enemy_in_other_seat = true;
		}
	}

	for (long weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
	{
		long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);

		if (weapon_index != NONE)
		{
			if ((seat->flags.test(_unit_seat_driver_bit) && weapon_prevents_driving(weapon_index)) ||
				(seat->flags.test(_unit_seat_gunner_bit) && weapon_prevents_gunning(weapon_index)))
			{
				can_enter_seat = false;
			}
		}
	}

	if (can_enter_seat)
	{
		if (!boarding_seat)
		{
			if (seat_is_occupied)
			{
				can_enter_seat = false;
			}
			else if (enemy_in_other_seat && !game_is_multiplayer())
			{
				can_enter_seat = false;
			}
		}
		else if (seat_is_occupied)
		{
			can_enter_seat = false;
		}
		else if (boarding_seat_destination_seat_index == NONE)
		{
			if (seat->flags.test(_unit_seat_boarding_must_have_passenger_bit) && !enemy_in_other_seat)
			{
				can_enter_seat = false;
			}
		}
		else if (!boarding_seat_destination_occupied_by_enemy || boarding_seat_already_contested)
		{
			can_enter_seat = false;
		}
	}

	if (occupant_unit_index_reference)
	{
		*occupant_unit_index_reference = occupant_unit_index;
	}

	if (boarding_seat_reference)
	{
		*boarding_seat_reference = boarding_seat;
	}

	if (can_enter_seat && unit->unit.player_index != NONE)
	{
		long ultimate_parent_index = object_get_ultimate_parent(parent_unit_index);
		real_point3d unit_center_of_mass;
		real_point3d parent_unit_ultimate_parent_center_of_mass;
		real_vector3d unit_center_of_mass_to_parent_unit_center_of_mass;
		collision_result result;

		object_get_center_of_mass(unit_index, &unit_center_of_mass);
		object_get_center_of_mass(ultimate_parent_index, &parent_unit_ultimate_parent_center_of_mass);
		vector_from_points3d(&unit_center_of_mass, &parent_unit_ultimate_parent_center_of_mass, &unit_center_of_mass_to_parent_unit_center_of_mass);

		if (collision_test_vector(_collision_test_unit_enter_seat_flags, &unit_center_of_mass, &unit_center_of_mass_to_parent_unit_center_of_mass, unit_index, parent_unit_index, &result))
		{
			can_enter_seat = false;
		}
	}

	return can_enter_seat;
}

static bool unit_apply_ping(long unit_index, long ping_type, short body_part, real_vector3d const *damage_vector)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition const *unit_definition = unit_definition_get(unit->definition_index);
	real ping_angle = 0.0f;
	real_vector2d alignment_vector;
	bool align_facing = false;
	short damage_direction;
	bool set_impulse = false;
	bool result = false;

	match_assert(THIS_FILE, 4734, ping_type>_unit_ping_none && ping_type<k_unit_ping_count);

	if (damage_vector)
	{
		real_vector2d direction = *(real_vector2d const *)damage_vector;
		real_vector2d facing = *(real_vector2d const *)&unit->object.forward;

		if (normalize2d(&direction) > 0.0f && normalize2d(&facing) > 0.0f)
		{
			ping_angle = signed_angle_between_vectors2d(&direction, &facing);

			if (!unit_definition->unit.flags.test(_unit_does_not_reorient_during_pings_bit) &&
				unit->object.object_identifier.get_type() == _object_type_biped &&
				unit->object.parent_object_index == NONE &&
				unit_action_get_current_posture(unit_index) == NONE)
			{
				alignment_vector = direction;
				align_facing = true;
			}
		}
	}

	if (fabs(ping_angle) < 0.25f * _pi)
	{
		damage_direction = _animation_damage_direction_back;
	}
	/* 123.75 degrees: the program has the float below 0.6875f * _pi, so the original wrote it as a sum; which one is a guess */
	else if (fabs(ping_angle) > _pi - 0.3125f * _pi)
	{
		damage_direction = _animation_damage_direction_front;
	}
	else if (ping_angle > 0.0f)
	{
		damage_direction = _animation_damage_direction_left;
	}
	else
	{
		damage_direction = _animation_damage_direction_right;
	}

	if (game_is_multiplayer() && body_part == _damage_part_head && ping_type == _unit_ping_death_hard)
	{
		damage_direction = _animation_damage_direction_left;
	}

	if (body_part == NONE)
	{
		body_part = _damage_part_gut;
	}

	bool animating = unit_animation_set_ping_animation(unit_index, ping_type, damage_direction, body_part, &set_impulse, &damage_direction, &body_part);

	if (animating || ping_type >= _unit_ping_death)
	{
		s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4797, unit)->unit.animation_storage);

		if (set_impulse)
		{
			object_start_interpolation(unit_index, (k_standard_interpolation_time / 2.0f));
			unit_animation->flags.set(_unit_animation_postpone_weapon_ik_until_interpolation_ends_bit, true);
		}

		if (ping_type >= _unit_ping_death)
		{
			long primary_weapon_index = unit_get_current_primary_weapon(unit_index);
			long secondary_weapon_index = unit_get_current_secondary_weapon(unit_index);

			if (set_impulse &&
				ping_type != _unit_ping_death_flying &&
				(primary_weapon_index == NONE || !weapon_must_be_readied(primary_weapon_index)) &&
				(secondary_weapon_index == NONE || !weapon_must_be_readied(secondary_weapon_index)))
			{
				real key_time = unit_animation_get_primary_key_time(unit_index);
				real drop_time;

				if (key_time >= 0.0f)
				{
					drop_time = key_time;
				}
				else
				{
					real animation_duration;

					unit_animation_get_animation_time(unit_index, &animation_duration);
					drop_time = _real_random_range(get_random_seed_address(), "weapon-drop-delay", THIS_FILE, 4833, (animation_duration / 4.0f), (3.0f * animation_duration / 4.0f));
				}

				unit->unit.weapon_drop_delay_ticks = (char)game_seconds_to_ticks_round(drop_time);
				unit->unit.weapon_drop_delay_ticks = MAX(unit->unit.weapon_drop_delay_ticks, 1);
			}
			else
			{
				unit->unit.weapon_drop_delay_ticks = 0;
			}

			unit_animation->flags.set(_unit_animation_fallen_on_front_bit, damage_direction == _animation_damage_direction_back);

			if (!animating)
			{
				c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4851, unit)->object.animation_manager);

				animation_manager->pause_playback(true);
				unit_animation->flags.set(_unit_animation_ignore_translation_bit, true);

				if (unit_definition->unit.flags.test(_unit_is_destroyed_after_dying_bit))
				{
#ifndef TAG_BUILD
					if (simulation_query_object_is_predicted(unit_index))
					{
						/* the authority destroys it */
					}
					else
#endif
					{
						object_destroy(unit_index);
					}
				}
			}
		}

		if (align_facing)
		{
			real_vector2d adjusted_alignment_vector;

			switch (damage_direction)
			{
			case _animation_damage_direction_back:
				adjusted_alignment_vector = alignment_vector;
				break;
			case _animation_damage_direction_front:
				negate_vector2d(&alignment_vector, &adjusted_alignment_vector);
				break;
			case _animation_damage_direction_left:
				set_real_vector2d(&adjusted_alignment_vector, -alignment_vector.j, alignment_vector.i);
				break;
			case _animation_damage_direction_right:
				set_real_vector2d(&adjusted_alignment_vector, alignment_vector.j, -alignment_vector.i);
				break;
			default:
				match_unreachable(THIS_FILE, 4896);
				break;
			}

			unit_align_facing(unit_index, &adjusted_alignment_vector);
		}
	}

	return result;
}

void unit_handle_weapon_state_change(long unit_index, long weapon_index, long new_weapon_state)
{
	long action_index = _unit_action_none;

	if (new_weapon_state != _weapon_state_idle)
	{
		bool primary_weapon = weapon_index == unit_get_current_primary_weapon(unit_index);
		bool secondary_weapon = weapon_index == unit_get_current_secondary_weapon(unit_index);

		if (primary_weapon)
		{
			switch (new_weapon_state)
			{
			case _weapon_state_primary_chamber:
				action_index = _unit_action_primary_weapon_primary_chamber;
				break;
			case _weapon_state_secondary_chamber:
				action_index = _unit_action_primary_weapon_secondary_chamber;
				break;
			case _weapon_state_primary_recoil:
				action_index = _unit_action_primary_weapon_primary_recoil;
				break;
			case _weapon_state_secondary_recoil:
				action_index = _unit_action_primary_weapon_secondary_recoil;
				break;
			case _weapon_state_primary_charged:
				action_index = _unit_action_primary_weapon_primary_charged;
				break;
			case _weapon_state_secondary_charged:
				action_index = _unit_action_primary_weapon_secondary_charged;
				break;
			}
		}
		else if (secondary_weapon)
		{
			switch (new_weapon_state)
			{
			case _weapon_state_primary_chamber:
				action_index = _unit_action_secondary_weapon_primary_chamber;
				break;
			case _weapon_state_secondary_chamber:
				action_index = _unit_action_secondary_weapon_secondary_chamber;
				break;
			case _weapon_state_primary_recoil:
				action_index = _unit_action_secondary_weapon_primary_recoil;
				break;
			case _weapon_state_secondary_recoil:
				action_index = _unit_action_secondary_weapon_secondary_recoil;
				break;
			case _weapon_state_primary_charged:
				action_index = _unit_action_secondary_weapon_primary_charged;
				break;
			case _weapon_state_secondary_charged:
				action_index = _unit_action_secondary_weapon_secondary_charged;
				break;
			}
		}
	}

	if (action_index != _unit_action_none)
	{
		unit_action_submit(unit_index, action_index);

		unit_datum const *unit = unit_get(unit_index);

		if (unit->unit.weapon_control_unit_index != NONE)
		{
			unit_action_submit(unit->unit.weapon_control_unit_index, action_index);
		}
	}
}

bool unit_get_gun_position(long unit_index, bool primary_trigger, real_point3d *gun_position)
{
	long weapon_index = unit_get_current_primary_weapon(unit_index);
	bool success = false;

	if (weapon_index != NONE)
	{
		success = weapon_get_trigger_position(weapon_index, !primary_trigger, gun_position);
	}

	return success;
}

void unit_build_unit_interface_state(long unit_index, unit_interface_state *state)
{
	unit_datum *unit = unit_get(unit_index);

	csmemset(state, 0, sizeof(unit_interface_state));

	if (unit_get_current_primary_weapon(unit_index) != NONE)
	{
		if (unit_get_current_secondary_weapon(unit_index) != NONE)
		{
			state->is_dual_wielding = true;
		}
		else
		{
			state->is_single_wielding = true;
		}
	}

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
		unit_definition *parent_definition = unit_definition_get(parent_unit->definition_index);
		unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5848, parent_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

		state->grenades_disabled = !parent_seat->flags.test(_unit_seat_allows_weapons_bit);
	}
}

void unit_estimate_position(long unit_index, short estimate_mode, real_point3d const *body_position, real_vector3d const *desired_facing, real_vector3d const *desired_gun_offset, real_point3d *estimated_position)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 5866, body_position && estimated_position);
	match_assert(THIS_FILE, 5867, (estimate_mode >= 0) && (estimate_mode < k_unit_estimate_position_modes_count));

	if (unit->object.parent_object_index == NONE &&
		!unit->object.damage_flags.test(_object_dead_bit) &&
		unit->object.object_identifier.get_type() == _object_type_biped)
	{
		biped_get_sight_position(unit_index, estimate_mode, body_position, desired_facing, desired_gun_offset, estimated_position);
	}
	else
	{
		real_point3d current_body_position;
		real_vector3d offset_vector;
		bool found_position = false;

		if (unit->object.object_identifier.get_type() == _object_type_biped && unit->object.parent_object_index != NONE)
		{
			object_datum *parent_object = object_get(unit->object.parent_object_index);

			if (parent_object->object.object_identifier.get_type() == _object_type_vehicle)
			{
				long surface_index;

				vehicle_find_pathfinding_location(unit->object.parent_object_index, &surface_index, NULL, &current_body_position, NULL, NULL);
				if (surface_index != NONE)
				{
					found_position = true;
				}
			}
		}

		if (!found_position)
		{
			object_get_origin(unit_index, &current_body_position);
			found_position = true;
		}

		switch (estimate_mode)
		{
			case _unit_estimate_gun_position:
				if (unit_get_gun_position(unit_index, true, estimated_position))
				{
					break;
				}
				else
				{
					/* the head will do when there is no gun; the empty loop is in the original, probably a __fallthrough of the code analysis */
					do {} while (0);
				}

			case _unit_estimate_head_standing:
			case _unit_estimate_head_crouching:
				unit_get_head_position(unit_index, estimated_position);
				break;

			case _unit_estimate_none:
			default:
				unit_get_camera_position(unit_index, estimated_position);
				break;
		}

		vector_from_points3d(&current_body_position, body_position, &offset_vector);
		point_from_line3d(estimated_position, &offset_vector, 1.0f, estimated_position);
	}
}

short unit_inventory_next_weapon(long unit_index, short current_index, short delta)
{
	return unit_weapon_next_index(unit_index, NONE, current_index, delta);
}

void unit_set_actively_controlled(long unit_index, bool actively_controlled)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.actor_index != NONE || unit->unit.simulation_actor_index != NONE || unit->unit.player_index != NONE)
	{
		actively_controlled = true;
	}

	if (unit->object.damage_flags.test(_object_dead_bit))
	{
		actively_controlled = false;
	}

	unit->unit.flags.set(_unit_actively_controlled_bit, actively_controlled);
	unit->unit.flags.set(_unit_controllable_bit, actively_controlled);

	for (long inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
	{
		if (unit->unit.weapon_object_indices[inventory_index] != NONE)
		{
			item_update_player_inventory(unit->unit.weapon_object_indices[inventory_index]);
		}
	}

	unit_update_driver_and_gunner(unit_index);
}

bool unit_can_use_weapon(long unit_index, long weapon_index)
{
	return unit_can_use_weapon_in_seat(unit_index, NONE, weapon_index);
}

bool unit_can_pickup_weapon(long unit_index, long weapon_index, unit_weapon_pickup_result *result)
{
	bool can_pickup = false;

	if (unit_can_use_weapon(unit_index, weapon_index))
	{
		unit_datum *unit = unit_get(unit_index);
		weapon_datum *new_weapon = weapon_get(weapon_index);
		weapon_definition const *new_weapon_definition = weapon_definition_get(new_weapon->definition_index);
		match_assert(THIS_FILE, 7861, new_weapon_definition);
		long current_weapon_indices[k_unit_weapon_set_count];
		bool pick_up_dual_wield[k_unit_weapon_set_count];
		long same_definition_inventory_index = NONE;
		bool new_weapon_has_no_ammo = false;
		bool unit_has_any_ammo_for_weapon = false;
		long ammo_for_weapon_total = 0;
		bool dual_wieldable = false;
		bool only_dual_wieldable = false;
		long weapon_set_index;

		{
			bool any_magazine_depleted = false;
			bool any_magazine_has_ammo = false;
			long magazine_index;

			for (magazine_index = 0; magazine_index < new_weapon_definition->weapon.magazines.count; magazine_index++)
			{
				weapon_magazine_definition *new_weapon_magazine = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7881, new_weapon_definition)->weapon.magazines, magazine_index, weapon_magazine_definition);

				if (new_weapon_magazine->rounds_total_maximum > 0)
				{
					if (new_weapon->weapon.magazines[magazine_index].rounds_loaded == 0
						&& new_weapon->weapon.magazines[magazine_index].rounds_inventory == 0)
					{
						any_magazine_depleted = true;
					}
					else
					{
						any_magazine_has_ammo = true;
					}
				}
			}

			if (any_magazine_depleted && !any_magazine_has_ammo)
			{
				new_weapon_has_no_ammo = true;
			}
		}

		dual_wieldable = weapon_can_be_dual_wielded(weapon_index);
		only_dual_wieldable = weapon_can_only_be_dual_wielded(weapon_index);

		for (long inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
		{
			if (unit->unit.weapon_object_indices[inventory_index] != NONE)
			{
				weapon_datum *inventory_weapon = weapon_get(unit->unit.weapon_object_indices[inventory_index]);

				if (new_weapon->definition_index == inventory_weapon->definition_index
					|| new_weapon_definition->weapon.aged_weapon.index == inventory_weapon->definition_index)
				{
					if (same_definition_inventory_index == NONE)
					{
						same_definition_inventory_index = inventory_index;
					}

					for (long magazine_index = 0; magazine_index < new_weapon_definition->weapon.magazines.count; magazine_index++)
					{
						long weapon_rounds_total = weapon_get_rounds_inventory(unit->unit.weapon_object_indices[inventory_index], magazine_index, true);

						if (weapon_rounds_total > 0)
						{
							unit_has_any_ammo_for_weapon = true;
							ammo_for_weapon_total += weapon_rounds_total;
						}
					}
				}
			}
		}

		match_assert(THIS_FILE, 7942, result);
		csmemset(result, 0, sizeof(*result));

		for (weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
		{
			result->can_pick_up[weapon_set_index] = true;
			result->can_swap_for_current[weapon_set_index] = true;

			current_weapon_indices[weapon_set_index] = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);
			if (current_weapon_indices[weapon_set_index] != NONE)
			{
				if (weapon_must_be_readied(current_weapon_indices[weapon_set_index])
					|| weapon_overcharged(current_weapon_indices[weapon_set_index]))
				{
					result->can_pick_up[weapon_set_index] = false;
				}
			}
			else
			{
				result->can_swap_for_current[weapon_set_index] = false;
			}
		}

		csmemset(pick_up_dual_wield, 0, sizeof(pick_up_dual_wield));
		if (dual_wieldable)
		{
			if (current_weapon_indices[_unit_weapon_set_primary] == NONE
				|| !weapon_can_be_dual_wielded(current_weapon_indices[_unit_weapon_set_primary]))
			{
				result->can_pick_up[_unit_weapon_set_secondary] = false;
				result->can_swap_for_current[_unit_weapon_set_secondary] = false;
			}
			if (only_dual_wieldable)
			{
				result->can_pick_up[_unit_weapon_set_primary] = false;
				result->can_swap_for_current[_unit_weapon_set_primary] = false;
			}

			pick_up_dual_wield[_unit_weapon_set_primary] = current_weapon_indices[_unit_weapon_set_secondary] != NONE;
			pick_up_dual_wield[_unit_weapon_set_secondary] = current_weapon_indices[_unit_weapon_set_primary] != NONE;
		}
		else
		{
			result->can_pick_up[_unit_weapon_set_secondary] = false;
			result->can_swap_for_current[_unit_weapon_set_secondary] = false;
		}

		if (same_definition_inventory_index != NONE)
		{
			for (weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
			{
				if (!pick_up_dual_wield[weapon_set_index])
				{
					result->can_pick_up[weapon_set_index] = false;
				}

				if (result->can_swap_for_current[weapon_set_index])
				{
					weapon_datum *current_weapon = weapon_get(current_weapon_indices[weapon_set_index]);

					if ((new_weapon->definition_index == current_weapon->definition_index
							|| new_weapon_definition->weapon.aged_weapon.index == current_weapon->definition_index)
						&& new_weapon->weapon.age < current_weapon->weapon.age)
					{
						/* the same weapon in a better condition */
					}
					else if (new_weapon->definition_index != current_weapon->definition_index
						&& new_weapon_definition->weapon.aged_weapon.index != current_weapon->definition_index
						&& pick_up_dual_wield[weapon_set_index])
					{
						/* goes with the weapon in the other hand */
					}
					else
					{
						result->can_swap_for_current[weapon_set_index] = false;
						result->can_pick_up[weapon_set_index] = false;
					}
				}
			}
		}

		if (new_weapon_has_no_ammo)
		{
			for (weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
			{
				if (!unit_has_any_ammo_for_weapon)
				{
					pick_up_dual_wield[weapon_set_index] = false;
				}
				else if (pick_up_dual_wield[weapon_set_index] && current_weapon_indices[weapon_set_index] != NONE)
				{
					weapon_datum *swap_weapon = weapon_get(current_weapon_indices[weapon_set_index]);
					weapon_definition const *swap_weapon_definition = weapon_definition_get(swap_weapon->definition_index);

					if (swap_weapon->definition_index == new_weapon->definition_index)
					{
						long swap_weapon_ammo_total = 0;

						for (long magazine_index = 0; magazine_index < swap_weapon_definition->weapon.magazines.count; magazine_index++)
						{
							swap_weapon_ammo_total += weapon_get_rounds_inventory(current_weapon_indices[weapon_set_index], magazine_index, true);
						}

						if (swap_weapon_ammo_total == ammo_for_weapon_total)
						{
							pick_up_dual_wield[weapon_set_index] = false;
						}
					}
				}

				if (!pick_up_dual_wield[weapon_set_index])
				{
					result->can_pick_up[weapon_set_index] = false;
					result->can_swap_for_current[weapon_set_index] = false;
				}
			}
		}

		if (unit->unit.actor_index != NONE)
		{
			bool age_based_weapon = weapon_is_age_based(weapon_index);

			if ((age_based_weapon && new_weapon->weapon.age == 1.0f) || new_weapon_has_no_ammo)
			{
				result->can_pick_up[_unit_weapon_set_primary] = false;
				result->can_pick_up[_unit_weapon_set_secondary] = false;
				result->can_swap_for_current[_unit_weapon_set_primary] = false;
				result->can_swap_for_current[_unit_weapon_set_secondary] = false;
			}
		}

		if (unit->unit.player_index != NONE)
		{
			player_approve_pickup_weapon(unit->unit.player_index, weapon_index, result);
		}

		for (weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
		{
			if (result->can_pick_up[weapon_set_index] || result->can_swap_for_current[weapon_set_index])
			{
				can_pickup = true;
				break;
			}
		}

		if (can_pickup && unit->unit.player_index != NONE)
		{
			can_pickup = game_engine_allow_weapon_pickup(unit->unit.player_index, weapon_index);
		}
	}

	return can_pickup;
}

static void unit_drop_item(long unit_index, long item_index, e_unit_drop_type drop_type)
{
	unit_datum *unit = unit_get(unit_index);
	item_datum *item = item_get(item_index);
	item_definition *item_definition = item_definition_get(item->definition_index);
	match_assert(THIS_FILE, 8469, item_definition);

	match_assert(THIS_FILE, 8471, drop_type>=0 && drop_type<k_unit_drop_type_count);
	match_assert(THIS_FILE, 8472, drop_type!=_unit_drop_type_response_to_deletion);

	if (unit->unit.flags.test(_unit_doesnt_drop_items_bit))
	{
		drop_type = _unit_drop_type_delete;
	}

	if (item_definition->object.model.index == NONE)
	{
		drop_type = _unit_drop_type_delete;
	}

	item_show_inventory_unattached(item_index, unit_index);
	item_in_unit_inventory(item_index, NONE);

	if (drop_type == _unit_drop_type_delete)
	{
		object_delete(item_index);
	}
	else
	{
		string_id drop_marker = _string_id_empty_string;

		switch (drop_type)
		{
		case _unit_drop_type_dual_primary:
			drop_marker = _string_id_drop_right;
			break;
		case _unit_drop_type_dual_secondary:
			drop_marker = _string_id_drop_left;
			break;
		}

		unit_toss_item(unit_index, item_index, drop_marker, 1.0f);
	}
}

static void unit_inventory_set_weapon_index(long unit_index, short inventory_index, long weapon_index, e_unit_drop_type drop_type)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 8771, inventory_index>=0 && inventory_index<k_maximum_weapons_per_unit);
	match_assert(THIS_FILE, 8777, inventory_index!=unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]);
	match_assert(THIS_FILE, 8778, inventory_index!=unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary]);

	if (weapon_index != NONE)
	{
		unit_take_item(unit_index, weapon_index);

		match_assert(THIS_FILE, 8786, unit->unit.weapon_object_indices[inventory_index]==NONE);

		unit->unit.weapon_object_indices[inventory_index] = weapon_index;
		unit->unit.weapon_last_used_at_game_time[inventory_index] = 0;
	}
	else
	{
		weapon_index = unit->unit.weapon_object_indices[inventory_index];

		match_assert(THIS_FILE, 8797, weapon_index!=NONE);

		unit->unit.weapon_object_indices[inventory_index] = NONE;

		if (drop_type == _unit_drop_type_response_to_deletion)
		{
		}
		else
		{
			unit_drop_item(unit_index, weapon_index, drop_type);
		}
	}

#ifndef TAG_BUILD
	simulation_action_object_update(unit_index,
		FLAG(_simulation_unit_update_first_weapon_type_bit + inventory_index) | FLAG(_simulation_unit_update_first_weapon_state_bit + inventory_index));
#endif
	unit_inventory_cycle_weapon_set_identifier(unit_index);
}

static void unit_drop_grenades(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	for (long grenade_type = 0; grenade_type < k_unit_grenade_types_count; grenade_type++)
	{
		s_game_globals_grenade *grenade = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), grenades, grenade_type, s_game_globals_grenade);

		if (grenade)
		{
			while (unit->unit.grenade_counts[grenade_type] > 0)
			{
				if (!game_is_predicted())
				{
					object_placement_data placement_data;
					long item_index;

					object_placement_data_new(&placement_data, grenade->item.index, unit_index, NULL);
					item_index = object_new(&placement_data);

					if (item_index != NONE)
					{
						unit_take_item(unit_index, item_index);
						unit_drop_item(unit_index, item_index, _unit_drop_type_default);
					}
				}

				unit->unit.grenade_counts[grenade_type] -= 1;
			}
		}
	}
}

void unit_handle_deleted_object(long unit_index, long deleted_object_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.motion_control_unit_index == deleted_object_index)
	{
		unit->unit.motion_control_unit_index = NONE;
	}

	if (unit->unit.weapon_control_unit_index == deleted_object_index)
	{
		unit->unit.weapon_control_unit_index = NONE;
	}

	for (long inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
	{
		if (unit->unit.weapon_object_indices[inventory_index] == deleted_object_index)
		{
			if (inventory_index == unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary])
			{
				unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
			}

			if (inventory_index == unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary])
			{
				unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
			}

			unit_inventory_set_weapon_index(unit_index, (short)inventory_index, NONE, _unit_drop_type_response_to_deletion);
		}
	}

	if (unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] == NONE)
	{
		unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = (char)unit_weapon_next_index(unit_index, NONE, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary], 0);
	}

	if (unit->unit.equipment_object_index == deleted_object_index)
	{
		unit->unit.equipment_object_index = NONE;
	}

	if (unit->unit.predicted_vehicle_index == deleted_object_index)
	{
		unit->unit.predicted_vehicle_index = NONE;
		unit->unit.predicted_seat_index = NONE;
	}

	unit_action_handle_deleted_object(unit_index, deleted_object_index);
}

/* unit_action is the string id of the melee animation, not an e_unit_action */
void unit_cause_player_melee_attack(long unit_index, long unit_action, bool melee_prediction_type, real scale)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	long weapon_index = unit_get_current_primary_weapon(unit_index);
	long target_object_index = NONE;
	byte damage_reporting_info = damage_reporting_info_build(_damage_reporting_type_melee, _damage_reporting_modifier_none);
	long damage_definition_index = NONE;
	long damage_response_definition_index = NONE;
	short target_breakable_surface_index = NONE;
	c_global_material_type target_global_material_type = k_global_material_type_invalid;
	long target_instanced_geometry_instance_index = NONE;
	long target_surface_index = NONE;
	real_point3d melee_collision_point = unit->object.relative_position;
	real_vector3d melee_collision_normal = *global_up3d;

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 9203, weapon_definition);
		short target_object_type = NONE;
		real target_t;
		real_point3d head_position;

		damage_reporting_info = damage_reporting_info_build(weapon_definition->weapon.melee_damage_reporting_type, _damage_reporting_modifier_none);
		unit_get_camera_position(unit_index, &head_position);

		collision_log_begin_user(THIS_FILE, 9213, _collision_user_melee);

		{
			s_melee_damage_parameters *melee_damage_parameters = &weapon_definition->weapon.melee_damage_parameters;
			real_vector3d x_axis;
			real_vector3d y_axis;

			normalize3d(perpendicular3d(&unit->unit.aiming_vector, &x_axis));
			cross_product3d(&unit->unit.aiming_vector, &x_axis, &y_axis);
			scale_vector3d(&x_axis, melee_damage_parameters->damage_pyramid_angles.yaw / 2.0f, &x_axis);
			scale_vector3d(&y_axis, melee_damage_parameters->damage_pyramid_angles.pitch / 2.0f, &y_axis);

			for (long dx = -PLAYER_MELEE_VECTORS_PER_SIDE; dx <= PLAYER_MELEE_VECTORS_PER_SIDE; dx++)
			{
				for (long dy = -PLAYER_MELEE_VECTORS_PER_SIDE; dy <= PLAYER_MELEE_VECTORS_PER_SIDE; dy++)
				{
					bool hit_something = false;
					collision_result collision;
					real_vector3d vector;

					vector.i = melee_damage_parameters->damage_pyramid_depth * unit->unit.aiming_vector.i + ((real)dx * x_axis.i + (real)dy * y_axis.i);
					vector.j = melee_damage_parameters->damage_pyramid_depth * unit->unit.aiming_vector.j + ((real)dx * x_axis.j + (real)dy * y_axis.j);
					vector.k = melee_damage_parameters->damage_pyramid_depth * unit->unit.aiming_vector.k + ((real)dx * x_axis.k + (real)dy * y_axis.k);

					if (collision_test_vector(_collision_test_for_projectiles_flags, &head_position, &vector, unit_index, NONE, &collision))
					{
						melee_collision_point = collision.point;
						melee_collision_normal = collision.plane.n;

						switch (collision.type)
						{
						case _collision_result_structure:
						case _collision_result_instanced_geometry:
							if (target_object_index == NONE)
							{
								target_global_material_type = collision.global_material_type;

								if (collision.flags & FLAG(_collision_surface_breakable_bit))
								{
									target_breakable_surface_index = collision.breakable_surface_index;
									target_instanced_geometry_instance_index = collision.instanced_geometry_instance_index;
									target_surface_index = collision.surface_index;
								}
							}

							if (debug_player_melee_attack)
							{
								hit_something = TEST_BIT(collision.flags, _collision_surface_breakable_bit);
							}
							break;
						case _collision_result_object:
							{
								long original_collision_object_index = collision.object_index;
								object_datum *collision_object = object_get(collision.object_index);

								/* A weapon in somebody's hands counts as the one who holds it. */
								if (collision_object->object.object_identifier.get_type() == _object_type_weapon && collision_object->object.parent_object_index != NONE)
								{
									original_collision_object_index = collision_object->object.parent_object_index;
									collision_object = object_get(original_collision_object_index);
								}

								if (target_object_index == NONE
									|| (collision_object->object.object_identifier.get_type() == _object_type_biped && target_object_type == _object_type_biped && target_t > collision.t)
									|| (collision_object->object.object_identifier.get_type() == _object_type_biped && target_object_type != _object_type_biped))
								{
									target_object_index = original_collision_object_index;
									target_object_type = (short)collision_object->object.object_identifier.get_type();
									target_global_material_type = collision.global_material_type;
									target_t = collision.t;
								}

								if (debug_player_melee_attack)
								{
									hit_something = true;
								}
							}
							break;
						}
					}

					if (debug_player_melee_attack)
					{
						render_debug_vector(false, &head_position, &vector, hit_something ? collision.t : 1.0f, hit_something ? global_real_argb_red : global_real_argb_black);
					}
				}
			}
		}

		collision_log_end_user(THIS_FILE, 9320);

		{
			s_melee_damage_effects *melee_damage_effects = NULL;

			switch (unit_action)
			{
			case _string_id_melee_lunge:
			case _string_id_melee_lunge_airborne:
				melee_damage_effects = &weapon_definition->weapon.melee_damage_parameters.melee_lunge_damage_effects;
				break;
			case _string_id_melee:
			case _string_id_melee_1sthit:
			case _string_id_melee_strike_1:
			case _string_id_melee_strike_2:
			case _string_id_melee_strike_3:
			case _string_id_melee_strike_4:
				melee_damage_effects = &weapon_definition->weapon.melee_damage_parameters.combo_damage_effects[0];
				break;
			case _string_id_melee_2ndhit:
				melee_damage_effects = &weapon_definition->weapon.melee_damage_parameters.combo_damage_effects[1];
				break;
			case _string_id_melee_3rdhit:
				melee_damage_effects = &weapon_definition->weapon.melee_damage_parameters.combo_damage_effects[2];
				break;
			}

			if (melee_damage_effects)
			{
				damage_definition_index = melee_damage_effects->damage_effect.index;
				damage_response_definition_index = melee_damage_effects->response_effect.index;
			}
		}

		if (damage_definition_index == NONE)
		{
			damage_definition_index = weapon_definition->weapon.melee_attack_damage.index;
		}

		if (damage_response_definition_index == NONE)
		{
			damage_response_definition_index = weapon_definition->weapon.melee_attack_response.index;
		}

		if (damage_definition_index == NONE)
		{
			damage_definition_index = unit_definition->unit.melee_damage.index;
		}
	}
	else if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
		::unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
		match_assert(THIS_FILE, 9375, parent_unit_definition);
		unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 9376, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

		if (parent_seat->flags.test(_unit_seat_boarding_bit))
		{
			damage_definition_index = unit_definition->unit.boarding_melee_damage.index;
			damage_response_definition_index = unit_definition->unit.boarding_melee_response.index;
			target_object_index = unit->object.parent_object_index;

			if (parent_unit_definition->object.model.index != NONE)
			{
				s_model_definition *model_definition = model_definition_get(parent_unit_definition->object.model.index);

				if (model_definition->damage_info.count)
				{
					s_model_damage_info *damage_info = TAG_BLOCK_GET_ELEMENT(&model_definition->damage_info, 0, s_model_damage_info);

					target_global_material_type = damage_info->runtime_global_indirect_material_type;
				}
			}
		}
	}

	if (damage_definition_index != NONE && (target_object_index != NONE || target_breakable_surface_index != NONE))
	{
		s_unit_player_melee_damage_target damage_target;
		bool cause_melee_damage = true;

		damage_target.object_index = target_object_index;
		damage_target.breakable_surface_index = target_breakable_surface_index;
		damage_target.instanced_geometry_instance_index = target_instanced_geometry_instance_index;
		damage_target.surface_index = target_surface_index;
		damage_target.global_material_type = target_global_material_type;
		damage_target.damage_reporting_info = damage_reporting_info;
		damage_target.scale = PIN(scale, 0.0f, 1.0f);

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
			::unit_definition const *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
			unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 9425, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

			if (!parent_seat->flags.test(_unit_seat_boarding_bit))
			{
				cause_melee_damage = false;
			}
		}

		if (!cause_melee_damage)
		{
		}
		else if (melee_prediction_type)
		{
		}
#ifndef TAG_BUILD
		else if (simulation_query_local_predictive_control(unit_index, _simulation_query_control_motion))
		{
			simulation_request_unit_melee_damage(unit_index, damage_definition_index, &damage_target);
		}
#endif
		else if (game_is_predicted())
		{
		}
		else
		{
			unit_cause_player_melee_damage(unit_index, damage_definition_index, &damage_target);
		}
	}

	if (global_get_material(target_global_material_type))
	{
		unit_melee_sound(unit_index, damage_definition_index, target_global_material_type, &melee_collision_point, &melee_collision_normal);

		if (damage_response_definition_index != NONE)
		{
			s_damage_data damage_data;

			damage_data_new(&damage_data, damage_response_definition_index);
			SET_FLAG(damage_data.flags, _damage_from_weapon_bit, true);
			negate_vector3d(&unit->unit.aiming_vector, &damage_data.direction);
			damage_data.origin = damage_data.epicenter = unit->object.bounding_sphere_center;

			if (!game_is_predicted())
			{
				object_cause_damage_simple(&damage_data, unit_index);
			}
			else
			{
				long user_index = user_index_from_unit_index(unit_index);

				if (user_index != NONE)
				{
					s_damage_owner damage_owner = { NONE, NONE, NONE, 0 };

					player_effect_start(user_index, damage_response_definition_index, &damage_owner, &damage_data.direction, 1.0f, 1.0f, false);
				}
			}
		}
	}

	if (unit->unit.player_index != NONE)
	{
		player_datum *player = player_get(unit->unit.player_index);

		player->melee_suppression_timer = (char)game_seconds_to_ticks_round(k_melee_suppression_time);
	}
}

static bool unit_update_weapons(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 1430, unit_definition);
	bool awake = false;

	if (!unit_definition->unit.flags.test(_unit_simple_creature_bit))
	{
		unit_verify_inventory(unit_index);

		if (unit->unit.weapon_drop_delay_ticks > 0)
		{
			unit->unit.weapon_drop_delay_ticks -= 1;
			if (unit->unit.weapon_drop_delay_ticks == 0)
			{
				unit_action_submit(unit_index, _unit_action_secondary_weapon_drop);
				unit_action_submit(unit_index, _unit_action_primary_weapon_drop);
			}
			awake = true;
		}

		if (unit->unit.primary_fire_timer > 0)
		{
			unit->unit.primary_fire_timer -= 1;
			awake = true;
		}

		if (unit->unit.secondary_fire_timer > 0)
		{
			unit->unit.secondary_fire_timer -= 1;
			awake = true;
		}

		if (unit->unit.flags.test(_unit_actively_controlled_bit))
		{
			if (TEST_BIT_64(unit->unit.control_flags, _unit_control_lower_weapon_bit)
				|| (TEST_BIT(FLAG(unit->object.object_identifier.get_type()), _object_type_biped) && TEST_BIT_64(unit->unit.control_flags, _unit_control_e_brake_bit)))
			{
				if (!unit_animation_weapon_lowered(unit_index))
				{
					unit_animation_lower_weapon(unit_index, 0.5f);
					awake = true;
				}
			}
			else if (!unit_animation_weapon_raised(unit_index))
			{
				unit_animation_raise_weapon(unit_index, 0.5f);
				awake = true;
			}
		}
	}

	if (!unit_definition->unit.flags.test(_unit_has_no_aiming_bit) && !unit->object.damage_flags.test(_object_dead_bit))
	{
		if (unit->object.inhibited_flags.test(_object_hold_weapon_inhibited_bit))
		{
			unit_action_submit(unit_index, _unit_action_secondary_weapon_drop);
			unit_action_submit(unit_index, _unit_action_primary_weapon_drop);
		}
		else
		{
			for (long weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
			{
				long current_weapon_num = unit->unit.current_weapon_set.weapon_indices[weapon_set_index];
				long desired_weapon_num = unit->unit.desired_weapon_set.weapon_indices[weapon_set_index];

				if (current_weapon_num != NONE)
				{
					match_assert(THIS_FILE, 1509, current_weapon_num>=0 && current_weapon_num<k_maximum_weapons_per_unit);
					unit->unit.weapon_last_used_at_game_time[current_weapon_num] = game_time_get();
				}

				if (desired_weapon_num != current_weapon_num)
				{
					if (weapon_set_index == _unit_weapon_set_primary)
					{
						unit_action_submit(unit_index, _unit_action_primary_weapon_switch);
					}
					else if (weapon_set_index == _unit_weapon_set_secondary)
					{
						unit_action_submit(unit_index, _unit_action_secondary_weapon_switch);
					}
				}
			}
		}

		if (TEST_BIT_64(unit->unit.control_flags, _unit_control_reload_bit))
		{
			unit_action_submit(unit_index, _unit_action_primary_weapon_primary_reload);
			unit_action_submit(unit_index, _unit_action_secondary_weapon_primary_reload);
		}

		if (unit->unit.desired_grenade_index != unit->unit.current_grenade_index && !unit_animation_prevents_impulse(unit_index))
		{
			short new_grenade_index = unit_inventory_next_grenade(unit_index, unit->unit.desired_grenade_index, 0);

			if (new_grenade_index != NONE)
			{
				unit->unit.current_grenade_index = (char)new_grenade_index;
			}
		}

		if (cheat.infinite_ammo && unit->unit.player_index != NONE)
		{
			for (long index = 0; index < k_unit_grenade_types_count; index++)
			{
				if (unit->unit.grenade_counts[index] < 1)
				{
					unit->unit.grenade_counts[index] = MAX(unit->unit.grenade_counts[index], 1);
#ifndef TAG_BUILD
					simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_grenade_counts_bit));
#endif
				}
			}

			if (unit->unit.desired_grenade_index == NONE)
			{
				unit->unit.desired_grenade_index = 0;
			}
		}

		{
			short desired_zoom_level = unit_can_zoom(unit_index) ? unit->unit.desired_zoom_level : NONE;

			if (unit->unit.current_zoom_level != desired_zoom_level)
			{
				unit->unit.current_zoom_level = (char)desired_zoom_level;
				if (unit->unit.current_zoom_level == NONE)
				{
					unit->unit.integrated_night_vision_power = 0.0f;
				}

				long current_weapon_index = unit_get_current_primary_weapon(unit_index);
				long sound_definition_index = NONE;
				real scale = 1.0f;

				if (current_weapon_index == NONE || !weapon_is_zoomable(current_weapon_index))
				{
					s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);
					match_assert(THIS_FILE, 1595, player_information);

					sound_definition_index = unit->unit.current_zoom_level == NONE ? player_information->binoculars_zoom_out_sound.index : player_information->binoculars_zoom_in_sound.index;
					if (unit->unit.current_zoom_level != NONE && player_information->binoculars_zoom_level_count > 1)
					{
						scale = (real)unit->unit.current_zoom_level / (player_information->binoculars_zoom_level_count - 1);
					}
				}
				else if (current_weapon_index != NONE)
				{
					weapon_definition *weapon_definition = weapon_definition_get(weapon_get(current_weapon_index)->definition_index);

					sound_definition_index = unit->unit.current_zoom_level == NONE ? weapon_definition->weapon.zoom_out_sound.index : weapon_definition->weapon.zoom_in_sound.index;
					if (unit->unit.current_zoom_level != NONE && weapon_definition->weapon.zoom_level_count > 1)
					{
						scale = (real)unit->unit.current_zoom_level / (weapon_definition->weapon.zoom_level_count - 1);
					}
				}

				if (sound_definition_index != NONE)
				{
					c_game_sound_impulse_parameters(sound_definition_index, scale).submit_unattached_object_sound(unit_index, _string_id_head);
				}
			}
		}
	}

	if (!unit_definition->unit.flags.test(_unit_simple_creature_bit))
	{
		for (long weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
		{
			bool primary_weapon = weapon_set_index == _unit_weapon_set_primary;

			if (unit->unit.current_weapon_set.weapon_indices[weapon_set_index] != NONE)
			{
				long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);
				c_weapon_control_flags weapon_control_flags;
				real weapon_primary_trigger = 0.0f;

				weapon_control_flags.clear();

				{
					bool user_busy = unit_animation_prevents_impulse(unit_index);
					if (unit->unit.persistent_control_timer > 0)
					{
						user_busy = false;
					}
					if (unit_action_executing(unit_index, _unit_action_grenade)
						|| unit_action_executing(unit_index, _unit_action_melee_ai)
						|| unit_action_executing(unit_index, _unit_action_melee_player)
						|| unit_action_executing(unit_index, primary_weapon ? _unit_action_primary_weapon_switch : _unit_action_secondary_weapon_switch))
					{
						user_busy = true;
					}

					if (primary_weapon)
					{
						weapon_control_flags.set(_weapon_control_primary_trigger_bit, TEST_BIT_64(unit->unit.control_flags, _unit_control_primary_weapon_primary_trigger_bit));
						weapon_control_flags.set(_weapon_control_secondary_trigger_bit, TEST_BIT_64(unit->unit.control_flags, _unit_control_primary_weapon_secondary_trigger_bit));
						weapon_control_flags.set(_weapon_control_primary_predicted_trigger_bit, TEST_BIT_64(unit->unit.control_flags, _unit_control_primary_weapon_predicted_primary_trigger_bit));
						weapon_control_flags.set(_weapon_control_secondary_predicted_trigger_bit, TEST_BIT_64(unit->unit.control_flags, _unit_control_primary_weapon_predicted_secondary_trigger_bit));
						weapon_control_flags.set(_weapon_control_power_toggle_bit, TEST_BIT_64(unit->unit.control_flags, _unit_control_primary_weapon_power_toggle_bit));
						weapon_control_flags.set(_weapon_control_empty_click_bit, TEST_BIT_64(unit->unit.control_flags, _unit_control_primary_weapon_empty_click_bit));
					}
					else
					{
						weapon_control_flags.set(_weapon_control_primary_trigger_bit, TEST_BIT_64(unit->unit.control_flags, _unit_control_secondary_weapon_primary_trigger_bit));
						weapon_control_flags.set(_weapon_control_secondary_trigger_bit, TEST_BIT_64(unit->unit.control_flags, _unit_control_secondary_weapon_secondary_trigger_bit));
						weapon_control_flags.set(_weapon_control_primary_predicted_trigger_bit, TEST_BIT_64(unit->unit.control_flags, _unit_control_secondary_weapon_predicted_primary_trigger_bit));
						weapon_control_flags.set(_weapon_control_secondary_predicted_trigger_bit, TEST_BIT_64(unit->unit.control_flags, _unit_control_secondary_weapon_predicted_secondary_trigger_bit));
						weapon_control_flags.set(_weapon_control_power_toggle_bit, TEST_BIT_64(unit->unit.control_flags, _unit_control_secondary_weapon_power_toggle_bit));
						weapon_control_flags.set(_weapon_control_empty_click_bit, TEST_BIT_64(unit->unit.control_flags, _unit_control_secondary_weapon_empty_click_bit));
					}

					weapon_control_flags.set(_weapon_control_tertiary_trigger_bit, TEST_BIT_64(unit->unit.control_flags, _unit_control_tertiary_weapon_bit));
					weapon_control_flags.set(_weapon_control_user_busy_bit, user_busy);
					weapon_control_flags.set(_weapon_control_zoomed_bit, unit->unit.current_zoom_level != NONE);
				}

				weapon_primary_trigger = primary_weapon ? unit->unit.primary_trigger : unit->unit.secondary_trigger;

				weapon_owner_update(weapon_index, weapon_control_flags, weapon_primary_trigger);
			}
		}

		unit_correct_dual_wield_state(unit_index);
	}

	return awake;
}

bool unit_update(long unit_index)
{
	bool awake = false;

	profile_enter(unit_update_section);

	unit_verify_vectors(unit_index, "unit-update-begin");

	awake |= unit_update_control(unit_index);
	awake |= unit_update_weapons(unit_index);
	awake |= unit_update_aiming(unit_index);
	awake |= unit_update_seats(unit_index);
	awake |= unit_update_damage(unit_index);
	unit_dialogue_update(unit_index);
	unit_update_team_index(unit_index);
	unit_update_active_camouflage(unit_index);
	unit_update_vision_mode(unit_index);
	unit_update_illumination(unit_index);

	unit_verify_vectors(unit_index, "unit-update-end");

	profile_exit(unit_update_section);

	return awake;
}

static bool unit_test_seat_entrance_markers(long unit_index, long parent_unit_index, short seat_index)
{
	bool result = false;
	unit_datum const *parent_unit = unit_get(parent_unit_index);
	unit_definition const *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
	match_assert(THIS_FILE, 2485, parent_unit_definition);
	unit_seat const *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2487, parent_unit_definition)->unit.seats, seat_index, unit_seat);
	long const k_considered_entry_marker_count = 4;
	match_assert(THIS_FILE, 2491, parent_seat);
	object_marker entry_markers[k_considered_entry_marker_count];
	long entry_marker_count = object_get_markers_by_string_id(parent_unit_index, parent_seat->entry_marker, entry_markers, k_considered_entry_marker_count);

	for (long entry_marker_index = 0; !result && entry_marker_index < entry_marker_count; entry_marker_index++)
	{
		object_marker const *marker = &entry_markers[entry_marker_index];

		if (unit_can_use_seat_entry_marker(unit_index, parent_unit_index, seat_index, &marker->matrix.position, &marker->matrix.forward))
		{
			result = true;
		}
	}

	return result;
}

static void unit_consider_nearby_seats(long unit_index, long parent_unit_index, long *best_unit_index, short *best_seat_index, short *best_seat_type, real *best_seat_distance, bool *best_seat_driver)
{
	unit_datum const *unit = unit_get(unit_index);
	unit_datum const *parent_unit = unit_get(parent_unit_index);
	unit_seat_source seat_array[k_maximum_seats_per_unit];
	short num_seats = 0;

	num_seats = unit_get_all_seats(parent_unit_index, seat_array, k_maximum_seats_per_unit);

	if (unit->unit.player_index == NONE || !parent_unit->unit.flags.test(_unit_not_enterable_by_player_bit))
	{
		for (short seat_array_index = 0; seat_array_index < num_seats; seat_array_index++)
		{
			parent_unit_index = seat_array[seat_array_index].unit_index;
			parent_unit = unit_get(parent_unit_index);

			if (unit->unit.player_index == NONE || !parent_unit->unit.flags.test(_unit_not_enterable_by_player_bit))
			{
				short seat_index = seat_array[seat_array_index].seat_index;
				unit_seat const *seat = seat_array[seat_array_index].seat;

				if ((unit->unit.player_index == NONE && !seat->flags.test(_unit_seat_not_for_non_player_bit)) ||
					(unit->unit.player_index != NONE && !seat->flags.test(_unit_seat_not_for_player_bit)))
				{
					if (unit_test_seat_entrance_markers(unit_index, parent_unit_index, seat_index))
					{
						real_point3d entrance_point;
						real_point3d seat_point;
						string_id entrance_animation_name = unit_get_best_seat_entrance_animation(unit_index, parent_unit_index, seat_index, &seat_point, &entrance_point);

						if (entrance_animation_name != _string_id_invalid)
						{
							real entrance_distance = distance3d(&entrance_point, &unit->object.bounding_sphere_center);
							real seat_distance = distance3d(&seat_point, &unit->object.bounding_sphere_center);
							real distance = MIN(entrance_distance, seat_distance);
							short this_seat_type = _unit_nearby_seat_result_none;

							if (seat->flags.test(_unit_seat_not_valid_without_driver_bit) && parent_unit->unit.motion_control_unit_index == NONE)
							{
								/* nobody drives it */
							}
							else if (seat->label == _string_id_invalid)
							{
								/* it cannot be animated */
							}
							else if (unit_animation_test_seat(unit_index, seat->label))
							{
								long seat_occupant_unit_index = NONE;
								bool boarding_seat = false;

								if (unit_can_enter_seat(unit_index, parent_unit_index, seat_index, &seat_occupant_unit_index, &boarding_seat))
								{
									this_seat_type = boarding_seat ? _unit_nearby_seat_result_boarding : _unit_nearby_seat_result_empty;
								}
#ifndef TAG_BUILD
								else if (seat_occupant_unit_index != NONE)
								{
									unit_datum const *occupant_unit = unit_get(seat_occupant_unit_index);

									if (occupant_unit->unit.actor_index != NONE &&
										ai_try_vehicle_eviction(occupant_unit->unit.actor_index, unit_index, false))
									{
										this_seat_type = _unit_nearby_seat_result_occupied_by_friend;
									}
								}
#endif
							}

							if (this_seat_type > _unit_nearby_seat_result_none)
							{
								bool this_seat_driver = seat->flags.test(_unit_seat_driver_bit);
								real distance_multiplier = 1.0f;
								bool replace = false;

								if (*best_seat_driver && !this_seat_driver)
								{
									distance_multiplier = 1.5f;
								}

								if (*best_seat_index == NONE)
								{
									replace = true;
								}
								else if (this_seat_type > *best_seat_type)
								{
									replace = true;
								}
								else if (distance * distance_multiplier < *best_seat_distance)
								{
									replace = true;
								}

								if (replace)
								{
									*best_unit_index = parent_unit_index;
									*best_seat_index = seat_index;
									*best_seat_type = this_seat_type;
									*best_seat_distance = distance;
									*best_seat_driver = this_seat_driver;
								}
							}
						}
					}
				}
			}
		}
	}
}

short unit_find_nearby_seat(long unit_index, long parent_unit_index, long *found_unit_index, short *found_seat_index)
{
	short return_seat_type = _unit_nearby_seat_result_none;
	long return_unit_index = NONE;
	short return_seat_index = NONE;
	real best_seat_distance = k_real_max;
	bool best_seat_driver = false;

	unit_consider_nearby_seats(unit_index, parent_unit_index, &return_unit_index, &return_seat_index, &return_seat_type, &best_seat_distance, &best_seat_driver);

	match_assert(THIS_FILE, 4236, found_unit_index!=NULL);
	match_assert(THIS_FILE, 4237, found_seat_index!=NULL);

	*found_unit_index = return_unit_index;
	*found_seat_index = return_seat_index;

	return return_seat_type;
}

static void unit_delete_all_weapons_internal(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 7344, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]==NONE);
	match_assert(THIS_FILE, 7345, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary]==NONE);

	for (long inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
	{
		if (unit->unit.weapon_object_indices[inventory_index] != NONE)
		{
			unit_inventory_set_weapon_index(unit_index, (short)inventory_index, NONE, _unit_drop_type_delete);
		}
	}
}

void unit_delete_all_weapons(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
	if (unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] != NONE)
	{
		unit_action_request request;

		csmemset(&request, 0, sizeof(request));
		request.type = _unit_action_primary_weapon_switch;
		request.weapon_switch.force_immediate_switch = true;
		unit_action_submit(unit_index, &request);
	}

	unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
	if (unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary] != NONE)
	{
		unit_action_request request;

		csmemset(&request, 0, sizeof(request));
		request.type = _unit_action_secondary_weapon_switch;
		request.weapon_switch.force_immediate_switch = true;
		unit_action_submit(unit_index, &request);
	}

	unit_delete_all_weapons_internal(unit_index);
}

bool unit_add_weapon_to_inventory(long unit_index, long weapon_index, short mode)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	unit_datum *unit = unit_get(unit_index);
	bool success = false;

	if (!weapon->object.flags.test(_object_in_limbo_bit)
		&& !weapon->item.flags.test(_item_in_unit_inventory_bit)
		&& unit_can_use_weapon(unit_index, weapon_index))
	{
		bool can_pick_up = true;
		short inventory_index;

		if (mode == _unit_add_weapon_as_only_weapon)
		{
			unit_delete_all_weapons(unit_index);
		}
		else if (mode == _unit_add_weapon_as_primary_weapon || mode == _unit_add_weapon_swap_for_primary_weapon)
		{
			long secondary_weapon_index = unit_get_current_secondary_weapon(unit_index);

			if (secondary_weapon_index != NONE
				&& (!weapon_can_be_dual_wielded(weapon_index) || !weapon_can_be_dual_wielded(secondary_weapon_index)))
			{
				unit_weapon_pickup_result pickup_result;
				bool put_away_weapon = false;

				if (unit_can_pickup_weapon(unit_index, secondary_weapon_index, &pickup_result)
					&& pickup_result.can_pick_up[_unit_weapon_set_secondary])
				{
					put_away_weapon = unit_put_away_weapon(unit_index, _unit_weapon_set_secondary, true);
				}
				if (!put_away_weapon)
				{
					unit_action_submit(unit_index, _unit_action_secondary_weapon_drop);
				}

				match_assert(THIS_FILE, 7448, unit_get_current_secondary_weapon(unit_index)==NONE);
			}

			if (can_pick_up && mode == _unit_add_weapon_swap_for_primary_weapon)
			{
				long backpack_weapon_index = unit_get_current_backpack_weapon(unit_index);

				if (backpack_weapon_index != NONE)
				{
					unit_action_request request;

					csmemset(&request, 0, sizeof(request));
					request.type = _unit_action_primary_weapon_drop;
					request.weapon_drop.dont_ready_next_weapon = true;
					can_pick_up = unit_action_submit(unit_index, &request);
				}
				else if (secondary_weapon_index != NONE)
				{
					can_pick_up = unit_put_away_weapon(unit_index, _unit_weapon_set_primary, true);
				}
				else
				{
					can_pick_up = unit_action_submit(unit_index, _unit_action_primary_weapon_drop);
				}
			}
		}
		else if (mode == _unit_add_weapon_as_secondary_weapon
			|| mode == _unit_add_weapon_swap_for_secondary_weapon
			|| mode == _unit_add_weapon_as_secondary_weapon_silently)
		{
			long primary_weapon_index = unit_get_current_primary_weapon(unit_index);

			can_pick_up = primary_weapon_index != NONE
				&& weapon_can_be_dual_wielded(primary_weapon_index)
				&& weapon_can_be_dual_wielded(weapon_index);
			if (can_pick_up && mode == _unit_add_weapon_swap_for_secondary_weapon)
			{
				unit_action_request request;

				csmemset(&request, 0, sizeof(request));
				request.type = _unit_action_secondary_weapon_drop;
				request.weapon_drop.dont_ready_next_weapon = true;
				can_pick_up = unit_action_submit(unit_index, &request);
			}
		}

		if (can_pick_up)
		{
			unit_weapon_pickup_result pickup_result;
			short pickup_weapon_set_index = _unit_weapon_set_primary;

			if (mode == _unit_add_weapon_as_secondary_weapon
				|| mode == _unit_add_weapon_swap_for_secondary_weapon
				|| mode == _unit_add_weapon_as_secondary_weapon_silently)
			{
				pickup_weapon_set_index = _unit_weapon_set_secondary;
			}
			else
			{
				pickup_weapon_set_index = _unit_weapon_set_primary;
			}

			can_pick_up = can_pick_up && unit_can_pickup_weapon(unit_index, weapon_index, &pickup_result);
			can_pick_up = can_pick_up && pickup_result.can_pick_up[pickup_weapon_set_index];
		}

		if (can_pick_up)
		{
			inventory_index = unit_first_free_weapon_index(unit_index);
			can_pick_up = can_pick_up && inventory_index != NONE;
		}

		if (can_pick_up)
		{
			short desired_weapon_set_index = NONE;

			if (weapon->object.parent_object_index != NONE)
			{
				object_detach(weapon_index);
			}
			unit_inventory_set_weapon_index(unit_index, inventory_index, weapon_index, (e_unit_drop_type)NONE);

			switch (mode)
			{
			case _unit_add_weapon_normally:
			case _unit_add_weapon_silently:
				unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_primary] =
					(char)unit_weapon_next_index(unit_index, NONE, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary], 0);
				if (mode == _unit_add_weapon_silently
					&& unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_primary] == inventory_index)
				{
					unit_action_request request;

					csmemset(&request, 0, sizeof(request));
					request.type = _unit_action_primary_weapon_switch;
					request.weapon_switch.force_immediate_switch = true;
					request.weapon_switch.switch_silently = true;
					unit_action_submit(unit_index, &request);
				}
				break;

			case _unit_add_weapon_as_only_weapon:
			case _unit_add_weapon_as_primary_weapon:
			case _unit_add_weapon_swap_for_primary_weapon:
				desired_weapon_set_index = _unit_weapon_set_primary;
				unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = (char)inventory_index;
				unit_action_submit(unit_index, _unit_action_primary_weapon_switch);
				break;

			case _unit_add_weapon_as_secondary_weapon:
			case _unit_add_weapon_swap_for_secondary_weapon:
				desired_weapon_set_index = _unit_weapon_set_secondary;
				unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] = (char)inventory_index;
				unit_action_submit(unit_index, _unit_action_secondary_weapon_switch);
				break;

			case _unit_add_weapon_as_secondary_weapon_silently:
				unit_action_request request;

				unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] = (char)inventory_index;
				csmemset(&request, 0, sizeof(request));
				request.type = _unit_action_secondary_weapon_switch;
				request.weapon_switch.force_immediate_switch = true;
				request.weapon_switch.switch_silently = true;
				unit_action_submit(unit_index, &request);
				break;

			default:
				match_unreachable(THIS_FILE, 7613);
			}

			if (unit->unit.player_index != NONE)
			{
				player_handle_weapon_added(unit->unit.player_index, inventory_index);
			}
#ifndef TAG_BUILD
			if (mode != _unit_add_weapon_silently && mode != _unit_add_weapon_as_secondary_weapon_silently)
			{
				simulation_action_pickup_weapon(unit_index, weapon->definition_index);
			}
#endif
			success = true;
		}
	}

	return success;
}

void unit_inventory_drop_weapon(long unit_index, short inventory_index, e_unit_drop_type drop_type, bool desire_new_weapon)
{
	unit_datum *unit = unit_get(unit_index);
	long weapon_index;

	match_assert(THIS_FILE, 8682, inventory_index>=0 && inventory_index<k_maximum_weapons_per_unit);

	weapon_index = unit->unit.weapon_object_indices[inventory_index];

	if (weapon_index != NONE)
	{
		if (game_is_predicted())
		{
			drop_type = _unit_drop_type_delete;
		}
		else if (!weapon_useful(weapon_index))
		{
			drop_type = _unit_drop_type_delete;
		}
		else if (game_is_multiplayer() && !weapon_can_be_fired(weapon_index) && !weapon_can_be_dual_wielded(weapon_index))
		{
			drop_type = _unit_drop_type_delete;
		}

		unit_inventory_set_weapon_index(unit_index, inventory_index, NONE, drop_type);

		match_assert(THIS_FILE, 8713, drop_type!=_unit_drop_type_delete || TEST_BIT(object_header_get(weapon_index)->flags, _object_header_being_deleted_bit));

		for (long weapon_slot = 0; weapon_slot < k_unit_weapon_set_count; weapon_slot++)
		{
			if (inventory_index == unit->unit.desired_weapon_set.weapon_indices[weapon_slot])
			{
				if (desire_new_weapon)
				{
					unit->unit.desired_weapon_set.weapon_indices[weapon_slot] = (char)unit_weapon_next_index(unit_index, NONE, unit->unit.current_weapon_set.weapon_indices[weapon_slot], 0);
				}
				else
				{
					unit->unit.desired_weapon_set.weapon_indices[weapon_slot] = NONE;
				}
			}
		}
	}
}

static void unit_drop_all_hidden_inventory_weapons(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	for (long inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
	{
		if (inventory_index != unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]
			&& inventory_index != unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary])
		{
			unit_inventory_drop_weapon(unit_index, (short)inventory_index, _unit_drop_type_default, false);
		}
	}
}

void unit_delete(long unit_index)
{
#ifdef DEBUG
#endif
	unit_datum *unit = unit_get(unit_index);
	c_object_iterator<item_datum> iterator;

	match_assert(THIS_FILE, 555, unit->unit.player_index==NONE);
	match_assert(THIS_FILE, 556, unit->unit.actor_index==NONE);
	match_assert(THIS_FILE, 557, unit->unit.simulation_actor_index==NONE);

	unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
	unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
	unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
	unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
	unit_delete_all_weapons_internal(unit_index);
	unit_delete_current_equipment(unit_index);

#ifdef DEBUG
	iterator.begin(_object_mask_item, 0);
	while (iterator.next())
	{
		match_vassert(THIS_FILE, 580, iterator.get_datum()->item.inventory_unit_index != unit_index, "unit deleted but is still holding an item");
	}
#endif
}

static void unit_died(long unit_index, long death_acceleration_node_index, real_vector3d const *death_acceleration, bool created_dead, bool about_to_be_destroyed)
{
	c_profile_section_scoped profile_scope_unit_died(&profile_section_unit_died);
	unit_datum *unit = unit_get(unit_index);
	long weapon_set_index;

	if (TEST_BIT(_object_mask_biped, unit->object.object_identifier.get_type()))
	{
		biped_died(unit_index, death_acceleration_node_index, death_acceleration, created_dead);
	}

	if (unit->unit.player_index != NONE)
	{
		unit->unit.flags.set(_unit_integrated_light_on_bit, false);
		unit->unit.integrated_light_power = 0.0f;
		unit->unit.arbiter_active_camouflage_state = _arbiter_active_camouflage_ready;
		unit->unit.arbiter_active_camouflage_timer = 0;
	}

	object_set_garbage(unit_index, true, game_seconds_integer_to_ticks((long)k_unit_dead_garbage_time));

	if (unit->unit.player_index != NONE)
	{
		player_died(unit->unit.player_index);
		match_assert(THIS_FILE, 5599, unit->unit.player_index==NONE);
	}

#ifndef TAG_BUILD
	if (unit->unit.simulation_actor_index != NONE)
	{
		simulation_action_actor_died(unit_index);
		match_assert(THIS_FILE, 5607, unit->unit.simulation_actor_index==NONE);
	}

	if (unit->unit.actor_index != NONE)
	{
		actor_datum *actor = actor_get(unit->unit.actor_index);

		unit->unit.fake_squad_index = actor->meta.squad_index;
		actor_died(unit->unit.actor_index);
		unit->unit.actor_index = NONE;
	}
#endif

	unit->unit.time_of_death = game_time_get();
	unit->unit.flags.set(_unit_actively_controlled_bit, false);
	unit_active_camouflage_disable(unit_index, 1.0f);
	unit->unit.control_flags = 0;
	unit_dialogue_handle_unit_death(unit_index);

	for (weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
	{
		if (unit->unit.current_weapon_set.weapon_indices[weapon_set_index] != NONE)
		{
			c_weapon_control_flags clear_flags;

			clear_flags.clear();
			weapon_owner_update(unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]), clear_flags, 0.0f);
		}
	}

	unit_stop_running_blindly(unit_index);

	if (unit->object.parent_object_index != NONE)
	{
		if (unit->unit.parent_seat_index != NONE)
		{
			unit_action_submit(unit_index, _unit_action_vehicle_exit_immediate);
		}
		else
		{
			unit_detach_from_parent(unit_index);
		}
	}

	unit_drop_all_hidden_inventory_weapons(unit_index);
	unit_drop_current_equipment(unit_index);
	unit_drop_grenades(unit_index);

	if (unit->unit.weapon_drop_delay_ticks == 0 || about_to_be_destroyed)
	{
		unit_action_submit(unit_index, _unit_action_secondary_weapon_drop);
		unit_action_submit(unit_index, _unit_action_primary_weapon_drop);
	}

	unit_action_interrupted(unit_index, _unit_action_melee_ai);
	unit_action_interrupted(unit_index, _unit_action_melee_player);
	unit_action_interrupted(unit_index, _unit_action_grenade);
	unit_animation_stop_parallel_impulses(unit_index);
}

static void unit_add_initial_weapons(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 7017, unit_definition);

	for (long index = 0; index < unit_definition->unit.initial_weapons.count; index++)
	{
		unit_initial_weapon *initial_weapon = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7021, unit_definition)->unit.initial_weapons, index, unit_initial_weapon);

		if (initial_weapon->reference.index != NONE)
		{
			object_placement_data placement_data;
			long weapon_index;

			object_placement_data_new(&placement_data, initial_weapon->reference.index, unit_index, NULL);
			weapon_index = object_new(&placement_data);
			if (weapon_index != NONE)
			{
				weapon_datum *weapon = weapon_get(weapon_index);

				if (game_is_multiplayer() && unit_has_weapon_definition_index(unit_index, weapon->definition_index))
				{
					object_delete(weapon_index);
				}
				else if (unit_add_weapon_to_inventory(unit_index, weapon_index, _unit_add_weapon_silently))
				{
				}
				else
				{
					object_delete(weapon_index);
				}
			}
		}
	}
}

void unit_add_starting_profile_equipment(long unit_index, short starting_profile_index, bool reset, bool infinite_supply)
{
	if (unit_index != NONE && starting_profile_index != NONE)
	{
		scenario *scenario = global_scenario_get();
		scenario_starting_profile *profile = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7279, scenario)->starting_profiles, starting_profile_index, scenario_starting_profile);
		unit_datum *unit = unit_get(unit_index);

		if (reset)
		{
			unit_delete_all_weapons(unit_index);
			unit->object.shield_vitality = 1.0f;
			unit->object.body_vitality = 1.0f;

			for (long grenade_type = 0; grenade_type < k_unit_grenade_types_count; grenade_type++)
			{
				unit->unit.grenade_counts[grenade_type] = 0;
			}
		}

		match_assert(THIS_FILE, 7294, profile);

		for (long starting_weapon_index = 0; starting_weapon_index < NUMBEROF(profile->starting_weapons); starting_weapon_index++)
		{
			if (profile->starting_weapons[starting_weapon_index].weapon.index != NONE)
			{
				long weapon_index = unit_create_starting_weapon(unit_index, &profile->starting_weapons[starting_weapon_index], infinite_supply);

				if (weapon_index != NONE)
				{
					if (unit_add_weapon_to_inventory(unit_index, weapon_index, _unit_add_weapon_silently))
					{
					}
					else
					{
						error(_error_silent, "unit_add_equipment: could not attach starting weapon to unit");
						object_delete(weapon_index);
					}
				}
				else
				{
					error(_error_silent, "unit_add_equipment: could not create starting weapon");
				}
			}
		}

		unit->object.shield_vitality -= profile->starting_shield_damage;
		unit->object.body_vitality -= profile->starting_health_damage;

		for (long grenade_type = 0; grenade_type < k_unit_grenade_types_count; grenade_type++)
		{
			match_assert(THIS_FILE, 7329, profile->starting_grenade_counts[grenade_type]>=0);
			unit->unit.grenade_counts[grenade_type] += profile->starting_grenade_counts[grenade_type];
		}
	}
}

void unit_force_drop_weapon(long unit_index, long weapon_index, bool desire_new_weapon)
{
	unit_datum *unit = unit_get(unit_index);
	long inventory_index = NONE;

	match_assert(THIS_FILE, 8528, weapon_get(weapon_index)->item.inventory_unit_index==unit_index);

	for (long test_inventory_index = 0; test_inventory_index < k_maximum_weapons_per_unit; test_inventory_index++)
	{
		if (unit->unit.weapon_object_indices[test_inventory_index] == weapon_index)
		{
			inventory_index = test_inventory_index;
			break;
		}
	}

	match_assert(THIS_FILE, 8544, inventory_index>=0 && inventory_index<k_maximum_weapons_per_unit);

	if (inventory_index == unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary])
	{
		unit_action_request request;

		csmemset(&request, 0, sizeof(request));
		request.type = _unit_action_primary_weapon_drop;
		request.weapon_drop.dont_ready_next_weapon = !desire_new_weapon;
		unit_action_submit(unit_index, &request);
	}
	else if (inventory_index == unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary])
	{
		unit_action_request request;

		csmemset(&request, 0, sizeof(request));
		request.type = _unit_action_secondary_weapon_drop;
		request.weapon_drop.dont_ready_next_weapon = !desire_new_weapon;
		unit_action_submit(unit_index, &request);
	}
	else
	{
		unit_inventory_drop_weapon(unit_index, (short)inventory_index, _unit_drop_type_default, desire_new_weapon);
	}

	match_assert(THIS_FILE, 8577, unit->unit.weapon_object_indices[inventory_index]==NONE);

	unit_verify_inventory(unit_index);
}

void unit_set_weapon_type(long unit_index, long inventory_index, long weapon_definition_index, short multiplayer_weapon_identifier, s_unit_weapon_set const *desired_weapon_set)
{
	unit_datum *unit = unit_get(unit_index);
	long current_definition_index = NONE;
	short original_multiplayer_weapon_identifier = NONE;
	long previous_weapon_count = 0;
	long weapon_index;

	match_assert(THIS_FILE, 10344, game_is_distributed());
	match_assert(THIS_FILE, 10345, game_is_predicted());

	unit_verify_inventory(unit_index);

	match_assert(THIS_FILE, 10351, inventory_index>=0 && inventory_index<k_maximum_weapons_per_unit);

	weapon_index = unit->unit.weapon_object_indices[inventory_index];

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);

		current_definition_index = weapon->definition_index;
		original_multiplayer_weapon_identifier = weapon->weapon.multiplayer_weapon_identifier;
	}

	for (long weapon_num = 0; weapon_num < k_maximum_weapons_per_unit; weapon_num++)
	{
		if (unit->unit.weapon_object_indices[weapon_num] != NONE)
		{
			previous_weapon_count++;
		}
	}

	if (current_definition_index != weapon_definition_index || original_multiplayer_weapon_identifier != multiplayer_weapon_identifier)
	{
		if (weapon_index != NONE)
		{
			unit_force_drop_weapon(unit_index, weapon_index, false);
			match_assert(THIS_FILE, 10383, unit->unit.weapon_object_indices[inventory_index]==NONE);
			weapon_index = NONE;
		}

		if (weapon_definition_index != NONE)
		{
			object_placement_data placement_data;

			object_placement_data_new(&placement_data, weapon_definition_index, unit_index, NULL);
			weapon_index = object_new(&placement_data);

			if (weapon_index != NONE)
			{
				weapon_datum *weapon = weapon_get(weapon_index);

				match_assert(THIS_FILE, 10401, !TEST_FLAG(weapon->object.flags, _object_in_limbo_bit));
				match_assert(THIS_FILE, 10402, weapon->object.parent_object_index==NONE);

				if (multiplayer_weapon_identifier != NONE)
				{
					game_engine_multiplayer_weapon_register(weapon_index, multiplayer_weapon_identifier);
				}

				unit_inventory_set_weapon_index(unit_index, inventory_index, weapon_index, (e_unit_drop_type)NONE);

#ifndef TAG_BUILD
				NETWORK_EVENT(_network_event_level_status, ("simulation:weapons: entity 0x%08X unit 0x%08X pickup %s/%d",
					unit->object.simulation_entity_index,
					unit_index,
					tag_name_strip_path(tag_get_name(weapon_get(weapon_index)->definition_index)),
					inventory_index));
#endif

				if (unit->unit.player_index != NONE)
				{
					player_handle_weapon_added(unit->unit.player_index, inventory_index);
				}

				unit_verify_inventory(unit_index);
			}
			else
			{
				error(_error_silent, "### unit_set_weapon unable to create weapon (out of objects)");
			}
		}

		unit_set_desired_weapon_set(unit_index, desired_weapon_set);
		unit_verify_inventory(unit_index);

		if (previous_weapon_count == 0 &&
			weapon_index != NONE &&
			unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_primary] == inventory_index)
		{
			unit_action_request request;

			csmemset(&request, 0, sizeof(request));
			request.type = _unit_action_primary_weapon_switch;
			request.weapon_switch.force_immediate_switch = true;
			request.weapon_switch.switch_silently = true;
			unit_action_submit(unit_index, &request);
		}
	}
}

void unit_place(long unit_index, s_scenario_unit_datum *scenario_unit)
{
	unit_datum *unit = unit_get(unit_index);

	if (scenario_unit->body_vitality > 0.0f)
	{
		unit->object.body_vitality = scenario_unit->body_vitality;
	}

	if (TEST_BIT(scenario_unit->flags, _scenario_unit_not_enterable_by_player_bit))
	{
		unit->unit.flags.set(_unit_not_enterable_by_player_bit, true);
	}

	unit->object.flags.set(_object_cannot_be_garbage_bit, true);

	if (TEST_BIT(scenario_unit->flags, _scenario_unit_dead_bit))
	{
		unit->unit.flags.set(_unit_placed_here_dead_bit, true);

		unit_apply_ping(unit_index, _unit_ping_death, NONE, NULL);
		if (unit_animation_get_state(unit_index) == _string_id_landing_dead)
		{
			unit_animation_set_animation_time(unit_index, 0.1f, true);
		}

		unit->object.body_vitality = 0.0f;
		unit->object.shield_vitality = 0.0f;
		object_deplete_body(unit_index, global_damage_owner_unknown, false, false);
		object_deplete_shield(unit_index);

		unit_delete_all_weapons(unit_index);
		unit_delete_current_equipment(unit_index);
		csmemset(unit->unit.grenade_counts, 0, sizeof(unit->unit.grenade_counts));

		unit_died(unit_index, NONE, NULL, true, false);
		object_compute_node_matrices(unit_index);
	}
}

void unit_create_children(long unit_index)
{
	unit_add_initial_weapons(unit_index);
	unit_action_submit(unit_index, _unit_action_primary_weapon_switch);
	unit_update_driver_and_gunner(unit_index);
}

void unit_damage_aftermath_apply(long unit_index, s_damage_aftermath_result_data const *result_data)
{
	profile_enter(unit_damage_aftermath);

	unit_datum *unit = unit_get(unit_index);
	s_damage_effect_definition const *damage_effect_definition = damage_effect_definition_get(result_data->damage_definition_index);
	damage_definition const *damage_definition = &damage_effect_definition->damage;
	real total_damage_to_unit = result_data->shield_damage + result_data->body_damage;
	bool died = TEST_BIT(result_data->flags, _object_damage_aftermath_body_depleted_bit);

	if (TEST_BIT(result_data->flags, _object_damage_aftermath_headshot_bit))
	{
		unit->unit.flags.set(_unit_ragdoll_bit, true);

		if (ice_cream_flavor_available(_ice_cream_flavor_grunt_birthday_party))
		{
			s_game_globals_grenade const *grenade = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), grenades, _unit_grenade_covenant_plasma, s_game_globals_grenade);
			match_assert(THIS_FILE, 5110, grenade);
			item_definition const *item_definition = item_definition_get(grenade->item.index);
			s_damage_owner damage_owner;

			object_get_damage_owner(unit_index, &damage_owner);

			if (item_definition->item.detonation_damage_effect.index != NONE)
			{
				real_point3d origin;
				s_damage_data damage_data;

				object_get_origin(unit_index, &origin);
				damage_data_new(&damage_data, item_definition->item.detonation_damage_effect.index);
				damage_data.damage_reporting_info = damage_reporting_info_build(_damage_reporting_type_explosion, _damage_reporting_modifier_none);
				damage_data.damage_owner = damage_owner;
				damage_data.scale = 1.0f;
				object_get_location(unit_index, &damage_data.location);
				damage_data.epicenter = origin;
				damage_data.origin = damage_data.epicenter;
				area_of_effect_cause_damage(&damage_data, NONE);
			}

			effect_new_from_object(item_definition->item.detonation_effect.index, &damage_owner, unit_index, 0.0f, 0.0f, NULL, NULL);
		}
	}

#ifdef DEBUG
	if (debug_damage_taken && unit->unit.player_index != NONE)
	{
		char const *owner = "<unknown>";
		char const *damage = "<unknown>";

		if (result_data->damage_owner.damage_owner_object_index != NONE)
		{
			object_datum const *damaging_object = object_get(result_data->damage_owner.damage_owner_object_index);
			object_definition const *damaging_object_definition = object_definition_get(damaging_object->definition_index);
			match_assert(THIS_FILE, 5146, damaging_object_definition);

			owner = tag_name_strip_path(tag_get_name(damaging_object_definition->object.model.index));
		}

		if (result_data->damage_definition_index != NONE)
		{
			damage = tag_name_strip_path(tag_get_name(result_data->damage_definition_index));
		}

		console_printf("p%d: body %.2f shld %.2f from %s %s", DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->unit.player_index), result_data->body_damage, result_data->shield_damage, owner, damage);
	}
#endif

	{
		long user_index = user_index_from_unit_index(unit_index);
		bool any_damage_dealt = TEST_BIT(result_data->flags, _object_damage_aftermath_any_damage_dealt_bit);

		if (user_index != NONE)
		{
			player_effect_start(user_index, result_data->damage_definition_index, &result_data->damage_owner, &result_data->direction, result_data->scale, result_data->shake_scale, any_damage_dealt);
		}
		else if (cheat.reflexive_damage_effects)
		{
			long active_user_index = players_first_active_user();

			if (active_user_index != NONE)
			{
				player_effect_start(active_user_index, result_data->damage_definition_index, &result_data->damage_owner, &result_data->direction, result_data->scale, result_data->shake_scale, any_damage_dealt);
			}
		}
	}

	{
		real total_recent_damage = unit->object.recent_body_damage + unit->object.recent_shield_damage;

		if (total_recent_damage > 0.0f)
		{
			unit->unit.delayed_damage_category = damage_definition->category;
			unit->unit.delayed_damage_timer = (short)game_seconds_to_ticks_round(1.5f);
			unit->unit.delayed_damage_peak = MAX(unit->unit.delayed_damage_peak, total_recent_damage);
			if (result_data->damage_owner.damage_owner_object_index != NONE)
			{
				unit->unit.delayed_damage_owner_object_index = result_data->damage_owner.damage_owner_object_index;
			}
		}
	}

	if (result_data->body_damage > 0.0f || result_data->shield_damage > 0.0f)
	{
		unit_active_camouflage_ding(unit_index, damage_definition->active_camouflage_damage, 0.0f);
	}

	if (result_data->ping_type > _unit_ping_none)
	{
		unit_apply_ping(unit_index, result_data->ping_type, (short)result_data->body_part, &result_data->direction);
	}

	{
		long attacking_player_index = result_data->damage_owner.damage_owner_player_index;
		long defending_player_index = unit->unit.player_index;
		bool player_damaging_player;
		bool player_being_damaged = defending_player_index != NONE;

		player_damaging_player = attacking_player_index != NONE && defending_player_index != NONE;

		if (player_damaging_player && result_data->body_damage + result_data->shield_damage > 0.0001f)
		{
			game_engine_player_damaged_player(attacking_player_index, defending_player_index, TEST_BIT(result_data->flags, _object_damage_aftermath_damaged_by_friendly_bit));
		}
	}

	if (result_data->damage_owner.damage_owner_player_index != NONE || result_data->damage_owner.damage_owner_object_index != NONE)
	{
		unit_record_damage(
			unit_index,
			total_damage_to_unit,
			damage_definition->category,
			died,
			result_data->damage_owner.damage_owner_player_index,
			result_data->damage_owner.damage_owner_team_index,
			result_data->damage_owner.damage_owner_object_index,
			result_data->damage_reporting_info);
	}

	if (!TEST_BIT(result_data->flags, _object_damage_aftermath_silent_bit) &&
		(TEST_BIT(result_data->flags, _object_damage_aftermath_body_depleted_bit) || result_data->body_damage > 0.0f || result_data->shield_damage > 0.0f))
	{
		unit_make_damage_sound(
			unit_index,
			result_data->damage_definition_index,
			died,
			TEST_BIT(result_data->flags, _object_damage_aftermath_killed_instantly_bit),
			unit->object.current_body_damage,
			unit->object.current_shield_damage);
	}

	if (result_data->body_damage > 0.0f || result_data->shield_damage > 0.0f)
	{
		unit_unzoom(unit_index, false);
	}

	{
		unit_datum const *aggressor_unit = unit_try_and_get(result_data->damage_owner.damage_owner_object_index);

		if (unit->unit.actor_index != NONE || (aggressor_unit && aggressor_unit->unit.actor_index != NONE))
		{
			short damage_category = damage_definition->category;

			switch (damage_reporting_info_get_type(result_data->damage_reporting_info))
			{
			case _damage_reporting_type_banshee:
			case _damage_reporting_type_ghost:
			case _damage_reporting_type_mongoose:
			case _damage_reporting_type_scorpion:
			case _damage_reporting_type_spectre_driver:
			case _damage_reporting_type_warthog_driver:
			case _damage_reporting_type_wraith:
			case _damage_reporting_type_tank:
				if (damage_reporting_info_get_modifier(result_data->damage_reporting_info) == _damage_reporting_modifier_collision_damage)
				{
					damage_category = _damage_category_vehicle;
				}
				break;
			}

#ifndef TAG_BUILD
			if (died)
			{
				ai_handle_death(unit_index, result_data->damage_owner.damage_owner_object_index, damage_category, total_damage_to_unit);
			}
			else if (!unit->object.damage_flags.test(_object_dead_bit))
			{
				ai_handle_damage(unit_index, result_data->damage_owner.damage_owner_object_index, damage_category, total_damage_to_unit, &result_data->direction, false);
			}
#endif
		}
	}

	if (!game_is_predicted() &&
		unit->unit.actor_index != NONE &&
		TEST_BIT(result_data->flags, _object_damage_aftermath_area_of_effect_bit) &&
		result_data->area_of_effect_distance < damage_effect_definition->ai_stun_radius)
	{
		match_assert(THIS_FILE, 5318, damage_effect_definition->ai_stun_radius > 0);

		real ai_stun = (((damage_effect_definition->ai_stun_max - damage_effect_definition->ai_stun_min) * (damage_effect_definition->ai_stun_radius - result_data->area_of_effect_distance) / damage_effect_definition->ai_stun_radius) + damage_effect_definition->ai_stun_min);
#ifndef TAG_BUILD

		ai_handle_stun(unit_index, ai_stun, &result_data->direction);
#endif
	}

	if (unit->unit.player_index != NONE && damage_definition->stun > 0.0f && game_is_multiplayer())
	{
		s_game_globals_player_information const *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);
		real stun = damage_definition->stun * result_data->scale;
		real maximum_stun = damage_definition->maximum_stun * result_data->scale;

		if (stun < 0.0f)
		{
			stun = 0.0f;
		}

		if (maximum_stun < 0.0f)
		{
			maximum_stun = 0.0f;
		}

		if (maximum_stun >= 1.0f)
		{
			maximum_stun = 1.0f;
		}

		if (unit->unit.movement_stun < maximum_stun)
		{
			unit->unit.movement_stun = unit->unit.movement_stun + stun;
			if (unit->unit.movement_stun > maximum_stun)
			{
				unit->unit.movement_stun = maximum_stun;
			}
		}

		{
			short stun_ticks = (short)game_seconds_to_ticks_round(damage_definition->stun_time);
			short minimum_stun_time = (short)game_seconds_to_ticks_round(player_information->minimum_stun_time);
			short maximum_stun_time = (short)game_seconds_to_ticks_round(player_information->maximum_stun_time);

			if (unit->unit.movement_stun_ticks < minimum_stun_time)
			{
				unit->unit.movement_stun_ticks = minimum_stun_time;
			}

			unit->unit.movement_stun_ticks += stun_ticks;

			if (unit->unit.movement_stun_ticks > maximum_stun_time)
			{
				unit->unit.movement_stun_ticks = maximum_stun_time;
			}
		}
	}

	if (died)
	{
		if (game_is_multiplayer() && unit->unit.player_index != NONE && data_mine_tracking_event(_event_multiplayer_death))
		{
			data_mine_insert_multiplayer_death(unit->unit.player_index, result_data);
			test_telnet_multiplayer_death(unit->unit.player_index, result_data);
		}

		if (game_is_campaign())
		{
			if (unit->unit.actor_index != NONE && data_mine_tracking_event(_event_sp_game_actor_death_by_player))
			{
				data_mine_insert_sp_actor_death_by_player(unit_index, result_data);
			}

			if (unit->unit.player_index != NONE && data_mine_tracking_event(_event_sp_game_player_death))
			{
				data_mine_insert_sp_player_death(unit_index, result_data);
			}
		}

		unit_died(unit_index, result_data->node_index, &result_data->direction, false, TEST_BIT(result_data->flags, _object_damage_aftermath_object_destroyed_bit));
	}

	profile_exit(unit_damage_aftermath);
}

void test_telnet_multiplayer_death(long dead_player_index, s_damage_aftermath_result_data const *result_data)
{
}

void unit_handle_region_destroyed(long unit_index, short region_index, unsigned long region_damage_flags)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->object.damage_flags.test(_object_dead_bit))
	{
	}
}
