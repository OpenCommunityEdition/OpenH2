/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "ai/event_handling.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "effects/contrails.h"
#include "effects/effect_definitions.h"
#include "effects/effects.h"
#include "effects/material_effect_definitions.h"
#include "effects/material_effects.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "game/players.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_owner.h"
#include "objects/damage_reporting.h"
#include "objects/object_definitions.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "objects/widgets/widgets.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_usage.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collisions.h"
#include "physics/physics_constants.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_projectiles.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "..\\items\\projectiles.cpp"

static real const k_bounce_surface_k_threshold = 0.3f;

#define GUIDED_PROJECTILE_RANGE_INNER_DISTANCE 2.0f
#define GUIDED_PROJECTILE_RANGE_OUTER_DISTANCE 10.0f
#define GUIDED_PROJECTILE_RANGE_INNER_RADIUS 0.0f
#define GUIDED_PROJECTILE_RANGE_OUTER_RADIUS 0.8f
#define GUIDED_PROJECTILE_WANDER_PERIOD 3.0f

#define MAXIMUM_PROJECTILE_LEADING_TIME 2.0f
#define MAXIMUM_PROJECTILE_LEADING_DISTANCE 2.0f
#define MAXIMUM_ROBOTRON_STEERING_RADIUS 2.0f

enum
{
	MAXIMUM_PROJECTILE_COLLISIONS_PER_UPDATE = 10
};

/* ---------- prototypes */

static void projectile_translate(long projectile_index, real_vector3d *unswept_velocity);
static void projectile_set_action(long projectile_index, short action);
static void projectile_collision(long projectile_index, collision_result *collision, real_point3d *new_position, real_vector3d *new_velocity, real_vector3d *unswept_velocity, real time_left, long collision_count);
static void projectile_effect_new(long projectile_index, long definition_index, collision_result *collision, s_effect_creation_data *creation_data, e_effect_deterministic deterministic);
static void projectile_adjust_for_angular_velocity_change(long object_index);
static void projectile_calculate_maximum_damage_distance(long projectile_index);
static bool projectile_collision_test_line(long projectile_index, real_point3d const *new_position, collision_result *collision_result);
static void projectile_detonate(long projectile_index, bool first_collision, real time_left);
static long projectile_get_tracer_contrail_index(long projectile_index);
static void projectile_set_tracer_contrail_index(long projectile_index, long contrail_index);
static s_projectile_material_response_definition const *projectile_definition_find_material_response(projectile_definition *projectile_definition, c_global_material_type root_global_material_type);
static void projectile_get_effects(real_point3d const *origin, projectile_definition *projectile_definition, e_effect_type effect_type, c_global_material_type material_type, long *base_effect_index, long *sweetener_effect_index, long *secondary_effect_index, long *base_sound_index, long *sweetener_sound_index, long *secondary_sound_index);
static void projectile_get_effects_by_projectile(long projectile_index, real_point3d const *origin, projectile_definition *projectile_definition, e_effect_type effect_type, c_global_material_type material_type, long *base_effect_index, long *sweetener_effect_index, long *secondary_effect_index, long *base_sound_index, long *sweetener_sound_index, long *secondary_sound_index);
static real projectile_definition_get_velocity_multiplier(long projectile_definition_index, long player_index);

/* ---------- globals */

static profile_section projectile_action_update = { "projectile_action_update", NONE, true };
static profile_section projectile_update_c = { "projectile_update_c", NONE, true };
static profile_section projectile_update_bf = { "projectile_update_bf", NONE, true };
static profile_section projectile_update_be = { "projectile_update_be", NONE, true };
static profile_section projectile_update_bd = { "projectile_update_bd", NONE, true };
static profile_section projectile_update_bc = { "projectile_update_bc", NONE, true };
static profile_section projectile_update_bb = { "projectile_update_bb", NONE, true };
static profile_section projectile_update_ba = { "projectile_update_ba", NONE, true };
static profile_section projectile_inner_update = { "projectile_inner_update", NONE, true };
static profile_section projectile_update_b = { "projectile_update_b", NONE, true };
static profile_section projectile_update_a = { "projectile_update_a", NONE, true };
static profile_section projectile_update_section = { "projectile_update", NONE, true };

static profile_section projectile_collision_f_section = { "projectile_collision_f", NONE, true };
static profile_section projectile_collision_timer_effect_section = { "projectile_collision_effect", NONE, true };
static profile_section projectile_collision_effect_section = { "projectile_collision_effect", NONE, true };
static profile_section projectile_collision_e_section = { "projectile_collision_e", NONE, true };
static profile_section projectile_collision_d_section = { "projectile_collision_d", NONE, true };
static profile_section projectile_collision_c_section = { "projectile_collision_c", NONE, true };
static profile_section projectile_collision_b_section = { "projectile_collision_b", NONE, true };
static profile_section projectile_collision_a_section = { "projectile_collision_a", NONE, true };
static profile_section projectile_collision_section = { "projectile_collision", NONE, true };

/* ---------- code */

void projectiles_initialize(void)
{
}

void projectiles_initialize_for_new_map(void)
{
}

void projectiles_dispose_from_old_map(void)
{
}

void projectiles_dispose(void)
{
}

void projectile_kill_tracer(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	projectile->projectile.flags.set(_projectile_tracer_bit, false);
}

void projectiles_delete_all(void)
{
	if (!game_is_predicted())
	{
		c_object_iterator<projectile_datum> iterator;

		iterator.begin(_object_mask_projectile, 0);
		while (iterator.next())
		{
			object_delete(iterator.get_index());
		}
	}
}

bool projectile_new(long projectile_index, object_placement_data *data, bool *out_of_memory)
{
	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);

	projectile->projectile.flags.set(_projectile_tracer_bit, true);
	projectile_targeting_data_new(&projectile->projectile.targeting_data);
	projectile->projectile.action = _projectile_action_none;
	projectile->projectile.hit_global_material = k_global_material_type_invalid;
	projectile->projectile.hit_normal = *global_up3d;
	projectile->projectile.ignore_object_index = object_get_ultimate_parent(data->creator_object_index);
	projectile->projectile.damage_scale = 1.0f;
	projectile->projectile.shot_id = NONE;
	projectile->projectile.time_of_flight_ticks = 0;
	projectile->projectile.velocity_scale = projectile_definition_get_velocity_multiplier(projectile->definition_index, data->creator_player_index);

	if (projectile_definition->projectile.guided_angular_velocity_lower_bound == projectile_definition->projectile.guided_angular_velocity_upper_bound)
	{
		projectile->projectile.guided_angular_velocity = projectile_definition->projectile.guided_angular_velocity_lower_bound;
	}
	else
	{
		projectile->projectile.guided_angular_velocity = _real_random_range(get_random_seed_address(), "projectile-angular-velocity", THIS_FILE, 234, projectile_definition->projectile.guided_angular_velocity_lower_bound, projectile_definition->projectile.guided_angular_velocity_upper_bound);
	}

	{
		real detonation_time_in_ticks;

		if (projectile_definition->projectile.flags.test(_projectile_detonation_max_time_if_attached_bit))
		{
			detonation_time_in_ticks = game_seconds_to_ticks_real(projectile_definition->projectile.detonation_minimum_time);
		}
		else if (projectile_definition->projectile.detonation_minimum_time == projectile_definition->projectile.detonation_maximum_time)
		{
			detonation_time_in_ticks = game_seconds_to_ticks_real(projectile_definition->projectile.detonation_minimum_time);
		}
		else
		{
			detonation_time_in_ticks = game_seconds_to_ticks_real(_real_random_range(get_random_seed_address(), "projectile-detonation-time", THIS_FILE, 254, projectile_definition->projectile.detonation_minimum_time, projectile_definition->projectile.detonation_maximum_time));
		}

		if (detonation_time_in_ticks >= 1.0f)
		{
			projectile->projectile.detonation_timer_delta = 1.0f / detonation_time_in_ticks;
		}
	}

	{
		real arming_time_in_ticks = game_seconds_to_ticks_real(projectile_definition->projectile.arming_time);

		if (arming_time_in_ticks >= 1.0f)
		{
			projectile->projectile.arming_time_delta = 1.0f / arming_time_in_ticks;
		}
	}

	projectile->projectile.tracer_attachment_index_index = NONE;
	for (short attachment_index = 0; attachment_index < projectile_definition->object.attachments.count; attachment_index++)
	{
		object_attachment_definition *attachment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 281, projectile_definition)->object.attachments, attachment_index, object_attachment_definition);

		if (attachment->type.group_tag == CONTRAIL_DEFINITION_TAG)
		{
			projectile->projectile.tracer_attachment_index_index = attachment_index;
			break;
		}
	}

	point_from_line3d((real_point3d *)&projectile->object.translational_velocity, &projectile->object.forward, (projectile->projectile.velocity_scale * projectile_definition->projectile.initial_velocity), (real_point3d *)&projectile->object.translational_velocity);
	projectile->projectile.last_thrust_speed = projectile->projectile.velocity_scale * projectile_definition->projectile.initial_velocity;

	projectile->projectile.flags.set(_projectile_disable_deceleration_bit, false);
	projectile->object.flags.set(_object_wholly_under_media_bit, scenario_location_underwater(&projectile->object.location, &projectile->object.bounding_sphere_center, NULL));
	projectile_adjust_for_angular_velocity_change(projectile_index);
	projectile_calculate_maximum_damage_distance(projectile_index);
	projectile->object.flags.set(_object_shadowless_bit, true);
	projectile->object.flags.set(_object_deleted_when_deactivated_bit, true);
	projectile->projectile.start_point = data->position;
	projectile->projectile.weapon_definition_index = NONE;

	if (data->creator_object_index != NONE)
	{
		long parent_index = object_get_ultimate_parent(data->creator_object_index);
		object_header_datum *parent_header = DATUM_GET(object_header_data, parent_index, object_header_datum);

		if (TEST_FLAG(_object_mask_biped, parent_header->type) && biped_physics_are_localized(parent_index))
		{
			projectile->projectile.flags.set(_projectile_has_local_space_velocity_bit, true);
			projectile->object.physics_flags.set(_object_in_local_physics_bit, parent_header->datum->object.physics_flags.test(_object_in_local_physics_bit));
			projectile->object.physics_flags.set(_object_was_in_local_physics_bit, parent_header->datum->object.physics_flags.test(_object_was_in_local_physics_bit));
			projectile->object.local_physics_space_object_index = parent_header->datum->object.local_physics_space_object_index;
		}
	}

	return true;
}

void projectile_targeting_data_new(s_projectile_targeting_data *targeting_data)
{
	targeting_data->object_index = NONE;
	targeting_data->model_target_index = NONE;
}

bool projectile_targeting_data_valid(s_projectile_targeting_data const *targeting_data)
{
	return targeting_data->object_index != NONE && object_try_and_get_and_verify_type(targeting_data->object_index, _object_mask_all) != NULL;
}

void projectile_targeting_data_get_ideal_point(s_projectile_targeting_data const *targeting_data, real_point3d *ideal_point)
{
	long target_object_index = targeting_data->object_index;
	object_datum const *target_object = object_get(target_object_index);

	if (targeting_data->model_target_index == NONE)
	{
		unit_get_body_position(target_object_index, ideal_point);
	}
	else
	{
		object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, target_object->definition_index);
		match_assert(THIS_FILE, 367, object_definition);
		s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
		s_model_target *target = TAG_BLOCK_GET_ELEMENT(&model_definition->targets, targeting_data->model_target_index, s_model_target);
		match_assert(THIS_FILE, 374, target);
		object_marker markers[2];
		long marker_count = object_get_markers_by_string_id(target_object_index, target->marker_name, markers, 2);

		if (marker_count > 0)
		{
			*ideal_point = markers[0].matrix.origin;
		}
		else
		{
			unit_get_body_position(target_object_index, ideal_point);
		}
	}
}

void projectile_targeting_data_get_target_velocity(s_projectile_targeting_data const *targeting_data, real_vector3d *velocity)
{
	object_get_velocities(targeting_data->object_index, velocity, NULL);
}

