/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "game/aim_assist.h"
#include "game/game.h"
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
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "physics/character_physics_mode_ground.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok_component.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "..\\game\\aim_assist.cpp"

enum
{
	k_maximum_target_count = 64
};

/* aim_assist_parameters.flags */
enum e_aim_assist_parameters_flags
{
	_aim_assist_parameters_unused_bit = 0,
	_aim_assist_parameters_clamp_magnetism_to_max_bit,
	_aim_assist_parameters_move_towards_target_bit,
	_aim_assist_parameters_human_tracking_bit,
	_aim_assist_parameters_plasma_tracking_bit,
	_aim_assist_parameters_prefers_human_tracking_bit,
	k_number_of_aim_assist_parameters_flags
};

/* s_aim_assist_target.lock_on_flags */
enum
{
	_target_lock_on_human_bit = 0,
	_target_lock_on_plasma_bit
};

/* ---------- types */

struct s_aim_assist_target
{
	long object_index;
	long model_target_index;
	real_point3d position;
	real radius;
	real_vector3d cone_axis;
	real cone_angle;
	bool friendly_target;
	real_vector3d vector;
	real_vector3d direction;
	real distance;
	real angle;
	real primary_autoaim_level;
	real secondary_autoaim_level;
	real magnetism_level;
	unsigned long lock_on_flags;
	real lock_on_distance;
};

/* ---------- prototypes */

static bool unit_get_aim_assist_parameters(long unit_index, short zoom_level, aim_assist_parameters *parameters);
static bool aim_assist_compute(aim_assist_parameters const *parameters, real_point3d const *position, real_vector3d const *direction, long ignore_object_index, short ignore_team_index, s_aim_assist_target *target);
static long find_aim_assist_targets(aim_assist_parameters const *parameters, short cluster_index, real_point3d const *position, real_vector3d const *direction, long ignore_object_index, short ignore_team_index, c_static_array<s_aim_assist_target, k_maximum_target_count> &targets);
static long find_aim_assist_targets_recursive(aim_assist_parameters const *parameters, long object_index, real_point3d const *position, real_vector3d const *direction, real distance, real angle_sine, real angle_cosine, long ignore_object_index, short ignore_team_index, long target_count, c_static_array<s_aim_assist_target, k_maximum_target_count> &targets);
static bool aim_assist_object_can_be_considered(long object_index);
static bool aim_assist_object_within_cone(long object_index, real_point3d const *position, real_vector3d const *direction, real distance, real angle_sine, real angle_cosine);
static bool aim_assist_object_should_be_aimed_at(long object_index, long ignore_object_index, short ignore_team_index, bool *friendly_target);
static bool aim_assist_teamless_vehicle_should_be_aimed_at(long vehicle_index, long ignore_object_index, short ignore_team_index, bool *friendly_target);
static bool aim_assist_teamless_vehicle_has_passenger(long vehicle_index, short ignore_team_index, bool *has_friendly_passenger);
static long aim_assist_compute_targets_from_object(aim_assist_parameters const *parameters, long object_index, bool friendly_object, real_point3d const *position, real_vector3d const *direction, long target_count, c_static_array<s_aim_assist_target, k_maximum_target_count> &targets);
static bool aim_assist_build_target(long object_index, bool friendly_object, long model_target_index, s_model_target const *model_target, real_matrix4x3 const *primary_model_target_matrix, real_matrix4x3 const *secondary_model_target_matrix, real_point3d const *position, real_vector3d const *direction, s_aim_assist_target *target);
static bool aim_assist_evaluate_target(aim_assist_parameters const *parameters, real relevance_scale, s_aim_assist_target *target);
static bool biped_compute_autoaim_target(long biped_index, real_point3d const *position, real_vector3d const *direction, real_point3d *target);
static void pill_compute_autoaim_target(real_point3d const *base, real_vector3d const *height, real width, real_point3d const *position, real_vector3d const *direction, real_point3d *target);
static void sphere_compute_autoaim_target(real_point3d const *center, real radius, real_point3d const *position, real_vector3d const *direction, real_point3d *target);
static int __cdecl compare_targets(void const *vt0, void const *vt1);
static bool aim_assist_clear_line_of_sight(real_point3d const *p0, real_point3d const *p1, real radius, long ignore_object_index, long target_object_index);
static void aim_assist_object_get_translational_velocity(long object_index, real_vector3d *translational_velocity);
static bool aim_assist_from_targeting(real_point3d const *position, real_vector3d const *direction, long ignore_object_index, short ignore_team_index, s_aim_assist_targeting_result const *targeting, s_aim_assist_target *target);
static bool aim_assist_retrieve_targeting_info(s_aim_assist_targeting_result const *targeting, long *object_index, long *model_target_index, s_model_target const **model_target, real_matrix4x3 *primary_model_target_matrix, real_matrix4x3 *secondary_model_target_matrix, bool *secondary_target_matrix_valid);
static bool pin_aiming_for_player(long player_index);

/* ---------- globals */

static real const k_maximum_untargeted_aim_assist_distance = 128.0f;
static aim_assist_parameters const *qsort_aim_assist_parameters;

/* ---------- inline code */

inline real compute_attenuation(real value, real maximum)
{
	real minimum = 0.5f * maximum;

	if (value >= maximum)
	{
		return 0.0f;
	}

	if (value <= minimum)
	{
		return 1.0f;
	}

	return (maximum - value) / (maximum - minimum);
}

inline real compute_composite_attenuation(real angle, real maximum_angle, real distance, real maximum_distance)
{
	return compute_attenuation(angle, maximum_angle) * compute_attenuation(distance, maximum_distance);
}

/* ---------- code */

void aim_assist_targeting_clear(s_aim_assist_targeting_result *targeting)
{
	match_assert(THIS_FILE, 150, targeting);

	targeting->primary_autoaim_level = 0.0f;
	targeting->secondary_autoaim_level = 0.0f;
	targeting->object_index = NONE;
	targeting->model_target_index = NONE;
	targeting->target_player_index = NONE;
	targeting->flags = 0;
}

