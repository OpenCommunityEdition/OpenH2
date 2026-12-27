/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "game/aim_assist.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "render/old_render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/unit_definitions.h"
#include "units/units.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\game\\aim_assist.cpp"

#define DEGREES_TO_RADIANS(degrees) ((degrees) * 0.017453292f)

enum
{
	k_maximum_target_count = 64,
	MAXIMUM_TARGETED_PLAYER_CANDIDATES = 32
};

/* ---------- types */

struct aim_assist_target
{
	long object_index;
	real_point3d position;
	real_vector3d vector;
	real_vector3d direction;
	real distance;
	real angle;
	real autoaim_level;
	real magnetism_level;
};

/* ---------- prototypes */

static bool aim_assist_compute(aim_assist_parameters const *parameters, real_point3d const *position, real_vector3d const *direction, long ignore_object_index, short ignore_team_index, aim_assist_target *target);
static bool aim_assist_clear_line_of_sight(real_point3d const *p0, real_point3d const *p1, long ignore_object_index, long target_object_index);
static bool unit_get_aim_assist_parameters(long unit_index, short zoom_level, aim_assist_parameters *parameters, s_aim_assist_behavior *throttle_parameters);
static bool pin_aiming_for_player(long player_index);
static short find_aim_assist_targets(aim_assist_parameters const *parameters, short position_cluster_index, real_point3d const *position, real_vector3d const *direction, long ignore_object_index, short ignore_team_index, short maximum_target_count, aim_assist_target *targets);
static short find_aim_assist_targets_recursive(aim_assist_parameters const *parameters, long object_index, real_point3d const *position, real_vector3d const *direction, real distance, real angle_sine, real angle_cosine, long ignore_object_index, short ignore_team_index, short maximum_target_count, aim_assist_target *targets);
static bool aim_assist_compute_target(aim_assist_parameters const *parameters, long object_index, real_point3d const *position, real_vector3d const *direction, aim_assist_target *target);
inline real compute_composite_attenuation(real angle, real maximum_angle, real distance, real maximum_distance);
inline real compute_attenuation(real variable, real maximum);
static void object_compute_autoaim_target(long object_index, real_point3d const *position, real_vector3d const *direction, real_point3d *target);
static int __cdecl compare_targets(void const *vt0, void const *vt1);
static bool find_targeted_player_callback(long object_index, void *custom_data);

/* ---------- code */