void projectile_get_target_point(long projectile_index, real_point3d *target_point)
{
	projectile_datum const *projectile = projectile_get(projectile_index);
	projectile_definition const *projectile_definition = projectile_definition_get(projectile->definition_index);
	real_point3d ideal_point;
	real estimated_time_to_target = 1.0f;
	real_vector3d vector_to_target_normalized;
	real distance_to_target;

	match_assert(THIS_FILE, 414, projectile_targeting_data_valid(&projectile->projectile.targeting_data));

	projectile_targeting_data_get_ideal_point(&projectile->projectile.targeting_data, &ideal_point);
	vector_from_points3d(&projectile->object.bounding_sphere_center, &ideal_point, &vector_to_target_normalized);
	distance_to_target = normalize3d(&vector_to_target_normalized);

	if (projectile_definition->projectile.leading_fraction > 0.0f)
	{
		real speed = magnitude3d(&projectile->object.translational_velocity);

		if (speed > 0.0001f)
		{
			real_vector3d target_velocity;
			real target_speed;
			real offset;

			projectile_targeting_data_get_target_velocity(&projectile->projectile.targeting_data, &target_velocity);
			target_speed = normalize3d(&target_velocity);

			estimated_time_to_target = distance_to_target / speed;
			estimated_time_to_target = PIN(estimated_time_to_target, 0.0f, MAXIMUM_PROJECTILE_LEADING_TIME);

			offset = target_speed * estimated_time_to_target * projectile_definition->projectile.leading_fraction;
			offset = PIN(offset, 0.0f, MAXIMUM_PROJECTILE_LEADING_DISTANCE);

			point_from_line3d(&ideal_point, &target_velocity, offset, &ideal_point);
		}
	}

	if (projectile_definition->projectile.flags.test(_projectile_do_robotron_steering_bit) && distance_to_target > 0.0001f)
	{
		real const time_scale = 6.5f;
		real const distance_scale = 0.05f;
		real_vector3d basis;
		real theta;
		real radius;
		real sine_theta;
		real cosine_theta;

		cross_product3d(global_up3d, &vector_to_target_normalized, &basis);
		normalize3d(&basis);

		theta = game_time_get_safe_in_seconds() * time_scale;
		radius = PIN(distance_to_target * distance_scale, 0.0f, MAXIMUM_ROBOTRON_STEERING_RADIUS);
		sine_theta = sine(theta);
		cosine_theta = cosine(theta);

		rotate_vector_about_axis(&basis, &vector_to_target_normalized, sine_theta, cosine_theta);
		scale_vector3d(&basis, radius, &basis);
		add_vectors3d((real_vector3d *)&ideal_point, &basis, (real_vector3d *)target_point);
	}
	else if (!projectile_definition->projectile.flags.test(_projectile_do_not_error_up_steering_bit))
	{
		real distance = distance3d(&ideal_point, &projectile->object.bounding_sphere_center);
		real error_radius;

		if (distance > GUIDED_PROJECTILE_RANGE_OUTER_DISTANCE)
		{
			error_radius = GUIDED_PROJECTILE_RANGE_OUTER_RADIUS;
		}
		else if (distance > GUIDED_PROJECTILE_RANGE_INNER_DISTANCE)
		{
			error_radius = GUIDED_PROJECTILE_RANGE_INNER_RADIUS + (distance - GUIDED_PROJECTILE_RANGE_INNER_DISTANCE) * (GUIDED_PROJECTILE_RANGE_OUTER_RADIUS - GUIDED_PROJECTILE_RANGE_INNER_RADIUS) /
				(GUIDED_PROJECTILE_RANGE_OUTER_DISTANCE - GUIDED_PROJECTILE_RANGE_INNER_DISTANCE);
			error_radius = PIN(error_radius, GUIDED_PROJECTILE_RANGE_INNER_RADIUS, GUIDED_PROJECTILE_RANGE_OUTER_RADIUS);
		}
		else
		{
			error_radius = GUIDED_PROJECTILE_RANGE_INNER_RADIUS;
		}

		{
			real_euler_angles2d offset_angles;
			real_vector3d offset_vector;

			set_real_euler_angles2d(&offset_angles,
				_pi - 0.5f * _pi * periodic_function_evaluate(_periodic_function_wander, game_ticks_to_seconds((real)((game_time_get() + DATUM_INDEX_TO_IDENTIFIER(projectile_index) * 3) & UNSIGNED_SHORT_MAX)) / GUIDED_PROJECTILE_WANDER_PERIOD),
				2.0f * _pi * periodic_function_evaluate(_periodic_function_wander, game_ticks_to_seconds((real)((game_time_get() + DATUM_INDEX_TO_IDENTIFIER(projectile_index) * 7) & UNSIGNED_SHORT_MAX)) / GUIDED_PROJECTILE_WANDER_PERIOD));
			vector3d_from_euler_angles2d(&offset_vector, &offset_angles);
			point_from_line3d(&ideal_point, &offset_vector, error_radius, target_point);
		}
	}
	else
	{
		*target_point = ideal_point;
	}
}

void projectile_set_targeting_data(long projectile_object_index, s_projectile_targeting_data *targeting_data)
{
	projectile_datum *projectile = projectile_get(projectile_object_index);

	projectile->projectile.targeting_data = *targeting_data;
}

void projectile_set_as_boarding(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	projectile->projectile.flags.set(_projectile_boarding_bit, true);
}

void projectile_make_tracer(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	projectile->projectile.flags.set(_projectile_tracer_bit, true);
}

bool projectile_update(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);
	bool at_rest_on_early_mover = projectile->projectile.flags.test(_projectile_at_rest_on_early_mover_object_bit);
	bool at_rest = projectile->object.physics_flags.test(_object_at_rest_bit);
	real_vector3d unswept_velocity = projectile->object.translational_velocity;
	bool accepted_local_space;
	real_vector3d local_space_velocity;

	accepted_local_space = (!at_rest || at_rest_on_early_mover) &&
		object_move_in_early_mover_local_space(projectile_index, &local_space_velocity, &unswept_velocity, projectile->projectile.flags.test(_projectile_has_local_space_velocity_bit));

	projectile_translate(projectile_index, &unswept_velocity);

	if (accepted_local_space)
	{
		add_vectors3d(&projectile->object.translational_velocity, &local_space_velocity, &projectile->object.translational_velocity);
	}

	match_assert_valid_real_vector3d_axes2(THIS_FILE, 552, &projectile->object.forward, &projectile->object.up);

	return true;
}

