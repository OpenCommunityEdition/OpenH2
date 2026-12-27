/*
BIPEDS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "ai/actor_moving.h"
#endif
#include "ai/actors.h"
#include "ai/ai.h"
#ifndef TAG_BUILD
#include "ai/ai_dialogue.h"
#endif
#include "ai/event_handling.h"
#include "ai/sector.h"
#include "animations/animation_channel.h"
#include "animations/animation_constants.h"
#include "animations/animation_interpolation.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "cutscene/recorded_animations.h"
#include "effects/material_effect_definitions.h"
#include "effects/material_effects.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_reporting.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "physics/character_physics_input.h"
#include "physics/character_physics_mode_dead.h"
#include "physics/character_physics_mode_flying.h"
#include "physics/character_physics_mode_ground.h"
#include "physics/character_physics_mode_melee.h"
#include "physics/character_physics_mode_sentinel.h"
#include "physics/character_physics_utilities.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_bsp_physics_definitions.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "physics/havok_constants.h"
#include "physics/havok_shapes.h"
#include "physics/havok_utilities.h"
#include "physics/physics_constants.h"
#include "physics/physics_model_definitions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "scenario/scenario_kill_trigger_volumes.h"
#ifndef TAG_BUILD
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_object_constants.h"
#endif
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "..\\units\\bipeds.cpp"

static real const k_ragdoll_z_offset = 0.125f;
static real const k_turning_interpolation_cosine = 0.98f;
static real const k_biped_first_person_camera_surface_offset = 0.05f;
static real const k_uber_melee_offset_velocity = 0.15f;

enum
{
	k_vertices_per_triangle_count = 3
};

/* ---------- macros */

/* the assert on the flags of a dead biped has this text */
#undef TEST_FLAG
#define TEST_FLAG(flags, bit) ((flags).test(bit))

/* ---------- types */

struct s_biped_melee_target_parameters
{
	real_euler_angles2d delta_angles;
	real distance_to_target;
};

/* ---------- prototypes */

static void biped_initialize_character_physics_update_input(long biped_index, s_character_physics_update_input_datum *physics_input);
static char get_biped_state_index_from_string(c_animation_manager *manager, long state_name);
static void biped_initialize_character_physics_move_input(long biped_index, s_character_physics_move_input_datum *physics_input, bool jumped);
static real biped_calculate_crouch_delta(long biped_index);
static bool biped_calculate_crouch_velocity_delta(long biped_index, real *crouch_velocity_delta);
static bool biped_collision_surface_is_double_sided(collision_bsp const *bsp, long surface_index);
static void biped_update_camera(long biped_index);
static void biped_build_2d_camera_frame(real_vector3d const *forward_vector, real_vector3d const *up_vector, real_vector2d *forward_axis, real_vector2d *side_axis);
static bool biped_can_melee_target_unit(long biped_index, long target_unit_index);
static void biped_offset_first_person_camera(long biped_index, real_point3d *camera_position, real_vector3d const *camera_forward, real_vector3d const *camera_up);
static void biped_get_physics_pill_from_definition(long biped_index, real_point3d *base, real *height, real *width);
static bool biped_has_doubled_sided_structure_surface_cached(long biped_index);
static real biped_get_player_specific_scale(long biped_index);
static bool biped_approximate_surface_index(long biped_index, long only_against_this_object_index, long only_against_this_instanced_geometry_index, real_point3d *surface_point, long *surface_index, long *instanced_geometry_index, long *object_index, unsigned long *bsp_reference);
static bool biped_find_surface(long biped_index, long only_against_this_object_index, long only_against_this_instanced_geometry_index, real ground_distance, real_point3d const *ground_point, real_vector3d const *ground_direction, real_point3d *surface_point, real_vector3d *surface_normal, long *surface_index, long *instanced_geometry_index, long *object_index, unsigned long *bsp_reference);
static void biped_reset_pathfinding_location(long biped_index);
static bool biped_verify_surface_reference(long surface_index, long object_index, long bsp_reference);
static void biped_verify(long biped_index, char const *description);
static void biped_verify_object_vectors(long biped_index, char const *description);
static bool biped_update_turning(long biped_index, unit_animation_control_data *animation);
static bool biped_update_relaxation(long biped_index);
static bool biped_should_relax_grounded_biped(long biped_index);
static bool biped_start_relaxation(long biped_index, bool perform_z_fixup);
static void biped_exit_relaxation(long biped_index, bool fixup_position);
static bool biped_bring_ragdoll_inside_world(long biped_index, real_point3d const *safe_position, real safe_radius);
static bool biped_bring_rigid_body_to_safe_position(long biped_index, real_point3d const *safe_position, real safe_radius, long rigid_body_index, long constraint_index, long parent_rigid_body_index, bool parent_moved);
static bool biped_bring_ragdoll_inside_world_recursive(long biped_index, real_point3d const *safe_position, real safe_radius, c_runtime_node_to_havok_component_rigid_body_index_mapping const *node_mapping, unsigned long *havok_componet_rigid_bodies_fixed_bit_vector, long parent_rigid_body_index, bool parent_moved);
static bool biped_update_moving(long biped_index, unit_animation_control_data *animation, s_character_physics_update_input_datum *physics_input);
static bool biped_should_remain_active(long biped_index);
static void biped_exit_invisible_crouched_uber_melee(long biped_index);
static bool biped_update_stun(long biped_index);
static void biped_update_choose_seat_and_state_from_physics_animation_state(long biped_index, s_character_physics_update_output_datum::e_animation_state animation_state, bool physics_state_urgent, long *seat_desired, long *state_desired, bool *state_is_urgent);
static void biped_bumped_object(long biped_index, long object_index, real_vector3d const *old_velocity);
static void biped_falling_danger(long biped_index);
static void biped_vehicle_speech(long biped_index);
static void biped_falling_damage(long biped_index);
static bool biped_update_dead(long biped_index, unit_animation_control_data *animation, s_character_physics_update_input_datum *physics_input);
static void biped_apply_rotation(long biped_index);
static void biped_update_airborne(long biped_index, unit_animation_control_data *animation);
static void biped_start_landing(long biped_index, real landing_velocity);
static void biped_update_landing(long biped_index, unit_animation_control_data *animation);
static void biped_update_slipping(long biped_index, unit_animation_control_data *animation);
static bool biped_update_jumping(long biped_index);
static void biped_try_to_make_footsteps(long biped_index);
static void biped_make_footstep(long biped_index, e_effect_type effect_type, e_contact_point contact_point_index, real scale);
static void biped_enter_dead_physics(long biped_index);
static void biped_force_airborne(long biped_index);
static c_character_physics_component::e_mode biped_get_default_movement_type(long biped_index);
static void biped_get_sentinel_animation_node_position_and_velocity(long biped_index, real_point3d *position, real_vector3d *velocity);
static void biped_calculate_melee_target_parameters(long biped_index, long biped_melee_target_index, real_vector3d const *aiming_vector, s_biped_melee_target_parameters *parameters);
static bool biped_melee_target_parameters_in_range(s_biped_melee_target_parameters const *parameters, bool is_energy_blade);

/* ---------- globals */

bool debug_objects_freeze_ragdolls = false;
bool debug_objects_disable_relaxation = false;
bool debug_biped_landing = false;
bool debug_biped_throttle = false;
bool biped_meter_display = false;
bool debug_objects_biped_autoaim_pills = false;
bool debug_objects_ground_plane = false;
bool debug_objects_movement_mode = false;
bool debug_objects_unit_pathfinding_surface = false;
bool debug_objects_physics_control_node = false;
s_status_line biped_meters[10];

static profile_section biped_update_section = { "biped_update", NONE, true };
static profile_section biped_move_section = { "biped_move", NONE, true };

static profile_section biped_find_pathfinding_location_raycast_section = { "biped_find_pathfinding_location_raycast", NONE, true };
static profile_section biped_find_pathfinding_location_section = { "biped_find_pathfinding_location", NONE, true };
static profile_section biped_exit_seat_end_section = { "biped_exit_seat_end", NONE, true };

static profile_section profile_section_biped_died = { "biped_died", NONE, true };

/* ---------- code */

void bipeds_initialize(void)
{
	status_lines_initialize(biped_meters, &biped_meter_display, NUMBEROF(biped_meters));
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
	object_set_scenario_permutation(biped_index, &scenario_biped->permutation);
}

void biped_adjust_placement(object_placement_data *data)
{
	match_assert(THIS_FILE, 370, data);
	biped_definition *biped_definition = biped_definition_get(data->definition_index);
	match_assert(THIS_FILE, 372, biped_definition);

	if (biped_definition->biped.physics.flags.test(s_character_physics_definition::_centered_at_origin_bit) &&
		!biped_definition->biped.physics.flags.test(s_character_physics_definition::_flying_bit))
	{
		point_from_line3d(&data->position, &data->up, (biped_definition->biped.physics.collision_radius), &data->position);
	}
}

bool biped_new(long biped_index, object_placement_data *data, bool *out_of_memory)
{
	biped_reset(biped_index);
	biped_verify(biped_index, "creation");

	return true;
}

void biped_delete(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.relaxation_state == _biped_relaxation_state_in_progress)
	{
		game_notify_ragdoll_destroyed();
	}
}

void biped_handle_deleted_object(long biped_index, long deleted_object_index)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.melee_target_unit_index == deleted_object_index)
	{
		biped->biped.melee_target_unit_index = NONE;
	}
}

bool biped_update(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	long parent_object_index = object_get_root_object(biped->object.parent_object_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 773, biped)->object.animation_manager);
	unit_animation_control_data animation_control_data;
	bool awake = false;

	profile_enter(biped_update_section);
	biped_verify(biped_index, "pre-update");

	if (biped->object.havok_component_index != NONE)
	{
		csmemset(&animation_control_data, 0, sizeof(animation_control_data));
		animation_control_data.mode_desired = _string_id_current;
		animation_control_data.state_desired = _string_id_idle;

		awake |= biped_update_stun(biped_index);

		if (parent_object_index != NONE)
		{
			e_object_type parent_object_type = object_get_type(parent_object_index);

			if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_melee)
			{
				biped_enter_default_physics(biped_index);
				match_assert(THIS_FILE, 800, biped->biped.physics.get_mode()!=c_character_physics_component::_mode_melee);
			}

			if (parent_object_type == _object_type_vehicle)
			{
				vehicle_datum *vehicle = vehicle_get(parent_object_index);

				biped_vehicle_speech(biped_index);

				if (!game_is_predicted())
				{
					biped_falling_damage(biped_index);
				}

				if (game_is_predicted())
				{
				}
				else if (vehicle->vehicle.upside_down_on_ground_ticks > 0)
				{
					long upside_down_evict_ticks = game_seconds_to_ticks_round(0.55f);

					if (biped->unit.parent_seat_index != NONE)
					{
						unit_datum *parent_unit = unit_get(biped->object.parent_object_index);
						unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
						unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 829, parent_unit_definition)->unit.seats, biped->unit.parent_seat_index, unit_seat);

						if (seat->turnover_time > 0.0f)
						{
							upside_down_evict_ticks = game_seconds_to_ticks_round(seat->turnover_time);
						}
					}

					if (vehicle->vehicle.upside_down_on_ground_ticks > upside_down_evict_ticks)
					{
						unit_action_submit(biped_index, _unit_action_vehicle_exit_immediate);
					}
				}

				awake = true;
			}
			else if (parent_object_type == _object_type_biped)
			{
				biped_datum *parent_biped = biped_get(parent_object_index);

				animation_control_data.state_desired = parent_biped->object.damage_flags.test(_object_dead_bit) ? _string_id_feeding : _string_id_melee_continuous;
				awake = true;
			}
		}
		else
		{
			if (biped->object.damage_flags.test(_object_dead_bit) ||
				(biped->biped.physics.get_mode() != c_character_physics_component::_mode_flying &&
				!biped_definition->biped.physics.flags.test(s_character_physics_definition::_climb_any_surface_bit)))
			{
				biped->unit.desired_facing_vector.k = 0.0f;
				if (normalize3d(&biped->unit.desired_facing_vector) == 0.0f)
				{
					biped->unit.desired_facing_vector = *global_forward3d;
				}
			}

			biped->biped.state = get_biped_state_index_from_string(animation_manager, animation_manager->get_state_name());

			if (magnitude_squared3d(&biped->unit.throttle) < 0.1f * 0.1f)
			{
				biped->unit.throttle = *global_zero_vector3d;
			}

			if (biped->biped.flags.test(_biped_airborne_bit))
			{
				if (biped->biped.airborne_ticks < CHAR_MAX)
				{
					biped->biped.airborne_ticks += 1;
				}
				awake = true;
			}
			else
			{
				biped->biped.airborne_ticks = 0;
			}

			if (biped->biped.flags.test(_biped_slipping_bit))
			{
				if (biped->biped.slipping_ticks < CHAR_MAX)
				{
					biped->biped.slipping_ticks += 1;
				}
				awake = true;
			}
			else
			{
				biped->biped.slipping_ticks = 0;
			}

			biped_verify(biped_index, "pre-turning");

			{
				s_character_physics_update_input_datum physics_input;

				awake |= biped_update_turning(biped_index, &animation_control_data);
				biped_initialize_character_physics_update_input(biped_index, &physics_input);
				biped->biped.physics.snap_facing(&biped->object.forward, &biped->object.up, &physics_input);
				biped_verify(biped_index, "post-turning");

				awake |= biped_update_moving(biped_index, &animation_control_data, &physics_input);
				biped_verify(biped_index, "post-moving");

				switch (biped->biped.physics.get_mode())
				{
				case c_character_physics_component::_mode_dead:
					awake |= biped_update_relaxation(biped_index);
					awake |= biped_update_dead(biped_index, &animation_control_data, &physics_input);
					break;

				case c_character_physics_component::_mode_ground:
					if (biped_in_airborne_state(biped_index))
					{
						biped_update_airborne(biped_index, &animation_control_data);
					}
					else if (biped->biped.landing != NONE)
					{
						biped_update_landing(biped_index, &animation_control_data);
					}
					else if (biped->biped.flags.test(_biped_slipping_bit))
					{
						biped_update_slipping(biped_index, &animation_control_data);
					}
					awake = true;
					break;
				}
			}

			biped_verify(biped_index, "post-dead/air/land/slip");
			biped_try_to_make_footsteps(biped_index);
		}

		biped_update_camera(biped_index);

		if (biped->object.damage_flags.test(_object_dead_bit) && biped->object.physics_flags.test(_object_at_rest_bit))
		{
			if (unit_animation_is_active(biped_index))
			{
				object_set_requires_motion(biped_index);
				awake = true;
			}
			else
			{
				biped->biped.flags.set(_biped_slipping_bit, false);
				biped->biped.flags.set(_biped_airborne_bit, false);
			}
		}
		else
		{
			biped->object.last_motion_time = game_time_get();
			object_set_requires_motion(biped_index);
			awake = true;
#ifndef TAG_BUILD
			simulation_action_object_update(biped_index, FLAG(_simulation_object_update_forward_and_up_bit));
#endif
		}

		biped_verify(biped_index, "post-update");

		awake |= unit_post_update(biped_index, &animation_control_data);

		profile_exit(biped_update_section);
	}

	return awake;
}

static void biped_initialize_character_physics_update_input(long biped_index, s_character_physics_update_input_datum *physics_input)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 428, biped_definition);
	c_havok_component *havok_component = havok_component_get(biped->object.havok_component_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 431, biped)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 432, biped)->object.animation_manager);
	bool const override_player_physics = animation_manager->get_state_name() == _string_id_user_animation;
	real_vector3d aiming;
	real_point3d biped_position;
	hkShape const *shape_switch_request = NULL;
	real movement_scale = 1.0f;
	real_vector3d linear_velocity;

	object_get_origin(biped_index, &biped_position);
	havok_component->get_rigid_body_linear_velocity(0, &linear_velocity);

	if (biped_definition->unit.flags.test(_unit_simple_creature_bit))
	{
		aiming = biped->object.forward;
	}
	else
	{
		unit_get_aiming_vector(biped_index, &aiming);
	}

	if (biped->biped.landing == _biped_landing_hard)
	{
		movement_scale = 0.0f;
	}
	else
	{
		if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground &&
			biped_definition->biped.physics.flags.test(s_character_physics_definition::_use_player_physics_bit) &&
			!override_player_physics)
		{
			s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);

			movement_scale *= biped_get_player_specific_scale(biped_index);
			movement_scale *= 1.0f - player_information->stun_movement_penalty * biped->unit.movement_stun;
		}

		if (biped_definition->biped.flags.test(_biped_random_speed_increase_bit) && biped->unit.aiming_speed == _unit_aiming_speed_alert)
		{
			real speed_increase = game_difficulty_get_value(_game_difficulty_infection_form_toughness) * 1.0f;

			movement_scale = 1.0f + ((unsigned long)biped_index % 137) / 137.0f * speed_increase;
		}
	}

	if (!TEST_BIT_64(biped->unit.control_flags, _unit_control_crouch_modifier_bit) && biped->unit.flags.test(_unit_crouching_bit))
	{
		shape_switch_request = character_physics_definition_get_shape(&biped_definition->biped.physics, s_character_physics_definition::_shape_type_standing);
	}

	character_physics_update_input_datum_initialize(
		biped_index,
		physics_input,
		&biped->biped.physics,
		&biped_definition->biped.physics,
		biped->object.havok_component_index,
		animation_manager,
		movement_scale,
		_havok_group_bipeds,
		biped->object.physics_flags.test(_object_connected_to_physics_bit),
		animation_manager->get_state_name() == _string_id_turn_left || animation_manager->get_state_name() == _string_id_turn_right,
		TEST_BIT_64(biped->unit.control_flags, _unit_control_exact_facing_bit),
		unit_animation->flags.test(_unit_animation_ignore_translation_bit),
		biped->object.physics_flags.test(_object_at_rest_bit),
		biped_in_airborne_state(biped_index),
		biped->biped.flags.test(_biped_slipping_bit),
		biped->biped.stun_ticks != 0,
		global_gravity_get(),
		TEST_BIT_64(biped->unit.control_flags, _unit_control_boost_bit) ? 1.0f + unit_compute_boost_fraction(biped_index) * (biped_definition->unit.boost_peak_power - 1.0f) : 1.0f,
		&biped->unit.throttle,
		&biped_position,
		&biped->object.forward,
		&biped->object.up,
		&biped->unit.desired_facing_vector,
		&aiming,
		&linear_velocity,
		shape_switch_request);

	switch (biped->biped.physics.get_mode())
	{
	case c_character_physics_component::_mode_ground:
	{
		match_assert(THIS_FILE, 518, biped_definition->biped.stun_duration>_valid_real_epsilon);

		real stun_fraction = game_ticks_to_seconds(biped->biped.stun_ticks) / biped_definition->biped.stun_duration;

		character_physics_update_input_datum_initialize_ground(
			physics_input,
			&biped->biped.physics,
			override_player_physics,
			animation_manager->get_mode_name() == _string_id_patrol,
			biped->biped.flags.test(_biped_effected_by_phantom_this_tick_bit),
			stun_fraction,
			biped->unit.crouch);
		break;
	}

	case c_character_physics_component::_mode_flying:
		character_physics_update_input_datum_initialize_flying(biped_index, physics_input, &biped->biped.physics, biped->biped.bank, biped->unit.crouch);
		break;

	case c_character_physics_component::_mode_dead:
	{
		bool const should_update_dead_physics_size_this_tick = true;

		character_physics_update_input_datum_initialize_dead(physics_input, &biped->biped.physics, should_update_dead_physics_size_this_tick, biped->biped.relaxation_state != _biped_relaxation_state_none);
		break;
	}

	case c_character_physics_component::_mode_melee:
	{
		bool has_target = false;
		real_point3d target_position = biped_position;
		real target_distance = 0.0f;
		real_vector3d target_velocity = *global_zero_vector3d;

		if (biped->biped.melee_target_unit_index != NONE)
		{
			long ultimate_parent_index = object_get_ultimate_parent(biped->biped.melee_target_unit_index);
			object_datum *ultimate_parent = object_get(ultimate_parent_index);

			if (ultimate_parent->object.havok_component_index != NONE)
			{
				real_point3d point_a;
				real_point3d point_b;

				object_get_origin(biped->biped.melee_target_unit_index, &target_position);
				object_get_velocities(ultimate_parent_index, &target_velocity, NULL);

				if (calculate_closest_points_between_havok_components(biped->object.havok_component_index, ultimate_parent->object.havok_component_index, &point_a, &point_b, &target_distance))
				{
					s_biped_melee_target_parameters parameters;

					biped_calculate_melee_target_parameters(biped_index, biped->biped.melee_target_unit_index, biped->biped.physics.get_mode_melee()->get_initial_aiming_vector(), &parameters);

					real horizontal_distance = distance2d((real_point2d *)&point_a, (real_point2d *)&point_b);
					/* always 0, the original subtracts the point from itself */
					real vertical_offset = ABS(point_b.z - point_b.z);

					target_distance = MAX(horizontal_distance, vertical_offset);
					has_target = true;
				}

				if (TEST_BIT(_object_mask_biped, object_get_type(biped->biped.melee_target_unit_index)))
				{
					biped_datum *target_biped = biped_get(biped->biped.melee_target_unit_index);

					if (target_biped->biped.physics.get_mode() == c_character_physics_component::_mode_flying)
					{
						real_point3d sight_position;
						real_point3d target_base;
						real target_height;
						real target_width;

						biped_get_sight_position(biped_index, _unit_estimate_none, NULL, NULL, NULL, &sight_position);
						biped_get_physics_pill_from_definition(biped->biped.melee_target_unit_index, &target_base, &target_height, &target_width);

						real target_pill_center = target_base.z + MAX(2.0f * target_width, target_height) * 0.5f;
						real desired_z;
						real eye_height = sight_position.z - physics_input->position.z;

						desired_z = target_pill_center - eye_height;

						target_position.z -= desired_z;
					}
				}
			}
		}

		if (!has_target && !biped->biped.physics.get_mode_melee()->has_target())
		{
			real const default_distance = 0.3f;

			biped->biped.physics.get_mode_melee()->set_maximum_distance(default_distance);
			target_distance = default_distance;
			target_velocity = *global_zero_vector3d;
			point_from_line3d(&biped_position, &aiming, default_distance, &target_position);
			has_target = true;
		}

		character_physics_update_input_datum_initialize_melee(physics_input, &biped->biped.physics, has_target, &target_position, &target_velocity, target_distance);
		break;
	}

	case c_character_physics_component::_mode_posture:
	case c_character_physics_component::_mode_climbing:
	{
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 635, biped)->object.animation_manager);
		real_point3d animation_position;
		real_vector3d desired_velocity;
		real_point3d position;

		biped_get_sentinel_animation_node_position_and_velocity(biped_index, &animation_position, &desired_velocity);
		havok_component->get_rigid_body_position(0, &position);
		character_physics_update_input_datum_initialize_sentinel(physics_input, &biped->biped.physics, animation_manager->get_currently_active_animation_id(), &position, &animation_position, &desired_velocity);
		break;
	}

	default:
		match_unreachable(THIS_FILE, 654);
		break;
	}
}

static char get_biped_state_index_from_string(c_animation_manager *manager, long state_name)
{
	char biped_state = _biped_state_unknown;

	switch (state_name)
	{
	case _string_id_airborne:
	case _string_id_airborne_dead:
	case _string_id_move_front:
	case _string_id_move_back:
	case _string_id_move_left:
	case _string_id_move_right:
		biped_state = _biped_state_moving;
		break;

	case _string_id_idle:
	case _string_id_turn_left:
	case _string_id_turn_right:
		biped_state = _biped_state_idle;
		break;
	}

	return biped_state;
}

