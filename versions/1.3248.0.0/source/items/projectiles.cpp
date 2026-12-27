#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\items\\projectiles.cpp"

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

static void projectile_set_action(long projectile_index, short action);
void projectile_adjust_for_angular_velocity_change(long object_index);
void projectile_calculate_maximum_damage_distance(long projectile_index);
long projectile_get_tracer_contrail_index(long projectile_index);
void projectile_get_effects(real_point3d const *origin, projectile_definition *projectile_definition, e_effect_type effect_type, c_global_material_type material_type, long *base_effect_index, long *sweetener_effect_index, long *secondary_effect_index, long *base_sound_index, long *sweetener_sound_index, long *secondary_sound_index);
real projectile_definition_get_velocity_multiplier(long projectile_definition_index, long player_index);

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

bool projectile_targeting_data_valid(s_projectile_targeting_data const *targeting_data)
{
	return targeting_data->object_index != NONE && object_try_and_get_and_verify_type(targeting_data->object_index, _object_mask_all) != NULL;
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

real projectile_get_ballistic_acceleration(long projectile_definition_index)
{
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	match_assert(THIS_FILE, 1150, projectile_definition);

	return -global_gravity_get() * projectile_definition->projectile.air_gravity_scale;
}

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

			match_assert(THIS_FILE, 1216, 4.0f * a * c >= 0.0f);

			{
				real b_max = -square_root(4.0f * a * c);
				real t_squared_max = -b_max / (2.0f * a);
				real v_squared_min;

				match_assert(THIS_FILE, 1220, t_squared_max >= 0.0f);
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
					match_assert(THIS_FILE, 1267, v_desired_sq > 0.0f);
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

		match_assert(THIS_FILE, 1303, calculated_time>0.0f);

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

		match_assert(THIS_FILE, 1323, result_aim_vector);
		match_assert_valid_real_normal3d(THIS_FILE, 1324, &aim_vector);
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

	match_assert(THIS_FILE, 1389, result_aim_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 1390, &aim_vector);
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
	match_assert(THIS_FILE, 1424, projectile_definition);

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
		match_assert_valid_real_normal3d(THIS_FILE, 1456, result_aim_vector);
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

void projectile_adjust_for_angular_velocity_change(long object_index)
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

void projectile_calculate_maximum_damage_distance(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);
	match_assert(THIS_FILE, 2327, projectile_definition);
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

void projectile_detonation_effect(long projectile_definition_index, real_point3d const *projectile_origin, real_vector3d const *projectile_forward, s_damage_owner const *damage_owner, bool super_detonation, bool airborne)
{
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	match_assert(THIS_FILE, 2752, projectile_definition);
	long detonation_effect_index;
	s_effect_vector effect_vectors[4];

	match_assert(THIS_FILE, 2756, projectile_origin);
	match_assert(THIS_FILE, 2757, projectile_forward);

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

	match_assert(THIS_FILE, 2788, projectile_origin);
	match_assert(THIS_FILE, 2789, projectile_forward);
	match_assert(THIS_FILE, 2790, projectile_definition_index != NONE);

	projectile_definition = projectile_definition_get(projectile_definition_index);
	match_assert(THIS_FILE, 2793, projectile_definition);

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

			match_assert(THIS_FILE, 2841, projectile_origin);
			match_assert(THIS_FILE, 2842, projectile_forward);
			match_assert(THIS_FILE, 2843, hit_normal);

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

	match_assert(THIS_FILE, 2895, impact_direction_normal);
	match_assert(THIS_FILE, 2896, collision_point);
	match_assert(THIS_FILE, 2897, collision_plane_normal);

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

	match_assert(THIS_FILE, 2990, projectile->object.parent_object_index != NONE);

	projectile->projectile.arming_time = 1.0f;
	projectile->projectile.detonation_timer = 1.0f;
	projectile->projectile.flags.set(_projectile_attached_bit, false);
	object_detach(projectile_index);

	return true;
}

long projectile_get_tracer_contrail_index(long projectile_index)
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

void projectile_get_effects(real_point3d const *origin, projectile_definition *projectile_definition, e_effect_type effect_type, c_global_material_type material_type, long *base_effect_index, long *sweetener_effect_index, long *secondary_effect_index, long *base_sound_index, long *sweetener_sound_index, long *secondary_sound_index)
{
	match_assert(THIS_FILE, 3202, projectile_definition);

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

real projectile_definition_get_velocity_multiplier(long projectile_definition_index, long player_index)
{
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	match_assert(THIS_FILE, 3304, projectile_definition);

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