bool aim_assist_targeting_valid(s_aim_assist_targeting_result const *targeting)
{
	bool valid = true;

	valid = valid && targeting->primary_autoaim_level >= 0.0f && targeting->primary_autoaim_level <= 1.0f;
	valid = valid && targeting->secondary_autoaim_level >= 0.0f && targeting->secondary_autoaim_level <= 1.0f;

	if (targeting->primary_autoaim_level == 0.0f && targeting->secondary_autoaim_level == 0.0f && !TEST_BIT(targeting->flags, _aim_assist_targeting_result_cached_bit))
	{
	}
	else
	{
		valid = valid && targeting->object_index != NONE;
	}

	return valid;
}

void player_aim_assist(long user_index, s_aim_assist_control_result *out_aim_assist_control, s_aim_assist_targeting_result *out_aim_assist_targeting)
{
	short perspective = director_get_perspective(user_index);

	match_assert(THIS_FILE, 192, out_aim_assist_control);
	match_assert(THIS_FILE, 193, out_aim_assist_targeting);

	csmemset(out_aim_assist_control, 0, sizeof(s_aim_assist_control_result));
	aim_assist_targeting_clear(out_aim_assist_targeting);

	if (perspective == _director_perspective_first_person || perspective == _director_perspective_third_person)
	{
		long player_index = player_index_from_user_index(user_index);
		player_datum *player = player_get(player_index);
		long unit_index = unit_get_aiming_unit_index(player->unit_index);
		aim_assist_parameters parameters;

		if (unit_get_aim_assist_parameters(unit_index, player_control_get_zoom_level(user_index), &parameters))
		{
			s_observer_result const *camera = observer_get_camera(user_index);
			real_vector3d aiming_vector;
			long parent_object_index = object_get_root_object(unit_index);
			s_aim_assist_target target;

			player_control_get_aiming_vector(user_index, &aiming_vector);

			if (aim_assist_compute(&parameters, &camera->position, &aiming_vector, parent_object_index, player->configuration.team_index, &target))
			{
				out_aim_assist_targeting->primary_autoaim_level = target.primary_autoaim_level;
				out_aim_assist_targeting->secondary_autoaim_level = target.secondary_autoaim_level;
				out_aim_assist_control->magnetism_level = TEST_BIT(parameters.flags, _aim_assist_parameters_clamp_magnetism_to_max_bit) ? 1.0f : target.magnetism_level;
				if (TEST_BIT(player->flags, _player_unlicensed_bit))
				{
					out_aim_assist_control->magnetism_level = 0.0f;
				}

				{
					real_vector3d velocity;
					real_vector3d target_velocity;
					real_vector3d magnetism_velocity;

					aim_assist_object_get_translational_velocity(player->unit_index, &velocity);
					aim_assist_object_get_translational_velocity(target.object_index, &target_velocity);
					subtract_vectors3d(&target_velocity, &velocity, &magnetism_velocity);

					{
						real_vector3d const *p = &target.vector;
						real_vector3d const *v = &magnetism_velocity;
						real rr = p->i * p->i + p->j * p->j;

						if (rr > _real_epsilon)
						{
							real r = square_root(rr);

							out_aim_assist_control->target_angular_velocity.yaw = (p->i * v->j - p->j * v->i) / rr;
							out_aim_assist_control->target_angular_velocity.pitch = (r * v->k - p->k / r * (p->i * v->i + p->j * v->j)) / (p->k * p->k + rr);
						}
						else
						{
							out_aim_assist_control->target_angular_velocity.yaw = 0.0f;
							out_aim_assist_control->target_angular_velocity.pitch = 0.0f;
						}
					}
				}

				if (out_aim_assist_targeting->primary_autoaim_level > 0.0f || out_aim_assist_targeting->secondary_autoaim_level > 0.0f || target.friendly_target)
				{
					out_aim_assist_targeting->object_index = target.object_index;
					out_aim_assist_targeting->model_target_index = target.model_target_index;
				}

				if (out_aim_assist_targeting->object_index != NONE)
				{
					e_object_type target_object_type = object_get_type(out_aim_assist_targeting->object_index);

					if (TEST_MASK(FLAG(target_object_type), _object_mask_unit))
					{
						unit_datum const *target_unit = unit_get(out_aim_assist_targeting->object_index);

						out_aim_assist_targeting->target_player_index = target_unit->unit.player_index;
					}
				}
			}
		}
	}
}

