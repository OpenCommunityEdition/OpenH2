/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_moving_flying_vehicle_obstacle_avoidance.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/collision_bsp.h"
#include "physics/collision_model_definitions.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "\\prophets\\source\\ai\\actor_moving_flying_vehicle_obstacle_avoidance.cpp"

/* ---------- macros */

#define DEGREES_TO_RADIANS(angle) ((angle) * 0.01745329238474369f)

/* ---------- types */

struct vector_avoidance_ray
{
	real length;
	real_vector3d offset;
	real_vector3d divergence;
};

/* ---------- prototypes */

static void actor_move_avoidance_setup(vector_avoidance_data *avoidance_data);
static short actor_move_test_avoidance_vector(real width_scale, real length_scale, vector_avoidance_data *avoidance_data, vector_avoidance_ray const *avoidance_ray, real_point3d *ray_origin, real_vector3d *ray_direction, real *collision_t, byte *collision_timer);
static bool actor_move_vector_avoidance_find_direction(short direction_count, real_vector3d const *avoidance_directions, real const *avoidance_weights, real_vector3d const *direction_vector, real *approximate_direction_reference, real *approximate_weight_reference);

/* ---------- globals */

vector_avoidance_ray sense_rays[VECTOR_AVOIDANCE_NUMBER_OF_SENSE_RAYS];
real_vector3d avoidance_directions[VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS];
vector_avoidance_ray avoidance_rays[VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS][VECTOR_AVOIDANCE_NUMBER_OF_AVOID_RAYS];
static real const sense_ray_length = 1.0f;
static real const sense_ray_offset = 0.7f;
static real const sense_ray_divergence = DEGREES_TO_RADIANS(3.0f);
static real const sense_ray_offsets[VECTOR_AVOIDANCE_NUMBER_OF_SENSE_RAYS] = { 0.0f, 0.5f, 0.5f, 0.5f, 0.5f, 1.0f, 1.0f, 1.0f, 1.0f };
static real const sense_ray_divergences[VECTOR_AVOIDANCE_NUMBER_OF_SENSE_RAYS] = { 0.0f, 0.3f, 0.3f, 0.3f, 0.3f, 1.0f, 1.0f, 1.0f, 1.0f };
static real const sense_ray_angles[VECTOR_AVOIDANCE_NUMBER_OF_SENSE_RAYS] = { 0.0f, 0.0f, _pi / 2.0f, _pi, 3.0f * _pi / 2.0f, 0.0f, _pi / 2.0f, _pi, 3.0f * _pi / 2.0f };
static real const avoidance_ray_length = 0.7f;
static real const avoidance_ray_angles[VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS] = { 0.0f, 0.25f * _pi, 0.5f * _pi, 0.75f * _pi, _pi, 1.25f * _pi, 1.5f * _pi, 1.75f * _pi };
static real const avoidance_ray_offsets[VECTOR_AVOIDANCE_NUMBER_OF_AVOID_RAYS] = { 0.7f, 1.0f };
static real const avoidance_ray_divergence[VECTOR_AVOIDANCE_NUMBER_OF_AVOID_RAYS] = { DEGREES_TO_RADIANS(30.0f), DEGREES_TO_RADIANS(55.0f) };
static real const sense_ray_avoidance_weights[VECTOR_AVOIDANCE_NUMBER_OF_SENSE_RAYS][VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS] =
{
	{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
	{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
	{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
	{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
	{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
	{ -0.5f, -0.5f, 0.0f, 0.7f, 1.0f, 0.7f, 0.0f, -0.5f },
	{ 0.0f, -0.5f, -0.5f, -0.5f, 0.0f, 0.7f, 1.0f, 0.7f },
	{ 1.0f, 0.7f, 0.0f, -0.5f, -0.5f, -0.5f, 0.0f, 0.7f },
	{ 0.0f, 0.7f, 1.0f, 0.7f, 0.0f, -0.5f, -0.5f, -0.5f }
};
static real const avoid_ray_avoidance_weights[VECTOR_AVOIDANCE_NUMBER_OF_AVOID_RAYS] = { 0.8f, 1.2f };
static real const avoid_ray_adjacent_fractions[2] = { 0.8f, 0.5f };

/* ---------- public code */

void actor_move_transform_avoidance_vector(
	vector_avoidance_data *data,
	real_vector3d const *in_vector,
	real_vector3d *out_vector)
{
	*out_vector = *global_zero_vector3d;
	vector_from_line3d(out_vector, &data->forward, in_vector->i, out_vector);
	vector_from_line3d(out_vector, &data->left, in_vector->j, out_vector);
	vector_from_line3d(out_vector, &data->up, in_vector->k, out_vector);
}

void actor_move_initialize(void)
{
	for (short index = 0; index < (short)NUMBEROF(sense_rays); index++)
	{
		real sine_angle = sine(sense_ray_angles[index]);
		real cosine_angle = cosine(sense_ray_angles[index]);
		real sine_divergence = sine(sense_ray_divergence * sense_ray_divergences[index]);
		real cosine_divergence = cosine(sense_ray_divergence * sense_ray_divergences[index]);

		sense_rays[index].length = sense_ray_length;
		sense_rays[index].offset.i = 0.0f;
		sense_rays[index].offset.j = sense_ray_offset * sense_ray_offsets[index] * cosine_angle;
		sense_rays[index].offset.k = sense_ray_offset * sense_ray_offsets[index] * sine_angle;
		sense_rays[index].divergence.i = cosine_divergence;
		sense_rays[index].divergence.j = sine_divergence * cosine_angle;
		sense_rays[index].divergence.k = sine_divergence * sine_angle;
	}

	for (short ring_index = 0; ring_index < (short)NUMBEROF(avoidance_ray_offsets); ring_index++)
	{
		real sine_divergence = sine(avoidance_ray_divergence[ring_index]);
		real cosine_divergence = cosine(avoidance_ray_divergence[ring_index]);

		for (short index = 0; index < (short)NUMBEROF(avoidance_directions); index++)
		{
			real sine_angle = sine(avoidance_ray_angles[index]);
			real cosine_angle = cosine(avoidance_ray_angles[index]);

			avoidance_directions[index].i = 0.0f;
			avoidance_directions[index].j = cosine_angle;
			avoidance_directions[index].k = sine_angle;

			avoidance_rays[index][ring_index].length = avoidance_ray_length;
			scale_vector3d(&avoidance_directions[index], avoidance_ray_offsets[ring_index], &avoidance_rays[index][ring_index].offset);
			scale_vector3d(&avoidance_directions[index], sine_divergence, &avoidance_rays[index][ring_index].divergence);
			avoidance_rays[index][ring_index].divergence.i = cosine_divergence;
		}
	}
}

static void actor_move_avoidance_setup(vector_avoidance_data *avoidance_data)
{
	long object_indices[MAXIMUM_OBJECTS_PER_MAP];
	object_datum *object = object_get(avoidance_data->object_index);
	short avoid_object_count = objects_in_sphere(
		FLAG(_object_class_collideable),
		_object_mask_vehicle | _object_mask_scenery | _object_mask_machine,
		&object->object.location,
		&avoidance_data->origin,
		MAX(avoidance_ray_length, sense_ray_length) * avoidance_data->avoid_distance,
		object_indices,
		NUMBEROF(object_indices));
	short object_index_index;

	avoidance_data->avoidance_object_count = 0;

	for (object_index_index = 0; object_index_index < avoid_object_count; object_index_index++)
	{
		long avoid_object_index = object_indices[object_index_index];
		object_datum *avoid_object = object_get(avoid_object_index);

		if (avoid_object_index != NONE && avoid_object_index != avoidance_data->object_index)
		{
			object_definition *object_definition = object_definition_get(avoid_object->definition_index);

			if (object_definition->object.model.index != NONE)
			{
				s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);

				if (model_definition->collision_model.index != NONE)
				{
					collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, model_definition->collision_model.index);

					if (collision_model->pathfinding_spheres.count > 0)
					{
						real_matrix4x3 world_matrix;
						real_point3d bounding_sphere_center;
						real bounding_sphere_radius;
						real maximum_sphere_radius = 0.0f;
						short sphere_index;

						object_get_bounding_sphere(avoid_object_index, &bounding_sphere_center, &bounding_sphere_radius);
						object_get_world_matrix(avoid_object_index, &world_matrix);

						for (sphere_index = 0; sphere_index < collision_model->pathfinding_spheres.count; sphere_index++)
						{
							real_point3d transformed_center;
							real radius;
							real distance;
							collision_model_pathfinding_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&collision_model->pathfinding_spheres, sphere_index, collision_model_pathfinding_sphere);

							if (sphere->node_index != NONE)
							{
								real_matrix4x3 *node_matrix = object_get_node_matrix(avoid_object_index, sphere->node_index);

								matrix4x3_transform_point(node_matrix, &sphere->center, &transformed_center);
								radius = node_matrix->scale * sphere->radius;
							}
							else
							{
								matrix4x3_transform_point(&world_matrix, &sphere->center, &transformed_center);
								radius = world_matrix.scale * sphere->radius;
							}

							distance = distance2d((real_point2d *)&bounding_sphere_center, (real_point2d *)&transformed_center);
							maximum_sphere_radius = MAX(maximum_sphere_radius, distance + radius);
						}

						if (avoidance_data->avoidance_object_count < MAXIMUM_NUMBER_OF_AVOIDANCE_OBJECTS)
						{
							short cylinder_index = avoidance_data->avoidance_object_count++;

							avoidance_data->avoidance_objects[cylinder_index].object_index = avoid_object_index;
							avoidance_data->avoidance_objects[cylinder_index].width = maximum_sphere_radius;
							avoidance_data->avoidance_objects[cylinder_index].base = bounding_sphere_center;
							avoidance_data->avoidance_objects[cylinder_index].base.z -= bounding_sphere_radius - maximum_sphere_radius;
							avoidance_data->avoidance_objects[cylinder_index].height = MAX(0.0f, 2.0f * bounding_sphere_radius - 2.0f * maximum_sphere_radius);
						}
					}
				}
			}
		}
	}
}

static short actor_move_test_avoidance_vector(real width_scale, real length_scale, vector_avoidance_data *avoidance_data, vector_avoidance_ray const *avoidance_ray, real_point3d *ray_origin, real_vector3d *ray_direction, real *collision_t, byte *collision_timer)
{
	real_vector3d origin_offset;
	real_vector3d divergence_direction;
	short result = _actor_vector_avoidance_clear;

	match_assert(THIS_FILE, 281, avoidance_data && avoidance_ray);
	match_assert(THIS_FILE, 282, ray_origin && ray_direction);
	match_assert(THIS_FILE, 283, collision_t);

	*collision_t = REAL_MAX;

	origin_offset = *global_zero_vector3d;
	vector_from_line3d(&origin_offset, &avoidance_data->forward, length_scale * avoidance_ray->offset.i, &origin_offset);
	vector_from_line3d(&origin_offset, &avoidance_data->left, width_scale * avoidance_ray->offset.j, &origin_offset);
	vector_from_line3d(&origin_offset, &avoidance_data->up, width_scale * avoidance_ray->offset.k, &origin_offset);

	divergence_direction = *global_zero_vector3d;
	vector_from_line3d(&divergence_direction, &avoidance_data->forward, length_scale * avoidance_ray->divergence.i, &divergence_direction);
	vector_from_line3d(&divergence_direction, &avoidance_data->left, width_scale * avoidance_ray->divergence.j, &divergence_direction);
	vector_from_line3d(&divergence_direction, &avoidance_data->up, width_scale * avoidance_ray->divergence.k, &divergence_direction);

	point_from_line3d(&avoidance_data->origin, &origin_offset, (avoidance_data->avoid_width), ray_origin);
	scale_vector3d(&divergence_direction, avoidance_ray->length * avoidance_data->avoid_distance, ray_direction);

	{
		collision_bsp_test_vector_result collision_result;
		real_vector3d vector_to_origin;
		bool collided;

		vector_from_points3d(&avoidance_data->origin, ray_origin, &vector_to_origin);
		collided = collision_bsp_test_vector(
			FLAG(_collision_bsp_test_front_facing_surfaces_bit) | FLAG(_collision_bsp_test_back_facing_surfaces_bit),
			avoidance_data->bsp,
			0,
			NULL,
			&avoidance_data->origin,
			&vector_to_origin,
			1.0f,
			&collision_result);

		if (collided)
		{
			result = _actor_vector_avoidance_obstructed_structure;
			*collision_t = 0.0f;
		}
		else
		{
			collided = collision_bsp_test_vector(
				FLAG(_collision_bsp_test_front_facing_surfaces_bit) | FLAG(_collision_bsp_test_back_facing_surfaces_bit),
				avoidance_data->bsp,
				0,
				NULL,
				ray_origin,
				ray_direction,
				1.0f,
				&collision_result);

			if (collided)
			{
				result = _actor_vector_avoidance_obstructed_structure;
				*collision_t = collision_result.t;
			}
		}
	}

	for (short object_index = 0; object_index < avoidance_data->avoidance_object_count; object_index++)
	{
		vehicle_avoidance_cylinder *avoidance_object = &avoidance_data->avoidance_objects[object_index];
		real_vector3d dummy_normal;
		real intersect_t;
		bool collided;

		if (avoidance_object->height == 0.0f || avoidance_object->width == 0.0f)
		{
			collided = false;
		}
		else
		{
			collided = pill_test_vector3d(&avoidance_object->base, avoidance_object->height, avoidance_object->width, ray_origin, ray_direction, &intersect_t, &dummy_normal);
		}

		if (collided)
		{
			if (intersect_t < *collision_t)
			{
				result = _actor_vector_avoidance_obstructed_object;
				*collision_t = intersect_t;
			}
		}
	}

	if (collision_timer)
	{
		if (result > _actor_vector_avoidance_clear)
		{
			*collision_timer = 0;
		}
		else if (*collision_timer < UNSIGNED_CHAR_MAX)
		{
			*collision_timer += 1;
		}
	}

	return result;
}

static bool actor_move_vector_avoidance_find_direction(short direction_count, real_vector3d const *avoidance_directions, real const *avoidance_weights, real_vector3d const *direction_vector, real *approximate_direction_reference, real *approximate_weight_reference)
{
	bool found = false;
	short last_direction_index = direction_count - 1;
	real_vector3d temp_vector;
	real last_cross_product;
	real cross_product;
	short direction_index;

	cross_product3d(&avoidance_directions[last_direction_index], direction_vector, &temp_vector);
	last_cross_product = temp_vector.i;

	for (direction_index = 0; direction_index < direction_count; direction_index++)
	{
		cross_product3d(&avoidance_directions[direction_index], direction_vector, &temp_vector);
		cross_product = temp_vector.i;

		if (cross_product * last_cross_product <= 0.0f && dot_product3d(&avoidance_directions[direction_index], direction_vector) > 0.0f)
		{
			real next_direction = direction_index == 0 ? direction_count : direction_index;

			*approximate_direction_reference = ((real)last_direction_index * cross_product - last_cross_product * next_direction) / (cross_product - last_cross_product);
			*approximate_weight_reference = (cross_product * avoidance_weights[last_direction_index] - last_cross_product * avoidance_weights[direction_index]) / (cross_product - last_cross_product);
			found = true;
			break;
		}

		last_cross_product = cross_product;
		last_direction_index = direction_index;
	}

	return found;
}

void actor_move_vector_avoidance(long actor_index, real width_scale, real length_scale, real_vector3d const *movement_direction, real_vector3d *avoidance_rotation, real *emergency_amount)
{
	actor_datum *actor = actor_get(actor_index);
	real_vector3d rotation_vector = *global_zero_vector3d;
	real rotation_emergency = 0.0f;
	long object_index = actor->input.vehicle_index != NONE ? actor->input.vehicle_index : actor->meta.unit_index;

	match_assert(THIS_FILE, 432, avoidance_rotation && emergency_amount);

	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		real avoidance_weights[VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS];
		real best_avoidance_weight;
		bool avoiding = false;
		vector_avoidance_data avoidance_data;
		short best_avoidance_direction;
		real sense_rays_obstruction;

#ifdef DEBUG
		ai_debug.vector_avoidance.actor_index = actor_index;
		ai_debug.vector_avoidance.time = game_time_get();
#endif

		avoidance_data.structure = global_structure_bsp_get();
		avoidance_data.bsp = global_collision_bsp_get();
		avoidance_data.object_index = object_index;
		object_get_origin(avoidance_data.object_index, &avoidance_data.origin);
		avoidance_data.forward = object->object.forward;
		avoidance_data.up = object->object.up;
		cross_product3d(&object->object.up, &object->object.forward, &avoidance_data.left);
		avoidance_data.avoid_distance = 12.0f;
		avoidance_data.avoid_width = 1.0f;
		actor_move_avoidance_setup(&avoidance_data);

		sense_rays_obstruction = 0.0f;
		csmemset(avoidance_weights, 0, sizeof(avoidance_weights));

		if (actor->control.vector_avoidance_current_direction >= 0 && actor->control.vector_avoidance_current_direction < VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS)
		{
			short current_direction = actor->control.vector_avoidance_current_direction;
			short next_index = (current_direction + 1) % VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS;
			short next2_index = (current_direction + 2) % VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS;
			short prev_index = (current_direction + 7) % VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS;
			short prev2_index = (current_direction + 6) % VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS;

			avoidance_weights[current_direction] += 0.4f;
			avoidance_weights[next_index] += avoid_ray_adjacent_fractions[0] * 0.4f;
			avoidance_weights[next2_index] += avoid_ray_adjacent_fractions[1] * 0.4f;
			avoidance_weights[prev_index] += avoid_ray_adjacent_fractions[0] * 0.4f;
			avoidance_weights[prev2_index] += avoid_ray_adjacent_fractions[1] * 0.4f;
		}

		for (short sense_ray_index = 0; sense_ray_index < VECTOR_AVOIDANCE_NUMBER_OF_SENSE_RAYS; sense_ray_index++)
		{
			real sense_ray_t;
			real_point3d ray_origin;
			real_vector3d ray_direction;
			short sense_ray_result = actor_move_test_avoidance_vector(width_scale, length_scale, &avoidance_data, &sense_rays[sense_ray_index], &ray_origin, &ray_direction, &sense_ray_t, NULL);

#ifdef DEBUG
			ai_debug.vector_avoidance.sense_ray_origin[sense_ray_index] = ray_origin;
			ai_debug.vector_avoidance.sense_ray_direction[sense_ray_index] = ray_direction;
			ai_debug.vector_avoidance.sense_ray_result[sense_ray_index] = sense_ray_result;
			ai_debug.vector_avoidance.sense_ray_t[sense_ray_index] = sense_ray_t;
#endif

			if (sense_ray_result > _actor_vector_avoidance_clear)
			{
				for (short direction_index = 0; direction_index < VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS; direction_index++)
				{
					real obstruction = (1.0f - sense_ray_t) * 2.0f;

					obstruction = MIN(obstruction, 1.0f);
					avoidance_weights[direction_index] += obstruction * sense_ray_avoidance_weights[sense_ray_index][direction_index];
				}

				sense_rays_obstruction = MAX(sense_rays_obstruction, 1.0f - sense_ray_t);
			}
		}

		for (short direction_index = 0; direction_index < VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS; direction_index++)
		{
			short avoid_ray_result[VECTOR_AVOIDANCE_NUMBER_OF_AVOID_RAYS];
			real avoid_ray_t[VECTOR_AVOIDANCE_NUMBER_OF_AVOID_RAYS];
			short ring_index;
			bool obstructed;
			real direction_weight;

			for (ring_index = 0; ring_index < VECTOR_AVOIDANCE_NUMBER_OF_AVOID_RAYS; ring_index++)
			{
				real_point3d ray_origin;
				real_vector3d ray_direction;

				avoid_ray_result[ring_index] = actor_move_test_avoidance_vector(
					1.0f,
					1.0f,
					&avoidance_data,
					&avoidance_rays[direction_index][ring_index],
					&ray_origin,
					&ray_direction,
					&avoid_ray_t[ring_index],
					&actor->control.vector_avoidance_clear_times[direction_index][ring_index]);

#ifdef DEBUG
				ai_debug.vector_avoidance.avoid_ray_origin[direction_index][ring_index] = ray_origin;
				ai_debug.vector_avoidance.avoid_ray_direction[direction_index][ring_index] = ray_direction;
				ai_debug.vector_avoidance.avoid_ray_result[direction_index][ring_index] = avoid_ray_result[ring_index];
				ai_debug.vector_avoidance.avoid_ray_t[direction_index][ring_index] = avoid_ray_t[ring_index];
#endif
			}

			obstructed = false;
			direction_weight = 0.0f;

			for (ring_index = VECTOR_AVOIDANCE_NUMBER_OF_AVOID_RAYS - 1; ring_index >= 0; ring_index--)
			{
				if (avoid_ray_result[ring_index] == _actor_vector_avoidance_clear)
				{
					real clear_fraction = 1.0f;

					if (obstructed)
					{
					}
					else
					{
						if (actor->control.vector_avoidance_clear_times[direction_index][ring_index] < 45)
						{
							clear_fraction = 0.0f;
						}
						else
						{
							clear_fraction = 1.0f - 45.0f / (real)actor->control.vector_avoidance_clear_times[direction_index][ring_index];
						}

						clear_fraction = PIN(clear_fraction, 0.0f, 1.0f);
					}

					clear_fraction *= 0.4f;
					direction_weight += clear_fraction * avoid_ray_avoidance_weights[ring_index];
				}
				else
				{
					real obstruction = (1.0f - avoid_ray_t[ring_index]) * 2.0f;

					obstruction = MIN(obstruction, 1.0f);
					direction_weight -= obstruction * avoid_ray_avoidance_weights[ring_index];
					obstructed = true;
				}
			}

			{
				short next_index = (direction_index + 1) % VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS;
				short next2_index = (direction_index + 2) % VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS;
				short prev_index = (direction_index + 7) % VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS;
				short prev2_index = (direction_index + 6) % VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS;

				avoidance_weights[direction_index] += direction_weight;
				avoidance_weights[next_index] += avoid_ray_adjacent_fractions[0] * direction_weight;
				avoidance_weights[next2_index] += avoid_ray_adjacent_fractions[1] * direction_weight;
				avoidance_weights[prev_index] += avoid_ray_adjacent_fractions[0] * direction_weight;
				avoidance_weights[prev2_index] += avoid_ray_adjacent_fractions[1] * direction_weight;
			}
		}

		{
			real turn_speed = magnitude3d(&object->object.angular_velocity);

#ifdef DEBUG
			ai_debug.vector_avoidance.turn_valid = false;
#endif

			if (turn_speed > 0.02f)
			{
				real bonus_amount = (turn_speed - 0.02f) / 0.08f;
				real_vector3d turn_direction_in_vector_space;
				real turn_direction_approximation;
				real turn_avoidance_weight_approximation;
				bool direction_valid = false;

				bonus_amount = 0.8f * MIN(bonus_amount, 1.0f);
				turn_direction_in_vector_space.i = 0.0f;
				turn_direction_in_vector_space.j = dot_product3d(&avoidance_data.up, &object->object.angular_velocity);
				turn_direction_in_vector_space.k = -dot_product3d(&avoidance_data.left, &object->object.angular_velocity);

				if (normalize3d(&turn_direction_in_vector_space) > 0.0f)
				{
					direction_valid = actor_move_vector_avoidance_find_direction(
						VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS,
						avoidance_directions,
						avoidance_weights,
						&turn_direction_in_vector_space,
						&turn_direction_approximation,
						&turn_avoidance_weight_approximation);
				}

				if (direction_valid && turn_avoidance_weight_approximation > 0.5f)
				{
					for (short direction_index = 0; direction_index < VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS; direction_index++)
					{
						real projection = dot_product3d(&turn_direction_in_vector_space, &avoidance_directions[direction_index]);

						if (projection < 0.0f)
						{
							avoidance_weights[direction_index] += bonus_amount * projection;
						}
					}
				}
				else
				{
					bonus_amount = 0.0f;
				}

#ifdef DEBUG
				ai_debug.vector_avoidance.turn_valid = true;
				ai_debug.vector_avoidance.turn_weight = bonus_amount;
				ai_debug.vector_avoidance.turn_speed = turn_speed;
				ai_debug.vector_avoidance.turn_direction = turn_direction_in_vector_space;
				ai_debug.vector_avoidance.turn_avoidance_weight_approximation = turn_avoidance_weight_approximation;
#endif
			}
		}

		best_avoidance_weight = -REAL_MAX;
		best_avoidance_direction = NONE;

		for (short direction_index = 0; direction_index < VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS; direction_index++)
		{
			if (avoidance_weights[direction_index] > best_avoidance_weight)
			{
				best_avoidance_weight = avoidance_weights[direction_index];
				best_avoidance_direction = direction_index;
			}
		}

		match_assert(THIS_FILE, 688, (best_avoidance_direction >= 0) && (best_avoidance_direction < VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS));

#ifdef DEBUG
		csmemcpy(ai_debug.vector_avoidance.avoidance_weights, avoidance_weights, sizeof(avoidance_weights));
#endif

		{
			real_vector3d movement_vector = *movement_direction;
			real turn_angle_cosine = 1.0f;
			real_vector3d movement_in_vector_space = *global_zero_vector3d;
			real movement_direction_approximation = 0.0f;
			real movement_avoidance_weight_approximation = 0.0f;

			if (normalize3d(&movement_vector) > 0.0f)
			{
				turn_angle_cosine = dot_product3d(&avoidance_data.forward, &movement_vector);
				movement_in_vector_space.i = 0.0f;
				movement_in_vector_space.j = dot_product3d(&avoidance_data.left, &movement_vector);
				movement_in_vector_space.k = dot_product3d(&avoidance_data.up, &movement_vector);

				if (normalize3d(&movement_in_vector_space) > 0.0f)
				{
					actor_move_vector_avoidance_find_direction(
						VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS,
						avoidance_directions,
						avoidance_weights,
						&movement_in_vector_space,
						&movement_direction_approximation,
						&movement_avoidance_weight_approximation);
				}
			}

			match_assert(THIS_FILE, 719, (movement_direction_approximation >= 0) && (movement_direction_approximation <= ((real) VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS)));

#ifdef DEBUG
			ai_debug.vector_avoidance.forward = avoidance_data.forward;
			ai_debug.vector_avoidance.movement_direction = *movement_direction;
			ai_debug.vector_avoidance.best_avoidance_weight = best_avoidance_weight;
			ai_debug.vector_avoidance.best_avoidance_direction = best_avoidance_direction;
			ai_debug.vector_avoidance.movement_direction_approximation = movement_direction_approximation;
			ai_debug.vector_avoidance.movement_avoidance_weight_approximation = movement_avoidance_weight_approximation;
#endif

			{
				real danger_amount = best_avoidance_weight - movement_avoidance_weight_approximation;
				bool turn_sharply = false;
				real obstruction_emergency;

				if (sense_rays_obstruction > 0.6f)
				{
					obstruction_emergency = 1.0f + MIN(1.0f, (sense_rays_obstruction - 0.6f) / (1.0f - 0.6f));
				}
				else
				{
					obstruction_emergency = MIN(1.0f, sense_rays_obstruction / 0.3f);
				}

#ifdef DEBUG
				ai_debug.vector_avoidance.forward_projection = turn_angle_cosine;
				ai_debug.vector_avoidance.avoidance_weight_difference = danger_amount;
#endif

				if (turn_angle_cosine < -0.2f)
				{
					if (actor->control.vector_avoidance_sharp_turn_timer != NONE && actor->control.vector_avoidance_sharp_turn_timer < 90)
					{
						turn_sharply = true;
#ifdef DEBUG
						if (turn_sharply)
						{
							ai_debug.vector_avoidance.decision = _vector_avoidance_decision_sharp_continue;
						}
#endif
					}
					else if (magnitude_squared3d(&object->object.angular_velocity) > 0.05f * 0.05f)
					{
						turn_sharply = danger_amount > 2.0f && best_avoidance_weight > 2.0f;
#ifdef DEBUG
						if (turn_sharply)
						{
							ai_debug.vector_avoidance.decision = _vector_avoidance_decision_sharp_change_direction;
						}
#endif
					}
					else
					{
						turn_sharply = obstruction_emergency > 0.5f;
#ifdef DEBUG
						if (turn_sharply)
						{
							ai_debug.vector_avoidance.decision = _vector_avoidance_decision_sharp_new_turn;
						}
#endif
					}
				}

				if (turn_sharply)
				{
					if (actor->control.vector_avoidance_sharp_turn_timer == NONE)
					{
						actor->control.vector_avoidance_sharp_turn_timer = 0;
					}
					else
					{
						actor->control.vector_avoidance_sharp_turn_timer += 1;
					}
				}
				else
				{
					actor->control.vector_avoidance_sharp_turn_timer = NONE;
				}

				if (turn_sharply)
				{
					real_vector3d worldspace_best_direction;
					real_vector3d rotation_axis;

					actor_move_transform_avoidance_vector(&avoidance_data, &avoidance_directions[best_avoidance_direction], &worldspace_best_direction);
					cross_product3d(movement_direction, &worldspace_best_direction, &rotation_axis);

					if (normalize3d(&rotation_axis) > 0.0f)
					{
						real rotation_angle = angle_between_vectors3d(movement_direction, &worldspace_best_direction);

						scale_vector3d(&rotation_axis, rotation_angle, &rotation_vector);
					}

					rotation_emergency = (2.0f - movement_avoidance_weight_approximation) / 2.0f;
					rotation_emergency = PIN(rotation_emergency - 0.5f, 0.0f, 1.0f);
					rotation_emergency = MAX(rotation_emergency, obstruction_emergency);
					avoiding = true;
				}
				else if (turn_angle_cosine < 0.5f)
				{
					if (danger_amount > 1.3f)
					{
						real direction_cosangle = dot_product3d(&movement_in_vector_space, &avoidance_directions[best_avoidance_direction]);

						if (direction_cosangle > 0.5f)
						{
							real roll_angle;
							real_vector3d cross_vector;

							rotation_emergency = danger_amount / 1.3f - 0.5f;
							rotation_emergency = PIN(rotation_emergency, 0.0f, 1.0f);
							rotation_emergency = MAX(rotation_emergency, obstruction_emergency);
							roll_angle = (_pi / 3.0f) * rotation_emergency;
							cross_product3d(&avoidance_directions[best_avoidance_direction], &movement_in_vector_space, &cross_vector);

							if (cross_vector.i > 0.0f)
							{
								roll_angle = -roll_angle;
							}

							scale_vector3d(&avoidance_data.forward, roll_angle, &rotation_vector);
							avoiding = true;
#ifdef DEBUG
							ai_debug.vector_avoidance.decision = _vector_avoidance_decision_sign_rotated;
							ai_debug.vector_avoidance.rotation_angle = roll_angle;
#endif
						}
#ifdef DEBUG
						else
						{
							ai_debug.vector_avoidance.decision = _vector_avoidance_decision_sign_too_far;
							ai_debug.vector_avoidance.direction_cosangle = direction_cosangle;
						}
#endif
					}
#ifdef DEBUG
					else
					{
						ai_debug.vector_avoidance.decision = _vector_avoidance_decision_sign_no_danger;
					}
#endif
				}
				else if (sense_rays_obstruction > 0.0f)
				{
					real rotation_angle = 0.0f;

					rotation_emergency = obstruction_emergency;
					rotation_vector = *global_zero_vector3d;
					vector_from_line3d(&rotation_vector, &avoidance_data.left, -avoidance_directions[best_avoidance_direction].k, &rotation_vector);
					vector_from_line3d(&rotation_vector, &avoidance_data.up, avoidance_directions[best_avoidance_direction].j, &rotation_vector);

					if (normalize3d(&rotation_vector) > 0.0f)
					{
						rotation_angle = (_pi / 3.0f) * obstruction_emergency;
						scale_vector3d(&rotation_vector, rotation_angle, &rotation_vector);
					}

					avoiding = true;
#ifdef DEBUG
					ai_debug.vector_avoidance.decision = _vector_avoidance_decision_sensed;
					ai_debug.vector_avoidance.turn_rotation_angle = rotation_angle;
					ai_debug.vector_avoidance.maximum_obstruction = sense_rays_obstruction;
#endif
				}
#ifdef DEBUG
				else
				{
					ai_debug.vector_avoidance.decision = _vector_avoidance_decision_clear;
				}
#endif
			}
		}

#ifdef DEBUG
		ai_debug.vector_avoidance.sharp_turn = avoiding;
#endif

		if (avoiding)
		{
			actor->control.vector_avoidance_current_direction = best_avoidance_direction;
		}
		else
		{
			actor->control.vector_avoidance_current_direction = NONE;
		}

#ifdef DEBUG
		ai_debug.vector_avoidance.avoidance_data = avoidance_data;
		ai_debug.vector_avoidance.avoidance_rotation = rotation_vector;
		ai_debug.vector_avoidance.emergency_amount = rotation_emergency;
#endif
	}

	*avoidance_rotation = rotation_vector;
	*emergency_amount = rotation_emergency;
}

void actor_move_get_avoidance_direction(vector_avoidance_data *data, real direction, real_vector3d *out_vector)
{
	real angle = REAL_MAX;
	real_vector3d vectorspace_direction;
	short direction_index;

	if (direction < 0.0f || direction >= (real)VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS)
	{
		direction = 0.0f;
	}

	for (direction_index = 0; direction_index < VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS; direction_index++)
	{
		if ((real)direction_index + 1.0f > direction)
		{
			real fraction = direction - (real)direction_index;
			real next_angle;

			angle = avoidance_ray_angles[direction_index];
			next_angle = direction_index == VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS - 1 ? avoidance_ray_angles[0] : avoidance_ray_angles[direction_index + 1];
			angle = next_angle * fraction + (1.0f - fraction) * angle;
			break;
		}
	}

	if (angle == REAL_MAX)
	{
		angle = 0.0f;
		error(_error_silent, "warning: actor_move_get_avoidance_vector couldn't find out-of-bounds direction %.4f", direction);
	}

	match_assert(THIS_FILE, 986, (angle >= 0.0f) && (angle < _full_circle));

	set_real_vector3d(&vectorspace_direction, 0.0f, cosine(angle), sine(angle));
	actor_move_transform_avoidance_vector(data, &vectorspace_direction, out_vector);
}