static void projectile_translate(long projectile_index, real_vector3d *unswept_velocity)
{
	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);
	match_assert(THIS_FILE, 563, projectile_definition);
	real time_left = game_tick_length();
	bool flyby_sound_created = false;
	short collision_count = 0;

	profile_enter(projectile_update_section);
	profile_enter(projectile_update_a);

	match_assert(THIS_FILE, 572, unswept_velocity!=NULL);

	if (!projectile->projectile.flags.test(_projectile_tracer_bit))
	{
		long contrail_index = projectile_get_tracer_contrail_index(projectile_index);

		if (contrail_index != NONE)
		{
			contrail_delete(contrail_index);
		}

		projectile_set_tracer_contrail_index(projectile_index, NONE);
		projectile->projectile.tracer_attachment_index_index = NONE;
	}

	projectile->projectile.arming_time += projectile->projectile.arming_time_delta;
	projectile->projectile.time_of_flight_ticks++;

	{
		bool update;

		switch (projectile_definition->projectile.detonation_timer_mode)
		{
		case _detonation_timer_once_bounced:
			update = projectile->projectile.flags.test(_projectile_collided_once_on_floor_bit);
			break;
		case _detonation_timer_once_bounced_anywhere:
			update = projectile->projectile.flags.test(_projectile_collided_once_anywhere_bit);
			break;
		case _detonation_timer_when_at_rest:
			update = projectile->projectile.flags.test(_projectile_stopped_after_collision_bit);
			break;
		default:
			update = true;
			break;
		}

		if (projectile->projectile.flags.test(_projectile_counting_down_bit) || projectile->projectile.flags.test(_projectile_attached_bit))
		{
			update = true;
		}

		if (update)
		{
			if (!projectile->projectile.flags.test(_projectile_counting_down_bit))
			{
				projectile->projectile.flags.set(_projectile_counting_down_bit, true);
			}

			if ((projectile->projectile.detonation_timer += projectile->projectile.detonation_timer_delta) >= 1.0f)
			{
				projectile_set_action(projectile_index, _projectile_action_detonate);
			}
		}
	}

	profile_exit(projectile_update_a);
	profile_enter(projectile_update_b);

	while (time_left > 0.0f
		&& (projectile->projectile.action == _projectile_action_none
			|| (projectile->projectile.action == _projectile_action_detonate
				&& projectile->projectile.arming_time_delta != 0.0f
				&& projectile->projectile.arming_time < 1.0f))
		&& !projectile->projectile.flags.test(_projectile_attached_bit)
		&& !projectile->object.physics_flags.test(_object_at_rest_bit)
		&& !projectile->projectile.flags.test(_projectile_at_rest_on_early_mover_object_bit)
		&& projectile->object.parent_object_index == NONE)
	{
		profile_enter(projectile_inner_update);

		real initial_time_left = time_left;
		real speed = magnitude3d(&projectile->object.translational_velocity);
		real_vector3d new_velocity = projectile->object.translational_velocity;
		real_point3d new_position;
		collision_result collision;
		bool collision_valid = false;
		real gravity;
		real new_speed = speed;
		real average_speed = speed;
		real_vector3d average_velocity = projectile->object.translational_velocity;

		match_assert_valid_real_vector3d(THIS_FILE, 650, &projectile->object.translational_velocity);

		profile_enter(projectile_update_ba);

		if (projectile_targeting_data_valid(&projectile->projectile.targeting_data) && projectile->projectile.guided_angular_velocity > 0.0f)
		{
			object_datum *target_object = object_get(projectile->projectile.targeting_data.object_index);
			real guided_angular_velocity = projectile->projectile.guided_angular_velocity;
			real_point3d target_point;
			real_vector3d projectile_to_target;
			real_vector3d axis;

			if (TEST_FLAG(_object_mask_unit, target_object->object.object_identifier.get_type())
				&& unit_get(projectile->projectile.targeting_data.object_index)->unit.player_index != NONE)
			{
				guided_angular_velocity *= game_difficulty_get_value(_game_difficulty_projectile_guidance_vs_player_scale);
			}

			projectile_get_target_point(projectile_index, &target_point);
			vector_from_points3d(&projectile->object.relative_position, &target_point, &projectile_to_target);
			cross_product3d(&projectile->object.translational_velocity, &projectile_to_target, &axis);

			if ((projectile_definition->projectile.flags.test(_projectile_can_track_behind_itself_bit)
				|| dot_product3d(&projectile->object.translational_velocity, &projectile_to_target) > 0.0f)
				&& normalize3d(&axis) > 0.0f)
			{
				real angle = guided_angular_velocity * time_left;

				rotate_vector_about_axis(&new_velocity, &axis, sine(angle), cosine(angle));

				if (projectile_definition->projectile.flags.test(_projectile_steering_adjusts_orientation_bit))
				{
					real_vector3d forward_vector = projectile_to_target;
					real_vector3d up_vector = projectile->object.up;
					real_vector3d right;

					normalize3d(&forward_vector);
					cross_product3d(&forward_vector, &up_vector, &right);
					cross_product3d(&right, &forward_vector, &up_vector);
					normalize3d(&up_vector);
					object_set_position(projectile_index, NULL, &forward_vector, &up_vector, NULL);
				}
			}
		}

		profile_exit(projectile_update_ba);

		match_vassert(THIS_FILE, 701, valid_real_vector3d(&new_velocity), "projectile velocity is bad after steering.");

		profile_enter(projectile_update_bb);

		if (projectile->projectile.flags.test(_projectile_disable_deceleration_bit))
		{
		}
		else if (projectile_definition->projectile.initial_velocity != 0.0f && projectile_definition->projectile.final_velocity != 0.0f)
		{
			real new_thrust_speed;
			real delta_thrust;
			real_vector3d thrust_vector = projectile->object.forward;
			real t = (projectile->projectile.thrust_odometer - projectile->projectile.velocity_scale * projectile_definition->projectile.initial_velocity_end_distance)
				* projectile_definition->projectile.runtime_oo_acceleration_distance;

			t = PIN(t, 0.0f, 1.0f);
			new_thrust_speed = projectile->projectile.velocity_scale * projectile_definition->projectile.initial_velocity
				+ t * projectile->projectile.velocity_scale * (projectile_definition->projectile.final_velocity - projectile_definition->projectile.initial_velocity);
			delta_thrust = new_thrust_speed - projectile->projectile.last_thrust_speed;
			projectile->projectile.last_thrust_speed = new_thrust_speed;
			projectile->projectile.thrust_odometer += time_left * new_thrust_speed;

			point_from_line3d((real_point3d *)&new_velocity, &thrust_vector, delta_thrust, (real_point3d *)&new_velocity);
			new_speed = magnitude3d(&new_velocity);
			average_velocity.i = (projectile->object.translational_velocity.i + new_velocity.i) * 0.5f;
			average_velocity.j = (projectile->object.translational_velocity.j + new_velocity.j) * 0.5f;
			average_velocity.k = (projectile->object.translational_velocity.k + new_velocity.k) * 0.5f;
			average_speed = (speed + new_speed) * 0.5f;

			if (projectile_definition->projectile.detonation_maximum_range == 0.0f
				&& projectile_definition->projectile.detonation_maximum_time == 0.0f
				&& projectile->projectile.odometer >= projectile->projectile.maximum_damage_distance)
			{
				projectile_set_action(projectile_index, _projectile_action_disappear);
			}
		}
		else
		{
			new_speed = speed;
			new_velocity = projectile->object.translational_velocity;
			average_velocity = new_velocity;
		}

		profile_exit(projectile_update_bb);

		match_vassert(THIS_FILE, 755, valid_real_vector3d(&new_velocity), "projectile velocity is bad after deceleration.");

		profile_enter(projectile_update_bc);

		if (projectile->object.flags.test(_object_wholly_under_media_bit))
		{
			gravity = global_gravity_get() * projectile_definition->projectile.water_gravity_scale;
		}
		else
		{
			gravity = global_gravity_get() * projectile_definition->projectile.air_gravity_scale;
		}

		new_velocity.k = new_velocity.k - (gravity * time_left);
		average_velocity.k -= 0.5f * gravity * time_left;

		match_vassert(THIS_FILE, 771, valid_real_vector3d(&new_velocity), "projectile velocity is bad after gravity.");

		profile_exit(projectile_update_bc);
		profile_enter(projectile_update_bd);

		{
			real t;

			if (projectile_definition->projectile.detonation_maximum_range != 0.0f
				&& average_speed * time_left + projectile->projectile.odometer > projectile_definition->projectile.detonation_maximum_range)
			{
				if (average_speed != 0.0f)
				{
					t = (projectile_definition->projectile.detonation_maximum_range - projectile->projectile.odometer) / (average_speed * time_left);
				}
				else
				{
					t = 0.0f;
				}

				projectile_set_action(projectile_index, _projectile_action_detonate);
			}
			else
			{
				t = 1.0f;
			}

			point_from_line3d(&projectile->object.relative_position, &average_velocity, t * time_left, &new_position);
		}

		profile_exit(projectile_update_bd);

		match_assert_valid_real_point3d(THIS_FILE, 803, &new_position);

		collision_log_begin_user(THIS_FILE, 805, _collision_user_projectiles);
		profile_enter(projectile_update_be);

		if (collision_count != MAXIMUM_PROJECTILE_COLLISIONS_PER_UPDATE
			&& projectile->projectile.action != _projectile_action_disappear
			&& (collision_valid = true) == true
			&& projectile_collision_test_line(projectile_index, &new_position, &collision))
		{
			real_vector3d delta_velocity;

			time_left *= 1.0f - collision.t;
			subtract_vectors3d(&new_velocity, &projectile->object.translational_velocity, &delta_velocity);
			point_from_line3d((real_point3d *)&projectile->object.translational_velocity, &delta_velocity, collision.t, (real_point3d *)&new_velocity);
			new_speed = (new_speed - speed) * collision.t + speed;

			projectile->projectile.flags.set(_projectile_collided_once_anywhere_bit, true);
			if (collision.plane.n.k > k_bounce_surface_k_threshold)
			{
				projectile->projectile.flags.set(_projectile_collided_once_on_floor_bit, true);
			}

#ifndef TAG_BUILD
			ai_handle_projectile_impact(projectile_index, collision.object_index);
#endif
			projectile->projectile.ignore_object_index = NONE;
			collision_count++;
			projectile_collision(projectile_index, &collision, &new_position, &new_velocity, unswept_velocity, time_left, collision_count);
#ifndef TAG_BUILD
			ai_handle_spatial_effect(projectile_index, &collision.point, _sound_type_weapon_impact, projectile_definition->projectile.impact_noise, 1);
#endif
		}
		else
		{
			if (collision_count == MAXIMUM_PROJECTILE_COLLISIONS_PER_UPDATE)
			{
				projectile_set_action(projectile_index, _projectile_action_detonate);
			}

			time_left = 0.0f;
		}

		profile_exit(projectile_update_be);
		collision_log_end_user(THIS_FILE, 863);
		profile_enter(projectile_update_bf);

		if (projectile->projectile.flags.test(_projectile_attached_bit))
		{
		}
		else if (collision_valid)
		{
			real_vector3d forward_vector = projectile->object.forward;
			real_vector3d up_vector = projectile->object.up;
			real_vector3d travel;

			vector_from_points3d(&projectile->object.relative_position, &new_position, &travel);
			projectile->projectile.odometer += magnitude3d(&travel);

			if (!flyby_sound_created && projectile_definition->projectile.flyby_sound.index != NONE)
			{
				for (long user_index = 0; user_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; user_index++)
				{
					if (projectile_flyby_sound_try_new(user_index, projectile->object.owner_player_index, projectile_definition->projectile.flyby_sound.index,
						&projectile->object.relative_position, &travel, &collision.location))
					{
						flyby_sound_created = true;
					}
				}
			}

			if (projectile_definition->projectile.flags.test(_projectile_oriented_along_velocity_bit)
				&& (new_velocity.i != 0.0f || new_velocity.j != 0.0f || new_velocity.k != 0.0f))
			{
				forward_vector = new_velocity;

				if (normalize3d(&forward_vector) > 0.0f)
				{
					real_vector3d left;

					cross_product3d(&up_vector, &forward_vector, &left);
					if (normalize3d(cross_product3d(&forward_vector, &left, &up_vector)) == 0.0f)
					{
						normalize3d(perpendicular3d(&forward_vector, &up_vector));
					}
				}
				else
				{
					forward_vector = projectile->object.forward;
				}

				rotate_vector_about_axis(&up_vector, &forward_vector, projectile->projectile.rotation_sine, projectile->projectile.rotation_cosine);
			}
			else if (projectile->projectile.flags.test(_projectile_has_nonzero_angular_velocity_bit))
			{
				rotate_vector_about_axis(&forward_vector, &projectile->projectile.rotation_axis, projectile->projectile.rotation_sine, projectile->projectile.rotation_cosine);
				rotate_vector_about_axis(&up_vector, &projectile->projectile.rotation_axis, projectile->projectile.rotation_sine, projectile->projectile.rotation_cosine);
			}

			object_set_position(projectile_index, &new_position, &forward_vector, &up_vector, &collision.location);
			object_set_velocities(projectile_index, &new_velocity, NULL);

			if (time_left > 0.0f && collision_count != 0)
			{
				long contrail_index = projectile_get_tracer_contrail_index(projectile_index);

				if (contrail_index != NONE)
				{
					contrail_owner_collision(contrail_index, false, initial_time_left - time_left);
				}
			}
		}

		profile_exit(projectile_update_bf);
		profile_exit(projectile_inner_update);
	}

	profile_exit(projectile_update_b);
	profile_enter(projectile_update_c);
	profile_enter(projectile_action_update);

	switch (projectile->projectile.action)
	{
	case _projectile_action_detonate:
		if (projectile->projectile.arming_time_delta != 0.0f && projectile->projectile.arming_time < 1.0f)
		{
			break;
		}

#ifdef TAG_BUILD
		projectile_detonate(projectile_index, collision_count == 0, time_left);
#else
		if (simulation_query_object_is_predicted(projectile_index))
		{
			projectile_set_action(projectile_index, _projectile_action_disappear);
		}
		else
		{
			projectile_detonate(projectile_index, collision_count == 0, time_left);
		}
#endif
		/* fall through (the original has an empty statement macro here) */
		do {} while (0);
	case _projectile_action_disappear:
#ifdef TAG_BUILD
		object_delete(projectile_index);
#else
		if (simulation_query_object_is_predicted(projectile_index))
		{
			object_set_hidden(projectile_index, true);
		}
		else
		{
			object_delete(projectile_index);
		}
#endif
		break;
	}

	profile_exit(projectile_action_update);

	match_assert_valid_real_vector3d_axes2(THIS_FILE, 1000, &projectile->object.forward, &projectile->object.up);

	profile_exit(projectile_update_c);
	profile_exit(projectile_update_section);
}

void projectile_initial_update(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);
	match_assert(THIS_FILE, 1013, projectile_definition);

	if (projectile_definition->projectile.flags.test(_projectile_instantaneous_update_bit))
	{
		real_vector3d unswept_velocity = projectile->object.translational_velocity;

		projectile_translate(projectile_index, &unswept_velocity);
	}
}

real projectile_get_ballistic_acceleration(long projectile_definition_index)
{
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	match_assert(THIS_FILE, 1031, projectile_definition);

	return -global_gravity_get() * projectile_definition->projectile.air_gravity_scale;
}

#ifdef TAG_BUILD
/* the same function: the maps of the tools still have it under this made-up name */
real projectile_definition_get_gravity(long projectile_definition_index)
{
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	match_assert(THIS_FILE, 1031, projectile_definition);

	return -global_gravity_get() * projectile_definition->projectile.air_gravity_scale;
}
#endif

bool projectile_aim_ballistic(
	real base_velocity,
	real gravity_scale,
	real_point3d const *origin,
	real_point3d const *target_point,
	real *result_velocity_min,
	real *target_ballistic_fraction_min,
	real *forced_velocity,
	bool lob,
	real_vector3d *result_aim_vector,
	real *result_velocity,
	real *result_time,
	real *result_distance,
	real *result_vertical_velocity,
	real *result_horizontal_velocity)
{
	real calculated_velocity = base_velocity;
	real calculated_distance;
	real calculated_time;
	real_vector3d aim_vector;
	real_vector3d target_vector;
	real vertical_distance;
	real horizontal_distance_squared;
	real horizontal_distance;
	real gravity;
	real vertical_velocity;
	real horizontal_velocity;
	bool aiming_successful = true;

	vector_from_points3d(origin, target_point, &target_vector);
	vertical_distance = target_vector.k;
	horizontal_distance_squared = magnitude_squared2d((real_vector2d const *)&target_vector);
	horizontal_distance = square_root(horizontal_distance_squared);
	gravity = _tmpl_MAX<real>(0.0f, global_gravity_get() * gravity_scale);

	if (gravity > 0.0f && (horizontal_distance > 0.0001f || vertical_distance > 0.0001f))
	{
		{
			real a = gravity * gravity / 4.0f;
			real c = vertical_distance * vertical_distance + horizontal_distance_squared;
			real t_max;
			real v_min;
			bool found_solution = false;

			match_assert(THIS_FILE, 1097, 4.0f * a * c >= 0.0f);

			{
				real b_max = -square_root(4.0f * a * c);
				real t_squared_max = -b_max / (2.0f * a);
				real v_squared_min;

				match_assert(THIS_FILE, 1101, t_squared_max >= 0.0f);
				t_max = square_root(t_squared_max);

				v_squared_min = gravity * vertical_distance - b_max;
				if (v_squared_min < 0.0f)
				{
					v_min = 0.0f;
				}
				else
				{
					v_min = square_root(v_squared_min);
				}
			}

			if (result_velocity_min)
			{
				*result_velocity_min = v_min;
			}

			if (forced_velocity)
			{
				calculated_velocity = *forced_velocity;
			}
			else
			{
				calculated_velocity = base_velocity;

				if (target_ballistic_fraction_min && *target_ballistic_fraction_min > 0.0f)
				{
					real t_desired = *target_ballistic_fraction_min * t_max;
					real t_desired_sq;
					real b_desired;
					real v_desired_sq;
					real v_desired;

					t_desired = PIN(t_desired, 0.001f, t_max);
					t_desired_sq = t_desired * t_desired;
					b_desired = -(a * t_desired_sq + c / t_desired_sq);
					v_desired_sq = gravity * vertical_distance - b_desired;
					match_assert(THIS_FILE, 1148, v_desired_sq > 0.0f);
					v_desired = square_root(v_desired_sq);

					calculated_velocity = MIN(calculated_velocity, v_desired);
				}
			}

			if (calculated_velocity >= v_min)
			{
				real b = gravity * vertical_distance - calculated_velocity * calculated_velocity;
				real disc = b * b - 4.0f * a * c;
				real t_squared;

				if (b < 0.0f && disc >= 0.0f)
				{
					t_squared = (-b + (lob ? 1 : -1) * square_root(disc)) / (2.0f * a);
					if (t_squared > 0.0f)
					{
						calculated_time = square_root(t_squared);
						found_solution = true;
					}
				}
			}

			if (!found_solution)
			{
				aiming_successful = false;
				calculated_time = t_max;
				calculated_velocity = v_min;
			}
		}

		match_assert(THIS_FILE, 1184, calculated_time>0.0f);

		aim_vector.i = target_vector.i / calculated_time;
		aim_vector.j = target_vector.j / calculated_time;
		aim_vector.k = vertical_distance / calculated_time + 0.5f * gravity * calculated_time;

		horizontal_velocity = magnitude2d((real_vector2d const *)&aim_vector);
		vertical_velocity = aim_vector.k;
		calculated_distance = calculated_time * calculated_velocity;

		if (normalize3d(&aim_vector) == 0.0f)
		{
			aiming_successful = false;
			aim_vector = target_vector;
			if (normalize3d(&aim_vector) == 0.0f)
			{
				aim_vector = *global_up3d;
			}
		}

		match_assert(THIS_FILE, 1204, result_aim_vector);
		match_assert_valid_real_normal3d(THIS_FILE, 1205, &aim_vector);
		*result_aim_vector = aim_vector;

		if (result_distance)
		{
			*result_distance = calculated_distance;
		}

		if (result_velocity)
		{
			*result_velocity = calculated_velocity;
		}

		if (result_vertical_velocity)
		{
			*result_vertical_velocity = vertical_velocity;
		}

		if (result_horizontal_velocity)
		{
			*result_horizontal_velocity = horizontal_velocity;
		}

		if (result_time)
		{
			*result_time = calculated_time;
		}
	}
	else
	{
		aiming_successful = projectile_aim_linear(
			base_velocity,
			origin,
			target_point,
			result_aim_vector,
			result_velocity,
			result_time,
			result_distance);
	}

	return aiming_successful;
}