void biped_move(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	profile_enter(biped_move_section);

	if (biped->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(biped->object.havok_component_index);
		long ultimate_parent_index = object_get_ultimate_parent(biped_index);
		object_datum *ultimate_parent = object_get(ultimate_parent_index);
		real crouch_delta = biped_calculate_crouch_delta(biped_index);

		biped_falling_danger(biped_index);

		if (!ultimate_parent->object.physics_flags.test(_object_at_rest_bit) && scenario_kill_trigger_volume_test_object(biped_index))
		{
			biped->biped.flags.set(_biped_falling_to_his_death_bit, true);

			if (!game_is_predicted())
			{
				s_game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, s_game_globals_falling_damage);
				s_damage_data damage_data;

				damage_data_new(&damage_data, falling_damage->maximum_distance_damage.index);
				damage_data.damage_reporting_info = damage_reporting_info_build(_damage_reporting_type_falling_damage, _damage_reporting_modifier_none);
				SET_BIT(damage_data.flags, _damage_kill_instantly_bit, true);
				damage_compute_damage_owner_from_object_index(biped_index, &damage_data.damage_owner);
				object_cause_damage_simple(&damage_data, biped_index);
			}
		}

		{
			real crouch_velocity_delta;

			if (biped_calculate_crouch_velocity_delta(biped_index, &crouch_velocity_delta))
			{
				real_vector3d translational_velocity;

				object_get_velocities(biped_index, &translational_velocity, NULL);
				translational_velocity.k -= crouch_velocity_delta;
				object_set_velocities(biped_index, &translational_velocity, NULL);
			}
		}

		biped->unit.crouch = PIN(biped->unit.crouch + crouch_delta, 0.0f, 1.0f);
		biped->biped.flags.set(_biped_crouch_velocity_delta_applied_bit, false);

		bool const is_jumping = biped_update_jumping(biped_index);

		if (havok_component->is_active() || is_jumping || !biped->object.physics_flags.test(_object_connected_to_physics_bit))
		{
			biped->biped.flags.set(_biped_pathfinding_ground_collision_valid_bit, false);
			object_get_origin(biped_index, &biped->biped.pathfinding_point);

			if (!biped->object.physics_flags.test(_object_at_rest_bit))
			{
				biped->biped.pathfinding_surface_index = NONE;
				biped->biped.pathfinding_sector_index = NONE;
				biped->biped.pathfinding_instanced_geometry_index = NONE;
				biped->biped.pathfinding_object_index = NONE;
				biped->biped.pathfinding_bsp_reference = NONE;
			}

			if ((biped->object.parent_object_index == NONE && biped->object.physics_flags.test(_object_connected_to_physics_bit)) ||
				(biped->biped.physics.get_mode() == c_character_physics_component::_mode_dead && biped->biped.physics.get_mode_dead()->get_localized_resting_physics_object() != NONE))
			{
				s_character_physics_move_input_datum physics_input;
				s_character_physics_move_output_datum physics_output;

				biped_initialize_character_physics_move_input(biped_index, &physics_input, is_jumping);
				biped->biped.physics.move(&physics_output, &physics_input);

				if (!biped->object.physics_flags.test(_object_at_rest_bit) &&
					physics_output.ground.ground_contact_point_index != NONE &&
					IN_RANGE(physics_output.ground.ground_contact_point_index, 0, havok_component->get_contact_point_count()))
				{
					c_havok_contact_point *contact_point = havok_component->get_contact_point(physics_output.ground.ground_contact_point_index);
					unsigned int shape_key = contact_point->get_environment_shape_key();
					bool found_surface = false;

					if (shape_key != NONE)
					{
						long index_value;
						long sub_index_value;
						long identifier_value;

						values_from_shape_key(&index_value, &sub_index_value, &identifier_value, shape_key);

						switch (identifier_value)
						{
						case c_environment_surface_shape::_identifier_key_surface:
							biped->biped.pathfinding_instanced_geometry_index = NONE;
							biped->biped.pathfinding_surface_index = index_value;
							biped->biped.pathfinding_object_index = NONE;
							biped->biped.pathfinding_bsp_reference = NONE;
							biped->biped.pathfinding_sector_index = NONE;
							found_surface = true;
							break;

						case c_environment_surface_shape::_identifier_key_virtual_poop_surface:
						{
							structure_instanced_geometry_instance *instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, index_value, structure_instanced_geometry_instance);
							structure_instanced_geometry_definition *geometry_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);
							s_collision_bsp_physics_definition *collision_bsp_physics_definition = TAG_BLOCK_GET_ELEMENT(&geometry_definition->bsp_physics, 0, s_collision_bsp_physics_definition);
							collision_bsp const *bsp = collision_bsp_physics_definition->collision_geometry_shape.m_bsp;

							if (!biped_collision_surface_is_double_sided(bsp, sub_index_value))
							{
								biped->biped.pathfinding_instanced_geometry_index = index_value;
								biped->biped.pathfinding_surface_index = sub_index_value;
								biped->biped.pathfinding_object_index = NONE;
								biped->biped.pathfinding_bsp_reference = NONE;
								biped->biped.pathfinding_sector_index = NONE;
							}
							else
							{
								biped->biped.pathfinding_instanced_geometry_index = index_value;
							}
							found_surface = true;
							break;
						}

						case c_environment_surface_shape::_identifier_key_collision_model:
						{
							long support_object_index = c_environment_surface_shape::get_object_array_index(index_value);

							if (support_object_index != NONE)
							{
								object_datum *support_object = object_get(support_object_index);

								if (support_object->object.flags.test(_object_static_pathfinding_bit))
								{
									object_definition *support_object_definition = object_definition_get(support_object->definition_index);
									s_model_definition *model_definition = model_definition_get(support_object_definition->object.model.index);
									long region_index;
									long permutation_index;

									decode_scenery_shape_sub_index(sub_index_value, &region_index, &permutation_index);

									s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model_definition->runtime_regions, region_index, s_model_region);
									s_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation);
									unsigned long bsp_reference = ((region->collision_region_index & 0xff) << 24) | ((permutation->collision_permutation_index & 0xff) << 16);
									collision_model_instance instance;

									if (collision_model_instance_new(&instance, support_object_index))
									{
										collision_bsp const *bsp = collision_model_get_bsp(&instance, bsp_reference);

										if (!biped_collision_surface_is_double_sided(bsp, contact_point->get_contact_surfce_index()))
										{
											biped->biped.pathfinding_instanced_geometry_index = NONE;
											biped->biped.pathfinding_object_index = support_object_index;
											biped->biped.pathfinding_surface_index = contact_point->get_contact_surfce_index();
											biped->biped.pathfinding_bsp_reference = bsp_reference;
											biped->biped.pathfinding_sector_index = NONE;
											found_surface = true;
										}
									}
								}
							}
							break;
						}
						}
					}

					if (!found_surface && contact_point->get_contact_point_object_index() != NONE)
					{
						object_datum *contact_object = object_get(contact_point->get_contact_point_object_index());

						if (contact_object->object.flags.test(_object_static_pathfinding_bit))
						{
							biped->biped.pathfinding_instanced_geometry_index = NONE;
							biped->biped.pathfinding_object_index = contact_point->get_contact_point_object_index();
							biped->biped.pathfinding_surface_index = NONE;
							biped->biped.pathfinding_bsp_reference = NONE;
							biped->biped.pathfinding_sector_index = NONE;
						}
					}
				}

				if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground &&
					TEST_BIT(physics_output.flags, s_character_physics_move_output_datum::_landed_bit))
				{
					real landing_velocity = biped->biped.physics.get_mode_ground()->get_landing_velocity();

					if (havok_component->is_last_velocity_clipping_active())
					{
						landing_velocity += havok_component->get_last_velocity_clipped_change_in_speed();
					}

					biped_start_landing(biped_index, landing_velocity);
				}

				if (physics_output.ground.ground_contact_point_index != NONE)
				{
					c_havok_contact_point *contact_point = havok_component->get_contact_point(physics_output.ground.ground_contact_point_index);

					biped->biped.pathfinding_ground_collision_point = *contact_point->get_position();
					biped->biped.pathfinding_ground_collision_normal = *contact_point->get_normal();
					normalize3d_with_default(&biped->biped.pathfinding_ground_collision_normal, global_up3d);
					biped->biped.flags.set(_biped_pathfinding_ground_collision_valid_bit, true);
					biped->biped.pathfinding_point = biped->biped.pathfinding_ground_collision_point;
				}

				biped_bumped_object(biped_index, physics_output.ground.bumped_object_index, havok_component->get_rigid_body_pre_simulation_linear_velocity(0));
				biped->biped.flags.set(_biped_airborne_bit, TEST_BIT(physics_output.flags, s_character_physics_move_output_datum::_no_contact_with_ground_bit));
			}
		}
	}

	biped->biped.flags.set(_biped_effected_by_phantom_this_tick_bit, false);

	profile_exit(biped_move_section);
}

static void biped_initialize_character_physics_move_input(long biped_index, s_character_physics_move_input_datum *physics_input, bool jumped)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 667, biped);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 669, biped_definition);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 671, biped)->unit.animation_storage);
	real_matrix4x3 world_matrix;
	real_vector3d aiming;

	object_get_world_matrix(biped_index, &world_matrix);

	if (biped_definition->unit.flags.test(_unit_simple_creature_bit))
	{
		aiming = world_matrix.forward;
	}
	else
	{
		unit_get_aiming_vector(biped_index, &aiming);
	}

	character_physics_move_input_datum_initialize(
		physics_input,
		&biped->biped.physics,
		&biped_definition->biped.physics,
		biped->object.havok_component_index,
		biped->object.physics_flags.test(_object_in_local_physics_bit) || biped->object.physics_flags.test(_object_was_in_local_physics_bit) ? biped->object.local_physics_space_object_index : NONE,
		biped->object.physics_flags.test(_object_at_rest_bit),
		biped_in_airborne_state(biped_index),
		unit_animation->flags.test(_unit_animation_ignore_translation_bit) && unit_animation->flags.test(_unit_animation_custom_bit),
		game_ticks_to_seconds(biped->biped.jump_recovery_timer) < 0.16f,
		jumped,
		&world_matrix.origin,
		&aiming,
		&biped->unit.throttle);

	switch (biped->biped.physics.get_mode())
	{
	case c_character_physics_component::_mode_ground:
		character_physics_move_input_datum_initialize_ground(physics_input, &biped->biped.physics);
		break;

	case c_character_physics_component::_mode_flying:
		character_physics_move_input_datum_initialize_flying(physics_input, &biped->biped.physics);
		break;

	case c_character_physics_component::_mode_dead:
		character_physics_move_input_datum_initialize_dead(physics_input, &biped->biped.physics, biped->biped.relaxation_state != _biped_relaxation_state_none);
		break;

	case c_character_physics_component::_mode_melee:
		character_physics_move_input_datum_initialize_melee(physics_input, &biped->biped.physics);
		break;

	case c_character_physics_component::_mode_posture:
	case c_character_physics_component::_mode_climbing:
	{
		c_havok_component *havok_component = havok_component_get(biped->object.havok_component_index);
		real_point3d sentinel_physics_position;

		havok_component->get_rigid_body_position(havok_component->get_object_postion_controlling_rigid_body_index(), &sentinel_physics_position);
		character_physics_move_input_datum_initialize_sentinel(physics_input, &biped->biped.physics, &sentinel_physics_position);
		break;
	}

	default:
		match_unreachable(THIS_FILE, 727);
		break;
	}
}

static real biped_calculate_crouch_delta(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 1005, biped);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 1007, biped_definition);
	real crouch_transition_velocity = biped_definition->biped.runtime_crouch_transition_velocity;
	real crouch_delta;

#ifndef TAG_BUILD
	if (biped->unit.actor_index != NONE)
	{
		actor_get_crouch_velocity(biped->unit.actor_index, &crouch_transition_velocity);
	}

#endif
	crouch_delta = game_tick_length() * crouch_transition_velocity;

	if (biped->unit.flags.test(_unit_crouching_bit))
	{
		crouch_delta = MIN(crouch_delta, 1.0f - biped->unit.crouch);
	}
	else
	{
		crouch_delta = -MIN(crouch_delta, biped->unit.crouch);
	}

	if (biped_is_running_invisible_crouched_uber_melee(biped_index))
	{
		crouch_delta = MIN(1.0f, 1.0f - biped->unit.crouch);
	}

	return crouch_delta;
}

static bool biped_calculate_crouch_velocity_delta(long biped_index, real *crouch_velocity_delta)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	real crouch_delta = biped_calculate_crouch_delta(biped_index);
	bool active_delta = false;

	if (!biped_definition->biped.physics.flags.test(s_character_physics_definition::_shape_spherical_bit) &&
		(biped_in_airborne_state(biped_index) || biped_is_running_invisible_crouched_uber_melee(biped_index)) &&
		crouch_delta != 0.0f)
	{
		*crouch_velocity_delta = game_tick_rate() * crouch_delta * (biped_definition->biped.physics.collision_height_standing - biped_definition->biped.physics.collision_height_crouching);
		active_delta = true;
	}

	return active_delta;
}

static bool biped_collision_surface_is_double_sided(collision_bsp const *bsp, long surface_index)
{
	match_assert(THIS_FILE, 1308, bsp!=NULL);

	collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);
	match_assert(THIS_FILE, 1311, surface);

	return TEST_BIT(surface->flags, _collision_surface_two_sided_bit);
}

static void biped_update_camera(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->unit.player_index == NONE)
	{
	}
	else if (unit_animation_is_running_action_overlay(biped_index))
	{
	}
	else
	{
		real_matrix4x3 *root_matrix = object_get_node_matrix(biped_index, 0);
		object_marker head_marker;
		real_vector3d aiming_vector;
		real_vector3d offset_vector;
		real_vector3d relative_offset;
		real_vector2d forward_axis;
		real_vector2d side_axis;

		if (object_get_markers_by_string_id(biped_index, _string_id_fp_body_cam, &head_marker, 1) == 0)
		{
			object_get_markers_by_string_id(biped_index, _string_id_head, &head_marker, 1);
		}

		vector_from_points3d(&root_matrix->origin, &head_marker.matrix.origin, &offset_vector);

		aiming_vector = biped->unit.aiming_vector;
		unit_clip_vector_to_aiming_screen_bounds(biped_index, &aiming_vector, false);

		biped_build_2d_camera_frame(&aiming_vector, &biped->object.up, &forward_axis, &side_axis);

		relative_offset.i = dot_product2d((real_vector2d *)&offset_vector, &forward_axis);
		relative_offset.j = dot_product2d((real_vector2d *)&offset_vector, &side_axis);
		relative_offset.k = offset_vector.k;

		if (biped->biped.first_person_camera_offset_valid)
		{
			interpolate_scalar(&biped->biped.first_person_camera_offset.i, relative_offset.i, 0.01f);
			interpolate_scalar(&biped->biped.first_person_camera_offset.j, relative_offset.j, 0.01f);
			interpolate_scalar(&biped->biped.first_person_camera_offset.k, relative_offset.k, 0.01f);
		}
		else
		{
			biped->biped.first_person_camera_offset = relative_offset;
			biped->biped.first_person_camera_offset_valid = true;
		}
	}
}

static void biped_build_2d_camera_frame(real_vector3d const *forward_vector, real_vector3d const *up_vector, real_vector2d *forward_axis, real_vector2d *side_axis)
{
	*forward_axis = *(real_vector2d *)forward_vector;

	if (normalize2d(forward_axis) == 0.0f)
	{
		*forward_axis = *(real_vector2d *)up_vector;

		if (forward_vector->k > 0.0f)
		{
			negate_vector2d(forward_axis, forward_axis);
		}

		if (normalize2d(forward_axis) == 0.0f)
		{
			*forward_axis = *global_forward2d;
		}
	}

	perpendicular2d(forward_axis, side_axis);
}

bool biped_compute_function_value(long biped_index, string_id function, real *value, bool *active)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 1470, biped);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	real magnitude = 0.0f;
	bool exists = false;

	switch (function)
	{
	case _string_id_flying_speed:
		match_assert(THIS_FILE, 1479, biped_definition);
		if (biped_definition->biped.physics.flying.flying_velocity > 0.0f)
		{
			magnitude = magnitude3d(&biped->object.translational_velocity) / biped_definition->biped.physics.flying.flying_velocity;
			exists = true;
		}
		break;

	case _string_id_stunned:
		if (biped->biped.stun_ticks > 0)
		{
			magnitude = 1.0f;
			exists = true;
		}
		break;

	case _string_id_flight:
		if (biped_get_movement_type(biped_index) == c_character_physics_component::_mode_flying)
		{
			magnitude = 1.0f;
		}
		exists = true;
		break;
	}

	if (exists)
	{
		*value = PIN(magnitude, 0.0f, 1.0f);
		*active = magnitude > 0.0f;
	}

	return exists;
}

void biped_reset(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 1514, biped);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 1516, biped_definition);

	biped->biped.flags.clear();
	biped->biped.state = _biped_state_idle;
	biped->biped.relaxation_state = _biped_relaxation_state_none;
	biped->biped.landing_recovery_counter = 0;
	biped->biped.landing_recovery_time = 0;
	biped->biped.landing = NONE;
	biped->biped.last_falling_communication_time = NONE;
	biped->biped.melee_target_unit_index = NONE;
	biped->biped.bump_object_index = NONE;
	biped->biped.bump_ticks = 0;
	biped->biped.airborne_ticks = 0;
	biped->biped.slipping_ticks = 0;
	biped->biped.stop_ticks = 0;
	biped->biped.jump_recovery_timer = CHAR_MAX;
	biped->biped.stun_ticks = 0;
	biped->biped.jump_control_ticks = 0;
	biped->unit.crouch = 0.0f;
	biped->biped.bank = 0.0f;
	biped->biped.lean = 0.0f;

	object_get_origin(biped_index, &biped->biped.pathfinding_point);
	biped_reset_pathfinding_location(biped_index);

	biped->biped.flags.set(_biped_movement_passes_through_bipeds_bit, biped_definition->biped.flags.test(_biped_passes_through_bipeds_bit));
	biped->biped.character_definition_index = NONE;
	biped->biped.physics.initialize(biped_index);

	biped_enter_default_physics(biped_index);
}

void biped_accelerate(long biped_index, real_vector3d const *acceleration)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 1563, biped);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 1565, biped_definition);

	if (!biped_definition->unit.flags.test(_unit_is_special_bit))
	{
		bool const acceleration_significant_enough_to_turn_airborne = magnitude_squared3d(acceleration) > 1.4f * 1.4f;
		bool apply_linear_acceleration = false;
		bool apply_angular_acceleration = false;
		real_vector3d linear_acceleration = *acceleration;
		real_vector3d angular_acceleration = *global_zero_vector3d;

		biped_verify(biped_index, "pre-accel");

		if (!biped->object.damage_flags.test(_object_dead_bit))
		{
			scale_vector3d(&linear_acceleration, 0.5f, &linear_acceleration);
		}

		biped->biped.flags.set(_biped_slipping_bit, true);

		if (biped->object.damage_flags.test(_object_dead_bit) ||
			biped_definition->biped.physics.flags.test(s_character_physics_definition::_climb_any_surface_bit) ||
			biped->biped.physics.get_mode() == c_character_physics_component::_mode_flying)
		{
			real_vector3d angular_acceleration_axis;

			normalize3d(cross_product3d(global_up3d, &linear_acceleration, &angular_acceleration_axis));
			scale_vector3d(
				&angular_acceleration_axis,
				_real_random(get_random_seed_address(), "biped-random-rotation", THIS_FILE, 1593) * (_pi / 2.0f) * magnitude3d(&linear_acceleration),
				&angular_acceleration);
			apply_angular_acceleration = acceleration_significant_enough_to_turn_airborne || !biped->object.damage_flags.test(_object_dead_bit);
		}

		if (acceleration_significant_enough_to_turn_airborne)
		{
			biped_force_airborne(biped_index);

			if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_dead)
			{
				biped->biped.physics.get_mode_dead()->notify_off_ground();
				biped->biped.physics.get_mode_dead()->exit_localized_resting_physics(biped_index);
				biped_exit_relaxation(biped_index, true);
			}
		}

		apply_linear_acceleration = biped->biped.physics.get_mode() != c_character_physics_component::_mode_dead || acceleration_significant_enough_to_turn_airborne;

		if (apply_linear_acceleration || apply_angular_acceleration)
		{
			real_point3d acceleration_position;

			object_get_origin(biped_index, &acceleration_position);
			object_apply_acceleration(biped_index, NONE, &acceleration_position, apply_linear_acceleration ? &linear_acceleration : NULL, apply_angular_acceleration ? &angular_acceleration : NULL);
		}

		if (biped->object.parent_object_index == NONE &&
			biped->unit.player_index == NONE &&
			!biped->biped.physics.is_sentinel_mode() &&
			biped->biped.relaxation_state == _biped_relaxation_state_none &&
			(acceleration_significant_enough_to_turn_airborne || biped->biped.physics.get_mode() != c_character_physics_component::_mode_dead) &&
			magnitude_squared3d(acceleration) > 1.4f * 1.4f)
		{
			real_vector3d new_forward = *acceleration;

			new_forward.k = 0.0f;
			if (normalize3d(&new_forward) > 0.0f)
			{
				object_set_position(biped_index, NULL, &new_forward, global_up3d, NULL);
				biped_verify(biped_index, "post-accel");
			}
		}
	}
}

void biped_dash(long biped_index, long target_unit_index, bool uber_dash)
{
	biped_datum *biped = biped_get(biped_index);

	if (target_unit_index != NONE)
	{
		if (biped->biped.physics.get_mode() != c_character_physics_component::_mode_melee)
		{
			biped->biped.flags.set(_biped_invisible_crouched_uber_melee_bit, false);
			biped->biped.uber_melee_offset_ticks = 0;

			match_assert(THIS_FILE, 1725, unit_try_and_get(target_unit_index)!=NULL);

			if (uber_dash || biped->unit.player_index == NONE || biped_can_melee_target_unit(biped_index, target_unit_index))
			{
				biped->biped.melee_target_unit_index = target_unit_index;
				biped->biped.physics.set_mode(c_character_physics_component::_mode_melee);
				biped->biped.physics.get_mode_melee()->set_uber_dash(uber_dash);
				biped->biped.physics.get_mode_melee()->set_initial_aiming_vector(&biped->unit.aiming_vector);

				if (uber_dash && !biped->unit.flags.test(_unit_crouching_bit))
				{
					biped->biped.flags.set(_biped_invisible_crouched_uber_melee_bit, true);
				}
			}
			else
			{
				biped->biped.melee_target_unit_index = NONE;
			}
		}
	}
	else
	{
		biped->biped.melee_target_unit_index = NONE;
	}
}

static bool biped_can_melee_target_unit(long biped_index, long target_unit_index)
{
	bool can_melee_target = true;

	if (TEST_BIT(_object_mask_biped, object_get_type(target_unit_index)))
	{
		biped_datum *target_biped = biped_get(target_unit_index);
		match_assert(THIS_FILE, 1652, target_biped);
		biped_definition *target_biped_definition = biped_definition_get(target_biped->definition_index);
		match_assert(THIS_FILE, 1654, target_biped_definition);
		long ray_cast_iterations;
		real_point3d sight_position;
		real_point3d starting_point;
		real height;

		if (target_biped_definition->biped.physics.flags.test(s_character_physics_definition::_centered_at_origin_bit))
		{
			real radius;

			object_get_bounding_sphere(target_unit_index, &starting_point, &radius);
			ray_cast_iterations = 1;
			height = 0.0f;
		}
		else
		{
			real width;

			biped_get_physics_pill_from_definition(target_unit_index, &starting_point, &height, &width);
			height += target_biped_definition->biped.physics.collision_radius;
			starting_point.z -= target_biped_definition->biped.physics.collision_radius * 0.5f;
			ray_cast_iterations = 3;
		}

		biped_get_sight_position(biped_index, _unit_estimate_none, NULL, NULL, NULL, &sight_position);

		can_melee_target = false;
		for (long iteration_index = 0; iteration_index < ray_cast_iterations; iteration_index++)
		{
			collision_result result;
			real_vector3d collision_vector;

			vector_from_points3d(&sight_position, &starting_point, &collision_vector);

#ifndef TAG_BUILD
			if (!collision_test_vector(_collision_test_pathfinding_flags, &sight_position, &collision_vector, biped_index, target_unit_index, &result))
			{
				can_melee_target = true;
				break;
			}

#endif
			if (ray_cast_iterations > 1)
			{
				starting_point.z += height / (ray_cast_iterations - 1);
			}
		}
	}

	return can_melee_target;
}