bool player_aim_projectile(long player_index, s_aim_assist_targeting_result const *targeting, bool primary_weapon, real_point3d const *position, real_vector3d *direction)
{
	player_datum *player = player_get(player_index);
	long unit_index = unit_get_aiming_unit_index(player->unit_index);
	aim_assist_parameters parameters;
	long aimed_object_index = NONE;
	bool aimed_directly = false;

	match_assert(THIS_FILE, 302, targeting);
	match_assert(THIS_FILE, 303, position);
	match_assert_valid_real_normal3d(THIS_FILE, 304, direction);

	collision_log_begin_user(THIS_FILE, 306, _collision_user_aim_assist);

	if (game_is_distributed() && TEST_BIT(targeting->flags, _aim_assist_targeting_result_predicted_projectile_impact_position_valid_bit))
	{
		vector_from_points3d(position, &targeting->aiming_point, direction);
		normalize3d(direction);
		aimed_directly = true;
	}
	else if (unit_get_aim_assist_parameters(unit_index, unit_get_zoom_level(unit_index), &parameters))
	{
		real_point3d camera_position;
		real_vector3d camera_direction;

		director_camera_deterministic(player->unit_index, &camera_position, &camera_direction);

		real_vector3d target_direction = *direction;
		real_vector3d unmodified_direction;
		real_vector3d aimed_direction;
		real autoaim_level = 0.0f;
		long autoaim_object_index = NONE;

		{
			s_aim_assist_target target;

			if (aim_assist_from_targeting(&camera_position, &camera_direction, player->unit_index, player->configuration.team_index, targeting, &target) && !target.friendly_target)
			{
				vector_from_points3d(position, &target.position, &target_direction);

				if (normalize3d(&target_direction) == 0.0f)
				{
					target_direction = *direction;
				}

				autoaim_level = primary_weapon ? target.primary_autoaim_level : target.secondary_autoaim_level;
				autoaim_object_index = target.object_index;
			}
		}

		{
			real_vector3d camera_vector;
			collision_result collision;
			real_vector3d camera_displacement;
			real_point3d unit_position;
			real camera_to_unit_distance;

			object_get_origin(unit_index, &unit_position);
			camera_to_unit_distance = distance3d(&camera_position, &unit_position);
			camera_displacement = camera_direction;
			normalize3d(&camera_displacement);
			scale_vector3d(&camera_displacement, camera_to_unit_distance, &camera_displacement);
			set_real_point3d(&camera_position, camera_position.x + camera_displacement.i, camera_position.y + camera_displacement.j, camera_position.z + camera_displacement.k);
			scale_vector3d(&camera_direction, k_maximum_untargeted_aim_assist_distance, &camera_vector);
			collision_test_vector(_collision_test_for_projectiles_flags, &camera_position, &camera_vector, object_get_ultimate_parent(unit_index), NONE, &collision);
			vector_from_points3d(position, &collision.point, &unmodified_direction);

			if (normalize3d(&unmodified_direction) == 0.0f)
			{
				unmodified_direction = *direction;
			}

			if (debug_objects_unit_vectors)
			{
				render_debug_point(true, &collision.point, 0.5f, global_real_argb_pink);
				render_debug_point(true, &camera_position, 0.5f, global_real_argb_white);
				render_debug_vector(true, &camera_position, &camera_vector, 1.5f, global_real_argb_white);
			}
		}

		fast_normals_interpolate(&unmodified_direction, &target_direction, autoaim_level, &aimed_direction);

		{
			bool aim_exactly;

			if (pin_aiming_for_player(player_index))
			{
				aim_exactly = !pin_normal_to_cone3d(&aimed_direction, direction, sine(parameters.deviation_angle), cosine(parameters.deviation_angle), direction);
			}
			else
			{
				*direction = aimed_direction;
				aim_exactly = true;
			}

			if (autoaim_level >= 1.0f && aim_exactly)
			{
				aimed_directly = true;
				aimed_object_index = autoaim_object_index;
			}
		}

		if (debug_objects_unit_vectors)
		{
			render_debug_vector(true, position, direction, 0.5f, global_real_argb_yellow);
			render_debug_vector(true, position, &aimed_direction, 0.7f, global_real_argb_violet);
			render_debug_vector(true, position, &target_direction, 0.9f, global_real_argb_darkgreen);
			render_debug_vector(true, position, &unmodified_direction, 1.1f, global_real_argb_pink);
		}

		if (aimed_directly)
		{
			player->aim_assist_object_index = aimed_object_index;
			player->aim_assist_timestamp = game_time_get();
		}
	}

	collision_log_end_user(THIS_FILE, 439);

	return aimed_directly;
}

static bool unit_get_aim_assist_parameters(long unit_index, short zoom_level, aim_assist_parameters *parameters)
{
	bool success = false;

	if (unit_index != NONE)
	{
		long weapon_index = unit_get_current_primary_weapon(unit_index);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			struct weapon_definition const *weapon_definition = (struct weapon_definition const *)tag_get(WEAPON_DEFINITION_TAG, weapon->definition_index);

			if (zoom_level != NONE || !match_assert_return(THIS_FILE, 463, weapon_definition)->weapon.flags.test(_weapon_aim_assists_only_when_zoomed_bit))
			{
				real magnification = weapon_get_zoom_magnification(weapon_index, zoom_level);
				real oomagnification = 1.0f / magnification;
				long secondary_weapon_index;

				parameters->autoaim_angle = oomagnification * weapon_definition->weapon.aim_assist_parameters.autoaim_angle;
				parameters->autoaim_distance = magnification * weapon_definition->weapon.aim_assist_parameters.autoaim_distance;
				parameters->magnetism_angle = oomagnification * weapon_definition->weapon.aim_assist_parameters.magnetism_angle;
				parameters->magnetism_distance = magnification * weapon_definition->weapon.aim_assist_parameters.magnetism_distance;
				parameters->deviation_angle = oomagnification * MAX(weapon_definition->weapon.aim_assist_parameters.deviation_angle, weapon_definition->weapon.aim_assist_parameters.autoaim_angle);
				parameters->flags = 0;
				parameters->lock_on_distance = 0.0f;

				if (weapon_is_looking_for_tracking_target(weapon_index))
				{
					if (weapon_definition->weapon.weapon_tracking_type == _weapon_tracking_type_human)
					{
						SET_BIT(parameters->flags, _aim_assist_parameters_prefers_human_tracking_bit, true);
						parameters->lock_on_distance = parameters->autoaim_distance;
					}
				}
				else if (weapon_is_tracking(weapon_index))
				{
					if (weapon_definition->weapon.weapon_tracking_type == _weapon_tracking_type_human)
					{
						SET_BIT(parameters->flags, _aim_assist_parameters_human_tracking_bit, true);
						parameters->lock_on_distance = parameters->autoaim_distance;
					}
					else if (weapon_definition->weapon.weapon_tracking_type == _weapon_tracking_type_plasma)
					{
						SET_BIT(parameters->flags, _aim_assist_parameters_plasma_tracking_bit, true);
						parameters->lock_on_distance = parameters->autoaim_distance;
					}
				}

				secondary_weapon_index = unit_get_current_secondary_weapon(unit_index);

				if (secondary_weapon_index != NONE)
				{
					weapon_datum *secondary_weapon = weapon_get(secondary_weapon_index);
					struct weapon_definition *secondary_definition = (struct weapon_definition *)tag_get(WEAPON_DEFINITION_TAG, secondary_weapon->definition_index);
					real secondary_magnification = weapon_get_zoom_magnification(secondary_weapon_index, zoom_level);
					real secondary_oomagnification = 1.0f / secondary_magnification;

					parameters->secondary_autoaim_angle = secondary_definition->weapon.aim_assist_parameters.autoaim_angle;
					parameters->secondary_autoaim_distance = secondary_definition->weapon.aim_assist_parameters.autoaim_distance;
					parameters->magnetism_angle = MAX(parameters->magnetism_angle, secondary_oomagnification * secondary_definition->weapon.aim_assist_parameters.magnetism_angle);
					parameters->magnetism_distance = MAX(parameters->magnetism_distance, secondary_magnification * secondary_definition->weapon.aim_assist_parameters.magnetism_distance);
					parameters->deviation_angle = MAX(parameters->deviation_angle, secondary_oomagnification * MAX(secondary_definition->weapon.aim_assist_parameters.deviation_angle, secondary_definition->weapon.aim_assist_parameters.autoaim_angle));
				}
				else
				{
					parameters->secondary_autoaim_angle = 0.0f;
					parameters->secondary_autoaim_distance = 0.0f;
				}

				success = true;
			}
		}
	}

	return success;
}