bool projectile_aim_linear(
	real base_velocity,
	real_point3d const *origin,
	real_point3d const *target_point,
	real_vector3d *result_aim_vector,
	real *result_velocity,
	real *result_time,
	real *result_distance)
{
	real_vector3d aim_vector;
	real calculated_distance;
	real calculated_velocity = base_velocity;
	real calculated_time;

	vector_from_points3d(origin, target_point, &aim_vector);
	calculated_distance = normalize3d(&aim_vector);
	if (calculated_distance == 0.0f)
	{
		aim_vector = *global_up3d;
	}

	if (calculated_velocity > 0.0001f)
	{
		calculated_time = calculated_distance / calculated_velocity;
	}
	else
	{
		calculated_time = 0.0f;
	}

	match_assert(THIS_FILE, 1270, result_aim_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 1271, &aim_vector);
	*result_aim_vector = aim_vector;

	if (result_distance)
	{
		*result_distance = calculated_distance;
	}

	if (result_velocity)
	{
		*result_velocity = calculated_velocity;
	}

	if (result_time)
	{
		*result_time = calculated_time;
	}

	return true;
}

bool projectile_aim(
	long projectile_definition_index,
	real_point3d const *origin,
	real_point3d const *target_point,
	real *override_velocity_max,
	real *target_velocity_min,
	real *target_ballistic_fraction_min,
	real *forced_velocity,
	bool lob,
	real_vector3d *result_aim_vector,
	real *result_velocity,
	real *result_time,
	real *result_distance,
	bool *result_linear)
{
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	real base_velocity;
	bool aiming_successful;
	match_assert(THIS_FILE, 1305, projectile_definition);

	if (!override_velocity_max)
	{
		base_velocity = projectile_definition_get_velocity_multiplier(projectile_definition_index, NONE) *
			projectile_definition->projectile.initial_velocity;
	}
	else
	{
		base_velocity = *override_velocity_max;
	}

	if (projectile_definition->projectile.flags.test(_projectile_aim_ballistic_bit) &&
		projectile_definition->projectile.air_gravity_scale > 0.0f)
	{
		aiming_successful = projectile_aim_ballistic(
			base_velocity,
			projectile_definition->projectile.air_gravity_scale,
			origin,
			target_point,
			target_velocity_min,
			target_ballistic_fraction_min,
			forced_velocity,
			lob,
			result_aim_vector,
			result_velocity,
			result_time,
			result_distance,
			NULL,
			NULL);
		if (result_linear)
		{
			*result_linear = false;
		}
	}
	else
	{
		aiming_successful = projectile_aim_linear(
			base_velocity,
			origin,
			target_point,
			result_aim_vector,
			result_velocity,
			result_time,
			result_distance);
		if (result_linear)
		{
			*result_linear = true;
		}
	}

	if (result_aim_vector)
	{
		match_assert_valid_real_normal3d(THIS_FILE, 1337, result_aim_vector);
	}

	return aiming_successful;
}

real projectile_estimate_time_to_target(long projectile_definition_index, real target_distance)
{
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	real initial_velocity = projectile_definition_get_velocity_multiplier(projectile_definition_index, NONE) *
		projectile_definition->projectile.initial_velocity;
	real time = 0.0f;

	if (initial_velocity > 0.0f)
	{
		time = target_distance / initial_velocity;
	}

	return time;
}

void projectile_accelerate(long projectile_index, real_vector3d const *acceleration)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	match_assert_valid_real_vector3d(THIS_FILE, 1365, acceleration);

	if (projectile->object.parent_object_index == NONE)
	{
		match_assert_valid_real_vector3d(THIS_FILE, 1369, &projectile->object.translational_velocity);
		add_vectors3d(
			&projectile->object.translational_velocity,
			acceleration,
			&projectile->object.translational_velocity);

		{
			real_vector3d random_angular_velocity;

			_random_direction3d(get_random_seed_address(), "projectile-acceleration", THIS_FILE, 1378, &random_angular_velocity);
			scale_vector3d(
				&random_angular_velocity,
				_real_random(get_random_seed_address(), "projectile-acceleration", THIS_FILE, 1379) * (_pi / 2.0f) * magnitude3d(acceleration),
				&random_angular_velocity);
			add_vectors3d(
				&projectile->object.angular_velocity,
				&random_angular_velocity,
				&projectile->object.angular_velocity);
		}

		projectile_adjust_for_angular_velocity_change(projectile_index);
		object_set_at_rest(projectile_index, false);
		match_assert_valid_real_vector3d(THIS_FILE, 1387, &projectile->object.translational_velocity);
	}
}

bool dangerous_projectiles_near_player(long *dangerous_object_index)
{
	c_object_iterator<projectile_datum> iterator;

	iterator.begin(_object_mask_projectile, 0);
	while (iterator.next())
	{
		*dangerous_object_index = iterator.get_index();
		return true;
	}

	return false;
}

void projectile_handle_deleted_object(long projectile_index, long deleted_object_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	if (projectile->projectile.targeting_data.object_index == deleted_object_index)
	{
		projectile_targeting_data_new(&projectile->projectile.targeting_data);
	}
}

void projectile_hide(long projectile_index)
{
	projectile_set_action(projectile_index, _projectile_action_disappear);
}

static void projectile_set_action(long projectile_index, short action)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	if (action > projectile->projectile.action)
	{
		projectile->projectile.action = action;
	}
}

