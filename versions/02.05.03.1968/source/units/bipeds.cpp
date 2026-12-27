/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_moving.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/sector.h"
#include "ai/ai_debug.h"
#include "ai/ai_communication.h"
#include "cutscene/cinematics.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cutscene/recorded_animations.h"
#include "devices/device_machines.h"
#include "effects/material_effects.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_rumble.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_debug.h"
#include "physics/collision_features.h"
#include "physics/collision_model_definitions.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/physics.h"
#include "physics/physics_constants.h"
#include "render/old_render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/biped_limp_noodle.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_dialogue.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\units\\bipeds.cpp"

#define DEGREES_TO_RADIANS(degrees) ((real)((degrees) * 3.14159265358979 / 180.0))
#define M_SQRT1_2 0.70710678f
#define M_SQRT1_3 0.57735027f

enum
{
	MAXIMUM_BIPED_PHYSICS_COLLISIONS = 16,
	NUMBER_OF_BIPED_METERS = 10
};

enum
{
	_biped_physics_in_airborne_bit = 0,
	_biped_physics_in_slipping_bit,
	_biped_physics_in_crouched_bit,
	_biped_physics_in_trying_to_stand_bit,
	_biped_physics_in_flying_bit,
	_biped_physics_in_absolute_movement_bit,
	_biped_physics_in_no_collision_bit,
	_biped_physics_in_dead_bit,
	_biped_physics_in_pass_through_bipeds_bit,
	_biped_physics_in_climb_anything_bit,
	_biped_physics_in_unknown10_bit,
	_biped_physics_in_player_bit,
	NUMBER_OF_BIPED_PHYSICS_IN_FLAGS
};

enum
{
	_biped_physics_out_airborne_bit = 0,
	_biped_physics_out_slipping_bit,
	_biped_physics_out_cannot_stand_bit,
	_biped_physics_out_splatter_bit,
	_biped_physics_out_volatile_collision_bit,
	NUMBER_OF_BIPED_PHYSICS_OUT_FLAGS
};

/* ---------- types */

struct biped_physics
{
	long biped_index;
	word in_flags;
	real_point3d position;
	real_vector3d forward;
	real_vector3d aiming;
	real_vector3d velocity;
	real crouch_velocity;
	real_vector3d movement_desired;
	real movement_penalty;
	real acceleration_maximum;
	real airborne_acceleration_maximum;
	real height;
	real width;
	real ground_tangential_velocity_max;
	real ground_tangential_angle;
	real minimum_normal_k;
	real downhill_k0;
	real downhill_k1;
	real downhill_velocity_scale;
	real uphill_k0;
	real uphill_k1;
	real uphill_velocity_scale;
	real_plane3d ground_plane;
	long existing_support_surface_index;
	real gravity;
	long bumped_object_index;
	long elevator_object_index;
	word out_flags;
	long stick_surface_index;
	long support_surface_index;
	long support_object_index;
	unsigned long support_bsp_reference;
	real_point3d new_position;
	real_vector3d new_velocity;
	real landing_velocity;
	real collision_velocity;
};

/* ---------- prototypes */

static bool unit_animation_vehicle_ik(long state_name);
static bool biped_animation_weapon_ik(long biped_index);
static bool biped_find_ground_surface(long biped_index, real ground_distance, real_vector3d const *ground_direction, real_point3d *surface_point, real_vector3d *surface_normal, long *surface_index, long *object_index, unsigned long *bsp_reference);
static void biped_verify_object_vectors(long biped_index, char const *debug_string);
static void biped_reset_pathfinding_location(long biped_index);
static void biped_update_turning(long biped_index, unit_animation_update_data *animation);
static void biped_update_moving(long biped_index, unit_animation_update_data *animation);
static real biped_sprint_scale(long biped_index, biped_datum *biped);
static void biped_bumped_object(long biped_index, long object_index, real_vector3d const *old_velocity);
static void biped_falling_danger(long biped_index);
static void biped_vehicle_speech(long biped_index);
static bool biped_check_discard(long biped_index);
static void biped_falling_damage(long biped_index, real collision_velocity);
static void biped_update_dead(long biped_index, unit_animation_update_data *animation);
static void biped_apply_rotation(long biped_index);
static void biped_update_airborne(long biped_index, unit_animation_update_data *animation);
static void biped_start_landing(long biped_index, real landing_velocity);
static void biped_update_landing(long biped_index, unit_animation_update_data *animation);
static void biped_update_slipping(long biped_index, unit_animation_update_data *animation);
static void biped_update_jumping(long biped_index, unit_animation_update_data *animation);
static bool biped_jump(long biped_index);
static void biped_update_physics(long biped_index, biped_physics *physics);
static void biped_try_to_make_footsteps(long biped_index);
static void biped_make_footstep(long biped_index, short event_index, short contact_point_index);
static void biped_find_nearby_structure_surface(long biped_index);
static void biped_snap_facing(long biped_index);

/* ---------- globals */

bool rider_ejection = true;
bool debug_objects_biped_autoaim_pills = false;
bool debug_objects_biped_physics_pills = false;
status_line biped_meters[NUMBER_OF_BIPED_METERS];
bool debug_biped_physics = false;
bool debug_biped_skip_update = false;
bool debug_biped_skip_collision = false;
bool debug_biped_limp_body_disable = false;
bool biped_meter_display = false;

/* ---------- public code */

void bipeds_initialize(void)
{
	status_line_initialize(biped_meters, &biped_meter_display, NUMBER_OF_BIPED_METERS);
}

void bipeds_dispose(void)
{
}

void bipeds_initialize_for_new_map(void)
{
}

void bipeds_dispose_from_old_map(void)
{
}

void biped_initialize_for_new_structure_bsp(long biped_index)
{
}

void biped_dispose_from_old_structure_bsp(long biped_index)
{
	biped_reset_pathfinding_location(biped_index);
}

void biped_place(long biped_index, s_scenario_biped *scenario_biped)
{
	unit_place(biped_index, &scenario_biped->unit);
	object_add_scenario_permutation(biped_index, &scenario_biped->permutation);
}

void biped_adjust_placement(long object_index, object_placement_data *data)
{
	biped_datum *biped = biped_get(object_index);
	biped_definition *definition = biped_definition_get(biped->definition_index);

	if (TEST_FLAG(definition->biped.flags, _biped_pill_centered_at_origin_bit) &&
		!TEST_FLAG(definition->biped.flags, _biped_flying_bit))
	{
		point_from_line3d(&data->position, &data->up, (real)(definition->biped.collision_radius), &data->position);
	}
}

bool biped_new(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *definition = biped_definition_get(biped->definition_index);

	biped->biped.ground_plane = depths_of_hell;
	biped->biped.jump_recovery_timer = SCHAR_MAX;
	object_get_origin(biped_index, &biped->biped.pathfinding_point);
	biped_reset_pathfinding_location(biped_index);
	biped->biped.impact_target_object_index = NONE;

	if (TEST_FLAG(definition->biped.flags, _biped_climbs_anything_bit))
	{
		biped_find_nearby_structure_surface(biped_index);
	}

	biped_snap_facing(biped_index);

	biped->biped.elevator_ticks = 0;
	biped->biped.elevator_object_index = NONE;
	biped->biped.lean = 0.0f;
	biped->biped.player_melee_combo_requested = false;
	biped->biped.player_melee_impulse = _string_id_invalid;
	biped->biped.player_melee_ticks = 0;
	biped->biped.player_melee_attack_tick = 0;
	biped->biped.player_melee_combo_tick = 0;

	return true;
}

void biped_delete(long biped_index)
{
}

