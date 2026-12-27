/* ---------- headers */

#define TRANSFORM_COMPARISON_WITH_LOCALS /* see physics/havok_math.h */
#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_hint_definitions.h"
#include "ai/path.h"
#include "ai/path_obstacles.h"
#include "ai/props.h"
#include "cache/cache_files.h"
#include "cseries/profile.h"
#include "devices/device_machines.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "physics/character_physics_mode_ground.h"
#include "physics/collision_model_definitions.h"
#include "physics/collisions.h"
#include "physics/havok_component.h"
#include "physics/physics_model_definitions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "..\\ai\\path_obstacles.cpp"

enum
{
	_object_mask_pathfinding_obstacle = _object_mask_unit | _object_mask_scenery | _object_mask_machine | _object_mask_crate
};

enum
{
	_pathfinding_sphere_remains_when_open_bit = 0,
	_pathfinding_sphere_vehicle_only_bit = 1,
	_pathfinding_sphere_sectors_bit = 2
};

static real const k_hint_facing_dot = 0.95f;
static real const k_hint_broadly_facing_dot = 0.86602539f;

/* ---------- prototypes */

static bool circle_intersect_ray(real_point2d const *center, real radius, real_point2d const *point, real_vector2d const *direction, real *distance);
static void circle_tangents(real_vector2d const *direction, real distance, real radius, real_vector2d *right_direction, real_vector2d *left_direction, real *tangent_distance);
static void obstacles_disc_neighborhood(obstacles const *obstacles, real radius, short seed_disc_index, c_static_flags<MAXIMUM_DISC_COUNT> *disc_flags);

/* ---------- globals */

static profile_section ai_moving_obstacles_in_sphere_section = { "ai_moving_obstacles_in_sphere", NONE, true };

/* ---------- code */

void obstacles_new(
	obstacles *obstacles)
{
	obstacles->obstacle_count = 0;
	obstacles->disc_count = 0;
	obstacles->disc_optional_count = 0;
	obstacles->high_threshold_disc_count = 0;
	obstacles->medium_threshold_disc_count = 0;
}

bool obstacles_add_disc(
	obstacles *obstacles,
	long object_index,
	short flags,
	real_point3d const *center,
	real radius)
{
	struct disc *disc;

	match_assert(THIS_FILE, 123, obstacles->disc_count>=0 && obstacles->disc_count<=MAXIMUM_DISC_COUNT);
	match_assert(THIS_FILE, 124, obstacles->obstacle_count>=0 && obstacles->obstacle_count<=obstacles->disc_count);

	if (obstacles->disc_count == MAXIMUM_DISC_COUNT)
	{
		return false;
	}

	disc = &obstacles->discs[obstacles->disc_count++];

	if (TEST_FLAG(flags, _disc_optional_bit))
	{
		obstacles->disc_optional_count++;
	}

	if (TEST_FLAG(flags, _disc_destroyable_bit))
	{
		obstacles->high_threshold_disc_count++;
	}

	disc->flags = flags;
	disc->obstacle_index = NONE;
	disc->object_index = object_index;
	project_point3d(center, _z, true, &disc->center);
	disc->radius = radius;
	disc->z = center->z;

	return true;
}