static void projectile_collision(long projectile_index, collision_result *collision, real_point3d *new_position, real_vector3d *new_velocity, real_vector3d *unswept_velocity, real time_left, long collision_count)
{
	profile_enter(projectile_collision_section);

	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);
	match_assert(THIS_FILE, 1459, projectile_definition);
	s_projectile_material_response_definition const *material_response_definition = NULL;
	c_global_material_type global_material_type = collision->global_material_type;
	real material_effect_scale = 1.0f;
	real material_effect_error = 0.0f;
	real damage_scale;
	real_vector3d original_direction = *new_velocity;
	real speed = normalize3d(&original_direction);
	real velocity_into_surface;
	real angle_of_incidence;
	long effects[3] = { NONE, NONE, NONE };
	long sounds[3] = { NONE, NONE, NONE };
	short response;

	profile_enter(projectile_collision_a_section);

	if (speed == 0.0f)
	{
		original_direction = *global_up3d;
	}

	if (projectile_definition->projectile.flags.test(_projectile_damage_scales_based_on_distance_bit))
	{
		real odometer = (projectile->projectile.odometer + distance3d(&projectile->object.relative_position, &collision->point));

		damage_scale = 1.0f - odometer / projectile->projectile.maximum_damage_distance;
		damage_scale = PIN(damage_scale * projectile->projectile.damage_scale, 0.0f, 1.0f);
	}
	else
	{
		damage_scale = projectile->projectile.damage_scale;
	}

	if (game_is_distributed() &&
		collision_count == 1 &&
		collision->type == _collision_result_object &&
		projectile_definition->projectile.flags.test(_projectile_instantaneous_update_bit) &&
		!projectile->projectile.flags.test(_projectile_collided_with_simulation_object_bit) &&
		collision->object_index != NONE)
	{
		object_datum *object = object_get(collision->object_index);

		if (object->object.simulation_entity_index != NONE)
		{
			projectile->projectile.simulation_collision_object_index = collision->object_index;
			projectile->projectile.simulation_collision_object_node_index = collision->node_index;
			projectile->projectile.flags.set(_projectile_collided_with_simulation_object_bit, true);
		}
	}

	if (collision->type == _collision_result_object && projectile_definition->projectile.impact_damage.index != NONE)
	{
		if (game_is_predicted())
		{
			if (collision->object_index != NONE)
			{
				object_datum *object = object_get(collision->object_index);

				if (object->object.shield_vitality > 0.0f &&
					!object->object.damage_flags.test(_object_dead_bit) &&
					projectile->object.owner_object_index != collision->object_index)
				{
					object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

					if (object_definition->object.model.index != NONE)
					{
						s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

						if (model_definition->damage_info.count > 0)
						{
							s_model_damage_info *damage_info = TAG_BLOCK_GET_ELEMENT(&model_definition->damage_info, 0, s_model_damage_info);

							global_material_type = damage_info->runtime_global_shield_material_type;
							material_effect_error = object->object.shield_vitality;
						}
					}
				}
			}
		}
		else
		{
			s_damage_data damage_data;

			match_assert(THIS_FILE, 1568, collision->object_index!=NONE);

			damage_data_new(&damage_data, projectile_definition->projectile.impact_damage.index);
			SET_FLAG(damage_data.flags, _damage_from_weapon_bit, true);
			damage_data.scale = damage_scale;
			damage_data.damage_reporting_info = damage_reporting_info_build(projectile_definition->projectile.damage_reporting_type, _damage_reporting_modifier_none);
			damage_data.shot_id = projectile->projectile.shot_id;
			object_get_damage_owner(projectile_index, &damage_data.damage_owner);
			damage_data.epicenter = collision->point;
			damage_data.origin = damage_data.epicenter;
			damage_data.direction = *new_velocity;
			normalize3d(&damage_data.direction);
			object_cause_damage(&damage_data, collision->object_index, collision->node_index, collision->region_index, collision->material_index, &collision->plane.n);

			if (global_get_material(damage_data.global_material_type) != NULL)
			{
				global_material_type = damage_data.global_material_type;
			}

			material_effect_error = damage_data.material_effect_scale;
		}
	}

	profile_exit(projectile_collision_a_section);
	profile_enter(projectile_collision_b_section);

	projectile->projectile.hit_global_material = global_material_type;
	projectile->projectile.hit_normal = collision->plane.n;
	material_response_definition = projectile_definition_find_material_response(projectile_definition, global_material_type);

	velocity_into_surface = -dot_product3d(&collision->plane.n, new_velocity);
	if (material_response_definition->velocity_noise > 0.0f)
	{
		velocity_into_surface -= _real_random_range(get_random_seed_address(), "response-velocity-noise", THIS_FILE, 1605, 0.0f, material_response_definition->velocity_noise);
	}

	angle_of_incidence = angle_between_vectors3d(&original_direction, &collision->plane.n) - _pi / 2.0f;
	if (material_response_definition->angle_noise > 0.0f)
	{
		angle_of_incidence += _real_random_range(get_random_seed_address(), "response-angle-noise", THIS_FILE, 1612, -material_response_definition->angle_noise, material_response_definition->angle_noise);
	}

	{
		bool possible_response = true;

		possible_response = possible_response && material_response_definition->possible_response_chance_fraction > 0.0f;

		if (material_response_definition->possible_response_maximum_angle != 0.0f)
		{
			possible_response = possible_response &&
				angle_of_incidence >= material_response_definition->possible_response_minimum_angle &&
				angle_of_incidence <= material_response_definition->possible_response_maximum_angle;
		}

		if (material_response_definition->possible_response_maximum_velocity != 0.0f)
		{
			possible_response = possible_response &&
				speed >= material_response_definition->possible_response_minimum_velocity &&
				speed <= material_response_definition->possible_response_maximum_velocity;
		}

		if (TEST_FLAG(material_response_definition->possible_response_flags, _projectile_possible_response_never_against_units_bit))
		{
			possible_response = possible_response &&
				(collision->type != _collision_result_object || !(FLAG(object_get_type(collision->object_index)) & _object_mask_unit));
		}

		if (TEST_FLAG(material_response_definition->possible_response_flags, _projectile_possible_response_only_against_units_bit))
		{
			possible_response = possible_response &&
				(collision->type == _collision_result_object && (FLAG(object_get_type(collision->object_index)) & _object_mask_unit));
		}

		if (material_response_definition->possible_response_chance_fraction < 1.0f)
		{
			possible_response = possible_response &&
				_real_random(get_random_seed_address(), "response-chance-fraction", THIS_FILE, 1643) < material_response_definition->possible_response_chance_fraction;
		}

		if (possible_response)
		{
			response = material_response_definition->possible_response;
		}
		else
		{
			response = material_response_definition->default_response;
		}
	}

	{
		e_effect_type effect_type = _material_effect_none;

		switch (response)
		{
		case _projectile_response_detonate:
			projectile->projectile.flags.set(_projectile_has_created_material_detonation_effect_bit, true);
			effect_type = _material_effect_impact;
			break;
		case _projectile_response_fizzle_ricochet:
			effect_type = _material_effect_ricochet;
			break;
		case _projectile_response_fizzle:
			effect_type = _material_effect_fizzle;
			break;
		case _projectile_response_overpenetrate:
			effect_type = _material_effect_overpenetrate;
			break;
		case _projectile_response_attach:
			effect_type = _material_effect_attach;
			break;
		case _projectile_response_bounce:
			effect_type = _material_effect_bounce;
			break;
		case _projectile_response_bounce_dud:
			effect_type = _material_effect_ricochet;
			break;
		}

		if (effect_type != _material_effect_none)
		{
			projectile_get_effects_by_projectile(
				projectile_index,
				&collision->point,
				projectile_definition,
				effect_type,
				global_material_type,
				&effects[0],
				&effects[1],
				&effects[2],
				&sounds[0],
				&sounds[1],
				&sounds[2]);
		}
	}

	if (!game_is_predicted() &&
		(collision->type == _collision_result_structure || collision->type == _collision_result_instanced_geometry) &&
		TEST_FLAG(collision->flags, _collision_surface_breakable_bit))
	{
		s_damage_data damage_data;

		damage_data_new(&damage_data, projectile_definition->projectile.impact_damage.index);
		SET_FLAG(damage_data.flags, _damage_from_weapon_bit, true);
		damage_data.epicenter = collision->point;
		damage_data.origin = damage_data.epicenter;
		damage_data.direction = *new_velocity;
		normalize3d(&damage_data.direction);
		damage_data.damage_reporting_info = damage_reporting_info_build(projectile_definition->projectile.damage_reporting_type, _damage_reporting_modifier_none);
		damage_data.global_material_type = collision->global_material_type;
		damage_data.material_response = projectile_definition_find_material_response(projectile_definition, collision->global_material_type);
		damage_data.location = collision->location;
		damage_data.scale = damage_scale;
		damage_data.shot_id = projectile->projectile.shot_id;
		breakable_surface_damage(collision->instanced_geometry_instance_index, collision->breakable_surface_index, &damage_data, collision->surface_index);
	}

	*new_position = collision->point;

	profile_exit(projectile_collision_b_section);
	profile_enter(projectile_collision_c_section);

	if (response == _projectile_response_overpenetrate)
	{
		if (collision->type == _collision_result_media)
		{
			projectile->object.flags.set(_object_wholly_under_media_bit, !projectile->object.flags.test(_object_wholly_under_media_bit));
			projectile_calculate_maximum_damage_distance(projectile_index);
			point_from_line3d(new_position, &collision->plane.n, -0.001f, new_position);
		}
		else if (collision->type == _collision_result_object)
		{
			scale_vector3d(new_velocity, 1.0f - material_response_definition->penetration_initial_friction, new_velocity);
			projectile->projectile.ignore_object_index = collision->object_index;
		}
		else if (projectile_definition->projectile.detonation_maximum_time != 0.0f)
		{
			projectile->projectile.flags.set(_projectile_collided_once_on_floor_bit, true);
			projectile->projectile.flags.set(_projectile_collided_once_anywhere_bit, true);
			projectile->projectile.flags.set(_projectile_stopped_after_collision_bit, true);
			response = _projectile_response_attach;
		}
		else
		{
			response = _projectile_response_detonate;
		}
	}

	if (response == _projectile_response_bounce_dud)
	{
		projectile->projectile.damage_scale = 0.0f;
	}

	if (response == _projectile_response_bounce || response == _projectile_response_bounce_dud)
	{
		real_vector3d perpendicular_velocity;
		real_vector3d parallel_velocity;
		real_vector3d new_unswept_velocity;
		real_vector3d new_unswept_velocity_delta;

		component_vectors_from_plane3d(unswept_velocity, &collision->plane, &parallel_velocity, &perpendicular_velocity);
		new_unswept_velocity.i = ((1.0f - material_response_definition->reflection_parallel_friction) * parallel_velocity.i) - ((1.0f - material_response_definition->reflection_perpendicular_friction) * perpendicular_velocity.i);
		new_unswept_velocity.j = ((1.0f - material_response_definition->reflection_parallel_friction) * parallel_velocity.j) - ((1.0f - material_response_definition->reflection_perpendicular_friction) * perpendicular_velocity.j);
		new_unswept_velocity.k = ((1.0f - material_response_definition->reflection_parallel_friction) * parallel_velocity.k) - ((1.0f - material_response_definition->reflection_perpendicular_friction) * perpendicular_velocity.k);
		subtract_vectors3d(&new_unswept_velocity, unswept_velocity, &new_unswept_velocity_delta);
		add_vectors3d(new_velocity, &new_unswept_velocity_delta, new_velocity);
		*unswept_velocity = new_unswept_velocity;
	}
	else if (response != _projectile_response_overpenetrate)
	{
		*new_velocity = *global_zero_vector3d;
	}

	profile_exit(projectile_collision_c_section);
	profile_enter(projectile_collision_d_section);

	if (material_response_definition->angle_noise > 0.0f)
	{
		_random_vector_in_cone3d(get_random_seed_address(), "response-new-angle-noise", THIS_FILE, 1848, new_velocity, 0.0f, material_response_definition->angle_noise, new_velocity);
	}

	if (material_response_definition->velocity_noise != 0.0f)
	{
		real new_velocity_speed = normalize3d(new_velocity);

		if (new_velocity_speed != 0.0f)
		{
			scale_vector3d(new_velocity, new_velocity_speed + _real_random_range(get_random_seed_address(), "response-new-velocity-noise", THIS_FILE, 1854, -material_response_definition->velocity_noise, material_response_definition->velocity_noise), new_velocity);
		}
	}

	{
		real velocity_squared = magnitude_squared3d(new_velocity);

		if (response != _projectile_response_attach &&
			magnitude_squared3d(new_velocity) < projectile_definition->projectile.detonation_minimum_velocity * projectile_definition->projectile.detonation_minimum_velocity)
		{
			projectile_set_action(projectile_index, _projectile_action_detonate);
		}

		if (velocity_squared < 0.09f)
		{
			projectile->projectile.flags.set(_projectile_stopped_after_collision_bit, true);

			if (collision->plane.n.k > k_bounce_surface_k_threshold &&
				(collision->object_index == NONE || collision->object_index == projectile->object.local_physics_space_object_index))
			{
				set_real_vector3d(new_velocity, 0.0f, 0.0f, 0.0f);

				if (collision->object_index == projectile->object.local_physics_space_object_index)
				{
					projectile->projectile.flags.set(_projectile_at_rest_on_early_mover_object_bit, true);
				}
				else
				{
					object_set_at_rest(projectile_index, true);
				}

				if (projectile_definition->projectile.detonation_maximum_time == 0.0f)
				{
					projectile_set_action(projectile_index, _projectile_action_detonate);
				}
			}
		}
	}

	profile_exit(projectile_collision_d_section);

	switch (material_response_definition->scale_effects_by)
	{
	case _projectile_material_response_scale_effects_by_angle:
		material_effect_scale = angle_of_incidence * (2.0f / _pi);
		material_effect_scale = PIN(material_effect_scale, 0.0f, 1.0f);
		break;
	case _projectile_material_response_scale_effects_by_damage:
		material_effect_scale = damage_scale;
		break;
	}

	profile_enter(projectile_collision_e_section);

	{
		s_effect_creation_data creation_data;
		real_vector3d normalized_direction = original_direction;
		s_effect_vector effect_vectors[k_common_effect_vector_count];
#ifdef TAG_BUILD
		bool projectile_is_local = true;
#else
		bool projectile_is_local = !simulation_query_object_is_predicted(projectile_index);
#endif
		bool projectile_response_is_detonation = response == _projectile_response_detonate;
		bool projectile_response_is_attach = response == _projectile_response_attach;
		bool detonation_timer_started = !projectile->projectile.flags.test(_projectile_counting_down_bit) &&
			(projectile->projectile.flags.test(_projectile_stopped_after_collision_bit) || response == _projectile_response_attach);

		normalize3d_with_default(&normalized_direction, global_down3d);
		build_common_effect_vectors(&collision->point, &normalized_direction, &collision->plane.n, effect_vectors);

		material_effect_scale = PIN(material_effect_scale, 0.0f, 1.0f);
		material_effect_error = PIN(material_effect_error, 0.0f, 1.0f);

		effect_creation_data_initialize(&creation_data);
		creation_data.scale_a = material_effect_scale;
		creation_data.scale_b = material_effect_error;
		creation_data.effect_vector_count = NUMBEROF(effect_vectors);
		creation_data.effect_vectors = effect_vectors;
		creation_data.collision = collision;

		if (game_is_authoritative() ||
			(game_is_predicted() && (projectile_is_local || (!projectile_response_is_detonation && !projectile_response_is_attach))))
		{
			if (velocity_into_surface > 0.25f)
			{
				c_profile_section_scoped profile_scope_projectile_collision_effect(&projectile_collision_effect_section);
				bool create_simulation_action = false;

				for (long effect_index_index = 0; effect_index_index < NUMBEROF(effects); effect_index_index++)
				{
					long effect_index = effects[effect_index_index];

					if (effect_index != NONE)
					{
						projectile_effect_new(projectile_index, effect_index, collision, &creation_data, _effect_not_deterministic);
						create_simulation_action = true;
					}
				}

				if (projectile_definition->projectile.impact_effect.index != NONE && global_material_type != k_global_material_type_invalid)
				{
					projectile_effect_new(projectile_index, projectile_definition->projectile.impact_effect.index, collision, &creation_data, _effect_deterministic);
					create_simulation_action = true;
				}

				for (long sound_index_index = 0; sound_index_index < NUMBEROF(sounds); sound_index_index++)
				{
					long sound_index = sounds[sound_index_index];

					if (sound_index != NONE)
					{
						s_sound_location sound_location;

						sound_location.position = collision->point;
						sound_location.quantized_forward = game_sound_quantize_normal3d(&original_direction);
						sound_location.translational_velocity = *global_zero_vector3d;
						sound_location.game_location = collision->location;
						unattached_impulse_sound_new(sound_index, &sound_location, 1.0f);
						create_simulation_action = true;
					}
				}

				if (detonation_timer_started)
				{
					create_simulation_action = true;
				}
#ifndef TAG_BUILD

				if (create_simulation_action &&
					game_is_authoritative() &&
					projectile->object.simulation_entity_index != NONE &&
					(projectile_response_is_detonation || projectile_response_is_attach))
				{
					simulation_action_projectile_impact(detonation_timer_started, projectile_index, material_effect_scale, material_effect_error, &normalized_direction, collision);
				}
#endif
			}

			if (!projectile->projectile.flags.test(_projectile_counting_down_bit) &&
				(projectile->projectile.flags.test(_projectile_stopped_after_collision_bit) || response == _projectile_response_attach))
			{
				c_profile_section_scoped profile_scope_projectile_collision_effect(&projectile_collision_timer_effect_section);

				projectile_effect_new(projectile_index, projectile_definition->projectile.detonation_timer_started.index, collision, &creation_data, _effect_deterministic);
			}
		}
	}

	profile_exit(projectile_collision_e_section);
	profile_enter(projectile_collision_f_section);

	switch (response)
	{
	case _projectile_response_fizzle_ricochet:
	case _projectile_response_fizzle:
		projectile_set_action(projectile_index, _projectile_action_disappear);
		break;
	case _projectile_response_detonate:
		projectile_set_action(projectile_index, _projectile_action_detonate);
		break;
	case _projectile_response_attach:
#ifdef TAG_BUILD
		if (true)
#else
		if (!simulation_query_object_is_predicted(projectile_index))
#endif
		{
			projectile_attach(
				projectile_index,
				collision->type == _collision_result_object ? collision->object_index : NONE,
				collision->node_index,
				new_position,
				&collision->location);
		}
		break;
	case _projectile_response_overpenetrate:
	case _projectile_response_bounce:
	case _projectile_response_bounce_dud:
		break;
	default:
		match_halt(THIS_FILE, 2073);
	}

	profile_exit(projectile_collision_f_section);
	profile_exit(projectile_collision_section);
}