long player_aim_projectile(long player_index, real_point3d const *position, real_vector3d *direction)
{
	long target_object_index = NONE;
	player_datum *player = player_get(player_index);
	long unit_index = unit_get_aiming_unit_index(player->unit_index);
	aim_assist_parameters parameters;
	s_aim_assist_behavior unused_parameters;

	match_assert_valid_real_normal3d(THIS_FILE, 101, direction);

	collision_log_begin_user(THIS_FILE, 103, _collision_user_aim_assist);

	if (unit_get_aim_assist_parameters(unit_index, unit_get_zoom_level(unit_index), &parameters, &unused_parameters))
	{
		real_vector3d target_direction;
		real_vector3d collision_direction;
		real_point3d camera_position;
		real_vector3d camera_direction;
		real autoaim_level;

		director_camera_deterministic(player->unit_index, &camera_position, &camera_direction);
		target_direction = *direction;
		autoaim_level = 0.0f;

		{
			aim_assist_target target;

			if (aim_assist_compute(&parameters, &camera_position, &camera_direction, player->unit_index, player->team_index, &target))
			{
				vector_from_points3d(position, &target.position, &target_direction);

				if (normalize3d(&target_direction) == 0.0f)
				{
					target_direction = *direction;
				}

				autoaim_level = target.autoaim_level;
				target_object_index = target.object_index;
			}
		}

		{
			unit_datum *unit = unit_get(unit_index);
			real_vector3d camera_displacement;
			real camera_to_unit_distance;
			real_vector3d camera_offset;
			real_vector3d camera_vector;
			real_vector3d desired_direction;
			collision_result collision;

			vector_from_points3d(&unit->object.position, &camera_position, &camera_displacement);
			camera_to_unit_distance = magnitude3d(&camera_displacement);
			camera_offset = camera_direction;
			normalize3d(&camera_offset);
			scale_vector3d(&camera_offset, camera_to_unit_distance, &camera_offset);
			set_real_point3d(&camera_position, camera_position.x + camera_offset.i, camera_position.y + camera_offset.j, camera_position.z + camera_offset.k);
			scale_vector3d(&camera_direction, 128.0f, &camera_vector);
			collision_test_vector(_collision_test_for_projectiles_flags, &camera_position, &camera_vector, player->unit_index, &collision);
			vector_from_points3d(position, &collision.point, &collision_direction);

			if (normalize3d(&collision_direction) == 0.0f)
			{
				collision_direction = *direction;
			}

			fast_normals_interpolate(&collision_direction, &target_direction, autoaim_level, &desired_direction);

			if (pin_aiming_for_player(player_index))
			{
				pin_normal_to_cone3d(&desired_direction, direction, sine(parameters.deviation_angle), cosine(parameters.deviation_angle), direction);
			}
			else
			{
				*direction = desired_direction;
			}

			if (debug_objects_unit_vectors)
			{
				OLD_render_debug_vector(true, position, direction, 0.5f, global_real_argb_yellow);
				OLD_render_debug_vector(true, position, &desired_direction, 0.7f, global_real_argb_violet);
				OLD_render_debug_vector(true, position, &target_direction, 0.9f, global_real_argb_darkgreen);
				OLD_render_debug_vector(true, position, &collision_direction, 1.1f, global_real_argb_pink);
				OLD_render_debug_point(true, &collision.point, 0.5f, global_real_argb_pink);
				OLD_render_debug_point(true, &camera_position, 0.5f, global_real_argb_white);
				OLD_render_debug_vector(true, &camera_position, &camera_vector, 1.5f, global_real_argb_white);
			}
		}
	}

	collision_log_end_user(THIS_FILE, 186);

	player->aim_assist_unit_index = target_object_index;
	player->aim_assist_timestamp = game_time_get();

	return target_object_index;
}

long player_aim_assist(long user_index, real *autoaim_level, real *magnetism_level, s_aim_assist_result *result)
{
	short perspective = director_get_perspective(user_index);
	long target_object_index = NONE;

	*autoaim_level = 0.0f;
	*magnetism_level = 0.0f;
	csmemset(result, 0, sizeof(s_aim_assist_result));

	if (perspective == _director_perspective_first_person || perspective == _director_perspective_third_person)
	{
		long player_index = player_index_from_user_index(user_index);
		player_datum *player = player_get(player_index);
		long unit_index = unit_get_aiming_unit_index(player->unit_index);
		aim_assist_parameters parameters;
		s_aim_assist_behavior throttle_parameters;

		if (unit_get_aim_assist_parameters(unit_index, player_control_get_zoom_level(user_index), &parameters, &throttle_parameters))
		{
			observer_result const *camera = observer_get_camera(user_index);
			aim_assist_target target;

			if (aim_assist_compute(&parameters, &camera->position, &camera->forward, unit_index, player->team_index, &target))
			{
				real_vector3d velocity;
				real_vector3d target_velocity;
				real_vector3d target_relative;
				real_matrix4x3 camera_matrix;
				real distance;
				real throttle_magnitude;

				*autoaim_level = target.autoaim_level;
				*magnetism_level = TEST_FLAG(parameters.flags, _aim_assist_parameters_clamp_magnetism_to_max_bit) ? 1.0f : target.magnetism_level;

				matrix4x3_from_point_and_vectors(&camera_matrix, &camera->position, &camera->forward, &camera->up);
				matrix4x3_inverse_transform_vector(&camera_matrix, &target.vector, &result->throttle);
				euler_angles2d_from_vector3d(&result->target_angular_position, &result->throttle);

				throttle_magnitude = throttle_parameters.throttle_magnitude;
				distance = normalize2d((real_vector2d *)&result->throttle);

				if (distance <= throttle_parameters.throttle_minimum_distance)
				{
					throttle_magnitude = 0.0f;
				}

				scale_vector2d((real_vector2d *)&result->throttle, throttle_magnitude, (real_vector2d *)&result->throttle);
				result->throttle_maximum_adjustment_angle = throttle_parameters.throttle_maximum_adjustment_angle;

				object_get_velocities(player->unit_index, &velocity, NULL);
				object_get_velocities(target.object_index, &target_velocity, NULL);
				subtract_vectors3d(&target_velocity, &velocity, &target_relative);

				{
					real_vector3d const *p = &target.vector;
					real_vector3d const *v = &target_relative;
					real rr = p->i * p->i + p->j * p->j;
					real r = square_root(rr);

					result->target_angular_velocity.yaw = (p->i * v->j - p->j * v->i) / rr;
					result->target_angular_velocity.pitch = (r * v->k - p->k / r * (p->i * v->i + p->j * v->j)) / (p->k * p->k + rr);
				}

				if (TEST_FLAG(parameters.flags, _aim_assist_parameters_turn_to_target_bit))
				{
					result->turn_fraction = throttle_parameters.turn_fraction;
				}
				else
				{
					result->turn_fraction = 0.0f;
				}

				result->flags = throttle_parameters.flags;
				target_object_index = target.object_index;
			}
		}
	}

	return target_object_index;
}