static bool aim_assist_compute(aim_assist_parameters const *parameters, real_point3d const *position, real_vector3d const *direction, long ignore_object_index, short ignore_team_index, s_aim_assist_target *target)
{
	bool found_target = false;
	short cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(position));

	if (cluster_index != NONE)
	{
		c_static_array<s_aim_assist_target, k_maximum_target_count> targets;
		long target_count = find_aim_assist_targets(parameters, cluster_index, position, direction, ignore_object_index, ignore_team_index, targets);

		if (target_count > 0)
		{
			qsort_aim_assist_parameters = parameters;
			qsort(targets.get_elements(), target_count, sizeof(s_aim_assist_target), compare_targets);
			parameters = NULL;

			for (long target_index = 0; target_index < target_count; target_index++)
			{
				if (aim_assist_clear_line_of_sight(position, &targets[target_index].position, targets[target_index].radius, ignore_object_index, targets[target_index].object_index))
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

static long find_aim_assist_targets(aim_assist_parameters const *parameters, short cluster_index, real_point3d const *position, real_vector3d const *direction, long ignore_object_index, short ignore_team_index, c_static_array<s_aim_assist_target, k_maximum_target_count> &targets)
{
	long target_count = 0;
	real distance = MAX(parameters->autoaim_distance, MAX(parameters->secondary_autoaim_distance, parameters->magnetism_distance));
	real angle = MAX(parameters->autoaim_angle, MAX(parameters->secondary_autoaim_angle, parameters->magnetism_angle));

	if (distance > 0.0f && angle > 0.0f)
	{
		real angle_sine = sine(angle);
		real angle_cosine = cosine(angle);
		short cluster_indices[MAXIMUM_CLUSTERS_PER_STRUCTURE];
		long cluster_count = structure_clusters_in_cone(cluster_index, position, direction, distance, angle_sine, angle_cosine, NUMBEROF(cluster_indices), cluster_indices, NULL);
		long object_indices[k_maximum_objects_per_map];
		long object_count = objects_in_clusters_by_indices(FLAG(_object_class_collideable), cluster_count, cluster_indices, NUMBEROF(object_indices), object_indices);
		c_data_iterator<player_datum> player_iterator;

		object_marker_reopen();

		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			long unit_index = player_iterator.get_datum()->unit_index;

			if (unit_index != NONE)
			{
				long parent_index = object_get_ultimate_parent(unit_index);

				if (object_mark(parent_index))
				{
					match_assert(THIS_FILE, 610, object_count<k_maximum_objects_per_map);
					object_indices[object_count++] = parent_index;
				}
			}
		}

		object_marker_end();

		for (long object_index_index = 0; object_index_index < object_count; object_index_index++)
		{
			long object_index = object_indices[object_index_index];

			target_count = find_aim_assist_targets_recursive(parameters, object_index, position, direction, distance, angle_sine, angle_cosine, ignore_object_index, ignore_team_index, target_count, targets);
			if (target_count >= k_maximum_target_count)
			{
				break;
			}
		}
	}

	match_assert(THIS_FILE, 628, target_count<=k_maximum_target_count);

	return target_count;
}

static long find_aim_assist_targets_recursive(aim_assist_parameters const *parameters, long object_index, real_point3d const *position, real_vector3d const *direction, real distance, real angle_sine, real angle_cosine, long ignore_object_index, short ignore_team_index, long target_count, c_static_array<s_aim_assist_target, k_maximum_target_count> &targets)
{
	do
	{
		object_datum *object = object_get(object_index);
		bool friendly_target = false;
		real k_friendly_distance = 20.0f;

		/* an original bug: friendly_target is only set by the last of the three calls, so k_friendly_distance is never used */
		if (aim_assist_object_can_be_considered(object_index) &&
			aim_assist_object_within_cone(object_index, position, direction, friendly_target ? k_friendly_distance : distance, angle_sine, angle_cosine) &&
			aim_assist_object_should_be_aimed_at(object_index, ignore_object_index, ignore_team_index, &friendly_target))
		{
			target_count = aim_assist_compute_targets_from_object(parameters, object_index, friendly_target, position, direction, target_count, targets);
			if (target_count >= k_maximum_target_count)
			{
				break;
			}

			if (object->object.first_child_object_index != NONE)
			{
				target_count = find_aim_assist_targets_recursive(parameters, object->object.first_child_object_index, position, direction, distance, angle_sine, angle_cosine, ignore_object_index, ignore_team_index, target_count, targets);
				if (target_count >= k_maximum_target_count)
				{
					break;
				}
			}
		}

		object_index = object->object.next_object_index;
	}
	while (object_index != NONE);

	return target_count;
}

static bool aim_assist_object_can_be_considered(long object_index)
{
	bool consider_object = true;
	object_header_datum *object_header = DATUM_GET(object_header_data, object_index, object_header_datum);
	object_datum *object = object_header->datum;

	consider_object = consider_object && TEST_MASK(FLAG(object_header->type), _object_mask_unit | _object_mask_machine);
	consider_object = consider_object && !object_is_hidden_internal(object_header, object);
	consider_object = consider_object && (!TEST_MASK(FLAG(object_header->type), _object_mask_unit) || ((unit_datum *)object)->unit.active_camouflage < 1.0f);

	return consider_object;
}

static bool aim_assist_object_within_cone(long object_index, real_point3d const *position, real_vector3d const *direction, real distance, real angle_sine, real angle_cosine)
{
	object_datum *object = object_get(object_index);

	return sphere_intersects_cone3d(&object->object.bounding_sphere_center, object->object.bounding_sphere_radius, position, direction, distance, angle_sine, angle_cosine);
}

static bool aim_assist_object_should_be_aimed_at(long object_index, long ignore_object_index, short ignore_team_index, bool *friendly_target)
{
	bool should_aim = true;

	*friendly_target = false;
	should_aim = should_aim && object_index != ignore_object_index;

	if (should_aim && TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_unit))
	{
		unit_datum *unit = unit_get(object_index);
		unit_definition *unit_definition = (::unit_definition *)tag_get(UNIT_DEFINITION_TAG, unit->definition_index);

		match_assert(THIS_FILE, 739, unit_definition);

		short team_index = unit->unit.team_index;

		should_aim = should_aim && !unit->object.damage_flags.test(_object_dead_bit);
		should_aim = should_aim && !unit_definition->unit.flags.test(_unit_ignored_by_autoaiming_bit);

		if (should_aim)
		{
			if (TEST_MASK(FLAG(unit->object.object_identifier.get_type()), _object_mask_vehicle) && team_index == NONE)
			{
				should_aim = aim_assist_teamless_vehicle_should_be_aimed_at(object_index, ignore_object_index, ignore_team_index, friendly_target);
			}
			else
			{
				*friendly_target = !game_team_is_enemy(ignore_team_index, team_index);
			}
		}
	}

	return should_aim;
}

static bool aim_assist_teamless_vehicle_should_be_aimed_at(long vehicle_index, long ignore_object_index, short ignore_team_index, bool *friendly_target)
{
	bool should_be_aimed_at = false;
	unit_datum *vehicle = (unit_datum *)object_get_and_verify_type(vehicle_index, _object_mask_vehicle);
	vehicle_definition *vehicle_definition = (::vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);

	match_assert(THIS_FILE, 784, vehicle_definition);

	*friendly_target = false;

	if (vehicle_definition->vehicle.flags.test(_vehicle_autoaim_when_teamless_bit))
	{
		should_be_aimed_at = true;
	}
	else if (vehicle->object.parent_object_index != NONE &&
		vehicle->object.flags.test(_object_created_with_parent_bit) &&
		TEST_MASK(FLAG(object_get_type(vehicle->object.parent_object_index)), _object_mask_unit))
	{
		should_be_aimed_at = aim_assist_object_should_be_aimed_at(vehicle->object.parent_object_index, ignore_object_index, ignore_team_index, friendly_target);
	}
	else if (aim_assist_teamless_vehicle_has_passenger(vehicle_index, ignore_team_index, friendly_target))
	{
		should_be_aimed_at = true;
	}
	else
	{
		long child_object_index = vehicle->object.first_child_object_index;

		while (child_object_index != NONE)
		{
			object_datum *child_object = object_get(child_object_index);

			if (child_object->object.flags.test(_object_created_with_parent_bit) &&
				TEST_MASK(FLAG(child_object->object.object_identifier.get_type()), _object_mask_unit) &&
				aim_assist_teamless_vehicle_has_passenger(child_object_index, ignore_team_index, friendly_target))
			{
				should_be_aimed_at = true;
				break;
			}

			child_object_index = child_object->object.next_object_index;
		}
	}

	return should_be_aimed_at;
}

static bool aim_assist_teamless_vehicle_has_passenger(long vehicle_index, short ignore_team_index, bool *has_friendly_passenger)
{
	unit_datum *vehicle = (unit_datum *)object_get_and_verify_type(vehicle_index, _object_mask_vehicle);
	struct vehicle_definition const *vehicle_definition = (struct vehicle_definition const *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);
	unit_passenger_iterator passenger_iterator;
	bool has_passenger = false;

	*has_friendly_passenger = false;

	unit_passenger_iterator_new(vehicle_index, &passenger_iterator);
	while (unit_passenger_iterator_next(&passenger_iterator) != NULL)
	{
		unit_datum *passenger = unit_get(passenger_iterator.passenger_unit_index);

		if (passenger_iterator.passenger_seat_index != NONE)
		{
			if (!game_team_is_enemy(ignore_team_index, passenger->unit.team_index) && passenger_iterator.passenger_seat_index != NONE)
			{
				unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 854, vehicle_definition)->unit.seats, passenger_iterator.passenger_seat_index, unit_seat);

				if (!seat->flags.test(_unit_seat_boarding_bit))
				{
					has_passenger = true;
					*has_friendly_passenger = true;
					break;
				}
			}
			else
			{
				has_passenger = true;
			}
		}
	}

	return has_passenger;
}