static void projectile_effect_new(long projectile_index, long definition_index, collision_result *collision, s_effect_creation_data *creation_data, e_effect_deterministic deterministic)
{
	bool deterministic_value;

	creation_data->definition_index = definition_index;
	object_get_damage_owner(projectile_index, &creation_data->damage_owner);

	deterministic_value = false;
	if (deterministic == _effect_deterministic)
	{
		deterministic_value = true;
	}
	else
	{
		match_assert(THIS_FILE, 2101, deterministic == _effect_not_deterministic);
	}

	creation_data->flags.set(_effect_creation_create_deterministic_bit, deterministic_value);

	if (collision->type == _collision_result_object)
	{
		creation_data->flags.set(_effect_creation_create_attached_bit, true);
		creation_data->object_index = collision->object_index;
		creation_data->node_index = collision->node_index;
	}

	effect_new_from_creation_data(creation_data);
}

static void projectile_adjust_for_angular_velocity_change(long object_index)
{
	projectile_datum *projectile = projectile_get(object_index);
	real_vector3d angular_velocity_axis = projectile->object.angular_velocity;
	real angular_velocity_magnitude = normalize3d(&angular_velocity_axis);

	if (angular_velocity_magnitude > _real_epsilon)
	{
		real angle = game_tick_length() * angular_velocity_magnitude;

		projectile->projectile.flags.set(_projectile_has_nonzero_angular_velocity_bit, true);
		projectile->projectile.rotation_axis = angular_velocity_axis;
		projectile->projectile.rotation_sine = sine(angle);
		projectile->projectile.rotation_cosine = cosine(angle);
	}
	else
	{
		projectile->projectile.flags.set(_projectile_has_nonzero_angular_velocity_bit, false);
		projectile->projectile.rotation_sine = 0.0f;
		projectile->projectile.rotation_cosine = 1.0f;
	}
}

bool projectile_compute_function_value(long projectile_index, string_id function, real *value, bool *active)
{
	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);
	real magnitude = 1.0f;
	bool exists = true;

	switch (function)
	{
	case _string_id_time_remaining:
		magnitude = projectile->projectile.detonation_timer;
		break;
	case _string_id_range_remaining:
		magnitude = match_assert_return(THIS_FILE, 2167, projectile_definition)->projectile.detonation_maximum_range != 0.0f ? projectile->projectile.odometer / projectile_definition->projectile.detonation_maximum_range : 0.0f;
		break;
	case _string_id_tracer:
		magnitude = projectile->projectile.flags.test(_projectile_tracer_bit) ? 1.0f : 0.0f;
		break;
	case _string_id_acceleration_range:
		if (projectile->projectile.flags.test(_projectile_disable_deceleration_bit))
		{
			magnitude = 1.0f;
		}
		else if (match_assert_return(THIS_FILE, 2182, projectile_definition)->projectile.initial_velocity != 0.0f && match_assert_return(THIS_FILE, 2183, projectile_definition)->projectile.final_velocity != 0.0f)
		{
			real t = (projectile->projectile.odometer - projectile_definition->projectile.initial_velocity_end_distance) * projectile_definition->projectile.runtime_oo_acceleration_distance;

			magnitude = PIN(t, 0.0f, 1.0f);
		}
		else
		{
			magnitude = 1.0f;
		}
		break;
	case _string_id_projectile_attach:
		magnitude = projectile->projectile.flags.test(_projectile_attached_bit) ? 1.0f : 0.0f;
		break;
	default:
		exists = false;
		break;
	}

	if (exists)
	{
		*value = magnitude;
		*active = magnitude > 0.0f;
	}

	return exists;
}

static void projectile_calculate_maximum_damage_distance(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);
	match_assert(THIS_FILE, 2218, projectile_definition);
	real definition_minimum_damage_distance;
	real definition_maximum_damage_distance;

	if (projectile->object.flags.test(_object_wholly_under_media_bit))
	{
		definition_minimum_damage_distance = projectile_definition->projectile.water_minimum_damage_distance;
		definition_maximum_damage_distance = projectile_definition->projectile.water_maximum_damage_distance;
	}
	else
	{
		definition_minimum_damage_distance = projectile_definition->projectile.air_minimum_damage_distance;
		definition_maximum_damage_distance = projectile_definition->projectile.air_maximum_damage_distance;
	}

	projectile->projectile.maximum_damage_distance = definition_maximum_damage_distance;
}

static bool projectile_collision_test_line(long projectile_index, real_point3d const *new_position, collision_result *collision_result)
{
	static profile_section projectile_collision_test_line = { "projectile_collision_test_line", NONE, true };
	static profile_section projectile_coll_simple = { "projectile_coll_simple", NONE, true };
	static profile_section projectile_coll_complex = { "projectile_coll_complex", NONE, true };
	bool collided = false;

	profile_enter(projectile_collision_test_line);

	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);

	profile_enter(projectile_coll_simple);
	bool collision_simple = collision_test_line(
		_collision_test_for_projectiles_flags,
		&projectile->object.relative_position,
		new_position,
		projectile->projectile.ignore_object_index,
		projectile_index,
		collision_result);
	profile_exit(projectile_coll_simple);

	if (collision_simple)
	{
		collided = true;
	}
	else if (match_assert_return(THIS_FILE, 2259, projectile_definition)->projectile.collision_radius < 0.0001f || projectile->object.owner_player_index == NONE)
	{
		collided = false;
	}
	else
	{
		real_point3d p0_left;
		real_point3d p1_left;
		real_point3d p0_right;
		real_point3d p1_right;
		real_vector3d left;
		real_vector3d forward;

		match_assert(THIS_FILE, 2268, projectile_definition);
		vector_from_points3d(&projectile->object.relative_position, new_position, &forward);
		if (normalize3d(cross_product3d(global_up3d, &forward, &left)) == 0.0f)
		{
			left = *global_left3d;
		}

		point_from_line3d(&projectile->object.relative_position, &left, (projectile_definition->projectile.collision_radius), &p0_left);
		point_from_line3d(new_position, &left, (projectile_definition->projectile.collision_radius), &p1_left);
		point_from_line3d(&projectile->object.relative_position, &left, -projectile_definition->projectile.collision_radius, &p0_right);
		point_from_line3d(new_position, &left, -projectile_definition->projectile.collision_radius, &p1_right);

		profile_enter(projectile_coll_complex);
		if (collision_test_line(_collision_test_for_projectiles_fat_flags, &p0_left, &p1_left, projectile->projectile.ignore_object_index, NONE, collision_result) ||
			collision_test_line(_collision_test_for_projectiles_fat_flags, &p0_right, &p1_right, projectile->projectile.ignore_object_index, NONE, collision_result))
		{
			collided = true;
		}
		else
		{
			collided = false;
		}
		profile_exit(projectile_coll_complex);
	}

	profile_exit(projectile_collision_test_line);

	return collided;
}

void projectile_detonate_external(long projectile_index)
{
	projectile_detonate(projectile_index, false, 0.0f);
}

