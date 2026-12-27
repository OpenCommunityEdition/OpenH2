#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/sort.h" /* only for the number of its declarations: it decides the registers in some functions */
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

#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\units\\units.cpp"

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
#define k_unit_control_weapon_flags ((FLAG_64(_unit_control_secondary_weapon_empty_click_bit + 1) - 1) & ~(FLAG_64(_unit_control_primary_weapon_primary_trigger_bit) - 1))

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

bool unit_vectors_are_valid(long unit_index);
short unit_arbiter_active_camouflage_duration(void);
bool unit_update_control(long unit_index);
void unit_update_vision_mode(long unit_index);
void unit_arbiter_set_active_camouflage(long unit_index, bool active);
void unit_arbiter_active_camouflage_play_sound(long unit_index, short sound_index);
bool unit_update_seats(long unit_index);
bool unit_update_damage(long unit_index);
void unit_update_team_index(long unit_index);
void unit_consider_nearby_seats(long unit_index, long parent_unit_index, long *best_unit_index, short *best_seat_index, short *best_seat_type, real *best_seat_distance, bool *best_seat_driver);
static bool unit_test_seat_entrance_markers(long unit_index, long parent_unit_index, short seat_index);
bool unit_can_use_seat_entry_marker(long unit_index, long parent_unit_index, short seat_index, real_point3d const *entry_marker_position, real_vector3d const *entry_marker_forward);
static bool units_debug_can_select_unit(long unit_index);
static long unit_create_starting_weapon(long unit_index, starting_weapon_info const *weapon_info, bool infinite_supply);
void unit_delete_all_weapons_internal(long unit_index);
void unit_seat_acceleration_update(long unit_index);
long unit_get_weapon(unit_datum *unit, short inventory_index);
static void unit_take_item(long unit_index, long item_index);
void unit_drop_item(long unit_index, long item_index, e_unit_drop_type drop_type);
void unit_inventory_set_weapon_index(long unit_index, short inventory_index, long weapon_index, e_unit_drop_type drop_type);
void unit_melee_sound(long unit_index, long damage_definition_index, c_global_material_type material_type, real_point3d const *position, real_vector3d const *normal);
static void unit_flame_to_death(long unit_index);
void unit_running_blind(long unit_index, real_vector3d *run_vector);
void unit_update_predicted_vehicle(long unit_index);
void unit_update_predicted_controller(long unit_index);
bool unit_get_acceleration_origin_and_data(long unit_index, real_matrix4x3 *origin, unit_seat_acceleration *acceleration_data);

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

		match_vassert(THIS_FILE, 642, unit_vectors_are_valid(unit_index), "unit_verify_vectors FAILURE, see above for details");
	}
}
#endif

bool unit_vectors_are_valid(long unit_index)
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

short unit_arbiter_active_camouflage_duration(void)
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

void unit_arbiter_active_camouflage_play_sound(long unit_index, short sound_index)
{
	match_assert(THIS_FILE, 1419, sound_index>=0 && sound_index<k_number_of_active_camouflage_sounds);

	s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);
	match_assert(THIS_FILE, 1422, player_information);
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

bool unit_is_in_entering_state(long unit_index);

long unit_get_ultimate_weapon_control_unit_index(long unit_index)
{
	long weapon_control_unit_index = NONE;
	unit_datum *unit = NULL;

	match_assert(THIS_FILE, 2571, unit_index != NONE);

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

	match_assert(THIS_FILE, 2590, unit_index != NONE);

	unit = unit_get(unit_index);
	/* The original tests the unit that controls the weapon here. */
	while (unit->unit.weapon_control_unit_index != NONE)
	{
		motion_control_unit_index = unit->unit.motion_control_unit_index;
		unit = unit_get(unit->unit.motion_control_unit_index);
	}

	return motion_control_unit_index;
}

bool unit_has_animation_to_enter_seat(long unit_index, long vehicle_index, short seat_index)
{
	unit_datum *vehicle = unit_get(vehicle_index);
	unit_definition *vehicle_definition = unit_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 3461, vehicle_definition);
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

	match_assert(THIS_FILE, 4597, ping_type);

	*ping_type = _unit_ping_none;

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

	if (!ai_override_parameters)
	{
		unit_definition const *unit_definition = unit_definition_get(unit->definition_index);
		match_assert(THIS_FILE, 4627, unit_definition);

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

void unit_get_aiming_vector(long unit_index, real_vector3d *aiming_vector)
{
	*aiming_vector = unit_get(unit_index)->unit.aiming_vector;
}

void unit_get_looking_vector(long unit_index, real_vector3d *looking_vector)
{
	*looking_vector = unit_get(unit_index)->unit.looking_vector;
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

bool unit_is_dying(long unit_index)
{
	string_id unit_state = unit_animation_get_state(unit_index);

	return unit_state == _string_id_airborne_dead || unit_state == _string_id_landing_dead;
}

bool unit_seat_filled(long parent_object_index, short seat_index)
{
	return unit_seat_get_occupant(parent_object_index, seat_index) != NONE;
}

long unit_get_current_equipment(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	return unit->unit.equipment_object_index;
}

void unit_set_desired_grenade_type(long unit_index, short grenade_type)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 7197, (grenade_type >= 0) && (grenade_type < k_unit_grenade_types_count));

	unit->unit.desired_grenade_index = (char)grenade_type;
	unit->unit.current_grenade_index = (char)grenade_type;
}

short unit_add_grenade_type_to_inventory(long unit_index, short grenade_type, short grenade_count)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 7210, grenade_count>=0);
	match_assert(THIS_FILE, 7211, (grenade_type >= 0) && (grenade_type < k_unit_grenade_types_count));

	unit->unit.grenade_counts[grenade_type] += grenade_count;
	unit_set_desired_grenade_type(unit_index, grenade_type);

	return unit->unit.grenade_counts[grenade_type];
}