long player_aim_assist_find_targeted_player(long user_index)
{
	long player_index = player_index_from_user_index(user_index);
	player_datum *player = player_get(player_index);
	long best_player_index = NONE;

	if (player->unit_index != NONE)
	{
		real_point3d camera_position;
		real_vector3d camera_forward;
		long object_indices[MAXIMUM_TARGETED_PLAYER_CANDIDATES];
		real closest_distance_squared;
		long index;
		long objects_found;

		unit_get_camera_position(player->unit_index, &camera_position);
		player_control_get_aiming_vector(user_index, &camera_forward);
		objects_found = find_objects_from_point_vector(&camera_position, &camera_forward, find_targeted_player_callback, &player_index, NUMBEROF(object_indices), object_indices);
		closest_distance_squared = 20.0f * 20.0f;
		best_player_index = NONE;

		for (index = 0; index < objects_found; index++)
		{
			long object_index = object_indices[index];
			real_point3d target;

			object_compute_autoaim_target(object_index, &camera_position, &camera_forward, &target);

			if (aim_assist_clear_line_of_sight(&camera_position, &target, player->unit_index, object_index))
			{
				real_vector3d vector_to_target;
				real distance_squared;

				vector_from_points3d(&camera_position, &target, &vector_to_target);
				distance_squared = magnitude_squared3d(&vector_to_target);

				if (distance_squared < closest_distance_squared)
				{
					bool aimed_at;

					if (normalize3d(&vector_to_target) != 0.0f)
					{
						aimed_at = dot_product3d(&camera_forward, &vector_to_target) > cos(DEGREES_TO_RADIANS(7.5f));
					}
					else
					{
						aimed_at = true;
					}

					if (aimed_at)
					{
						unit_datum *unit = unit_get(object_index);

						match_assert(THIS_FILE, 364, unit->unit.player_index!=NONE);

						best_player_index = unit->unit.player_index;
						closest_distance_squared = distance_squared;
					}
				}
			}
		}
	}

	return best_player_index;
}

static bool aim_assist_compute(aim_assist_parameters const *parameters, real_point3d const *position, real_vector3d const *direction, long ignore_object_index, short ignore_team_index, aim_assist_target *target)
{
	bool found_target = false;
	short cluster_index = (short)scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(position));

	if (cluster_index != NONE)
	{
		aim_assist_target targets[k_maximum_target_count];
		short target_count = find_aim_assist_targets(parameters, cluster_index, position, direction, ignore_object_index, ignore_team_index, NUMBEROF(targets), targets);

		if (target_count > 0)
		{
			short target_index;

			qsort(targets, target_count, sizeof(aim_assist_target), compare_targets);

			for (target_index = 0; target_index < target_count; target_index++)
			{
				if (aim_assist_clear_line_of_sight(position, &targets[target_index].position, ignore_object_index, targets[target_index].object_index))
				{
					*target = targets[target_index];
					found_target = true;
					break;
				}
			}
		}
	}

	return found_target;
}