static void projectile_detonate(long projectile_index, bool first_collision, real time_left)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	if (!projectile->projectile.flags.test(_projectile_detonated_bit))
	{
		projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);
		match_assert(THIS_FILE, 2326, projectile_definition);
		bool super_detonation = false;
		long super_detonation_object_index = NONE;
		real_point3d origin;
		real_vector3d forward;
		real_vector3d up;
		bool explosion_is_airborne = true;
		real damage_scale = projectile->projectile.damage_scale;

		projectile->projectile.flags.set(_projectile_detonated_bit, true);

		if (projectile_definition->projectile.flags.test(_projectile_super_combining_explosion_bit) &&
			!projectile->projectile.flags.test(_projectile_already_super_exploded_bit) &&
			projectile->object.parent_object_index != NONE)
		{
			object_datum *parent_object = object_get(projectile->object.parent_object_index);
			short child_projectile_count = 0;

			if (!parent_object->object.damage_flags.test(_object_dead_bit))
			{
				long child_projectile_index = parent_object->object.first_child_object_index;

				while (child_projectile_index != NONE)
				{
					object_datum *child_object = object_get(child_projectile_index);

					if (child_object->definition_index == projectile->definition_index &&
						!projectile_get(child_projectile_index)->projectile.flags.test(_projectile_already_super_exploded_bit))
					{
						child_projectile_count += 1;
					}

					child_projectile_index = child_object->object.next_object_index;
				}
			}

			if (parent_object->object.object_identifier.get_type() == _object_type_biped &&
				projectile_definition->projectile.super_detonation_projectile_count != 0 &&
				child_projectile_count > projectile_definition->projectile.super_detonation_projectile_count &&
				(((unit_datum *)object_get_and_verify_type(projectile->object.parent_object_index, _object_mask_biped))->unit.player_index == NONE || !game_is_campaign()))
			{
				real_point3d detonation_point = *global_origin3d;
				long child_projectile_index = parent_object->object.first_child_object_index;

				while (child_projectile_index != NONE)
				{
					object_datum *child_object = object_get(child_projectile_index);

					if (child_object->definition_index == projectile->definition_index &&
						!projectile_get(child_projectile_index)->projectile.flags.test(_projectile_already_super_exploded_bit))
					{
						projectile_datum *child_projectile = projectile_get(child_projectile_index);

						if (child_projectile_count <= projectile_definition->projectile.super_detonation_projectile_count)
						{
							real_point3d projectile_origin;

							child_projectile->projectile.flags.set(_projectile_already_super_exploded_bit, true);
							child_projectile->projectile.flags.set(_projectile_detonated_bit, true);
							child_projectile->projectile.detonation_timer = 0.0f;
							child_projectile->projectile.arming_time = 0.0f;
							object_get_origin(child_projectile_index, &projectile_origin);
							add_vectors3d((real_vector3d const *)&projectile_origin, (real_vector3d const *)&detonation_point, (real_vector3d *)&detonation_point);
						}
						else
						{
							child_projectile->projectile.detonation_timer *= _real_random(get_random_seed_address(), "super-detonation-time", THIS_FILE, 2400);
							child_projectile->projectile.arming_time *= _real_random(get_random_seed_address(), "super-detonation-arm-time", THIS_FILE, 2401);
						}

						child_projectile_count -= 1;
					}

					child_projectile_index = child_object->object.next_object_index;
				}

				scale_vector3d((real_vector3d *)&detonation_point, 1.0f / projectile_definition->projectile.super_detonation_projectile_count, (real_vector3d *)&detonation_point);
				super_detonation_object_index = projectile->object.parent_object_index;
				object_detach(projectile_index);
				{
					real_point3d known_good_point = projectile->object.relative_position;

					object_set_position(projectile_index, &detonation_point, NULL, NULL, NULL);
					object_force_inside_bsp(projectile_index, &known_good_point, projectile->object.parent_object_index);
				}
				super_detonation = true;
			}
		}

		object_get_origin(projectile_index, &origin);
		object_get_orientation(projectile_index, &forward, &up);

		if (projectile_definition->projectile.detonation_sound.index != NONE)
		{
			s_sound_location sound_location;

			sound_location.position = origin;
			sound_location.quantized_forward = game_sound_quantize_normal3d(&forward);
			sound_location.translational_velocity = *global_zero_vector3d;
			sound_location.game_location = projectile->object.location;
			unattached_impulse_sound_new(projectile_definition->projectile.detonation_sound.index, &sound_location, 1.0f);
		}

		if (first_collision)
		{
			long contrail_index = projectile_get_tracer_contrail_index(projectile_index);

			if (contrail_index != NONE)
			{
				contrail_owner_collision(contrail_index, false, game_tick_length() - time_left);
			}
		}

		if (!game_is_predicted())
		{
			long attached_detonation_damage_index = projectile->projectile.flags.test(_projectile_boarding_bit) ?
				projectile_definition->projectile.boarding_attached_detonation_damage.index :
				(super_detonation ? projectile_definition->projectile.super_attached_detonation_damage.index : projectile_definition->projectile.attached_detonation_damage.index);
			long damaged_object_index = super_detonation ? super_detonation_object_index : projectile->object.parent_object_index;

			if (damaged_object_index != NONE && attached_detonation_damage_index != NONE)
			{
				s_damage_data damage_data;

				damage_data_new(&damage_data, attached_detonation_damage_index);
				damage_data.scale = damage_scale;
				damage_data.damage_reporting_info = damage_reporting_info_build(projectile_definition->projectile.damage_reporting_type, _damage_reporting_modifier_silent_melee_or_attached_damage);
				SET_FLAG(damage_data.flags, _damage_from_weapon_bit, true);
				SET_FLAG(damage_data.flags, _damage_attached_damage_bit, true);
				object_get_orientation(projectile_index, &damage_data.direction, NULL);
				object_get_origin(projectile_index, &damage_data.origin);
				damage_data.epicenter = damage_data.origin;
				damage_data.shot_id = projectile->projectile.shot_id;
				object_get_damage_owner(projectile_index, &damage_data.damage_owner);
				object_cause_damage_simple(&damage_data, damaged_object_index);
			}
		}

		{
			s_damage_owner projectile_damage_owner;
			c_global_material_type detonation_material = projectile->projectile.hit_global_material;
			real material_effect_radius = projectile_definition->projectile.material_effect_radius;
			long detonation_effect_index = NONE;
#ifndef TAG_BUILD
			unsigned long projectile_effect_detonate_flags = 0;
#endif

			if (material_effect_radius != 0.0f &&
				projectile->object.parent_object_index == NONE &&
				!projectile->object.physics_flags.test(_object_at_rest_bit))
			{
				static real_vector3d const k_test_vectors[] =
				{
					{ 0.0f, 0.0f, -1.0f }
				};

				detonation_material = k_global_material_type_invalid;

				collision_log_begin_user(THIS_FILE, 2508, _collision_user_projectiles);
				for (long vector_index = 0; vector_index < NUMBEROF(k_test_vectors); vector_index++)
				{
					collision_result collision;
					real_vector3d test_vector;

					scale_vector3d(&k_test_vectors[vector_index], material_effect_radius, &test_vector);
					if (collision_test_vector(_collision_test_for_projectiles_flags, &origin, &test_vector, projectile_index, NONE, &collision))
					{
						detonation_material = collision.global_material_type;
						explosion_is_airborne = false;
						break;
					}
				}
				collision_log_end_user(THIS_FILE, 2523);
			}
			else
			{
				explosion_is_airborne = false;
			}

			detonation_effect_index = super_detonation ?
				projectile_definition->projectile.super_detonation_effect.index :
				(explosion_is_airborne ? projectile_definition->projectile.airborne_detonation_effect.index : projectile_definition->projectile.ground_detonation_effect.index);
			object_get_damage_owner(projectile_index, &projectile_damage_owner);

			if (detonation_material.valid() &&
				!projectile->projectile.flags.test(_projectile_has_created_material_detonation_effect_bit))
			{
				projectile->projectile.flags.set(_projectile_has_created_material_detonation_effect_bit, true);
#ifndef TAG_BUILD
				SET_FLAG(projectile_effect_detonate_flags, _simulation_projectile_effect_material_response_bit, true);
#endif
				projectile_material_detonation_effect(projectile->definition_index, &origin, &forward, &projectile_damage_owner, detonation_material, &projectile->projectile.hit_normal);
			}

			if (detonation_effect_index != NONE)
			{
				/* the effects for the clients: nothing in the tools */
				if (super_detonation)
				{
#ifndef TAG_BUILD
					SET_FLAG(projectile_effect_detonate_flags, _simulation_projectile_effect_super_detonation_bit, true);
#endif
				}
				else
				{
#ifndef TAG_BUILD
					SET_FLAG(projectile_effect_detonate_flags, _simulation_projectile_effect_detonation_bit, true);
#endif
				}

				projectile_detonation_effect(projectile->definition_index, &origin, &forward, &projectile_damage_owner, super_detonation, explosion_is_airborne);
			}

			if (projectile_definition->projectile.detonation_sound.index != NONE)
			{
#ifndef TAG_BUILD
				SET_FLAG(projectile_effect_detonate_flags, _simulation_projectile_effect_detonation_sound_bit, true);
#endif
			}
#ifndef TAG_BUILD

			if (game_is_server() && projectile_effect_detonate_flags != 0)
			{
				simulation_action_projectile_detonate(projectile_index, projectile_effect_detonate_flags, &detonation_material, &projectile->projectile.hit_normal);
			}
#endif
		}

		if (!game_is_predicted())
		{
			long detonation_damage_index = NONE;

			if (super_detonation)
			{
				detonation_damage_index = projectile_definition->projectile.super_detonation_damage.index;
			}
			else if (projectile->projectile.flags.test(_projectile_boarding_bit))
			{
				detonation_damage_index = projectile_definition->projectile.boarding_detonation_damage.index;
			}
			else
			{
				detonation_damage_index = projectile_definition->projectile.detonation_damage.index;
			}

			if (detonation_damage_index != NONE)
			{
				s_damage_data damage_data;

				damage_data_new(&damage_data, detonation_damage_index);
				damage_data.damage_reporting_info = damage_reporting_info_build(projectile_definition->projectile.damage_reporting_type, _damage_reporting_modifier_none);
				object_get_damage_owner(projectile_index, &damage_data.damage_owner);
				damage_data.scale = damage_scale;
				object_get_location(projectile_index, &damage_data.location);
				damage_data.origin = damage_data.epicenter = origin;
				damage_data.direction = forward;
				damage_data.shot_id = projectile->projectile.shot_id;
				area_of_effect_cause_damage(&damage_data, NONE);
			}
		}

		widgets_new(projectile_index);
#ifndef TAG_BUILD
		ai_handle_spatial_effect(projectile_index, &origin, _sound_type_weapon_detonation, projectile_definition->projectile.detonation_noise, 1);
#endif
	}
}

void projectile_detonation_effect(long projectile_definition_index, real_point3d const *projectile_origin, real_vector3d const *projectile_forward, s_damage_owner const *damage_owner, bool super_detonation, bool airborne)
{
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	match_assert(THIS_FILE, 2641, projectile_definition);
	long detonation_effect_index;
	s_effect_vector effect_vectors[4];

	match_assert(THIS_FILE, 2645, projectile_origin);
	match_assert(THIS_FILE, 2646, projectile_forward);

	effect_vectors[0].position = effect_vectors[1].position = effect_vectors[2].position = effect_vectors[3].position = *projectile_origin;
	effect_vectors[0].forward = *projectile_forward;
	effect_vectors[1].forward = *global_down3d;
	effect_vectors[2].forward = *global_up3d;
	negate_vector3d(projectile_forward, &effect_vectors[3].forward);
	effect_vectors[0].name = _string_id_forward;
	effect_vectors[1].name = _string_id_gravity;
	effect_vectors[2].name = _string_id_up;
	effect_vectors[3].name = _string_id_backward;

	detonation_effect_index = super_detonation ?
		projectile_definition->projectile.super_detonation_effect.index :
		(airborne ? projectile_definition->projectile.airborne_detonation_effect.index : projectile_definition->projectile.ground_detonation_effect.index);

	detonation_effect_index = detonation_effect_index;
	effect_new_unattached_from_markers_lite(detonation_effect_index, damage_owner, NUMBEROF(effect_vectors), effect_vectors, _effect_deterministic);
}

void projectile_sound_detonation_effect(long projectile_definition_index, real_point3d const *projectile_origin, real_vector3d const *projectile_forward)
{
	projectile_definition *projectile_definition = NULL;

	match_assert(THIS_FILE, 2677, projectile_origin);
	match_assert(THIS_FILE, 2678, projectile_forward);
	match_assert(THIS_FILE, 2679, projectile_definition_index != NONE);

	projectile_definition = projectile_definition_get(projectile_definition_index);
	match_assert(THIS_FILE, 2682, projectile_definition);

	if (projectile_definition->projectile.detonation_sound.index != NONE)
	{
		s_sound_location sound_location = { 0 };
		location computed_location = { 0 };

		scenario_location_from_point(&computed_location, projectile_origin);
		sound_location.position = *projectile_origin;
		sound_location.quantized_forward = game_sound_quantize_normal3d(projectile_forward);
		sound_location.translational_velocity = *global_zero_vector3d;
		sound_location.game_location = computed_location;
		unattached_impulse_sound_new(projectile_definition->projectile.detonation_sound.index, &sound_location, 1.0f);
	}
}

void projectile_material_detonation_effect(long projectile_definition_index, real_point3d const *projectile_origin, real_vector3d const *projectile_forward, s_damage_owner const *damage_owner, c_global_material_type hit_global_material, real_vector3d const *hit_normal)
{
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	long effects[3];
	long sounds[3];
	location computed_location;

	scenario_location_from_point(&computed_location, projectile_origin);
	projectile_get_effects(
		projectile_origin,
		projectile_definition,
		_material_effect_impact,
		hit_global_material,
		&effects[0],
		&effects[1],
		&effects[2],
		&sounds[0],
		&sounds[1],
		&sounds[2]);

	for (long effect_index_index = 0; effect_index_index < NUMBEROF(effects); effect_index_index++)
	{
		long effect_index = effects[effect_index_index];

		if (effect_index != NONE)
		{
			s_effect_vector effect_vectors[6];

			match_assert(THIS_FILE, 2730, projectile_origin);
			match_assert(THIS_FILE, 2731, projectile_forward);
			match_assert(THIS_FILE, 2732, hit_normal);

			build_common_effect_vectors(projectile_origin, projectile_forward, hit_normal, effect_vectors);
			effect_new_unattached_from_markers_lite(effect_index, damage_owner, NUMBEROF(effect_vectors), effect_vectors, _effect_deterministic);
		}
	}

	for (long sound_index_index = 0; sound_index_index < NUMBEROF(sounds); sound_index_index++)
	{
		long sound_index = sounds[sound_index_index];

		if (sound_index != NONE)
		{
			s_sound_location sound_location;

			sound_location.position = *projectile_origin;
			sound_location.quantized_forward = game_sound_quantize_normal3d(projectile_forward);
			sound_location.translational_velocity = *global_zero_vector3d;
			sound_location.game_location = computed_location;
			unattached_impulse_sound_new(sound_index, &sound_location, 1.0f);
		}
	}
}