void obstacles_get_discs_in_sphere(
	long actor_index,
	long flags,
	special_movement *movement,
	obstacles *obstacles_list,
	obstacles *ignored_obstacles,
	real_point3d const *center,
	real radius,
	real_vector3d const *movement_direction,
	real_vector3d const *facing_direction,
	long ignore_source_object_index,
	long ignore_target_object_index)
{
	c_profile_section_scoped section(&ai_moving_obstacles_in_sphere_section);
	long object_indices[128];
	biped_datum *biped;
	bool broadly_moving_along_facing;
	real_vector3d local_facing_direction;
	short object_num;
	short ignore_size;
	short object_count;
	short leapable_size_min;
	bool in_vehicle;
	short swipable_size;
	actor_datum *actor;
	location query_location;
	bool moving_along_facing;
	short leapable_size_max;

	ignore_size = 0;
	swipable_size = 0;
	leapable_size_min = 0;
	leapable_size_max = 0;
	biped = NULL;
	actor = NULL;
	moving_along_facing = true;
	broadly_moving_along_facing = true;
	in_vehicle = false;

	if (actor_index != NONE)
	{
		actor = actor_get(actor_index);
		unit_datum *unit = (unit_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);

		if (facing_direction != NULL)
		{
			real facing_dot = dot_product3d(movement_direction, facing_direction);

			moving_along_facing = facing_dot > k_hint_facing_dot;
			broadly_moving_along_facing = facing_dot > k_hint_broadly_facing_dot;
		}

		in_vehicle = actor->input.root_vehicle_index != NONE;

		if (unit->object.object_identifier.get_type() == _object_type_biped)
		{
			biped = (biped_datum *)unit;
		}

		if (movement != NULL)
		{
			if (TEST_FLAG(flags, _obstacle_ignore_bit))
			{
				ignore_size = movement->ignore_size;
			}
			if (TEST_FLAG(flags, _obstacle_smashable_bit))
			{
				swipable_size = movement->swipable_size;
			}
			if (TEST_FLAG(flags, _obstacle_leapable_bit))
			{
				leapable_size_min = movement->leapable_size_min;
				leapable_size_max = movement->leapable_size_max;
			}
		}
	}
	else
	{
		local_facing_direction = *movement_direction;
		facing_direction = &local_facing_direction;
		moving_along_facing = true;
	}

	if (ignore_source_object_index != NONE)
	{
		query_location = (object_get(ignore_source_object_index))->object.location;
	}
	else
	{
		real_point3d query_point;

		point_from_line3d(center, global_up3d, 0.05f, &query_point);
		scenario_location_from_point(&query_location, &query_point);
	}

	object_count = objects_in_sphere(
		FLAG(_object_class_collideable),
		_object_mask_pathfinding_obstacle,
		&query_location,
		center,
		radius,
		object_indices,
		NUMBEROF(object_indices));

	for (object_num = 0; object_num < object_count; object_num++)
	{
		long object_index = object_indices[object_num];
		object_datum *object = object_get(object_index);
		real radius_bonus = 0.0f;
		bool non_ignorable_friendly_unit = false;
		bool only_open_spheres = false;
		bool only_sector_spheres = false;
		e_object_type object_type;

		if (object_index == ignore_source_object_index || object_index == ignore_target_object_index)
		{
			continue;
		}

		if (object->object.flags.test(_object_static_pathfinding_bit))
		{
			only_sector_spheres = true;
		}
		else if (object->object.flags.test(_object_dynamic_pathfinding_disabled_bit))
		{
			continue;
		}

		if (object_is_hidden(object_index))
		{
			continue;
		}

		if (biped != NULL && biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground)
		{
			if (object_index == biped->biped.physics.get_mode_ground()->get_support_object_index())
			{
				continue;
			}
		}

		object_type = object->object.object_identifier.get_type();

		if (object_type == _object_type_biped)
		{
			long pref_index;
			prop_ref_datum *pref;
			unit_datum *biped_unit;

			if (object->object.damage_flags.test(_object_dead_bit))
			{
				continue;
			}

			if (actor_index != NONE)
			{
				pref_index = prop_ref_get_by_object_index(actor_index, object_index, false);

				if (pref_index != NONE)
				{
					pref = PROP_REF_GET(pref_index);

					if (pref->status < _prop_status_acknowledged)
					{
						continue;
					}
				}
			}

			biped_unit = (unit_datum *)object;

			if (biped_unit->unit.actor_index != NONE)
			{
				actor_datum *other = actor_get(biped_unit->unit.actor_index);
				bool enemy = actor != NULL && game_team_is_enemy(other->meta.team_index, actor->meta.team_index);

				if (other->control.moving && (actor == NULL || actor->input.root_vehicle_index == NONE))
				{
					real_point3d origin;
					real_vector3d center_to_other;

					object_get_origin(object_index, &origin);
					vector_from_points3d(center, &origin, &center_to_other);

					if (normalize3d(&center_to_other) > 0.0f)
					{
						if (dot_product3d(&center_to_other, &other->control.moving_towards_vector) > magnitude3d(&other->control.moving_towards_vector) * 0.70710677f)
						{
							continue;
						}
					}
				}

				if (actor != NULL)
				{
					if (actor->input.root_vehicle_index != NONE && !enemy)
					{
						radius_bonus = 1.0f;
					}
					else if (enemy && actor->state.suppress_combat)
					{
						radius_bonus = 0.5f;
					}
				}

				non_ignorable_friendly_unit = !enemy;
			}
			else if (actor != NULL && biped_unit->unit.player_index != NONE)
			{
				bool enemy = game_team_is_enemy(actor->meta.team_index, _campaign_team_player);

				if (actor->input.root_vehicle_index != NONE && !enemy)
				{
					radius_bonus = 1.0f;
				}
				else if (enemy && actor->state.suppress_combat)
				{
					radius_bonus = 0.5f;
				}

				non_ignorable_friendly_unit = !enemy;
			}
		}
		else if (object_type == _object_type_vehicle)
		{
			if (actor != NULL && actor->input.root_vehicle_index == NONE)
			{
				unit_datum *vehicle = (unit_datum *)object;

				if (vehicle->unit.team_index == actor->meta.team_index || !game_team_is_enemy(vehicle->unit.team_index, actor->meta.team_index))
				{
					non_ignorable_friendly_unit = true;
				}
			}
		}
		else if (object_type == _object_type_machine)
		{
			machine_datum *machine = (machine_datum *)object;
			struct machine_definition *machine_definition = (struct machine_definition *)tag_get(MACHINE_DEFINITION_TAG, object->definition_index);

			if (!TEST_FLAG(machine_definition->machine.flags, _machine_is_pathfinding_obstacle_bit) ||
				(TEST_FLAG(machine_definition->machine.flags, _machine_is_not_pathfinding_obstacle_when_open_bit) &&
				(machine->device.position == 1.0f || !TEST_FLAG(machine->machine.flags, _machine_does_not_operate_automatically_bit))))
			{
				only_open_spheres = true;
			}
		}
		else if (object_type == _object_type_crate)
		{
			if (object->object.havok_component_index != NONE)
			{
				c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);

				if (havok_component->get_maximum_rigid_body_size() <= _rigid_body_size_tiny)
				{
					continue;
				}
			}
		}

		if (point_in_sphere(center, &object->object.bounding_sphere_center, object->object.bounding_sphere_radius + radius))
		{
			struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

			if (object_definition->object.flags.test(_object_not_pathfinding_obstacle_bit))
			{
			}
			else
			{
				object_ai_properties *ai_properties;
				short high_threshold_flags;
				bool avoidable;
				struct object_definition *obj_def;
				short ignored_flags;
				bool avoid;

				obj_def = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
				ai_properties = NULL;
				avoidable = true;
				avoid = false;
				ignored_flags = 0;
				high_threshold_flags = 0;

				if (movement->ignored_obstacle_object_index != object_index && !non_ignorable_friendly_unit)
				{
					short object_size = 0;

					if (obj_def->object.ai_properties.count > 0)
					{
						ai_properties = TAG_BLOCK_GET_ELEMENT(&obj_def->object.ai_properties, 0, object_ai_properties);

						if (TEST_FLAG(ai_properties->flags, _object_ai_properties_pathfindable_on_destruction_bit) && object->object.body_vitality <= 0.0f)
						{
							avoidable = false;
						}
						else
						{
							object_size = ai_properties->ai_size;
						}
					}

					if (object_size == 0 && object->object.havok_component_index != NONE)
					{
						c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);

						object_size = (short)havok_component->get_maximum_rigid_body_size();
					}

					if (avoidable && object_size > 0)
					{
						if (ignore_size >= object_size)
						{
							avoidable = false;
						}
						else if (swipable_size >= object_size && broadly_moving_along_facing)
						{
							SET_FLAG(ignored_flags, _disc_smashable_bit, true);
							avoid = true;
						}
						else if (leapable_size_min <= object_size &&
							leapable_size_max >= object_size &&
							object->object.object_identifier.get_type() != _object_type_biped)
						{
							SET_FLAG(ignored_flags, _disc_leapable_bit, true);
							avoid = true;
						}
					}

					if (avoidable && movement != NULL)
					{
						if (TEST_FLAG(flags, _obstacle_vaultable_bit) && moving_along_facing)
						{
							short num_markers = 0;
							object_marker markers[32];
							short marker_index;

							num_markers = ai_hint_get_vault_markers(object_index, markers, NUMBEROF(markers), movement->hint_type_flags);

							for (marker_index = 0; marker_index < num_markers; marker_index++)
							{
								object_marker *marker = &markers[marker_index];

								if (ai_hint_marker_valid(marker))
								{
									real const k_length_margin = 0.2f;
									bool allow = false;
									real_vector3d marker_to_center;
									real center_dot;

									vector_from_points3d(&marker->matrix.position, center, &marker_to_center);
									center_dot = dot_product3d(&marker_to_center, &marker->matrix.up);

									if (center_dot >= -k_length_margin && center_dot < marker->radius + k_length_margin)
									{
										real direction_dot = dot_product3d(movement_direction, &marker->matrix.left);

										if (fabs(direction_dot) >= 0.9f)
										{
											allow = true;
										}
									}

									if (allow)
									{
										SET_FLAG(ignored_flags, _disc_vaultable_bit, true);
										avoid = true;
										break;
									}
								}
							}
						}

						if (TEST_FLAG(flags, _obstacle_mountable_bit) && broadly_moving_along_facing)
						{
							short mount_marker_count = 0;
							object_marker markers[32];
							short marker_index;

							mount_marker_count = ai_hint_get_mount_markers(object_index, markers, NUMBEROF(markers), movement->hint_type_flags);

							for (marker_index = 0; marker_index < mount_marker_count; marker_index++)
							{
								object_marker *marker = &markers[marker_index];

								if (ai_hint_marker_valid(marker))
								{
									real const k_length_margin = 0.1f;
									bool allow = false;
									real_vector3d marker_to_center;
									real center_dot;

									vector_from_points3d(&marker->matrix.position, center, &marker_to_center);
									center_dot = dot_product3d(&marker_to_center, &marker->matrix.up);

									if (center_dot >= k_length_margin && center_dot < marker->radius - k_length_margin)
									{
										real direction_dot = dot_product3d(movement_direction, &marker->matrix.left);

										if (fabs(direction_dot) >= 0.9f)
										{
											allow = true;
										}
									}

									if (allow)
									{
										SET_FLAG(ignored_flags, _disc_mountable_bit, true);
										avoid = true;
										break;
									}
								}
							}
						}

						if (TEST_FLAG(flags, _obstacle_hoistable_bit) && broadly_moving_along_facing)
						{
							short hoist_marker_count = 0;
							object_marker markers[32];
							short marker_index;

							hoist_marker_count = ai_hint_get_hoist_markers(object_index, markers, NUMBEROF(markers), movement->hint_type_flags);

							for (marker_index = 0; marker_index < hoist_marker_count; marker_index++)
							{
								if (ai_hint_marker_valid(&markers[marker_index]))
								{
									SET_FLAG(ignored_flags, _disc_hoistable_bit, true);
									avoid = true;
									break;
								}
							}
						}

						if (actor != NULL && actor->input.root_vehicle_index != NONE && TEST_FLAG(_object_mask_unit, object->object.object_identifier.get_type()))
						{
							real_point3d origin;
							real_vector3d p;

							object_get_origin(object_index, &origin);
							vector_from_points3d(center, &origin, &p);

							if (dot_product3d(&p, movement_direction) > 0.0f)
							{
								unit_datum *other_unit = (unit_datum *)object;

								if (other_unit->unit.motion_control_unit_index != NONE &&
									(other_unit->unit.team_index == actor->meta.team_index || !game_team_is_enemy(other_unit->unit.team_index, actor->meta.team_index)))
								{
									unit_datum *motion_control_unit = (unit_datum *)object_get_and_verify_type(other_unit->unit.motion_control_unit_index, _object_mask_unit);
									bool decel_obstacle = false;

									if (motion_control_unit->unit.actor_index != NONE)
									{
										actor_datum *other = actor_get(motion_control_unit->unit.actor_index);

										if (other->control.moving)
										{
											real relative_movement = dot_product3d(&other->control.moving_towards_vector, movement_direction);

											if (relative_movement > 0.0f)
											{
												decel_obstacle = true;
											}
										}
									}

									if (!decel_obstacle)
									{
										real relative_speed = dot_product3d(&object->object.translational_velocity, movement_direction);

										if (relative_speed > 0.0f)
										{
											decel_obstacle = true;
										}
									}

									if (decel_obstacle)
									{
										SET_FLAG(ignored_flags, _disc_deceleration_bit, true);
										avoid = true;
										radius_bonus = 4.0f;
									}
								}
							}
						}
					}
				}

				if (avoidable)
				{
					if (ai_properties != NULL &&
						TEST_FLAG(flags, _obstacle_destructible_bit) &&
						TEST_FLAG(ai_properties->flags, _object_ai_properties_pathfindable_on_destruction_bit))
					{
						SET_FLAG(high_threshold_flags, _disc_destroyable_bit, true);
					}

					if (obj_def->object.model.index != NONE)
					{
						s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, obj_def->object.model.index);

						if (model_definition->collision_model.index != NONE)
						{
							collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, model_definition->collision_model.index);

							if (collision_model->pathfinding_spheres.count > 0)
							{
								real_matrix4x3 world_matrix;
								short sphere_index;

								object_get_world_matrix(object_index, &world_matrix);

								for (sphere_index = 0; sphere_index < collision_model->pathfinding_spheres.count; sphere_index++)
								{
									collision_model_pathfinding_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&collision_model->pathfinding_spheres, sphere_index, collision_model_pathfinding_sphere);

									if (only_open_spheres && !TEST_FLAG(sphere->flags, _pathfinding_sphere_remains_when_open_bit))
									{
									}
									else if (only_sector_spheres && !TEST_FLAG(sphere->flags, _pathfinding_sphere_sectors_bit))
									{
									}
									else if (!in_vehicle && TEST_FLAG(sphere->flags, _pathfinding_sphere_vehicle_only_bit))
									{
									}
									else
									{
										real_vector3d p;
										real_point3d transformed_center;
										real transformed_radius;
										real r;

										if (sphere->node_index != NONE)
										{
											real_matrix4x3 *matrix = object_get_node_matrix(object_index, sphere->node_index);

											matrix4x3_transform_point(matrix, &sphere->center, &transformed_center);
											transformed_radius = matrix->scale * sphere->radius;
										}
										else
										{
											matrix4x3_transform_point(&world_matrix, &sphere->center, &transformed_center);
											transformed_radius = world_matrix.scale * sphere->radius;
										}

										if (transformed_center.z + transformed_radius + 1.0f < center->z && movement_direction->k > -0.2f)
										{
										}
										else if (transformed_center.z - transformed_radius - 1.0f > center->z && movement_direction->k < 0.2f)
										{
										}
										else
										{
											vector_from_points3d(center, &transformed_center, &p);
											r = radius + transformed_radius;

											if (p.i * p.i + p.j * p.j + 4.0f * p.k * p.k <= r * r)
											{
												short flags = 0;

												if (object->object.object_identifier.get_type() == _object_type_biped &&
													dot_product3d(&p, movement_direction) > 0.0f &&
													dot_product3d(&object->object.translational_velocity, movement_direction) > 2.0f)
												{
													SET_FLAG(flags, _disc_optional_bit, true);
												}

												flags |= high_threshold_flags;
												flags |= ignored_flags;

												if (avoid)
												{
													if (ignored_obstacles != NULL)
													{
														obstacles_add_disc(ignored_obstacles, object_index, ignored_flags, &transformed_center, transformed_radius + radius_bonus);
													}
												}
												else
												{
													obstacles_add_disc(obstacles_list, object_index, flags, &transformed_center, transformed_radius + radius_bonus);
												}
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}
}

short obstacles_test_circle(
	obstacles const *obstacles,
	short ignore_disc_index,
	real_point2d const *center,
	real radius)
{
	short disc_index;

	for (disc_index = 0; disc_index < obstacles->disc_count; disc_index++)
	{
		if (disc_index != ignore_disc_index)
		{
			struct disc const *disc = obstacles_get_disc(obstacles, disc_index);

			if (point_in_circle(center, &disc->center, disc->radius + radius))
			{
				return disc_index;
			}
		}
	}

	return NONE;
}

bool obstacles_test_pill(
	obstacles const *obstacles,
	short ignore_disc_index,
	real_point2d const *point,
	real_vector2d const *direction,
	real radius,
	real distance,
	bool ignore_optional,
	obstacles_test_pill_result *result)
{
	short disc_index;

	result->distance = distance;
	result->disc_index = NONE;
	result->obstacle_index = NONE;

	for (disc_index = 0; disc_index < obstacles->disc_count; disc_index++)
	{
		if (disc_index != ignore_disc_index)
		{
			struct disc const *disc = obstacles_get_disc(obstacles, disc_index);
			real disc_distance;

			if (ignore_optional && TEST_FLAG(disc->flags, _disc_optional_bit))
			{
			}
			else if (circle_intersect_ray(&disc->center, disc->radius + radius, point, direction, &disc_distance))
			{
				if (result->distance > disc_distance)
				{
					result->distance = disc_distance;
					result->disc_index = disc_index;
					result->obstacle_index = disc->obstacle_index;
				}
			}
		}
	}

	return result->disc_index != NONE;
}

static bool circle_intersect_ray(
	real_point2d const *center,
	real radius,
	real_point2d const *point,
	real_vector2d const *direction,
	real *distance)
{
	real_vector2d x;
	real xv;

	vector_from_points2d(point, center, &x);
	xv = dot_product2d(&x, direction);

	if (xv > 0.0f)
	{
		real d;
		real xx_rr = magnitude_squared2d(&x) - radius * radius;

		if (xx_rr <= 0.0f)
		{
			*distance = 0.0f;
			return true;
		}

		d = xv * xv - xx_rr;

		if (d >= 0.0f)
		{
			*distance = xv - square_root(d);
			return true;
		}
	}

	return false;
}

void obstacles_disc_tangents(
	obstacles const *obstacles,
	short disc_index,
	real_point2d const *point,
	real radius,
	real_vector2d *right_direction,
	real_vector2d *left_direction,
	real *tangent_distance)
{
	real_vector2d direction;
	real distance;
	real const radius_epsilon = 1.0f / 256.0f;
	struct disc const *disc = obstacles_get_disc(obstacles, disc_index);

	vector_from_points2d(point, &disc->center, &direction);
	distance = normalize2d(&direction);

	if (distance > 0.0f)
	{
		circle_tangents(&direction, distance, disc->radius + radius + radius_epsilon, right_direction, left_direction, tangent_distance);
	}
	else
	{
		set_real_vector2d(right_direction, 0.0f, -1.0f);
		set_real_vector2d(left_direction, 0.0f, 1.0f);
		*tangent_distance = 0.0f;
	}
}

static void circle_tangents(
	real_vector2d const *direction,
	real distance,
	real radius,
	real_vector2d *right_direction,
	real_vector2d *left_direction,
	real *tangent_distance)
{
	real c;
	real s = 1.0f;

	if (distance > 0.0f)
	{
		s = radius / distance;
		s = MIN(s, 1.0f);
	}

	c = square_root(1.0f - s * s);
	rotate_vector2d(direction, -s, c, right_direction);
	rotate_vector2d(direction, s, c, left_direction);
	*tangent_distance = distance * c;
}

void obstacles_recompute(
	obstacles *obstacles,
	real radius)
{
	obstacles->obstacle_count = 0;

	{
		short disc_index;

		for (disc_index = 0; disc_index < obstacles->disc_count; disc_index++)
		{
			struct disc *disc = &obstacles->discs[disc_index];

			disc->obstacle_index = NONE;
		}
	}

	{
		short seed_disc_index;

		for (seed_disc_index = 0; seed_disc_index < obstacles->disc_count; seed_disc_index++)
		{
			if (obstacles->discs[seed_disc_index].obstacle_index == NONE)
			{
				short obstacle_index = obstacles->obstacle_count++;
				c_static_flags<MAXIMUM_DISC_COUNT> obstacle_flags;
				short disc_index;

				obstacles_disc_neighborhood(obstacles, radius, seed_disc_index, &obstacle_flags);

				for (disc_index = 0; disc_index < obstacles->disc_count; disc_index++)
				{
					if (obstacle_flags.test(disc_index))
					{
						obstacles->discs[disc_index].obstacle_index = obstacle_index;
					}
				}
			}
		}
	}
}

static void obstacles_disc_neighborhood(
	obstacles const *obstacles,
	real radius,
	short seed_disc_index,
	c_static_flags<MAXIMUM_DISC_COUNT> *disc_flags)
{
	match_assert(THIS_FILE, 961, obstacles->disc_count>=0 && obstacles->disc_count<=MAXIMUM_DISC_COUNT);

	csmemset(disc_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(obstacles->disc_count) * sizeof(unsigned long));

	if (seed_disc_index != NONE)
	{
		short stack[MAXIMUM_DISC_COUNT];
		short stack_top = 0;

		match_assert(THIS_FILE, 970, seed_disc_index>=0 && seed_disc_index<obstacles->disc_count);
		disc_flags->set(seed_disc_index, true);
		match_assert(THIS_FILE, 974, stack_top<MAXIMUM_DISC_COUNT);
		stack[stack_top++] = seed_disc_index;

		while (stack_top > 0)
		{
			short disc_index;
			disc const *seed_disc = obstacles_get_disc(obstacles, stack[--stack_top]);

			for (disc_index = 0; disc_index < obstacles->disc_count && stack_top < MAXIMUM_DISC_COUNT; disc_index++)
			{
				if (!disc_flags->test(disc_index))
				{
					struct disc const *disc = obstacles_get_disc(obstacles, disc_index);

					if (point_in_circle(&seed_disc->center, &disc->center, (seed_disc->radius + radius) + (disc->radius + radius)))
					{
						disc_flags->set(disc_index, true);
						match_assert(THIS_FILE, 995, stack_top >= 0 && stack_top < _countof(stack));
						stack[stack_top++] = disc_index;
					}
				}
			}
		}
	}
}

void render_debug_obstacles(
	obstacles const *obstacles,
	real radius)
{
	static real_argb_color colors[MAXIMUM_DISC_COUNT] =
	{
		{ 1.0f, 1.0f, 1.0f, 0.5f },
		{ 1.0f, 1.0f, 1.0f, 0.0f },
		{ 1.0f, 1.0f, 0.5f, 1.0f },
		{ 1.0f, 1.0f, 0.5f, 0.5f },
		{ 1.0f, 1.0f, 0.5f, 0.0f },
		{ 1.0f, 1.0f, 0.0f, 1.0f },
		{ 1.0f, 1.0f, 0.0f, 0.5f },
		{ 1.0f, 1.0f, 0.0f, 0.0f },
		{ 1.0f, 0.5f, 1.0f, 1.0f },
		{ 1.0f, 0.5f, 1.0f, 0.5f },
		{ 1.0f, 0.5f, 1.0f, 0.0f },
		{ 1.0f, 0.5f, 0.5f, 1.0f },
		{ 1.0f, 0.5f, 0.5f, 0.5f },
		{ 1.0f, 0.5f, 0.5f, 0.0f },
		{ 1.0f, 0.5f, 0.0f, 1.0f },
		{ 1.0f, 0.5f, 0.0f, 0.5f },
		{ 1.0f, 0.5f, 0.0f, 0.0f },
		{ 1.0f, 0.0f, 1.0f, 1.0f },
		{ 1.0f, 0.0f, 1.0f, 0.5f },
		{ 1.0f, 0.0f, 1.0f, 0.0f },
		{ 1.0f, 0.0f, 0.5f, 1.0f },
		{ 1.0f, 0.0f, 0.5f, 0.5f },
		{ 1.0f, 0.0f, 0.5f, 0.0f },
		{ 1.0f, 0.0f, 0.0f, 1.0f },
		{ 1.0f, 0.0f, 0.0f, 0.5f }
	};
	short disc_index;

	for (disc_index = 0; disc_index < obstacles->disc_count; disc_index++)
	{
		struct disc const *disc = obstacles_get_disc(obstacles, disc_index);
		unsigned long flags = FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit);
		collision_result collision;
		real_point3d point;
		real_vector3d vector;
		real_argb_color const *cur_color;

		match_assert(THIS_FILE, 1101, disc->obstacle_index>=0 && disc->obstacle_index<obstacles->obstacle_count);
		set_real_point3d(&point, disc->center.x, disc->center.y, disc->z);
		set_real_vector3d(&vector, 0.0f, 0.0f, (disc->radius + radius) * -2.0f);

		cur_color = colors;
		if (TEST_FLAG(disc->flags, _disc_blocking_bit))
		{
			cur_color = global_real_argb_red;
		}
		else if (TEST_FLAG(disc->flags, _disc_contains_goal_bit))
		{
			cur_color = global_real_argb_purple;
		}

		if (collision_test_vector(flags, &point, &vector, NONE, NONE, &collision))
		{
			render_debug_circle(true, &collision.plane, _z, true, &disc->center, disc->radius, cur_color, 1.0f / 64.0f);

			if (radius > 0.0f)
			{
				render_debug_circle(true, &collision.plane, _z, true, &disc->center, disc->radius + radius, cur_color, 1.0f / 64.0f);
			}
		}
		else
		{
			render_debug_sphere(true, &point, disc->radius, cur_color);

			if (radius > 0.0f)
			{
				render_debug_sphere(true, &point, disc->radius + radius, cur_color);
			}
		}
	}
}