bool unit_add_equipment_to_inventory(long unit_index, long equipment_index, short mode)
{
	equipment_datum *equipment = equipment_get(equipment_index);
	equipment_definition *equipment_definition = equipment_definition_get(equipment->definition_index);
	match_assert(THIS_FILE, 7227, equipment_definition);
	unit_datum *unit = unit_get(unit_index);
	bool success = false;

	match_assert(THIS_FILE, 7234, equipment_definition->equipment.powerup_type!=_equipment_powerup_none);
	match_assert(THIS_FILE, 7235, equipment_definition->equipment.powerup_type!=_equipment_powerup_grenade);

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

	match_assert(THIS_FILE, 8315, grenade_type==NONE || (grenade_type>=0 && grenade_type<k_unit_grenade_types_count));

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

	match_assert(THIS_FILE, 8332, unit->unit.current_grenade_index==NONE || (unit->unit.current_grenade_index>=0 && unit->unit.current_grenade_index<k_unit_grenade_types_count));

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

long unit_get_weapon(unit_datum *unit, short inventory_index)
{
	long weapon_index = NONE;

	if (inventory_index != NONE)
	{
		match_assert(THIS_FILE, 8555, inventory_index>=0 && inventory_index<k_maximum_weapons_per_unit);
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
		simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_desired_weapon_bit));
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
	match_assert(THIS_FILE, 10341, unit_definition);
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 10345, weapon_definition);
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

void unit_set_aiming_vector(long unit_index, real_vector3d const *aiming_vector)
{
	unit_datum *unit = unit_get(unit_index);

	unit->unit.desired_aiming_vector = *aiming_vector;
	unit->unit.desired_looking_vector = *aiming_vector;
}

void unit_set_desired_weapon_set(long unit_index, s_unit_weapon_set const *weapon_set)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 10439, game_is_distributed());
	match_assert(THIS_FILE, 10440, game_is_predicted());
	match_assert(THIS_FILE, 10443, weapon_set);
	match_assert(THIS_FILE, 10444, weapon_set->weapon_indices[_unit_weapon_set_primary]==NONE || (weapon_set->weapon_indices[_unit_weapon_set_primary]>=0 && weapon_set->weapon_indices[_unit_weapon_set_primary]<k_maximum_weapons_per_unit));
	match_assert(THIS_FILE, 10445, weapon_set->weapon_indices[_unit_weapon_set_secondary]==NONE || (weapon_set->weapon_indices[_unit_weapon_set_secondary]>=0 && weapon_set->weapon_indices[_unit_weapon_set_secondary]<k_maximum_weapons_per_unit));
	match_assert(THIS_FILE, 10446, weapon_set->weapon_indices[_unit_weapon_set_primary]==NONE || (weapon_set->weapon_indices[_unit_weapon_set_primary]!=weapon_set->weapon_indices[_unit_weapon_set_secondary]));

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

void unit_set_grenade_counts(long unit_index, char const *grenade_counts)
{
	unit_datum *unit = unit_get(unit_index);

	for (long grenade_index = 0; grenade_index < k_unit_grenade_types_count; grenade_index++)
	{
		unit->unit.grenade_counts[grenade_index] = grenade_counts[grenade_index];
	}
}

void unit_update_predicted_vehicle(long unit_index)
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

			match_assert(THIS_FILE, 10753, unit->unit.predicted_seat_index!=NONE);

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

void unit_update_predicted_controller(long unit_index)
{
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
}

bool unit_get_acceleration_origin_and_data(long unit_index, real_matrix4x3 *origin, unit_seat_acceleration *acceleration_data)
{
	unit_datum *unit;
	bool valid_flag;

	match_assert(THIS_FILE, 10994, unit_index!= NONE);
	match_assert(THIS_FILE, 10995, origin);
	match_assert(THIS_FILE, 10996, acceleration_data);

	unit = unit_get(unit_index);
	valid_flag = false;
	origin->scale = 1.0f;

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
		unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
		match_assert(THIS_FILE, 11009, parent_unit_definition);
		unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 11011, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);
		match_assert(THIS_FILE, 11015, parent_seat);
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
		match_assert(THIS_FILE, 11037, unit_definition);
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
		match_assert(THIS_FILE, 11062, unit_definition);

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

real unit_get_open_amount(long unit_index);

/* new in 2007, the name is made up: true when one of the lines from a biped to an item is not blocked by the structure */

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

bool unit_update_control(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 808, unit_definition);
	bool awake = false;

	unit_update_predicted_controller(unit_index);

	if (unit->unit.player_index != NONE)
	{
		player_datum *player = player_get(unit->unit.player_index);

		match_assert(THIS_FILE, 820, player->unit_index==unit_index);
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
					match_assert_valid_real_normal3d(THIS_FILE, 928, &driver_unit->unit.desired_facing_vector);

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
					match_assert_valid_real_normal3d(THIS_FILE, 987, &gunner_unit->unit.desired_aiming_vector);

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

bool unit_compute_function_value(long unit_index, string_id function, real *value, bool *active)
{
	unit_datum *unit = unit_get(unit_index);
	real magnitude = 0.0f;
	bool exists = true;

	match_assert(THIS_FILE, 2250, value);
	match_assert(THIS_FILE, 2251, active);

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

string_id unit_get_best_seat_entrance_animation(long unit_index, long parent_unit_index, short seat_index, real_point3d *seat_marker_pos, real_point3d *animation_start_pos);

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
			match_assert(THIS_FILE, 4033, unit_definition);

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

void unit_resurrect(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation;

	object_resurrect(unit_index);

	unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 5734, unit)->unit.animation_storage);
	unit_animation->flags.set(_unit_animation_ignore_translation_bit, false);

	if (TEST_BIT(_object_mask_biped, unit->object.object_identifier.get_type()))
	{
		biped_resurrect(unit_index);
	}
}

void unit_get_camera_position(long unit_index, real_point3d *camera_position);

long unit_get_aiming_unit_index(long unit_index)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
			unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
			match_assert(THIS_FILE, 6034, parent_unit_definition);
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6035, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);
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
		match_assert(THIS_FILE, 6113, parent_unit_definition);
		unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6114, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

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
				match_assert(THIS_FILE, 6294, unit_definition);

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

	match_assert(THIS_FILE, 6455, attacker_direction!=NULL);

	if (unit && unit->object.object_identifier.get_type() == _object_type_biped)
	{
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		match_assert(THIS_FILE, 6461, unit_definition);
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
	match_assert(THIS_FILE, 6510, unit_definition);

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
			s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 6679, unit)->unit.animation_storage);

			if (!unit_animation->flags.test(_unit_animation_ignore_translation_bit))
			{
				c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 6683, unit)->object.animation_manager);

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