long biped_dash_time_to_target(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	long time_to_target = NONE;

	if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_melee)
	{
		time_to_target = biped->biped.physics.get_mode_melee()->get_time_to_target();
		match_assert(THIS_FILE, 1767, time_to_target>=0);
	}

	return time_to_target;
}

void biped_effected_by_shape_phantom_this_tick(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	biped->biped.flags.set(_biped_effected_by_phantom_this_tick_bit, true);
}

void biped_get_sight_position(long biped_index, short estimate_mode, real_point3d const *estimated_body_position, real_vector3d const *desired_facing_vector, real_vector3d const *desired_gun_offset, real_point3d *sight_position)
{
	match_assert(THIS_FILE, 1791, (estimate_mode == _unit_estimate_none) || (estimated_body_position != NULL));
	match_assert(THIS_FILE, 1792, (estimate_mode != _unit_estimate_gun_position) || (desired_facing_vector != NULL));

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

		match_assert(THIS_FILE, 1807, desired_facing_vector && desired_gun_offset);

		desired_left_vector.i = -desired_facing_vector->j;
		desired_left_vector.j = desired_facing_vector->i;
		desired_left_vector.k = 0.0f;

		point_from_line3d(sight_position, desired_facing_vector, desired_gun_offset->i, sight_position);
		point_from_line3d(sight_position, &desired_left_vector, (desired_gun_offset->j), sight_position);
		sight_position->z += desired_gun_offset->k;
	}
	else
	{
		biped_datum *biped = biped_get(biped_index);
		match_assert(THIS_FILE, 1820, biped);
		struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
		match_assert(THIS_FILE, 1822, biped_definition);
		real crouch_diff;

		switch (estimate_mode)
		{
		case _unit_estimate_head_standing:
			crouch_diff = 0.0f;
			break;
		case _unit_estimate_head_crouching:
			crouch_diff = 1.0f;
			break;
		default:
			if (biped_is_running_invisible_crouched_uber_melee(biped_index))
			{
				crouch_diff = 0.0f;
			}
			else
			{
				crouch_diff = biped->unit.crouch;
			}
			break;
		}

		sight_position->z += (crouch_diff * biped_definition->biped.crouching_camera_height + (1.0f - crouch_diff) * biped_definition->biped.standing_camera_height) * biped->object.scale;

		{
			collision_result collision;
			real_point3d desired_position;
			real_vector3d camera_forward;
			real_vector3d camera_up;
			real_vector3d desired_unit_vector;

			desired_position = *sight_position;
			camera_forward = biped->unit.aiming_vector;

			collision_log_begin_user(THIS_FILE, 1863, _collision_user_bipeds);

			generate_up_vector3d(&camera_forward, &camera_up);
			biped_offset_first_person_camera(biped_index, &desired_position, &camera_forward, &camera_up);

			vector_from_points3d(sight_position, &desired_position, &desired_unit_vector);
			if (normalize3d(&desired_unit_vector) > 0.0f)
			{
				real_point3d far_position;
				real_vector3d far_offset_vector;

				scale_vector3d(&desired_unit_vector, -5.0f * k_biped_first_person_camera_surface_offset, &far_offset_vector);

				if (collision_test_vector(_collision_test_for_biped_sight_position_offset_flags, sight_position, &far_offset_vector, NONE, NONE, &collision))
				{
					point_from_line3d(sight_position, &far_offset_vector, 0.9f * collision.t, &far_position);
				}
				else
				{
					far_position = collision.point;
				}

				if (collision_test_vector(_collision_test_for_biped_sight_position_offset_flags, &far_position, &desired_unit_vector, NONE, NONE, &collision))
				{
					real distance_to_surface;
					real distance_to_desired_position;

					{
						real_vector3d vector_to_surface;
						real_vector3d vector_to_desired_position;

						vector_from_points3d(&far_position, &collision.point, &vector_to_surface);
						vector_from_points3d(&far_position, &desired_position, &vector_to_desired_position);

						distance_to_surface = dot_product3d(&vector_to_surface, &desired_unit_vector);
						distance_to_desired_position = dot_product3d(&vector_to_desired_position, &desired_unit_vector);
					}

					if (distance_to_surface < distance_to_desired_position + k_biped_first_person_camera_surface_offset)
					{
						point_from_line3d(&collision.point, &desired_unit_vector, -k_biped_first_person_camera_surface_offset, sight_position);
					}
					else
					{
						*sight_position = desired_position;
					}
				}
				else
				{
					*sight_position = desired_position;
				}
			}

			collision_log_end_user(THIS_FILE, 1930);
		}
	}
}

static void biped_offset_first_person_camera(long biped_index, real_point3d *camera_position, real_vector3d const *camera_forward, real_vector3d const *camera_up)
{
	biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	real look_down_angle;
	real look_down_amount = 0.0f;

	match_assert(THIS_FILE, 1988, camera_position);
	match_assert(THIS_FILE, 1989, camera_forward);
	match_assert(THIS_FILE, 1990, camera_up);
	match_assert_valid_real_point3d(THIS_FILE, 1991, camera_position);
	valid_real_vector3d_axes2(camera_forward, camera_up);

	if (biped_definition->biped.fp_camera_interpolation_start_angle < biped_definition->biped.fp_camera_interpolation_end_angle)
	{
		real angle_range = biped_definition->biped.fp_camera_interpolation_end_angle - biped_definition->biped.fp_camera_interpolation_start_angle;

		if (camera_forward->k <= -1.0f)
		{
			look_down_angle = _pi / 2.0f;
		}
		else if (camera_forward->k < 0.0f)
		{
			look_down_angle = _pi / 2.0f - acosf(-camera_forward->k);
		}
		else
		{
			look_down_angle = 0.0f;
		}

		match_assert(THIS_FILE, 2012, angle_range>0.0f);

		look_down_amount = (look_down_angle - biped_definition->biped.fp_camera_interpolation_start_angle) / angle_range;
		look_down_amount = PIN(look_down_amount, 0.0f, 1.0f);
		look_down_amount = transition_function_evaluate(_transition_function_cosine, look_down_amount);
	}

	if (look_down_amount > 0.0f && biped->biped.first_person_camera_offset_valid)
	{
		real_vector2d forward_axis;
		real_vector2d side_axis;
		real_vector3d current_relative_offset;
		real_vector3d ideal_relative_offset;
		real_vector3d relative_adjustment;

		biped_build_2d_camera_frame(camera_forward, camera_up, &forward_axis, &side_axis);

		{
			real_matrix4x3 *root_matrix = object_get_node_matrix(biped_index, 0);
			real_vector3d camera_marker_offset;

			vector_from_points3d(&root_matrix->position, camera_position, &camera_marker_offset);
			current_relative_offset.i = dot_product2d((real_vector2d *)&camera_marker_offset, &forward_axis);
			current_relative_offset.j = dot_product2d((real_vector2d *)&camera_marker_offset, &side_axis);
			current_relative_offset.k = camera_marker_offset.k;
		}

		ideal_relative_offset = biped->biped.first_person_camera_offset;
		ideal_relative_offset.i = MAX(ideal_relative_offset.i, biped_definition->biped.fp_camera_exclusion_distance);

		subtract_vectors3d(&ideal_relative_offset, &current_relative_offset, &relative_adjustment);
		relative_adjustment.i *= biped_definition->biped.fp_camera_forward_move_amount * look_down_amount;
		relative_adjustment.j *= biped_definition->biped.fp_camera_side_move_amount * look_down_amount;
		relative_adjustment.k *= biped_definition->biped.fp_camera_vertical_move_amount * look_down_amount;

		point_from_line2d((real_point2d *)camera_position, &forward_axis, relative_adjustment.i, (real_point2d *)camera_position);
		point_from_line2d((real_point2d *)camera_position, &side_axis, relative_adjustment.j, (real_point2d *)camera_position);
		camera_position->z += relative_adjustment.k;
	}

	match_assert_valid_real_point3d(THIS_FILE, 2086, camera_position);
	valid_real_vector3d_axes2(camera_forward, camera_up);
}

static void biped_get_physics_pill_from_definition(long biped_index, real_point3d *base, real *height, real *width)
{
	biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 2101, biped_definition);

	object_get_origin(biped_index, base);

	if (!biped_definition->biped.physics.flags.test(s_character_physics_definition::_centered_at_origin_bit))
	{
		base->z += biped_definition->biped.physics.collision_radius;
	}

	if (biped_definition->biped.physics.flags.test(s_character_physics_definition::_shape_spherical_bit))
	{
		*height = 0.0f;
	}
	else
	{
		*height = (biped_definition->biped.physics.collision_height_crouching - biped_definition->biped.physics.collision_height_standing) * biped->unit.crouch
			+ biped_definition->biped.physics.collision_height_standing
			- 2.0f * biped_definition->biped.physics.collision_radius;
	}

	*width = biped_definition->biped.physics.collision_radius;
}

void biped_get_physics_pill(long biped_index, real_point3d *base, real *height, real *width)
{
	biped_get_physics_pill_from_definition(biped_index, base, height, width);
}

void biped_get_autoaim_pill(long biped_index, real_point3d *base, real_vector3d *height, real *width)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 2139, biped);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 2141, biped_definition);

	if (biped_definition->biped.runtime_pelvis_node_index != NONE && biped_definition->biped.runtime_head_node_index != NONE)
	{
		real_matrix4x3 *pelvis = object_get_node_matrix(biped_index, biped_definition->biped.runtime_pelvis_node_index);
		real_matrix4x3 *head = object_get_node_matrix(biped_index, biped_definition->biped.runtime_head_node_index);

		if (biped_definition->biped.physics.flags.test(s_character_physics_definition::_shape_spherical_bit))
		{
			midpoint3d(&pelvis->position, &head->position, base);
			*height = *global_zero_vector3d;
		}
		else
		{
			*base = pelvis->position;
			vector_from_points3d(&pelvis->position, &head->position, height);
		}

		*width = biped_definition->biped.autoaim_width;
	}
	else
	{
		real height_scalar;
		real unused_width_scalar;

		biped_get_physics_pill(biped_index, base, &height_scalar, &unused_width_scalar);
		base->z += 0.5f * height_scalar;
		scale_vector3d(global_up3d, height_scalar * 0.5f, height);
		*width = biped_definition->biped.autoaim_width;
	}
}

bool biped_fix_position(long biped_index, long line_of_site_object_index, real_point3d const *new_position, real_point3d *final_position, real minimum_xy_radius, real max_radius_fudge_factor, bool fix_below_new_position, bool use_radius_as_multiplier)
{
	if (use_radius_as_multiplier)
	{
		real width;
		real height;
		real_point3d dummy;

		biped_get_physics_pill(biped_index, &dummy, &height, &width);
		max_radius_fudge_factor *= width;
	}

	return unit_fix_position(biped_index, line_of_site_object_index, new_position, final_position, minimum_xy_radius, max_radius_fudge_factor, fix_below_new_position);
}

void biped_render_pathfinding_surface(long biped_index, long pathfinding_surface_index, long pathfinding_instanced_geometry_index, long pathfinding_object_index, unsigned long pathfinding_bsp_reference)
{
	real_matrix4x3 transform = *global_identity4x3;
	collision_bsp const *bsp = NULL;

	if (pathfinding_instanced_geometry_index == NONE && pathfinding_object_index == NONE && pathfinding_surface_index != NONE)
	{
		bsp = global_collision_bsp_get();
	}
	else if (pathfinding_instanced_geometry_index != NONE && pathfinding_surface_index != NONE)
	{
		structure_instanced_geometry_instance *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, pathfinding_instanced_geometry_index, structure_instanced_geometry_instance);
		match_assert(THIS_FILE, 2228, instanced_geometry_instance);
		structure_instanced_geometry_definition *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);
		s_collision_bsp_physics_definition *collision_bsp_physics_definition = TAG_BLOCK_GET_ELEMENT(&instanced_geometry_definition->bsp_physics, 0, s_collision_bsp_physics_definition);
		match_assert(THIS_FILE, 2232, collision_bsp_physics_definition);

		bsp = collision_bsp_physics_definition->collision_geometry_shape.m_bsp;
		transform = instanced_geometry_instance->world_transform;
	}
	else if (pathfinding_bsp_reference != NONE && pathfinding_object_index != NONE && object_try_and_get(pathfinding_object_index))
	{
		collision_model_instance instance;

		if (collision_model_instance_new(&instance, pathfinding_object_index))
		{
			long node_index = collision_model_get_bsp_node_index(&instance, pathfinding_bsp_reference);

			bsp = collision_model_get_bsp(&instance, pathfinding_bsp_reference);
			transform = *object_get_node_matrix(pathfinding_object_index, node_index);
		}
	}

	if (bsp)
	{
		collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, pathfinding_surface_index, collision_surface);
		real_point3d points[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
		long point_count = 0;
		match_assert(THIS_FILE, 2256, surface);
		long first_edge_index = surface->first_edge_index;
		long edge_index = first_edge_index;

		do
		{
			collision_edge *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge);
			match_assert(THIS_FILE, 2263, edge);
			bool edge_reversed = edge->surface_indices[1] == pathfinding_surface_index;
			real_point3d const *p = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[edge_reversed], collision_vertex)->point;
			real_point3d q;

			p = matrix4x3_transform_point(&transform, p, &q);

			match_assert(THIS_FILE, 2270, point_count<MAXIMUM_VERTICES_PER_COLLISION_SURFACE);
			set_real_point3d(&points[point_count], p->x, p->y, p->z);
			point_count++;

			edge_index = edge->edge_indices[edge_reversed];
		}
		while (edge_index != first_edge_index);

		match_assert(THIS_FILE, 2278, point_count >= k_vertices_per_triangle_count);

		for (long point_index = 0; point_index < point_count; point_index++)
		{
			render_debug_line(true, &points[point_index], &points[(point_index + 1) % point_count], global_real_argb_green);
		}
	}
}

void biped_render_debug(long biped_index)
{
	if (debug_objects_physics_control_node)
	{
		real_point3d position;
		real_point3d destination;
		real_vector3d velocity;
		real dt = game_tick_length();

		biped_get_sentinel_animation_node_position_and_velocity(biped_index, &position, &velocity);

		destination.x = position.x + dt * velocity.i;
		destination.y = position.y + dt * velocity.j;
		destination.z = position.z + dt * velocity.k;

		render_debug_sphere(true, &position, 0.1f, global_real_argb_red);
		render_debug_line(true, &position, &destination, global_real_argb_white);
	}

	if (debug_objects_biped_autoaim_pills)
	{
		real_point3d base;
		real width;
		real_vector3d height_vector;

		biped_get_autoaim_pill(biped_index, &base, &height_vector, &width);

		if (magnitude_squared3d(&height_vector) > 0.0f)
		{
			render_debug_pill(true, &base, &height_vector, width, global_real_argb_red);
		}
		else
		{
			render_debug_sphere(true, &base, width, global_real_argb_red);
		}
	}

	if (debug_objects_ground_plane)
	{
		biped_datum *biped = biped_get(biped_index);

		if (biped->object.parent_object_index == NONE &&
			!biped->biped.flags.test(_biped_airborne_bit) &&
			biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground &&
			!biped_in_airborne_state(biped_index))
		{
			real_point3d position;
			real height;
			real width;

			biped_get_physics_pill(biped_index, &position, &height, &width);
			point_from_line3d(&position, biped->biped.physics.get_mode_ground()->get_ground_plane(), -width, &position);

			render_debug_circle(true, &position, biped->biped.physics.get_mode_ground()->get_ground_plane(), 0.3f, global_real_argb_darkgreen);
			render_debug_circle(true, &position, biped->biped.physics.get_mode_ground()->get_ground_plane(), 0.325f, global_real_argb_darkgreen);
		}
	}

	if (debug_objects_movement_mode)
	{
		real_point3d base;
		real width;
		real_vector3d height_vector;
		biped_datum *biped = biped_get(biped_index);
		char const *movement_mode = NULL;

		biped_get_autoaim_pill(biped_index, &base, &height_vector, &width);
		point_from_line3d(&base, &height_vector, 1.0f, &base);

		switch (biped->biped.physics.get_mode())
		{
		case c_character_physics_component::_mode_ground:
			movement_mode = "ground";
			break;
		case c_character_physics_component::_mode_flying:
			movement_mode = "flying";
			break;
		case c_character_physics_component::_mode_dead:
			movement_mode = "dead";
			break;
		case c_character_physics_component::_mode_posture:
			movement_mode = "posture";
			break;
		case c_character_physics_component::_mode_climbing:
			movement_mode = "climbing";
			break;
		case c_character_physics_component::_mode_melee:
			movement_mode = "melee";
			break;
		default:
			match_unreachable(THIS_FILE, 2385);
			break;
		}

		render_debug_string_at_point(&base, movement_mode, global_real_argb_blue);
	}

	if (debug_biped_landing)
	{
		real_point3d base;
		real width;
		real_vector3d height_vector;
		biped_datum *biped = biped_get(biped_index);

		biped_get_autoaim_pill(biped_index, &base, &height_vector, &width);
		point_from_line3d(&base, &height_vector, 1.0f, &base);

		if (biped->biped.landing != NONE)
		{
			char temp[255];

			csnzprintf(temp, sizeof(temp), "{%03i, %03i}", biped->biped.landing_recovery_counter, biped->biped.landing_recovery_time);
			render_debug_string_at_point(&base, temp, global_real_argb_blue);
		}
	}

	if (debug_biped_throttle)
	{
		real_point3d base;
		real width;
		real_vector3d height_vector;
		biped_datum *biped = biped_get(biped_index);
		char temp[255];

		biped_get_autoaim_pill(biped_index, &base, &height_vector, &width);
		point_from_line3d(&base, &height_vector, 1.0f, &base);

		csnzprintf(temp, sizeof(temp), "{%.03f, %.03f, %.03f}", biped->unit.throttle.i, biped->unit.throttle.j, biped->unit.throttle.k);
		render_debug_string_at_point(&base, temp, global_real_argb_yellow);
	}

	if (debug_objects_unit_pathfinding_surface)
	{
		biped_datum *biped = biped_get(biped_index);

		if (biped->biped.pathfinding_surface_index == NONE || biped_has_doubled_sided_structure_surface_cached(biped_index))
		{
			long pathfinding_surface_index;
			long pathfinding_instanced_geometry_index;
			long pathfinding_object_index;
			unsigned long pathfinding_bsp_reference;
			real_point3d point;

			biped_approximate_surface_index(biped_index, biped->biped.pathfinding_object_index, biped->biped.pathfinding_instanced_geometry_index, &point, &pathfinding_surface_index, &pathfinding_instanced_geometry_index, &pathfinding_object_index, &pathfinding_bsp_reference);
			biped_render_pathfinding_surface(biped_index, pathfinding_surface_index, pathfinding_instanced_geometry_index, pathfinding_object_index, pathfinding_bsp_reference);
		}
		else
		{
			biped_render_pathfinding_surface(biped_index, biped->biped.pathfinding_surface_index, biped->biped.pathfinding_instanced_geometry_index, biped->biped.pathfinding_object_index, biped->biped.pathfinding_bsp_reference);
		}
	}
}

static bool biped_has_doubled_sided_structure_surface_cached(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	bool doubled_sided = false;

	if (biped->biped.pathfinding_instanced_geometry_index == NONE && biped->biped.pathfinding_surface_index != NONE && biped->biped.pathfinding_object_index == NONE)
	{
		doubled_sided = biped_collision_surface_is_double_sided(global_collision_bsp_get(), biped->biped.pathfinding_surface_index);
	}

	return doubled_sided;
}

static real biped_get_player_specific_scale(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	real scale = 1.0f;

	if (biped->unit.player_index != NONE)
	{
		s_game_globals_player_control *player_control = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, s_game_globals_player_control);
		player_datum *player = player_get(biped->unit.player_index);
		real sprint_amount = 0.0f;
		match_assert(THIS_FILE, 2574, player_control);
		long ticks_to_start = game_seconds_to_ticks_round(player_control->sprint_seconds_to_start);
		long ticks_to_full_speed = game_seconds_to_ticks_round(player_control->sprint_seconds_to_full_speed);
		real sprint_decay_rate = player_control->sprint_decay_rate;
		real sprint_decay = player->sprint_decay_timer * sprint_decay_rate;
		long adjusted_ticks = player->sprint_timer - real_to_long_round(sprint_decay);

		scale = player->multiplayer.speed_multiplier;

		if (adjusted_ticks > ticks_to_start)
		{
			long sprinting_ticks = adjusted_ticks - ticks_to_start;
			real sprinting_t = (real)sprinting_ticks / (ticks_to_full_speed - 1);

			sprinting_t = PIN(sprinting_t, 0.0f, 1.0f);
			sprint_amount = transition_function_evaluate(_transition_function_early, sprinting_t);
		}

		if (sprint_amount > 0.0f)
		{
			biped->biped.flags.set(_biped_sprinting_bit, true);
		}

		scale += (player_control->sprint_full_speed_multiplier - 1.0f) * sprint_amount;
	}

	return scale;
}

static bool biped_approximate_surface_index(long biped_index, long only_against_this_object_index, long only_against_this_instanced_geometry_index, real_point3d *surface_point, long *surface_index, long *instanced_geometry_index, long *object_index, unsigned long *bsp_reference)
{
	biped_datum *biped = biped_get(biped_index);
	real_vector3d direction;
	bool ground_direction_valid = false;
	bool success = false;
	real_point3d ground_point = biped->biped.pathfinding_point;

#ifndef TAG_BUILD
	if (biped->unit.actor_index != NONE && actor_get_movement_ground_direction(biped->unit.actor_index, &ground_point, &direction))
	{
		ground_direction_valid = true;
	}

#endif
	if (!ground_direction_valid)
	{
		if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_climbing)
		{
			scale_vector3d(&biped->object.forward, -1.0f, &direction);
		}
		else
		{
			if (biped->biped.flags.test(_biped_pathfinding_ground_collision_valid_bit))
			{
				scale_vector3d(&biped->biped.pathfinding_ground_collision_normal, -1.0f, &direction);
				ground_point = biped->biped.pathfinding_ground_collision_point;
			}
			else
			{
				direction = *global_down3d;
			}

			point_from_line3d(&ground_point, global_up3d, 0.05f, &ground_point);
		}
	}

	collision_log_begin_user(THIS_FILE, 2652, _collision_user_ai_path);

	success = biped_find_surface(biped_index, only_against_this_object_index, only_against_this_instanced_geometry_index, 2.0f, &ground_point, &direction, surface_point, NULL, surface_index, instanced_geometry_index, object_index, bsp_reference);

	collision_log_end_user(THIS_FILE, 2666);

	if (!success)
	{
		*surface_index = NONE;
		*object_index = NONE;
		*bsp_reference = NONE;
		*instanced_geometry_index = NONE;
	}

	return success;
}

static bool biped_find_surface(long biped_index, long only_against_this_object_index, long only_against_this_instanced_geometry_index, real ground_distance, real_point3d const *ground_point, real_vector3d const *ground_direction, real_point3d *surface_point, real_vector3d *surface_normal, long *surface_index, long *instanced_geometry_index, long *object_index, unsigned long *bsp_reference)
{
	real_point3d collision_origin;
	real_vector3d collision_vector;

	if (ground_point)
	{
		collision_origin = *ground_point;
	}
	else
	{
		object_get_origin(biped_index, &collision_origin);
	}

	point_from_line3d(&collision_origin, ground_direction, -0.4f, &collision_origin);
	scale_vector3d(ground_direction, ground_distance, &collision_vector);

	collision_result result;
	/* the pathfinding tests are gone from the tools */
	bool success = false;

#ifndef TAG_BUILD
	if (only_against_this_instanced_geometry_index != NONE &&
		instanced_geometry_test_vector(only_against_this_instanced_geometry_index, _collision_test_pathfinding_flags, &collision_origin, &collision_vector, &result))
	{
		success = true;
	}
	else if (only_against_this_object_index != NONE &&
		object_test_vector(only_against_this_object_index, _collision_test_pathfinding_flags, &collision_origin, &collision_vector, NONE, NONE, &result))
	{
		success = true;
	}
	else if (biped_has_doubled_sided_structure_surface_cached(biped_index))
	{
		success = collision_test_vector(_collision_test_pathfinding_structure_only_flags, &collision_origin, &collision_vector, NONE, NONE, &result);
	}
	else
	{
		success = collision_test_vector(_collision_test_pathfinding_flags, &collision_origin, &collision_vector, NONE, NONE, &result);
	}

#endif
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

		if (instanced_geometry_index)
		{
			*instanced_geometry_index = result.instanced_geometry_instance_index;
		}
	}

	return success;
}