bool biped_update(long biped_index)
{
	static profile_section profile_section_biped_update = { "biped_update", NONE, true };

	biped_datum *biped = biped_get(biped_index);
	biped_definition *definition = biped_definition_get(biped->definition_index);
	unit_animation_update_data animation;

	if (debug_biped_skip_update)
	{
		return true;
	}

	profile_enter(profile_section_biped_update);

	biped_verify_object_vectors(biped_index, "pre-update");

	animation.state_desired = _string_id_idle;
	animation.crouching = false;

	if (biped->object.parent_object_index != NONE)
	{
		object_datum *object = object_get(biped->object.parent_object_index);

		if (object->object.type == _object_type_vehicle)
		{
			vehicle_datum *vehicle = vehicle_get(biped->object.parent_object_index);

			biped_vehicle_speech(biped_index);

			if (TEST_FLAG(biped->unit.control_flags, _unit_control_action_bit))
			{
				unit_action_submit(biped_index, _unit_action_vehicle_exit);
			}

			if (rider_ejection && vehicle->object.up.k < 0.0f && TEST_FLAG(vehicle->object.flags, _object_on_ground_bit))
			{
				unit_action_submit(biped_index, _unit_action_vehicle_exit_immediate);
			}
		}
		else if (object->object.type == _object_type_biped)
		{
			animation.state_desired = TEST_FLAG(object->object.damage_flags, _object_dead_bit) ? _string_id_feeding : _string_id_melee_continuous;
		}
	}
	else
	{
		bool can_melee;

		biped_snap_facing(biped_index);

		if (TEST_FLAG(biped->object.damage_flags, _object_dead_bit) ||
			(!TEST_FLAG(definition->biped.flags, _biped_flying_bit) && !TEST_FLAG(definition->biped.flags, _biped_climbs_anything_bit)))
		{
			biped->unit.desired_facing_vector.k = 0.0f;
			if (normalize3d(&biped->unit.desired_facing_vector) == 0.0f)
			{
				biped->unit.desired_facing_vector = *global_forward3d;
			}
		}

		switch (biped->object.animation.get_state_name())
		{
		case _string_id_move_front:
		case _string_id_move_back:
		case _string_id_move_left:
		case _string_id_move_right:
			biped->biped.state = _biped_state_moving;
			break;

		case _string_id_idle:
		case _string_id_turn_left:
		case _string_id_turn_right:
			biped->biped.state = _biped_state_idle;
			break;

		default:
			biped->biped.state = _biped_state_unknown;
			break;
		}

		if (magnitude_squared3d(&biped->unit.throttle) < 0.1f * 0.1f)
		{
			biped->unit.throttle = *global_zero_vector3d;
		}

		if (TEST_FLAG(biped->biped.flags, _biped_airborne_bit))
		{
			if (biped->biped.airborne_ticks < SCHAR_MAX)
			{
				biped->biped.airborne_ticks += 1;
			}
		}
		else
		{
			biped->biped.airborne_ticks = 0;
		}

		if (TEST_FLAG(biped->biped.flags, _biped_slipping_bit))
		{
			if (biped->biped.slipping_ticks < SCHAR_MAX)
			{
				biped->biped.slipping_ticks += 1;
			}
		}
		else
		{
			biped->biped.slipping_ticks = 0;
		}

		animation.state_desired = _string_id_idle;
		animation.crouching = TEST_FLAG(biped->unit.control_flags, _unit_control_crouch_modifier_bit);

		biped_verify_object_vectors(biped_index, "pre-turning");

		if (!TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
		{
			biped_update_turning(biped_index, &animation);
			biped_verify_object_vectors(biped_index, "post-turning");
		}

		biped_update_moving(biped_index, &animation);
		biped_verify_object_vectors(biped_index, "post-moving");

		if (TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
		{
			biped_update_dead(biped_index, &animation);
		}
		else if (TEST_FLAG(biped->biped.flags, _biped_airborne_bit))
		{
			biped_update_airborne(biped_index, &animation);
		}
		else if (biped->biped.landing != NONE)
		{
			biped_update_landing(biped_index, &animation);
		}
		else if (TEST_FLAG(biped->biped.flags, _biped_slipping_bit))
		{
			biped_update_slipping(biped_index, &animation);
		}

		biped_verify_object_vectors(biped_index, "post-dead/air/land/slip");

		if (biped->biped.player_melee_ticks)
		{
			if (biped->biped.player_melee_combo_requested != true &&
				biped->biped.player_melee_ticks <= biped->biped.player_melee_combo_tick &&
				TEST_FLAG(biped->unit.control_flags, _unit_control_melee_attack_bit))
			{
				biped->biped.player_melee_combo_requested = true;
			}

			if (biped->biped.player_melee_ticks == biped->biped.player_melee_attack_tick)
			{
				long melee_hit = 0;

				switch (biped->biped.player_melee_impulse)
				{
				case _string_id_melee_2ndhit:
					melee_hit = 1;
					break;

				case _string_id_melee_3rdhit:
					melee_hit = 2;
					break;
				}

				unit_cause_player_melee_damage(biped_index, melee_hit);
			}

			biped->biped.player_melee_ticks -= 1;
		}

		can_melee = biped->biped.player_melee_combo_requested || !biped->biped.player_melee_ticks;

		if (can_melee && biped->unit.player_index != NONE)
		{
			long weapon_index = unit_inventory_get_weapon(biped_index, unit_get(biped_index)->unit.current_weapon_index);
			string_id impulse_name = _string_id_invalid;
			long first_person_weapon_message = NONE;
			string_id first_person_animation = _string_id_invalid;

			switch (biped->biped.player_melee_impulse)
			{
			case _string_id_invalid:
				if (TEST_FLAG(biped->unit.control_flags, _unit_control_melee_attack_bit))
				{
					if (weapon_has_first_person_melee_combo(weapon_index))
					{
						impulse_name = _string_id_melee_1sthit;
						first_person_weapon_message = _first_person_weapon_message_melee_1sthit;
						first_person_animation = _string_id_melee_1sthit;
					}
					else
					{
						impulse_name = _string_id_melee;
						first_person_weapon_message = _first_person_weapon_message_melee;
						first_person_animation = _string_id_melee;
					}
				}
				break;

			case _string_id_melee_1sthit:
				if (!biped->biped.player_melee_combo_requested)
				{
					impulse_name = _string_id_melee_1sthit2idle;
					first_person_weapon_message = _first_person_weapon_message_melee_1sthit2idle;
				}
				else
				{
					impulse_name = _string_id_melee_2ndhit;
					first_person_weapon_message = _first_person_weapon_message_melee_2ndhit;
					first_person_animation = _string_id_melee_2ndhit;
				}
				break;

			case _string_id_melee_2ndhit:
				if (!biped->biped.player_melee_combo_requested)
				{
					impulse_name = _string_id_melee_2ndhit2idle;
					first_person_weapon_message = _first_person_weapon_message_melee_2ndhit2idle;
				}
				else
				{
					first_person_weapon_message = _first_person_weapon_message_melee_3rdhit;
					impulse_name = _string_id_melee_3rdhit;
					first_person_animation = _string_id_melee_3rdhit;
				}
				break;
			}

			biped->biped.player_melee_combo_requested = false;
			biped->biped.player_melee_impulse = _string_id_invalid;

			if (impulse_name != _string_id_invalid && !weapon_prevents_melee_attack(weapon_index) && biped->unit.current_zoom_level == NONE)
			{
				unit_action_request request;

				biped->biped.player_melee_impulse = impulse_name;
				unit_action_interrupted(biped_index, _unit_action_weapon_primary_reload);
				request.type = _unit_action_melee;
				request.melee.animation_name = impulse_name;
				unit_action_submit(biped_index, request);
				first_person_weapon_message_from_unit(biped_index, (short)first_person_weapon_message);

				if (first_person_animation != _string_id_invalid)
				{
					struct animation const *weapon_animation = weapon_get_first_person_animation(weapon_index, first_person_animation, NULL);

					if (weapon_animation)
					{
						biped->biped.player_melee_ticks = (char)weapon_animation->frame_count;
						biped->biped.player_melee_attack_tick = biped->biped.player_melee_ticks - weapon_animation->private_key_frame_index;
						biped->biped.player_melee_combo_tick = biped->biped.player_melee_ticks - weapon_animation->private_second_key_frame_index;

						if (biped->biped.player_melee_impulse == _string_id_melee || biped->biped.player_melee_impulse == _string_id_melee_3rdhit)
						{
							short reduction = biped->biped.player_melee_ticks >> 2;

							biped->biped.player_melee_ticks -= reduction;
							biped->biped.player_melee_attack_tick -= reduction;
						}
					}
				}
			}
		}

		biped_try_to_make_footsteps(biped_index);
		biped_falling_danger(biped_index);
		biped_check_discard(biped_index);
	}

	biped->unit.animation_update = animation;

	if (TEST_FLAG(biped->object.damage_flags, _object_dead_bit) && TEST_FLAG(biped->object.flags, _object_at_rest_bit))
	{
		biped->object.idle_ticks += 1;
	}
	else
	{
		biped->object.idle_ticks = 0;
	}

	biped_verify_object_vectors(biped_index, "post-update");

	profile_exit(profile_section_biped_update);

	return true;
}

void biped_export_function_values(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *definition = biped_definition_get(biped->definition_index);
	short function_index;

	for (function_index = 0; function_index < NUMBER_OF_INCOMING_OBJECT_FUNCTIONS; function_index++)
	{
		short function_mode = definition->biped.function_modes[function_index];

		if (function_mode != _biped_function_none)
		{
			real value = 0.0f;

			switch (function_mode)
			{
			case _biped_function_flying_speed:
				value = magnitude3d(&biped->object.translational_velocity) / (definition->biped.flying_velocity * SECONDS_PER_TICK);
				value = PIN(value, 0.0f, 1.0f);
				break;
			}

			biped->object.incoming_function_values[function_index] = value;
		}
	}
}

void biped_preprocess_node_orientations(long biped_index, real_orientation *node_orientations)
{
	unit_datum *biped = unit_get(biped_index);

	if (biped->unit.animation.soft_ping.valid())
	{
		biped->unit.animation.soft_ping.get_node_orientations(&biped->object.animation, NULL, 1.0f, node_orientations);
	}

	biped_verify_object_vectors(biped_index, "preprocess-nodes");
}

void biped_postprocess_node_orientations(long biped_index, real_matrix4x3 *node_matrices)
{
	unit_datum *unit = unit_get(biped_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);

	if (!TEST_FLAG(unit_definition->unit.flags, _unit_simple_creature_bit) && unit->object.animation.get_mode_index() != NONE)
	{
		if (unit->object.parent_object_index != NONE && unit_animation_vehicle_ik(unit->object.animation.get_state_name()))
		{
			c_animation2_mode_definition *mode;
			short ik_point_index;

			unit->object.animation.get_stage_classes(&mode, NULL, NULL);

			for (ik_point_index = 0; ik_point_index < mode->m_ik_points.count; ik_point_index++)
			{
				s_animation2_ik_point_definition *ik_point = mode->get_ik_point(ik_point_index);

				object_inverse_kinematics(biped_index, ik_point->marker, unit->object.parent_object_index, ik_point->attach_to_marker, node_matrices);
			}
		}

		if (unit->unit.current_weapon_index != NONE &&
			unit->object.animation.valid() &&
			unit->unit.animation.weapon.valid() &&
			biped_animation_weapon_ik(biped_index))
		{
			c_animation2_weapon_class_definition *weapon_class;
			short ik_point_index;

			unit->unit.animation.weapon.get_classes(&unit->object.animation, &weapon_class, NULL);

			for (ik_point_index = 0; ik_point_index < weapon_class->m_ik_points.count; ik_point_index++)
			{
				s_animation2_ik_point_definition *ik_point = weapon_class->get_ik_point(ik_point_index);

				object_inverse_kinematics(biped_index, ik_point->marker, unit_get_current_weapon(biped_index), ik_point->attach_to_marker, node_matrices);
			}

			SET_FLAG(unit->unit.animation.flags, _unit_animation_postpone_weapon_ik_until_interpolation_ends_bit, false);
		}
	}
}

static bool unit_animation_vehicle_ik(long state_name)
{
	bool result = true;

	switch (state_name)
	{
	case _string_id_enter:
	case _string_id_exit:
	case _string_id_h_ping:
	case _string_id_landing_dead:
	case _string_id_airborne_dead:
	case _string_id_resurrect_front:
	case _string_id_resurrect_back:
	case _string_id_ai_impulse:
		result = false;
		break;
	}

	return result;
}

static bool biped_animation_weapon_ik(long biped_index)
{
	unit_datum *unit = unit_get(biped_index);
	bool result = !unit->unit.animation.soft_ping.valid();

	if (result)
	{
		switch (unit->unit.animation.action.get_impulse_name(&unit->object.animation))
		{
		case _string_id_invalid:
		case _string_id_fire_1:
		case _string_id_fire_2:
		case _string_id_charged_1:
		case _string_id_charged_2:
		case _string_id_chamber_1:
		case _string_id_chamber_2:
			break;

		default:
			result = false;
			break;
		}

		if (result)
		{
			switch (unit->object.animation.get_state_name())
			{
			case _string_id_enter:
			case _string_id_exit:
			case _string_id_h_ping:
			case _string_id_landing_dead:
			case _string_id_airborne_dead:
			case _string_id_resurrect_front:
			case _string_id_resurrect_back:
			case _string_id_leap_start:
			case _string_id_leap_airborne:
			case _string_id_melee_continuous:
			case _string_id_user_animation:
			case _string_id_ai_impulse:
			case _string_id_flying_front:
			case _string_id_flying_back:
			case _string_id_flying_left:
			case _string_id_flying_right:
				result = false;
				break;
			}

			switch (unit->unit.animation.action.get_impulse_name(&unit->object.animation))
			{
			case _string_id_melee:
			case _string_id_melee_airborne:
			case _string_id_leap_melee:
			case _string_id_throw_grenade:
			case _string_id_melee_1sthit:
			case _string_id_melee_1sthit2idle:
			case _string_id_melee_2ndhit:
			case _string_id_melee_2ndhit2idle:
			case _string_id_melee_3rdhit:
				result = false;
				break;
			}
		}
	}

	return result;
}

void biped_reset(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	csmemset(&biped->biped, 0, sizeof(biped->biped));
	biped->biped.ground_plane = depths_of_hell;
	biped->biped.last_falling_communication_time = NONE;
	biped_reset_pathfinding_location(biped_index);
}

void biped_accelerate(long biped_index, real_vector3d *acceleration)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *definition = biped_definition_get(biped->definition_index);

	if (!TEST_FLAG(definition->unit.flags, _unit_is_special_bit))
	{
		biped_verify_object_vectors(biped_index, "pre-accel");

		if (!TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
		{
			scale_vector3d(acceleration, 0.5f, acceleration);
		}
		if (TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
		{
			biped_stop_limp_body_physics(biped_index);
		}

		add_vectors3d(&biped->object.translational_velocity, acceleration, &biped->object.translational_velocity);
		SET_FLAG(biped->object.flags, _object_at_rest_bit, false);
		SET_FLAG(biped->biped.flags, _biped_slipping_bit, true);
		SET_FLAG(biped->biped.flags, _biped_airborne_bit, true);

		if (TEST_FLAG(biped->object.damage_flags, _object_dead_bit) ||
			TEST_FLAG(definition->biped.flags, _biped_flying_bit) ||
			TEST_FLAG(definition->biped.flags, _biped_climbs_anything_bit))
		{
			real_vector3d angular_acceleration_axis;

			normalize3d(cross_product3d(global_up3d, acceleration, &angular_acceleration_axis));
			vector_from_line3d(&biped->object.angular_velocity, &angular_acceleration_axis, _real_random(get_global_random_seed_address(), THIS_FILE, 1058) * (_pi / 2.0f) * magnitude3d(acceleration), &biped->object.angular_velocity);
		}

		if (biped->object.parent_object_index == NONE)
		{
			real_vector3d new_forward = *acceleration;

			if (normalize3d(&new_forward) > 0.0f)
			{
				biped->object.forward = new_forward;
				biped_snap_facing(biped_index);
				biped_verify_object_vectors(biped_index, "post-accel");
			}
		}
	}
}

void biped_get_sight_position(long biped_index, short estimate_mode, real_point3d const *estimated_body_position, real_vector3d *desired_facing_vector, real_vector3d const *desired_gun_offset, real_point3d *sight_position)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *definition = biped_definition_get(biped->definition_index);

	match_assert(THIS_FILE, 1090, (estimate_mode == _unit_estimate_none) || (estimated_body_position != NULL));
	match_assert(THIS_FILE, 1091, (estimate_mode != _unit_estimate_gun_position) || (desired_facing_vector != NULL));

	if (estimate_mode == _unit_estimate_none)
	{
		object_get_origin(biped_index, sight_position);
	}
	else
	{
		*sight_position = *estimated_body_position;
	}

	if (estimate_mode == _unit_estimate_gun_position)
	{
		real_vector3d desired_left_vector;

		match_assert(THIS_FILE, 1106, desired_facing_vector && desired_gun_offset);

		desired_left_vector.i = -desired_facing_vector->j;
		desired_left_vector.j = desired_facing_vector->i;
		desired_left_vector.k = 0.0f;
		point_from_line3d(sight_position, desired_facing_vector, desired_gun_offset->i, sight_position);
		point_from_line3d(sight_position, &desired_left_vector, (real)(desired_gun_offset->j), sight_position);
		sight_position->z += desired_gun_offset->k;
	}
	else
	{
		real crouch;

		switch (estimate_mode)
		{
		case _unit_estimate_head_standing:
			crouch = 0.0f;
			break;
		case _unit_estimate_head_crouching:
			crouch = 1.0f;
			break;
		default:
			crouch = biped->biped.crouch;
			break;
		}

		sight_position->z += crouch * definition->biped.crouching_camera_height + (1.0f - crouch) * definition->biped.standing_camera_height;
	}
}

void biped_get_physics_pill_from_definition(long biped_index, bool spherical_for_ai, real_point3d *base, real *height, real *width)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *definition = biped_definition_get(biped->definition_index);

	object_get_origin(biped_index, base);

	if (!TEST_FLAG(definition->biped.flags, _biped_pill_centered_at_origin_bit))
	{
		base->z += definition->biped.collision_radius;
	}

	if (TEST_FLAG(definition->biped.flags, _biped_spherical_bit) ||
		(spherical_for_ai && biped->unit.player_index == NONE && !TEST_FLAG(biped->object.flags, _object_cinematic_collision_bit)))
	{
		*height = 0.0f;
	}
	else
	{
		*height = (definition->biped.collision_height_crouching - definition->biped.collision_height_standing) * biped->biped.crouch + definition->biped.collision_height_standing - 2.0f * definition->biped.collision_radius;
	}

	*width = definition->biped.collision_radius;
}

void biped_get_physics_pill(long biped_index, real_point3d *base, real *height, real *width)
{
	biped_get_physics_pill_from_definition(biped_index, true, base, height, width);
}

void biped_get_autoaim_pill(long biped_index, real_point3d *base, real_vector3d *height, real *width)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *definition = biped_definition_get(biped->definition_index);

	if (definition->biped.runtime_pelvis_node_index != NONE && definition->biped.runtime_head_node_index != NONE)
	{
		real_matrix4x3 *pelvis_matrix = object_get_node_matrix(biped_index, definition->biped.runtime_pelvis_node_index);
		real_matrix4x3 *head_matrix = object_get_node_matrix(biped_index, definition->biped.runtime_head_node_index);

		if (TEST_FLAG(definition->biped.flags, _biped_spherical_bit))
		{
			midpoint3d(&pelvis_matrix->position, &head_matrix->position, base);
			*height = *global_zero_vector3d;
		}
		else
		{
			*base = pelvis_matrix->position;
			vector_from_points3d(&pelvis_matrix->position, &head_matrix->position, height);
		}
		*width = definition->biped.autoaim_width;
	}
	else
	{
		real height_scalar;
		real unused_width_scalar;

		biped_get_physics_pill(biped_index, base, &height_scalar, &unused_width_scalar);
		base->z += 0.5f * height_scalar;
		scale_vector3d(global_up3d, height_scalar * 0.5f, height);
		*width = definition->biped.autoaim_width;
	}
}

bool biped_fix_position(long biped_index, long line_of_site_object_index, real_point3d const *new_position, real_point3d *final_position, real max_radius_fudge_factor, bool fix_below_new_position, bool dont_teleport, bool use_radius_as_multiplier)
{
	static profile_section profile_section_biped_fix_position = { "biped_fix_position", NONE, true };

	bool success = false;

	profile_enter(profile_section_biped_fix_position);

	match_assert(THIS_FILE, 1238, final_position || !dont_teleport);

	collision_log_begin_user(THIS_FILE, 1240, _collision_user_bipeds);

	if (biped_index != NONE || line_of_site_object_index != NONE)
	{
		static real_vector3d const fudge_vectors[] =
		{
			{ 0.0f, 0.0f, 0.0f },
			{ 1.0f, 0.0f, 0.0f },
			{ 0.0f, 0.0f, 1.0f },
			{ M_SQRT1_2, 0.0f, M_SQRT1_2 },
			{ M_SQRT1_3, M_SQRT1_3, M_SQRT1_3 },
			{ M_SQRT1_3, -M_SQRT1_3, M_SQRT1_3 },
			{ M_SQRT1_2, M_SQRT1_2, 0.0f },
			{ M_SQRT1_2, -M_SQRT1_2, 0.0f },
			{ 0.0f, M_SQRT1_2, M_SQRT1_2 },
			{ 0.0f, -M_SQRT1_2, M_SQRT1_2 },
			{ -1.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f },
			{ 0.0f, -1.0f, 0.0f },
			{ -M_SQRT1_2, -M_SQRT1_2, 0.0f },
			{ -M_SQRT1_2, M_SQRT1_2, 0.0f },
			{ -M_SQRT1_2, 0.0f, M_SQRT1_2 },
			{ -M_SQRT1_3, -M_SQRT1_3, M_SQRT1_3 },
			{ -M_SQRT1_3, M_SQRT1_3, M_SQRT1_3 },
			{ 0.0f, 0.0f, -1.0f },
			{ M_SQRT1_2, 0.0f, -M_SQRT1_2 },
			{ -M_SQRT1_2, 0.0f, -M_SQRT1_2 },
			{ 0.0f, M_SQRT1_2, -M_SQRT1_2 },
			{ 0.0f, -M_SQRT1_2, -M_SQRT1_2 },
			{ M_SQRT1_3, M_SQRT1_3, -M_SQRT1_3 },
			{ M_SQRT1_3, -M_SQRT1_3, -M_SQRT1_3 },
			{ -M_SQRT1_3, -M_SQRT1_3, -M_SQRT1_3 },
			{ -M_SQRT1_3, M_SQRT1_3, -M_SQRT1_3 },
		};
		biped_datum *biped;
		biped_definition *definition;
		real_point3d fixed_position;
		real_point3d anchor_position;
		real width;
		real height;
		unsigned long collision_flags;

		if (line_of_site_object_index != NONE)
		{
			real dummy;

			object_get_bounding_sphere(line_of_site_object_index, &anchor_position, &dummy);
		}

		{
			bool teleporting_null_object = false;

			if (biped_index == NONE)
			{
				biped_index = line_of_site_object_index;
				teleporting_null_object = true;
			}

			biped = biped_get(biped_index);
			definition = biped_definition_get(biped->definition_index);
			collision_flags = TEST_FLAG(definition->biped.flags, _biped_passes_through_bipeds_bit) ? _collision_test_for_bipeds_passthrough_living_flags : _collision_test_for_bipeds_living_flags;

			if (new_position)
			{
				real_point3d dummy;

				fixed_position = *new_position;
				biped_get_physics_pill(biped_index, &dummy, &height, &width);
			}
			else
			{
				biped_get_physics_pill(biped_index, &fixed_position, &height, &width);
			}

			if (teleporting_null_object)
			{
				biped_index = NONE;
			}

			{
				collision_model_instance instance;
				short fudge_count = NUMBEROF(fudge_vectors) - (fix_below_new_position ? 0 : 9);
				short fudge_index;
				real_vector3d right;
				real_vector3d height_vector;

				if (line_of_site_object_index != NONE)
				{
					if (collision_model_instance_new(&instance, line_of_site_object_index))
					{
					}
					else
					{
						line_of_site_object_index = NONE;
					}
				}

				cross_product3d(&biped->object.forward, &biped->object.up, &right);
				normalize3d(&right);
				scale_vector3d(global_up3d, height, &height_vector);

				if (use_radius_as_multiplier)
				{
					max_radius_fudge_factor *= width;
				}

				for (fudge_index = 0; !success && fudge_index < fudge_count; fudge_index++)
				{
					collision_result result;
					real_point3d fudge_position;

					if (fix_below_new_position)
					{
						point_from_line3d(&fixed_position, &biped->object.forward, fudge_vectors[fudge_index].i * max_radius_fudge_factor, &fudge_position);
						point_from_line3d(&fudge_position, &right, fudge_vectors[fudge_index].j * max_radius_fudge_factor, &fudge_position);
						point_from_line3d(&fudge_position, &biped->object.up, fudge_vectors[fudge_index].k * max_radius_fudge_factor, &fudge_position);
					}
					else
					{
						point_from_line3d(&fixed_position, &fudge_vectors[fudge_index], max_radius_fudge_factor, &fudge_position);
					}

					if (scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&fudge_position)) != NONE)
					{
						collision_model_test_pill_result model_pill_result;
						collision_result collision;

						if (collision_fix_pill(collision_flags, &fudge_position, width * 2.0f, height, width, biped_index, &fudge_position) &&
							!collision_test_pill(collision_flags, &fudge_position, &height_vector, width, biped_index, &result) &&
							(line_of_site_object_index == NONE ||
							!collision_model_test_pill(&instance, &fudge_position, &height_vector, width, &model_pill_result)) &&
							(line_of_site_object_index == NONE ||
							(!collision_test_line(collision_flags, &fudge_position, &anchor_position, biped_index, &collision) || collision.object_index == line_of_site_object_index) &&
							(!collision_test_line(collision_flags, &anchor_position, &fudge_position, line_of_site_object_index, &collision) || collision.object_index == biped_index)))
						{
							biped_definition *definition = biped_definition_get(biped->definition_index);
							location fixed_location;

							scenario_location_from_point(&fixed_location, &fudge_position);
							match_assert(THIS_FILE, 1406, fixed_location.cluster_index!=NONE);

							if (!TEST_FLAG(definition->biped.flags, _biped_pill_centered_at_origin_bit))
							{
								fudge_position.z -= definition->biped.collision_radius;
							}

							if (biped_index != NONE && !dont_teleport)
							{
								biped->object.position = fudge_position;
								object_compute_node_matrices_recursive(biped_index);
								object_translate(biped_index, &fudge_position, &fixed_location);
							}

							if (final_position)
							{
								*final_position = fudge_position;
							}

							success = true;
						}
					}
				}
			}
		}
	}

	collision_log_end_user(THIS_FILE, 1432);

	profile_exit(profile_section_biped_fix_position);

	return success;
}