void projectile_impact_detonation_effect(long projectile_definition_index, real material_effect_scale, real material_effect_error, real_vector3d const *impact_direction_normal, real_point3d const *collision_point, real_vector3d const *collision_plane_normal, c_global_material_type material_type, bool collision_type_is_object, long collision_object_index, long collision_node_index, bool detonation_timer_started)
{
	s_effect_creation_data creation_data;
	s_effect_vector effect_vectors[6];
	long effects[3] = { NONE, NONE, NONE };
	long sounds[3] = { NONE, NONE, NONE };
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	location computed_location;

	match_assert(THIS_FILE, 2784, impact_direction_normal);
	match_assert(THIS_FILE, 2785, collision_point);
	match_assert(THIS_FILE, 2786, collision_plane_normal);

	scenario_location_from_point(&computed_location, collision_point);
	build_common_effect_vectors(collision_point, impact_direction_normal, collision_plane_normal, effect_vectors);

	effect_creation_data_initialize(&creation_data);
	creation_data.flags.clear();
	if (collision_type_is_object)
	{
		creation_data.flags.set(_effect_creation_create_attached_bit, true);
		creation_data.object_index = collision_object_index;
		creation_data.node_index = (short)collision_node_index;
	}
	creation_data.scale_a = material_effect_scale;
	creation_data.scale_b = material_effect_error;
	creation_data.effect_vector_count = NUMBEROF(effect_vectors);
	creation_data.effect_vectors = effect_vectors;

	projectile_get_effects(
		collision_point,
		projectile_definition,
		_material_effect_impact,
		material_type,
		&effects[0],
		&effects[1],
		&effects[2],
		&sounds[0],
		&sounds[1],
		&sounds[2]);

	if (detonation_timer_started && projectile_definition->projectile.detonation_timer_started.index != NONE)
	{
		creation_data.flags.set(_effect_creation_create_deterministic_bit, true);
		creation_data.definition_index = projectile_definition->projectile.detonation_timer_started.index;
		effect_new_from_creation_data(&creation_data);
	}
	else
	{
		for (long effect_index_index = 0; effect_index_index < NUMBEROF(effects); effect_index_index++)
		{
			long effect_index = effects[effect_index_index];

			if (effect_index != NONE)
			{
				creation_data.definition_index = effect_index;
				effect_new_from_creation_data(&creation_data);
			}
		}

		creation_data.flags.set(_effect_creation_create_deterministic_bit, true);
		if (projectile_definition->projectile.impact_effect.index != NONE)
		{
			creation_data.definition_index = projectile_definition->projectile.impact_effect.index;
			effect_new_from_creation_data(&creation_data);
		}

		for (long sound_index_index = 0; sound_index_index < NUMBEROF(sounds); sound_index_index++)
		{
			long sound_index = sounds[sound_index_index];

			if (sound_index != NONE)
			{
				s_sound_location sound_location;

				sound_location.position = *collision_point;
				sound_location.quantized_forward = game_sound_quantize_normal3d(impact_direction_normal);
				sound_location.translational_velocity = *global_zero_vector3d;
				sound_location.game_location = computed_location;
				unattached_impulse_sound_new(sound_index, &sound_location, 1.0f);
			}
		}
	}
}

bool projectile_handle_parent_destroyed(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	match_assert(THIS_FILE, 2879, projectile->object.parent_object_index != NONE);

	projectile->projectile.arming_time = 1.0f;
	projectile->projectile.detonation_timer = 1.0f;
	projectile->projectile.flags.set(_projectile_attached_bit, false);
	object_detach(projectile_index);

	return true;
}

static long projectile_get_tracer_contrail_index(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);
	long contrail_index = NONE;

	if (projectile->projectile.tracer_attachment_index_index != NONE)
	{
		long attachment_count;
		s_object_attachment *attachments = (s_object_attachment *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(projectile_index, projectile, &match_assert_return(THIS_FILE, 2897, projectile)->object.attachments, sizeof(s_object_attachment), &attachment_count);

		if (projectile->projectile.tracer_attachment_index_index >= 0 &&
			projectile->projectile.tracer_attachment_index_index < attachment_count &&
			attachments[projectile->projectile.tracer_attachment_index_index].attachment_type == _object_attachment_type_contrail)
		{
			contrail_index = attachments[projectile->projectile.tracer_attachment_index_index].attachment_index;
		}
	}

	return contrail_index;
}

static void projectile_set_tracer_contrail_index(long projectile_index, long contrail_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	if (projectile->projectile.tracer_attachment_index_index != NONE)
	{
		long attachment_count;
		s_object_attachment *attachments = (s_object_attachment *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(projectile_index, projectile, &match_assert_return(THIS_FILE, 2919, projectile)->object.attachments, sizeof(s_object_attachment), &attachment_count);

		if (projectile->projectile.tracer_attachment_index_index >= 0 &&
			projectile->projectile.tracer_attachment_index_index < attachment_count)
		{
			attachments[projectile->projectile.tracer_attachment_index_index].attachment_type = _object_attachment_type_contrail;
			attachments[projectile->projectile.tracer_attachment_index_index].attachment_index = contrail_index;
		}
	}
}

static s_projectile_material_response_definition const *projectile_definition_find_material_response(projectile_definition *projectile_definition, c_global_material_type root_global_material_type)
{
	static profile_section projectile_get_response = { "projectile_get_response", NONE, true };
	s_projectile_material_response_definition const *result = NULL;
	long material_responses_count = projectile_definition->projectile.material_responses.count;
	c_global_material_type current_global_material_type = root_global_material_type;

	profile_enter(projectile_get_response);

	while (result == NULL && global_get_material(current_global_material_type) != NULL)
	{
		s_global_material_definition *material = global_get_material(current_global_material_type);

		for (long index = 0; index < material_responses_count; index++)
		{
			s_projectile_material_response_definition *material_response = TAG_BLOCK_GET_ELEMENT(&projectile_definition->projectile.material_responses, index, s_projectile_material_response_definition);

			if (material_response->material_type == current_global_material_type)
			{
				result = material_response;
				break;
			}
		}

		current_global_material_type = material->parent_type;
	}

	if (result == NULL)
	{
		result = &default_projectile_material_response;
	}

	profile_exit(projectile_get_response);

	return result;
}

void projectile_attach(long projectile_index, long parent_index, short parent_node_index, real_point3d const *position, location const *location)
{
	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);

	if (parent_index != NONE && match_assert_return(THIS_FILE, 2982, projectile_definition)->projectile.flags.test(_projectile_super_combining_explosion_bit))
	{
		object_datum *new_parent = object_get(parent_index);
		long child_projectile_index = new_parent->object.first_child_object_index;
		short child_projectile_count = 0;

		while (child_projectile_index != NONE)
		{
			object_datum *child_object = object_get(child_projectile_index);

			if (child_object->definition_index == projectile->definition_index &&
				!projectile_get(child_projectile_index)->projectile.flags.test(_projectile_already_super_exploded_bit))
			{
				projectile_datum *child_projectile = projectile_get(child_projectile_index);

				child_projectile->projectile.arming_time = 0.0f;
				child_projectile->projectile.detonation_timer = 0.0f;
				child_projectile_count += 1;
			}

			if (projectile_definition->projectile.super_detonation_projectile_count != 0 &&
				child_projectile_count >= projectile_definition->projectile.super_detonation_projectile_count)
			{
				projectile->projectile.flags.set(_projectile_will_super_explode_bit, true);
				break;
			}

			child_projectile_index = child_object->object.next_object_index;
		}
	}

	object_set_position(projectile_index, position, NULL, NULL, location);
	object_set_velocities(projectile_index, global_zero_vector3d, global_zero_vector3d);
	projectile->projectile.flags.set(_projectile_attached_bit, true);
	object_set_at_rest(projectile_index, true);

	if (parent_index != NONE)
	{
		object_attach_to_node(parent_index, projectile_index, parent_node_index);
#ifndef TAG_BUILD

		if (TEST_FLAG(_object_mask_unit, object_get_type(parent_index)))
		{
			unit_datum *unit = unit_get(parent_index);

			if (unit->unit.actor_index != NONE)
			{
				ai_handle_projectile_attach(unit->unit.actor_index, projectile_index);
			}
		}
#endif
	}

	{
		real detonation_time = 0.0f;

		if (projectile->projectile.flags.test(_projectile_boarding_bit))
		{
			detonation_time = projectile_definition->projectile.boarding_detonation_time;
		}
		else if (projectile_definition->projectile.flags.test(_projectile_detonation_max_time_if_attached_bit))
		{
			detonation_time = projectile_definition->projectile.detonation_maximum_time;
		}

		real detonation_time_in_ticks = game_seconds_to_ticks_real(detonation_time);

		if (detonation_time_in_ticks >= 1.0f)
		{
			projectile->projectile.detonation_timer_delta = 1.0f / detonation_time_in_ticks;
		}
	}
#ifndef TAG_BUILD

	simulation_action_projectile_attached(projectile_index, parent_index, parent_node_index, position, location);
#endif
}

static void projectile_get_effects(real_point3d const *origin, projectile_definition *projectile_definition, e_effect_type effect_type, c_global_material_type material_type, long *base_effect_index, long *sweetener_effect_index, long *secondary_effect_index, long *base_sound_index, long *sweetener_sound_index, long *secondary_sound_index)
{
	match_assert(THIS_FILE, 3084, projectile_definition);

	long material_effects_index = projectile_definition->object.material_effects.index;

	if (material_effects_index != NONE)
	{
		material_effect_find_effects(
			false,
			origin,
			material_effects_index,
			k_global_material_type_invalid,
			material_type,
			effect_type,
			_small_sweetener,
			base_sound_index,
			base_effect_index,
			sweetener_sound_index,
			sweetener_effect_index,
			secondary_sound_index,
			secondary_effect_index);
	}
	else
	{
		if (base_effect_index)
		{
			*base_effect_index = NONE;
		}
		if (sweetener_effect_index)
		{
			*sweetener_effect_index = NONE;
		}
		if (secondary_effect_index)
		{
			*secondary_effect_index = NONE;
		}
		if (base_sound_index)
		{
			*base_sound_index = NONE;
		}
		if (sweetener_sound_index)
		{
			*sweetener_sound_index = NONE;
		}
		if (secondary_sound_index)
		{
			*secondary_sound_index = NONE;
		}
	}
}

static void projectile_get_effects_by_projectile(long projectile_index, real_point3d const *origin, projectile_definition *projectile_definition, e_effect_type effect_type, c_global_material_type material_type, long *base_effect_index, long *sweetener_effect_index, long *secondary_effect_index, long *base_sound_index, long *sweetener_sound_index, long *secondary_sound_index)
{
	long material_effects_index = projectile_definition->object.material_effects.index;

	if (material_effects_index != NONE)
	{
		bool always_create_effects = false;

		if (projectile_index != NONE)
		{
			projectile_datum const *projectile = projectile_get(projectile_index);

			if (game_is_multiplayer() && game_is_authoritative() && projectile->object.simulation_entity_index != NONE)
			{
				always_create_effects = true;
			}
		}

		material_effect_find_effects(
			always_create_effects,
			origin,
			material_effects_index,
			k_global_material_type_invalid,
			material_type,
			effect_type,
			_small_sweetener,
			base_sound_index,
			base_effect_index,
			sweetener_sound_index,
			sweetener_effect_index,
			secondary_sound_index,
			secondary_effect_index);
	}
	else
	{
		if (base_effect_index)
		{
			*base_effect_index = NONE;
		}
		if (sweetener_effect_index)
		{
			*sweetener_effect_index = NONE;
		}
		if (secondary_effect_index)
		{
			*secondary_effect_index = NONE;
		}
		if (base_sound_index)
		{
			*base_sound_index = NONE;
		}
		if (sweetener_sound_index)
		{
			*sweetener_sound_index = NONE;
		}
		if (secondary_sound_index)
		{
			*secondary_sound_index = NONE;
		}
	}
}

static real projectile_definition_get_velocity_multiplier(long projectile_definition_index, long player_index)
{
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	match_assert(THIS_FILE, 3186, projectile_definition);

	if (projectile_definition->projectile.flags.test(_projectile_faster_when_owned_by_player_bit))
	{
		if (player_index == NONE)
		{
			return game_difficulty_get_value(_game_difficulty_rate_of_fire_scale);
		}
		else
		{
			return 1.5f;
		}
	}
	else
	{
		return 1.0f;
	}
}