static void biped_reset_pathfinding_location(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	biped->biped.pathfinding_surface_index = NONE;
	biped->biped.pathfinding_sector_index = NONE;
	biped->biped.pathfinding_instanced_geometry_index = NONE;
	biped->biped.pathfinding_object_index = NONE;
	biped->biped.pathfinding_bsp_reference = NONE;
	biped->biped.last_pathfinding_attempt_time = NONE;
}

void biped_find_pathfinding_location(long biped_index, long *surface_index, long *sector_index, real_point3d *pathfinding_point, long *pathfinding_object_index_ref, unsigned long *pathfinding_bsp_reference)
{
	profile_enter(biped_find_pathfinding_location_section);

	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_flying)
	{
		biped->biped.pathfinding_surface_index = NONE;
		biped->biped.pathfinding_sector_index = NONE;
		biped->biped.pathfinding_instanced_geometry_index = NONE;
		biped->biped.pathfinding_object_index = NONE;
		biped->biped.pathfinding_bsp_reference = NONE;
		object_get_origin(biped_index, pathfinding_point);
	}
	else
	{
		if (biped->biped.pathfinding_surface_index == NONE || biped_has_doubled_sided_structure_surface_cached(biped_index))
		{
			long current_time = game_time_get();

			if (current_time > biped->biped.last_pathfinding_attempt_time)
			{
				long pathfinding_object_index;
				long pathfinding_instanced_geometry_index;
				real_point3d found_point = biped->biped.pathfinding_point;

				biped->biped.last_pathfinding_attempt_time = current_time;

				if (biped->biped.pathfinding_object_index != NONE && !object_try_and_get(biped->biped.pathfinding_object_index))
				{
					biped->biped.pathfinding_object_index = NONE;
				}

				pathfinding_object_index = biped->biped.pathfinding_object_index;
				pathfinding_instanced_geometry_index = biped->biped.pathfinding_instanced_geometry_index;

				profile_enter(biped_find_pathfinding_location_raycast_section);
				biped_approximate_surface_index(biped_index, pathfinding_object_index, pathfinding_instanced_geometry_index, &found_point,
					&biped->biped.pathfinding_surface_index,
					&biped->biped.pathfinding_instanced_geometry_index,
					&biped->biped.pathfinding_object_index,
					&biped->biped.pathfinding_bsp_reference);
				profile_exit(biped_find_pathfinding_location_raycast_section);

				biped->biped.pathfinding_sector_index = NONE;

				if (biped->biped.pathfinding_surface_index != NONE)
				{
					match_assert(THIS_FILE, 2787, biped_verify_surface_reference( biped->biped.pathfinding_surface_index, biped->biped.pathfinding_object_index, biped->biped.pathfinding_bsp_reference));
					biped->biped.pathfinding_point = found_point;
				}
			}
		}
		else if (!biped_verify_surface_reference(biped->biped.pathfinding_surface_index, biped->biped.pathfinding_object_index, biped->biped.pathfinding_bsp_reference))
		{
			error(_error_silent, "AI WARNING: Biped had invalid pathfinding references");
			biped_reset_pathfinding_location(biped_index);
		}

		if (biped->biped.pathfinding_sector_index == NONE)
		{
			if (biped->biped.pathfinding_surface_index != NONE)
			{
				/* the sector is not looked up in the tools */
#ifndef TAG_BUILD
				biped->biped.pathfinding_sector_index = collision_surface_get_sector(
					biped->biped.pathfinding_surface_index,
					biped->biped.pathfinding_instanced_geometry_index,
					biped->biped.pathfinding_object_index,
					biped->biped.pathfinding_bsp_reference,
					&biped->biped.pathfinding_point);
#endif
			}
			else
			{
				biped->biped.pathfinding_sector_index = NONE;
			}
		}
	}

	match_assert(THIS_FILE, 2825, pathfinding_point);
	if (pathfinding_point)
	{
		*pathfinding_point = biped->biped.pathfinding_point;
	}

	if (surface_index)
	{
		*surface_index = biped->biped.pathfinding_surface_index;
	}

	if (pathfinding_object_index_ref)
	{
		*pathfinding_object_index_ref = biped->biped.pathfinding_object_index;
	}

	if (pathfinding_bsp_reference)
	{
		*pathfinding_bsp_reference = biped->biped.pathfinding_bsp_reference;
	}

	if (sector_index)
	{
		*sector_index = biped->biped.pathfinding_sector_index;
	}

	profile_exit(biped_find_pathfinding_location_section);
}

static bool biped_verify_surface_reference(long surface_index, long object_index, long bsp_reference)
{
	if (surface_index == NONE)
	{
		return false;
	}
	else if (object_index == NONE)
	{
		return true;
	}
	else
	{
		return object_try_and_get(object_index) != NULL;
	}
}

void biped_fix_transform(long biped_index, real_point3d *position, real_vector3d *forward, real_vector3d *up)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 2842, biped);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 2844, biped_definition);

	match_assert(THIS_FILE, 2847, (forward==NULL&&up==NULL) || (forward && up && valid_real_vector3d_axes2(forward, up)));

	if (biped->object.parent_object_index != NONE || biped_definition->biped.physics.flags.test(s_character_physics_definition::_climb_any_surface_bit))
	{
		/* attached bipeds and those that climb any surface keep the transform they are given */
	}
	else if (biped->biped.physics.get_mode() != c_character_physics_component::_mode_dead)
	{
		if (up && up->k != global_up3d->k)
		{
			*up = *global_up3d;
		}

		if (forward && forward->k != 0.0f)
		{
			forward->k = 0.0f;
			if (normalize3d(forward) == 0.0f)
			{
				*forward = *global_forward3d;
			}
		}
	}

	match_assert(THIS_FILE, 2876, (forward==NULL&&up==NULL) || valid_real_vector3d_axes2(forward, up));
}

void biped_exit_seat_end(long biped_index, long old_vehicle_index)
{
	profile_enter(biped_exit_seat_end_section);

	biped_datum *biped = biped_get(biped_index);
	bool fixed = false;

	{
		long root_object_index = object_get_root_object(old_vehicle_index);

		if (root_object_index != NONE && TEST_BIT(_object_mask_vehicle, object_get_type(root_object_index)))
		{
			old_vehicle_index = root_object_index;
		}
	}

	biped->object.forward.k = 0.0f;
	if (normalize3d(&biped->object.forward) == 0.0f)
	{
		biped->object.forward = *global_forward3d;
	}
	biped->object.up = *global_up3d;

	biped_force_airborne(biped_index);

	/* the first attempt keeps the vehicle in sight, the second one does not */
	for (long attempt = old_vehicle_index == NONE; !fixed && attempt < 2; attempt++)
	{
		long line_of_site_object_index = attempt == 0 ? old_vehicle_index : NONE;

		fixed = biped_fix_position(biped_index, line_of_site_object_index, NULL, NULL, 0.0f, 2.0f, true, true);
		if (!fixed)
		{
			real_point3d new_position_please_dear_god_work;
			real radius;

			object_get_bounding_sphere(old_vehicle_index, &new_position_please_dear_god_work, &radius);
			fixed = biped_fix_position(biped_index, line_of_site_object_index, &new_position_please_dear_god_work, NULL, 0.0f, radius, true, false);
			if (!fixed)
			{
				error(_error_silent, "couldn't teleport the biped out far enough from the vehicle...");
			}
		}
	}

	profile_exit(biped_exit_seat_end_section);
}

static void biped_verify(long biped_index, char const *description)
{
#ifdef DEBUG
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.landing == NONE)
	{
		match_assert(THIS_FILE, 2948, biped->biped.landing_recovery_counter==0);
		match_assert(THIS_FILE, 2949, biped->biped.landing_recovery_time==0);
	}
	else
	{
		match_assert(THIS_FILE, 2953, biped->biped.landing_recovery_time>0);
		match_assert(THIS_FILE, 2954, biped->biped.landing_recovery_counter<biped->biped.landing_recovery_time);
	}

	biped_verify_object_vectors(biped_index, description);
#endif
}

static void biped_verify_object_vectors(long biped_index, char const *description)
{
#ifdef DEBUG
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 2968, biped);

	if (!valid_real_vector3d_axes2(&biped->object.forward, &biped->object.up))
	{
		biped_definition *biped_definition = biped_definition_get(biped->definition_index);
		match_assert(THIS_FILE, 2973, biped_definition);

		match_vassert(THIS_FILE, 2983, false, csnzprintf(temporary, sizeof(temporary), "biped %s (%s%s%s): %s vector failure: (%f, %f, %f) / (%f, %f, %f)",
			tag_name_strip_path(tag_get_name(biped->definition_index)),
			biped->biped.physics.get_mode() == c_character_physics_component::_mode_flying ? "flying" :
				biped_definition->biped.physics.flags.test(s_character_physics_definition::_use_player_physics_bit) ? "player-physics" :
				biped_definition->biped.physics.flags.test(s_character_physics_definition::_climb_any_surface_bit) ? "climb" : "normal",
			biped->object.damage_flags.test(_object_dead_bit) ? "/dead" : "",
			"",
			description,
			biped->object.forward.i, biped->object.forward.j, biped->object.forward.k,
			biped->object.up.i, biped->object.up.j, biped->object.up.k));
	}
#endif
}

static bool biped_update_turning(long biped_index, unit_animation_control_data *animation)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 2995, biped);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 2998, biped)->object.animation_manager);
	bool awake = false;

	if (biped->biped.physics.get_mode() != c_character_physics_component::_mode_dead)
	{
		awake = true;

		if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_melee)
		{
			/* awake below */
		}
		else if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_flying)
		{
			if (!biped->biped.physics.get_mode_flying()->is_turning_disabled())
			{
				match_assert(THIS_FILE, 3014, biped_definition);
				character_physics_flying_update_turning(
					biped_index,
					&biped_definition->biped.physics.flying,
					&biped->unit.desired_facing_vector,
					&biped->unit.throttle,
					TEST_BIT_64(biped->unit.control_flags, _unit_control_exact_facing_bit) ? 0.99f : biped_definition->biped.runtime_cosine_stationary_turning_threshold,
					&biped->biped.bank);
			}
			else
			{
				biped->biped.bank = 0.0f;
			}
		}
		else if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_climbing)
		{
			/* awake by the physics */
		}
		else
		{
			real_vector3d desired_facing_vector;
			real facing_cross;
			real facing_dot;
			bool turn_right;
			bool asleep = false;
			bool ignore_stationary_turning = false;

			if (animation_manager->get_mode_name() == _string_id_asleep)
			{
				asleep = true;
			}
			else if (animation_manager->get_mode_name() == _string_id_flaming)
			{
				ignore_stationary_turning = true;
			}

			if (!asleep)
			{
				match_assert(THIS_FILE, 3054, biped_definition);
				if (biped_definition->biped.physics.flags.test(s_character_physics_definition::_climb_any_surface_bit))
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
					if (animation_manager->get_state_name() == _string_id_turn_right)
					{
						turn_right = true;
					}
					else if (animation_manager->get_state_name() == _string_id_turn_left)
					{
						turn_right = false;
					}
				}

				if (biped->biped.state == _biped_state_moving || biped_definition->biped.flags.test(_biped_turns_without_animating_bit))
				{
					real turning_amount = game_tick_length() * biped_definition->biped.moving_turning_speed;
					real cosine_turning_amount;
					real sine_turning_amount;
					real_vector3d new_facing_vector = biped->object.forward;

					cosine_turning_amount = cosine(turning_amount);
					sine_turning_amount = sine(turning_amount);

					if (turn_right)
					{
						sine_turning_amount = -sine_turning_amount;
					}

					if (biped_definition->biped.physics.flags.test(s_character_physics_definition::_climb_any_surface_bit))
					{
						real_vector3d cross_vector;

						rotate_vector_about_axis(&new_facing_vector, &biped->object.up, sine_turning_amount, cosine_turning_amount);
						cross_product3d(&desired_facing_vector, &new_facing_vector, &cross_vector);
						facing_cross = dot_product3d(&cross_vector, &biped->object.up);
					}
					else
					{
						rotate_vector2d((real_vector2d *)&new_facing_vector, sine_turning_amount, cosine_turning_amount, (real_vector2d *)&new_facing_vector);
						facing_cross = cross_product2d((real_vector2d *)&desired_facing_vector, (real_vector2d *)&new_facing_vector);
					}

					if ((turn_right && facing_cross < 0.0f) || (!turn_right && facing_cross > 0.0f))
					{
						if (biped_definition->biped.physics.flags.test(s_character_physics_definition::_climb_any_surface_bit))
						{
							real_vector3d left_vector;

							cross_product3d(&biped->object.up, &desired_facing_vector, &left_vector);
							if (normalize3d(&left_vector) > 0.0f)
							{
								cross_product3d(&left_vector, &biped->object.up, &new_facing_vector);
							}
						}
						else
						{
							set_real_vector3d(&new_facing_vector, desired_facing_vector.i, desired_facing_vector.j, 0.0f);
							biped->object.up = *global_up3d;
						}
						normalize3d(&new_facing_vector);
					}

					if (biped->unit.player_index != NONE && object_can_interpolate(biped_index))
					{
						real facing_dot_movement = dot_product2d((real_vector2d *)&biped->object.forward, (real_vector2d *)&new_facing_vector);

						if (facing_dot_movement < k_turning_interpolation_cosine)
						{
							real_matrix4x3 rotation_matrix;
							real_orientation adjustment_orientation;
							long original_node_orientation_count;
							real_orientation *current_node_orientations;
							real_orientation *original_node_orientations;

							matrix4x3_rotation_between_vectors(&rotation_matrix, &new_facing_vector, &biped->object.forward);
							matrix4x3_to_orientation(&rotation_matrix, &adjustment_orientation);
							current_node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(biped_index, biped, &match_assert_return(THIS_FILE, 3173, biped)->object.node_orientations, sizeof(real_orientation), &original_node_orientation_count);
							original_node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(biped_index, biped, &match_assert_return(THIS_FILE, 3174, biped)->object.original_node_orientations, sizeof(real_orientation), &original_node_orientation_count);
							if (original_node_orientation_count > 0)
							{
								orientations_multiply(&adjustment_orientation, current_node_orientations, current_node_orientations);
								orientations_multiply(&adjustment_orientation, original_node_orientations, original_node_orientations);
							}
						}
					}

					biped->object.forward = new_facing_vector;
					biped_verify_object_vectors(biped_index, "post-moving-turn");
				}
				else if (biped->biped.state == _biped_state_idle)
				{
					if (!ignore_stationary_turning && !biped->unit.flags.test(_unit_aim_without_turning_bit))
					{
						real turning_threshold = 0.99f;

						if (!TEST_BIT_64(biped->unit.control_flags, _unit_control_exact_facing_bit))
						{
							turning_threshold = biped_definition->biped.runtime_cosine_stationary_turning_threshold + 0.0001f;
						}

						if (facing_dot <= turning_threshold && !biped_definition->unit.flags.test(_unit_is_special_bit))
						{
							animation->state_desired = turn_right ? _string_id_turn_right : _string_id_turn_left;
						}

						biped_verify_object_vectors(biped_index, "post-standing-turn");
					}
				}
			}
		}
	}

	if (biped->biped.melee_target_unit_index != NONE && biped->biped.physics.get_mode() == c_character_physics_component::_mode_melee)
	{
		real_vector3d const *initial_vector = biped->biped.physics.get_mode_melee()->get_initial_aiming_vector();
		real maximum_turn = game_tick_length() * (3.0f * _pi);
		s_biped_melee_target_parameters fixed_parameters;
		real_vector3d up;

		biped_calculate_melee_target_parameters(biped_index, biped->biped.melee_target_unit_index, initial_vector, &fixed_parameters);
		if (biped_melee_target_parameters_in_range(&fixed_parameters, weapon_is_melee_only(unit_get_current_primary_weapon(biped_index))))
		{
			s_biped_melee_target_parameters parameters;

			biped_calculate_melee_target_parameters(biped_index, biped->biped.melee_target_unit_index, &biped->unit.aiming_vector, &parameters);
			if (biped_melee_target_parameters_in_range(&parameters, weapon_is_melee_only(unit_get_current_primary_weapon(biped_index))))
			{
				real yaw = PIN(parameters.delta_angles.yaw, -maximum_turn, maximum_turn);

				generate_up_vector3d(&biped->unit.aiming_vector, &up);
				yaw_vectors(&biped->unit.aiming_vector, &up, sine(yaw), cosine(yaw));
				if (biped->biped.physics.get_mode_melee()->is_uber_dash())
				{
					real pitch = PIN(parameters.delta_angles.pitch, -maximum_turn, maximum_turn);

					pitch_vectors(&biped->unit.aiming_vector, &up, sine(pitch), cosine(pitch));
				}

				biped->unit.desired_facing_vector = biped->unit.desired_looking_vector = biped->unit.looking_vector = biped->unit.desired_aiming_vector = biped->unit.aiming_vector;
				biped->biped.flags.set(_biped_player_accept_melee_aiming_from_unit_bit, true);
			}
		}

		awake = true;
	}

	return awake;
}

bool biped_calculate_invisible_crouched_uber_melee_z_offset(long biped_index, real *z_offset)
{
	biped_datum *biped = biped_get(biped_index);
	bool has_z_offset = false;

	if (biped->biped.uber_melee_offset_ticks)
	{
		*z_offset = (real)biped->biped.uber_melee_offset_ticks * (k_uber_melee_offset_velocity * game_tick_length());
		has_z_offset = true;
	}

	return has_z_offset;
}

bool biped_is_running_invisible_crouched_uber_melee(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	bool is_running_invisible_crouched_uber_melee = false;

	if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_melee &&
		biped->biped.physics.get_mode_melee()->is_uber_dash() &&
		biped->biped.flags.test(_biped_invisible_crouched_uber_melee_bit))
	{
		is_running_invisible_crouched_uber_melee = true;
	}

	return is_running_invisible_crouched_uber_melee;
}

void biped_update_constraint_limits(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_dead && biped->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(biped->object.havok_component_index);

		if (havok_component->is_physics_model_havok_component())
		{
			real const k_ragdoll_limit_scales[] = { 2.0f, 1.0f, 1.333f, 1.666f };
			long limit_scale_delta_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(biped_index) % NUMBEROF(k_ragdoll_limit_scales);

			match_assert(THIS_FILE, 3408, _tmpl_IN_RANGE<long>(limit_scale_delta_index, 0, static_cast<long>(NUMBEROF(k_ragdoll_limit_scales))-1));

			real limit_scale_delta = k_ragdoll_limit_scales[limit_scale_delta_index];
			real transition_fraction = biped->biped.physics.get_mode_dead()->get_ragdoll_transition_fraction();
			real limit_scale = (1.0f - transition_fraction) * limit_scale_delta + 1.0f;

			for (long constraint_index = 0; constraint_index < havok_component->get_constraint_count(); constraint_index++)
			{
				havok_component->scale_constraint_limits(constraint_index, limit_scale);
			}
		}
	}
}

