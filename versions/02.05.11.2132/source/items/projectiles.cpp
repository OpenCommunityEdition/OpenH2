/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "cache/cache_files.h"
#include "cseries/profile.h"
#include "effects/contrail_definitions.h"
#include "effects/contrails.h"
#include "effects/effects.h"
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
#include "objects/damage.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/physics_constants.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/sound_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\items\\projectiles.cpp"
#define SECONDS_PER_TICK (1.0f / TICKS_PER_SECOND)

enum
{
	MAXIMUM_PROJECTILE_COLLISIONS_PER_UPDATE = 10,
	SUPER_DETONATION_PROJECTILE_COUNT = 6
};

/* effect markers */
enum
{
	_effect_vector_normal = 0,
	_effect_vector_incident,
	_effect_vector_negative_incident,
	_effect_vector_reflected,
	_effect_vector_gravity,
	_effect_vector_up,
	NUMBER_OF_EFFECT_MARKERS
};

/* ---------- prototypes */

static void projectile_set_action(long projectile_index, short action);
static void projectile_collision(long projectile_index, collision_result *collision, real_point3d *new_position, real_vector3d *new_velocity, real time_left);
static void projectile_effect_new(long projectile_index, long definition_index, collision_result *collision, real_point3d *points, real_vector3d *vectors, real scale_a, real scale_b);
static void projectile_adjust_for_angular_velocity_change(long object_index);
static void projectile_calculate_deceleration(long projectile_index);
static real projectile_calculate_deceleration_from_distances(projectile_definition *projectile_definition, real minimum_distance, real maximum_distance);
static bool projectile_collision_test_line(long projectile_index, real_point3d const *new_position, collision_result *collision_result);
static void projectile_detonate(long projectile_index, bool first_collision, real time_left);

/* ---------- globals */

string_id global_effect_marker_names[NUMBER_OF_EFFECT_MARKERS] =
{
	_string_id_normal,
	_string_id_incident,
	_string_id_negative_incident,
	_string_id_reflection,
	_string_id_gravity,
	_string_id_up
};

static real const seconds_per_tick = 1.0f / TICKS_PER_SECOND;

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

	SET_FLAG(projectile->projectile.flags, _projectile_tracer_bit, false);
}

void projectiles_delete_all(void)
{
	c_object_iterator<projectile_datum> iterator;

	iterator.begin(_object_mask_projectile, 0);

	while (iterator.next())
	{
		object_delete(iterator.get_index());
	}
}

bool projectile_new(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);

	projectile->projectile.flags = FLAG(_projectile_tracer_bit);
	projectile->projectile.target_object_index = NONE;
	projectile->projectile.action = _projectile_action_none;
	projectile->projectile.hit_material_type = NONE;
	projectile->projectile.ignore_object_index = object_get_ultimate_parent(projectile->object.owner_object_index);

	{
		real detonation_time_in_ticks;

		if (TEST_FLAG(projectile_definition->projectile.flags, _projectile_detonation_max_time_if_attached_bit))
		{
			detonation_time_in_ticks = projectile_definition->projectile.detonation_minimum_time * TICKS_PER_SECOND;
		}
		else
		{
			detonation_time_in_ticks = _real_random_range(get_global_random_seed_address(), THIS_FILE, 159, projectile_definition->projectile.detonation_minimum_time, projectile_definition->projectile.detonation_maximum_time) * TICKS_PER_SECOND;
		}

		if (detonation_time_in_ticks >= 1.0f)
		{
			projectile->projectile.detonation_timer_delta = 1.0f / detonation_time_in_ticks;
		}
	}

	{
		real arming_time_in_ticks = projectile_definition->projectile.arming_time * TICKS_PER_SECOND;

		if (arming_time_in_ticks >= 1.0f)
		{
			projectile->projectile.arming_time_delta = 1.0f / arming_time_in_ticks;
		}
	}

	projectile->projectile.tracer_attachment_index_index = NONE;

	for (short attachment_index = 0; attachment_index < projectile_definition->object.attachments.count; attachment_index++)
	{
		object_attachment_definition *attachment = TAG_BLOCK_GET_ELEMENT(&projectile_definition->object.attachments, attachment_index, object_attachment_definition);

		if (attachment->type.group_tag == CONTRAIL_DEFINITION_TAG)
		{
			projectile->projectile.tracer_attachment_index_index = attachment_index;
			break;
		}
	}

	point_from_line3d((real_point3d const *)&projectile->object.translational_velocity, &projectile->object.forward, (projectile_definition->projectile.initial_velocity), (real_point3d *)&projectile->object.translational_velocity);
	SET_FLAG(projectile->object.flags, _object_wholly_under_media_bit, scenario_location_underwater(&projectile->object.location, &projectile->object.bounding_sphere_center, NULL));
	projectile_adjust_for_angular_velocity_change(projectile_index);
	projectile_export_function_values(projectile_index);
	projectile_calculate_deceleration(projectile_index);
	SET_FLAG(projectile->object.flags, _object_shadowless_bit, true);
	SET_FLAG(projectile->object.flags, _object_deleted_when_deactivated_bit, true);

	return true;
}

void projectile_delete(long projectile_index)
{
}

void projectile_set_target_object_index(long projectile_index, long target_object_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	projectile->projectile.target_object_index = target_object_index;
}

void projectile_make_tracer(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	SET_FLAG(projectile->projectile.flags, _projectile_tracer_bit, true);
}