/* new in 2007; the name is made up after the flag */

void unit_update_driver_and_gunner(long parent_object_index)
{
	unit_datum *parent_unit = unit_get(parent_object_index);
	unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
	match_assert(THIS_FILE, 6943, parent_unit_definition);
	long original_driver_index = parent_unit->unit.motion_control_unit_index;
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

	if (original_driver_index != parent_unit->unit.motion_control_unit_index)
	{
		ai_vehicle_handle_driver_change(parent_object_index);
	}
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

bool unit_can_use_weapon_in_seat(long unit_index, long desired_seat, long weapon_index);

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
		match_assert(THIS_FILE, 8236, current_index>=0 && current_index<k_maximum_weapons_per_unit);
		current_index = (current_index + delta + k_maximum_weapons_per_unit) % k_maximum_weapons_per_unit;
	}

	inventory_index = current_index;
	do
	{
		match_vassert(THIS_FILE, 8243, inventory_index >= 0 && inventory_index < NUMBEROF(unit->unit.weapon_object_indices), "inventory_index >= 0 && inventory_index < _countof(unit->unit.weapon_object_indices)");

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

void unit_toss_item(long unit_index, long item_index, string_id drop_marker, real toss_scale);

void unit_melee_sound(long unit_index, long damage_definition_index, c_global_material_type material_type, real_point3d const *position, real_vector3d const *normal)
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
		match_assert(THIS_FILE, 9121, material);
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
			match_assert(THIS_FILE, 9141, damage_effect_definition);

			if (damage_effect_definition->sound.index != NONE)
			{
				object_impulse_sound_new(unit_index, damage_effect_definition->sound.index, NONE, global_origin3d, global_forward3d, 1.0f);
			}
		}
	}
}

/* it is empty in the tools */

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

	match_assert(THIS_FILE, 10469, game_is_predicted());
	match_assert(THIS_FILE, 10470, simulation_query_object_is_predicted(unit_index));

	if (vehicle_index == NONE)
	{
		match_assert(THIS_FILE, 10473, seat_index==NONE);
	}
	else
	{
		unit_datum *parent_unit = unit_get(vehicle_index);
		unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
		match_assert(THIS_FILE, 10479, parent_unit_definition);

		match_assert(THIS_FILE, 10481, seat_index>=0 && seat_index<parent_unit_definition->unit.seats.count);
	}

	unit->unit.predicted_vehicle_index = vehicle_index;
	unit->unit.predicted_seat_index = seat_index;
	unit_update_predicted_vehicle(unit_index);
}

void unit_set_predicted_controller(long unit_index, long player_index, long simulation_actor_index)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 10504, game_is_predicted());
	match_assert(THIS_FILE, 10505, simulation_query_object_is_predicted(unit_index));
	match_assert(THIS_FILE, 10506, player_index==NONE || simulation_actor_index==NONE);

	unit->unit.predicted_player_index = player_index;
	unit->unit.predicted_simulation_actor_index = simulation_actor_index;
	unit_update_predicted_controller(unit_index);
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

		simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_active_camouflage_bit));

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
				match_assert(THIS_FILE, 10940, parent_unit_definition);
				unit_seat *seat_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10942, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);
				match_assert(THIS_FILE, 10943, seat_definition);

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

bool unit_acceleration_prevent_action(long unit_index)
{
	unit_datum *unit;

	match_assert(THIS_FILE, 11048, unit_index!=NONE);

	unit = unit_get(unit_index);

	return unit->unit.flags.test(_unit_acceleration_prevent_actions_bit);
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

void unit_update_vision_mode(long unit_index)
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

bool unit_update_seats(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition const *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 1725, unit_definition);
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

bool unit_update_damage(long unit_index)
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
			ai_handle_damage(unit_index, unit->unit.delayed_damage_owner_object_index, unit->unit.delayed_damage_category, unit->unit.delayed_damage_peak, NULL, true);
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

void unit_update_team_index(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (!unit->object.damage_flags.test(_object_dead_bit))
	{
		if (unit->unit.player_index != NONE)
		{
			player_datum *player = player_get(unit->unit.player_index);

			unit->unit.team_index = player->configuration.team_index;
		}
		else if (unit->unit.actor_index != NONE)
		{
			actor_datum *actor = actor_get(unit->unit.actor_index);

			unit->unit.team_index = actor->meta.team_index;
		}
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
					match_assert(THIS_FILE, 2157, passenger_parent_def);
					unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2159, passenger_parent_def)->unit.seats, passenger_iterator.m_passenger_seat_index, unit_seat);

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
		match_assert(THIS_FILE, 3739, weapon_definition);

		weapon_disables_binoculars = weapon_definition->weapon.flags.test(_weapon_forces_no_binoculars_bit);
	}

	if (primary_weapon_index != NONE && weapon_is_zoomable(primary_weapon_index))
	{
		new_zoom_level = weapon_rotate_zoom_level(primary_weapon_index, zoom_level);
	}
	else if (!weapon_disables_binoculars)
	{
		s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);
		match_assert(THIS_FILE, 3756, player_information);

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

bool unit_can_enter_seat(long unit_index, long parent_unit_index, short seat_index, long *occupant_unit_index_reference, bool *boarding_seat_reference);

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

void unit_estimate_position(long unit_index, short estimate_mode, real_point3d const *body_position, real_vector3d const *desired_facing, real_vector3d const *desired_gun_offset, real_point3d *estimated_position)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 5941, body_position && estimated_position);
	match_assert(THIS_FILE, 5942, (estimate_mode >= 0) && (estimate_mode < k_unit_estimate_position_modes_count));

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

void unit_drop_item(long unit_index, long item_index, e_unit_drop_type drop_type)
{
	unit_datum *unit = unit_get(unit_index);
	item_datum *item = item_get(item_index);
	item_definition *item_definition = item_definition_get(item->definition_index);
	match_assert(THIS_FILE, 8588, item_definition);

	match_assert(THIS_FILE, 8590, drop_type>=0 && drop_type<k_unit_drop_type_count);
	match_assert(THIS_FILE, 8591, drop_type!=_unit_drop_type_response_to_deletion);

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

static bool unit_test_seat_entrance_markers(long unit_index, long parent_unit_index, short seat_index)
{
	bool result = false;
	unit_datum const *parent_unit = unit_get(parent_unit_index);
	unit_definition const *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
	match_assert(THIS_FILE, 2494, parent_unit_definition);
	unit_seat const *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2496, parent_unit_definition)->unit.seats, seat_index, unit_seat);
	long const k_considered_entry_marker_count = 4;
	match_assert(THIS_FILE, 2500, parent_seat);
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