void biped_render_debug(long biped_index)
{
	real_point3d base;
	real height;
	real width;
	real_vector3d height_vector;

	if (debug_objects_biped_physics_pills)
	{
		biped_get_physics_pill_from_definition(biped_index, false, &base, &height, &width);
		if (height > 0.0f)
		{
			scale_vector3d(global_up3d, height, &height_vector);
			OLD_render_debug_pill(true, &base, &height_vector, width, global_real_argb_white);
		}
		else
		{
			OLD_render_debug_sphere(true, &base, width, global_real_argb_white);
		}
	}

	if (debug_objects_biped_autoaim_pills)
	{
		biped_get_autoaim_pill(biped_index, &base, &height_vector, &width);
		if (magnitude_squared3d(&height_vector) > 0.0f)
		{
			OLD_render_debug_pill(true, &base, &height_vector, width, global_real_argb_red);
		}
		else
		{
			OLD_render_debug_sphere(true, &base, width, global_real_argb_red);
		}
	}
}

bool biped_approximate_surface_index(long biped_index, real_point3d *surface_point, long *surface_index, long *object_index, unsigned long *bsp_reference)
{
	bool result = biped_find_ground_surface(biped_index, 2.0f, global_down3d, surface_point, NULL, surface_index, object_index, bsp_reference);

	if (!result)
	{
		*surface_index = NONE;
		*object_index = NONE;
		*bsp_reference = NONE;
	}

	return result;
}

static bool biped_find_ground_surface(long biped_index, real ground_distance, real_vector3d const *ground_direction, real_point3d *surface_point, real_vector3d *surface_normal, long *surface_index, long *object_index, unsigned long *bsp_reference)
{
	real_point3d collision_origin;
	real_vector3d collision_vector;
	collision_result result;
	unsigned long collision_flags;
	bool success;

	collision_log_begin_user(THIS_FILE, 1498, _collision_user_bipeds);

	object_get_origin(biped_index, &collision_origin);
	point_from_line3d(&collision_origin, global_up3d, 0.4f, &collision_origin);
	scale_vector3d(ground_direction, ground_distance, &collision_vector);

	collision_flags = FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit) | FLAG(_collision_test_objects_bit) | FLAG(_collision_test_ignore_nonpathfindable_objects_bit);
	success = collision_test_vector(collision_flags, &collision_origin, &collision_vector, NONE, &result);

	if (result.type == _collision_result_structure)
	{
		result.object_index = NONE;
		result.bsp_reference = NONE;
	}

	if (success)
	{
		if (surface_index)
		{
			*surface_index = result.surface_index;
		}

		if (object_index)
		{
			*object_index = result.object_index;
		}

		if (bsp_reference)
		{
			*bsp_reference = result.bsp_reference;
		}

		if (surface_point)
		{
			*surface_point = result.point;
		}

		if (surface_normal)
		{
			*surface_normal = result.plane.n;
		}
	}

	collision_log_end_user(THIS_FILE, 1548);

	return success;
}

static void biped_reset_pathfinding_location(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	biped->biped.support_surface_index = NONE;
	biped->biped.support_object_index = NONE;
	biped->biped.support_bsp_reference = NONE;
	biped->biped.pathfinding_surface_index = NONE;
	biped->biped.pathfinding_object_index = NONE;
	biped->biped.pathfinding_bsp_reference = NONE;
	biped->biped.last_pathfinding_surface_index = NONE;
	biped->biped.last_pathfinding_object_index = NONE;
	biped->biped.last_pathfinding_bsp_reference = NONE;
	biped->biped.last_pathfinding_attempt_time = NONE;
}

void biped_find_pathfinding_location(long biped_index, long *surface_index, long *sector_index, real_point3d *pathfinding_point)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *definition = biped_definition_get(biped->definition_index);

	if (TEST_FLAG(definition->biped.flags, _biped_flying_bit) && !TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
	{
		biped->biped.pathfinding_surface_index = NONE;
		biped->biped.pathfinding_object_index = NONE;
		biped->biped.pathfinding_bsp_reference = NONE;
		object_get_origin(biped_index, pathfinding_point);
	}
	else if (biped->biped.pathfinding_surface_index == NONE)
	{
		long game_time = game_time_get();

		if (game_time > biped->biped.last_pathfinding_attempt_time)
		{
			real_point3d found_point = biped->biped.pathfinding_point;

			biped->biped.last_pathfinding_attempt_time = game_time;

			if (biped_verify_surface_reference(biped->biped.support_surface_index, biped->biped.support_object_index, biped->biped.support_bsp_reference))
			{
				biped->biped.pathfinding_surface_index = biped->biped.support_surface_index;
				biped->biped.pathfinding_object_index = biped->biped.support_object_index;
				biped->biped.pathfinding_bsp_reference = biped->biped.support_bsp_reference;
				found_point = biped->object.position;
			}
			else if (biped_verify_surface_reference(biped->biped.last_pathfinding_surface_index, biped->biped.last_pathfinding_object_index, biped->biped.last_pathfinding_bsp_reference))
			{
				real_point3d local_point = biped->biped.pathfinding_point;
				collision_bsp const *collision_bsp = NULL;
				real_matrix4x3 inverse_matrix;
				real_matrix4x3 const *matrix = NULL;

				if (biped->biped.last_pathfinding_object_index != NONE)
				{
					collision_model_instance instance;

					if (collision_model_instance_new(&instance, biped->biped.last_pathfinding_object_index))
					{
						long node_index;

						collision_bsp = collision_model_get_bsp(&instance, biped->biped.last_pathfinding_bsp_reference);
						node_index = collision_model_get_bsp_node_index(&instance, biped->biped.last_pathfinding_bsp_reference);
						match_assert(THIS_FILE, 1703, node_index>=0 && node_index<instance.collision_model->nodes.count);
						matrix = &instance.matrices[node_index];
						matrix4x3_inverse(matrix, &inverse_matrix);
						matrix4x3_transform_point(&inverse_matrix, &local_point, &local_point);
					}
				}
				else
				{
					collision_bsp = global_collision_bsp_get();
				}

				if (collision_bsp && collision_surface_test_point2d(collision_bsp, biped->biped.last_pathfinding_surface_index, _z, true, (real_point2d *)&local_point))
				{
					biped->biped.pathfinding_surface_index = biped->biped.last_pathfinding_surface_index;
					biped->biped.pathfinding_object_index = biped->biped.last_pathfinding_object_index;
					biped->biped.pathfinding_bsp_reference = biped->biped.last_pathfinding_bsp_reference;
					collision_surface_project_point2d(collision_bsp, biped->biped.pathfinding_surface_index, _z, true, (real_point2d *)&local_point, &found_point);

					if (matrix)
					{
						matrix4x3_transform_point(matrix, &found_point, &found_point);
					}
				}
			}

			if (biped->biped.pathfinding_surface_index == NONE)
			{
				biped_approximate_surface_index(biped_index, &found_point, &biped->biped.pathfinding_surface_index, &biped->biped.pathfinding_object_index, &biped->biped.pathfinding_bsp_reference);

				if (biped->biped.pathfinding_surface_index != NONE)
				{
					match_assert(THIS_FILE, 1753, biped_verify_surface_reference( biped->biped.pathfinding_surface_index, biped->biped.pathfinding_object_index, biped->biped.pathfinding_bsp_reference));
				}
			}

			if (biped->biped.pathfinding_surface_index != NONE)
			{
				biped->biped.pathfinding_point = found_point;
				biped->biped.last_pathfinding_surface_index = biped->biped.pathfinding_surface_index;
				biped->biped.last_pathfinding_object_index = biped->biped.pathfinding_object_index;
				biped->biped.last_pathfinding_bsp_reference = biped->biped.pathfinding_bsp_reference;
			}
		}
	}
	else if (!biped_verify_surface_reference(biped->biped.pathfinding_surface_index, biped->biped.pathfinding_object_index, biped->biped.pathfinding_bsp_reference))
	{
		error(_error_silent, "AI WARNING: Biped had invalid pathfinding references");
		biped_reset_pathfinding_location(biped_index);
	}

	match_assert(THIS_FILE, 1778, pathfinding_point);

	if (pathfinding_point)
	{
		*pathfinding_point = biped->biped.pathfinding_point;
	}

	if (surface_index)
	{
		*surface_index = biped->biped.pathfinding_surface_index;
	}

	if (sector_index)
	{
		if (biped->biped.pathfinding_surface_index != NONE)
		{
			*sector_index = collision_surface_get_sector(biped->biped.pathfinding_surface_index, biped->biped.pathfinding_object_index, biped->biped.pathfinding_bsp_reference, &biped->biped.pathfinding_point);
		}
		else
		{
			*sector_index = NONE;
		}
	}
}

bool biped_verify_surface_reference(long surface_index, long object_index, long bsp_reference)
{
	if (surface_index == NONE)
	{
		return false;
	}

	if (object_index == NONE)
	{
		return true;
	}

	return object_try_and_get(object_index) != NULL;
}

void biped_stop_melee_attack(long biped_index)
{
	biped_datum *biped = biped_try_and_get(biped_index);

	if (biped)
	{
		biped->biped.player_melee_ticks = 0;
	}
}

void biped_start_limp_body_physics(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *definition = biped_definition_get(biped->definition_index);
	bool uses_limp_body_physics = TEST_FLAG(definition->biped.flags, _biped_uses_limp_body_physics_bit);

	if (debug_biped_limp_body_disable)
	{
		uses_limp_body_physics = false;
	}

	if (uses_limp_body_physics &&
		TEST_FLAG(biped->object.flags, _object_at_rest_bit) &&
		!TEST_FLAG(biped->biped.flags, _biped_airborne_bit) &&
		!TEST_FLAG(biped->biped.flags, _biped_limp_body_physics_active_bit))
	{
		biped->biped.limp_body_current_relaxation_iterations = 0;
		biped->biped.limp_body_max_relaxation_iterations = (byte)biped_limp_noodle_get_max_relaxation_iterations(biped_index);
		SET_FLAG(biped->object.flags, _object_do_not_recompute_node_matrices_bit, true);
		SET_FLAG(biped->biped.flags, _biped_limp_body_physics_active_bit, true);
	}
}

void biped_stop_limp_body_physics(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *definition = biped_definition_get(biped->definition_index);

	if (TEST_FLAG(definition->biped.flags, _biped_uses_limp_body_physics_bit) &&
		TEST_FLAG(biped->biped.flags, _biped_limp_body_physics_active_bit))
	{
		SET_FLAG(biped->object.flags, _object_do_not_recompute_node_matrices_bit, false);
		SET_FLAG(biped->biped.flags, _biped_limp_body_physics_active_bit, false);
	}
}

void biped_exit_seat_end(long biped_index, long old_vehicle_index)
{
	static profile_section profile_section_biped_exit_seat_end = { "biped_exit_seat_end", NONE, true };

	profile_enter(profile_section_biped_exit_seat_end);

	{
		biped_datum *biped = biped_get(biped_index);

		biped->object.forward.k = 0.0f;
		if (normalize3d(&biped->object.forward) == 0.0f)
		{
			biped->object.forward = *global_forward3d;
		}
		biped->object.up = *global_up3d;
		SET_FLAG(biped->biped.flags, _biped_airborne_bit, true);

		if (!biped_fix_position(biped_index, old_vehicle_index, NULL, NULL, 2.0f, true, false, true))
		{
			real_point3d new_position_please_dear_god_work;
			real radius;

			object_get_bounding_sphere(old_vehicle_index, &new_position_please_dear_god_work, &radius);
			if (!biped_fix_position(biped_index, old_vehicle_index, &new_position_please_dear_god_work, NULL, radius, true, false, false))
			{
				error(_error_silent, "couldn't teleport the biped out far enough from the vehicle...");
			}
		}
	}

	profile_exit(profile_section_biped_exit_seat_end);
}

static void biped_verify_object_vectors(long biped_index, char const *debug_string)
{
	biped_datum *biped = biped_get(biped_index);

	if (!valid_real_vector3d_axes2(&biped->object.forward, &biped->object.up))
	{
		biped_definition *definition = biped_definition_get(biped->definition_index);

		match_vassert(THIS_FILE, 1916, false, csprintf(temporary, "biped %s (%s%s%s): %s vector failure: (%f, %f, %f) / (%f, %f, %f)",
			tag_name_strip_path(tag_get_name(biped->definition_index)),
			TEST_FLAG(definition->biped.flags, _biped_flying_bit) ? "flying" : TEST_FLAG(definition->biped.flags, _biped_uses_player_physics_bit) ? "player-physics" : TEST_FLAG(definition->biped.flags, _biped_climbs_anything_bit) ? "climb" : "normal",
			TEST_FLAG(biped->object.damage_flags, _object_dead_bit) ? "/dead" : "",
			TEST_FLAG(biped->biped.flags, _biped_limp_body_physics_active_bit) ? "/limping" : "",
			debug_string,
			biped->object.forward.i, biped->object.forward.j, biped->object.forward.k,
			biped->object.up.i, biped->object.up.j, biped->object.up.k));
	}
}

static void biped_update_turning(long biped_index, unit_animation_update_data *animation)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *definition = biped_definition_get(biped->definition_index);

	if (TEST_FLAG(definition->biped.flags, _biped_flying_bit) && !TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
	{
		real_vector3d final_facing_vector;
		real_rectangle2d facing_bounds;
		real angular_velocity_limit;
		real angular_acceleration_limit;
		bool exact_facing = false;

		if (magnitude_squared3d(&biped->object.translational_velocity) < (0.5f / TICKS_PER_SECOND) * (0.5f / TICKS_PER_SECOND) &&
			magnitude_squared3d(&biped->object.angular_velocity) < (DEGREES_TO_RADIANS(2) / TICKS_PER_SECOND) * (DEGREES_TO_RADIANS(2) / TICKS_PER_SECOND) &&
			magnitude_squared3d(&biped->unit.throttle) < 0.1f * 0.1f)
		{
			real threshold = TEST_FLAG(biped->unit.control_flags, _unit_control_exact_facing_bit) ? 0.99f : definition->biped.runtime_cosine_stationary_turning_threshold;

			exact_facing = dot_product3d(&biped->unit.desired_facing_vector, &biped->object.forward) > threshold;
		}

		if (exact_facing)
		{
			final_facing_vector = biped->object.forward;
		}
		else
		{
			real pitch = definition->biped.flying_pitch_amount * biped->unit.throttle.k;

			final_facing_vector = biped->unit.desired_facing_vector;
			if (pitch != 0.0f)
			{
				final_facing_vector.k += pitch;
				if (normalize3d(&final_facing_vector) == 0.0f)
				{
					final_facing_vector = biped->unit.desired_facing_vector;
				}
			}
		}

		{
			real desired_bank;
			real bank_scale;
			real weight;
			real_vector3d right_vector;
			real interpolation_time;

			cross_product3d(&biped->object.forward, &biped->object.up, &right_vector);
			bank_scale = dot_product3d(&right_vector, &biped->unit.desired_facing_vector) / 0.3f;
			desired_bank = -biped->unit.throttle.j + bank_scale * biped->unit.throttle.i;
			desired_bank = MIN(desired_bank, 1.5f) * definition->biped.flying_bank_amount;

			if (desired_bank * biped->biped.bank <= 0.0f)
			{
				weight = 1.0f;
			}
			else
			{
				weight = 1.0f - MIN(biped->biped.bank / desired_bank, 1.0f);
			}

			interpolation_time = weight * definition->biped.flying_bank_apply_time + (1.0f - weight) * definition->biped.flying_bank_decay_time;
			if (interpolation_time > 0.0f)
			{
				biped->biped.bank = (desired_bank - biped->biped.bank) / (TICKS_PER_SECOND * interpolation_time) + biped->biped.bank;
			}
			else
			{
				biped->biped.bank = desired_bank;
			}
		}

		facing_bounds.x0 = -_pi;
		facing_bounds.x1 = _pi;
		facing_bounds.y0 = -_pi / 2.0f;
		facing_bounds.y1 = _pi / 2.0f;
		angular_velocity_limit = definition->biped.flying_angular_velocity / TICKS_PER_SECOND;
		angular_acceleration_limit = definition->biped.flying_angular_acceleration / (TICKS_PER_SECOND * TICKS_PER_SECOND);
		if (angular_acceleration_limit == 0.0f)
		{
			biped->object.forward = final_facing_vector;
		}
		else
		{
			unit_euler_aiming_update(NULL, &biped->object.forward, &final_facing_vector, &biped->object.angular_velocity, &facing_bounds, angular_velocity_limit, angular_acceleration_limit);
		}

		biped_snap_facing(biped_index);
		biped_verify_object_vectors(biped_index, "post-fly-turn");
	}
	else
	{
		bool asleep = false;
		bool ignore_stationary_turning = false;
		real_vector3d desired_facing_vector;
		real facing_cross;
		real facing_dot;
		bool turn_right;

		if (biped->object.animation.get_mode_name() == _string_id_asleep)
		{
			asleep = true;
		}
		else if (biped->object.animation.get_mode_name() == _string_id_flaming)
		{
			ignore_stationary_turning = true;
		}

		if (!asleep)
		{

			if (TEST_FLAG(definition->biped.flags, _biped_climbs_anything_bit))
			{
				real_vector3d cross_vector;
				real_vector3d desired_left_vector;

				cross_product3d(&biped->object.up, &biped->unit.desired_facing_vector, &desired_left_vector);
				cross_product3d(&desired_left_vector, &biped->object.up, &desired_facing_vector);
				if (normalize3d(&desired_facing_vector) == 0.0f)
				{
					desired_facing_vector = biped->object.forward;
				}
				cross_product3d(&desired_facing_vector, &biped->object.forward, &cross_vector);
				facing_cross = dot_product3d(&cross_vector, &biped->object.up);
				facing_dot = dot_product3d(&desired_facing_vector, &biped->object.forward);
			}
			else
			{
				desired_facing_vector = biped->unit.desired_facing_vector;
				desired_facing_vector.k = 0.0f;
				if (normalize2d((real_vector2d *)&desired_facing_vector) == 0.0f)
				{
					desired_facing_vector = biped->object.forward;
				}
				facing_cross = cross_product2d((real_vector2d *)&desired_facing_vector, (real_vector2d *)&biped->object.forward);
				facing_dot = dot_product2d((real_vector2d *)&desired_facing_vector, (real_vector2d *)&biped->object.forward);
			}

			turn_right = facing_cross > 0.0f;
			if (facing_dot < -0.9f)
			{
				if (biped->object.animation.get_state_name() == _string_id_turn_right)
				{
					turn_right = true;
				}
				else if (biped->object.animation.get_state_name() == _string_id_turn_left)
				{
					turn_right = false;
				}
			}

			if (biped->biped.state == _biped_state_moving || TEST_FLAG(definition->biped.flags, _biped_turns_without_animating_bit))
			{
				{
					real turning_speed = (definition->biped.moving_turning_speed * SECONDS_PER_TICK);
					real cosine_turning_speed = cosine(turning_speed);
					real sine_turning_speed = sine(turning_speed);

					if (turn_right)
					{
						sine_turning_speed = -sine_turning_speed;
					}

					if (TEST_FLAG(definition->biped.flags, _biped_climbs_anything_bit))
					{
						real_vector3d cross_vector;

						rotate_vector_about_axis(&biped->object.forward, &biped->object.up, sine_turning_speed, cosine_turning_speed);
						cross_product3d(&desired_facing_vector, &biped->object.forward, &cross_vector);
						facing_cross = dot_product3d(&cross_vector, &biped->object.up);
					}
					else
					{
						rotate_vector2d((real_vector2d *)&biped->object.forward, sine_turning_speed, cosine_turning_speed, (real_vector2d *)&biped->object.forward);
						facing_cross = cross_product2d((real_vector2d *)&desired_facing_vector, (real_vector2d *)&biped->object.forward);
					}

					if ((turn_right && facing_cross < 0.0f) || (!turn_right && facing_cross > 0.0f))
					{
						if (TEST_FLAG(definition->biped.flags, _biped_climbs_anything_bit))
						{
							real_vector3d left_vector;

							cross_product3d(&biped->object.up, &desired_facing_vector, &left_vector);
							if (normalize3d(&left_vector) > 0.0f)
							{
								cross_product3d(&left_vector, &biped->object.up, &biped->object.forward);
							}
						}
						else
						{
							set_real_vector3d(&biped->object.forward, desired_facing_vector.i, desired_facing_vector.j, 0.0f);
							biped->object.up = *global_up3d;
						}
						normalize3d(&biped->object.forward);
					}

					biped_verify_object_vectors(biped_index, "post-moving-turn");
				}
			}
			else if (biped->biped.state == _biped_state_idle)
			{
				if (!ignore_stationary_turning &&
					!TEST_FLAG(biped->unit.flags, _unit_aim_without_turning_bit))
				{
					real threshold = TEST_FLAG(biped->unit.control_flags, _unit_control_exact_facing_bit) ? 0.99f : definition->biped.runtime_cosine_stationary_turning_threshold;

					if (facing_dot < threshold && !TEST_FLAG(definition->unit.flags, _unit_is_special_bit))
					{
						animation->state_desired = turn_right ? _string_id_turn_right : _string_id_turn_left;
					}

					biped_verify_object_vectors(biped_index, "post-standing-turn");
				}
			}
		}
	}
}