bool projectile_update(long projectile_index)
{
	static profile_section profile_section_projectile_inner_update = { "projectile_inner_update", NONE, true };
	static profile_section profile_section_projectile_update = { "projectile_update", NONE, true };

	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);
	real time_left = 1.0f;
	short collision_count = 0;
	bool flyby_latch = false;

	profile_enter(profile_section_projectile_update);

	if (!TEST_FLAG(projectile->projectile.flags, _projectile_tracer_bit) &&
		projectile->projectile.tracer_attachment_index_index != NONE)
	{
		if (projectile->object.attachment_indices[projectile->projectile.tracer_attachment_index_index] != NONE)
		{
			contrail_delete(projectile->object.attachment_indices[projectile->projectile.tracer_attachment_index_index]);
		}

		projectile->object.attachment_indices[projectile->projectile.tracer_attachment_index_index] = NONE;
		projectile->projectile.tracer_attachment_index_index = NONE;
	}

	projectile->projectile.arming_time += projectile->projectile.arming_time_delta;
	projectile->projectile.deceleration_timer += projectile->projectile.deceleration_timer_delta;

	{
		bool update;

		switch (projectile_definition->projectile.detonation_timer_mode)
		{
		case _detonation_timer_once_bounced:
			update = TEST_FLAG(projectile->projectile.flags, _projectile_collided_once_bit);
			break;
		case _detonation_timer_when_at_rest:
			update = TEST_FLAG(projectile->projectile.flags, _projectile_stopped_after_collision_bit);
			break;
		default:
			update = true;
			break;
		}

		if (TEST_FLAG(projectile->projectile.flags, _projectile_counting_down_bit) ||
			TEST_FLAG(projectile->projectile.flags, _projectile_attached_bit))
		{
			update = true;
		}

		if (update)
		{
			if (!TEST_FLAG(projectile->projectile.flags, _projectile_counting_down_bit))
			{
				SET_FLAG(projectile->projectile.flags, _projectile_counting_down_bit, true);
			}

			projectile->projectile.detonation_timer += projectile->projectile.detonation_timer_delta;

			if (projectile->projectile.detonation_timer >= 1.0f)
			{
				projectile_set_action(projectile_index, _projectile_action_detonate);
			}
		}
	}

	projectile_export_function_values(projectile_index);

	while (time_left > 0.0f &&
		(projectile->projectile.action == _projectile_action_none ||
		(projectile->projectile.action == _projectile_action_detonate && projectile->projectile.arming_time_delta != 0.0f && projectile->projectile.arming_time < 1.0f)) &&
		!TEST_FLAG(projectile->projectile.flags, _projectile_attached_bit) &&
		!TEST_FLAG(projectile->object.flags, _object_at_rest_bit) &&
		projectile->object.parent_object_index == NONE)
	{
		profile_enter(profile_section_projectile_inner_update);

		real speed = magnitude3d(&projectile->object.translational_velocity);
		long flyby_ignore_object_index;
		real_vector3d new_velocity = projectile->object.translational_velocity;
		real_point3d new_position;
		collision_result collision;
		bool collision_valid = false;
		real new_speed = speed;
		real gravity;
		real average_speed = speed;
		real_vector3d average_velocity = projectile->object.translational_velocity;

		flyby_ignore_object_index = projectile->projectile.ignore_object_index;

		match_assert_valid_real_vector3d(THIS_FILE, 329, &projectile->object.translational_velocity);

		if (projectile->projectile.target_object_index != NONE && projectile_definition->projectile.guided_angular_velocity > 0.0f)
		{
			object_datum *target_object = object_get(projectile->projectile.target_object_index);
			real guided_angular_velocity = projectile_definition->projectile.guided_angular_velocity * SECONDS_PER_TICK;
			real_point3d target_point;
			real_vector3d projectile_to_target;
			real_vector3d axis;
			real_vector3d unit_offset;
			real_euler_angles2d direction_angles;
			real error_radius;
			real distance;

			if (TEST_FLAG(_object_mask_unit, target_object->object.type) &&
				unit_get(projectile->projectile.target_object_index)->unit.player_index != NONE)
			{
				guided_angular_velocity *= game_difficulty_get_value(_game_difficulty_projectile_guidance_vs_player_scale);
			}

			distance = distance3d(&target_object->object.bounding_sphere_center, &projectile->object.bounding_sphere_center);

			if (distance > 10.0f)
			{
				error_radius = 1.0f;
			}
			else if (distance > 2.0f)
			{
				error_radius = (distance - 2.0f) * (1.0f - 0.0f) / (10.0f - 2.0f) + 0.0f;
				error_radius = PIN(error_radius, 0.0f, 1.0f);
			}
			else
			{
				error_radius = 0.0f;
			}

			unit_get_center_of_mass(projectile->projectile.target_object_index, &target_point);
			set_real_euler_angles2d(
				&direction_angles,
				_pi - periodic_function_evaluate(
					_periodic_function_wander,
					((game_time_get() + 3 * DATUM_INDEX_TO_IDENTIFIER(projectile_index)) & UNSIGNED_SHORT_MAX) / (3.0f * TICKS_PER_SECOND)) * (_pi / 2),
				periodic_function_evaluate(
					_periodic_function_wander,
					((game_time_get() + 7 * DATUM_INDEX_TO_IDENTIFIER(projectile_index)) & UNSIGNED_SHORT_MAX) / (3.0f * TICKS_PER_SECOND)) * (2.0f * _pi));
			vector3d_from_euler_angles2d(&unit_offset, &direction_angles);
			point_from_line3d(&target_point, &unit_offset, error_radius, &target_point);
			vector_from_points3d(&projectile->object.position, &target_point, &projectile_to_target);
			cross_product3d(&projectile->object.translational_velocity, &projectile_to_target, &axis);

			if (dot_product3d(&projectile->object.translational_velocity, &projectile_to_target) > 0.0f && normalize3d(&axis) > 0.0f)
			{
				rotate_vector_about_axis(&new_velocity, &axis, sine(guided_angular_velocity), cosine(guided_angular_velocity));
			}
		}

		match_vassert(THIS_FILE, 416, valid_real_vector3d(&new_velocity), "projectile velocity is bad after steering.");

		if (projectile->projectile.deceleration_timer >= 1.0f)
		{
			if (speed > projectile_definition->projectile.final_velocity && projectile->projectile.deceleration != 0.0f)
			{
				new_speed = speed - time_left * projectile->projectile.deceleration;

				if (new_speed <= projectile_definition->projectile.final_velocity)
				{
					real fraction = (speed - projectile_definition->projectile.final_velocity) / (time_left * projectile->projectile.deceleration);

					new_speed = 0.99f * projectile_definition->projectile.final_velocity;
					average_speed = fraction * 0.5f * (speed + new_speed) + (1.0f - fraction) * projectile_definition->projectile.final_velocity;
					scale_vector3d(&new_velocity, new_speed / speed, &new_velocity);
					average_velocity.i = fraction * 0.5f * (new_velocity.i + projectile->object.translational_velocity.i) + (1.0f - fraction) * new_velocity.i;
					average_velocity.j = fraction * 0.5f * (new_velocity.j + projectile->object.translational_velocity.j) + (1.0f - fraction) * new_velocity.j;
					average_velocity.k = fraction * 0.5f * (new_velocity.k + projectile->object.translational_velocity.k) + (1.0f - fraction) * new_velocity.k;
				}
				else
				{
					average_speed = speed - 0.5f * projectile->projectile.deceleration * time_left;
					scale_vector3d(&new_velocity, new_speed / speed, &new_velocity);
					average_velocity.i = (new_velocity.i + projectile->object.translational_velocity.i) * 0.5f;
					average_velocity.j = (new_velocity.j + projectile->object.translational_velocity.j) * 0.5f;
					average_velocity.k = (new_velocity.k + projectile->object.translational_velocity.k) * 0.5f;
				}
			}
			else if (projectile_definition->projectile.detonation_maximum_range == 0.0f &&
				projectile_definition->projectile.detonation_maximum_time == 0.0f &&
				projectile_definition->projectile.detonation_minimum_velocity <= projectile_definition->projectile.final_velocity &&
				(projectile->projectile.deceleration != 0.0f || projectile->projectile.odometer >= projectile->projectile.maximum_damage_distance))
			{
				projectile_set_action(projectile_index, _projectile_action_disappear);
			}
			else if (speed < projectile_definition->projectile.final_velocity && speed > 0.0f)
			{
				scale_vector3d(&new_velocity, 0.99f * projectile_definition->projectile.final_velocity / speed, &new_velocity);
			}
		}

		match_vassert(THIS_FILE, 464, valid_real_vector3d(&new_velocity), "projectile velocity is bad after deceleration.");

		if (TEST_FLAG(projectile->object.flags, _object_wholly_under_media_bit))
		{
			gravity = global_gravity * projectile_definition->projectile.water_gravity_scale;
		}
		else
		{
			gravity = global_gravity * projectile_definition->projectile.air_gravity_scale;
		}

		new_velocity.k -= gravity * time_left;
		average_velocity.k -= 0.5f * gravity * time_left;
		match_vassert(THIS_FILE, 479, valid_real_vector3d(&new_velocity), "projectile velocity is bad after gravity.");

		{
			real t;

			if (projectile_definition->projectile.detonation_maximum_range != 0.0f &&
				average_speed * time_left + projectile->projectile.odometer > projectile_definition->projectile.detonation_maximum_range)
			{
				if (average_speed != 0.0f)
				{
					t = (projectile_definition->projectile.detonation_maximum_range - projectile->projectile.odometer) / average_speed * time_left;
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

			point_from_line3d(&projectile->object.position, &average_velocity, t * time_left, &new_position);
		}

		match_assert_valid_real_point3d(THIS_FILE, 508, &new_position);
		collision_log_begin_user(THIS_FILE, 510, _collision_user_projectiles);

		if (collision_count != MAXIMUM_PROJECTILE_COLLISIONS_PER_UPDATE &&
			projectile->projectile.action != _projectile_action_disappear &&
			(collision_valid = true) == true &&
			projectile_collision_test_line(projectile_index, &new_position, &collision))
		{
			time_left = 1.0f - collision.t;
			new_velocity.k += gravity * time_left;

			if (new_speed != 0.0f)
			{
				real collision_speed = time_left * projectile->projectile.deceleration + new_speed;

				collision_speed = CEILING(collision_speed, speed);
				scale_vector3d(&new_velocity, collision_speed / new_speed, &new_velocity);
			}

			if (collision.plane.n.k > 0.3f)
			{
				SET_FLAG(projectile->projectile.flags, _projectile_collided_once_bit, true);
			}

			projectile->projectile.ignore_object_index = NONE;
			projectile_collision(projectile_index, &collision, &new_position, &new_velocity, time_left);
			collision_count++;
			ai_handle_spatial_effect(projectile_index, &collision.point, _ai_spatial_effect_weapon_impact, projectile_definition->projectile.impact_noise, 1);

			if (TEST_FLAG(projectile->projectile.flags, _projectile_attached_bit))
			{
				collision_valid = false;
			}
		}
		else
		{
			if (collision_count == MAXIMUM_PROJECTILE_COLLISIONS_PER_UPDATE)
			{
				projectile_set_action(projectile_index, _projectile_action_detonate);
			}

			time_left = 0.0f;
		}

		collision_log_end_user(THIS_FILE, 564);

		if (collision_valid)
		{
			real_vector3d travel;

			vector_from_points3d(&projectile->object.position, &new_position, &travel);
			projectile->projectile.odometer += magnitude3d(&travel);

			if (!flyby_latch && projectile_definition->projectile.flyby_sound.index != NONE)
			{
				for (long user_index = 0; user_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; user_index++)
				{
					long unit_index = players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE;

					if (unit_index != NONE && unit_index != flyby_ignore_object_index)
					{
						real_vector3d perp;
						real_vector3d parallel;
						real_point3d const *first_person_position = &object_get(unit_index)->object.bounding_sphere_center;
						real_vector3d ps;
						real maximum_distance = sound_definition_get_maximum_distance(projectile_definition->projectile.flyby_sound.index);
						real dot;

						vector_from_points3d(&projectile->object.position, first_person_position, &ps);
						component_vectors_from_direction3d(&ps, &travel, &parallel, &perp);
						dot = dot_product3d(&parallel, &travel);

						if (dot >= 0.0f &&
							dot < magnitude_squared3d(&travel) &&
							magnitude_squared3d(&perp) < maximum_distance * maximum_distance)
						{
							sound_location sound_location;

							point_from_line3d(first_person_position, &perp, -1.0f, &sound_location.position);
							sound_location.forward = travel;
							normalize3d(&sound_location.forward);
							sound_location.translational_velocity = *global_zero_vector3d;
							sound_location.game_location = collision.location;
							unattached_impulse_sound_new(projectile_definition->projectile.flyby_sound.index, &sound_location, 1.0f);
							flyby_latch = true;
						}
					}
				}
			}

			if (TEST_FLAG(projectile_definition->projectile.flags, _projectile_oriented_along_velocity_bit) &&
				(projectile->object.translational_velocity.i != 0.0f || projectile->object.translational_velocity.j != 0.0f || projectile->object.translational_velocity.k != 0.0f))
			{
				real_vector3d forward = projectile->object.translational_velocity;

				if (normalize3d(&forward) > 0.0f)
				{
					real_vector3d left;

					projectile->object.forward = forward;
					cross_product3d(&projectile->object.up, &projectile->object.forward, &left);

					if (normalize3d(cross_product3d(&projectile->object.forward, &left, &projectile->object.up)) == 0.0f)
					{
						normalize3d(perpendicular3d(&projectile->object.forward, &projectile->object.up));
					}
				}

				rotate_vector_about_axis(&projectile->object.up, &projectile->object.forward, projectile->projectile.rotation_sine, projectile->projectile.rotation_cosine);
			}
			else if (TEST_FLAG(projectile->projectile.flags, _projectile_has_nonzero_angular_velocity_bit))
			{
				real_vector3d left;

				rotate_vector_about_axis(
					&projectile->object.forward,
					&projectile->projectile.rotation_axis,
					projectile->projectile.rotation_sine,
					projectile->projectile.rotation_cosine);
				rotate_vector_about_axis(&projectile->object.up, &projectile->projectile.rotation_axis, projectile->projectile.rotation_sine, projectile->projectile.rotation_cosine);
				normalize3d(&projectile->object.forward);
				cross_product3d(&projectile->object.up, &projectile->object.forward, &left);
				cross_product3d(&projectile->object.forward, &left, &projectile->object.up);
				normalize3d(&projectile->object.up);
			}

			object_translate(projectile_index, &new_position, &collision.location);
			projectile->object.translational_velocity = new_velocity;

			if (time_left != 0.0f &&
				collision_count != 0 &&
				projectile->projectile.tracer_attachment_index_index != NONE &&
				projectile->object.attachment_indices[projectile->projectile.tracer_attachment_index_index] != NONE)
			{
				object_compute_node_matrices(projectile_index);
				contrail_owner_collision(projectile->object.attachment_indices[projectile->projectile.tracer_attachment_index_index], false, (1.0f - time_left) * seconds_per_tick);
			}
		}

		match_assert_valid_real_vector3d(THIS_FILE, 676, &projectile->object.translational_velocity);
		profile_exit(profile_section_projectile_inner_update);
	}

	switch (projectile->projectile.action)
	{
	case _projectile_action_detonate:
		if (projectile->projectile.arming_time_delta != 0.0f && projectile->projectile.arming_time < 1.0f)
		{
			break;
		}

		projectile_detonate(projectile_index, collision_count == 0, time_left);
	case _projectile_action_disappear:
		object_delete(projectile_index);
		break;
	}

	match_assert_valid_real_vector3d_axes2(THIS_FILE, 696, &projectile->object.forward, &projectile->object.up);
	profile_exit(profile_section_projectile_update);

	return true;
}

real projectile_get_ballistic_acceleration(projectile_definition const *projectile_definition)
{
	return -global_gravity * projectile_definition->projectile.air_gravity_scale;
}

bool projectile_aim_ballistic(real base_velocity, real gravity_scale, real_point3d const *origin, real_point3d const *target_point, real *target_velocity_min, real *target_ballistic_fraction_min, real *forced_velocity, bool lob, real_vector3d *result_aim_vector, real *result_velocity, real *result_ticks, real *result_distance, real *result_vertical_velocity, real *result_horizontal_velocity)
{
	real calculated_velocity = base_velocity;
	real calculated_ticks;
	real calculated_distance;
	real horizontal_velocity;
	real vertical_velocity;
	real_vector3d aim_vector;
	real_vector3d target_vector;
	real vertical_distance;
	real horizontal_distance_squared;
	real horizontal_distance;
	real gravity;
	bool aiming_successful = true;

	vector_from_points3d(origin, target_point, &target_vector);
	vertical_distance = target_vector.k;
	horizontal_distance_squared = magnitude_squared2d((real_vector2d const *)&target_vector);
	horizontal_distance = square_root(horizontal_distance_squared);
	gravity = MAX(0.0f, global_gravity * gravity_scale);

	{
		real a = gravity * gravity / 4.0f;
		real c = vertical_distance * vertical_distance + horizontal_distance_squared;
		real t_max;
		real v_min;
		bool found_solution = false;

		match_assert(THIS_FILE, 768, 4.0f * a * c > 0.0f);

		{
			real b_max = -square_root(4.0f * a * c);
			real t_squared_max = -b_max / (2.0f * a);
			real v_squared_min;

			match_assert(THIS_FILE, 772, t_squared_max >= 0.0f);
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

				PIN(t_desired, 0.001f, t_max);
				t_desired_sq = t_desired * t_desired;
				b_desired = -(a * t_desired_sq + c / t_desired_sq);
				v_desired_sq = gravity * vertical_distance - b_desired;
				match_assert(THIS_FILE, 814, v_desired_sq > 0.0f);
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
					calculated_ticks = square_root(t_squared);
					found_solution = true;
				}
			}
		}

		if (!found_solution)
		{
			aiming_successful = false;
			calculated_ticks = t_max;
			calculated_velocity = v_min;
		}
	}

	aim_vector.i = target_vector.i / calculated_ticks;
	aim_vector.j = target_vector.j / calculated_ticks;
	aim_vector.k = vertical_distance / calculated_ticks + 0.5f * gravity * calculated_ticks;

	horizontal_velocity = magnitude2d((real_vector2d const *)&aim_vector);
	vertical_velocity = aim_vector.k;
	calculated_distance = calculated_ticks * calculated_velocity;

	if (normalize3d(&aim_vector) == 0.0f)
	{
		aiming_successful = false;
		aim_vector = target_vector;
		if (normalize3d(&aim_vector) == 0.0f)
		{
			aim_vector = *global_up3d;
		}
	}

	match_assert(THIS_FILE, 875, result_aim_vector);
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

	if (result_ticks)
	{
		*result_ticks = calculated_ticks;
	}

	return aiming_successful;
}