void unit_consider_nearby_seats(long unit_index, long parent_unit_index, long *best_unit_index, short *best_seat_index, short *best_seat_type, real *best_seat_distance, bool *best_seat_driver)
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
								else if (seat_occupant_unit_index != NONE)
								{
									unit_datum const *occupant_unit = unit_get(seat_occupant_unit_index);

									if (occupant_unit->unit.actor_index != NONE &&
										ai_try_vehicle_eviction(occupant_unit->unit.actor_index, unit_index, false))
									{
										this_seat_type = _unit_nearby_seat_result_occupied_by_friend;
									}
								}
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

	match_assert(THIS_FILE, 4216, found_unit_index!=NULL);
	match_assert(THIS_FILE, 4217, found_seat_index!=NULL);

	*found_unit_index = return_unit_index;
	*found_seat_index = return_seat_index;

	return return_seat_type;
}

void unit_delete_all_weapons_internal(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 7415, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]==NONE);
	match_assert(THIS_FILE, 7416, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary]==NONE);

	for (long inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
	{
		if (unit->unit.weapon_object_indices[inventory_index] != NONE)
		{
			unit_inventory_set_weapon_index(unit_index, (short)inventory_index, NONE, _unit_drop_type_delete);
		}
	}
}

void unit_delete_all_weapons(long unit_index);

bool unit_add_weapon_to_inventory(long unit_index, long weapon_index, short mode);

void unit_delete(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_object_iterator<item_datum> iterator;

	match_assert(THIS_FILE, 552, unit->unit.player_index==NONE);
	match_assert(THIS_FILE, 553, unit->unit.actor_index==NONE);
	match_assert(THIS_FILE, 554, unit->unit.simulation_actor_index==NONE);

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
		match_vassert(THIS_FILE, 577, iterator.get_datum()->item.inventory_unit_index != unit_index, "unit deleted but is still holding an item");
	}
#endif
}

void unit_add_starting_profile_equipment(long unit_index, short starting_profile_index, bool reset, bool infinite_supply)
{
	if (unit_index != NONE && starting_profile_index != NONE)
	{
		scenario *scenario = global_scenario_get();
		scenario_starting_profile *profile = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7350, scenario)->starting_profiles, starting_profile_index, scenario_starting_profile);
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

		match_assert(THIS_FILE, 7365, profile);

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

bool unit_is_in_entering_state(long unit_index);
long unit_compute_ping_type(long unit_index, bool died, bool died_flying, bool died_airborne, bool ignore_hard_pings, bool force_hard_pings, real shield_damage, real body_damage);


bool unit_is_in_seat_transition(long unit_index)
{
	bool result = unit_is_in_entering_state(unit_index);

	if (!result)
	{
		unit_datum const *unit = unit_get(unit_index);
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2551, unit)->object.animation_manager);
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

void unit_set_weapon_state(long unit_index, long inventory_index, long rounds_loaded, long rounds_inventory, real age)
{
	unit_datum *unit = unit_get(unit_index);
	long weapon_index;

	match_assert(THIS_FILE, 10674, game_is_distributed());
	match_assert(THIS_FILE, 10675, game_is_predicted());
	match_assert(THIS_FILE, 10678, inventory_index>=0 && inventory_index<k_maximum_weapons_per_unit);

	weapon_index = unit->unit.weapon_object_indices[inventory_index];

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition const *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 10684, weapon_definition);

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

real unit_get_open_amount(long unit_index)
{
	real open_amount = 1.0f;

	if (unit_index != NONE)
	{
		unit_datum const *unit = unit_get(unit_index);
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 11182, unit)->object.animation_manager);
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

void unit_get_camera_position(long unit_index, real_point3d *camera_position);


void unit_persistent_control(long unit_index, long persistent_control_timer, unsigned __int64 persistent_control_flags)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 2477, VALID_BITS(persistent_control_flags, k_unit_control_flags_count));

	unit->unit.persistent_control_timer = persistent_control_timer;
	unit->unit.persistent_control_flags = persistent_control_flags;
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
		real delay_seconds = _real_random_range(get_random_seed_address(), "flaming-death-time", THIS_FILE, 9873, 2.0f, 5.0f);
		short delay = (short)game_seconds_to_ticks_round(delay_seconds);

		unit->unit.flaming_death_delay = PIN(delay, 1, UNSIGNED_CHAR_MAX);
		unit->unit.flaming_death_attacker_object_index = attacker_object_index;
		unit_start_running_blindly(unit_index);
	}
}

void unit_running_blind(long unit_index, real_vector3d *run_vector)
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

	match_assert_valid_real_normal3d(THIS_FILE, 9993, run_vector);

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

				angular_acceleration_this_tick = _real_random_range(get_random_seed_address(), "run-blindly-angle", THIS_FILE, 10030, -MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION, max_allowed);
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

				angular_acceleration_this_tick = _real_random_range(get_random_seed_address(), "run-blindly-angle", THIS_FILE, 10043, min_allowed, MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION);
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

	match_assert_valid_real_normal3d(THIS_FILE, 10062, run_vector);
}