static void biped_update_moving(long biped_index, unit_animation_update_data *animation)
{
	biped_datum *biped = biped_get(biped_index);

	if (!TEST_FLAG(biped->object.flags, _object_at_rest_bit) ||
		!TEST_FLAG(biped->object.damage_flags, _object_dead_bit) ||
		!TEST_FLAG(biped->unit.animation.flags, _unit_animation_ignore_translation_bit))
	{
		biped_definition *biped_definition = biped_definition_get(biped->definition_index);
		biped_physics physics;

		physics.biped_index = biped_index;
		physics.in_flags = 0;
		physics.forward = biped->object.forward;
		if (TEST_FLAG(biped_definition->unit.flags, _unit_simple_creature_bit))
		{
			physics.aiming = physics.forward;
		}
		else
		{
			unit_get_aiming_vector(biped_index, &physics.aiming);
		}
		physics.velocity = biped->object.translational_velocity;
		physics.crouch_velocity = 0.0f;
		physics.acceleration_maximum = 0.0053333333f;
		physics.airborne_acceleration_maximum = 0.0f;
		biped_get_physics_pill(biped_index, &physics.position, &physics.height, &physics.width);
		physics.minimum_normal_k = biped_definition->biped.runtime_minimum_normal_k;
		physics.downhill_k0 = biped_definition->biped.runtime_downhill_k0;
		physics.downhill_k1 = biped_definition->biped.runtime_downhill_k1;
		physics.downhill_velocity_scale = biped_definition->biped.downhill_velocity_scale;
		physics.uphill_k0 = biped_definition->biped.runtime_uphill_k0;
		physics.uphill_k1 = biped_definition->biped.runtime_uphill_k1;
		physics.uphill_velocity_scale = biped_definition->biped.uphill_velocity_scale;
		physics.ground_plane = biped->biped.ground_plane;

		if (biped->biped.support_object_index == NONE)
		{
			physics.existing_support_surface_index = biped->biped.support_surface_index;
		}

		physics.ground_tangential_velocity_max = REAL_MAX;
		physics.ground_tangential_angle = 0.0f;

		if (biped->biped.landing == _biped_landing_hard)
		{
			set_real_vector3d(&physics.movement_desired, 0.0f, 0.0f, 0.0f);
			physics.movement_penalty = 1.0f;
		}
		else
		{
			real const stunned_threshold = 0.2f;
			real random_movement_modifier = 1.0f;

			if (TEST_FLAG(biped_definition->biped.flags, _biped_random_speed_increase_bit) && !biped->unit.aiming_speed)
			{
				real infection_form_toughness = game_difficulty_get_value(_game_difficulty_infection_form_toughness) * 1.0f;

				random_movement_modifier = 1.0f + ((real)((unsigned long)biped_index % 137) / 137.0f) * infection_form_toughness;
			}

			if (TEST_FLAG(biped_definition->biped.flags, _biped_flying_bit) && !TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
			{
				animation->state_desired = _string_id_idle;
			}
			else if (biped->unit.throttle.i != 0.0f || biped->unit.throttle.j != 0.0f || biped->unit.throttle.k != 0.0f)
			{
				bool stunned = biped->unit.body_stun > stunned_threshold;

				if (biped_definition->unit.stunned_movement_threshold > 0.0f && biped->object.recent_body_damage > biped_definition->unit.stunned_movement_threshold)
				{
					stunned = true;
				}

				if (fabs(biped->unit.throttle.i) < fabs(biped->unit.throttle.j))
				{
					if (biped->unit.throttle.j < 0.0f)
					{
						animation->state_desired = stunned ? _string_id_stunned_right : _string_id_move_right;
					}
					else
					{
						animation->state_desired = stunned ? _string_id_stunned_left : _string_id_move_left;
					}
				}
				else if (biped->unit.throttle.i < 0.0f)
				{
					animation->state_desired = stunned ? _string_id_stunned_back : _string_id_move_back;
				}
				else
				{
					animation->state_desired = stunned ? _string_id_stunned_front : _string_id_move_front;
				}
			}

			physics.movement_desired = *global_zero_vector3d;
			if (biped->object.animation.valid() &&
				(TEST_FLAG(biped->object.damage_flags, _object_dead_bit) || !TEST_FLAG(biped_definition->biped.flags, _biped_flying_bit)) &&
				!TEST_FLAG(biped->unit.animation.flags, _unit_animation_ignore_translation_bit))
			{
				struct animation const *graph_animation = biped->object.animation.get_animation();
				real yaw = 0.0f;
				real animation_step = biped->object.animation.m_impulse.get_frame_step();

				switch (graph_animation->frame_info_type)
				{
				case _animation_frame_info_xy_translation:
				{
					real *frame_info = (real *)animation_get_frame_info(graph_animation, (short)biped->object.animation.get_frame_index(), 2 * sizeof(real));

					physics.movement_desired.i = frame_info[0] * animation_step;
					physics.movement_desired.j = frame_info[1] * animation_step;
					break;
				}

				case _animation_frame_info_xy_translation_yaw_rotation:
				{
					real *frame_info = (real *)animation_get_frame_info(graph_animation, (short)biped->object.animation.get_frame_index(), 3 * sizeof(real));

					physics.movement_desired.i = frame_info[0] * animation_step;
					physics.movement_desired.j = frame_info[1] * animation_step;
					yaw = frame_info[2];
					break;
				}

				case _animation_frame_info_xyz_translation_yaw_rotation:
				{
					real *frame_info = (real *)animation_get_frame_info(graph_animation, (short)biped->object.animation.get_frame_index(), 4 * sizeof(real));

					physics.movement_desired.i = frame_info[0] * animation_step;
					physics.movement_desired.j = frame_info[1] * animation_step;
					physics.movement_desired.k = frame_info[2] * animation_step;
					yaw = frame_info[3];
					break;
				}
				}

				scale_vector3d(&physics.movement_desired, random_movement_modifier, &physics.movement_desired);

				if (!(fabs(yaw - 0.0f) < _real_epsilon))
				{
					real_vector3d new_forward = biped->object.forward;

					rotate_vector_about_axis(&new_forward, &biped->object.up, sine(yaw), cosine(yaw));
					if (TEST_FLAG(biped->unit.control_flags, _unit_control_exact_facing_bit) &&
						(biped->object.animation.get_state_name() == _string_id_turn_left || biped->object.animation.get_state_name() == _string_id_turn_right) &&
						dot_product3d(&biped->unit.desired_facing_vector, &biped->object.forward) > 0.5f)
					{
						real_vector3d previous_cross_desired;
						real_vector3d current_cross_desired;

						cross_product3d(&biped->unit.desired_facing_vector, &biped->object.forward, &previous_cross_desired);
						cross_product3d(&biped->unit.desired_facing_vector, &new_forward, &current_cross_desired);
						if (dot_product3d(&previous_cross_desired, &biped->object.up) * dot_product3d(&current_cross_desired, &biped->object.up) <= 0.0f)
						{
							new_forward = biped->unit.desired_facing_vector;
							unit_abort_animation(biped_index);
						}
					}
					biped->object.forward = new_forward;
					biped_snap_facing(biped_index);
				}
			}

			if (TEST_FLAG(biped_definition->biped.flags, _biped_flying_bit) && !TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
			{
				real deceleration_fraction = 1.0f - MIN(1.0f, magnitude3d(&biped->unit.throttle));
				real crouch_scale = 1.0f;

				if (biped_definition->biped.flying_crouch_velocity_modifier > 0.0f)
				{
					if (biped->biped.crouch == 1.0f)
					{
						crouch_scale = biped_definition->biped.flying_crouch_velocity_modifier;
					}
					else if (biped->biped.crouch > 0.0f)
					{
						crouch_scale = (biped_definition->biped.flying_crouch_velocity_modifier - 1.0f) * biped->biped.crouch + 1.0f;
					}
				}

				physics.movement_desired.i = crouch_scale * random_movement_modifier * biped_definition->biped.flying_velocity;
				physics.movement_desired.j = crouch_scale * random_movement_modifier * biped_definition->biped.flying_sidestep_velocity;
				physics.movement_desired.k = crouch_scale * random_movement_modifier * biped_definition->biped.flying_sidestep_velocity;
				physics.acceleration_maximum = crouch_scale * random_movement_modifier * ((1.0f - deceleration_fraction) * biped_definition->biped.flying_acceleration + deceleration_fraction * biped_definition->biped.flying_deceleration);
				physics.movement_desired.i = biped->unit.throttle.i * SECONDS_PER_TICK * physics.movement_desired.i;
				physics.movement_desired.j = biped->unit.throttle.j * SECONDS_PER_TICK * physics.movement_desired.j;
				physics.movement_desired.k = biped->unit.throttle.k * SECONDS_PER_TICK * physics.movement_desired.k;
				physics.acceleration_maximum *= SECONDS_PER_TICK;
				physics.airborne_acceleration_maximum = physics.acceleration_maximum;
			}
			else if (TEST_FLAG(biped_definition->biped.flags, _biped_uses_player_physics_bit) && biped->object.animation.get_state_name() != _string_id_user_animation)
			{
				s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);
				s_game_globals_player_information player_information_block;
				real speed_scale = 1.0f;
				real sprint_scale;

				if (cinematic_in_progress() || TEST_FLAG(biped_definition->biped.flags, _biped_uses_old_player_physics_bit))
				{
					player_information_block = *player_information;
					player_information = &player_information_block;
					player_information_block.walking_speed = 0.512f;
					player_information_block.run_forward_speed = 2.25f;
					player_information_block.run_backward_speed = 2.0f;
					player_information_block.run_sideways_speed = 2.0f;
					player_information_block.run_acceleration = 0.32f;
				}

				if (biped->unit.player_index != NONE)
				{
					player_datum *player = player_get(biped->unit.player_index);

					speed_scale = player->multiplayer.speed_multiplier;
				}
				speed_scale *= 1.0f - player_information->stun_movement_penalty * biped->unit.body_stun;
				speed_scale *= random_movement_modifier;
				sprint_scale = biped_sprint_scale(biped_index, biped);

				if (biped->unit.throttle.i > 0.0f)
				{
					physics.movement_desired.i = (1.0f - biped->biped.crouch) * player_information->run_forward_speed + player_information->sneak_forward_speed * biped->biped.crouch;
					physics.movement_desired.i *= sprint_scale;
				}
				else
				{
					physics.movement_desired.i = (1.0f - biped->biped.crouch) * player_information->run_backward_speed + player_information->sneak_backward_speed * biped->biped.crouch;
				}
				physics.movement_desired.j = (1.0f - biped->biped.crouch) * player_information->run_sideways_speed + player_information->sneak_sideways_speed * biped->biped.crouch;
				physics.movement_desired.k = 0.0f;
				physics.acceleration_maximum = (1.0f - biped->biped.crouch) * player_information->run_acceleration + player_information->sneak_acceleration * biped->biped.crouch;

				if (biped->object.animation.get_mode_name() == _string_id_alert)
				{
					physics.movement_desired.i = biped->unit.throttle.i > 0.0f ? player_information->walking_speed : 0.0f;
					physics.movement_desired.j = 0.0f;
				}

				physics.movement_desired.i = speed_scale * biped->unit.throttle.i * SECONDS_PER_TICK * physics.movement_desired.i;
				physics.movement_desired.j = speed_scale * biped->unit.throttle.j * SECONDS_PER_TICK * physics.movement_desired.j;
				physics.acceleration_maximum *= SECONDS_PER_TICK;
				physics.airborne_acceleration_maximum = player_information->airborne_acceleration * SECONDS_PER_TICK;

				if (biped->unit.player_index != NONE && biped_meter_display)
				{
					sprintf(biped_meters[8].text, "speed = %f", sqrt(physics.velocity.i * physics.velocity.i + physics.velocity.j * physics.velocity.j));
				}

				physics.forward = biped->unit.desired_facing_vector;

				if (game_players_are_double_speed())
				{
					scale_vector3d(&physics.movement_desired, player_information->double_speed_multiplier, &physics.movement_desired);
				}
			}
			else if (!TEST_FLAG(biped->biped.flags, _biped_slipping_bit) && !TEST_FLAG(biped->biped.flags, _biped_airborne_bit))
			{
				biped->object.translational_velocity.i = physics.movement_desired.i;
				biped->object.translational_velocity.j = physics.movement_desired.j;
				physics.acceleration_maximum = REAL_MAX;
			}

			if (TEST_FLAG(biped->biped.flags, _biped_airborne_bit))
			{
				bool leaping = false;

				if (biped->biped.airborne_ticks < 22 && biped->unit.actor_index != NONE && actor_is_leaping(biped->unit.actor_index))
				{
					leaping = true;
				}

				if (leaping)
				{
					physics.ground_tangential_velocity_max = 0.1f;
					physics.ground_tangential_angle = 0.5f;
				}
			}

			physics.movement_penalty = 0.0f;
		}

		{
			real crouch_velocity;

			if (biped->object.animation.get_mode_name() == _string_id_crouch)
			{
				crouch_velocity = 1.0f - biped->biped.crouch;
				if (crouch_velocity > biped_definition->biped.runtime_crouch_transition_velocity)
				{
					biped->biped.crouch += biped_definition->biped.runtime_crouch_transition_velocity;
					crouch_velocity = biped_definition->biped.runtime_crouch_transition_velocity;
				}
				else
				{
					biped->biped.crouch = 1.0f;
				}
			}
			else
			{
				crouch_velocity = -biped->biped.crouch;
				if (crouch_velocity < -biped_definition->biped.runtime_crouch_transition_velocity)
				{
					biped->biped.crouch -= biped_definition->biped.runtime_crouch_transition_velocity;
					crouch_velocity = -biped_definition->biped.runtime_crouch_transition_velocity;
				}
				else
				{
					biped->biped.crouch = 0.0f;
				}
			}

			if (fabs(crouch_velocity) > 0.01f && TEST_FLAG(biped->biped.flags, _biped_airborne_bit))
			{
				physics.crouch_velocity = (biped_definition->biped.collision_height_standing - biped_definition->biped.collision_height_crouching) * crouch_velocity;
			}
		}

		{
			bool leaning = false;

			if (biped->biped.crouch == 0.0f)
			{
				if (TEST_FLAG(biped->unit.control_flags, _unit_control_lean_left_bit))
				{
					biped->biped.lean -= 4.0f * SECONDS_PER_TICK;
					if (biped->biped.lean <= -1.0f)
					{
						biped->biped.lean = -1.0f;
					}
					leaning = true;
				}
				else if (TEST_FLAG(biped->unit.control_flags, _unit_control_lean_right_bit))
				{
					biped->biped.lean += 4.0f * SECONDS_PER_TICK;
					if (biped->biped.lean >= 1.0f)
					{
						biped->biped.lean = 1.0f;
					}
					leaning = true;
				}
			}

			if (!leaning)
			{
				if (biped->biped.lean > 0.0f)
				{
					biped->biped.lean -= 6.0f * SECONDS_PER_TICK;
					if (biped->biped.lean <= 0.0f)
					{
						biped->biped.lean = 0.0f;
					}
				}
				else if (biped->biped.lean < 0.0f)
				{
					biped->biped.lean += 6.0f * SECONDS_PER_TICK;
					if (biped->biped.lean >= 0.0f)
					{
						biped->biped.lean = 0.0f;
					}
				}
			}
		}

		if (biped->biped.crouch != 0.0f)
		{
			physics.in_flags |= FLAG(_biped_physics_in_crouched_bit);
			if (!animation->crouching)
			{
				physics.in_flags |= FLAG(_biped_physics_in_trying_to_stand_bit);
			}
		}
		if (TEST_FLAG(biped->biped.flags, _biped_airborne_bit))
		{
			physics.in_flags |= FLAG(_biped_physics_in_airborne_bit);
		}
		if (TEST_FLAG(biped->biped.flags, _biped_slipping_bit))
		{
			physics.in_flags |= FLAG(_biped_physics_in_slipping_bit);
		}
		if (TEST_FLAG(biped->biped.flags, _biped_absolute_movement_bit))
		{
			physics.in_flags |= FLAG(_biped_physics_in_absolute_movement_bit);
		}
		if (TEST_FLAG(biped->biped.flags, _biped_no_collision_bit))
		{
			physics.in_flags |= FLAG(_biped_physics_in_no_collision_bit);
		}
		if (TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
		{
			physics.in_flags |= FLAG(_biped_physics_in_dead_bit);
		}
		if (TEST_FLAG(biped_definition->biped.flags, _biped_flying_bit) && !TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
		{
			physics.in_flags |= FLAG(_biped_physics_in_flying_bit);
		}
		if (TEST_FLAG(biped_definition->biped.flags, _biped_passes_through_bipeds_bit))
		{
			physics.in_flags |= FLAG(_biped_physics_in_pass_through_bipeds_bit);
		}
		if (TEST_FLAG(biped_definition->biped.flags, _biped_climbs_anything_bit) && !TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
		{
			physics.in_flags |= FLAG(_biped_physics_in_climb_anything_bit);
		}

		biped_update_physics(biped_index, &physics);

		if (physics.elevator_object_index != NONE)
		{
			biped->biped.elevator_ticks = 60;
			biped->biped.elevator_object_index = physics.elevator_object_index;
		}
		else if (biped->biped.elevator_ticks > 0)
		{
			biped->biped.elevator_ticks -= 1;
		}
		else
		{
			biped->biped.elevator_object_index = NONE;
		}

		if (TEST_FLAG(biped->unit.flags, _unit_suspended_bit))
		{
			physics.new_velocity = *global_zero_vector3d;
			physics.velocity = physics.new_velocity;
			physics.new_position = physics.position;
			SET_FLAG(physics.out_flags, _biped_physics_out_airborne_bit, false);
		}

		{
			real_point3d new_position = physics.new_position;

			if (!TEST_FLAG(biped_definition->biped.flags, _biped_pill_centered_at_origin_bit))
			{
				new_position.z -= physics.width;
			}
			object_translate(biped_index, &new_position, NULL);
			biped->object.translational_velocity = physics.new_velocity;
			biped->biped.support_surface_index = physics.support_surface_index;
			biped->biped.support_object_index = physics.support_object_index;
			biped->biped.support_bsp_reference = physics.support_bsp_reference;
			biped->biped.pathfinding_surface_index = NONE;
			biped->biped.pathfinding_object_index = NONE;
			biped->biped.pathfinding_bsp_reference = NONE;
			biped->biped.pathfinding_point = new_position;
		}

		if (!animation->crouching && TEST_FLAG(physics.out_flags, _biped_physics_out_cannot_stand_bit))
		{
			animation->crouching = true;
		}

		SET_FLAG(biped->biped.flags, _biped_airborne_bit, TEST_FLAG(physics.out_flags, _biped_physics_out_airborne_bit));
		SET_FLAG(biped->biped.flags, _biped_slipping_bit, TEST_FLAG(physics.out_flags, _biped_physics_out_slipping_bit));
		SET_FLAG(biped->biped.flags, _biped_movement_passes_through_bipeds_bit, TEST_FLAG(biped_definition->biped.flags, _biped_passes_through_bipeds_bit));
		biped->biped.ground_plane = physics.ground_plane;

		if (physics.landing_velocity > 0.0f)
		{
			biped_start_landing(biped_index, physics.landing_velocity);
		}

		if (!TEST_FLAG(physics.out_flags, _biped_physics_out_cannot_stand_bit))
		{
			biped_update_jumping(biped_index, animation);
		}

		if (biped->unit.melee_attack_state == 3 && biped->biped.impact_target_object_index != NONE)
		{
			object_datum *impact_object = object_get(biped->biped.impact_target_object_index);
			real_vector3d movement_vector;

			collision_log_begin_user(THIS_FILE, 2864, _collision_user_melee);

			vector_from_points3d(&physics.position, &physics.new_position, &movement_vector);
			if (fast_vector_intersects_sphere(&physics.position, &movement_vector, &impact_object->object.bounding_sphere_center, (real)(impact_object->object.bounding_sphere_radius)))
			{
				unsigned long vector_flags = FLAG(_collision_bsp_test_front_facing_surfaces_bit) | FLAG(_collision_bsp_test_back_facing_surfaces_bit);
				collision_model_instance instance;
				collision_model_test_vector_result vector_result;

				if (collision_model_instance_new(&instance, biped->biped.impact_target_object_index) &&
					collision_model_test_vector(&instance, vector_flags, &physics.position, &movement_vector, &vector_result))
				{
					bool unobstructed = true;
					collision_result collision;

					if (collision_test_vector(_collision_test_for_bipeds_passthrough_living_flags, &physics.position, &movement_vector, biped_index, &collision))
					{
						unobstructed = false;
					}

					if (unobstructed)
					{
						real_point3d collision_point;
						real_plane3d collision_plane;

						point_from_line3d(&physics.position, &movement_vector, vector_result.bsp_result.t, &collision_point);
						matrix4x3_transform_plane(&instance.matrices[vector_result.node_index], vector_result.bsp_result.plane, &collision_plane);
						if (vector_result.bsp_result.plane_designator & k_bsp3d_plane_designator_back_flag)
						{
							plane3d_negate(&collision_plane, &collision_plane);
						}

						unit_impact_melee_damage(biped_index, biped->biped.impact_target_object_index, vector_result.node_index, vector_result.region_index, vector_result.bsp_result.material_index, &collision_point, &collision_plane.n, &collision.location);
					}
				}
			}

			collision_log_end_user(THIS_FILE, 2907);
		}

		biped_bumped_object(biped_index, physics.bumped_object_index, &physics.velocity);
		biped_falling_damage(biped_index, physics.landing_velocity);

		SET_FLAG(biped->object.flags, _object_on_ground_bit,
			!TEST_FLAG(physics.in_flags, _biped_physics_in_flying_bit) &&
			!TEST_FLAG(biped->biped.flags, _biped_airborne_bit));
		SET_FLAG(biped->object.flags, _object_at_rest_bit,
			!TEST_FLAG(physics.in_flags, _biped_physics_in_flying_bit) &&
			!TEST_FLAG(biped->biped.flags, _biped_airborne_bit) &&
			!TEST_FLAG(physics.out_flags, _biped_physics_out_volatile_collision_bit) &&
			magnitude_squared3d(&biped->object.translational_velocity) < _real_epsilon);

		if (TEST_FLAG(biped->object.flags, _object_on_ground_bit))
		{
			biped->object.angular_velocity = *global_zero_vector3d;
		}
	}
}

static real biped_sprint_scale(long biped_index, biped_datum *biped)
{
	s_game_globals_player_control *player_control = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, s_game_globals_player_control);
	real sprint_scale = 1.0f;

	if (biped->unit.player_index != NONE)
	{
		real sprint_rate = -player_control->sprint_decay_rate;
		real instant_decay = -player_control->sprint_time * TICKS_PER_SECOND;
		real crouch_decay = -0.5f;
		unsigned long const cancel_mask = 0x3982;

		if (biped->biped.crouch > 0.0f)
		{
			sprint_rate = crouch_decay;
		}
		else if (TEST_MASK(biped->unit.control_flags, cancel_mask))
		{
			sprint_rate = instant_decay;
		}
		else if (TEST_FLAG(biped->unit.control_flags, _unit_control_action_bit) && !TEST_FLAG(biped->unit.control_flags, _unit_control_weapon_reload_bit))
		{
			sprint_rate = instant_decay;
		}
		else if (biped->unit.current_zoom_level != NONE)
		{
		}
		else if (TEST_FLAG(biped->biped.flags, _biped_airborne_bit) && biped->biped.airborne_ticks > player_control->sprint_airborne_ticks)
		{
		}
		else if (magnitude_squared3d(&biped->object.translational_velocity) <= SQR(player_control->sprint_minimum_velocity))
		{
		}
		else if (biped->unit.throttle.j > 0.2f || biped->unit.throttle.j < -0.2f)
		{
		}
		else if (biped->unit.throttle.i < 0.95f)
		{
		}
		else if (player_control->sprint_time != 0.0f)
		{
			sprint_rate = 1.0f / player_control->sprint_time;
		}

		biped->biped.sprint_meter += sprint_rate / TICKS_PER_SECOND;
		biped->biped.sprint_meter = PIN(biped->biped.sprint_meter, 0.0f, 1.0f);

		if (biped->biped.sprint_meter > 0.0f)
		{
			real sprint_delay = player_control->sprint_delay;
			real time = player_control->sprint_time;
			real threshold = sprint_delay / time;

			if (biped->biped.sprint_meter > threshold)
			{
				real fraction = (biped->biped.sprint_meter - threshold) / (1.0f - threshold);
				real bonus = player_control->sprint_speed_bonus;

				sprint_scale = bonus * fraction + 1.0f;
			}
		}

		if (biped_meter_display)
		{
			sprintf(biped_meters[0].text, "crouch %f", biped->biped.crouch);
			sprintf(biped_meters[1].text, "throttle i %f", biped->unit.throttle.i);
			sprintf(biped_meters[2].text, "throttle j %f", biped->unit.throttle.j);
			sprintf(biped_meters[3].text, "bump %d", biped->biped.bump_ticks);
			sprintf(biped_meters[4].text, "stun %f", biped->unit.body_stun);
			sprintf(biped_meters[5].text, "ticks %f", biped->biped.sprint_meter);
			sprintf(biped_meters[9].text, "= sprint %f", sprint_scale);
		}
	}

	return sprint_scale;
}

static void biped_bumped_object(long biped_index, long object_index, real_vector3d const *old_velocity)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.bump_ticks < 0)
	{
		if (object_index == NONE)
		{
			biped->biped.bump_ticks += 1;
		}
		else
		{
			biped->biped.bump_ticks = -15;
		}
	}
	else if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		ai_handle_bump(biped_index, object_index, old_velocity);
		if (biped->unit.player_index != NONE || recorded_animation_controlling_unit(biped_index))
		{
			if (biped->biped.bump_object_index != object_index)
			{
				biped->biped.bump_object_index = object_index;
				biped->biped.bump_ticks = 0;
			}
			else
			{
				biped->biped.bump_ticks += 1;
				if (biped->biped.bump_ticks > 3)
				{
					switch (object->object.type)
					{
					case _object_type_biped:
						if (cheat.bump_possession)
						{
							long user_index = user_index_from_unit_index(biped_index);

							if (user_index != NONE)
							{
								biped_datum *bumped_biped = (biped_datum *)object;

								bumped_biped->biped.bump_ticks = -15;
								player_control_set_unit_index(user_index, object_index);
							}
						}
						break;
					}
					biped->biped.bump_ticks = -15;
				}
			}
		}
	}
}