static bool aim_assist_clear_line_of_sight(real_point3d const *p0, real_point3d const *p1, long ignore_object_index, long target_object_index)
{
	bool visible = false;
	collision_result collision;

	collision_log_begin_user(THIS_FILE, 476, _collision_user_aim_assist);

	if (!collision_test_line(_collision_test_for_line_of_sight_flags, p0, p1, object_get_ultimate_parent(ignore_object_index), &collision))
	{
		visible = true;
	}
	else if (collision.type == _collision_result_object && object_get_ultimate_parent(collision.object_index) == object_get_ultimate_parent(target_object_index))
	{
		visible = true;
	}

	collision_log_end_user(THIS_FILE, 493);

	return visible;
}

static bool unit_get_aim_assist_parameters(long unit_index, short zoom_level, aim_assist_parameters *parameters, s_aim_assist_behavior *throttle_parameters)
{
	bool success = false;

	if (unit_index != NONE)
	{
		long weapon_index = unit_get_current_weapon(unit_index);

		if (weapon_index != NONE)
		{
			unit_datum *unit = unit_get(unit_index);
			weapon_datum *weapon = weapon_get(weapon_index);
			weapon_definition *weapon_definition = (struct weapon_definition *)tag_get(WEAPON_DEFINITION_TAG, weapon->definition_index);

			if (unit->object.type == _object_type_biped && ((biped_datum *)unit)->biped.player_melee_ticks)
			{
				biped_datum *biped = (biped_datum *)unit;
				bool before_attack = biped->biped.player_melee_ticks >= biped->biped.player_melee_attack_tick;

				if (before_attack)
				{
					parameters->magnetism_angle = weapon_definition->weapon.melee_aim_assist_parameters.magnetism_angle;
					parameters->magnetism_distance = weapon_definition->weapon.melee_aim_assist_parameters.magnetism_distance;
					throttle_parameters->throttle_maximum_adjustment_angle = weapon_definition->weapon.melee_aim_assist_parameters.throttle_maximum_adjustment_angle;
					throttle_parameters->throttle_magnitude = weapon_definition->weapon.melee_aim_assist_parameters.throttle_magnitude;
					throttle_parameters->throttle_minimum_distance = weapon_definition->weapon.melee_aim_assist_parameters.throttle_minimum_distance;
					parameters->autoaim_angle = 0.0f;
					parameters->autoaim_distance = 0.0f;
					parameters->deviation_angle = 0.0f;
					parameters->flags = FLAG(_aim_assist_parameters_turn_to_target_bit) | FLAG(_aim_assist_parameters_clamp_magnetism_to_max_bit);
					throttle_parameters->turn_fraction = 1.0f / MAX(1.0f, (real)(biped->biped.player_melee_attack_tick - biped->biped.player_melee_attack_tick));
					throttle_parameters->flags |= FLAG(_aim_assist_adjust_throttle_bit) | FLAG(_aim_assist_turn_to_target_bit);
					success = true;
				}
			}

			if (!success && (zoom_level != NONE || !TEST_FLAG(weapon_definition->weapon.flags, _weapon_aim_assists_only_when_zoomed_bit)))
			{
				real magnification = weapon_get_zoom_magnification(weapon_index, zoom_level);
				real oomagnification = 1.0f / magnification;

				parameters->autoaim_angle = oomagnification * weapon_definition->weapon.aim_assist_parameters.autoaim_angle;
				parameters->autoaim_distance = magnification * weapon_definition->weapon.aim_assist_parameters.autoaim_distance;
				parameters->magnetism_angle = oomagnification * weapon_definition->weapon.aim_assist_parameters.magnetism_angle;
				parameters->magnetism_distance = magnification * weapon_definition->weapon.aim_assist_parameters.magnetism_distance;
				parameters->deviation_angle = oomagnification * MAX(weapon_definition->weapon.aim_assist_parameters.deviation_angle, weapon_definition->weapon.aim_assist_parameters.autoaim_angle);
				parameters->flags = 0;
				throttle_parameters->throttle_magnitude = 0.0f;
				throttle_parameters->throttle_minimum_distance = 0.0f;
				throttle_parameters->turn_fraction = 0.0f;
				throttle_parameters->flags = FLAG(_aim_assist_requires_player_input_bit);
				success = true;
			}
		}
	}

	return success;
}

static bool pin_aiming_for_player(long player_index)
{
	bool pin_aiming = true;
	player_datum *player = player_get(player_index);
	long unit_index = player->unit_index;

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index == NONE || unit->unit.parent_seat_index == NONE)
		{
			pin_aiming = false;
		}
	}

	return pin_aiming;
}