static long aim_assist_compute_targets_from_object(aim_assist_parameters const *parameters, long object_index, bool friendly_object, real_point3d const *position, real_vector3d const *direction, long target_count, c_static_array<s_aim_assist_target, k_maximum_target_count> &targets)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

	match_assert(THIS_FILE, 885, object_definition);

	real object_relevance_scale = 1.0f;

	if (TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_unit))
	{
		unit_datum *unit = unit_get(object_index);
		unit_definition *unit_definition = (::unit_definition *)tag_get(UNIT_DEFINITION_TAG, unit->definition_index);

		if (unit_definition->unit.flags.test(_unit_is_inconsequential_target_bit))
		{
			object_relevance_scale *= match_assert_return(THIS_FILE, 897, game_globals_get_player_control(scenario_get_game_globals()))->magnetism_inconsequential_target_scale;
		}
	}

	if (target_count < k_maximum_target_count)
	{
		s_aim_assist_target *target = &targets[target_count];

		if (aim_assist_build_target(object_index, friendly_object, NONE, NULL, NULL, NULL, position, direction, target) &&
			aim_assist_evaluate_target(parameters, object_relevance_scale, target))
		{
			target_count++;
		}
	}

	if (object_definition->object.model.index != NONE)
	{
		s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

		for (long model_target_index = 0; model_target_index < model_definition->targets.count; model_target_index++)
		{
			s_model_target *model_target = TAG_BLOCK_GET_ELEMENT(&model_definition->targets, model_target_index, s_model_target);
			object_marker model_target_markers[2];
			long model_target_marker_count = object_get_markers_by_string_id(object_index, model_target->marker_name, model_target_markers, NUMBEROF(model_target_markers));

			if (model_target_marker_count != 0)
			{
				object_marker const *primary_marker = &model_target_markers[0];
				object_marker const *secondary_marker = model_target_marker_count == NUMBEROF(model_target_markers) ? &model_target_markers[1] : NULL;

				if (target_count < k_maximum_target_count)
				{
					s_aim_assist_target *target = &targets[target_count];

					if (aim_assist_build_target(object_index, friendly_object, model_target_index, model_target, &primary_marker->matrix, secondary_marker != NULL ? &secondary_marker->matrix : NULL, position, direction, target) &&
						aim_assist_evaluate_target(parameters, object_relevance_scale * model_target->targeting_relevance, target))
					{
						target_count++;
					}
				}
			}
		}
	}

	return target_count;
}