bool projectile_aim_linear(real base_velocity, real_point3d const *origin, real_point3d const *target_point, real_vector3d *result_aim_vector, real *result_velocity, real *result_ticks, real *result_distance)
{
	real_vector3d aim_vector;
	real calculated_distance;
	real calculated_ticks;
	real calculated_velocity = base_velocity;

	vector_from_points3d(origin, target_point, &aim_vector);
	calculated_distance = normalize3d(&aim_vector);

	if (calculated_velocity > 0.0f)
	{
		calculated_ticks = calculated_distance / calculated_velocity;
	}
	else
	{
		calculated_ticks = 0.0f;
	}

	match_assert(THIS_FILE, 929, result_aim_vector);
	*result_aim_vector = aim_vector;

	if (result_distance)
	{
		*result_distance = calculated_distance;
	}

	if (result_velocity)
	{
		*result_velocity = calculated_velocity;
	}

	if (result_ticks)
	{
		*result_ticks = calculated_ticks;
	}

	return true;
}

bool projectile_aim(projectile_definition const *projectile_definition, real_point3d const *origin, real_point3d const *target_point, real *override_velocity_max, real *target_velocity_min, real *target_ballistic_fraction_min, real *forced_velocity, bool lob, real_vector3d *result_aim_vector, real *result_velocity, real *result_ticks, real *result_distance, bool *result_linear)
{
	bool aiming_successful;
	real base_velocity;

	if (!override_velocity_max)
	{
		base_velocity = projectile_definition->projectile.initial_velocity;
	}
	else
	{
		base_velocity = *override_velocity_max;
	}

	if (TEST_FLAG(projectile_definition->projectile.flags, _projectile_aim_ballistic_bit) && projectile_definition->projectile.air_gravity_scale > 0.0f)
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
			result_ticks,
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
		aiming_successful = projectile_aim_linear(base_velocity, origin, target_point, result_aim_vector, result_velocity, result_ticks, result_distance);

		if (result_linear)
		{
			*result_linear = true;
		}
	}

	return aiming_successful;
}