long unit_compute_ping_type(long unit_index, bool died, bool died_flying, bool died_airborne, bool ignore_hard_pings, bool force_hard_pings, real shield_damage, real body_damage)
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
		else if (match_assert_return(THIS_FILE, 4669, unit_definition)->unit.hard_death_threshold > 0.0f &&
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

void unit_debug_ninja_rope(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	real const length = 25.0f;
	real_point3d point;
	real_vector3d vector;
	collision_result collision;

	unit_get_camera_position(unit_index, &point);
	scale_vector3d(&unit->unit.aiming_vector, length, &vector);

	collision_log_begin_user(THIS_FILE, 6640, _collision_user_debugging);

	if (collision_test_vector(FLAG(_collision_test_structure_bit) | FLAG(_collision_test_back_facing_surfaces_bit), &point, &vector, object_get_ultimate_parent(unit_index), NONE, &collision) &&
		collision.plane.n.k > 0.95f)
	{
		collision.point.z += 0.25f;
		object_set_position(object_get_ultimate_parent(unit_index), &collision.point, NULL, NULL, NULL);
	}

	collision_log_end_user(THIS_FILE, 6649);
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
	match_assert(THIS_FILE, 6886, vehicle_definition);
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

	if (seat_index >= 0 && seat_index < match_assert_return(THIS_FILE, 6908, vehicle_definition)->unit.seats.count)
	{
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6835, vehicle_definition)->unit.seats, seat_index, unit_seat);

		gunner = seat->flags.test(_unit_seat_gunner_bit);
	}

	return gunner;
}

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

		unit->unit.run_blindly_angle += _real_random_range(get_random_seed_address(), "run-blindly-angle", THIS_FILE, 9917, -angle_deviation, angle_deviation);
	}
#endif
}

bool unit_can_use_seat_entry_marker(long unit_index, long parent_unit_index, short seat_index, real_point3d const *entry_marker_position, real_vector3d const *entry_marker_forward)
{
	bool entry_point_valid = false;
	unit_datum const *unit = unit_get(unit_index);
	unit_datum const *parent_unit = unit_get(parent_unit_index);
	unit_definition const *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
	match_assert(THIS_FILE, 4288, parent_unit_definition);
	unit_seat const *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4290, parent_unit_definition)->unit.seats, seat_index, unit_seat);
	real_vector3d unit_to_entry;
	real entry_distance;
	real_point3d unit_camera_position;

	unit_get_camera_position(unit_index, &unit_camera_position);
	vector_from_points3d(&unit_camera_position, entry_marker_position, &unit_to_entry);
	entry_distance = normalize3d(&unit_to_entry);

	match_assert(THIS_FILE, 4299, parent_seat);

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

void unit_drop_grenades(long unit_index)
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

void unit_reset_seat_acceleration_data(long unit_index)
{
	unit_datum *unit;
	real_matrix4x3 origin;
	unit_seat_acceleration acceleration_data;

	match_assert(THIS_FILE, 10976, unit_index!=NONE);

	unit = unit_get(unit_index);

	if (unit_get_acceleration_origin_and_data(unit_index, &origin, &acceleration_data))
	{
		unit->unit.seat_last_position.x = origin.position.x;
		unit->unit.seat_last_position.y = origin.position.y;
		unit->unit.seat_last_position.z = origin.position.z;
	}
}

void unit_control_verify(unit_control_data const *control_data)
{
	match_assert(THIS_FILE, 2447, control_data);
	match_assert(THIS_FILE, 2448, control_data->throttle.i>=-1.0f && control_data->throttle.i<=+1.0f);
	match_assert(THIS_FILE, 2449, control_data->throttle.j>=-1.0f && control_data->throttle.j<=+1.0f);
	match_assert(THIS_FILE, 2450, control_data->throttle.k>=-1.0f && control_data->throttle.k<=+1.0f);
	match_assert(THIS_FILE, 2451, control_data->aiming_speed>=0 && control_data->aiming_speed<k_unit_aiming_speeds_count);
	match_assert(THIS_FILE, 2452, VALID_BITS(control_data->control_flags, k_unit_control_flags_count));
	match_assert_valid_real_normal3d(THIS_FILE, 2453, &control_data->facing_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 2454, &control_data->aiming_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 2455, &control_data->looking_vector);
	match_assert_valid_real_point3d(THIS_FILE, 2456, &control_data->gaze_position);
	match_assert(THIS_FILE, 2457, control_data->weapon_set.weapon_indices[_unit_weapon_set_primary]==NONE || (control_data->weapon_set.weapon_indices[_unit_weapon_set_primary]>=0 && control_data->weapon_set.weapon_indices[_unit_weapon_set_primary]<k_maximum_weapons_per_unit));
	match_assert(THIS_FILE, 2458, control_data->weapon_set.weapon_indices[_unit_weapon_set_secondary]==NONE || (control_data->weapon_set.weapon_indices[_unit_weapon_set_secondary]>=0 && control_data->weapon_set.weapon_indices[_unit_weapon_set_secondary]<k_maximum_weapons_per_unit));
	match_assert(THIS_FILE, 2459, control_data->weapon_set.weapon_indices[_unit_weapon_set_primary]==NONE || (control_data->weapon_set.weapon_indices[_unit_weapon_set_primary]!=control_data->weapon_set.weapon_indices[_unit_weapon_set_secondary]));
	match_assert(THIS_FILE, 2460, control_data->grenade_index==NONE || (control_data->grenade_index>=0 && control_data->grenade_index<k_unit_grenade_types_count));
	match_assert(THIS_FILE, 2461, control_data->zoom_level==NONE || (control_data->zoom_level>=0));
	match_assert_valid_real(THIS_FILE, 2462, control_data->primary_trigger);
	match_assert_valid_real(THIS_FILE, 2463, control_data->secondary_trigger);
	match_assert(THIS_FILE, 2464, aim_assist_targeting_valid((const s_aim_assist_targeting_result *) control_data->aim_assist_data));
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
			match_assert(THIS_FILE, 4266, parent_unit_definition);

			result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4268, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);
		}
	}

	return result;
}

void unit_get_body_position(long unit_index, real_point3d *body_position)
{
	object_marker body_marker;

	object_get_markers_by_string_id(unit_index, _string_id_body, &body_marker, 1);
	*body_position = body_marker.matrix.position;
}