static void biped_falling_danger(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *definition = biped_definition_get(biped->definition_index);

	if (!TEST_FLAG(biped->object.damage_flags, _object_dead_bit) && !TEST_FLAG(definition->biped.flags, _biped_flying_bit))
	{
		if (TEST_FLAG(biped->unit.flags, _unit_no_falling_damage_bit) || TEST_FLAG(definition->biped.flags, _biped_immune_to_falling_damage_bit))
		{
		}
		else if (biped->unit.actor_index != NONE && biped->object.animation.get_state_name() != _string_id_ai_impulse)
		{
			long game_time = game_time_get();

			if (biped->biped.airborne_ticks > 30)
			{
				if (biped->biped.last_falling_communication_time == NONE || biped->biped.last_falling_communication_time + 15 < game_time)
				{
					s_game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, s_game_globals_falling_damage);
					bool scream = true;
					real_point3d ground_point;

					biped->biped.last_falling_communication_time = game_time;
					if (biped_find_ground_surface(biped_index, 6.0f, global_down3d, &ground_point, NULL, NULL, NULL, NULL))
					{
						real_point3d biped_position;

						object_get_origin(biped_index, &biped_position);
						if (biped->object.translational_velocity.k > 0.0f)
						{
							scream = false;
						}
						else
						{
							real velocity_squared = SQR(biped->object.translational_velocity.k) + 2.0f * global_gravity * (biped_position.z - ground_point.z);

							if (velocity_squared < SQR(falling_damage->runtime_maximum_damage_velocity))
							{
								scream = false;
							}
						}
					}

					if (scream)
					{
						unit_scream(biped_index, _unit_scream_falling);
					}
				}
			}
		}
	}
}