static bool aim_assist_build_target(long object_index, bool friendly_object, long model_target_index, s_model_target const *model_target, real_matrix4x3 const *primary_model_target_matrix, real_matrix4x3 const *secondary_model_target_matrix, real_point3d const *position, real_vector3d const *direction, s_aim_assist_target *target)
{
	object_datum *object = object_get(object_index);
	bool target_valid = false;

	target->object_index = object_index;
	target->model_target_index = model_target_index;
	target->lock_on_distance = 0.0f;
	target->lock_on_flags = 0;

	if (model_target_index == NONE)
	{
		match_assert(THIS_FILE, 969, model_target_index==NONE);
		match_assert(THIS_FILE, 970, model_target==NULL);
		match_assert(THIS_FILE, 971, primary_model_target_matrix==NULL);

		if (TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_biped) &&
			biped_compute_autoaim_target(object_index, position, direction, &target->position))
		{
			biped_definition *biped_definition = (::biped_definition *)tag_get(BIPED_DEFINITION_TAG, object->definition_index);

			SET_BIT(target->lock_on_flags, _target_lock_on_human_bit, TEST_BIT(biped_definition->biped.lock_on_flags, _biped_lock_on_human_bit));
			SET_BIT(target->lock_on_flags, _target_lock_on_plasma_bit, TEST_BIT(biped_definition->biped.lock_on_flags, _biped_lock_on_plasma_bit) || TEST_BIT(biped_definition->biped.lock_on_flags, _biped_lock_on_plasma_always_bit));
			target->lock_on_distance = biped_definition->biped.lock_on_distance;
			target->radius = object->object.bounding_sphere_radius;
			target->cone_angle = 0.0f;
			target_valid = true;
		}
	}
	else
	{
		match_assert(THIS_FILE, 999, model_target_index!=NONE);
		match_assert(THIS_FILE, 1000, model_target!=NULL);
		match_assert(THIS_FILE, 1001, primary_model_target_matrix!=NULL);

		if (secondary_model_target_matrix != NULL)
		{
			real_vector3d height;

			vector_from_points3d(&primary_model_target_matrix->position, &secondary_model_target_matrix->position, &height);
			pill_compute_autoaim_target(&primary_model_target_matrix->position, &height, model_target->size, position, direction, &target->position);
		}
		else
		{
			sphere_compute_autoaim_target(&primary_model_target_matrix->position, model_target->size, position, direction, &target->position);
		}

		SET_BIT(target->lock_on_flags, _target_lock_on_human_bit, TEST_BIT(model_target->lock_on_data.flags, _model_target_lock_on_human_bit));
		SET_BIT(target->lock_on_flags, _target_lock_on_plasma_bit, TEST_BIT(model_target->lock_on_data.flags, _model_target_lock_on_plasma_bit) || TEST_BIT(model_target->lock_on_data.flags, _model_target_lock_on_plasma_always_bit));
		target->lock_on_distance = model_target->lock_on_data.lock_on_distance;
		target->radius = model_target->size;
		target->cone_angle = model_target->cone_angle;
		target->cone_axis = primary_model_target_matrix->forward;
		target_valid = true;
	}

	if (target_valid)
	{
		vector_from_points3d(position, &target->position, &target->vector);
		target->direction = target->vector;
		target->distance = normalize3d(&target->direction);
		target->friendly_target = friendly_object;

		real dot = dot_product3d(&target->direction, direction);

		target->angle = arccosine(PIN(dot, -1.0f, 1.0f));
	}

	return target_valid;
}

static bool aim_assist_evaluate_target(aim_assist_parameters const *parameters, real relevance_scale, s_aim_assist_target *target)
{
	bool valid_target = true;

	if (valid_target && target->cone_angle > 0.0f)
	{
		real_vector3d vector_from_target;

		negate_vector3d(&target->direction, &vector_from_target);
		match_assert_valid_real_normal3d(THIS_FILE, 1070, &target->cone_axis);

		real dot = dot_product3d(&vector_from_target, &target->cone_axis);
		real angle_with_axis = arccosine(PIN(dot, -1.0f, 1.0f));

		valid_target = valid_target && angle_with_axis <= target->cone_angle;
	}

	if (valid_target && relevance_scale == 0.0f)
	{
		valid_target = false;
	}

	if (valid_target)
	{
		if (TEST_BIT(parameters->flags, _aim_assist_parameters_human_tracking_bit))
		{
			if (TEST_BIT(target->lock_on_flags, _target_lock_on_human_bit))
			{
				real distance = target->lock_on_distance == 0.0f ? parameters->lock_on_distance : target->lock_on_distance;

				if (distance < target->distance)
				{
					valid_target = false;
				}
			}
			else
			{
				valid_target = false;
			}
		}

		if (TEST_BIT(target->lock_on_flags, _target_lock_on_plasma_bit))
		{
			real distance = target->lock_on_distance == 0.0f ? parameters->lock_on_distance : target->lock_on_distance;

			if (distance < target->distance)
			{
				SET_BIT(target->lock_on_flags, _target_lock_on_plasma_bit, false);
			}
		}
	}

	if (valid_target)
	{
		if (!target->friendly_target)
		{
			target->primary_autoaim_level = compute_composite_attenuation(target->angle, parameters->autoaim_angle, target->distance, parameters->autoaim_distance);
			target->secondary_autoaim_level = compute_composite_attenuation(target->angle, parameters->secondary_autoaim_angle, target->distance, parameters->secondary_autoaim_distance);
			target->magnetism_level = compute_composite_attenuation(target->angle, parameters->magnetism_angle, target->distance, parameters->magnetism_distance) * relevance_scale;

			if (target->primary_autoaim_level == 0.0f && target->secondary_autoaim_level == 0.0f && target->magnetism_level == 0.0f)
			{
				valid_target = false;
			}
		}
		else
		{
			real autoaim_level = compute_composite_attenuation(target->angle, parameters->autoaim_angle, target->distance, parameters->autoaim_distance);

			target->primary_autoaim_level = 0.0f;
			target->secondary_autoaim_level = 0.0f;
			target->magnetism_level = 0.0f;

			if (autoaim_level < 1.0f)
			{
				valid_target = false;
			}
		}
	}

	return valid_target;
}