static bool biped_update_relaxation(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 3428, biped);
	bool awake = false;

	match_assert(THIS_FILE, 3431, biped->biped.physics.get_mode()==c_character_physics_component::_mode_dead);

	switch (biped->biped.relaxation_state)
	{
	case _biped_relaxation_state_none:
		if ((biped->biped.physics.get_mode_dead()->on_relaxable_surface() &&
			(!biped_in_airborne_state(biped_index) || biped->object.physics_flags.test(_object_at_rest_bit))) ||
			biped->biped.physics.get_mode_dead()->can_relax())
		{
			biped_definition *biped_definition = biped_definition_get(biped->definition_index);
			match_assert(THIS_FILE, 3440, biped_definition);
			s_model_definition *model = model_definition_get(biped_definition->object.model.index);
			match_assert(THIS_FILE, 3442, model);

			if (model->physics_model.index != NONE && !biped->biped.flags.test(_biped_created_dead_bit))
			{
				awake = true;

				if (!debug_objects_disable_relaxation &&
					(!biped->biped.flags.test(_biped_relaxation_failed_bit) || biped_should_relax_grounded_biped(biped_index)))
				{
					if (!biped_definition->biped.flags.test(_biped_always_ragdoll_when_dead_bit))
					{
						bool head_shot = biped->unit.flags.test(_unit_ragdoll_bit) && !biped->biped.flags.test(_biped_waiting_for_relaxation_bit) ? true : false;

						if (game_can_create_additonal_ragdoll(head_shot ? _ragdoll_source_head_shot : _ragdoll_source_default))
						{
							e_unit_animation_key_frame_status primary_key_frame_status = unit_animation_get_primary_key_frame_status(biped_index);
							e_unit_animation_key_frame_status secondary_key_frame_status = unit_animation_get_secondary_key_frame_status(biped_index);

							if (biped->unit.flags.test(_unit_ragdoll_bit) ||
								(primary_key_frame_status != _unit_animation_key_frame_status_future && secondary_key_frame_status != _unit_animation_key_frame_status_future))
							{
								biped->biped.relaxation_state = _biped_relaxation_state_in_progress;
								object_set_at_rest(biped_index, false);
								if (debug_objects_freeze_ragdolls)
								{
									biped->object.physics_flags.set(_object_at_rest_bit, true);
								}

								if (biped_start_relaxation(biped_index, biped->biped.flags.test(_biped_waiting_for_relaxation_bit)))
								{
									game_notify_ragdoll_created();

									if (biped->object.havok_component_index != NONE)
									{
										c_havok_component *havok_component = havok_component_get(biped->object.havok_component_index);
										long death_acceleration_node_index;
										real_vector3d death_node_acceleration;
										bool applied_acceleration = false;

										if (havok_component->is_physics_model_havok_component() &&
											biped->biped.physics.get_mode_dead()->get_death_node_acceleration(&death_acceleration_node_index, &death_node_acceleration))
										{
											long best_parent_rigid_body_index = havok_object_compute_rigid_body_index_of_node(biped_index, death_acceleration_node_index);

											if (best_parent_rigid_body_index != NONE)
											{
												::biped_definition *biped_definition = biped_definition_get(biped->definition_index);
												real const k_minimum_acceleration_in_damage_direction = 1.5f;
												real const k_maximum_acceleration_in_damage_direction = 3.25f;
												real const k_minimum_acceleration_in_up_direction = 0.75f;
												real const k_maximum_acceleration_in_up_direction = 1.5f;
												real const k_opposite_side_scale = 0.65f;
												real const k_death_rigid_body_scale = 2.0f;
												real const k_maximum_damage_acceleration_scale = 0.7f;
												real damage_direction_acceleration = _real_random_range(get_random_seed_address(), "in damage direction disribute the magnitude of head shot acceleration to ragdolls", THIS_FILE, 3502, k_minimum_acceleration_in_damage_direction, k_maximum_acceleration_in_damage_direction);
												real up_direction_acceleration = _real_random_range(get_random_seed_address(), "in up direction disribute the magnitude of head shot acceleration to ragdolls", THIS_FILE, 3503, k_minimum_acceleration_in_up_direction, k_maximum_acceleration_in_up_direction);
												real accumulated_mass = 0.0f;
												real_point3d center_of_mass = *global_origin3d;
												real_point3d damage_center_of_mass;
												real_vector3d center_of_mass_to_damage_direction;
												real biped_axis_length;

												havok_component->get_rigid_body_center_of_mass(best_parent_rigid_body_index, &damage_center_of_mass);

												for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
												{
													long rigid_body_mass = (long)havok_component->get_rigid_body_mass(rigid_body_index);
													real_point3d rigid_body_center_of_mass;

													havok_component->get_rigid_body_center_of_mass(rigid_body_index, &rigid_body_center_of_mass);
													point_from_line3d(&center_of_mass, (real_vector3d *)&rigid_body_center_of_mass, (real)rigid_body_mass, &center_of_mass);
													accumulated_mass += (real)rigid_body_mass;
												}
												scale_vector3d((real_vector3d *)&center_of_mass, 1.0f / accumulated_mass, (real_vector3d *)&center_of_mass);

												vector_from_points3d(&center_of_mass, &damage_center_of_mass, &center_of_mass_to_damage_direction);
												biped_axis_length = normalize3d(&center_of_mass_to_damage_direction);
												if (biped_axis_length > _valid_real_epsilon)
												{
													real_vector3d accleration_off_axis;

													scale_vector3d(&center_of_mass_to_damage_direction, dot_product3d(&center_of_mass_to_damage_direction, &death_node_acceleration), &accleration_off_axis);
													subtract_vectors3d(&death_node_acceleration, &accleration_off_axis, &death_node_acceleration);
													if (normalize3d(&death_node_acceleration) != 0.0f)
													{
														real maximum_distance;

														scale_vector3d(&death_node_acceleration, damage_direction_acceleration * MIN(biped_definition->biped.head_shot_death_acceleration_scale, k_maximum_damage_acceleration_scale), &death_node_acceleration);

														maximum_distance = 0.0f;
														for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
														{
															real_point3d rigid_body_center_of_mass;
															real_vector3d rigid_body_center_of_mass_to_center_of_mass;
															real distance;

															havok_component->get_rigid_body_center_of_mass(rigid_body_index, &rigid_body_center_of_mass);
															vector_from_points3d(&center_of_mass, &rigid_body_center_of_mass, &rigid_body_center_of_mass_to_center_of_mass);
															distance = dot_product3d(&center_of_mass_to_damage_direction, &rigid_body_center_of_mass_to_center_of_mass);
															maximum_distance = MAX(maximum_distance, distance);
														}

														for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
														{
															real_point3d rigid_body_center_of_mass;
															real_vector3d rigid_body_center_of_mass_to_center_of_mass;
															real_vector3d acceleration;
															real distance;
															real scale;

															havok_component->get_rigid_body_center_of_mass(rigid_body_index, &rigid_body_center_of_mass);
															vector_from_points3d(&center_of_mass, &rigid_body_center_of_mass, &rigid_body_center_of_mass_to_center_of_mass);
															distance = dot_product3d(&center_of_mass_to_damage_direction, &rigid_body_center_of_mass_to_center_of_mass);
															scale = (distance < 0.0f ? k_opposite_side_scale : 1.0f) * distance / maximum_distance;
															if (rigid_body_index == best_parent_rigid_body_index)
															{
																scale = scale * k_death_rigid_body_scale;
															}
															scale_vector3d(&death_node_acceleration, scale, &acceleration);
															acceleration.k = acceleration.k + up_direction_acceleration;
															havok_component->rigid_body_apply_acceleration(rigid_body_index, &acceleration);
														}

														applied_acceleration = true;
													}
												}
											}
										}

										if (!applied_acceleration && havok_component->get_rigid_body_count() > 0)
										{
											real const k_downward_acceleration = 2.0f;
											real_vector3d acceleration;

											scale_vector3d(global_down3d, k_downward_acceleration, &acceleration);
											havok_component->rigid_body_apply_acceleration(havok_component->get_object_postion_controlling_rigid_body_index(), &acceleration);
										}
									}

									biped->biped.flags.set(_biped_relaxation_failed_bit, false);
								}
								else
								{
									biped->biped.relaxation_state = _biped_relaxation_state_none;
									biped->biped.flags.set(_biped_relaxation_failed_bit, true);
									error(_error_category_objects, _error_silent, "WARNING: character %s has improperly set up ragdoll for relaxation.  use old boring physics instead", tag_get_name(biped->definition_index));
								}
							}
						}
						else
						{
							biped->biped.flags.set(_biped_waiting_for_relaxation_bit, true);
						}
					}
				}
				else
				{
					biped->biped.flags.set(_biped_relaxation_failed_bit, true);
				}
			}
		}
		break;

	case _biped_relaxation_state_in_progress:
		if (!debug_objects_freeze_ragdolls && biped->object.physics_flags.test(_object_at_rest_bit))
		{
			object_freeze_node_orientations(biped_index, true);
			biped->biped.relaxation_state = _biped_relaxation_state_finished;
			object_set_velocities(biped_index, global_zero_vector3d, global_zero_vector3d);
			havok_object_rebuild(biped_index);
			game_notify_ragdoll_destroyed();
		}
		else
		{
			long const ticks_between_tests = game_seconds_to_ticks_round(0.3f);

			if ((DATUM_INDEX_TO_ABSOLUTE_INDEX(biped_index) + game_time_get()) % ticks_between_tests == 0)
			{
				biped_bring_ragdoll_inside_world(biped_index);
			}
			biped_update_constraint_limits(biped_index);
		}
		awake = true;
		break;

	case _biped_relaxation_state_finished:
		if (!biped->object.physics_flags.test(_object_at_rest_bit))
		{
			biped_exit_relaxation(biped_index, true);
		}
		break;

	default:
		match_unreachable(THIS_FILE, 3649);
		break;
	}

	return awake;
}

static bool biped_should_relax_grounded_biped(long biped_index)
{
	return true;
}

real biped_get_physics_model_node_matrix_z_offset(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	real z_offset = 0.0f;

	if (biped->biped.relaxation_state == _biped_relaxation_state_in_progress &&
		biped->biped.physics.get_mode() == c_character_physics_component::_mode_dead)
	{
		real fraction = biped->biped.physics.get_mode_dead()->get_ragdoll_z_offset_fraction();

		z_offset = -fraction * k_ragdoll_z_offset;
	}

	return z_offset;
}

void biped_notify_deactivated(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.relaxation_state == _biped_relaxation_state_in_progress &&
		biped->biped.physics.get_mode() == c_character_physics_component::_mode_dead)
	{
		biped_exit_relaxation(biped_index, false);
	}
}

static bool biped_start_relaxation(long biped_index, bool perform_z_fixup)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 3692, biped);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 3694, biped_definition);
	long dead_phyiscs_index = biped->biped.physics.get_mode_dead()->get_dead_size();
	s_physics_model_sphere const *dead_sphere = TAG_BLOCK_GET_ELEMENT(&biped_definition->biped.physics.dead_spheres, dead_phyiscs_index, s_physics_model_sphere const);
	match_assert(THIS_FILE, 3697, dead_sphere);
	real safe_radius = dead_sphere->sphere_shape.getRadius();
	c_havok_component *havok_component = havok_component_get(biped->object.havok_component_index);
	bool was_connected_to_phyiscs = biped->object.physics_flags.test(_object_connected_to_physics_bit);
	real_point3d safe_position;
	bool success = false;

	if (was_connected_to_phyiscs)
	{
		object_disconnect_from_physics(biped_index);
	}

	match_assert(THIS_FILE, 3709, !havok_component->is_physics_model_havok_component());

	object_get_origin(biped_index, &safe_position);
	point_from_line3d(&safe_position, real_vector3d_from_hkVector4_in_place(&dead_sphere->transform_shape.getTransform().getTranslation()), 1.0f, &safe_position);

	if (biped->biped.flags.test(_biped_waiting_for_relaxation_bit))
	{
		long node_count;
		real_matrix4x3 *nodes = object_get_node_matrices(biped_index, &node_count);

		biped->object.relative_position.z += k_ragdoll_z_offset;
		for (long node_index = 0; node_index < node_count; node_index++)
		{
			nodes[node_index].position.z += k_ragdoll_z_offset;
		}
	}

	havok_object_rebuild(biped_index);

	if (havok_component->is_physics_model_havok_component())
	{
		success = biped_bring_ragdoll_inside_world(biped_index, &safe_position, safe_radius);
	}

	if (was_connected_to_phyiscs)
	{
		object_reconnect_to_physics(biped_index);
	}

	if (success)
	{
		if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_dead)
		{
			biped->biped.physics.get_mode_dead()->notify_entered_ragdoll();
			biped_update_constraint_limits(biped_index);
		}
		object_freeze_node_orientations(biped_index, true);
	}

	return success;
}

static void biped_exit_relaxation(long biped_index, bool fixup_position)
{
	biped_datum *biped = biped_get(biped_index);
	bool const was_in_ragdoll = biped->biped.relaxation_state == _biped_relaxation_state_in_progress;

	match_assert(THIS_FILE, 3761, biped->object.parent_object_index==NONE);

	if (object_node_orientations_frozen(biped_index))
	{
		object_freeze_node_orientations(biped_index, false);
		object_start_interpolation(biped_index, k_standard_interpolation_time);
		unit_animation_set_seat_and_state(biped_index, _string_id_current, _string_id_airborne_dead, 0.0f, FLAG(_stop_current_animation_bit) | FLAG(_disable_transitions_bit));
	}

	biped->biped.relaxation_state = _biped_relaxation_state_none;
	biped->biped.flags.set(_biped_relaxation_failed_bit, false);
	biped->biped.flags.set(_biped_waiting_for_relaxation_bit, false);
	biped->biped.flags.set(_biped_created_dead_bit, false);
	object_set_at_rest(biped_index, false);
	havok_object_rebuild(biped_index);

	/* never true, the state was cleared above */
	if (fixup_position && biped->biped.relaxation_state != _biped_relaxation_state_none)
	{
		real_vector3d translational_velocity;

		biped_fix_position(biped_index, NONE, NULL, NULL, 0.0f, 2.0f, false, true);
		object_get_velocities(biped_index, &translational_velocity, NULL);
		if (magnitude_squared3d(&translational_velocity) > 1.4f)
		{
			real_vector3d new_forward = translational_velocity;

			new_forward.k = 0.0f;
			if (normalize3d(&new_forward) != 0.0f)
			{
				object_set_position(biped_index, NULL, &new_forward, global_up3d, NULL);
				biped_verify(biped_index, "exiting-relaxation");
			}
		}
	}

	if (was_in_ragdoll)
	{
		game_notify_ragdoll_destroyed();
	}
}

void biped_bring_ragdoll_inside_world(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.relaxation_state == _biped_relaxation_state_in_progress && biped->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(biped->object.havok_component_index);
		long object_position_controlling_rigid_body_index = havok_component->get_object_postion_controlling_rigid_body_index();

		if (havok_component->is_physics_model_havok_component() && object_position_controlling_rigid_body_index != NONE)
		{
			real radius = havok_component->rigid_body_calculate_radius(object_position_controlling_rigid_body_index);
			real_point3d center_of_mass;

			havok_component->get_rigid_body_center_of_mass(object_position_controlling_rigid_body_index, &center_of_mass);
			biped_bring_ragdoll_inside_world(biped_index, &center_of_mass, radius);
		}
	}
}

static bool biped_bring_ragdoll_inside_world(long biped_index, real_point3d const *safe_position, real safe_radius)
{
	c_runtime_node_to_havok_component_rigid_body_index_mapping mapping(biped_index);
	biped_datum *biped = biped_get(biped_index);
	c_havok_component *havok_component = havok_component_get(biped->object.havok_component_index);
	long const k_maximum_ragdoll_rigid_bodies = LONG_BITS;
	unsigned long havok_component_rigid_bodies_fixed_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_ragdoll_rigid_bodies)];
	long rigid_body_count = havok_component->get_rigid_body_count();
	bool success = false;

	csmemset(havok_component_rigid_bodies_fixed_bit_vector, 0, sizeof(havok_component_rigid_bodies_fixed_bit_vector));

	if (IN_RANGE(rigid_body_count, 1, k_maximum_ragdoll_rigid_bodies) && mapping.get_node_count() > 0)
	{
		long root_rigid_body_index = mapping.get_rigid_body_index(0);

		if (IN_RANGE(root_rigid_body_index, 0, rigid_body_count - 1))
		{
			bool fixed_up = biped_bring_rigid_body_to_safe_position(biped_index, safe_position, safe_radius, root_rigid_body_index, NONE, NONE, false);

			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 3860, havok_component_rigid_bodies_fixed_bit_vector), root_rigid_body_index, true);

			success = biped_bring_ragdoll_inside_world_recursive(biped_index, safe_position, safe_radius, &mapping, havok_component_rigid_bodies_fixed_bit_vector, root_rigid_body_index, fixed_up);
		}
	}

	return success;
}

static bool biped_bring_rigid_body_to_safe_position(long biped_index, real_point3d const *safe_position, real safe_radius, long rigid_body_index, long constraint_index, long parent_rigid_body_index, bool parent_moved)
{
	biped_datum *biped = biped_get(biped_index);
	c_havok_component *havok_component = havok_component_get(biped->object.havok_component_index);
	real_point3d rigid_body_center_of_mass_position;
	real_matrix4x3 rigid_body_transform;
	bool moved = false;

	havok_component->get_rigid_body_center_of_mass(rigid_body_index, &rigid_body_center_of_mass_position);
	havok_component->get_rigid_body_transform(rigid_body_index, &rigid_body_transform);

	if (parent_moved || collision_test_point(_collision_test_ragdoll_bring_inside_world_flags, &rigid_body_center_of_mass_position, biped_index, NONE))
	{
		real const k_safe_distance = 0.025f;

		if (parent_rigid_body_index != NONE)
		{
			real_matrix4x3 parent_rigid_body_transform;
			real_point3d parent_rigid_body_world_pivot;
			real_point3d old_rigid_body_world_pivot;
			real_point3d pivot_in_a;
			real_point3d pivot_in_b;
			long rigid_body_index_a;
			long rigid_body_index_b;
			real_point3d *pivot_relative_to_parent_body;
			real_point3d *local_pivot;
			collision_result collision;
			real_vector3d safe_position_to_pivot_vector;

			havok_component->get_rigid_body_transform(parent_rigid_body_index, &parent_rigid_body_transform);
			havok_component->get_constraint_pivots(constraint_index, &pivot_in_a, &pivot_in_b);
			havok_component->get_constraint_rigid_bodies(constraint_index, &rigid_body_index_a, &rigid_body_index_b);
			pivot_relative_to_parent_body = rigid_body_index_a == parent_rigid_body_index ? &pivot_in_a : &pivot_in_b;
			local_pivot = rigid_body_index_a == parent_rigid_body_index ? &pivot_in_b : &pivot_in_a;
			matrix4x3_transform_point(&parent_rigid_body_transform, pivot_relative_to_parent_body, &parent_rigid_body_world_pivot);
			matrix4x3_transform_point(&rigid_body_transform, local_pivot, &old_rigid_body_world_pivot);
			vector_from_points3d(safe_position, &parent_rigid_body_world_pivot, &safe_position_to_pivot_vector);

			{
				real pivot_distance = magnitude3d(&safe_position_to_pivot_vector);
				bool pivot_is_inside = pivot_distance < (real)(safe_radius - k_safe_distance) ? true : false;
				bool pivot_collided = false;
				real_point3d result_pivot = parent_rigid_body_world_pivot;

				if (!pivot_is_inside)
				{
					collision_log_begin_user(THIS_FILE, 3923, _collision_user_ragdoll);
					pivot_collided = collision_test_vector(_collision_test_ragdoll_bring_inside_world_flags, safe_position, &safe_position_to_pivot_vector, biped_index, NONE, &collision);
					collision_log_end_user(THIS_FILE, 3925);
				}

				if (pivot_collided)
				{
					match_assert(THIS_FILE, 3930, pivot_distance>_valid_real_epsilon);

					real collision_distance = collision.t * pivot_distance;

					if (collision_distance < (real)(safe_radius - k_safe_distance))
					{
						point_from_line3d(safe_position, &safe_position_to_pivot_vector, collision.t, &result_pivot);
					}
					else
					{
						real safe_t = k_safe_distance / pivot_distance;

						point_from_line3d(safe_position, &safe_position_to_pivot_vector, collision.t - safe_t, &result_pivot);
					}
				}

				/* if the rigid body does not fit there, let it hang from the pivot in the direction of the safe position */
				{
					real_vector3d old_to_new_pivot_vector;
					real_point3d new_center_of_mass;
					real_vector3d pivot_to_new_center_of_mass_vector;

					vector_from_points3d(&old_rigid_body_world_pivot, &result_pivot, &old_to_new_pivot_vector);
					point_from_line3d(&rigid_body_center_of_mass_position, &old_to_new_pivot_vector, 1.0f, &new_center_of_mass);
					vector_from_points3d(&result_pivot, &new_center_of_mass, &pivot_to_new_center_of_mass_vector);

					if (magnitude_squared3d(&pivot_to_new_center_of_mass_vector) > _valid_real_epsilon * _valid_real_epsilon &&
						collision_test_point(_collision_test_ragdoll_bring_inside_world_flags, &new_center_of_mass, biped_index, NONE))
					{
						real_vector3d normalied_safety_vector;
						real_vector3d normalized_pivot_to_new_center_of_mass_vector = pivot_to_new_center_of_mass_vector;
						real_matrix4x3 rotation;

						scale_vector3d(&safe_position_to_pivot_vector, -1.0f, &normalied_safety_vector);
						if (normalize3d(&normalied_safety_vector) != 0.0f && normalize3d(&normalized_pivot_to_new_center_of_mass_vector) != 0.0f)
						{
							matrix4x3_rotation_between_vectors(&rotation, &normalized_pivot_to_new_center_of_mass_vector, &normalied_safety_vector);
							matrix3x3_multiply(&rotation.matrix3x3, &rigid_body_transform.matrix3x3, &rigid_body_transform.matrix3x3);
							normalize3d(&rigid_body_transform.forward);
							normalize3d(&rigid_body_transform.left);
							normalize3d(&rigid_body_transform.up);
						}
					}

					{
						real_vector3d rotated_local_pivot;

						matrix3x3_transform_vector(&rigid_body_transform.matrix3x3, (real_vector3d *)local_pivot, &rotated_local_pivot);
						point_from_line3d(&result_pivot, &rotated_local_pivot, -1.0f, &rigid_body_transform.position);
						havok_component->set_rigid_body_transform(rigid_body_index, &rigid_body_transform);
					}
				}
			}
		}
		else
		{
			real_vector3d position_to_center_of_mass_vector;

			vector_from_points3d(&rigid_body_transform.position, &rigid_body_center_of_mass_position, &position_to_center_of_mass_vector);
			rigid_body_center_of_mass_position = *safe_position;
			rigid_body_center_of_mass_position.z -= safe_radius - k_safe_distance;
			point_from_line3d(&rigid_body_center_of_mass_position, &position_to_center_of_mass_vector, -1.0f, &rigid_body_transform.position);
			havok_component->set_rigid_body_transform(rigid_body_index, &rigid_body_transform);
		}

		moved = true;
	}

	return moved;
}

static bool biped_bring_ragdoll_inside_world_recursive(long biped_index, real_point3d const *safe_position, real safe_radius, c_runtime_node_to_havok_component_rigid_body_index_mapping const *node_mapping, unsigned long *havok_componet_rigid_bodies_fixed_bit_vector, long parent_rigid_body_index, bool parent_moved)
{
	biped_datum *biped = biped_get(biped_index);
	c_havok_component *havok_component = havok_component_get(biped->object.havok_component_index);
	bool success = true;

	match_assert(THIS_FILE, 4018, IN_RANGE(parent_rigid_body_index, 0, havok_component->get_rigid_body_count()-1));
	match_vassert(THIS_FILE, 4019, BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 4019, havok_componet_rigid_bodies_fixed_bit_vector), parent_rigid_body_index), "BIT_VECTOR_TEST_FLAG(havok_componet_rigid_bodies_fixed_bit_vector, parent_rigid_body_index)");

	for (long constraint_index = 0; constraint_index < havok_component->get_constraint_count(); constraint_index++)
	{
		long rigid_body_index_a;
		long rigid_body_index_b;
		long next_rigid_body_index = NONE;

		havok_component->get_constraint_rigid_bodies(constraint_index, &rigid_body_index_a, &rigid_body_index_b);

		match_assert(THIS_FILE, 4029, rigid_body_index_a!=rigid_body_index_b);

		if (rigid_body_index_a == parent_rigid_body_index)
		{
			next_rigid_body_index = rigid_body_index_b;
		}
		if (rigid_body_index_b == parent_rigid_body_index)
		{
			next_rigid_body_index = rigid_body_index_a;
		}

		if (next_rigid_body_index != NONE)
		{
			match_assert(THIS_FILE, 4043, IN_RANGE(next_rigid_body_index, 0, havok_component->get_rigid_body_count()-1));

			if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 4045, havok_componet_rigid_bodies_fixed_bit_vector), next_rigid_body_index))
			{
				bool fixed_up = biped_bring_rigid_body_to_safe_position(biped_index, safe_position, safe_radius, next_rigid_body_index, constraint_index, parent_rigid_body_index, parent_moved);

				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 4049, havok_componet_rigid_bodies_fixed_bit_vector), next_rigid_body_index, true);

				biped_bring_ragdoll_inside_world_recursive(biped_index, safe_position, safe_radius, node_mapping, havok_componet_rigid_bodies_fixed_bit_vector, next_rigid_body_index, fixed_up);
			}
		}
	}

	return success;
}