real projectile_estimate_time_to_target(projectile_definition const *projectile_definition, real target_distance)
{
	real time = 0.0f;

	if (projectile_definition->projectile.initial_velocity > 0.0f)
	{
		time = target_distance / projectile_definition->projectile.initial_velocity;
	}

	return time;
}

void projectile_accelerate(long projectile_index, real_vector3d const *acceleration)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	match_assert_valid_real_vector3d(THIS_FILE, 1012, acceleration);

	if (projectile->object.parent_object_index == NONE)
	{
		match_assert_valid_real_vector3d(THIS_FILE, 1016, &projectile->object.translational_velocity);
		add_vectors3d(&projectile->object.translational_velocity, acceleration, &projectile->object.translational_velocity);

		{
			real_vector3d random_angular_velocity;

			_random_direction3d(get_global_random_seed_address(), THIS_FILE, 1025, &random_angular_velocity);
			scale_vector3d(&random_angular_velocity, _real_random(get_global_random_seed_address(), THIS_FILE, 1026) * (_pi / 2) * magnitude3d(acceleration), &random_angular_velocity);
			add_vectors3d(&projectile->object.angular_velocity, &random_angular_velocity, &projectile->object.angular_velocity);
		}

		projectile_adjust_for_angular_velocity_change(projectile_index);
		SET_FLAG(projectile->object.flags, _object_at_rest_bit, false);
		match_assert_valid_real_vector3d(THIS_FILE, 1034, &projectile->object.translational_velocity);
	}
}