static bool biped_compute_autoaim_target(long biped_index, real_point3d const *position, real_vector3d const *direction, real_point3d *target)
{
	real_point3d base;
	real_vector3d height;
	real width;
	bool valid = false;

	biped_get_autoaim_pill(biped_index, &base, &height, &width);

	if (width > _real_epsilon)
	{
		pill_compute_autoaim_target(&base, &height, width, position, direction, target);
		valid = true;
	}

	return valid;
}

static void pill_compute_autoaim_target(real_point3d const *base, real_vector3d const *height, real width, real_point3d const *position, real_vector3d const *direction, real_point3d *target)
{
	{
		real_vector3d hd;
		real hdhd;

		cross_product3d(height, direction, &hd);
		hdhd = magnitude_squared3d(&hd);

		if (hdhd > 0.0f)
		{
			real_vector3d x;
			real_vector3d xd;
			real t;

			vector_from_points3d(base, position, &x);
			cross_product3d(&x, direction, &xd);
			t = dot_product3d(&xd, &hd) / hdhd;
			point_from_line3d(base, height, PIN(t, 0.0f, 1.0f), target);
		}
		else
		{
			*target = *base;
		}
	}

	{
		real_vector3d x;
		real_vector3d r;

		vector_from_points3d(position, target, &x);
		point_from_line3d((real_point3d const *)&x, direction, -dot_product3d(&x, direction), (real_point3d *)&r);
		limit3d(&r, width);
		point_from_line3d(target, &r, -1.0f, target);
	}
}

static void sphere_compute_autoaim_target(real_point3d const *center, real radius, real_point3d const *position, real_vector3d const *direction, real_point3d *target)
{
	*target = *center;

	{
		real_vector3d x;
		real_vector3d r;

		vector_from_points3d(position, target, &x);
		point_from_line3d((real_point3d const *)&x, direction, -dot_product3d(&x, direction), (real_point3d *)&r);
		limit3d(&r, radius);
		point_from_line3d(target, &r, -1.0f, target);
	}
}

static int __cdecl compare_targets(void const *vt0, void const *vt1)
{
	s_aim_assist_target const *target0 = (s_aim_assist_target const *)vt0;
	s_aim_assist_target const *target1 = (s_aim_assist_target const *)vt1;
	real target0_primary_autoaim_level = target0->primary_autoaim_level;
	real target1_primary_autoaim_level = target1->primary_autoaim_level;

	if (qsort_aim_assist_parameters != NULL)
	{
		if (TEST_BIT(qsort_aim_assist_parameters->flags, _aim_assist_parameters_prefers_human_tracking_bit))
		{
			if (!TEST_BIT(target0->lock_on_flags, _target_lock_on_human_bit))
			{
				target0_primary_autoaim_level -= 0.5f;
			}

			if (!TEST_BIT(target1->lock_on_flags, _target_lock_on_human_bit))
			{
				target1_primary_autoaim_level -= 0.5f;
			}
		}

		if (TEST_BIT(qsort_aim_assist_parameters->flags, _aim_assist_parameters_plasma_tracking_bit))
		{
			if (!TEST_BIT(target0->lock_on_flags, _target_lock_on_plasma_bit))
			{
				target0_primary_autoaim_level -= 0.5f;
			}

			if (!TEST_BIT(target1->lock_on_flags, _target_lock_on_plasma_bit))
			{
				target1_primary_autoaim_level -= 0.5f;
			}
		}
	}

	if (target0_primary_autoaim_level > target1_primary_autoaim_level)
	{
		return -1;
	}

	if (target0_primary_autoaim_level < target1_primary_autoaim_level)
	{
		return 1;
	}

	if (target0->secondary_autoaim_level > target1->secondary_autoaim_level)
	{
		return -1;
	}

	if (target0->secondary_autoaim_level < target1->secondary_autoaim_level)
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

	if (!target0->friendly_target && target1->friendly_target)
	{
		return -1;
	}

	if (target0->friendly_target && !target1->friendly_target)
	{
		return 1;
	}

	return DATUM_INDEX_TO_ABSOLUTE_INDEX(target0->object_index) - DATUM_INDEX_TO_ABSOLUTE_INDEX(target1->object_index);
}

static bool aim_assist_clear_line_of_sight(real_point3d const *p0, real_point3d const *p1, real radius, long ignore_object_index, long target_object_index)
{
	bool visible = false;

	collision_log_begin_user(THIS_FILE, 1310, _collision_user_aim_assist);

	collision_result collision;

	visible = !collision_test_line(_collision_test_for_line_of_sight_obstruction_flags, p0, p1, object_get_ultimate_parent(ignore_object_index), object_get_ultimate_parent(target_object_index), &collision);

	collision_log_end_user(THIS_FILE, 1322);

	return visible;
}