static short find_aim_assist_targets(aim_assist_parameters const *parameters, short position_cluster_index, real_point3d const *position, real_vector3d const *direction, long ignore_object_index, short ignore_team_index, short maximum_target_count, aim_assist_target *targets)
{
	short target_count = 0;
	real distance = MAX(parameters->autoaim_distance, parameters->magnetism_distance);
	real angle = MAX(parameters->autoaim_angle, parameters->magnetism_angle);

	if (distance > 0.0f && angle > 0.0f)
	{
		real angle_sine = sine(angle);
		real angle_cosine = cosine(angle);
		short cluster_indices[MAXIMUM_CLUSTERS_PER_STRUCTURE];
		short cluster_count = structure_clusters_in_cone(position_cluster_index, position, direction, distance, angle_sine, angle_cosine, NUMBEROF(cluster_indices), cluster_indices);
		long object_indices[k_maximum_objects_per_map];
		short object_count = objects_in_clusters_by_indices(FLAG(_object_class_collideable), cluster_count, cluster_indices, NUMBEROF(object_indices), object_indices);
		short object_index_index;

		for (object_index_index = 0; object_index_index < object_count; object_index_index++)
		{
			long object_index = object_indices[object_index_index];

			target_count += find_aim_assist_targets_recursive(parameters, object_index, position, direction, distance, angle_sine, angle_cosine, ignore_object_index, ignore_team_index, maximum_target_count - target_count, &targets[target_count]);
			if (target_count >= maximum_target_count)
			{
				break;
			}
		}
	}

	return target_count;
}

static short find_aim_assist_targets_recursive(aim_assist_parameters const *parameters, long object_index, real_point3d const *position, real_vector3d const *direction, real distance, real angle_sine, real angle_cosine, long ignore_object_index, short ignore_team_index, short maximum_target_count, aim_assist_target *targets)
{
	short target_count = 0;

	do
	{
		object_datum *object = object_get(object_index);

		if (TEST_FLAG(_object_mask_unit, object->object.type) &&
			!TEST_FLAG(object->object.flags, _object_hidden_bit) &&
			unit_get(object_index)->unit.active_camouflage < 1.0f &&
			sphere_intersects_cone3d(&object->object.bounding_sphere_center, object->object.bounding_sphere_radius, position, direction, distance, angle_sine, angle_cosine))
		{
			if (TEST_FLAG(_object_mask_biped, object->object.type) &&
				!TEST_FLAG(object->object.damage_flags, _object_dead_bit) &&
				object_index != ignore_object_index &&
				game_team_is_enemy(ignore_team_index, object->object.owner_team_index) &&
				!TEST_FLAG(((biped_definition *)tag_get(BIPED_DEFINITION_TAG, object->definition_index))->unit.flags, _unit_ignored_by_autoaiming_bit))
			{
				aim_assist_target target;

				if (aim_assist_compute_target(parameters, object_index, position, direction, &target) && target_count < maximum_target_count)
				{
					targets[target_count++] = target;
				}
			}

			if (object->object.first_child_object_index != NONE && target_count < maximum_target_count)
			{
				target_count += find_aim_assist_targets_recursive(parameters, object->object.first_child_object_index, position, direction, distance, angle_sine, angle_cosine, ignore_object_index, ignore_team_index, maximum_target_count - target_count, &targets[target_count]);
			}
		}

		object_index = object->object.next_object_index;
	}
	while (object_index != NONE && target_count < maximum_target_count);

	return target_count;
}