static void biped_vehicle_speech(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	vehicle_datum *vehicle = vehicle_get(biped->object.parent_object_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	if (TEST_FLAG(vehicle_definition->unit.flags, _unit_causes_passenger_dialogue_bit) &&
		biped->unit.actor_index != NONE &&
		biped->object.animation.get_state_name() != _string_id_ai_impulse &&
		biped->unit.gunner_inactive_ticks > 120)
	{
		long game_time = game_time_get();

		if (vehicle->vehicle.airborne_ticks > 30)
		{
			if (biped->biped.last_falling_communication_time == NONE || biped->biped.last_falling_communication_time + 15 < game_time)
			{
				bool falling = false;

				biped->biped.last_falling_communication_time = game_time;
				if (!biped_find_ground_surface(biped_index, 8.0f, global_down3d, NULL, NULL, NULL, NULL, NULL))
				{
					real_vector3d approximate_direction_vector;

					falling = true;
					scale_vector3d(&vehicle->object.translational_velocity, 60.0f, &approximate_direction_vector);
					approximate_direction_vector.k -= 1800.0f * global_gravity;
					if (normalize3d(&approximate_direction_vector) > 0.0f)
					{
						real_vector3d ground_surface_normal;

						if (biped_find_ground_surface(biped_index, 8.0f, &approximate_direction_vector, NULL, &ground_surface_normal, NULL, NULL, NULL) &&
							ground_surface_normal.k > 0.3f)
						{
							falling = false;
						}
					}
				}

				if (falling)
				{
					ai_communication_event(_ai_communication_vehicle_falling, biped_index, NONE, NONE, NONE, NULL);
				}
				else if (vehicle->object.up.k > 0.6f && magnitude3d(&vehicle->object.angular_velocity) < DEGREES_TO_RADIANS(3))
				{
					ai_communication_event(_ai_communication_vehicle_woohoo, biped_index, NONE, NONE, NONE, NULL);
				}
				else
				{
					ai_communication_event(_ai_communication_vehicle_scared, biped_index, NONE, NONE, NONE, NULL);
				}
			}
		}
	}
}

static bool biped_check_discard(long biped_index)
{
	bool result = false;

	if (!game_is_multiplayer())
	{
		biped_datum *biped = biped_get(biped_index);

		if ((TEST_FLAG(biped->object.flags, _object_outside_of_map_bit) || biped->object.location.cluster_index == NONE) &&
			biped->object.position.z < -2000.0f)
		{
			long actor_index = biped->unit.swarm_actor_index != NONE ? biped->unit.swarm_actor_index : biped->unit.actor_index;

			error(_error_silent, "WARNING: biped %s (%s) is in a bad place (%.1f %.1f %.1f), erasing",
				tag_name_strip_path(tag_get_name(biped->definition_index)),
				ai_debug_describe_actor(actor_index, biped_index, true, temporary, sizeof(temporary)),
				biped->object.position.x,
				biped->object.position.y,
				biped->object.position.z);
			object_delete(biped_index);
		}
	}

	return result;
}

static void biped_falling_damage(long biped_index, real collision_velocity)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	s_game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, s_game_globals_falling_damage);
	bool immune = TEST_FLAG(biped->unit.flags, _unit_no_falling_damage_bit) || TEST_FLAG(biped_definition->biped.flags, _biped_immune_to_falling_damage_bit);
	real biped_object_translational_velocity_k = biped->object.translational_velocity.k;

	if (cheat.jetpack && biped->unit.player_index != NONE)
	{
	}
	else if (collision_velocity > falling_damage->runtime_minimum_damage_velocity)
	{
		if (!immune)
		{
			damage_data damage_data;

			damage_data_new(&damage_data, falling_damage->falling_damage.index);
			damage_data.scale = (collision_velocity - falling_damage->runtime_minimum_damage_velocity) / (falling_damage->runtime_maximum_damage_velocity - falling_damage->runtime_minimum_damage_velocity);
			damage_data.scale = PIN(damage_data.scale, 0.0f, 1.0f);
			object_cause_damage_simple(&damage_data, biped_index);
		}
	}
	else if (!TEST_FLAG(biped_definition->biped.flags, _biped_flying_bit) && -falling_damage->runtime_maximum_falling_velocity > biped_object_translational_velocity_k)
	{
		if (!immune && !TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
		{
			damage_data damage_data;

			damage_data_new(&damage_data, falling_damage->maximum_distance_damage.index);
			object_cause_damage_simple(&damage_data, biped_index);
		}

		if (!game_is_multiplayer() && TEST_FLAG(biped->object.flags, _object_outside_of_map_bit) && player_index_from_unit_index(biped_index) == NONE)
		{
			long actor_index = biped->unit.swarm_actor_index != NONE ? biped->unit.swarm_actor_index : biped->unit.actor_index;

			error(_error_silent, "WARNING: biped %s (%s) fell outside world and was erased",
				tag_name_strip_path(tag_get_name(biped->definition_index)),
				ai_debug_describe_actor(actor_index, biped_index, true, temporary, sizeof(temporary)));
			object_delete(biped_index);
		}
	}
}

static void biped_update_dead(long biped_index, unit_animation_update_data *animation)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *definition = biped_definition_get(biped->definition_index);

	if (TEST_FLAG(biped->biped.flags, _biped_limp_body_physics_active_bit) &&
		biped->biped.limp_body_current_relaxation_iterations < biped->biped.limp_body_max_relaxation_iterations)
	{
		bool uses_limp_body_physics = true;

		if (debug_biped_limp_body_disable)
		{
			uses_limp_body_physics = false;
		}

		if (uses_limp_body_physics)
		{
			biped_limp_noodle_relax_nodes_onto_environment(biped_index);
		}
		biped_verify_object_vectors(biped_index, "post-limp-noodle");
	}
	else if (biped->biped.airborne_ticks < 3 || TEST_FLAG(definition->biped.flags, _biped_has_no_dying_airborne_bit))
	{
		if (biped->object.animation.get_state_name() == _string_id_airborne_dead)
		{
			biped->biped.bank = 0.0f;
			biped_snap_facing(biped_index);
		}
		animation->state_desired = _string_id_landing_dead;
		biped_verify_object_vectors(biped_index, "post-dying");
	}
	else
	{
		if (biped->object.animation.get_state_name() == _string_id_airborne_dead)
		{
			biped_apply_rotation(biped_index);
		}
		animation->state_desired = _string_id_airborne_dead;
		biped_verify_object_vectors(biped_index, "post-dying-airborne");
	}
	animation->crouching = false;
}

static void biped_apply_rotation(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	real_vector3d axis = biped->object.angular_velocity;
	real angle = normalize3d(&axis);
	real cosine_angle = cosine(angle);
	real sine_angle = sine(angle);

	rotate_vector_about_axis(&biped->object.forward, &axis, sine_angle, cosine_angle);
	normalize3d(&biped->object.forward);
	{
		real_vector3d new_up;
		real_vector3d new_right;

		new_up = biped->object.up;
		rotate_vector_about_axis(&new_up, &axis, sine_angle, cosine_angle);
		cross_product3d(&biped->object.forward, &new_up, &new_right);
		cross_product3d(&new_right, &biped->object.forward, &biped->object.up);
	}
	if (normalize3d(&biped->object.up) == 0.0f)
	{
		biped->object.forward = *global_forward3d;
		biped->object.up = *global_up3d;
	}
}

bool biped_flying_through_air(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *definition = biped_definition_get(biped->definition_index);

	return biped->biped.airborne_ticks > 3 && (!TEST_FLAG(definition->biped.flags, _biped_flying_bit) || TEST_FLAG(biped->object.damage_flags, _object_dead_bit));
}

static void biped_update_airborne(long biped_index, unit_animation_update_data *animation)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	bool flying = false;

	if (biped_flying_through_air(biped_index))
	{
		flying = true;
		if (TEST_FLAG(biped_definition->biped.flags, _biped_rotate_while_airborne_bit))
		{
			string_id impulse_name = biped->unit.animation.action.get_impulse_name(&biped->object.animation);

			if (impulse_name == _string_id_melee_airborne || impulse_name == _string_id_leap_melee)
			{
				real acceleration_magnitude = _real_random_range(get_global_random_seed_address(), THIS_FILE, 3336, DEGREES_TO_RADIANS(3), DEGREES_TO_RADIANS(5));
				bool valid_axis = false;
				real_vector3d angular_acceleration_axis;

				if (biped->object.up.k < 0.8f)
				{
					cross_product3d(&biped->object.up, global_up3d, &angular_acceleration_axis);
					if (normalize3d(&angular_acceleration_axis) > 0.0f)
					{
						valid_axis = true;
					}
				}

				if (!valid_axis)
				{
					vector3d_from_angle(&angular_acceleration_axis, _real_random_range(get_global_random_seed_address(), THIS_FILE, 3353, 0.0f, 2.0f * _pi));
				}
				vector_from_line3d(&biped->object.angular_velocity, &angular_acceleration_axis, acceleration_magnitude, &biped->object.angular_velocity);
			}
			biped_apply_rotation(biped_index);
		}
	}

	match_assert(THIS_FILE, 3366, TEST_FLAG(biped->biped.flags, _biped_airborne_bit));

	if (biped->object.animation.get_state_name() == _string_id_leap_start || biped->object.animation.get_state_name() == _string_id_leap_airborne)
	{
		animation->state_desired = _string_id_leap_airborne;
	}
	else if (biped->object.animation.get_state_name() == _string_id_airborne || flying)
	{
		animation->state_desired = _string_id_airborne;
	}

	biped_verify_object_vectors(biped_index, "post-airborne");
}

static void biped_start_landing(long biped_index, real landing_velocity)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	real minimum_soft_landing_velocity = biped_definition->biped.minimum_soft_landing_velocity * SECONDS_PER_TICK;
	real minimum_hard_landing_velocity = biped_definition->biped.minimum_hard_landing_velocity * SECONDS_PER_TICK;
	real maximum_hard_landing_velocity = biped_definition->biped.maximum_hard_landing_velocity * SECONDS_PER_TICK;

	if (landing_velocity < minimum_soft_landing_velocity)
	{
	}
	else
	{
		short landing = NONE;
		real landing_scale;
		real velocity_range;
		real maximum_landing_time;

		if (landing_velocity < minimum_hard_landing_velocity)
		{
			landing_scale = landing_velocity - minimum_soft_landing_velocity;
			velocity_range = minimum_hard_landing_velocity - minimum_soft_landing_velocity;
			maximum_landing_time = biped_definition->biped.maximum_soft_landing_time * TICKS_PER_SECOND;
			landing = _biped_landing_soft;
		}
		else
		{
			landing_scale = landing_velocity;
			velocity_range = maximum_hard_landing_velocity - minimum_hard_landing_velocity;
			maximum_landing_time = biped_definition->biped.maximum_hard_landing_time * TICKS_PER_SECOND;
			landing = _biped_landing_hard;
		}

		if (velocity_range > 0.0f)
		{
			landing_scale /= velocity_range;
			landing_scale = PIN(landing_scale, 0.0f, 1.0f);
			biped->biped.landing = landing;
			biped->biped.landing_recovery_counter = 0;
			biped->biped.landing_recovery_time = (char)(landing_scale * maximum_landing_time);
		}
	}
}

static void biped_update_landing(long biped_index, unit_animation_update_data *animation)
{
	biped_datum *biped = biped_get(biped_index);

	biped->biped.landing_recovery_counter += 1;
	if (biped->biped.landing_recovery_counter >= biped->biped.landing_recovery_time)
	{
		biped->biped.landing = NONE;
	}

	if (!cinematic_in_progress() &&
		(biped->biped.landing_recovery_counter == 2 || (biped->biped.landing == NONE && biped->biped.landing_recovery_time < 2)))
	{
		biped_make_footstep(biped_index, _material_effect_biped_jump_land, _contact_point_both_feet);
	}

	animation->state_desired = biped->biped.landing == _biped_landing_hard ? _string_id_land_hard : _string_id_land_soft;

	biped_verify_object_vectors(biped_index, "post-landing");
}

static void biped_update_slipping(long biped_index, unit_animation_update_data *animation)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.slipping_ticks > 3)
	{
		real velocity_squared = biped->object.translational_velocity.i * biped->object.translational_velocity.i +
			biped->object.translational_velocity.j * biped->object.translational_velocity.j +
			biped->object.translational_velocity.k * biped->object.translational_velocity.k;

		if (velocity_squared > SECONDS_PER_TICK * SECONDS_PER_TICK)
		{
			bool slide_left;
			bool slide_forward;
			real_vector2d velocity_relative_to_facing;

			velocity_relative_to_facing.i = biped->object.forward.i * biped->object.translational_velocity.i + biped->object.forward.j * biped->object.translational_velocity.j;
			velocity_relative_to_facing.j = biped->object.forward.i * biped->object.translational_velocity.j - biped->object.forward.j * biped->object.translational_velocity.i;
			slide_left = velocity_relative_to_facing.j > -velocity_relative_to_facing.i;
			slide_forward = velocity_relative_to_facing.j > velocity_relative_to_facing.i;

			biped_make_footstep(biped_index, _material_effect_biped_sliding, _contact_point_both_feet);
		}
	}

	biped_verify_object_vectors(biped_index, "post-slipping");
}

static void biped_update_jumping(long biped_index, unit_animation_update_data *animation)
{
	biped_datum *biped = biped_get(biped_index);

	if (!TEST_FLAG(biped->biped.flags, _biped_airborne_bit) && biped->biped.landing != _biped_landing_hard)
	{
		if (biped->biped.jump_recovery_timer < SCHAR_MAX)
		{
			biped->biped.jump_recovery_timer += 1;
		}
		if (TEST_FLAG(biped->unit.control_flags, _unit_control_jump_bit) && biped->biped.jump_recovery_timer > 5)
		{
			biped_jump(biped_index);
		}
	}

	if (cheat.jetpack && biped->unit.player_index != NONE)
	{
		player_datum *player = player_get(biped->unit.player_index);
		real const min_acceleration = 0.01f;
		real const max_acceleration = 0.05f;
		real const max_speed = 1.4f;
		real const damping = 0.8f;
		bool jetpacking = false;

		if (TEST_FLAG(biped->unit.control_flags, _unit_control_cheat_jetpack_bit))
		{
			real speed = FLOOR(dot_product3d(&biped->object.translational_velocity, &biped->unit.aiming_vector), 0.0f);
			real scale = PIN(speed / max_speed, 0.0f, 1.0f);
			real acceleration = -max_acceleration * (scale * scale) + (max_acceleration - min_acceleration) * scale + min_acceleration;
			real_vector3d perpendicular_velocity;

			vector_from_line3d(&biped->object.translational_velocity, &biped->unit.aiming_vector, -speed, &perpendicular_velocity);
			vector_from_line3d(&biped->object.translational_velocity, &perpendicular_velocity, damping - 1.0f, &biped->object.translational_velocity);
			vector_from_line3d(&biped->object.translational_velocity, &biped->unit.aiming_vector, acceleration, &biped->object.translational_velocity);
			SET_FLAG(biped->biped.flags, _biped_airborne_bit, true);
			jetpacking = true;
		}
		else if (TEST_FLAG(biped->unit.control_flags, _unit_control_crouch_modifier_bit) && TEST_FLAG(biped->biped.flags, _biped_airborne_bit))
		{
			scale_vector3d(&biped->object.translational_velocity, damping - 1.0f, &biped->object.translational_velocity);
		}

		if (player->user_index != NONE && jetpacking)
		{
			rumble_definition rumble;

			csmemset(&rumble, 0, sizeof(rumble));
			rumble.rumble_frequencies[_rumble_frequency_low].frequency = 1.0f;
			rumble.rumble_frequencies[_rumble_frequency_low].duration = 0.3f;
			rumble.rumble_frequencies[_rumble_frequency_low].fade_function = _transition_function_late;
			rumble_player_impulse(player->user_index, &rumble, 1.0f, 1.0f);
		}
	}
}

static bool biped_jump(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	bool jumped = false;

	if (!TEST_FLAG(biped->biped.flags, _biped_airborne_bit) && biped->biped.landing != _biped_landing_hard)
	{
		real jump_magnitude;
		real_vector3d new_velocity;

		jumped = true;
		jump_magnitude = biped_definition->biped.jump_velocity;
		if (biped->unit.player_index != NONE)
		{
			s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);

			jump_magnitude *= 1.0f - biped->unit.body_stun * player_information->stun_turning_penalty;
		}
		if (cheat.super_jump && biped->unit.player_index != NONE)
		{
			jump_magnitude *= 4.0f;
		}

		new_velocity = biped->object.translational_velocity;

		{
			real up_velocity = dot_product3d(&new_velocity, &biped->object.up);

			if (up_velocity < jump_magnitude)
			{
				vector_from_line3d(&new_velocity, &biped->object.up, jump_magnitude - up_velocity, &new_velocity);
			}
		}

		{
			long actor_index = biped->unit.swarm_actor_index != NONE ? biped->unit.swarm_actor_index : biped->unit.actor_index;

			if (actor_index != NONE)
			{
				bool leaping = biped->object.animation.get_state_name() == _string_id_leap_start || biped->object.animation.get_state_name() == _string_id_leap_airborne;

				jumped = actor_aim_jump(actor_index, biped_index, leaping, jump_magnitude, &new_velocity);
			}
		}

		if (jumped)
		{
			biped->object.translational_velocity = new_velocity;
			SET_FLAG(biped->biped.flags, _biped_airborne_bit, true);
			biped->biped.jump_recovery_timer = 0;
			biped->biped.support_surface_index = NONE;
			biped->biped.support_object_index = NONE;
			biped->biped.support_bsp_reference = NONE;
			biped_make_footstep(biped_index, _material_effect_biped_jump, _contact_point_both_feet);
		}
	}

	return jumped;
}

void biped_build_flying_axes(real_vector3d const *forward_vector, real_vector3d *left_vector, real_vector3d *up_vector)
{
	match_assert(THIS_FILE, 3661, forward_vector && left_vector && up_vector);

	*up_vector = *global_up3d;
	cross_product3d(up_vector, forward_vector, left_vector);
	if (normalize3d(left_vector) == 0.0f)
	{
		*up_vector = *global_forward3d;
		cross_product3d(up_vector, forward_vector, left_vector);
		normalize3d(left_vector);
	}
	cross_product3d(forward_vector, left_vector, up_vector);
	normalize3d(up_vector);

	match_assert_valid_real_vector3d_axes3(THIS_FILE, 3676, forward_vector, left_vector, up_vector);
}