void unit_get_facing_vector(long unit_index, real_vector3d *facing_vector)
{
	object_get_orientation(unit_index, facing_vector, NULL);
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

	match_assert(THIS_FILE, 6341, current_index>=0 && current_index<k_unit_grenade_types_count);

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

void unit_verify_inventory(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	long inventory_index;
	long weapon_set_index;
	unsigned long current_weapon_flags = 0;

	match_assert(THIS_FILE, 10383, unit->unit.current_weapon_set.set_identifier==unit->unit.desired_weapon_set.set_identifier);

	for (weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
	{
		if (unit->unit.current_weapon_set.weapon_indices[weapon_set_index] != NONE)
		{
			long weapon_inventory_index = unit->unit.current_weapon_set.weapon_indices[weapon_set_index];

			SET_BIT(current_weapon_flags, weapon_inventory_index, true);
			match_assert(THIS_FILE, 10392, weapon_inventory_index>=0 && weapon_inventory_index<k_maximum_weapons_per_unit);
			match_assert(THIS_FILE, 10393, unit->unit.weapon_object_indices[weapon_inventory_index]!=NONE);
		}

		if (unit->unit.desired_weapon_set.weapon_indices[weapon_set_index] != NONE)
		{
			match_assert(THIS_FILE, 10398, unit->unit.desired_weapon_set.weapon_indices[weapon_set_index]>=0 && unit->unit.desired_weapon_set.weapon_indices[weapon_set_index]<k_maximum_weapons_per_unit);
		}
	}

	for (inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
	{
		if (unit->unit.weapon_object_indices[inventory_index] != NONE)
		{
			weapon_datum *weapon = weapon_get(unit->unit.weapon_object_indices[inventory_index]);

			match_assert(THIS_FILE, 10410, TEST_FLAG(weapon->item.flags, _item_in_unit_inventory_bit));
			match_assert(THIS_FILE, 10411, TEST_FLAG(weapon->item.flags, _item_hidden_in_unit_inventory_bit)==!TEST_BIT(current_weapon_flags, inventory_index));
			match_assert(THIS_FILE, 10412, weapon->item.inventory_unit_index==unit_index);
		}
	}
}

bool unit_clip_vector_to_aiming_screen_bounds(long unit_index, real_vector3d *vector, bool use_looking_screen)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 6148, unit)->unit.animation_storage);
	bool clipped = false;
	real_rectangle2d const *bounds;
	bool needs_clipping;

	match_assert_valid_real_normal3d(THIS_FILE, 6153, vector);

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
			match_assert_valid_real_normal3d(THIS_FILE, 6184, &relative_forward);

			cross_product3d(&relative_up, &relative_forward, &relative_left);
			cross_product3d(&relative_forward, &relative_left, &relative_up);
			if (normalize3d(&relative_up) == 0.0f)
			{
				perpendicular3d(&relative_forward, &relative_up);
				normalize3d(&relative_up);
			}
		}

		match_assert_valid_real_vector3d_axes2(THIS_FILE, 6200, &relative_forward, &relative_up);

		{
			real_vector3d relative_vector;

			matrix4x3_from_point_and_vectors(&matrix, global_origin3d, &relative_forward, &relative_up);
			match_assert_valid_real_matrix4x3(THIS_FILE, 6207, &matrix);

			matrix4x3_inverse_transform_normal(&matrix, vector, &relative_vector);
			match_assert_valid_real_vector3d(THIS_FILE, 6209, &relative_vector);
			euler_angles2d_from_vector3d(&relative_aiming_angles, &relative_vector);
		}

		match_assert_valid_real(THIS_FILE, 6212, relative_aiming_angles.pitch);
		match_assert_valid_real(THIS_FILE, 6213, relative_aiming_angles.yaw);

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

			match_assert_valid_real(THIS_FILE, 6244, relative_aiming_angles.pitch);
			match_assert_valid_real(THIS_FILE, 6245, relative_aiming_angles.yaw);

			vector3d_from_euler_angles2d(&relative_vector, &relative_aiming_angles);
			match_assert_valid_real_vector3d(THIS_FILE, 6248, &relative_vector);
			matrix4x3_transform_normal(&matrix, &relative_vector, vector);
			match_assert_valid_real_vector3d(THIS_FILE, 6250, vector);
		}
	}

	return clipped;
}

bool unit_seat_allows_noncombatants(long vehicle_index, short seat_index)
{
	unit_datum *vehicle = unit_get(vehicle_index);
	unit_definition *vehicle_definition = unit_definition_get(vehicle->definition_index);
	bool allows_noncombatants = false;

	if (seat_index >= 0 && seat_index < match_assert_return(THIS_FILE, 6927, vehicle_definition)->unit.seats.count)
	{
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6929, vehicle_definition)->unit.seats, seat_index, unit_seat);

		allows_noncombatants = seat->flags.test(_unit_seat_allow_noncombatants_bit);
	}

	return allows_noncombatants;
}

bool unit_seat_is_being_boarded(long unit_index, short destination_seat_index)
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
			match_assert(THIS_FILE, 4345, unit_definition);
			unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4346, unit_definition)->unit.seats, passenger_iterator.m_passenger_seat_index, unit_seat);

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

static void unit_add_initial_weapons(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 7088, unit_definition);

	for (long index = 0; index < unit_definition->unit.initial_weapons.count; index++)
	{
		unit_initial_weapon *initial_weapon = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7092, unit_definition)->unit.initial_weapons, index, unit_initial_weapon);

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