static bool biped_update_moving(long biped_index, unit_animation_control_data *animation, s_character_physics_update_input_datum *physics_input)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 4066, biped)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 4067, biped)->object.animation_manager);
	bool awake = false;

	biped->biped.flags.set(_biped_sprinting_bit, false);

	if (biped_should_remain_active(biped_index))
	{
		awake = true;
		if (biped->object.physics_flags.test(_object_at_rest_bit))
		{
			object_set_at_rest(biped_index, false);
		}
	}

	if (!biped->object.physics_flags.test(_object_at_rest_bit)
		|| !biped->object.damage_flags.test(_object_dead_bit)
		|| (!animation_manager->paused() && !unit_animation->flags.test(_unit_animation_ignore_translation_bit)))
	{
		s_character_physics_update_output_datum physics_output;
		string_id desired_state;

		biped->biped.physics.update(&physics_output, physics_input);

		biped->object.forward = physics_output.forward;
		physics_input->forward = biped->object.forward;
		biped->object.up = physics_output.up;
		biped->biped.physics.snap_facing(&biped->object.forward, &biped->object.up, physics_input);
		biped_verify_object_vectors(biped_index, "post-physics-update");

		biped_update_choose_seat_and_state_from_physics_animation_state(
			biped_index,
			physics_output.animation_state,
			physics_output.animation_state_urgent,
			(long *)&animation->mode_desired,
			(long *)&animation->state_desired,
			&animation->state_is_urgent);

		if (biped->biped.physics.is_sentinel_mode() && physics_output.sentinel.is_origin_translated_flag)
		{
			object_set_position(biped_index, &physics_output.sentinel.translated_origin, NULL, NULL, NULL);
		}

		desired_state = animation->state_desired;
		if (animation->state_desired == _string_id_idle && biped->biped.state == _biped_state_moving)
		{
			if (biped->biped.last_desired_state != _biped_state_idle)
			{
				biped->biped.desired_idle_ticks = 0;
			}
			else
			{
				biped->biped.desired_idle_ticks++;
			}

			if (game_ticks_to_seconds(biped->biped.desired_idle_ticks) < 0.1f)
			{
				string_id current_state = animation_manager->get_state_name();

				animation->state_desired = current_state;

				c_animation_id animation_id = animation_manager->find_state_animation_id(_string_id_current, _string_id_current, _string_id_idle);
			}
		}
		biped->biped.last_desired_state = get_biped_state_index_from_string(animation_manager, desired_state);

		if (animation_manager->valid()
			&& animation_manager->get_state_name() != _string_id_user_animation)
		{
			if (biped_definition->biped.physics.flags.test(s_character_physics_definition::_use_player_physics_bit))
			{
				real_vector3d object_space_velocity;
				real_matrix4x3 root_matrix;
				real_vector3d translational_velocity = physics_output.new_velocity;

				if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground)
				{
					subtract_vectors3d(&translational_velocity, &physics_output.ground.surface_velocity, &translational_velocity);
				}
				matrix4x3_rotation_from_vectors(&root_matrix, &biped->object.forward, &biped->object.up);
				matrix4x3_inverse_transform_vector(&root_matrix, &translational_velocity, &object_space_velocity);
				animation_manager->update_analog_movement_from_desired_velocity(biped_index, &object_space_velocity);
			}
			else
			{
				animation_manager->update_analog_movement_from_throttle(biped_index, &biped->unit.throttle);
			}
		}

		if (TEST_BIT(physics_output.flags, s_character_physics_update_output_datum::_mode_failed_bit))
		{
			bool enter_default_physics = true;

			switch (biped->biped.physics.get_mode())
			{
			case c_character_physics_component::_mode_posture:
				unit_action_posture_evicted(biped_index);
				break;
			case c_character_physics_component::_mode_melee:
				{
					s_unit_action_state *action_state = (s_unit_action_state *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &biped->unit.action_storage);

					if (action_state->player_melee_state != NONE
						&& action_state->player_melee_tick <= action_state->player_melee_attack_tick)
					{
						enter_default_physics = false;
					}
					else if (biped_is_running_invisible_crouched_uber_melee(biped_index))
					{
						biped_exit_invisible_crouched_uber_melee(biped_index);
					}
				}
				break;
			}

			if (enter_default_physics)
			{
				biped_enter_default_physics(biped_index);
			}
		}

		if (biped->biped.uber_melee_offset_ticks != 0 && !biped_is_running_invisible_crouched_uber_melee(biped_index))
		{
			biped->biped.uber_melee_offset_ticks += biped->biped.uber_melee_offset_ticks > 0 ? -1 : 1;
		}

		{
			bool crouching = biped->unit.flags.test(_unit_crouching_bit);
			bool const desired_crouch = TEST_BIT_64(biped->unit.control_flags, _unit_control_crouch_modifier_bit);
			bool const can_stand = TEST_BIT(physics_output.flags, s_character_physics_update_output_datum::_can_swap_shape_bit);
			bool uber_melee = biped_is_running_invisible_crouched_uber_melee(biped_index);

			if (biped->biped.physics.get_mode() != c_character_physics_component::_mode_posture
				&& !uber_melee
				&& ((!crouching && desired_crouch) || (crouching && !desired_crouch && can_stand)))
			{
				biped->unit.flags.set(_unit_crouching_bit, desired_crouch);
				havok_object_rebuild(biped_index);
			}

			if (!biped->biped.flags.test(_biped_invisible_crouched_uber_melee_offset_bit)
				&& uber_melee
				&& !biped->unit.flags.test(_unit_crouching_bit))
			{
				real z_offset = -(biped_definition->biped.physics.collision_height_standing - biped_definition->biped.physics.collision_height_crouching);
				real tick_count = z_offset / (game_tick_length() * k_uber_melee_offset_velocity);
				long iteratons = (long)(tick_count + 0.5f);

				havok_object_rebuild(biped_index);
				biped->biped.flags.set(_biped_invisible_crouched_uber_melee_bit, true);
				match_assert(THIS_FILE, 4263, IN_RANGE(iteratons, CHAR_MIN, CHAR_MAX));
				biped->biped.uber_melee_offset_ticks = (char)iteratons;
				biped->biped.flags.set(_biped_invisible_crouched_uber_melee_offset_bit, true);
			}

			real crouch_delta = biped_calculate_crouch_delta(biped_index);
			animation->crouching = biped->unit.flags.test(_unit_crouching_bit);

			if (!biped_definition->biped.physics.flags.test(s_character_physics_definition::_shape_spherical_bit)
				&& (biped_in_airborne_state(biped_index) || uber_melee))
			{
				physics_output.new_velocity.k = game_tick_rate() * crouch_delta * (biped_definition->biped.physics.collision_height_standing - biped_definition->biped.physics.collision_height_crouching) + physics_output.new_velocity.k;
			}
			biped->biped.flags.set(_biped_crouch_velocity_delta_applied_bit, true);
		}

		biped->biped.flags.set(_biped_slipping_bit, TEST_BIT(physics_output.flags, s_character_physics_update_output_datum::_slipping_bit));

		if (biped->object.physics_flags.test(_object_connected_to_physics_bit))
		{
			if (!havok_component_get(biped->object.havok_component_index)->is_physics_model_havok_component())
			{
				bool accelerating = biped->biped.relaxation_state == _biped_relaxation_state_none && magnitude_squared3d(&physics_input->desired_movement_speed) > 0.0f;

				object_set_desired_velocities(biped_index, &physics_output.new_velocity, NULL, biped_should_remain_active(biped_index) || accelerating);
			}
		}
		else
		{
			real_point3d new_position;

			point_from_line3d(&biped->object.relative_position, &physics_output.new_velocity, (game_tick_length()), &new_position);
			object_move_position(biped_index, &new_position, NULL, NULL, NULL);
			object_set_desired_velocities(biped_index, global_zero_vector3d, NULL, false);
		}

		{
			bool leaning = false;

			if (biped->unit.crouch == 0.0f && !game_is_multiplayer())
			{
				if (TEST_BIT_64(biped->unit.control_flags, _unit_control_lean_left_bit))
				{
					if ((biped->biped.lean -= game_tick_length() * 4.0f) <= -1.0f)
					{
						biped->biped.lean = -1.0f;
					}
					leaning = true;
				}
				else if (TEST_BIT_64(biped->unit.control_flags, _unit_control_lean_right_bit))
				{
					if ((biped->biped.lean += game_tick_length() * 4.0f) >= 1.0f)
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
					if ((biped->biped.lean -= game_tick_length() * 6.0f) <= 0.0f)
					{
						biped->biped.lean = 0.0f;
					}
				}
				else if (biped->biped.lean < 0.0f)
				{
					if ((biped->biped.lean += game_tick_length() * 6.0f) >= 0.0f)
					{
						biped->biped.lean = 0.0f;
					}
				}
			}
		}

		awake = true;
	}

	return awake;
}

static bool biped_should_remain_active(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	bool remain_active = false;

	if (biped->biped.relaxation_state == _biped_relaxation_state_none)
	{
		if (biped->object.havok_component_index != NONE)
		{
			c_havok_component *havok_component = havok_component_get(biped->object.havok_component_index);

			if (havok_component->get_rigid_body_conveyor_belt_state(0) != c_havok_component::_conveyor_belt_state_none
				&& !havok_component->automatic_conveyor_motion_disabled())
			{
				remain_active = true;
			}
		}

		if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_melee)
		{
			remain_active = true;
		}
		else if (biped->biped.physics.get_mode() != c_character_physics_component::_mode_dead)
		{
			real throttle_magnitude_squared = magnitude_squared3d(&biped->unit.throttle);

			if (!realcmp(throttle_magnitude_squared, 0.0f)
				|| biped->biped.physics.is_sentinel_mode()
				|| biped_in_airborne_state(biped_index))
			{
				remain_active = true;
			}
		}
	}

	return remain_active;
}

static void biped_exit_invisible_crouched_uber_melee(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	real z_offset;
	bool success = false;

	match_assert(THIS_FILE, 3266, biped_is_running_invisible_crouched_uber_melee(biped_index));

	if (biped_calculate_invisible_crouched_uber_melee_z_offset(biped_index, &z_offset))
	{
		if (biped->object.havok_component_index != NONE)
		{
			c_havok_component *havok_component = havok_component_get(biped->object.havok_component_index);
			long rigid_body_index = havok_component->get_object_postion_controlling_rigid_body_index();

			if (rigid_body_index != NONE)
			{
				long ending_offset_index;

				if (havok_component->rigid_body_calculate_fixed_position_along_z(
					rigid_body_index,
					_havok_group_bipeds,
					(hkShape const *)&TAG_BLOCK_GET_ELEMENT(&biped_definition->biped.physics.pills, 0, s_physics_model_pill)->pill_shape,
					game_tick_length() * k_uber_melee_offset_velocity,
					biped->biped.uber_melee_offset_ticks,
					&ending_offset_index))
				{
					biped->biped.uber_melee_offset_ticks = (char)ending_offset_index;
					biped->biped.flags.set(_biped_invisible_crouched_uber_melee_bit, false);
					biped->biped.flags.set(_biped_invisible_crouched_uber_melee_offset_bit, false);
					havok_object_rebuild(biped_index);
					success = true;
				}
			}
		}
	}

	if (!success)
	{
		biped->unit.flags.set(_unit_crouching_bit, true);
	}
	biped->biped.flags.set(_biped_invisible_crouched_uber_melee_bit, false);
	biped->biped.flags.set(_biped_invisible_crouched_uber_melee_offset_bit, false);
}

static bool biped_update_stun(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 4356, biped);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	bool awake = false;

	if (biped->biped.stun_ticks > 0
		&& biped->biped.physics.get_mode() == c_character_physics_component::_mode_dead
		&& match_assert_return(THIS_FILE, 4364, biped_definition)->biped.flags.test(_biped_dead_physics_when_stunned_bit)
		&& !biped->object.damage_flags.test(_object_dead_bit)
		&& biped->biped.stun_ticks == 1)
	{
		biped_enter_default_physics(biped_index);
		unit_animation_set_seat_and_state(biped_index, _string_id_default, _string_id_default, 0.0f, FLAG(_allow_default_state_bit));
		object_freeze_node_orientations(biped_index, false);
		match_assert(THIS_FILE, 4373, biped->biped.physics.get_mode()!=c_character_physics_component::_mode_dead);
		if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_flying)
		{
			biped->biped.physics.get_mode_flying()->disable_turning();
		}
	}

	if (biped->biped.stun_ticks > 0)
	{
		biped->biped.stun_ticks--;
		awake = true;
	}
	match_assert(THIS_FILE, 4389, biped->biped.stun_ticks>=0);

	return awake;
}

static void biped_update_choose_seat_and_state_from_physics_animation_state(long biped_index, s_character_physics_update_output_datum::e_animation_state animation_state, bool physics_state_urgent, long *seat_desired, long *state_desired, bool *state_is_urgent)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.landing != _biped_landing_hard)
	{
		switch (biped->biped.physics.get_mode())
		{
		case c_character_physics_component::_mode_flying:
			if (unit_animation_test_seat(biped_index, _string_id_flight))
			{
				*seat_desired = _string_id_flight;
			}
			break;
		case c_character_physics_component::_mode_climbing:
			*seat_desired = _string_id_climb;
			break;
		}

		if (*state_desired == _string_id_idle)
		{
			switch (animation_state)
			{
				/* the original has this jump in front of the first case; it is never reached */
				break;

			case s_character_physics_update_output_datum::_state_idle:
				*state_desired = _string_id_idle;
				break;
			case s_character_physics_update_output_datum::_state_move_right:
				*state_desired = _string_id_move_right;
				break;
			case s_character_physics_update_output_datum::_state_move_left:
				*state_desired = _string_id_move_left;
				break;
			case s_character_physics_update_output_datum::_state_move_front:
				*state_desired = _string_id_move_front;
				break;
			case s_character_physics_update_output_datum::_state_move_back:
				*state_desired = _string_id_move_back;
				break;
			case s_character_physics_update_output_datum::_state_stunned_move_right:
				*state_desired = _string_id_stunned_right;
				break;
			case s_character_physics_update_output_datum::_state_stunned_move_left:
				*state_desired = _string_id_stunned_left;
				break;
			case s_character_physics_update_output_datum::_state_stunned_move_front:
				*state_desired = _string_id_stunned_front;
				break;
			case s_character_physics_update_output_datum::_state_stunned_move_back:
				*state_desired = _string_id_stunned_back;
				break;
			case s_character_physics_update_output_datum::_state_climb_up:
				*state_desired = _string_id_climb_up;
				break;
			case s_character_physics_update_output_datum::_state_climb_down:
				*state_desired = _string_id_climb_down;
				break;
			}

			if (animation_state != s_character_physics_update_output_datum::_state_none)
			{
				*state_is_urgent = physics_state_urgent;
			}
		}
	}
}

static void biped_bumped_object(long biped_index, long object_index, real_vector3d const *old_velocity)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.bump_ticks < 0)
	{
		if (object_index == NONE)
		{
			biped->biped.bump_ticks = biped->biped.bump_ticks + 1;
		}
		else
		{
			biped->biped.bump_ticks = -game_seconds_to_ticks_round(0.5f);
		}
	}
	else if (object_index != NONE)
	{
		object_datum *object = object_try_and_get(object_index);

		if (object)
		{
#ifndef TAG_BUILD
			ai_handle_bump(biped_index, object_index, old_velocity);
#endif

			if (biped->unit.player_index != NONE || recorded_animation_controlling_unit(biped_index))
			{
				if (biped->biped.bump_object_index != object_index)
				{
					biped->biped.bump_object_index = object_index;
					biped->biped.bump_ticks = 0;
				}
				else
				{
					biped->biped.bump_ticks = biped->biped.bump_ticks + 1;
					if (game_ticks_to_seconds(biped->biped.bump_ticks) > 0.1f)
					{
						if (FLAG(object->object.object_identifier.get_type()) & _object_mask_unit)
						{
							unit_datum *bumped_unit = (unit_datum *)object;

							if (cheat.bump_possession && bumped_unit->unit.player_index == NONE)
							{
								player_set_unit_index(biped->unit.player_index, object_index);
								if (object->object.object_identifier.get_type() == _object_type_biped)
								{
									biped_datum *bumped_biped = (biped_datum *)object;

									bumped_biped->biped.bump_ticks = -game_seconds_to_ticks_round(0.5f);
								}
							}
						}
						biped->biped.bump_ticks = -game_seconds_to_ticks_round(0.5f);
					}
				}
			}
		}
	}
}

static void biped_falling_danger(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 4558, biped);
	real const k_falling_danger_time_until_scream = 1.0f;
	bool falling_to_death = false;

	if (!biped->biped.flags.test(_biped_effected_by_phantom_this_tick_bit)
		&& biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground)
	{
		struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 4568, biped)->object.animation_manager);

		if (biped->unit.flags.test(_unit_no_falling_damage_bit) || match_assert_return(THIS_FILE, 4570, biped_definition)->biped.flags.test(_biped_immune_to_falling_damage_bit))
		{
		}
		else if (biped->unit.actor_index != NONE && animation_manager->get_state_name() != _string_id_ai_impulse)
		{
			real const k_airborne_danger_time = 0.5f;

			if (biped->biped.airborne_ticks > game_seconds_to_ticks_round(k_airborne_danger_time))
			{
				s_game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, s_game_globals_falling_damage);
				real_point3d ground_point;
				bool found_surface;

				falling_to_death = true;

				collision_log_begin_user(THIS_FILE, 4586, _collision_user_bipeds);
				found_surface = biped_find_surface(biped_index, NONE, NONE, 6.0f, NULL, global_down3d, &ground_point, NULL, NULL, NULL, NULL, NULL);
				collision_log_end_user(THIS_FILE, 4588);

				if (found_surface)
				{
					real_point3d biped_position;
					real_vector3d biped_translational_velocity;

					object_get_origin(biped_index, &biped_position);
					object_get_velocities(biped_index, &biped_translational_velocity, NULL);
					if (biped_translational_velocity.k > 0.0f)
					{
						falling_to_death = false;
					}
					else
					{
						real maximum_damage_velocity = falling_damage->runtime_maximum_damage_velocity;
						real const k_maximum_damage_velocity_bonus = 1.5f;
						real v_final_sq;

#ifndef TAG_BUILD
						if (biped->unit.actor_index != NONE)
						{
							maximum_damage_velocity = actor_get_maximum_damage_velocity(biped->unit.actor_index);
						}
#endif

						maximum_damage_velocity = maximum_damage_velocity * k_maximum_damage_velocity_bonus;
						v_final_sq = biped_translational_velocity.k * biped_translational_velocity.k + 2.0f * global_gravity_get() * (biped_position.z - ground_point.z);
						if (v_final_sq < maximum_damage_velocity * maximum_damage_velocity)
						{
							falling_to_death = false;
						}
					}
				}
			}
		}
	}

	biped->biped.falling_danger_ticks = falling_to_death ? MIN(biped->biped.falling_danger_ticks + 1, UNSIGNED_CHAR_MAX - 1) : 0;

	if (biped->biped.falling_danger_ticks >= game_seconds_to_ticks_round(k_falling_danger_time_until_scream))
	{
		if (biped->biped.last_falling_communication_time == NONE
			|| biped->biped.last_falling_communication_time + game_seconds_to_ticks_real(0.5f) < game_time_get())
		{
			biped->biped.last_falling_communication_time = game_time_get();
#ifndef TAG_BUILD
			unit_scream(biped_index, _vocalization_scream_fall, NONE, NULL);
#endif
		}
	}
}

static void biped_vehicle_speech(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 4649, biped);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 4650, biped)->object.animation_manager);
	vehicle_datum *vehicle = vehicle_get(biped->object.parent_object_index);
	match_assert(THIS_FILE, 4652, vehicle);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 4654, vehicle_definition);

	if (vehicle_definition->unit.flags.test(_unit_causes_passenger_dialogue_bit)
		&& biped->unit.actor_index != NONE
		&& animation_manager->get_state_name() != _string_id_ai_impulse
		&& game_time_get() - biped->unit.weapon_control_last_active_time > game_seconds_integer_to_ticks(4))
	{
		long current_time = game_time_get();

		if (vehicle->vehicle.airborne_ticks > game_seconds_integer_to_ticks(1))
		{
			if (biped->biped.last_falling_communication_time == NONE
				|| biped->biped.last_falling_communication_time + game_seconds_to_ticks_real(0.5f) < current_time)
			{
				bool falling_to_our_deaths = false;

				biped->biped.last_falling_communication_time = current_time;

				collision_log_begin_user(THIS_FILE, 4672, _collision_user_bipeds);
				if (!biped_find_surface(biped_index, NONE, NONE, 8.0f, NULL, global_down3d, NULL, NULL, NULL, NULL, NULL, NULL))
				{
					real_vector3d approximate_direction_vector;
					real_vector3d ground_surface_normal;

					falling_to_our_deaths = true;
					scale_vector3d(&vehicle->object.translational_velocity, 2.0f, &approximate_direction_vector);
					approximate_direction_vector.k -= 2.0f * global_gravity_get();
					if (normalize3d(&approximate_direction_vector) > 0.0f
						&& biped_find_surface(biped_index, NONE, NONE, 8.0f, NULL, &approximate_direction_vector, NULL, &ground_surface_normal, NULL, NULL, NULL, NULL)
						&& ground_surface_normal.k > 0.3f)
					{
						falling_to_our_deaths = false;
					}
				}
				collision_log_end_user(THIS_FILE, 4696);

#ifndef TAG_BUILD
				if (biped->unit.actor_index != NONE)
				{
					long actor_index = biped->unit.actor_index;

					if (falling_to_our_deaths)
					{
						actor_say(_dialogue_vehicle_falling, actor_index, NONE, NONE, NULL);
					}
					else if (vehicle->object.up.k > 0.6f && magnitude3d(&vehicle->object.angular_velocity) < 90.0f * _pi / 180.0f)
					{
						actor_say(_dialogue_vehicle_woohoo, actor_index, NONE, NONE, NULL);
					}
					else
					{
						actor_say(_dialogue_vehicle_scared, actor_index, NONE, NONE, NULL);
					}
				}
#endif
			}
		}
	}
}

static void biped_falling_damage(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 4767, biped);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	s_game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, s_game_globals_falling_damage);
	bool immune_to_falling_damage = biped->unit.flags.test(_unit_no_falling_damage_bit)
		|| match_assert_return(THIS_FILE, 4771, biped_definition)->biped.flags.test(_biped_immune_to_falling_damage_bit)
		|| biped->object.damage_flags.test(_object_cannot_take_damage_bit);
	real biped_object_translational_velocity_k;
	real_vector3d translational_velocity;
	bool riding_vehicle = false;

	if (!game_is_multiplayer())
	{
		real crouch_velocity_delta;

		object_get_velocities(biped_index, &translational_velocity, NULL);
		biped_object_translational_velocity_k = translational_velocity.k;

		if (biped->biped.flags.test(_biped_crouch_velocity_delta_applied_bit)
			&& biped_calculate_crouch_velocity_delta(biped_index, &crouch_velocity_delta))
		{
			biped_object_translational_velocity_k = biped_object_translational_velocity_k - crouch_velocity_delta;
		}
		{
			real_vector3d local_velocity;

			if (object_get_early_mover_local_space_velcotiy(biped_index, &local_velocity, false))
			{
				biped_object_translational_velocity_k = biped_object_translational_velocity_k - local_velocity.k;
			}
		}

		if (!immune_to_falling_damage && biped->object.parent_object_index != NONE)
		{
			object_datum *parent_object = object_get(biped->object.parent_object_index);

			if (FLAG(parent_object->object.object_identifier.get_type()) & _object_mask_vehicle)
			{
				vehicle_definition *vehicle_definition = vehicle_definition_get(parent_object->definition_index);

				if (vehicle_definition->vehicle.flags.test(_vehicle_kills_riders_at_terminal_velocity_bit))
				{
					real_vector3d parent_translational_velocity;

					object_get_velocities(biped_index, &parent_translational_velocity, NULL);
					biped_object_translational_velocity_k = parent_translational_velocity.k;
				}
				else
				{
					riding_vehicle = true;
				}
			}
		}

		match_assert(THIS_FILE, 4823, !game_is_predicted());

		if (cheat.jetpack && biped->unit.player_index != NONE)
		{
		}
		else if (!riding_vehicle
			&& biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground
			&& biped_object_translational_velocity_k < -falling_damage->runtime_maximum_falling_velocity)
		{
			if (!immune_to_falling_damage && !biped->object.damage_flags.test(_object_dead_bit))
			{
				biped->biped.flags.set(_biped_falling_to_his_death_bit, true);
				if (biped->unit.player_index != NONE)
				{
					director_set_quick_death_camera(biped_index);
				}

				{
					s_damage_data damage_data;

					damage_data_new(&damage_data, falling_damage->maximum_distance_damage.index);
					damage_data.damage_reporting_info = damage_reporting_info_build(_damage_reporting_type_falling_damage, _damage_reporting_modifier_none);
					SET_FLAG(damage_data.flags, _damage_kill_instantly_bit, true);
					damage_compute_damage_owner_from_object_index(biped_index, &damage_data.damage_owner);
					object_cause_damage_simple(&damage_data, biped_index);
				}
			}

			if (!game_is_multiplayer() && biped->object.flags.test(_object_outside_of_map_bit) && biped->unit.player_index == NONE)
			{
#ifndef TAG_BUILD
				if (!simulation_query_object_is_predicted(biped_index))
#endif
				{
					error(_error_silent, "WARNING: %s reached terminal velocity outside world (%f %f %f) and was erased",
						object_describe(biped_index),
						biped->object.relative_position.x,
						biped->object.relative_position.y,
						biped->object.relative_position.z);
					object_delete(biped_index);
				}
			}
		}
	}
}