static void aim_assist_object_get_translational_velocity(long object_index, real_vector3d *translational_velocity)
{
	bool found = false;

	match_assert(THIS_FILE, 1333, translational_velocity!=NULL);

	if (TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_biped))
	{
		biped_datum *biped = biped_get(object_index);

		if (biped->object.parent_object_index == NONE &&
			!biped->object.physics_flags.test(_object_at_rest_bit) &&
			biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground &&
			!biped_in_airborne_state(object_index))
		{
			real_vector3d const *ground_plane = biped->biped.physics.get_mode_ground()->get_ground_plane();
			real_vector3d velocity_ground_plane_component;
			real_vector3d local_space_velocity = *global_zero_vector3d;
			real_vector3d localized_velocity;

			if (object_get_early_mover_local_space_velcotiy(object_index, &localized_velocity, false))
			{
			}
			else if (biped->biped.physics.get_mode_ground()->get_support_object_index() != NONE)
			{
				object_datum *supporting_object = (object_datum *)object_try_and_get_and_verify_type(biped->biped.physics.get_mode_ground()->get_support_object_index(), _object_mask_all);

				if (supporting_object != NULL && supporting_object->object.havok_component_index != NONE)
				{
					c_havok_component *supporting_havok_component = DATUM_GET(g_havok_component_data, supporting_object->object.havok_component_index, c_havok_component);
					long supporting_rigid_body_index = biped->biped.physics.get_mode_ground()->get_support_rigid_body_index();

					if (IN_RANGE(supporting_rigid_body_index, 0, supporting_havok_component->get_rigid_body_count() - 1))
					{
						real_point3d origin;

						object_get_origin(object_index, &origin);
						supporting_havok_component->get_rigid_body_linear_velocity_at_point(supporting_rigid_body_index, &localized_velocity, &origin);
					}
				}
			}

			object_get_velocities(object_index, translational_velocity, NULL);
			/* local_space_velocity is still zero here: the velocity of the early mover or of the supporting object is lost */
			subtract_vectors3d(translational_velocity, &local_space_velocity, &localized_velocity);
			scale_vector3d(ground_plane, dot_product3d(ground_plane, &localized_velocity), &velocity_ground_plane_component);
			subtract_vectors3d(translational_velocity, &velocity_ground_plane_component, translational_velocity);
			found = true;
		}
	}

	if (!found)
	{
		object_get_velocities(object_index, translational_velocity, NULL);
	}
}

static bool aim_assist_from_targeting(real_point3d const *position, real_vector3d const *direction, long ignore_object_index, short ignore_team_index, s_aim_assist_targeting_result const *targeting, s_aim_assist_target *target)
{
	bool target_valid = false;
	long object_index;
	long model_target_index;
	s_model_target const *model_target;
	real_matrix4x3 primary_model_target_matrix;
	real_matrix4x3 secondary_model_target_matrix;
	bool secondary_model_target_valid;

	match_assert(THIS_FILE, 1407, position);
	match_assert(THIS_FILE, 1408, direction);
	match_assert(THIS_FILE, 1409, targeting);
	match_assert(THIS_FILE, 1410, target);

	if ((targeting->primary_autoaim_level > 0.0f || targeting->secondary_autoaim_level > 0.0f) &&
		aim_assist_retrieve_targeting_info(targeting, &object_index, &model_target_index, &model_target, &primary_model_target_matrix, &secondary_model_target_matrix, &secondary_model_target_valid))
	{
		bool friendly_target = false;

		match_assert(THIS_FILE, 1418, object_index!=NONE);

		if (aim_assist_object_should_be_aimed_at(object_index, ignore_object_index, ignore_team_index, &friendly_target) &&
			aim_assist_object_can_be_considered(object_index) &&
			aim_assist_build_target(object_index, friendly_target, model_target_index,
				model_target_index != NONE ? model_target : NULL,
				model_target_index != NONE ? &primary_model_target_matrix : NULL,
				model_target_index != NONE && secondary_model_target_valid ? &secondary_model_target_matrix : NULL,
				position, direction, target))
		{
			if (!friendly_target)
			{
				target->primary_autoaim_level = targeting->primary_autoaim_level;
				target->secondary_autoaim_level = targeting->secondary_autoaim_level;
				target->magnetism_level = 0.0f;
			}
			else
			{
				target->primary_autoaim_level = 0.0f;
				target->secondary_autoaim_level = 0.0f;
				target->magnetism_level = 0.0f;
			}

			if (aim_assist_clear_line_of_sight(position, &target->position, target->radius, ignore_object_index, target->object_index))
			{
				target_valid = true;
			}
		}
	}

	return target_valid;
}

static bool aim_assist_retrieve_targeting_info(s_aim_assist_targeting_result const *targeting, long *object_index, long *model_target_index, s_model_target const **model_target, real_matrix4x3 *primary_model_target_matrix, real_matrix4x3 *secondary_model_target_matrix, bool *secondary_target_matrix_valid)
{
	bool target_valid = false;

	match_assert(THIS_FILE, 1473, targeting);
	match_assert(THIS_FILE, 1474, object_index);
	match_assert(THIS_FILE, 1475, model_target_index);
	match_assert(THIS_FILE, 1476, model_target);
	match_assert(THIS_FILE, 1477, primary_model_target_matrix);
	match_assert(THIS_FILE, 1478, secondary_model_target_matrix);
	match_assert(THIS_FILE, 1479, secondary_target_matrix_valid);

	if (targeting->object_index != NONE &&
		object_try_and_get_unsafe_and_verify_type(targeting->object_index, _object_mask_all) &&
		!TEST_BIT(targeting->flags, _aim_assist_targeting_result_cached_bit))
	{
		*object_index = targeting->object_index;
		*model_target_index = targeting->model_target_index;

		if (*model_target_index == NONE)
		{
			target_valid = true;
		}
		else
		{
			object_datum *object = object_get(*object_index);
			object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

			match_assert(THIS_FILE, 1500, object_definition);

			if (object_definition->object.model.index != NONE)
			{
				s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

				if (*model_target_index >= 0 && *model_target_index < model_definition->targets.count)
				{
					object_marker model_target_markers[2];
					long model_target_marker_count;

					*model_target = TAG_BLOCK_GET_ELEMENT(&model_definition->targets, *model_target_index, s_model_target const);
					model_target_marker_count = object_get_markers_by_string_id(*object_index, (*model_target)->marker_name, model_target_markers, NUMBEROF(model_target_markers));

					if (model_target_marker_count != 0)
					{
						*primary_model_target_matrix = model_target_markers[0].matrix;
						target_valid = true;

						if (model_target_marker_count == NUMBEROF(model_target_markers))
						{
							*secondary_model_target_matrix = model_target_markers[1].matrix;
							*secondary_target_matrix_valid = true;
						}
						else
						{
							*secondary_target_matrix_valid = false;
						}
					}
				}
			}
		}
	}

	return target_valid;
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