void unit_create_children(long unit_index)
{
	unit_add_initial_weapons(unit_index);
	unit_action_submit(unit_index, _unit_action_primary_weapon_switch);
	unit_update_driver_and_gunner(unit_index);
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
	plan->stopped = (real)fabs(plan->initial_p) < 0.001f && (real)fabs(plan->initial_v) < 0.001f;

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
		real stop_t = (real)fabs(plan->initial_v) / acceleration_limit;
		bool stop_by_accelerating = plan->initial_v > 0.0f;

		if ((stop_t / 2.0f) * plan->initial_v / 2.0f + plan->initial_p < 0.0f)
		{
			/* a place for a breakpoint */
			if ((real)fabs(current_location - 0.0) < 0.001f && (real)fabs(current_velocity + 0.063256) < _real_epsilon)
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
				match_assert(THIS_FILE, 2816, plan->initial_p > -1e-03f);
				match_assert(THIS_FILE, 2817, plan->initial_v < 0);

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

					match_assert(THIS_FILE, 2868, disc >= 0);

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

				match_assert(THIS_FILE, 2883, t >= 0);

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

					match_assert(THIS_FILE, 2968, coasting_vel < 0);
					plan->coast_t = extra_d / coasting_vel;
					match_assert(THIS_FILE, 2970, plan->coast_t >= 0);
					match_assert(THIS_FILE, 2971, plan->coast_t + actual_t >= t);
				}
				else
				{
					plan->coast_t = 0.0f;
				}
			}
		}

		match_assert(THIS_FILE, 2980, REAL_MAX != plan->accel_a);
		match_assert(THIS_FILE, 2981, REAL_MAX != plan->accel_t);
		match_assert(THIS_FILE, 2982, REAL_MAX != plan->coast_t);
		match_assert(THIS_FILE, 2983, REAL_MAX != plan->decel_a);
		match_assert(THIS_FILE, 2984, REAL_MAX != plan->decel_t);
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

		match_assert(THIS_FILE, 3061, t_extension > 0);

		a = acceleration_limit;
		b = (adjust_plan->coast_t + t_extension) * acceleration_limit;
		c = -t_extension * (real)fabs(adjust_plan->accel_a * adjust_plan->accel_t + adjust_plan->initial_v);
		disc = b * b - 4.0f * a * c;
		match_assert(THIS_FILE, 3083, disc >= 0);

		t_chop = (-b + square_root(disc)) / (2.0f * a);
		t_chop = MIN(t_chop, MIN(adjust_plan->accel_t, adjust_plan->decel_t));
		if (t_chop > 0.0f)
		{
			real new_coasting_vel = (adjust_plan->accel_t - t_chop) * adjust_plan->accel_a + adjust_plan->initial_v;

			if ((real)fabs(new_coasting_vel) < _real_epsilon)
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
				match_assert(THIS_FILE, 3115, (adjust_plan->accel_t >= 0) && (adjust_plan->decel_t >= 0));
			}
		}
	}
}

void unit_control_clear(unit_control_data *data)
{
	memset(data, 0, sizeof(unit_control_data));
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

bool unit_put_away_weapon(long unit_index, short weapon_set_index, bool immediate)
{
	unit_datum *unit = unit_get(unit_index);
	bool success = false;

	match_assert(THIS_FILE, 7716, weapon_set_index>=0 && weapon_set_index<k_unit_weapon_set_count);

	if (unit->unit.current_weapon_set.weapon_indices[weapon_set_index] != NONE
		&& unit->unit.desired_weapon_set.weapon_indices[weapon_set_index] != NONE)
	{
		unit_action_request request;

		unit->unit.desired_weapon_set.weapon_indices[weapon_set_index] = NONE;

		memset(&request, 0, sizeof(request));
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

void unit_seat_try_opening(long unit_index, long seat_index, bool immediate, bool start_only)
{
	if (unit_index != NONE && seat_index != NONE)
	{
		unit_datum *parent_unit = unit_get(unit_index);
		unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
		match_assert(THIS_FILE, 11126, parent_unit_definition);
		unit_seat *seat_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 11128, parent_unit_definition)->unit.seats, seat_index, unit_seat);

		if (seat_definition->flags.test(_unit_seat_occupant_causes_open_close_bit))
		{
			unit_action_request request;

			memset(&request, 0, sizeof(request));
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
		match_assert(THIS_FILE, 11156, parent_unit_definition);
		unit_seat *seat_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 11158, parent_unit_definition)->unit.seats, seat_index, unit_seat);

		if (seat_definition->flags.test(_unit_seat_occupant_causes_open_close_bit))
		{
			unit_action_request request;

			memset(&request, 0, sizeof(request));
			request.type = _unit_action_close;
			request.vehicle_open_or_close.immediate = immediate;
			request.vehicle_open_or_close.startup_only = start_only;
			unit_action_submit(unit_index, &request);
		}
	}
}

void unit_build_unit_interface_state(long unit_index, unit_interface_state *state)
{
	unit_datum *unit = unit_get(unit_index);

	memset(state, 0, sizeof(unit_interface_state));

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
		unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5923, parent_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

		state->grenades_disabled = !parent_seat->flags.test(_unit_seat_allows_weapons_bit);
	}
}

bool unit_can_pickup_weapon(long unit_index, long weapon_index, unit_weapon_pickup_result *result)
{
	bool can_pickup = false;

	if (unit_can_use_weapon(unit_index, weapon_index))
	{
		unit_datum *unit = unit_get(unit_index);
		weapon_datum *new_weapon = weapon_get(weapon_index);
		weapon_definition const *new_weapon_definition = weapon_definition_get(new_weapon->definition_index);
		match_assert(THIS_FILE, 7937, new_weapon_definition);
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
				weapon_magazine_definition *new_weapon_magazine = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7957, new_weapon_definition)->weapon.magazines, magazine_index, weapon_magazine_definition);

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

		match_assert(THIS_FILE, 8018, result);
		memset(result, 0, sizeof(*result));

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

		memset(pick_up_dual_wield, 0, sizeof(pick_up_dual_wield));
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

void unit_delete_all_weapons(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
	if (unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] != NONE)
	{
		unit_action_request request;

		memset(&request, 0, sizeof(request));
		request.type = _unit_action_primary_weapon_switch;
		request.weapon_switch.force_immediate_switch = true;
		unit_action_submit(unit_index, &request);
	}

	unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
	if (unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary] != NONE)
	{
		unit_action_request request;

		memset(&request, 0, sizeof(request));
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

				match_assert(THIS_FILE, 7519, unit_get_current_secondary_weapon(unit_index)==NONE);
			}

			if (can_pick_up && mode == _unit_add_weapon_swap_for_primary_weapon)
			{
				long backpack_weapon_index = unit_get_current_backpack_weapon(unit_index);

				if (backpack_weapon_index != NONE)
				{
					unit_action_request request;

					memset(&request, 0, sizeof(request));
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

				memset(&request, 0, sizeof(request));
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

					memset(&request, 0, sizeof(request));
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
				memset(&request, 0, sizeof(request));
				request.type = _unit_action_secondary_weapon_switch;
				request.weapon_switch.force_immediate_switch = true;
				request.weapon_switch.switch_silently = true;
				unit_action_submit(unit_index, &request);
				break;

			default:
				match_unreachable(THIS_FILE, 7684);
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

void unit_force_drop_weapon(long unit_index, long weapon_index, bool desire_new_weapon)
{
	unit_datum *unit = unit_get(unit_index);
	long inventory_index = NONE;

	match_assert(THIS_FILE, 8647, weapon_get(weapon_index)->item.inventory_unit_index==unit_index);

	for (long test_inventory_index = 0; test_inventory_index < k_maximum_weapons_per_unit; test_inventory_index++)
	{
		if (unit->unit.weapon_object_indices[test_inventory_index] == weapon_index)
		{
			inventory_index = test_inventory_index;
			break;
		}
	}

	match_assert(THIS_FILE, 8663, inventory_index>=0 && inventory_index<k_maximum_weapons_per_unit);

	if (inventory_index == unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary])
	{
		unit_action_request request;

		memset(&request, 0, sizeof(request));
		request.type = _unit_action_primary_weapon_drop;
		request.weapon_drop.dont_ready_next_weapon = !desire_new_weapon;
		unit_action_submit(unit_index, &request);
	}
	else if (inventory_index == unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary])
	{
		unit_action_request request;

		memset(&request, 0, sizeof(request));
		request.type = _unit_action_secondary_weapon_drop;
		request.weapon_drop.dont_ready_next_weapon = !desire_new_weapon;
		unit_action_submit(unit_index, &request);
	}
	else
	{
		unit_inventory_drop_weapon(unit_index, (short)inventory_index, _unit_drop_type_default, desire_new_weapon);
	}

	match_assert(THIS_FILE, 8696, unit->unit.weapon_object_indices[inventory_index]==NONE);

	unit_verify_inventory(unit_index);
}