bool dangerous_projectiles_near_player(void)
{
	c_object_iterator<projectile_datum> iterator;

	iterator.begin(_object_mask_projectile, 0);

	if (iterator.next())
	{
		return true;
	}

	return false;
}

void projectile_handle_deleted_object(long projectile_index, long deleted_object_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	if (projectile->projectile.target_object_index == deleted_object_index)
	{
		projectile->projectile.target_object_index = NONE;
	}
}

static void projectile_set_action(long projectile_index, short action)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	if (action > projectile->projectile.action)
	{
		projectile->projectile.action = action;
	}
}

static void projectile_collision(long projectile_index, collision_result *collision, real_point3d *new_position, real_vector3d *new_velocity, real time_left)
{
	static profile_section profile_section_projectile_collision = { "projectile_collision", NONE, true };

	profile_enter(profile_section_projectile_collision);

	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);
	projectile_material_response_definition const *material_response_definition;
	short material_type = global_material_index_get_old_material_type(collision->global_material_index);
	real material_effect_scale = 1.0f;
	real material_effect_error = 0.0f;
	real damage_scale;
	real_vector3d original_direction = *new_velocity;
	real speed = normalize3d(&original_direction);
	long effect_index;
	real velocity_into_surface;
	real angle_of_incidence;
	short response;

	if (speed == 0.0f)
	{
		original_direction = *global_up3d;
	}

	if (TEST_FLAG(projectile_definition->projectile.flags, _projectile_damage_scales_based_on_distance_bit))
	{
		real odometer = projectile->projectile.odometer + distance3d(&projectile->object.position, &collision->point);

		damage_scale = 1.0f - odometer / projectile->projectile.maximum_damage_distance;
		damage_scale = PIN(damage_scale, 0.0f, 1.0f);
	}
	else
	{
		damage_scale = 1.0f;
	}

	if (collision->type == _collision_result_object && projectile_definition->projectile.impact_damage.index != NONE)
	{
		damage_data damage_data;

		match_assert(THIS_FILE, 1160, collision->object_index!=NONE);
		damage_data_new(&damage_data, projectile_definition->projectile.impact_damage.index);
		SET_FLAG(damage_data.flags, _damage_from_weapon_bit, true);
		damage_data.scale = damage_scale;
		damage_data.owner_player_index = projectile->object.owner_player_index;
		damage_data.owner_object_index = projectile->object.owner_object_index;
		damage_data.owner_team_index = projectile->object.owner_team_index;
		damage_data.epicenter = collision->point;
		damage_data.origin = damage_data.epicenter;
		damage_data.direction = *new_velocity;
		normalize3d(&damage_data.direction);
		object_cause_damage(&damage_data, collision->object_index, collision->node_index, collision->region_index, collision->material_index, &collision->plane.n);

		if (global_get_material(damage_data.global_material_index))
		{
			material_type = global_material_index_get_old_material_type(damage_data.global_material_index);
		}

		material_effect_error = damage_data.material_effect_scale;
	}

	projectile->projectile.hit_material_type = material_type;

	material_response_definition = material_type >= 0 && material_type < projectile_definition->projectile.material_responses.count ?
		TAG_BLOCK_GET_ELEMENT(&projectile_definition->projectile.material_responses, material_type, projectile_material_response_definition) :
			&default_projectile_material_response;

	velocity_into_surface = -dot_product3d(&collision->plane.n, new_velocity) + _real_random_range(get_global_random_seed_address(), THIS_FILE, 1189, -material_response_definition->velocity_noise, 0.0f);
	angle_of_incidence = angle_between_vectors3d(new_velocity, &collision->plane.n) - _pi / 2 + _real_random_range(get_global_random_seed_address(), THIS_FILE, 1190, -material_response_definition->angle_noise, material_response_definition->angle_noise);

	if (material_response_definition->possible_response != _projectile_response_disappear &&
		(material_response_definition->possible_response_maximum_angle == 0.0f || (angle_of_incidence >= material_response_definition->possible_response_minimum_angle && angle_of_incidence <= material_response_definition->possible_response_maximum_angle)) &&
		(material_response_definition->possible_response_maximum_velocity == 0.0f || (velocity_into_surface >= material_response_definition->possible_response_minimum_velocity && velocity_into_surface <= material_response_definition->possible_response_maximum_velocity)) &&
		(!TEST_FLAG(material_response_definition->possible_response_flags, _projectile_possible_response_only_against_units_bit) ||
		(collision->type == _collision_result_object && object_try_and_get_and_verify_type(collision->object_index, _object_mask_unit))) &&
		_real_random(get_global_random_seed_address(), THIS_FILE, 1197) >= material_response_definition->possible_response_skip_fraction)
	{
		response = material_response_definition->possible_response;
		effect_index = material_response_definition->possible_response_effect.index;
	}
	else
	{
		response = material_response_definition->default_response;
		effect_index = material_response_definition->default_effect.index;
	}

	if (collision->type == _collision_result_structure && TEST_FLAG(collision->flags, _collision_surface_breakable_bit))
	{
		damage_data damage_data;

		damage_data_new(&damage_data, projectile_definition->projectile.impact_damage.index);
		SET_FLAG(damage_data.flags, _damage_from_weapon_bit, true);
		damage_data.epicenter = collision->point;
		damage_data.origin = damage_data.epicenter;
		damage_data.direction = *new_velocity;
		normalize3d(&damage_data.direction);
		damage_data.global_material_index = collision->global_material_index;

		damage_data.material_response = global_material_index_get_old_material_type(collision->global_material_index) >= 0 && global_material_index_get_old_material_type(collision->global_material_index) < projectile_definition->projectile.material_responses.count ?
			TAG_BLOCK_GET_ELEMENT(&projectile_definition->projectile.material_responses, global_material_index_get_old_material_type(collision->global_material_index), projectile_material_response_definition) :
				&default_projectile_material_response;

		damage_data.location = collision->location;
		breakable_surface_damage(collision->breakable_surface_index, &damage_data, collision->surface_index);
	}

	*new_position = collision->point;

	if (response == _projectile_response_penetrate)
	{
		if (collision->type == _collision_result_media)
		{
			SET_FLAG(projectile->object.flags, _object_wholly_under_media_bit, !TEST_FLAG(projectile->object.flags, _object_wholly_under_media_bit));
			projectile_calculate_deceleration(projectile_index);
			point_from_line3d(new_position, &collision->plane.n, -0.001f, new_position);
		}
		else if (collision->type == _collision_result_object)
		{
			scale_vector3d(new_velocity, 1.0f - material_response_definition->penetration_initial_friction, new_velocity);
			projectile->projectile.ignore_object_index = collision->object_index;
		}
		else if (projectile_definition->projectile.detonation_maximum_time != 0.0f)
		{
			SET_FLAG(projectile->projectile.flags, _projectile_collided_once_bit, true);
			SET_FLAG(projectile->projectile.flags, _projectile_stopped_after_collision_bit, true);
			response = _projectile_response_attach;
		}
		else
		{
			response = _projectile_response_detonate;
		}
	}

	if (response == _projectile_response_reflect)
	{
		real_vector3d perpendicular_velocity;
		real_vector3d parallel_velocity;

		component_vectors_from_direction3d(new_velocity, &collision->plane.n, &parallel_velocity, &perpendicular_velocity);
		new_velocity->i = -parallel_velocity.i * (1.0f - material_response_definition->reflection_parallel_friction) + (1.0f - material_response_definition->reflection_perpendicular_friction) * perpendicular_velocity.i;
		new_velocity->j = -parallel_velocity.j * (1.0f - material_response_definition->reflection_parallel_friction) + (1.0f - material_response_definition->reflection_perpendicular_friction) * perpendicular_velocity.j;
		new_velocity->k = -parallel_velocity.k * (1.0f - material_response_definition->reflection_parallel_friction) + (1.0f - material_response_definition->reflection_perpendicular_friction) * perpendicular_velocity.k;
	}
	else if (response != _projectile_response_penetrate)
	{
		*new_velocity = *global_zero_vector3d;
	}

	if (material_response_definition->angle_noise != 0.0f)
	{
		_random_vector_in_cone3d(get_global_random_seed_address(), THIS_FILE, 1328, new_velocity, 0.0f, material_response_definition->angle_noise, new_velocity);
	}

	if (material_response_definition->velocity_noise != 0.0f)
	{
		real new_velocity_speed;

		if ((new_velocity_speed = normalize3d(new_velocity)) != 0.0f)
		{
			scale_vector3d(
				new_velocity,
				_real_random_range(get_global_random_seed_address(), THIS_FILE, 1333, -material_response_definition->velocity_noise, material_response_definition->velocity_noise) + new_velocity_speed,
				new_velocity);
		}
	}

	{
		real velocity_squared = magnitude_squared3d(new_velocity);

		if (response != _projectile_response_attach &&
			magnitude_squared3d(new_velocity) < projectile_definition->projectile.detonation_minimum_velocity * projectile_definition->projectile.detonation_minimum_velocity)
		{
			projectile_set_action(projectile_index, _projectile_action_detonate);
		}

		if (velocity_squared < _real_epsilon)
		{
			SET_FLAG(projectile->projectile.flags, _projectile_stopped_after_collision_bit, true);

			if (collision->plane.n.k > 0.3f)
			{
				SET_FLAG(projectile->object.flags, _object_at_rest_bit, true);

				if (projectile_definition->projectile.detonation_maximum_time == 0.0f)
				{
					projectile_set_action(projectile_index, _projectile_action_detonate);
				}
			}
		}
	}

	switch (material_response_definition->scale_effects_by)
	{
	case _projectile_material_response_scale_effects_by_angle:
		material_effect_scale = angle_of_incidence * (1.0f / (_pi / 2));
		break;
	case _projectile_material_response_scale_effects_by_damage:
		material_effect_scale = damage_scale;
		break;
	}

	material_effect_scale = PIN(material_effect_scale, 0.0f, 1.0f);
	material_effect_error = PIN(material_effect_error, 0.0f, 1.0f);

	{
		real_vector3d effect_vectors[NUMBER_OF_EFFECT_MARKERS];
		real_point3d effect_points[NUMBER_OF_EFFECT_MARKERS];
		short marker_index;

		effect_vectors[_effect_vector_negative_incident] = original_direction;
		scale_vector3d(&original_direction, -1.0f, &effect_vectors[_effect_vector_incident]);
		effect_vectors[_effect_vector_gravity] = *global_down3d;
		effect_vectors[_effect_vector_up] = *global_up3d;
		effect_vectors[_effect_vector_normal] = collision->plane.n;
		reflect_vector3d(&original_direction, &collision->plane.n, &effect_vectors[_effect_vector_reflected]);

		for (marker_index = 0; marker_index < NUMBER_OF_EFFECT_MARKERS; marker_index++)
		{
			effect_points[marker_index] = collision->point;
		}

		if (velocity_into_surface > SECONDS_PER_TICK / 4.0f)
		{
			projectile_effect_new(projectile_index, effect_index, collision, effect_points, effect_vectors, material_effect_scale, material_effect_error);
		}

		if (!TEST_FLAG(projectile->projectile.flags, _projectile_counting_down_bit) &&
			(TEST_FLAG(projectile->projectile.flags, _projectile_stopped_after_collision_bit) || response == _projectile_response_attach))
		{
			projectile_effect_new(
				projectile_index,
				projectile_definition->projectile.detonation_timer_started.index,
				collision,
				effect_points,
				effect_vectors,
				material_effect_scale,
				material_effect_error);
		}
	}

	switch (response)
	{
	case _projectile_response_disappear:
		projectile_set_action(projectile_index, _projectile_action_disappear);
		break;
	case _projectile_response_detonate:
		projectile_set_action(projectile_index, _projectile_action_detonate);
		break;
	case _projectile_response_attach:
		if (collision->type == _collision_result_object && TEST_FLAG(projectile_definition->projectile.flags, _projectile_super_combining_explosion_bit))
		{
			object_datum *collision_object = object_get(collision->object_index);
			long child_projectile_index = collision_object->object.first_child_object_index;
			short child_projectile_count = 0;

			while (child_projectile_index != NONE)
			{
				object_datum *child_object = object_get(child_projectile_index);

				if (child_object->definition_index == projectile->definition_index &&
					!TEST_FLAG(projectile_get(child_projectile_index)->projectile.flags, _projectile_already_super_exploded_bit))
				{
					projectile_datum *child_projectile = projectile_get(child_projectile_index);

					child_projectile->projectile.arming_time = 0.0f;
					child_projectile->projectile.detonation_timer = 0.0f;
					child_projectile_count += 1;
				}

				if (child_projectile_count >= SUPER_DETONATION_PROJECTILE_COUNT)
				{
					SET_FLAG(projectile->projectile.flags, _projectile_will_super_explode_bit, true);
					break;
				}

				child_projectile_index = child_object->object.next_object_index;
			}
		}

		projectile->object.translational_velocity = *global_zero_vector3d;
		projectile->object.angular_velocity = *global_zero_vector3d;
		SET_FLAG(projectile->projectile.flags, _projectile_attached_bit, true);
		SET_FLAG(projectile->object.flags, _object_at_rest_bit, true);
		object_translate(projectile_index, new_position, &collision->location);

		if (collision->type == _collision_result_object)
		{
			object_attach_to_node(collision->object_index, projectile_index, collision->node_index);
		}

		if (TEST_FLAG(projectile_definition->projectile.flags, _projectile_detonation_max_time_if_attached_bit))
		{
			real detonation_time_in_ticks = projectile_definition->projectile.detonation_maximum_time * TICKS_PER_SECOND;

			if (detonation_time_in_ticks >= 1.0f)
			{
				projectile->projectile.detonation_timer_delta = 1.0f / detonation_time_in_ticks;
			}
		}

		break;
	case _projectile_response_reflect:
	case _projectile_response_penetrate:
		break;
	default:
		match_halt(THIS_FILE, 1506);
	}

	profile_exit(profile_section_projectile_collision);
}