static void biped_update_physics(long biped_index, biped_physics *physics)
{
	bool climb_anything = TEST_FLAG(physics->in_flags, _biped_physics_in_climb_anything_bit);
	bool is_player = TEST_FLAG(physics->in_flags, _biped_physics_in_player_bit);
	real rawdx = 0.0f;
	real rawdy = 0.0f;

	match_assert_valid_real_point3d(THIS_FILE, 3691, &physics->position);
	match_assert_valid_real_vector3d(THIS_FILE, 3692, &physics->velocity);

	physics->out_flags = 0;
	SET_FLAG(physics->out_flags, _biped_physics_out_cannot_stand_bit, false);

	if (TEST_FLAG(physics->in_flags, _biped_physics_in_flying_bit))
	{
		real_vector3d desired_velocity;
		real_vector3d desired_acceleration;
		real_vector3d acceleration;

		{
			real_vector3d left_vector;
			real_vector3d up_vector;

			biped_build_flying_axes(&physics->forward, &left_vector, &up_vector);
			desired_velocity.i = physics->movement_desired.i * physics->forward.i + physics->movement_desired.j * left_vector.i + physics->movement_desired.k * up_vector.i;
			desired_velocity.j = physics->movement_desired.i * physics->forward.j + physics->movement_desired.j * left_vector.j + physics->movement_desired.k * up_vector.j;
			desired_velocity.k = physics->movement_desired.i * physics->forward.k + physics->movement_desired.j * left_vector.k + physics->movement_desired.k * up_vector.k;
		}

		scale_vector3d(&desired_velocity, 1.0f - physics->movement_penalty, &desired_velocity);
		subtract_vectors3d(&desired_velocity, &physics->velocity, &desired_acceleration);
		{
			real_vector3d desired_acceleration_direction = desired_acceleration;
			real desired_acceleration_magnitude = normalize3d(&desired_acceleration_direction);
			if (desired_acceleration_magnitude > physics->acceleration_maximum)
			{
				scale_vector3d(&desired_acceleration_direction, physics->acceleration_maximum, &acceleration);
			}
			else
			{
				acceleration = desired_acceleration;
			}
		}

		add_vectors3d(&physics->velocity, &acceleration, &physics->new_velocity);
		SET_FLAG(physics->out_flags, _biped_physics_out_slipping_bit, false);
		SET_FLAG(physics->out_flags, _biped_physics_out_airborne_bit, true);
	}
	else if (TEST_FLAG(physics->in_flags, _biped_physics_in_absolute_movement_bit))
	{
		physics->new_velocity.i = physics->movement_desired.i * physics->forward.i - physics->movement_desired.j * physics->forward.j;
		rawdx = physics->new_velocity.i;
		physics->new_velocity.j = physics->movement_desired.i * physics->forward.j + physics->movement_desired.j * physics->forward.i;
		rawdy = physics->new_velocity.j;
		physics->new_velocity.k = physics->movement_desired.k;
	}
	else if (TEST_FLAG(physics->in_flags, _biped_physics_in_airborne_bit))
	{
		real_vector2d desired_velocity;
		real_vector2d desired_acceleration;
		real_vector2d acceleration;

		desired_velocity.i = physics->movement_desired.i * physics->forward.i - physics->movement_desired.j * physics->forward.j;
		desired_velocity.j = physics->movement_desired.i * physics->forward.j + physics->movement_desired.j * physics->forward.i;
		scale_vector2d(&desired_velocity, 1.0f - physics->movement_penalty, &desired_velocity);
		desired_acceleration.i = desired_velocity.i - physics->velocity.i;
		desired_acceleration.j = desired_velocity.j - physics->velocity.j;
		{
			real_vector2d desired_acceleration_direction = desired_acceleration;
			real desired_acceleration_magnitude = normalize2d(&desired_acceleration_direction);
			if (desired_acceleration_magnitude > physics->airborne_acceleration_maximum)
			{
				scale_vector2d(&desired_acceleration_direction, physics->airborne_acceleration_maximum, &acceleration);
			}
			else
			{
				acceleration = desired_acceleration;
			}
		}

		physics->new_velocity.i = physics->velocity.i + acceleration.i;
		physics->new_velocity.j = physics->velocity.j + acceleration.j;
		physics->new_velocity.k = physics->velocity.k - global_gravity;
		SET_FLAG(physics->out_flags, _biped_physics_out_slipping_bit, TEST_FLAG(physics->in_flags, _biped_physics_in_slipping_bit));
	}
	else
	{
		real_vector3d desired_velocity;
		real_vector3d desired_acceleration;
		real_vector3d acceleration;
		real desired_velocity_magnitude = magnitude3d(&physics->movement_desired);
		real_vector3d desired_direction;

		if (TEST_FLAG(physics->in_flags, _biped_physics_in_climb_anything_bit))
		{
			real_vector3d forward = physics->aiming;
			real_vector3d left;

			cross_product3d(&physics->ground_plane.n, &forward, &left);
			if (normalize3d(&left) == 0.0f)
			{
				cross_product3d(&physics->ground_plane.n, global_up3d, &left);
				if (normalize3d(&left) == 0.0f)
				{
					cross_product3d(&physics->ground_plane.n, global_forward3d, &left);
					normalize3d(&left);
				}
			}
			cross_product3d(&left, &physics->ground_plane.n, &forward);
			normalize3d(&forward);
			desired_direction.i = physics->movement_desired.i * forward.i + physics->movement_desired.j * left.i;
			desired_direction.j = physics->movement_desired.i * forward.j + physics->movement_desired.j * left.j;
			desired_direction.k = physics->movement_desired.i * forward.k + physics->movement_desired.j * left.k + physics->movement_desired.k;
			normalize3d(&desired_direction);
		}
		else if (physics->ground_plane.n.k > _real_epsilon)
		{
			desired_direction.i = physics->movement_desired.i * physics->forward.i - physics->movement_desired.j * physics->forward.j;
			rawdx = desired_direction.i;
			desired_direction.j = physics->movement_desired.i * physics->forward.j + physics->movement_desired.j * physics->forward.i;
			rawdy = desired_direction.j;
			desired_direction.k = physics->movement_desired.k - (desired_direction.i * physics->ground_plane.n.i + desired_direction.j * physics->ground_plane.n.j) / physics->ground_plane.n.k;
			normalize3d(&desired_direction);
		}
		else
		{
			real_vector3d forward = physics->aiming;
			real_vector3d left;

			cross_product3d(global_up3d, &physics->aiming, &left);
			normalize3d(&left);
			vector_from_line3d(&forward, &physics->ground_plane.n, -dot_product3d(&forward, &physics->ground_plane.n), &forward);
			vector_from_line3d(&left, &physics->ground_plane.n, -dot_product3d(&left, &physics->ground_plane.n), &left);
			desired_direction.i = physics->movement_desired.i * physics->forward.i - physics->movement_desired.j * physics->forward.j;
			rawdx = desired_direction.i;
			desired_direction.j = physics->movement_desired.i * physics->forward.j + physics->movement_desired.j * physics->forward.i;
			rawdy = desired_direction.j;
			desired_direction.i = physics->movement_desired.i * forward.i + physics->movement_desired.j * left.i;
			desired_direction.j = physics->movement_desired.i * forward.j + physics->movement_desired.j * left.j;
			desired_direction.k = physics->movement_desired.i * forward.k + physics->movement_desired.j * left.k + physics->movement_desired.k;
			if (!climb_anything)
			{
				desired_direction.k *= 5.0f;
			}
			normalize3d(&desired_direction);
		}

		if (!TEST_FLAG(physics->in_flags, _biped_physics_in_climb_anything_bit))
		{
			if (desired_direction.k <= physics->downhill_k1)
			{
				desired_velocity_magnitude *= physics->downhill_velocity_scale;
			}
			else if (desired_direction.k < physics->downhill_k0)
			{
				desired_velocity_magnitude *= (physics->downhill_velocity_scale - 1.0f) * (desired_direction.k - physics->downhill_k0) / (physics->downhill_k1 - physics->downhill_k0) + 1.0f;
			}
			else if (desired_direction.k >= physics->uphill_k1)
			{
				desired_velocity_magnitude *= physics->uphill_velocity_scale;
			}
			else if (desired_direction.k > physics->uphill_k0)
			{
				desired_velocity_magnitude *= (physics->uphill_velocity_scale - 1.0f) * (desired_direction.k - physics->uphill_k0) / (physics->uphill_k1 - physics->uphill_k0) + 1.0f;
			}
		}

		desired_velocity_magnitude *= 1.0f - physics->movement_penalty;
		scale_vector3d(&desired_direction, desired_velocity_magnitude, &desired_velocity);
		desired_acceleration.i = desired_velocity.i - physics->velocity.i;
		desired_acceleration.j = desired_velocity.j - physics->velocity.j;
		desired_acceleration.k = desired_velocity.k - physics->velocity.k;
		if (TEST_FLAG(physics->in_flags, _biped_physics_in_flying_bit) ||
			!TEST_FLAG(physics->in_flags, _biped_physics_in_airborne_bit) ||
			physics->ground_plane.n.k >= physics->minimum_normal_k)
		{
			bool slipping = false;
			real_vector3d desired_acceleration_direction = desired_acceleration;
			real desired_acceleration_magnitude = normalize3d(&desired_acceleration_direction);

			if (desired_acceleration_magnitude > physics->acceleration_maximum)
			{
				if (TEST_FLAG(physics->in_flags, _biped_physics_in_climb_anything_bit) && !TEST_FLAG(physics->in_flags, _biped_physics_in_airborne_bit))
				{
				}
				else
				{
					slipping = TEST_FLAG(physics->in_flags, _biped_physics_in_slipping_bit);
				}

				scale_vector3d(&desired_acceleration_direction, physics->acceleration_maximum, &acceleration);
			}
			else
			{
				acceleration = desired_acceleration;
			}

			vector_from_line3d(&acceleration, &physics->ground_plane.n, -1.0f / 128.0f, &acceleration);
			SET_FLAG(physics->out_flags, _biped_physics_out_slipping_bit, slipping);
		}
		else
		{
			SET_FLAG(physics->out_flags, _biped_physics_out_slipping_bit, true);
			scale_vector3d(global_down3d, global_gravity, &acceleration);
		}

		add_vectors3d(&physics->velocity, &acceleration, &physics->new_velocity);
		if (TEST_FLAG(physics->out_flags, _biped_physics_out_slipping_bit))
		{
			physics->new_velocity.k -= global_gravity;
		}
	}

	{
		unsigned long collision_flags;
		real_point3d position;
		real_point3d new_position;
		real_vector3d velocity;
		short collision_count;
		real_vector3d new_velocity;
		collision_plane collisions[MAXIMUM_BIPED_PHYSICS_COLLISIONS];

		if (TEST_FLAG(physics->in_flags, _biped_physics_in_no_collision_bit))
		{
			collision_flags = 0;
		}
		else if (TEST_FLAG(physics->in_flags, _biped_physics_in_dead_bit))
		{
			collision_flags = _collision_test_for_bipeds_dead_flags;
		}
		else if (TEST_FLAG(physics->in_flags, _biped_physics_in_pass_through_bipeds_bit))
		{
			collision_flags = _collision_test_for_bipeds_passthrough_living_flags;
		}
		else
		{
			collision_flags = _collision_test_for_bipeds_living_flags;
		}

		position = physics->position;
		velocity = physics->new_velocity;
		velocity.k += physics->crouch_velocity;

		{
			bool skip_collision = false;

			skip_collision = debug_biped_skip_collision;
			if (skip_collision)
			{
				collision_count = 1;
				collisions[0].t = 0.0f;
				collisions[0].point = position;
				collisions[0].plane.n = *global_up3d;
				collisions[0].plane.d = -position.z;
				collisions[0].object_index = NONE;
				collisions[0].surface_index = NONE;
				collisions[0].bsp_reference = NONE;
				collisions[0].flags = 0;
				collisions[0].breakable_surface_index = 0;
				collisions[0].material_index = NONE;
				new_velocity = velocity;
				new_velocity.k = 0.0f;
				point_from_line3d(&position, &new_velocity, 1.0f, &new_position);
			}
			else
			{
				collision_count = collision_move_pill(collision_flags, &position, &velocity, physics->height, physics->width, physics->biped_index, &new_position, &new_velocity, MAXIMUM_BIPED_PHYSICS_COLLISIONS, collisions);
			}
		}

		if (debug_biped_physics && is_player)
		{
			collision_debug_repeat = true;
			collision_debug_point = position;
			collision_debug_vector = velocity;
			collision_debug_length = 1.0f;
			collision_debug_width = physics->width;
			collision_debug_height = physics->height;
		}

		SET_FLAG(physics->out_flags, _biped_physics_out_splatter_bit, collision_count >= MAXIMUM_BIPED_PHYSICS_COLLISIONS);

		physics->stick_surface_index = NONE;
		if (!collision_count && physics->existing_support_surface_index != NONE)
		{
			collision_bsp *collision_bsp = global_collision_bsp_get();
			long stick_surface_index = NONE;
			real_point3d original_plane_point;
			real_plane3d original_plane;
			real_plane3d stick_surface_plane;
			real_point3d stick_edge_point;
			real stick_edge_distance_sq = REAL_MAX;
			real stick_velocity;

			if (physics->existing_support_surface_index >= 0 && physics->existing_support_surface_index < collision_bsp->surfaces.count)
			{
				real distance;
				small_collision_surface *original_surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, physics->existing_support_surface_index, small_collision_surface);
				long edge_index = original_surface->first_edge_index;

				small_bsp3d_get_plane_from_designator(&collision_bsp->bsp3d, original_surface->plane_designator, &original_plane);
				distance = dot_product3d((real_vector3d *)&new_position, &original_plane.n) - original_plane.d;
				point_from_line3d(&new_position, &original_plane.n, -distance, &original_plane_point);
				do
				{
					small_collision_edge *edge = TAG_BLOCK_GET_ELEMENT(&collision_bsp->edges, edge_index, small_collision_edge);
					bool reverse_edge = physics->existing_support_surface_index == edge->surface_indices[1];
					long adjacent_surface_index = edge->surface_indices[!reverse_edge];

					if (adjacent_surface_index != NONE)
					{
						small_collision_surface *adjacent_surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, adjacent_surface_index, small_collision_surface);

						if (TEST_FLAG(physics->in_flags, _biped_physics_in_climb_anything_bit) || TEST_FLAG(adjacent_surface->flags, _collision_surface_climbable_bit))
						{
							real_plane3d adjacent_plane;
							real velocity_dot_n;
							real adjacent_distance;

							small_bsp3d_get_plane_from_designator(&collision_bsp->bsp3d, adjacent_surface->plane_designator, &adjacent_plane);
							velocity_dot_n = dot_product3d(&new_velocity, &adjacent_plane.n);
							adjacent_distance = dot_product3d((real_vector3d *)&new_position, &adjacent_plane.n) - adjacent_plane.d;
							if (velocity_dot_n > 0.0f && adjacent_distance > -0.5f * physics->width)
							{
								real_vector3d p0_p1;
								real_vector3d p0_q;
								real_point3d edge_point;
								real_point3d p0 = TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, edge->vertex_indices[0], small_collision_vertex)->point;
								real_point3d p1 = TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, edge->vertex_indices[1], small_collision_vertex)->point;
								real t;
								real edge_distance_sq;

								vector_from_points3d(&p0, &p1, &p0_p1);
								vector_from_points3d(&p0, &original_plane_point, &p0_q);
								t = dot_product3d(&p0_q, &p0_p1) / magnitude_squared3d(&p0_p1);
								if (t < 0.0f)
								{
									edge_point = p0;
								}
								else if (t > 1.0f)
								{
									edge_point = p1;
								}
								else
								{
									point_from_line3d(&p0, &p0_p1, t, &edge_point);
								}

								edge_distance_sq = distance_squared3d(&original_plane_point, &edge_point);
								if (edge_distance_sq < stick_edge_distance_sq)
								{
									stick_surface_index = adjacent_surface_index;
									stick_surface_plane = adjacent_plane;
									stick_edge_distance_sq = edge_distance_sq;
									stick_edge_point = edge_point;
									stick_velocity = velocity_dot_n;
								}
							}
						}
					}

					edge_index = edge->edge_indices[reverse_edge];
				}
				while (edge_index != original_surface->first_edge_index);
			}

			if (stick_surface_index != NONE)
			{
				if (stick_edge_distance_sq > (2.0f * physics->width) * (2.0f * physics->width))
				{
					stick_surface_index = NONE;
				}
				else if (stick_velocity > 1.6f * SECONDS_PER_TICK)
				{
					stick_surface_index = NONE;
				}
			}

			if (stick_surface_index != NONE)
			{
				real distance = dot_product3d((real_vector3d *)&new_position, &stick_surface_plane.n) - (stick_surface_plane.d + physics->width);

				if (fabs(distance) > 0.5f * physics->width)
				{
					stick_surface_index = NONE;
				}
				else
				{
					real new_velocity_dot = dot_product3d(&new_velocity, &stick_surface_plane.n);

					point_from_line3d(&new_position, &stick_surface_plane.n, -distance, &new_position);
					if (new_velocity_dot > -SECONDS_PER_TICK)
					{
						point_from_line3d((real_point3d *)&new_velocity, &stick_surface_plane.n, -(new_velocity_dot + SECONDS_PER_TICK), (real_point3d *)&new_velocity);
					}

					collision_count = 1;
					collisions[0].t = 0.0f;
					point_from_line3d(&new_position, &stick_surface_plane.n, (real)(-physics->width), &collisions[0].point);
					collisions[0].plane = stick_surface_plane;
					collisions[0].object_index = NONE;
					collisions[0].bsp_reference = NONE;
					collisions[0].surface_index = stick_surface_index;
					collisions[0].flags = 0;
					collisions[0].breakable_surface_index = 0;
					collisions[0].material_index = NONE;
					physics->stick_surface_index = stick_surface_index;
				}
			}
		}

		{
			real magnitude_squared = rawdx * rawdx + rawdy * rawdy;

			if (magnitude_squared > _real_epsilon * _real_epsilon)
			{
				real inverse_magnitude = 1.0f / sqrt(magnitude_squared);

				rawdx *= inverse_magnitude;
				rawdy *= inverse_magnitude;
			}
		}

		{
			short ground_collision_index = NONE;
			bool ground_collision_is_ladder = false;
			bool ground_collision_is_stuck = false;
			real ground_collision_k = REAL_MIN;
			real ground_collision_dot_vel = REAL_MIN;

			if (!TEST_FLAG(physics->in_flags, _biped_physics_in_flying_bit))
			{
				short i;

				for (i = 0; i < collision_count; i++)
				{
					bool collision_is_ladder = !TEST_FLAG(physics->in_flags, _biped_physics_in_dead_bit) && (climb_anything || TEST_FLAG(collisions[i].flags, _collision_surface_climbable_bit));
					bool collision_is_stuck = physics->stick_surface_index != NONE && collisions[ground_collision_index].surface_index == physics->stick_surface_index;
					real collision_dot_vel = -dot_product3d(&physics->new_velocity, &collisions[i].plane.n);
					bool replace = false;

					if (collision_is_ladder && !climb_anything && rawdx * collisions[i].plane.n.i + rawdy * collisions[i].plane.n.j > 0.5f)
					{
						replace = false;
					}
					else if (collision_is_ladder && !ground_collision_is_ladder)
					{
						replace = true;
					}
					else if (collision_is_ladder)
					{
						if (collision_is_stuck)
						{
							replace = true;
						}
						else if (!ground_collision_is_stuck)
						{
							replace = collision_dot_vel > ground_collision_dot_vel;
						}
					}
					else if (!ground_collision_is_ladder)
					{
						replace = collisions[i].plane.n.k > ground_collision_k;
					}

					if (replace)
					{
						ground_collision_index = i;
						ground_collision_is_ladder = collision_is_ladder;
						ground_collision_is_stuck = collision_is_stuck;
						ground_collision_k = collisions[i].plane.n.k;
						ground_collision_dot_vel = collision_dot_vel;
					}

					if (!TEST_FLAG(physics->out_flags, _biped_physics_out_volatile_collision_bit) &&
						(TEST_FLAG(collisions[i].flags, _collision_surface_breakable_bit) ||
						(collisions[i].object_index != NONE && !TEST_FLAG(_object_mask_scenery, object_get_type(collisions[i].object_index)))))
					{
						SET_FLAG(physics->out_flags, _biped_physics_out_volatile_collision_bit, true);
					}
				}
			}

			{
				bool grounded = false;
				real ground_normal_velocity = 0.0f;

				if (ground_collision_index != NONE)
				{
					real_plane3d ground_plane = collisions[ground_collision_index].plane;

					ground_normal_velocity = -(dot_product3d(&velocity, &ground_plane.n));
					if (ground_collision_is_ladder || ground_collision_is_stuck)
					{
						grounded = true;
					}
					else if (ground_collision_k >= physics->minimum_normal_k)
					{
						grounded = true;
						if (TEST_FLAG(physics->in_flags, _biped_physics_in_airborne_bit) && physics->ground_tangential_velocity_max < REAL_MAX)
						{
							real_vector3d tangential_velocity;

							vector_from_line3d(&velocity, &ground_plane.n, ground_normal_velocity, &tangential_velocity);
							if (magnitude_squared3d(&tangential_velocity) > SQR(physics->ground_tangential_velocity_max))
							{
								real impact_angle = ground_normal_velocity / magnitude3d(&velocity);

								if (impact_angle < physics->ground_tangential_angle)
								{
									grounded = false;
								}
							}
						}
					}
				}

				if (grounded)
				{
					SET_FLAG(physics->out_flags, _biped_physics_out_airborne_bit, false);
					physics->ground_plane = collisions[ground_collision_index].plane;
					physics->support_surface_index = collisions[ground_collision_index].surface_index;
					physics->support_object_index = collisions[ground_collision_index].object_index;
					physics->support_bsp_reference = collisions[ground_collision_index].bsp_reference;
					if (physics->support_surface_index != NONE &&
						physics->support_surface_index == physics->stick_surface_index &&
						physics->support_object_index == NONE &&
						physics->support_bsp_reference == NONE)
					{
						physics->landing_velocity = 0.0f;
					}
					else
					{
						physics->landing_velocity = -dot_product3d(&velocity, &physics->ground_plane.n);
					}
				}
				else
				{
					SET_FLAG(physics->out_flags, _biped_physics_out_airborne_bit, true);
					physics->ground_plane = depths_of_hell;
					physics->landing_velocity = 0.0f;
					physics->support_surface_index = NONE;
					physics->support_object_index = NONE;
					physics->support_bsp_reference = NONE;
				}
			}
		}

		{
			long bumped_object_index = NONE;
			short bumped_object_type;
			real bumped_object_velocity_magnitude_squared;

			for (short i = 0; i < collision_count; i++)
			{
				if (collisions[i].object_index != NONE)
				{
					object_datum *this_object = object_get(collisions[i].object_index);
					real_vector3d object_relative_velocity;
					real magnitude_squared;
					bool select = false;

					subtract_vectors3d(&this_object->object.translational_velocity, &new_velocity, &object_relative_velocity);
					magnitude_squared = magnitude_squared3d(&object_relative_velocity);
					if (bumped_object_index == NONE)
					{
						select = true;
					}
					else if (bumped_object_type == _object_type_vehicle && this_object->object.type != _object_type_vehicle)
					{
						select = false;
					}
					else if (bumped_object_type != _object_type_vehicle && this_object->object.type == _object_type_vehicle)
					{
						select = true;
					}
					else
					{
						select = magnitude_squared > bumped_object_velocity_magnitude_squared;
					}

					if (select)
					{
						bumped_object_index = collisions[i].object_index;
						bumped_object_type = this_object->object.type;
						bumped_object_velocity_magnitude_squared = magnitude_squared;
					}
				}
			}
			physics->bumped_object_index = bumped_object_index;
		}

		{
			short i;

			physics->elevator_object_index = NONE;
			for (i = 0; i < collision_count; i++)
			{
				long object_index = collisions[i].object_index;

				if (object_index != NONE)
				{
					machine_datum *machine = machine_try_and_get(object_index);

					if (machine)
					{
						machine_definition *machine_definition = machine_definition_get(machine->definition_index);

						if (TEST_FLAG(machine_definition->machine.flags, _machine_is_elevator_bit) && machine_definition->machine.elevator_node_index != NONE)
						{
							physics->elevator_object_index = object_index;
						}
					}
				}
			}
		}

		physics->collision_velocity = distance3d((real_point3d *)&velocity, (real_point3d *)&new_velocity);
		physics->new_position = new_position;
		physics->new_velocity = new_velocity;
		physics->new_velocity.k -= physics->crouch_velocity;

		if (TEST_FLAG(physics->in_flags, _biped_physics_in_crouched_bit) &&
			TEST_FLAG(physics->in_flags, _biped_physics_in_trying_to_stand_bit) &&
			TEST_FLAG(physics->in_flags, _biped_physics_in_player_bit))
		{
			biped_datum *biped = biped_get(physics->biped_index);
			biped_definition *definition = biped_definition_get(biped->definition_index);

			if (!TEST_FLAG(definition->biped.flags, _biped_pill_centered_at_origin_bit) && !TEST_FLAG(definition->biped.flags, _biped_spherical_bit))
			{
				unsigned long flags = TEST_FLAG(physics->in_flags, _biped_physics_in_dead_bit) ? _collision_test_for_bipeds_dead_flags : _collision_test_for_bipeds_living_flags;
				real_point3d center = physics->new_position;
				real radius = 0.5f * definition->biped.collision_height_standing;
				collision_feature_list features;

				center.z += radius;
				if (collision_get_features_in_sphere(flags, &center, radius, 0.0f, definition->biped.collision_radius, physics->biped_index, &features))
				{
					real_vector3d vector;
					collision_plane collision;

					scale_vector3d(global_up3d, definition->biped.collision_height_standing - 2.0f * definition->biped.collision_radius, &vector);
					if (collision_features_test_vector(&features, &physics->new_position, &vector, &collision))
					{
						SET_FLAG(physics->out_flags, _biped_physics_out_cannot_stand_bit, true);
					}
				}
			}
		}
	}

	match_assert_valid_real_point3d(THIS_FILE, 4447, &physics->new_position);
	match_assert_valid_real_vector3d(THIS_FILE, 4448, &physics->new_velocity);
}