static bool biped_update_dead(long biped_index, unit_animation_control_data *animation, s_character_physics_update_input_datum *physics_input)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 4917, biped)->object.animation_manager);
	bool awake = false;

	if (biped_in_airborne_state(biped_index)
		&& !biped->object.physics_flags.test(_object_at_rest_bit)
		&& object_node_orientations_frozen(biped_index))
	{
		object_freeze_node_orientations(biped_index, false);
		object_start_interpolation(biped_index, k_standard_interpolation_time);
		unit_animation_set_seat_and_state(biped_index, _string_id_current, _string_id_airborne_dead, 0.0f, FLAG(_stop_current_animation_bit) | FLAG(_disable_transitions_bit));
		awake = true;
	}
	else if (animation_manager->state_channel_finished()
		&& !object_node_orientations_frozen(biped_index)
		&& animation_manager->get_state_name() != _string_id_airborne_dead)
	{
		object_freeze_node_orientations(biped_index, true);
	}
	else if (biped->biped.relaxation_state != _biped_relaxation_state_none)
	{
		animation->mode_desired = _string_id_current;
		animation->state_desired = _string_id_landing_dead;
		animation->state_is_urgent = false;
		animation->crouching = false;
		if (biped->biped.relaxation_state == _biped_relaxation_state_in_progress)
		{
			awake = true;
		}
	}
	else
	{
		if (biped_in_airborne_state(biped_index)
			&& unit_animation_test_seat_and_state(biped_index, _string_id_current, _string_id_airborne_dead))
		{
			if (animation_manager->get_state_name() == _string_id_airborne_dead)
			{
				biped_apply_rotation(biped_index);
			}
			if (animation_manager->paused())
			{
				animation_manager->pause_playback(false);
			}
			animation->state_desired = _string_id_airborne_dead;
			biped_verify_object_vectors(biped_index, "post-dying-airborne");
			awake = true;
		}
		else
		{
			if (animation_manager->get_state_name() == _string_id_airborne_dead)
			{
				biped->biped.bank = 0.0f;
				physics_input->flying.bank = biped->biped.bank;
				biped->biped.physics.snap_facing(&biped->object.forward, &biped->object.up, physics_input);
			}
			animation->state_desired = _string_id_landing_dead;
			biped_verify_object_vectors(biped_index, "post-dying");
		}

		if (!biped->object.damage_flags.test(_object_dead_bit)
			&& biped_definition->biped.flags.test(_biped_dead_physics_when_stunned_bit)
			&& biped_is_stunned(biped_index))
		{
			animation->mode_desired = _string_id_crouch;
			animation->state_desired = _string_id_idle;
			animation->state_is_urgent = true;
			animation->crouching = true;
			awake = true;
		}
		else
		{
			animation->crouching = false;
		}
	}

	return awake;
}

static void biped_apply_rotation(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	real_vector3d axis = biped->object.angular_velocity;
	real angle = normalize3d(&axis) * game_tick_length();
	real cosine_angle = cosine(angle);
	real sine_angle = sine(angle);

	rotate_vector_about_axis(&biped->object.forward, &axis, sine_angle, cosine_angle);
	normalize3d(&biped->object.forward);
	{
		real_vector3d new_up = biped->object.up;
		real_vector3d new_right;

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

void biped_stun(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 5007, biped);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 5009, biped_definition);

	biped->biped.stun_ticks = _tmpl_CEILING<long>(game_seconds_to_ticks_round(biped_definition->biped.stun_duration), UNSIGNED_CHAR_MAX);
#ifndef TAG_BUILD
	unit_scream(biped_index, _vocalization_stun, NONE, NULL);
#endif

	if (biped->biped.stun_ticks > 1
		&& biped_definition->biped.flags.test(_biped_dead_physics_when_stunned_bit)
		&& biped->biped.physics.get_mode() != c_character_physics_component::_mode_dead)
	{
		long maximum_stagger_ticks = biped->biped.stun_ticks >> 1;

		if (maximum_stagger_ticks > 0)
		{
			biped->biped.stun_ticks += _random_range(get_random_seed_address(), "staggering sentinel stun durations", THIS_FILE, 5027, 0, biped->biped.stun_ticks >> 1);
		}
		object_set_at_rest(biped_index, false);
		biped->biped.physics.set_mode(c_character_physics_component::_mode_dead);
	}
}

bool biped_is_stunned(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	return biped->biped.stun_ticks > 0;
}

bool biped_in_airborne_state(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	return !biped->object.physics_flags.test(_object_at_rest_bit)
		&& biped->biped.flags.test(_biped_airborne_bit)
		&& biped->biped.airborne_ticks >= game_seconds_to_ticks_round(0.18f)
		&& (biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground
			|| biped->biped.physics.get_mode() == c_character_physics_component::_mode_dead)
		&& biped->object.parent_object_index == NONE;
}

static void biped_update_airborne(long biped_index, unit_animation_control_data *animation)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *definition = biped_definition_get(biped->definition_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 5063, biped)->object.animation_manager);

	match_assert(THIS_FILE, 5065, biped_in_airborne_state(biped_index));

	if (!game_is_predicted())
	{
		biped_falling_damage(biped_index);
	}

	if (definition->biped.flags.test(_biped_rotate_while_airborne_bit))
	{
		string_id action_name = unit_animation_get_action_name(biped_index);

		if (action_name == _string_id_melee_airborne || action_name == _string_id_leap_melee)
		{
			real_vector3d angular_acceleration_axis;
			real jump_rotation_magnitude = _real_random_range(get_random_seed_address(), "biped-jump-rotation-magnitude", THIS_FILE, 5081, 90.0f * k_degrees_to_radians, 150.0f * k_degrees_to_radians);
			bool valid_axis = false;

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
				vector3d_from_angle(&angular_acceleration_axis, _real_random_range(get_random_seed_address(), "biped-jump-rotation-angle", THIS_FILE, 5098, 0.0f, 2.0f * _pi));
			}
			point_from_line3d((real_point3d *)&biped->object.angular_velocity, &angular_acceleration_axis, (game_tick_length() * jump_rotation_magnitude), (real_point3d *)&biped->object.angular_velocity);
		}
		biped_apply_rotation(biped_index);
	}

	if (animation_manager->get_state_name() == _string_id_leap_start || animation_manager->get_state_name() == _string_id_leap_airborne)
	{
		animation->state_desired = _string_id_leap_airborne;
	}
	else
	{
		animation->state_desired = _string_id_airborne;
	}

	biped_verify_object_vectors(biped_index, "post-airborne");
}

void biped_stop_landing(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	biped->biped.landing = NONE;
	biped->biped.landing_recovery_counter = 0;
	biped->biped.landing_recovery_time = 0;
}

static void biped_start_landing(long biped_index, real landing_velocity)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 5137, biped);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 5139, biped_definition);
	bool ejection_hard_landing = biped->biped.flags.test(_biped_ejected_from_seat_bit);
	real minimum_soft_landing_velocity = biped_definition->biped.minimum_soft_landing_velocity;
	real minimum_hard_landing_velocity = biped_definition->biped.minimum_hard_landing_velocity;
	real maximum_hard_landing_velocity = biped_definition->biped.maximum_hard_landing_velocity;

	if (!ejection_hard_landing && landing_velocity < minimum_soft_landing_velocity)
	{
	}
	else
	{
		real landing_scale;
		real landing_scale_range;
		real maximum_landing_time;
		short landing = NONE;

		if (ejection_hard_landing)
		{
			landing_scale = maximum_hard_landing_velocity;
			landing_scale_range = maximum_hard_landing_velocity - minimum_hard_landing_velocity;
			maximum_landing_time = biped_definition->biped.maximum_hard_landing_time;
			landing = _biped_landing_hard;
			biped->biped.flags.set(_biped_ejected_from_seat_bit, false);
		}
		else if (landing_velocity < minimum_hard_landing_velocity)
		{
			landing_scale = landing_velocity - minimum_soft_landing_velocity;
			landing_scale_range = minimum_hard_landing_velocity - minimum_soft_landing_velocity;
			maximum_landing_time = biped_definition->biped.maximum_soft_landing_time;
			landing = _biped_landing_soft;
		}
		else
		{
			landing_scale = landing_velocity;
			landing_scale_range = maximum_hard_landing_velocity - minimum_hard_landing_velocity;
			maximum_landing_time = biped_definition->biped.maximum_hard_landing_time;
			landing = _biped_landing_hard;
		}

		if (landing_scale_range > 0.0f)
		{
			long landing_recovery_ticks;

			landing_scale = landing_scale / landing_scale_range;
			landing_scale = PIN(landing_scale, 0.0f, 1.0f);
			landing_recovery_ticks = game_seconds_to_ticks_round(landing_scale * maximum_landing_time);
			if (landing_recovery_ticks > 0)
			{
				biped->biped.landing = landing;
				biped->biped.landing_recovery_counter = 0;
				biped->biped.landing_recovery_time = MIN(landing_recovery_ticks, CHAR_MAX);
			}
		}
	}
}

static void biped_update_landing(long biped_index, unit_animation_control_data *animation)
{
	biped_datum *biped = biped_get(biped_index);
	bool finished;

	match_assert(THIS_FILE, 5219, biped->biped.landing!=NONE);

	biped->biped.landing_recovery_counter = biped->biped.landing_recovery_counter + 1;
	finished = IN_RANGE(biped->biped.landing_recovery_counter, biped->biped.landing_recovery_time, 1);

	if (biped->biped.landing_recovery_counter >= biped->biped.landing_recovery_time)
	{
		biped_stop_landing(biped_index);
	}

	if (biped->biped.landing == _biped_landing_soft
		&& (animation->state_desired == _string_id_move_front
			|| animation->state_desired == _string_id_move_back
			|| animation->state_desired == _string_id_move_left
			|| animation->state_desired == _string_id_move_right)
		&& biped->biped.landing_recovery_counter >= biped->biped.landing_recovery_time >> 1)
	{
		biped_stop_landing(biped_index);
	}

	if (!cinematic_in_progress() && (biped->biped.landing_recovery_counter == 1 || finished))
	{
		biped_make_footstep(biped_index, _material_effect_biped_jump_land, _contact_point_both_feet, 1.0f);
	}

	if (biped->biped.landing != NONE)
	{
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 5262, biped)->object.animation_manager);

		if ((animation_manager->get_state_name() == _string_id_leap_airborne || animation_manager->get_state_name() == _string_id_leap_land)
			&& unit_animation_test_seat_and_state(biped_index, _string_id_current, _string_id_leap_land))
		{
			animation->state_desired = _string_id_leap_land;
		}
		else if (biped->biped.landing == _biped_landing_hard)
		{
			animation->state_desired = _string_id_land_hard;
		}
		else if (biped->biped.landing == _biped_landing_soft)
		{
			animation->state_desired = _string_id_land_soft;
		}

		biped_verify_object_vectors(biped_index, "post-landing");
	}
}

static void biped_update_slipping(long biped_index, unit_animation_control_data *animation)
{
	biped_datum *biped = biped_get(biped_index);

	if (game_ticks_to_seconds(biped->biped.slipping_ticks) > 0.1f)
	{
		real_vector3d translational_velocity;
		real velocity_squared;

		object_get_velocities(biped_index, &translational_velocity, NULL);
		velocity_squared = magnitude_squared3d(&translational_velocity);
		if (velocity_squared > 1.0f)
		{
			biped_make_footstep(biped_index, _material_effect_biped_sliding, _contact_point_both_feet, 1.0f);
		}
	}

	biped_verify_object_vectors(biped_index, "post-slipping");
}

static bool biped_update_jumping(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	bool const unit_control_jump = TEST_BIT_64(biped->unit.control_flags, _unit_control_jump_bit);
	bool jumped = false;

	if (biped->biped.jump_recovery_timer < CHAR_MAX)
	{
		biped->biped.jump_recovery_timer = biped->biped.jump_recovery_timer + 1;
	}

	if (unit_control_jump)
	{
		long jump_maximum_latency = game_seconds_to_ticks_round(0.3f);

		if ((biped->unit.player_index == NONE || biped->biped.jump_control_ticks < jump_maximum_latency)
			&& game_ticks_to_seconds(biped->biped.jump_recovery_timer) > 0.16f
			&& !biped_in_airborne_state(biped_index)
			&& biped->biped.landing != _biped_landing_hard
			&& biped_jump(biped_index))
		{
			biped->biped.jump_control_ticks = (char)jump_maximum_latency;
			jumped = true;
		}
		if (biped->biped.jump_control_ticks < CHAR_MAX)
		{
			biped->biped.jump_control_ticks = biped->biped.jump_control_ticks + 1;
		}
	}
	else
	{
		biped->biped.jump_control_ticks = 0;
	}

	if (cheat.jetpack && biped->unit.player_index != NONE)
	{
		if (TEST_BIT_64(biped->unit.control_flags, _unit_control_cheat_jetpack_bit)
			|| (TEST_BIT_64(biped->unit.control_flags, _unit_control_crouch_modifier_bit) && biped_in_airborne_state(biped_index)))
		{
			real const jetpack_minimum_thrust = 9.0f;
			real const jetpack_maximum_thrust = 45.0f;
			real const jetpack_maximum_speed = 40.0f;
			real const jetpack_damping_scale = 0.8f;
			real_vector3d velocity;

			object_get_velocities(biped_index, &velocity, NULL);
			if (TEST_BIT_64(biped->unit.control_flags, _unit_control_cheat_jetpack_bit))
			{
				real speed = MAX(0.0f, dot_product3d(&velocity, &biped->unit.aiming_vector));
				real speed_scale = PIN(speed / jetpack_maximum_speed, 0.0f, 1.0f);
				real thrust_magnitude = -jetpack_maximum_thrust * (speed_scale * speed_scale) + (jetpack_maximum_thrust - jetpack_minimum_thrust) * speed_scale + jetpack_minimum_thrust;
				real_vector3d perpendicular_velocity;

				point_from_line3d((real_point3d *)&velocity, &biped->unit.aiming_vector, -speed, (real_point3d *)&perpendicular_velocity);
				point_from_line3d((real_point3d *)&velocity, &perpendicular_velocity, jetpack_damping_scale - 1.0f, (real_point3d *)&velocity);
				point_from_line3d((real_point3d *)&velocity, &biped->unit.aiming_vector, game_tick_length() * thrust_magnitude, (real_point3d *)&velocity);
				biped_force_airborne(biped_index);
			}
			else
			{
				scale_vector3d(&velocity, jetpack_damping_scale - 1.0f, &velocity);
			}
			object_set_velocities(biped_index, &velocity, NULL);
		}
	}

	return jumped;
}

/* empty in the tools */
bool biped_jump(long biped_index)
{
#ifdef TAG_BUILD
	return true;
#else
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 5411, biped);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &biped->object.animation_manager);
	bool jump = false;

	if (!biped_in_airborne_state(biped_index) && biped->biped.landing != _biped_landing_hard)
	{
		real jump_magnitude = match_assert_return(THIS_FILE, 5420, biped_definition)->biped.jump_velocity;
		real_vector3d new_velocity;
		real_vector3d early_mover_local_space_velocity;
		bool has_local_velocity = false;

		has_local_velocity = object_get_early_mover_local_space_velcotiy(biped_index, &early_mover_local_space_velocity, false);
		jump = true;

		if (biped->unit.player_index != NONE)
		{
			s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);

			/* an original bug: stun_jumping_penalty is meant, which nothing reads */
			jump_magnitude *= 1.0f - biped->unit.movement_stun * player_information->stun_turning_penalty;
		}

		if (cheat.super_jump && biped->unit.player_index != NONE)
		{
			jump_magnitude *= 4.0f;
		}

		{
			real_vector3d translational_velocity;
			real_vector3d relative_velocity;
			real existing_jump_magnitude;

			object_get_velocities(biped_index, &translational_velocity, NULL);
			new_velocity = translational_velocity;
			relative_velocity = translational_velocity;

			if (has_local_velocity)
			{
				subtract_vectors3d(&relative_velocity, &early_mover_local_space_velocity, &relative_velocity);
			}

			existing_jump_magnitude = dot_product3d(&relative_velocity, &biped->object.up);
			if (existing_jump_magnitude < jump_magnitude)
			{
				point_from_line3d((real_point3d *)&new_velocity, &biped->object.up, jump_magnitude - existing_jump_magnitude, (real_point3d *)&new_velocity);
			}
		}

		{
			long actor_index = biped->unit.actor_index;

			if (actor_index != NONE)
			{
				bool leaping = animation_manager->get_state_name() == _string_id_leap_start || animation_manager->get_state_name() == _string_id_leap_airborne;

				jump = actor_aim_jump(actor_index, biped_index, leaping, jump_magnitude, &new_velocity);
				if (jump && has_local_velocity)
				{
					add_vectors3d(&early_mover_local_space_velocity, &new_velocity, &new_velocity);
				}
			}
		}

		if (jump)
		{
			biped_make_footstep(biped_index, _material_effect_biped_jump, _contact_point_both_feet, 1.0f);
			biped_force_airborne(biped_index);
			biped->biped.jump_recovery_timer = 0;
			object_set_velocities(biped_index, &new_velocity, NULL);
		}
	}

	return jump;
#endif
}

void biped_died(long biped_index, long death_acceleration_node_index, real_vector3d const *death_acceleration, bool created_dead)
{
	c_profile_section_scoped profile_scope_biped_died(&profile_section_biped_died);
	biped_datum *biped = biped_get(biped_index);

	match_assert(THIS_FILE, 5509, game_is_predicted()||TEST_FLAG(biped->object.damage_flags, _object_dead_bit));

	if (biped->biped.physics.get_mode() != c_character_physics_component::_mode_dead)
	{
		if (biped->object.parent_object_index == NONE)
		{
			biped_datum *biped = biped_get(biped_index);

			if (biped_in_airborne_state(biped_index))
			{
				real_vector3d translational_velocity;

				object_get_velocities(biped_index, &translational_velocity, NULL);
				if (dot_product3d(global_up3d, &translational_velocity) > 0.001f)
				{
					biped_definition *biped_definition = biped_definition_get(biped->definition_index);
					real collision_height_difference = biped_definition->biped.physics.collision_height_crouching - 2.0f * biped_definition->biped.physics.collision_radius;

					if (collision_height_difference > 0.0f)
					{
						real vertical_offset = _tmpl_CEILING<real>(collision_height_difference, 2.0f * get_havok_constants()->havok_collision_tolerance);
						real_point3d origin;

						object_get_origin(biped_index, &origin);
						origin.z += vertical_offset;
						object_set_position(biped_index, &origin, NULL, NULL, NULL);
					}
				}
			}
		}

		biped_enter_dead_physics(biped_index);

		if (death_acceleration && death_acceleration_node_index != NONE)
		{
			biped->biped.physics.get_mode_dead()->set_death_node_acceleration(death_acceleration_node_index, death_acceleration);
		}
	}

	if (created_dead)
	{
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 5552, biped)->object.animation_manager);

		unit_animation_set_seat_and_state(biped_index, _string_id_current, _string_id_landing_dead, 0.0f, FLAG(_stop_current_animation_bit) | FLAG(_disable_transitions_bit));
		animation_manager->go_to_end_of_state_animation();
		animation_manager->pause_playback(true);
		animation_manager->stop_interpolation();
		biped->biped.flags.set(_biped_created_dead_bit, true);
	}
}

void biped_resurrect(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	biped_exit_relaxation(biped_index, true);
	biped_enter_default_physics(biped_index);
	if (!biped->object.physics_flags.test(_object_connected_to_physics_bit))
	{
		object_reconnect_to_physics(biped_index);
	}
}

void biped_notify_early_mover_deleted(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_dead)
	{
		biped->biped.physics.get_mode_dead()->notify_off_ground();
		biped->biped.physics.get_mode_dead()->exit_localized_resting_physics(biped_index);
		biped_exit_relaxation(biped_index, true);
	}
}

static void biped_try_to_make_footsteps(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	bool play_stop_shuffle = false;
	bool play_turn_shuffle = false;

	switch (biped->biped.state)
	{
	case _biped_state_moving:
		biped->biped.stop_ticks = 1;
		break;
	case _biped_state_idle:
		if (biped->biped.stop_ticks > 0)
		{
			biped->biped.stop_ticks++;
			if (game_ticks_to_seconds(biped->biped.stop_ticks) > 0.1f)
			{
				biped->biped.stop_ticks = 0;
				play_stop_shuffle = true;
			}
		}
		break;
	default:
		biped->biped.stop_ticks = 0;
		break;
	}

	if (!play_stop_shuffle)
	{
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 5627, biped)->object.animation_manager);
		string_id state_name = animation_manager->get_state_name();

		if ((state_name == _string_id_turn_left || state_name == _string_id_turn_right) && animation_manager->get_state_animation_time() == 0.0f)
		{
			play_turn_shuffle = true;
		}
	}

	if (play_stop_shuffle || play_turn_shuffle)
	{
		real scale = 1.0f;

		if (play_stop_shuffle)
		{
			scale = biped->biped.footstep_scale * (1.0f / 127.0f);
			scale = PIN(scale, 0.0f, 1.0f);
		}
		biped_make_footstep(biped_index, _material_effect_biped_shuffle, _contact_point_both_feet, scale);
		biped->biped.footstep_scale = 0;
	}
}

static void biped_make_footstep(long biped_index, e_effect_type effect_type, e_contact_point contact_point_index, real scale)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 5667, biped);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	real_point3d contact_point;

	collision_log_begin_user(THIS_FILE, 5671, _collision_user_bipeds);

#ifdef TAG_BUILD
	if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground && match_assert_return(THIS_FILE, 5674, biped_definition)->object.material_effects.index != NONE)
#else
	bool const on_ground = biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground;
	bool play_footstep = false;

	if (on_ground && match_assert_return(THIS_FILE, 5674, biped_definition)->object.material_effects.index != NONE)
	{
		play_footstep = true;
	}

	if (play_footstep)
#endif
	{
		{
			object_marker marker;

			if (contact_point_index < biped_definition->biped.contact_points.count &&
				object_get_markers_by_string_id(biped_index, TAG_BLOCK_GET_ELEMENT(&biped_definition->biped.contact_points, contact_point_index, biped_contact_point)->marker_name, &marker, 1))
			{
				contact_point = marker.matrix.position;
			}
			else
			{
				object_get_origin(biped_index, &contact_point);
			}
		}

		if (biped->object.physics_flags.test(_object_connected_to_physics_bit))
		{
			c_global_material_type ground_material_type = biped->biped.physics.get_mode_ground()->get_ground_material_type();
			real_point3d water_sample_point;
			c_global_material_type underwater_material_type;

			object_get_origin(biped_index, &water_sample_point);
			water_sample_point.z += get_havok_constants()->havok_collision_tolerance;
			if (scenario_location_underwater(&biped->object.location, &water_sample_point, &underwater_material_type))
			{
				ground_material_type = underwater_material_type;
			}

			material_effect_new(
				biped_definition->object.material_effects.index,
				biped_index,
				effect_type,
				(e_sweetener_size)biped_definition->object.sweetener_size,
				ground_material_type,
				&contact_point,
				global_down3d,
				biped->biped.physics.get_mode_ground()->get_ground_plane(),
				&biped->object.location,
				scale);
		}
		else if (biped->object.parent_object_index == NONE)
		{
			s_model_definition *model_definition = model_definition_get(biped_definition->object.model.index);
			long ray_cast_origin_node_index = 0;

			if (IN_RANGE(ray_cast_origin_node_index, 0, model_definition->runtime_nodes.count - 1))
			{
				real_point3d collision_origin = object_get_node_matrix(biped_index, (short)ray_cast_origin_node_index)->position;
				real_vector3d collision_vector;
				collision_result result;

				/* too late: the ray already starts at the first node */
				for (long node_index = 0; node_index < model_definition->runtime_nodes.count; node_index++)
				{
					s_model_node *node = TAG_BLOCK_GET_ELEMENT(&model_definition->runtime_nodes, node_index, s_model_node);

					if (node->name == _string_id_pelvis)
					{
						ray_cast_origin_node_index = node_index;
						break;
					}
				}

				point_from_line3d(&collision_origin, global_up3d, 0.1f, &collision_origin);
				scale_vector3d(global_down3d, 1.0f, &collision_vector);
#ifndef TAG_BUILD
				if (collision_test_vector(_collision_test_pathfinding_flags, &collision_origin, &collision_vector, NONE, NONE, &result))
				{
					material_effect_new(
						biped_definition->object.material_effects.index,
						biped_index,
						effect_type,
						(e_sweetener_size)biped_definition->object.sweetener_size,
						result.global_material_type,
						&collision_origin,
						global_down3d,
						global_up3d,
						&biped->object.location,
						scale);
				}
#endif
			}
		}
	}

	collision_log_end_user(THIS_FILE, 5741);
}