static void projectile_effect_new(long projectile_index, long definition_index, collision_result *collision, real_point3d *points, real_vector3d *vectors, real scale_a, real scale_b)
{
	if (collision->type == _collision_result_object)
	{
		effect_new_attached_from_markers(
			definition_index,
			projectile_index,
			collision->object_index,
			collision->node_index,
			NUMBER_OF_EFFECT_MARKERS,
			global_effect_marker_names,
			points,
			vectors,
			scale_a,
			scale_b,
			NULL,
			NULL);
	}
	else
	{
		effect_new_unattached_from_markers(
			definition_index,
			projectile_index,
			NULL,
			NUMBER_OF_EFFECT_MARKERS,
			global_effect_marker_names,
			points,
			vectors,
			scale_a,
			scale_b,
			NULL,
			NULL,
			true);
	}
}

static void projectile_adjust_for_angular_velocity_change(long object_index)
{
	projectile_datum *projectile = projectile_get(object_index);
	real angular_velocity_magnitude = magnitude3d(&projectile->object.angular_velocity);

	if (angular_velocity_magnitude != 0.0f)
	{
		SET_FLAG(projectile->projectile.flags, _projectile_has_nonzero_angular_velocity_bit, true);
		scale_vector3d(&projectile->object.angular_velocity, 1.0f / angular_velocity_magnitude, &projectile->projectile.rotation_axis);
		projectile->projectile.rotation_sine = sine(angular_velocity_magnitude);
		projectile->projectile.rotation_cosine = cosine(angular_velocity_magnitude);
	}
	else
	{
		SET_FLAG(projectile->projectile.flags, _projectile_has_nonzero_angular_velocity_bit, false);
		projectile->projectile.rotation_sine = 0.0f;
		projectile->projectile.rotation_cosine = 1.0f;
	}
}