static void biped_try_to_make_footsteps(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	bool is_moving = false;
	bool is_turning = false;

	switch (biped->object.animation.get_state_name())
	{
	case _string_id_turn_left:
	case _string_id_turn_right:
		is_turning = true;
		break;
	case _string_id_move_front:
	case _string_id_move_back:
	case _string_id_move_left:
	case _string_id_move_right:
		if (magnitude_squared3d(&biped->unit.throttle) > 0.25f)
		{
			is_moving = true;
		}
		break;
	}

	if (biped->object.animation.valid())
	{
		animation const *animation = biped->object.animation.get_animation();

		if (is_turning)
		{
			if (biped->object.animation.get_frame_index() == 0)
			{
				biped_make_footstep(biped_index, _material_effect_biped_shuffle, _contact_point_both_feet);
			}
		}
		else if (is_moving && (animation_left_foot_frame_index(animation) || animation_right_foot_frame_index(animation)))
		{
			bool footstep = false;
			bool right_foot;

			if (biped->object.animation.get_frame_index() == animation_left_foot_frame_index(animation))
			{
				right_foot = false;
				footstep = true;
			}
			else if (biped->object.animation.get_frame_index() == animation_right_foot_frame_index(animation))
			{
				right_foot = true;
				footstep = true;
			}

			if (footstep)
			{
				biped_make_footstep(biped_index, biped->object.animation.get_mode_name() == _string_id_stand ? _material_effect_biped_run : _material_effect_biped_walk, right_foot ? _contact_point_right_foot : _contact_point_left_foot);
			}
		}
	}

	switch (biped->biped.state)
	{
	case _biped_state_moving:
		biped->biped.stop_ticks = 1;
		break;
	case _biped_state_idle:
		if (biped->biped.stop_ticks > 0)
		{
			biped->biped.stop_ticks++;
			if (biped->biped.stop_ticks > 3)
			{
				biped_make_footstep(biped_index, _material_effect_biped_shuffle, _contact_point_both_feet);
				biped->biped.stop_ticks = 0;
			}
		}
		break;
	default:
		biped->biped.stop_ticks = 0;
		break;
	}
}

static void biped_make_footstep(long biped_index, short event_index, short contact_point_index)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	real_point3d marker_position;

	collision_log_begin_user(THIS_FILE, 4555, _collision_user_bipeds);

	if (biped_definition->biped.material_effects.index != NONE)
	{
		object_marker marker;

		if (contact_point_index < biped_definition->biped.contact_points.count &&
			object_get_markers_by_string_id(biped_index, TAG_BLOCK_GET_ELEMENT(&biped_definition->biped.contact_points, contact_point_index, biped_contact_point)->marker_name.m_id, &marker, 1))
		{
			marker_position = marker.matrix.position;
		}
		else
		{
			object_get_origin(biped_index, &marker_position);
		}

		if (material_effect_visible(&biped->object.bounding_sphere_center))
		{
			material_effect_new_from_point(biped_definition->biped.material_effects.index, event_index, &marker_position, 0.0f);
		}
	}

	collision_log_end_user(THIS_FILE, 4579);
}

static void biped_find_nearby_structure_surface(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	collision_bsp *collision_bsp = global_collision_bsp_get();
	collision_bsp_test_sphere_result sphere_test_result;
	real_point3d center;
	real height;
	real width;

	biped_get_physics_pill(biped_index, &center, &height, &width);

	collision_log_begin_user(THIS_FILE, 4596, _collision_user_bipeds);

	if (collision_bsp_test_sphere(collision_bsp, MAXIMUM_BREAKABLE_SURFACES_PER_MAP, breakable_surface_flags_get(), &center, width + 0.05f, &sphere_test_result))
	{
		long best_surface_index = NONE;
		real best_distance = REAL_MAX;
		real_plane3d best_plane;
		short index;

		for (index = 0; index < sphere_test_result.surface_count; index++)
		{
			small_collision_surface *nearby_surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, sphere_test_result.surface_indices[index], small_collision_surface);
			real_plane3d plane;
			real distance;

			small_bsp3d_get_plane_from_designator(&collision_bsp->bsp3d, nearby_surface->plane_designator, &plane);
			distance = plane3d_distance_to_point(&plane, &center);
			if (distance < best_distance)
			{
				best_distance = distance;
				best_surface_index = sphere_test_result.surface_indices[index];
				best_plane = plane;
			}
		}

		if (best_surface_index != NONE)
		{
			biped->biped.support_surface_index = best_surface_index;
			biped->biped.support_object_index = NONE;
			biped->biped.support_bsp_reference = NONE;
			biped->biped.ground_plane = best_plane;
			biped->object.up = best_plane.n;
		}
	}

	collision_log_end_user(THIS_FILE, 4633);
}

static void biped_snap_facing(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition const *definition = biped_definition_get(biped->definition_index);

	if (TEST_FLAG(definition->biped.flags, _biped_flying_bit) && !TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
	{
		real_vector3d new_right;
		real_vector3d new_up;
		real bank_cosine;
		real bank_sine;

		match_assert_valid_real_normal3d(THIS_FILE, 4650, &biped->object.forward);

		cross_product3d(&biped->object.forward, global_up3d, &new_right);
		cross_product3d(&new_right, &biped->object.forward, &new_up);
		if (normalize3d(&new_up) == 0.0f)
		{
			new_up = *global_forward3d;
			new_right = *global_left3d;
		}
		bank_cosine = cosine(biped->biped.bank);
		bank_sine = sine(biped->biped.bank);
		scale_vector3d(&new_up, bank_cosine, &new_up);
		normalize3d(&new_right);
		vector_from_line3d(&new_up, &new_right, bank_sine, &biped->object.up);
		biped_verify_object_vectors(biped_index, "post-bank-snapfacing");
	}
	else if (TEST_FLAG(definition->biped.flags, _biped_climbs_anything_bit) && !TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
	{
		bool aligned = false;
		real_vector3d rotation_axis;
		real_vector3d new_up;

		if (biped->biped.support_surface_index == NONE)
		{
			new_up = biped->object.up;
			aligned = true;
		}
		else
		{
			new_up = biped->biped.ground_plane.n;
			cross_product3d(&biped->object.up, &new_up, &rotation_axis);
			if (normalize3d(&rotation_axis) == 0.0f)
			{
				if (dot_product3d(&biped->object.up, &new_up) > 0.0f)
				{
					aligned = true;
				}
				else
				{
					rotation_axis = biped->object.forward;
				}
			}
		}

		if (!aligned)
		{
			real_vector3d rotated_up = biped->object.up;
			real_vector3d continuing_rotation_axis;
			real rotation_sine = sine(DEGREES_TO_RADIANS(10));
			real rotation_cosine = cosine(DEGREES_TO_RADIANS(10));

			rotate_vector_about_axis(&rotated_up, &rotation_axis, rotation_sine, rotation_cosine);
			cross_product3d(&rotated_up, &new_up, &continuing_rotation_axis);
			if (dot_product3d(&rotation_axis, &continuing_rotation_axis) > 0.0f)
			{
				new_up = rotated_up;
			}
		}

		{
			real_vector3d new_right;
			real_vector3d new_forward;

			cross_product3d(&biped->object.forward, &new_up, &new_right);
			cross_product3d(&new_up, &new_right, &new_forward);
			if (normalize3d(&new_forward) == 0.0f)
			{
				cross_product3d(&new_up, &biped->object.up, &new_right);
				cross_product3d(&new_up, &new_right, &new_forward);
				if (normalize3d(&new_forward) == 0.0f)
				{
					new_up = *global_up3d;
					new_forward = *global_forward3d;
				}
			}
			biped->object.forward = new_forward;
			biped->object.up = new_up;
		}
		biped_verify_object_vectors(biped_index, "post-climb-snapfacing");
	}
	else if (TEST_FLAG(biped->object.damage_flags, _object_dead_bit) && !TEST_FLAG(biped->biped.flags, _biped_airborne_bit))
	{
		real cos_rotation;

		biped_verify_object_vectors(biped_index, "pre-deadplane-snapfacing");
		cos_rotation = dot_product3d(&biped->object.up, &biped->biped.ground_plane.n);
		if (!(fabs(cos_rotation - 1.0f) < _real_epsilon))
		{
			real rotation = acos(cos_rotation);

			if (rotation != 0.0f)
			{
				real_vector3d rotation_axis;

				cross_product3d(&biped->object.up, &biped->biped.ground_plane.n, &rotation_axis);
				if (normalize3d(&rotation_axis) != 0.0f)
				{
					rotate_vector_about_axis(&biped->object.up, &rotation_axis, sine(rotation), cosine(rotation));
					rotate_vector_about_axis(&biped->object.forward, &rotation_axis, sine(rotation), cosine(rotation));
					normalize3d(&biped->object.up);
					normalize3d(&biped->object.forward);
				}
			}
		}
		biped_verify_object_vectors(biped_index, "post-deadplane-snapfacing");
	}
	else
	{
		biped->object.forward.k = 0.0f;
		if (normalize3d(&biped->object.forward) == 0.0f)
		{
			biped->object.forward = *global_forward3d;
		}
		biped->object.up = *global_up3d;
		biped_verify_object_vectors(biped_index, "post-normal-snapfacing");
	}
}