void biped_handle_footfall_events(long biped_index, real event_scale, s_animation_key_event const *key_event)
{
	if (object_has_animation_manager(biped_index))
	{
		biped_datum *biped = biped_get(biped_index);
		object_datum *object = object_get(biped_index);
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(biped_index, object, &match_assert_return(THIS_FILE, 5756, object)->object.animation_manager);
		bool biped_walking = magnitude_squared3d(&biped->object.translational_velocity) <= 2.25f;
		real scale = 1.0f;
		bool is_blending = animation_manager->blended_animation_underway();
		long quantized_footstep_scale;
		e_effect_type effect_type;

		if (is_blending)
		{
			scale = 1.0f - animation_manager->get_animation_blend_scale();
			scale = PIN(scale, 0.0f, 1.0f);
			if (scale < 0.5f)
			{
				biped_walking = true;
			}
		}

		quantized_footstep_scale = (long)(scale * 127.0f);
		biped->biped.footstep_scale = (char)PIN(quantized_footstep_scale, 0, 127);

		if (!biped_walking)
		{
			if (biped->biped.flags.test(_biped_sprinting_bit))
			{
				effect_type = _material_effect_biped_sprint;
			}
			else
			{
				effect_type = _material_effect_biped_run;
			}
		}
		else
		{
			effect_type = _material_effect_biped_walk;
		}

		switch (key_event->key_frame_type)
		{
		case _animation_frame_event_left_foot_bit:
			biped_make_footstep(biped_index, effect_type, _contact_point_left_foot, scale);
			break;
		case _animation_frame_event_right_foot_bit:
			biped_make_footstep(biped_index, effect_type, _contact_point_right_foot, scale);
			break;
		case _animation_frame_event_both_feet_shuffle_bit:
			biped_make_footstep(biped_index, _material_effect_biped_shuffle, _contact_point_both_feet, scale);
			break;
		case _animation_frame_event_body_impact_bit:
			biped_make_footstep(biped_index, _material_effect_biped_bodyfall, _contact_point_both_feet, scale);
			break;
		}
	}
}

bool biped_should_override_deactivation(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	bool result = false;

	if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground)
	{
		result = biped_in_airborne_state(biped_index);
	}

	return result;
}

long biped_get_current_weapon(long biped_index)
{
	long result = NONE;
	biped_datum *biped = biped_get(biped_index);

	if (biped->object.parent_object_index != NONE)
	{
		object_datum *parent_object = object_get(biped->object.parent_object_index);

		if (TEST_MASK(FLAG(parent_object->object.object_identifier.get_type()), _object_mask_unit))
		{
			unit_datum *parent_unit = (unit_datum *)parent_object;

			if (parent_unit->unit.weapon_control_unit_index == biped_index)
			{
				result = unit_get_active_primary_weapon(biped->object.parent_object_index, NULL);
			}
		}
	}

	if (result == NONE)
	{
		result = unit_get_current_primary_weapon(biped_index);
	}

	return result;
}

void biped_impulse_vehicle_seat(long biped_index, e_biped_seat_impulse_type biped_seat_impulse_type)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->object.parent_object_index != NONE && TEST_MASK(FLAG(object_get_type(biped->object.parent_object_index)), _object_mask_vehicle))
	{
		biped_definition *biped_definition = biped_definition_get(biped->definition_index);
		vehicle_datum *vehicle = vehicle_get(biped->object.parent_object_index);

		/* an original bug: the test is the wrong way round, getting in or out only pushes a vehicle that is attached to something */
		if (vehicle->object.parent_object_index != NONE)
		{
			vehicle_definition *vehicle_defintion = vehicle_definition_get(vehicle->definition_index);
			real_point3d biped_position;
			real acceleration_scale = 0.0f;

			object_get_origin(biped_index, &biped_position);

			switch (biped_seat_impulse_type)
			{
			case _biped_seat_impulse_exit:
				match_assert(THIS_FILE, 5884, vehicle_defintion);
				acceleration_scale = vehicle_defintion->vehicle.seat_exit_acceleration_scale;
				break;
			case _biped_seat_impulse_enter:
				match_assert(THIS_FILE, 5888, vehicle_defintion);
				acceleration_scale = vehicle_defintion->vehicle.seat_entrance_acceleration_scale;
				break;
			default:
				match_unreachable(THIS_FILE, 5892);
				break;
			}

			if (acceleration_scale > 0.0f && vehicle->object.havok_component_index != NONE)
			{
				c_havok_component *vehicle_havok_component = havok_component_get(vehicle->object.havok_component_index);
				long rigid_body_index = vehicle_havok_component->calculate_rigid_body_index_from_node_index(biped->object.parent_node_index);

				if (rigid_body_index != NONE)
				{
					real_vector3d acceleration_vector;

					scale_vector3d(
						global_down3d,
						game_tick_length() * acceleration_scale * (biped_definition->biped.physics.collision_mass / vehicle_havok_component->get_rigid_body_mass(rigid_body_index)) * global_gravity_get(),
						&acceleration_vector);
					vehicle_havok_component->rigid_body_apply_acceleration_at_point(rigid_body_index, &biped_position, &acceleration_vector);
				}
			}
		}
	}
}

bool biped_can_trade_weapon_with_player(long player_index, long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	bool result = false;

	if (biped->unit.actor_index != NONE)
	{
		player_datum *player = player_get(player_index);
		long weapon_index = unit_get_current_primary_weapon(biped_index);
		long player_weapon_index = unit_get_current_primary_weapon(player->unit_index);

		if (weapon_index != NONE && player_weapon_index != NONE)
		{
			real_point3d player_head;
			real_point3d biped_head;
			real_vector3d player_to_biped;
			real distance = 0.0f;

			unit_get_head_position(player->unit_index, &player_head);
			unit_get_head_position(biped_index, &biped_head);
			vector_from_points3d(&player_head, &biped_head, &player_to_biped);
			distance = normalize3d(&player_to_biped);

			if (distance > 0.0f && distance < 1.0f)
			{
				real_vector3d player_aiming;

				unit_get_aiming_vector(player->unit_index, &player_aiming);
				if (dot_product3d(&player_aiming, &player_to_biped) > 0.8f)
				{
					real_vector3d biped_facing;

					unit_get_facing_vector(biped_index, &biped_facing);
					if (dot_product3d(&biped_facing, &player_to_biped) < 0.0f)
					{
						unit_weapon_pickup_result pickup_result;
						unit_weapon_pickup_result pickup_result2;

						if (unit_can_pickup_weapon(biped_index, player_weapon_index, &pickup_result) &&
							pickup_result.can_swap_for_current[_unit_weapon_set_primary] &&
							unit_can_pickup_weapon(player->unit_index, weapon_index, &pickup_result2) &&
							pickup_result2.can_swap_for_current[_unit_weapon_set_primary])
						{
							result = true;
						}
					}
				}
			}
		}
	}

	return result;
}

c_character_physics_component::e_mode biped_get_movement_type(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	return biped->biped.physics.get_mode();
}

bool biped_test_position(long biped_index, real_point3d const *position)
{
	real const radius_inset = 0.0f;
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 5986, biped);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 5988, biped_definition);
	real_matrix4x3 transform;
	bool collides = false;
	hkShape const *shape = character_physics_definition_get_shape(&biped_definition->biped.physics, s_character_physics_definition::_shape_type_standing);

	object_get_world_matrix(biped_index, &transform);
	transform.position = *position;

	if (shape->getType() == HK_SHAPE_CAPSULE)
	{
		hkCapsuleShape const *capsule_shape = static_cast<hkCapsuleShape const *>(shape);
		hkCapsuleShape inset_capsule_shape(capsule_shape->getVertex(0), capsule_shape->getVertex(1), capsule_shape->getRadius() - radius_inset);

		collides = havok_world_shape_collides(&inset_capsule_shape, biped->object.havok_component_index, &transform, _havok_group_bipeds);
	}
	else
	{
		match_assert(THIS_FILE, 6006, shape->getType()==HK_SHAPE_TRANSFORM);
		hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(shape);
		match_assert(THIS_FILE, 6008, transform_shape->getChildShape()->getType()==HK_SHAPE_SPHERE);
		hkSphereShape const *sphere = static_cast<hkSphereShape const *>(transform_shape->getChildShape());
		hkSphereShape inset_sphere_shape(sphere->getRadius() - radius_inset);
		hkTransformShape inset_sphere_transform(&inset_sphere_shape);

		inset_sphere_transform.setTransform(transform_shape->getTransform());
		collides = havok_world_shape_collides(&inset_sphere_transform, biped->object.havok_component_index, &transform, _havok_group_bipeds);
	}

	return !collides;
}

void biped_enter_posture_physics(long biped_index, real_point3d const *origin)
{
	biped_datum *biped = biped_get(biped_index);

	biped_stop_landing(biped_index);
	biped->biped.physics.set_mode(c_character_physics_component::_mode_posture);
	object_set_position(biped_index, origin, NULL, NULL, NULL);
}

void biped_enter_climbing_physics(long biped_index, real_point3d const *origin)
{
	biped_datum *biped = biped_get(biped_index);

	biped_stop_landing(biped_index);
	biped->biped.physics.set_mode(c_character_physics_component::_mode_climbing);
	object_set_position(biped_index, origin, NULL, NULL, NULL);
}

void biped_enter_flying_physics(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	biped->biped.physics.set_mode(c_character_physics_component::_mode_flying);
	biped->biped.landing = NONE;
	biped->biped.landing_recovery_counter = 0;
	biped->biped.landing_recovery_time = 0;
}

void biped_enter_ground_physics(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	biped->biped.physics.set_mode(c_character_physics_component::_mode_ground);
}

static void biped_enter_dead_physics(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	biped->biped.physics.set_mode(c_character_physics_component::_mode_dead);
	if (biped_in_airborne_state(biped_index))
	{
		biped->biped.physics.get_mode_dead()->notify_off_ground();
	}
}

static void biped_force_airborne(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	biped->biped.flags.set(_biped_airborne_bit, true);
	biped->biped.airborne_ticks = (char)game_seconds_to_ticks_round(0.18f);
	object_set_at_rest(biped_index, false);
}

void biped_sentinel_physics_translate_origin(long biped_index, real_vector3d const *translation, bool immediate)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.physics.is_sentinel_mode())
	{
		if (immediate)
		{
			real_point3d new_position;

			point_from_line3d(&biped->object.relative_position, translation, 1.0f, &new_position);
			object_set_position(biped_index, &new_position, NULL, NULL, NULL);
		}
		else
		{
			biped->biped.physics.get_mode_sentinel()->set_accumulated_sentinel_physics_translation(translation);
		}
	}
}

bool biped_physics_are_localized(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	bool result = false;

	if (biped->biped.physics.get_localized_physics_object_in_use_index() != NONE &&
		(biped->object.physics_flags.test(_object_was_in_local_physics_bit) ||
		biped->object.physics_flags.test(_object_in_local_physics_bit) ||
		biped->biped.physics.get_localized_physics_object_in_use_index() == biped->biped.physics.get_localized_physics_object_index()))
	{
		result = true;
	}

	return result;
}

void biped_enter_default_physics(long biped_index)
{
	switch (biped_get_default_movement_type(biped_index))
	{
	case c_character_physics_component::_mode_ground:
		biped_enter_ground_physics(biped_index);
		break;
	case c_character_physics_component::_mode_flying:
		biped_enter_flying_physics(biped_index);
		break;
	case c_character_physics_component::_mode_dead:
		biped_enter_dead_physics(biped_index);
		break;
	default:
		match_unreachable(THIS_FILE, 6155);
		break;
	}
}

static c_character_physics_component::e_mode biped_get_default_movement_type(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	c_character_physics_component::e_mode mode;

	if (biped->object.damage_flags.test(_object_dead_bit))
	{
		mode = c_character_physics_component::_mode_dead;
	}
	else
	{
		match_assert(THIS_FILE, 6176, biped_definition);
		mode = biped_definition->biped.physics.flags.test(s_character_physics_definition::_flying_bit) ? c_character_physics_component::_mode_flying : c_character_physics_component::_mode_ground;
	}

	return mode;
}

static void biped_get_sentinel_animation_node_position_and_velocity(long biped_index, real_point3d *position, real_vector3d *velocity)
{
	match_assert(THIS_FILE, 6188, position);
	match_assert(THIS_FILE, 6189, velocity);

	biped_datum *biped = biped_get(biped_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 6192, biped)->object.animation_manager);
	real_matrix4x3 root_matrix;

	object_get_world_matrix(biped_index, &root_matrix);
	if (animation_manager->get_pill_offset_data(position, velocity))
	{
		matrix4x3_transform_point(&root_matrix, position, position);
		matrix4x3_transform_vector(&root_matrix, velocity, velocity);
	}
	else
	{
		*position = root_matrix.position;
		*velocity = *global_zero_vector3d;
	}
}

long biped_calculate_better_melee_target(long biped_index, long target_unit_index_a, long target_unit_index_b)
{
	long better_melee_target_index = NONE;
	biped_datum *biped = biped_get(biped_index);
	bool is_energy_blade = weapon_is_melee_only(unit_get_current_primary_weapon(biped_index));

	if (target_unit_index_b == NONE)
	{
		s_biped_melee_target_parameters parameters_a;

		biped_calculate_melee_target_parameters(biped_index, target_unit_index_a, &biped->unit.aiming_vector, &parameters_a);
		if (biped_melee_target_parameters_in_range(&parameters_a, is_energy_blade))
		{
			better_melee_target_index = target_unit_index_a;
		}
	}
	else
	{
		s_biped_melee_target_parameters parameters_a;
		s_biped_melee_target_parameters parameters_b;
		bool a_in_range;
		bool b_in_range;

		biped_calculate_melee_target_parameters(biped_index, target_unit_index_a, &biped->unit.aiming_vector, &parameters_a);
		biped_calculate_melee_target_parameters(biped_index, target_unit_index_b, &biped->unit.aiming_vector, &parameters_b);
		a_in_range = biped_melee_target_parameters_in_range(&parameters_a, is_energy_blade);
		b_in_range = biped_melee_target_parameters_in_range(&parameters_b, is_energy_blade);

		if (a_in_range && b_in_range)
		{
			if (parameters_a.distance_to_target < 0.6f && parameters_b.distance_to_target < 0.6f)
			{
				better_melee_target_index = ABS(parameters_a.delta_angles.yaw) < ABS(parameters_b.delta_angles.yaw) ? target_unit_index_a : target_unit_index_b;
			}
			else
			{
				better_melee_target_index = parameters_a.distance_to_target < parameters_b.distance_to_target ? target_unit_index_a : target_unit_index_b;
			}
		}
		else if (a_in_range && !b_in_range)
		{
			better_melee_target_index = target_unit_index_a;
		}
		else if (!a_in_range && b_in_range)
		{
			better_melee_target_index = target_unit_index_b;
		}
	}

	return better_melee_target_index;
}

static void biped_calculate_melee_target_parameters(long biped_index, long biped_melee_target_index, real_vector3d const *aiming_vector, s_biped_melee_target_parameters *parameters)
{
	real_point3d sight_position;
	real_point3d base;
	real_point3d target_base;
	real height;
	real target_height;
	real width;
	real target_width;
	real_point3d target_position;
	real_vector3d aim_vector_to_target;

	match_assert(THIS_FILE, 6283, parameters!=NULL);

	biped_get_physics_pill_from_definition(biped_index, &base, &height, &width);
	biped_get_sight_position(biped_index, _unit_estimate_none, NULL, NULL, NULL, &sight_position);

	if (TEST_MASK(FLAG(object_get_type(biped_melee_target_index)), _object_mask_biped))
	{
		biped_get_physics_pill_from_definition(biped_melee_target_index, &target_base, &target_height, &target_width);
	}
	else
	{
		biped_datum *biped = biped_get(biped_index);
		object_datum *target_object = object_get(biped_melee_target_index);
		real_point3d point_a;
		real_point3d point_b;
		real target_distance;

		match_assert(THIS_FILE, 6297, TEST_BIT(_object_mask_physically_simulated, object_get_type(biped_melee_target_index)));

		if (calculate_closest_points_between_havok_components(biped->object.havok_component_index, target_object->object.havok_component_index, &point_a, &point_b, &target_distance))
		{
			target_base = point_b;
		}
		else
		{
			object_get_origin(biped_melee_target_index, &target_base);
		}
		target_height = 0.0f;
		target_width = 0.0f;
	}

	if (sight_position.z < target_base.z)
	{
		target_position = target_base;
	}
	else if (sight_position.z > target_base.z + target_height)
	{
		target_position = target_base;
		target_position.z += target_height;
	}
	else
	{
		target_position = target_base;
		target_position.z = sight_position.z;
	}

	vector_from_points3d(&sight_position, &target_position, &aim_vector_to_target);
	parameters->distance_to_target = normalize3d(&aim_vector_to_target);
	if (parameters->distance_to_target == 0.0f)
	{
		set_real_euler_angles2d(&parameters->delta_angles, 0.0f, _pi);
	}
	else
	{
		real min_distance = width + target_width;
		real_matrix3x3 rotation;

		parameters->distance_to_target -= min_distance;
		parameters->distance_to_target = FLOOR(parameters->distance_to_target, 0.0f);

		rotation.forward = *aiming_vector;
		generate_up_vector3d(&rotation.forward, &rotation.up);
		cross_product3d(&rotation.up, &rotation.forward, &rotation.left);
		matrix3x3_inverse_transform_vector(&rotation, &aim_vector_to_target, &aim_vector_to_target);
		euler_angles2d_from_vector3d(&parameters->delta_angles, &aim_vector_to_target);
	}
}

static bool biped_melee_target_parameters_in_range(s_biped_melee_target_parameters const *parameters, bool is_energy_blade)
{
	real distance = FLOOR(parameters->distance_to_target, 0.0f);
	bool in_range = false;

	if (distance < (is_energy_blade ? 2.0f : 1.2f))
	{
		/* an original bug: the energy blade reaches 2.0, and from about 1.7 on maximum_melee_yaw is negative, so no target is in range */
		real scale = distance / 1.2f;
		real maximum_melee_yaw = 15.0f * k_degrees_to_radians * scale + (1.0f - scale) * (50.0f * k_degrees_to_radians);

		in_range = IN_RANGE(parameters->delta_angles.yaw, -maximum_melee_yaw, maximum_melee_yaw) &&
			IN_RANGE(parameters->delta_angles.pitch, -(30.0f * k_degrees_to_radians), 30.0f * k_degrees_to_radians);
	}

	return in_range;
}

void biped_ragdoll(long biped_index)
{
	if (biped_index != NONE)
	{
		biped_datum *biped = biped_try_and_get(biped_index);

		if (biped)
		{
			biped->object.damage_flags.set(_object_die_act_of_god_silent_bit, true);
			biped->unit.flags.set(_unit_ragdoll_bit, true);
			object_wake(biped_index);
		}
	}
}

void biped_spawn_death_children(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 6398, biped_definition);

	if (biped_definition->biped.death_spawn_character.index != NONE && biped_definition->biped.flags.test(_biped_spawn_children_on_destroy_bit))
	{
		real_point3d origin;

		object_get_origin(biped_index, &origin);
#ifndef TAG_BUILD
		actor_spawn_death_character(biped_index, biped_definition->biped.death_spawn_character.index, biped_definition->biped.death_spawn_count, &origin);
#endif
	}
}

void biped_move_calculate_controlled_by_aiming(real_vector3d const *movement_vector, real_vector3d const *forced_aim_direction, real_vector3d const *current_facing_vector, short current_facing_direction, bool move_in_3d, real_vector3d *desired_facing_vector_ref, short *facing_direction_ref)
{
	match_assert(THIS_FILE, 6432, movement_vector);
	match_assert(THIS_FILE, 6433, forced_aim_direction);
	match_assert(THIS_FILE, 6434, current_facing_vector);

	real const default_aim_tolerance = 0.3f;
	real const sideways_aim_tolerance = 0.4f;
	bool moving = true;
	real_vector3d facings[NUMBER_OF_BIPED_FACINGS];
	long best_facing_index = _biped_facing_forward;

	if (move_in_3d)
	{
		facings[_biped_facing_forward] = *movement_vector;
		if (normalize3d(&facings[_biped_facing_forward]) == 0.0f)
		{
			facings[_biped_facing_forward] = *current_facing_vector;
			moving = false;
		}
		facings[_biped_facing_left] = *global_zero_vector3d;
	}
	else
	{
		facings[_biped_facing_forward] = *movement_vector;
		facings[_biped_facing_forward].k = 0.0f;
		if (normalize3d(&facings[_biped_facing_forward]) == 0.0f)
		{
			facings[_biped_facing_forward] = *current_facing_vector;
			moving = false;
		}
		set_real_vector3d(&facings[_biped_facing_left], -facings[_biped_facing_forward].j, facings[_biped_facing_forward].i, 0.0f);
	}

	if (!moving)
	{
		if (facing_direction_ref)
		{
			*facing_direction_ref = _biped_facing_forward;
		}

		if (desired_facing_vector_ref)
		{
			match_assert(THIS_FILE, 6482, forced_aim_direction!=NULL);

			if (move_in_3d)
			{
				*desired_facing_vector_ref = *forced_aim_direction;
			}
			else
			{
				*desired_facing_vector_ref = *forced_aim_direction;
				desired_facing_vector_ref->k = 0.0f;
				normalize3d_with_default(desired_facing_vector_ref, &facings[_biped_facing_forward]);
			}

			match_assert_valid_real_normal3d(THIS_FILE, 6495, desired_facing_vector_ref);
		}
	}
	else
	{
		real facing_to_moving_dot;
		real facing_to_aim_dot;
		real aim_to_moving_dot;
		real aim_to_left_dot;
		real vertical_aim_dot;
		real aiming_tolerance;
		bool aiming_within_movement_tolerance;
		bool aiming_vertically;

		negate_vector3d(&facings[_biped_facing_forward], &facings[_biped_facing_backward]);
		negate_vector3d(&facings[_biped_facing_left], &facings[_biped_facing_right]);

		facing_to_moving_dot = 1.0f;
		facing_to_aim_dot = 1.0f;
		aim_to_moving_dot = 1.0f;
		aim_to_left_dot = 1.0f;

		if (move_in_3d)
		{
			facing_to_moving_dot = dot_product3d(current_facing_vector, &facings[_biped_facing_forward]);
			facing_to_aim_dot = dot_product3d(current_facing_vector, forced_aim_direction);
			aim_to_moving_dot = dot_product3d(forced_aim_direction, &facings[_biped_facing_forward]);
			aim_to_left_dot = dot_product3d(forced_aim_direction, &facings[_biped_facing_left]);
		}
		else
		{
			facing_to_moving_dot = dot_product2d((real_vector2d const *)current_facing_vector, (real_vector2d const *)&facings[_biped_facing_forward]);
			facing_to_aim_dot = dot_product2d((real_vector2d const *)current_facing_vector, (real_vector2d const *)forced_aim_direction);
			aim_to_moving_dot = dot_product2d((real_vector2d const *)forced_aim_direction, (real_vector2d const *)&facings[_biped_facing_forward]);
			aim_to_left_dot = dot_product2d((real_vector2d const *)forced_aim_direction, (real_vector2d const *)&facings[_biped_facing_left]);
		}

		vertical_aim_dot = dot_product3d(forced_aim_direction, global_up3d);

		aiming_tolerance = default_aim_tolerance;
		if (fabs(facing_to_moving_dot) < 0.5f)
		{
			aiming_tolerance = sideways_aim_tolerance;
		}

		aiming_within_movement_tolerance = fabs(aim_to_moving_dot) > aiming_tolerance;
		aiming_vertically = fabs(vertical_aim_dot) > 0.9f;

		if (aiming_within_movement_tolerance || aiming_vertically)
		{
			if (aim_to_moving_dot >= 0.0f)
			{
				best_facing_index = _biped_facing_forward;
			}
			else
			{
				best_facing_index = _biped_facing_backward;
			}
		}
		else if (aim_to_left_dot >= 0.0f)
		{
			best_facing_index = _biped_facing_left;
		}
		else
		{
			best_facing_index = _biped_facing_right;
		}

		if (facing_direction_ref)
		{
			*facing_direction_ref = (short)best_facing_index;
		}

		if (desired_facing_vector_ref)
		{
			*desired_facing_vector_ref = facings[best_facing_index];
			match_assert_valid_real_normal3d(THIS_FILE, 6573, desired_facing_vector_ref);
		}
	}
}