void projectile_export_function_values(long projectile_index)
{
	short function_index;
	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);

	for (function_index = 0; function_index < NUMBER_OF_INCOMING_OBJECT_FUNCTIONS; function_index++)
	{
		if (projectile_definition->projectile.function_modes[function_index] != _projectile_function_none)
		{
			real value;

			switch (projectile_definition->projectile.function_modes[function_index])
			{
			case _projectile_function_time_remaining:
				value = projectile->projectile.detonation_timer;
				break;
			case _projectile_function_range_remaining:
				value = (projectile_definition->projectile.detonation_maximum_range != 0.0f) ? projectile->projectile.odometer / projectile_definition->projectile.detonation_maximum_range : 0.0f;
				break;
			case _projectile_function_tracer:
				value = TEST_FLAG(projectile->projectile.flags, _projectile_tracer_bit) ? 1.0f : 0.0f;
				break;
			default:
				match_halt(THIS_FILE, 1592);
			}

			projectile->object.incoming_function_values[function_index] = value;
		}
	}
}

static void projectile_calculate_deceleration(long projectile_index)
{
	real minimum_distance;
	real maximum_distance;
	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);

	if (TEST_FLAG(projectile->object.flags, _object_wholly_under_media_bit))
	{
		minimum_distance = projectile_definition->projectile.water_minimum_damage_distance;
		maximum_distance = projectile_definition->projectile.water_maximum_damage_distance;
	}
	else
	{
		minimum_distance = projectile_definition->projectile.air_minimum_damage_distance;
		maximum_distance = projectile_definition->projectile.air_maximum_damage_distance;
	}

	projectile->projectile.deceleration = projectile_calculate_deceleration_from_distances(projectile_definition, minimum_distance, maximum_distance);
	projectile->projectile.maximum_damage_distance = maximum_distance;

	if (minimum_distance > 0.0f)
	{
		projectile->projectile.deceleration_timer_delta = minimum_distance / projectile_definition->projectile.initial_velocity;
	}
	else
	{
		projectile->projectile.deceleration_timer = 1.0f;
		projectile->projectile.deceleration_timer_delta = 0.0f;
	}
}

static real projectile_calculate_deceleration_from_distances(projectile_definition *projectile_definition, real minimum_distance, real maximum_distance)
{
	real distance_delta = maximum_distance - minimum_distance;
	real deceleration = 0.0f;

	if (projectile_definition->projectile.initial_velocity != projectile_definition->projectile.final_velocity && distance_delta != 0.0f)
	{
		deceleration = (projectile_definition->projectile.initial_velocity * projectile_definition->projectile.initial_velocity -
			projectile_definition->projectile.final_velocity * projectile_definition->projectile.final_velocity) / (2.0f * distance_delta);
	}

	return deceleration;
}

static bool projectile_collision_test_line(long projectile_index, real_point3d const *new_position, collision_result *collision_result)
{
	static profile_section profile_section_projectile_collision_test_line = { "projectile_collision_test_line", NONE, true };

	bool collided = false;

	profile_enter(profile_section_projectile_collision_test_line);

	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);

	if (collision_test_line(
		_collision_test_for_projectiles_flags,
		&projectile->object.position,
		new_position,
		projectile->projectile.ignore_object_index,
		collision_result))
	{
		collided = true;
	}
	else if (projectile_definition->projectile.collision_radius < _real_epsilon)
	{
		collided = false;
	}
	else
	{
		real_vector3d velocity;
		real_vector3d left;
		real_point3d p0_left;
		real_point3d p1_left;
		real_point3d p0_right;
		real_point3d p1_right;

		vector_from_points3d(&projectile->object.position, new_position, &velocity);

		if (normalize3d(cross_product3d(global_up3d, &velocity, &left)) == 0.0f)
		{
			left = *global_left3d;
		}

		point_from_line3d(&projectile->object.position, &left, (projectile_definition->projectile.collision_radius), &p0_left);
		point_from_line3d(new_position, &left, (projectile_definition->projectile.collision_radius), &p1_left);
		point_from_line3d(&projectile->object.position, &left, -projectile_definition->projectile.collision_radius, &p0_right);
		point_from_line3d(new_position, &left, -projectile_definition->projectile.collision_radius, &p1_right);

		if (collision_test_line(_collision_test_for_projectiles_fat_flags, &p0_left, &p1_left, projectile->projectile.ignore_object_index, collision_result) ||
			collision_test_line(_collision_test_for_projectiles_fat_flags, &p0_right, &p1_right, projectile->projectile.ignore_object_index, collision_result))
		{
			collided = true;
		}
		else
		{
			collided = false;
		}
	}

	profile_exit(profile_section_projectile_collision_test_line);

	return collided;
}