void unit_set_weapon_type(long unit_index, long inventory_index, long weapon_definition_index, short multiplayer_weapon_identifier, s_unit_weapon_set const *desired_weapon_set)
{
	unit_datum *unit = unit_get(unit_index);
	long current_definition_index = NONE;
	short original_multiplayer_weapon_identifier = NONE;
	long previous_weapon_count = 0;
	long weapon_index;

	match_assert(THIS_FILE, 10547, game_is_distributed());
	match_assert(THIS_FILE, 10548, game_is_predicted());

	unit_verify_inventory(unit_index);

	match_assert(THIS_FILE, 10554, inventory_index>=0 && inventory_index<k_maximum_weapons_per_unit);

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
			match_assert(THIS_FILE, 10586, unit->unit.weapon_object_indices[inventory_index]==NONE);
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

				match_assert(THIS_FILE, 10604, !TEST_FLAG(weapon->object.flags, _object_in_limbo_bit));
				match_assert(THIS_FILE, 10605, weapon->object.parent_object_index==NONE);

				if (multiplayer_weapon_identifier != NONE)
				{
					game_engine_multiplayer_weapon_register(weapon_index, multiplayer_weapon_identifier);
				}

				unit_inventory_set_weapon_index(unit_index, inventory_index, weapon_index, (e_unit_drop_type)NONE);

#ifndef TAG_BUILD
				NETWORK_EVENT(_network_event_level_status, ("simulation:weapons: gamestate 0x%08X unit 0x%08X pickup %s/%d",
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

			memset(&request, 0, sizeof(request));
			request.type = _unit_action_primary_weapon_switch;
			request.weapon_switch.force_immediate_switch = true;
			request.weapon_switch.switch_silently = true;
			unit_action_submit(unit_index, &request);
		}
	}
}

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);
bool unit_update_weapons(long unit_index);
bool unit_update_aiming(long unit_index);
// Provisional names for the local player input notification and the assertion guard.
void player_control_update_host_weapon_state(void);
extern bool g_havok_skip_game_state_procs;
void object_deplete_body(long object_index, s_damage_owner const *depleter, bool can_euthanize_parents, bool special_death, bool unknown, long unknown_index);
bool unit_apply_ping(long unit_index, long ping_type, short body_part, real_vector3d const *damage_vector);
void unit_died(long unit_index, long death_acceleration_node_index, real_vector3d const *death_acceleration, bool created_dead, bool about_to_be_destroyed);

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

bool unit_fix_position(long unit_index, long line_of_site_object_index, real_point3d const *new_position, real_point3d *final_position, real minimum_xy_radius, real max_radius_fudge_factor, bool fix_below_new_position)
{
	object_header_datum *object_header = object_header_get(unit_index);
	unit_datum *unit = unit_get(unit_index);
	real_point3d fixed_position;
	bool success = false;

	profile_enter(L"unit_fix_position");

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
		match_vassert(THIS_FILE, 1339, g_havok_skip_game_state_procs, "Trying to fix the position of a unit while havok rigid bodies aren't active. WTF?");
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

	profile_exit();

	return success;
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

void unit_inventory_set_weapon_index(long unit_index, short inventory_index, long weapon_index, e_unit_drop_type drop_type)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 8900, inventory_index>=0 && inventory_index<k_maximum_weapons_per_unit);
	match_assert(THIS_FILE, 8906, inventory_index!=unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]);
	match_assert(THIS_FILE, 8907, inventory_index!=unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary]);

	if (weapon_index != NONE)
	{
		unit_take_item(unit_index, weapon_index);

		match_assert(THIS_FILE, 8915, unit->unit.weapon_object_indices[inventory_index]==NONE);

		unit->unit.weapon_object_indices[inventory_index] = weapon_index;
		unit->unit.weapon_last_used_at_game_time[inventory_index] = 0;
	}
	else
	{
		weapon_index = unit->unit.weapon_object_indices[inventory_index];

		match_assert(THIS_FILE, 8926, weapon_index!=NONE);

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
	player_control_update_host_weapon_state();
}

bool unit_update(long unit_index)
{
	bool awake = false;

	profile_enter(L"unit_update");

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

	profile_exit();

	return awake;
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
		object_deplete_body(unit_index, global_damage_owner_unknown, false, false, false, NONE);
		object_deplete_shield(unit_index);

		unit_delete_all_weapons(unit_index);
		unit_delete_current_equipment(unit_index);
		memset(unit->unit.grenade_counts, 0, sizeof(unit->unit.grenade_counts));

		unit_died(unit_index, NONE, NULL, true, false);
		object_compute_node_matrices(unit_index);
	}
}

void unit_create_reflexive_damage(long unit_index, long damage_effect_index)
{
	unit_datum *owner_unit = unit_get(unit_index);

	if (game_is_predicted())
	{
		long user_index = user_index_from_unit_index(unit_index);

		if (user_index != NONE)
		{
			s_damage_owner damage_owner = { NONE, NONE, NONE };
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