static bool aim_assist_compute_target(aim_assist_parameters const *parameters, long object_index, real_point3d const *position, real_vector3d const *direction, aim_assist_target *target)
{
	real cosine;

	target->object_index = object_index;
	object_compute_autoaim_target(object_index, position, direction, &target->position);
	vector_from_points3d(position, &target->position, &target->vector);
	target->direction = target->vector;
	target->distance = normalize3d(&target->direction);
	cosine = dot_product3d(&target->direction, direction);
	target->angle = arccosine(PIN(cosine, -1.0f, 1.0f));

	if (parameters)
	{
		target->autoaim_level = compute_composite_attenuation(target->angle, parameters->autoaim_angle, target->distance, parameters->autoaim_distance);
		target->magnetism_level = compute_composite_attenuation(target->angle, parameters->magnetism_angle, target->distance, parameters->magnetism_distance);

		if (target->magnetism_level > 0.0f)
		{
			unit_datum *unit = unit_get(target->object_index);
			unit_definition *definition = (unit_definition *)tag_get(UNIT_DEFINITION_TAG, unit->definition_index);

			if (TEST_FLAG(definition->unit.flags, _unit_is_inconsequential_bit))
			{
				target->magnetism_level *= TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, s_game_globals_player_control)->magnetism_inconsequential_target_scale;
			}
		}
	}
	else
	{
		target->autoaim_level = 0.0f;
		target->magnetism_level = 0.0f;
	}

	return target->autoaim_level > 0.0f || target->magnetism_level > 0.0f;
}

inline real compute_composite_attenuation(real angle, real maximum_angle, real distance, real maximum_distance)
{
	return compute_attenuation(angle, maximum_angle) * compute_attenuation(distance, maximum_distance);
}

inline real compute_attenuation(real variable, real maximum)
{
	real minimum = 0.5f * maximum;

	if (variable >= maximum)
	{
		return 0.0f;
	}

	if (variable <= minimum)
	{
		return 1.0f;
	}

	return (maximum - variable) / (maximum - minimum);
}

static void object_compute_autoaim_target(long object_index, real_point3d const *position, real_vector3d const *direction, real_point3d *target)
{
	real_point3d base;
	real_vector3d height;
	real width;
	real_vector3d hd;
	real hd_squared;

	biped_get_autoaim_pill(object_index, &base, &height, &width);
	cross_product3d(&height, direction, &hd);
	hd_squared = magnitude_squared3d(&hd);

	if (hd_squared > 0.0f)
	{
		real_vector3d x;
		real_vector3d xd;
		real t;

		vector_from_points3d(&base, position, &x);
		cross_product3d(&x, direction, &xd);
		t = dot_product3d(&xd, &hd) / hd_squared;
		point_from_line3d(&base, &height, PIN(t, 0.0f, 1.0f), target);
	}
	else
	{
		*target = base;
	}

	{
		real_vector3d x;
		real_vector3d r;

		vector_from_points3d(position, target, &x);
		point_from_line3d((real_point3d *)&x, direction, -dot_product3d(&x, direction), (real_point3d *)&r);
		limit3d(&r, width);
		point_from_line3d(target, &r, -1.0f, target);
	}
}

static int __cdecl compare_targets(void const *vt0, void const *vt1)
{
	aim_assist_target const *target0 = (aim_assist_target const *)vt0;
	aim_assist_target const *target1 = (aim_assist_target const *)vt1;

	if (target0->autoaim_level > target1->autoaim_level)
	{
		return -1;
	}

	if (target0->autoaim_level < target1->autoaim_level)
	{
		return 1;
	}

	if (target0->magnetism_level > target1->magnetism_level)
	{
		return -1;
	}

	if (target0->magnetism_level < target1->magnetism_level)
	{
		return 1;
	}

	if (target0->distance < target1->distance)
	{
		return -1;
	}

	if (target0->distance > target1->distance)
	{
		return 1;
	}

	if (target0->angle < target1->angle)
	{
		return -1;
	}

	if (target0->angle > target1->angle)
	{
		return 1;
	}

	return DATUM_INDEX_TO_ABSOLUTE_INDEX(target0->object_index) - DATUM_INDEX_TO_ABSOLUTE_INDEX(target1->object_index);
}

static bool find_targeted_player_callback(long object_index, void *custom_data)
{
	long ignore_player_index = *(long *)custom_data;
	player_datum *player = player_get(ignore_player_index);
	object_datum *object = object_get(object_index);
	bool add_object = false;

	if (object->object.type == _object_type_biped && !TEST_FLAG(object->object.flags, _object_hidden_bit) && !TEST_FLAG(object->object.damage_flags, _object_dead_bit))
	{
		long target_player_index = player_index_from_unit_index(object_index);
		unit_datum *unit = (unit_datum *)object;

		if (target_player_index != ignore_player_index && (unit->unit.active_camouflage < 1.0f || target_player_index == player->multiplayer.player_display_index))
		{
			add_object = true;
		}
	}

	return add_object;
}