static void projectile_detonate(long projectile_index, bool first_collision, real time_left)
{
	real_point3d effect_points[3];
	real_vector3d effect_vectors[3];
	real_vector3d up;
	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);
	string_id effect_marker_names[3] = { _string_id_empty_string, _string_id_gravity, _string_id_up };
	long detonation_effect_index = projectile_definition->projectile.detonation_effect.index;

	if (TEST_FLAG(projectile_definition->projectile.flags, _projectile_super_combining_explosion_bit) &&
		!TEST_FLAG(projectile->projectile.flags, _projectile_already_super_exploded_bit) &&
		projectile->object.parent_object_index != NONE)
	{
		object_datum *parent_object = object_get(projectile->object.parent_object_index);
		short child_projectile_count = 0;
		long child_projectile_index = parent_object->object.first_child_object_index;

		while (child_projectile_index != NONE)
		{
			object_datum *child_object = object_get(child_projectile_index);

			if (child_object->definition_index == projectile->definition_index &&
				!TEST_FLAG(projectile_get(child_projectile_index)->projectile.flags, _projectile_already_super_exploded_bit))
			{
				child_projectile_count += 1;
			}

			child_projectile_index = child_object->object.next_object_index;
		}

		if (parent_object->object.type == _object_type_biped &&
			child_projectile_count > SUPER_DETONATION_PROJECTILE_COUNT &&
			(biped_get(projectile->object.parent_object_index)->unit.player_index == NONE || !game_is_campaign()))
		{
			long child_projectile_index = parent_object->object.first_child_object_index;

			while (child_projectile_index != NONE)
			{
				object_datum *child_object = object_get(child_projectile_index);

				if (child_object->definition_index == projectile->definition_index &&
					!TEST_FLAG(projectile_get(child_projectile_index)->projectile.flags, _projectile_already_super_exploded_bit))
				{
					projectile_datum *child_projectile = projectile_get(child_projectile_index);

					if (child_projectile_count <= SUPER_DETONATION_PROJECTILE_COUNT)
					{
						SET_FLAG(child_projectile->projectile.flags, _projectile_already_super_exploded_bit, true);
						child_projectile->projectile.detonation_timer *= _real_random(get_global_random_seed_address(), THIS_FILE, 1775);
						child_projectile->projectile.arming_time *= _real_random(get_global_random_seed_address(), THIS_FILE, 1776);
					}
					else
					{
						child_projectile->projectile.detonation_timer = 0.0f;
						child_projectile->projectile.arming_time = 0.0f;
					}

					child_projectile_count -= 1;
				}

				child_projectile_index = child_object->object.next_object_index;
			}

			detonation_effect_index = projectile_definition->projectile.super_detonation_effect.index;

			{
				real_point3d parents_feet;
				real_point3d known_good_point;

				object_get_origin(projectile->object.parent_object_index, &parents_feet);
				object_detach(projectile_index);
				known_good_point = projectile->object.position;
				object_translate(projectile_index, &parents_feet, NULL);
				object_force_inside_bsp(projectile_index, &known_good_point);
				object_compute_node_matrices_recursive(projectile_index);
			}
		}
	}

	if (first_collision &&
		projectile->projectile.tracer_attachment_index_index != NONE &&
		projectile->object.attachment_indices[projectile->projectile.tracer_attachment_index_index] != NONE)
	{
		object_compute_node_matrices(projectile_index);
		contrail_owner_collision(projectile->object.attachment_indices[projectile->projectile.tracer_attachment_index_index], false, (1.0f - time_left) * seconds_per_tick);
	}

	object_get_origin(projectile_index, effect_points);
	object_get_orientation(projectile_index, effect_vectors, &up);
	effect_points[1] = effect_points[0];
	effect_vectors[1] = *global_down3d;
	effect_points[2] = effect_points[0];
	effect_vectors[2] = *global_up3d;
	effect_new_unattached_from_markers(
		detonation_effect_index,
		projectile->object.owner_object_index,
		NULL,
		NUMBEROF(effect_marker_names),
		effect_marker_names,
		effect_points,
		effect_vectors,
		0.0f,
		0.0f,
		NULL,
		NULL,
		true);

	if (projectile->object.parent_object_index != NONE && projectile_definition->projectile.detonation_damage.index != NONE)
	{
		damage_data damage_data;

		damage_data_new(&damage_data, projectile_definition->projectile.detonation_damage.index);
		SET_FLAG(damage_data.flags, _damage_from_weapon_bit, true);
		object_get_orientation(projectile_index, &damage_data.direction, NULL);
		object_get_origin(projectile_index, &damage_data.origin);
		damage_data.epicenter = damage_data.origin;
		damage_data.owner_object_index = projectile->object.owner_object_index;
		damage_data.owner_player_index = projectile->object.owner_player_index;
		damage_data.owner_team_index = projectile->object.owner_team_index;
		object_cause_damage_simple(&damage_data, projectile->object.parent_object_index);
	}

	if (projectile->projectile.hit_material_type != NONE)
	{
		projectile_material_response_definition *material_response;

		material_response = projectile->projectile.hit_material_type >= 0 && projectile->projectile.hit_material_type < projectile_definition->projectile.material_responses.count ?
			TAG_BLOCK_GET_ELEMENT(&projectile_definition->projectile.material_responses, projectile->projectile.hit_material_type, projectile_material_response_definition) :
				&default_projectile_material_response;

		effect_new_unattached_from_markers(
			material_response->detonation_effect.index,
			projectile->object.owner_object_index,
			NULL,
			2,
			effect_marker_names,
			effect_points,
			effect_vectors,
			0.0f,
			0.0f,
			NULL,
			NULL,
			true);
	}

	ai_handle_spatial_effect(projectile_index, effect_points, _ai_spatial_effect_weapon_detonation, projectile_definition->projectile.detonation_noise, 1);
}

bool projectile_handle_parent_destroyed(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	match_assert(THIS_FILE, 1871, projectile->object.parent_object_index != NONE);
	projectile->projectile.arming_time = 1.0f;
	projectile->projectile.detonation_timer = 1.0f;
	SET_FLAG(projectile->projectile.flags, _projectile_attached_bit, false);
	object_detach(projectile_index);

	return true;
}
