/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_compute_orientations.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "animations/codecs/compression_tools.h"
#include "math/real_math.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "..\\animations\\codecs\\compression_tools.cpp"

enum
{
	MAXIMUM_NODE_CORRECTION_ITERATIONS = 16,
	NUMBER_OF_POINTS_PER_NODE_BOUNDS = 8
};

#define DEFAULT_NODE_RADIUS 0.5f
#define MINIMUM_NODE_CORRECTION_ANGLE 0.0001f
#define MAXIMUM_NODE_CORRECTION_ANGLE 0.25f
#define MINIMUM_DISTANCE_SQUARED (0.0001f * 0.0001f)
static real const k_minimum_node_tolerance = 0.001f;
static real const k_maximum_node_tolerance = 0.05f;

/* ---------- prototypes */

static void compute_world_orientation(c_model_animation_graph const *graph, long node_index, real_orientation const *local, real_orientation *world);
static bool rotate_node_toward_point(c_model_animation_graph const *graph, c_animation_data const *animation_data, long node_index, long end_node_index, real_point3d const *target, real_orientation *local, real_orientation *world);
static long count_child_nodes(c_model_animation_graph const *graph, long node_index);
static long find_rotated_parent_node(c_model_animation_graph const *graph, c_animation_data const *animation_data, long node_index);
static bool move_node_to_point(c_model_animation_graph const *graph, c_animation_data const *animation_data, long root_node_index, long end_node_index, real_point3d const *target, real_orientation *local, real_orientation *world);
static bool correct_node_position(c_model_animation_graph const *graph, c_animation_data const *animation_data, s_compression_workspace *workspace, long frame_index, long root_node_index, long node_index);
static void correct_rotations(c_model_animation_graph const *graph, c_animation_data const *animation_data, s_compression_workspace *workspace, long frame_index, long root_node_index, long node_index);
static void correct_translations(c_model_animation_graph const *graph, c_animation_data const *animation_data, s_compression_workspace *workspace, long frame_index, long root_node_index, long node_index);
static bool correct_scales(c_model_animation_graph const *graph, c_animation_data const *animation_data, s_compression_workspace *workspace, long frame_index, long root_node_index, long node_index);
static void limit_tolerance_by_node_motion(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace *workspace, long node_index, long frame_index);
static void compute_frame_tolerance(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace *workspace, long node_index, long frame_index);

/* ---------- public code */

static void compute_world_orientation(c_model_animation_graph const *graph, long node_index, real_orientation const *local, real_orientation *world)
{
	animation_graph_node const *node = graph->get_node(node_index);
	long parent_node_index = node->parent_node_index;

	if (parent_node_index != NONE)
	{
		orientations_multiply(&world[parent_node_index], &local[node_index], &world[node_index]);
		quaternion_normalize(&world[node_index].rotation);
	}
	else
	{
		world[node_index] = local[node_index];
	}
}

void compute_world_orientations(c_model_animation_graph const *graph, long node_index, real_orientation const *local, real_orientation *world)
{
	match_assert(THIS_FILE, 57, graph);
	match_assert(THIS_FILE, 58, local);
	match_assert(THIS_FILE, 59, world);

	animation_graph_node const *node = graph->get_node(node_index);

	compute_world_orientation(graph, node_index, local, world);

	long child_node_index = node->first_child_node_index;

	while (child_node_index != NONE)
	{
		compute_world_orientations(graph, child_node_index, local, world);

		animation_graph_node const *child_node = graph->get_node(child_node_index);
		child_node_index = child_node->next_sibling_node_index;
	}
}

/* negates rotations where it is needed for the short way from each frame to the next one */
void make_rotations_continuous(c_model_animation_graph const *graph, c_model_animation const *animation, long node_index, s_compression_frame_set *compression_frame_set)
{
	match_assert(THIS_FILE, 83, compression_frame_set);

	long frame_count = animation->frame_count;

	for (long frame_index = 1; frame_index < frame_count; frame_index++)
	{
		real_quaternion const *previous_rotation = &compression_frame_set->frames[frame_index - 1][node_index].rotation;
		real_quaternion *rotation = &compression_frame_set->frames[frame_index][node_index].rotation;

		real dot_result = quaternions_dot(previous_rotation, rotation);

		if (dot_result < 0.0f)
		{
			rotation->v.i = -rotation->v.i;
			rotation->v.j = -rotation->v.j;
			rotation->v.k = -rotation->v.k;
			rotation->w = -rotation->w;
		}
	}
}

s_compression_workspace *new_compression_workspace(c_model_animation_graph const *graph, c_model_animation const *animation)
{
	match_assert(THIS_FILE, 106, graph);
	match_assert(THIS_FILE, 107, animation);

	long node_count = graph->get_node_count();
	long frame_count = animation->frame_count;
	long node_index;
	long frame_index;
	s_compression_workspace *workspace = new s_compression_workspace;

	workspace->node_orientations = new real_orientation[frame_count];
	workspace->tolerances = new real[frame_count];
	workspace->reference_local.frames = new real_orientation *[frame_count];
	workspace->local.frames = new real_orientation *[frame_count];
	workspace->reference_world.frames = new real_orientation *[frame_count];
	workspace->world.frames = new real_orientation *[frame_count];

	for (frame_index = 0; frame_index < frame_count; frame_index++)
	{
		workspace->reference_local.frames[frame_index] = new real_orientation[node_count];
		workspace->local.frames[frame_index] = new real_orientation[node_count];
		workspace->reference_world.frames[frame_index] = new real_orientation[node_count];
		workspace->world.frames[frame_index] = new real_orientation[node_count];
	}

	for (frame_index = 0; frame_index < frame_count; frame_index++)
	{
		real_orientation *orientations = workspace->reference_local.frames[frame_index];

		for (node_index = 0; node_index < node_count; node_index++)
		{
			s_additional_node_data const *additional_node_data = graph->get_additional_node_data(node_index);

			if (additional_node_data)
			{
				orientations[node_index] = additional_node_data->default_orientation;
			}
			else
			{
				orientations[node_index] = *global_identity_orientation;
			}
		}

		c_animation_data animation_data;

		animation->get_local_animation_data(&animation_data);

		if (animation_data.contains_default_data())
		{
			compute_default_node_orientations_from_buffer(animation, &animation_data, (s_animation_codec_header const *)animation_data.get_default_data(), frame_index, node_count, orientations);
		}

		if (animation_data.contains_uncompressed_data())
		{
			compute_base_node_orientations_from_buffer(animation, &animation_data, (s_animation_codec_header const *)animation_data.get_uncompressed_data(), frame_index, node_count, orientations);
		}
	}

	for (node_index = 0; node_index < node_count; node_index++)
	{
		make_rotations_continuous(graph, animation, node_index, &workspace->reference_local);
	}

	for (frame_index = 0; frame_index < frame_count; frame_index++)
	{
		compute_world_orientations(graph, 0, workspace->reference_local.frames[frame_index], workspace->reference_world.frames[frame_index]);
	}

	for (frame_index = 0; frame_index < frame_count; frame_index++)
	{
		for (node_index = 0; node_index < node_count; node_index++)
		{
			workspace->local.frames[frame_index][node_index] = workspace->reference_local.frames[frame_index][node_index];
			workspace->world.frames[frame_index][node_index] = workspace->reference_world.frames[frame_index][node_index];
		}
	}

	return workspace;
}

void delete_compression_workspace(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace *workspace)
{
	match_assert(THIS_FILE, 219, graph);
	match_assert(THIS_FILE, 220, animation);
	match_assert(THIS_FILE, 221, workspace);

	long frame_count = animation->frame_count;

	for (long frame_index = 0; frame_index < frame_count; frame_index++)
	{
		delete[] workspace->reference_local.frames[frame_index];
		delete[] workspace->local.frames[frame_index];
		delete[] workspace->reference_world.frames[frame_index];
		delete[] workspace->world.frames[frame_index];
	}

	delete[] workspace->reference_local.frames;
	delete[] workspace->local.frames;
	delete[] workspace->reference_world.frames;
	delete[] workspace->world.frames;
	delete[] workspace->node_orientations;
	delete[] workspace->tolerances;
}

/* the largest squared distance between the corners of a node's bounds in both orientations */
real compute_node_error_squared(c_model_animation_graph const *graph, long node_index, real_orientation const *orientation, real_orientation const *reference)
{
	real_point3d source_point[NUMBER_OF_POINTS_PER_NODE_BOUNDS];
	real_point3d result_a[NUMBER_OF_POINTS_PER_NODE_BOUNDS];
	real_point3d result_b[NUMBER_OF_POINTS_PER_NODE_BOUNDS];
	s_additional_node_data const *additional_node_data = graph->get_additional_node_data(node_index);

	if (additional_node_data)
	{
		set_real_point3d(&source_point[0], additional_node_data->min_corner.x, additional_node_data->min_corner.y, additional_node_data->min_corner.z);
		set_real_point3d(&source_point[1], additional_node_data->min_corner.x, additional_node_data->min_corner.y, additional_node_data->max_corner.z);
		set_real_point3d(&source_point[2], additional_node_data->min_corner.x, additional_node_data->max_corner.y, additional_node_data->min_corner.z);
		set_real_point3d(&source_point[3], additional_node_data->min_corner.x, additional_node_data->max_corner.y, additional_node_data->max_corner.z);
		set_real_point3d(&source_point[4], additional_node_data->max_corner.x, additional_node_data->min_corner.y, additional_node_data->min_corner.z);
		set_real_point3d(&source_point[5], additional_node_data->max_corner.x, additional_node_data->min_corner.y, additional_node_data->max_corner.z);
		set_real_point3d(&source_point[6], additional_node_data->max_corner.x, additional_node_data->max_corner.y, additional_node_data->min_corner.z);
		set_real_point3d(&source_point[7], additional_node_data->max_corner.x, additional_node_data->max_corner.y, additional_node_data->max_corner.z);
	}
	else
	{
		set_real_point3d(&source_point[0], -DEFAULT_NODE_RADIUS, -DEFAULT_NODE_RADIUS, -DEFAULT_NODE_RADIUS);
		set_real_point3d(&source_point[1], -DEFAULT_NODE_RADIUS, -DEFAULT_NODE_RADIUS, DEFAULT_NODE_RADIUS);
		set_real_point3d(&source_point[2], -DEFAULT_NODE_RADIUS, DEFAULT_NODE_RADIUS, -DEFAULT_NODE_RADIUS);
		set_real_point3d(&source_point[3], -DEFAULT_NODE_RADIUS, DEFAULT_NODE_RADIUS, DEFAULT_NODE_RADIUS);
		set_real_point3d(&source_point[4], DEFAULT_NODE_RADIUS, -DEFAULT_NODE_RADIUS, -DEFAULT_NODE_RADIUS);
		set_real_point3d(&source_point[5], DEFAULT_NODE_RADIUS, -DEFAULT_NODE_RADIUS, DEFAULT_NODE_RADIUS);
		set_real_point3d(&source_point[6], DEFAULT_NODE_RADIUS, DEFAULT_NODE_RADIUS, -DEFAULT_NODE_RADIUS);
		set_real_point3d(&source_point[7], DEFAULT_NODE_RADIUS, DEFAULT_NODE_RADIUS, DEFAULT_NODE_RADIUS);
	}

	real error_squared = 0.0f;
	real_matrix4x3 test_matrix;
	real_matrix4x3 reference_matrix;

	matrix4x3_from_orientation(&test_matrix, orientation);
	matrix4x3_from_orientation(&reference_matrix, reference);

	for (long point_index = 0; point_index < NUMBER_OF_POINTS_PER_NODE_BOUNDS; point_index++)
	{
		matrix4x3_transform_point(&test_matrix, &source_point[point_index], &result_a[point_index]);
		matrix4x3_transform_point(&reference_matrix, &source_point[point_index], &result_b[point_index]);

		real distance_squared = distance_squared3d(&result_a[point_index], &result_b[point_index]);

		error_squared = MAX(error_squared, distance_squared);
	}

	return error_squared;
}

/* the largest error of the last nodes of all chains that begin at this node */
real compute_chain_error_squared(c_model_animation_graph const *graph, long node_index, real_orientation const *world, real_orientation const *reference)
{
	match_assert(THIS_FILE, 301, graph);
	match_assert(THIS_FILE, 302, world);
	match_assert(THIS_FILE, 303, reference);

	animation_graph_node const *node = graph->get_node(node_index);
	long child_node_index = node->first_child_node_index;
	real error_squared = 0.0f;

	if (child_node_index == NONE)
	{
		error_squared = compute_node_error_squared(graph, node_index, &world[node_index], &reference[node_index]);
	}
	else
	{
		while (child_node_index != NONE)
		{
			real child_error_squared = compute_chain_error_squared(graph, child_node_index, world, reference);

			error_squared = MAX(error_squared, child_error_squared);

			animation_graph_node const *child_node = graph->get_node(child_node_index);
			child_node_index = child_node->next_sibling_node_index;
		}
	}

	return error_squared;
}

/* whether the interpolated frames between two keys are near enough to the original */
bool interpolated_frames_within_tolerance(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace *workspace, long node_index, long key_time_a, long key_time_b, unsigned long correction_flags)
{
	match_assert(THIS_FILE, 343, graph);
	match_assert(THIS_FILE, 344, animation);
	match_assert(THIS_FILE, 345, workspace);

	bool adjacent = key_time_a + 1 == key_time_b;
	bool result = true;

	if (!adjacent)
	{
		for (long frame_index = key_time_a + 1; result && frame_index <= key_time_b; frame_index++)
		{
			compute_world_orientations(graph, node_index, workspace->local.frames[frame_index], workspace->world.frames[frame_index]);

			if (!adjacent)
			{
				real error_squared = compute_chain_error_squared(graph, node_index, workspace->world.frames[frame_index], workspace->reference_world.frames[frame_index]);

				if (error_squared > workspace->tolerances[frame_index])
				{
					result = false;
				}
			}
		}
	}

	return adjacent || result;
}

/* ---------- private code */

/* one step of cyclic coordinate descent: turns a node so that the end of its chain comes near the target */
static bool rotate_node_toward_point(c_model_animation_graph const *graph, c_animation_data const *animation_data, long node_index, long end_node_index, real_point3d const *target, real_orientation *local, real_orientation *world)
{
	real_point3d current_object_pos;
	real_point3d current_pos;
	real_point3d desired_pos;
	bool result = false;
	real_matrix4x3 temp_matrix;

	current_object_pos = world[end_node_index].translation;
	matrix4x3_from_orientation(&temp_matrix, &world[node_index]);
	matrix4x3_inverse_transform_point(&temp_matrix, target, &desired_pos);
	matrix4x3_inverse_transform_point(&temp_matrix, &current_object_pos, &current_pos);

	real distance_squared = distance_squared3d(&desired_pos, &current_pos);

	if (distance_squared > MINIMUM_DISTANCE_SQUARED)
	{
		real_vector3d current_vector;
		real_vector3d desired_vector;

		set_real_vector3d(&current_vector, current_pos.x, current_pos.y, current_pos.z);
		set_real_vector3d(&desired_vector, desired_pos.x, desired_pos.y, desired_pos.z);

		if (magnitude_squared3d(&current_vector) > 0.0f && magnitude_squared3d(&desired_vector) > 0.0f)
		{
			normalize3d(&current_vector);
			normalize3d(&desired_vector);

			real cosine = dot_product3d(&current_vector, &desired_vector);

			if (cosine > -1.0f && cosine < 1.0f)
			{
				real angle = (real)acos(cosine);

				if (angle > MINIMUM_NODE_CORRECTION_ANGLE)
				{
					real_vector3d axis;
					real_quaternion adjustment;

					angle = PIN(angle, -MAXIMUM_NODE_CORRECTION_ANGLE, MAXIMUM_NODE_CORRECTION_ANGLE);
					cross_product3d(&current_vector, &desired_vector, &axis);
					normalize3d(&axis);
					quaternion_from_angle_and_vector(&adjustment, angle, &axis);
					quaternions_multiply(&local[node_index].rotation, &adjustment, &local[node_index].rotation);
					compute_world_orientations(graph, node_index, local, world);
				}
			}
		}
	}
	else
	{
		result = true;
	}

	return result;
}

static long count_child_nodes(c_model_animation_graph const *graph, long node_index)
{
	long child_count = 0;
	animation_graph_node const *node = graph->get_node(node_index);
	long child_node_index = node->first_child_node_index;

	while (child_node_index != NONE)
	{
		child_count++;
		node = graph->get_node(child_node_index);
		child_node_index = node->next_sibling_node_index;
	}

	return child_count;
}

/* the nearest parent that has a rotation of its own, without going past a node with several children */
static long find_rotated_parent_node(c_model_animation_graph const *graph, c_animation_data const *animation_data, long node_index)
{
	long result = NONE;
	animation_graph_node const *node = graph->get_node(node_index);

	while (node->parent_node_index != NONE)
	{
		if (count_child_nodes(graph, node->parent_node_index) > 1)
		{
			return NONE;
		}

		if (animation_data->node_contains_animated_rotation_data(node->parent_node_index))
		{
			return node->parent_node_index;
		}

		node = graph->get_node(node->parent_node_index);
	}

	return result;
}

static bool move_node_to_point(c_model_animation_graph const *graph, c_animation_data const *animation_data, long root_node_index, long end_node_index, real_point3d const *target, real_orientation *local, real_orientation *world)
{
	bool result = false;
	long iteration = 0;
	long node_index = end_node_index;

	while (!result && iteration < MAXIMUM_NODE_CORRECTION_ITERATIONS)
	{
		long parent_node_index = find_rotated_parent_node(graph, animation_data, node_index);

		if (parent_node_index != NONE && parent_node_index >= root_node_index && parent_node_index != end_node_index)
		{
			node_index = parent_node_index;
			result = rotate_node_toward_point(graph, animation_data, parent_node_index, end_node_index, target, local, world);
		}
		else
		{
			node_index = end_node_index;
			iteration++;
		}
	}

	return result;
}

static bool correct_node_position(c_model_animation_graph const *graph, c_animation_data const *animation_data, s_compression_workspace *workspace, long frame_index, long root_node_index, long node_index)
{
	real_point3d target_pos = workspace->reference_world.frames[frame_index][node_index].translation;
	bool rotation_restored = false; /* never read */
	bool result = move_node_to_point(graph, animation_data, root_node_index, node_index, &target_pos, workspace->local.frames[frame_index], workspace->world.frames[frame_index]);

	if (result && animation_data->node_contains_animated_rotation_data((short)node_index))
	{
		workspace->local.frames[frame_index][node_index].rotation = workspace->reference_local.frames[frame_index][node_index].rotation;
		compute_world_orientations(graph, node_index, workspace->local.frames[frame_index], workspace->world.frames[frame_index]);
		rotation_restored = true;
	}

	return result;
}

static void correct_rotations(c_model_animation_graph const *graph, c_animation_data const *animation_data, s_compression_workspace *workspace, long frame_index, long root_node_index, long node_index)
{
	match_assert(THIS_FILE, 609, graph);
	match_assert(THIS_FILE, 610, animation_data);
	match_assert(THIS_FILE, 611, workspace);

	if (count_child_nodes(graph, node_index) != 1)
	{
		correct_node_position(graph, animation_data, workspace, frame_index, root_node_index, node_index);
	}
	else
	{
		animation_graph_node const *node = graph->get_node(node_index);
		long child_node_index = node->first_child_node_index;

		if (child_node_index != NONE)
		{
			while (child_node_index != NONE)
			{
				correct_rotations(graph, animation_data, workspace, frame_index, root_node_index, child_node_index);

				animation_graph_node const *child_node = graph->get_node(child_node_index);
				child_node_index = child_node->next_sibling_node_index;
			}
		}
	}
}

static void correct_translations(c_model_animation_graph const *graph, c_animation_data const *animation_data, s_compression_workspace *workspace, long frame_index, long root_node_index, long node_index)
{
	match_assert(THIS_FILE, 644, graph);
	match_assert(THIS_FILE, 645, animation_data);
	match_assert(THIS_FILE, 646, workspace);

	animation_graph_node const *node = graph->get_node(node_index);

	if (animation_data->node_contains_animated_translation_data((short)node_index))
	{
		real_point3d desired_translation = workspace->reference_world.frames[frame_index][node_index].translation;

		if (node->parent_node_index == NONE)
		{
			workspace->local.frames[frame_index][node_index].translation = desired_translation;
		}
		else
		{
			real_matrix4x3 temp_matrix;

			matrix4x3_from_orientation(&temp_matrix, &workspace->world.frames[frame_index][node->parent_node_index]);
			matrix4x3_inverse_transform_point(&temp_matrix, &desired_translation, &desired_translation);
			workspace->local.frames[frame_index][node_index].translation = desired_translation;
		}
	}

	long child_node_index = node->first_child_node_index;

	if (child_node_index != NONE)
	{
		while (child_node_index != NONE)
		{
			correct_translations(graph, animation_data, workspace, frame_index, root_node_index, child_node_index);

			animation_graph_node const *child_node = graph->get_node(child_node_index);
			child_node_index = child_node->next_sibling_node_index;
		}
	}
}

/* only finds out which nodes have a scale: nothing is corrected */
static bool correct_scales(c_model_animation_graph const *graph, c_animation_data const *animation_data, s_compression_workspace *workspace, long frame_index, long root_node_index, long node_index)
{
	match_assert(THIS_FILE, 692, graph);
	match_assert(THIS_FILE, 693, animation_data);
	match_assert(THIS_FILE, 694, workspace);

	animation_graph_node const *node = graph->get_node(node_index);
	bool result = false;

	if (animation_data->node_contains_animated_scale_data((short)node_index))
	{
		result = true;
	}

	long child_node_index = node->first_child_node_index;

	if (child_node_index != NONE)
	{
		bool children_result = true;

		while (child_node_index != NONE)
		{
			children_result &= correct_scales(graph, animation_data, workspace, frame_index, root_node_index, child_node_index);

			animation_graph_node const *child_node = graph->get_node(child_node_index);
			child_node_index = child_node->next_sibling_node_index;
		}

		result |= children_result;
	}

	return result;
}

/* how far a point of a node moves in one frame, on the average */
real compute_average_point_motion(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace const *workspace, long node_index, real_point3d const *test_point)
{
	match_assert(THIS_FILE, 819, test_point);

	real total_distance = 0.0f;
	real average_distance = 0.0f;
	long frame_count = animation->frame_count;

	if (frame_count)
	{
		real_matrix4x3 matrix;
		real_point3d world_point_a;
		real_point3d world_point_b;

		matrix4x3_from_orientation(&matrix, &workspace->reference_world.frames[0][node_index]);
		matrix4x3_transform_point(&matrix, test_point, &world_point_a);

		for (long frame_index = 1; frame_index < frame_count; frame_index++)
		{
			matrix4x3_from_orientation(&matrix, &workspace->reference_world.frames[frame_index][node_index]);
			matrix4x3_transform_point(&matrix, test_point, &world_point_b);

			real distance_squared = distance_squared3d(&world_point_a, &world_point_b);

			if (distance_squared > MINIMUM_DISTANCE_SQUARED)
			{
				total_distance += sqrt(distance_squared);
			}

			world_point_a = world_point_b;
		}

		average_distance = total_distance / frame_count;
	}

	return average_distance;
}

real compute_average_node_motion(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace const *workspace, long node_index)
{
	real average_motion = 0.0f;
	s_additional_node_data const *additional_node_data = graph->get_additional_node_data(node_index);

	if (additional_node_data)
	{
		real_point3d source_point[NUMBER_OF_POINTS_PER_NODE_BOUNDS];

		set_real_point3d(&source_point[0], additional_node_data->min_corner.x, additional_node_data->min_corner.y, additional_node_data->min_corner.z);
		set_real_point3d(&source_point[1], additional_node_data->min_corner.x, additional_node_data->min_corner.y, additional_node_data->max_corner.z);
		set_real_point3d(&source_point[2], additional_node_data->min_corner.x, additional_node_data->max_corner.y, additional_node_data->min_corner.z);
		set_real_point3d(&source_point[3], additional_node_data->min_corner.x, additional_node_data->max_corner.y, additional_node_data->max_corner.z);
		set_real_point3d(&source_point[4], additional_node_data->max_corner.x, additional_node_data->min_corner.y, additional_node_data->min_corner.z);
		set_real_point3d(&source_point[5], additional_node_data->max_corner.x, additional_node_data->min_corner.y, additional_node_data->max_corner.z);
		set_real_point3d(&source_point[6], additional_node_data->max_corner.x, additional_node_data->max_corner.y, additional_node_data->min_corner.z);
		set_real_point3d(&source_point[7], additional_node_data->max_corner.x, additional_node_data->max_corner.y, additional_node_data->max_corner.z);

		for (long point_index = 0; point_index < NUMBER_OF_POINTS_PER_NODE_BOUNDS; point_index++)
		{
			average_motion = _tmpl_MAX<real>(average_motion, compute_average_point_motion(graph, animation, workspace, node_index, &source_point[point_index]));
		}
	}
	else
	{
		average_motion = compute_average_point_motion(graph, animation, workspace, node_index, global_origin3d);
	}

	return average_motion;
}

/* a frame's tolerance is not larger than the way that the node makes since the frame before it */
static void limit_tolerance_by_node_motion(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace *workspace, long node_index, long frame_index)
{
	match_assert(THIS_FILE, 929, frame_index>0);

	real_point3d source_point[NUMBER_OF_POINTS_PER_NODE_BOUNDS + 1];
	long point_count = NUMBEROF(source_point);
	s_additional_node_data const *additional_node_data = graph->get_additional_node_data(node_index);

	if (additional_node_data)
	{
		set_real_point3d(&source_point[0], additional_node_data->min_corner.x, additional_node_data->min_corner.y, additional_node_data->min_corner.z);
		set_real_point3d(&source_point[1], additional_node_data->min_corner.x, additional_node_data->min_corner.y, additional_node_data->max_corner.z);
		set_real_point3d(&source_point[2], additional_node_data->min_corner.x, additional_node_data->max_corner.y, additional_node_data->min_corner.z);
		set_real_point3d(&source_point[3], additional_node_data->min_corner.x, additional_node_data->max_corner.y, additional_node_data->max_corner.z);
		set_real_point3d(&source_point[4], additional_node_data->max_corner.x, additional_node_data->min_corner.y, additional_node_data->min_corner.z);
		set_real_point3d(&source_point[5], additional_node_data->max_corner.x, additional_node_data->min_corner.y, additional_node_data->max_corner.z);
		set_real_point3d(&source_point[6], additional_node_data->max_corner.x, additional_node_data->max_corner.y, additional_node_data->min_corner.z);
		set_real_point3d(&source_point[7], additional_node_data->max_corner.x, additional_node_data->max_corner.y, additional_node_data->max_corner.z);
		csmemcpy(&source_point[8], global_origin3d, sizeof(real_point3d));
		point_count = NUMBER_OF_POINTS_PER_NODE_BOUNDS + 1;
	}
	else
	{
		csmemcpy(&source_point[0], global_origin3d, sizeof(real_point3d));
		point_count = 1;
	}

	real_matrix4x3 current_matrix;
	real_matrix4x3 previous_matrix;
	real_point3d previous_pos;
	real_point3d current_pos;

	matrix4x3_from_orientation(&previous_matrix, &workspace->reference_world.frames[frame_index - 1][node_index]);
	matrix4x3_from_orientation(&current_matrix, &workspace->reference_world.frames[frame_index][node_index]);

	real maximum_distance_squared = 0.0f;

	for (long point_index = 0; point_index < point_count; point_index++)
	{
		matrix4x3_transform_point(&previous_matrix, &source_point[point_index], &previous_pos);
		matrix4x3_transform_point(&current_matrix, &source_point[point_index], &current_pos);

		real distance_squared = distance_squared3d(&previous_pos, &current_pos);

		maximum_distance_squared = MAX(maximum_distance_squared, distance_squared);
	}

	real distance = 0.0f;

	if (maximum_distance_squared > MINIMUM_DISTANCE_SQUARED)
	{
		distance = square_root(maximum_distance_squared);
	}

	workspace->tolerances[frame_index] = MIN(workspace->tolerances[frame_index], distance);
}

static void compute_frame_tolerance(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace *workspace, long node_index, long frame_index)
{
	match_assert(THIS_FILE, 996, graph);
	match_assert(THIS_FILE, 997, animation);
	match_assert(THIS_FILE, 998, workspace);

	animation_graph_node const *node = graph->get_node(node_index);
	long child_node_index = node->first_child_node_index;

	if (child_node_index == NONE)
	{
		limit_tolerance_by_node_motion(graph, animation, workspace, node_index, frame_index);
	}
	else
	{
		while (child_node_index != NONE)
		{
			compute_frame_tolerance(graph, animation, workspace, child_node_index, frame_index);

			animation_graph_node const *child_node = graph->get_node(child_node_index);
			child_node_index = child_node->next_sibling_node_index;
		}
	}
}

/* The nodes above this one are compressed already: moves its frames so that they make up for the errors, and finds out which errors it may have itself. */
void prepare_node_for_compression(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace *workspace, long node_index, real tolerance_scale, unsigned long correction_flags)
{
	match_assert(THIS_FILE, 1028, graph);
	match_assert(THIS_FILE, 1029, animation);
	match_assert(THIS_FILE, 1030, workspace);

	long frame_count = animation->frame_count;
	long frame_index;
	c_animation_data animation_data;

	animation->get_local_animation_data(&animation_data);

	if (correction_flags && node_index > 0)
	{
		if (TEST_BIT(correction_flags, _orientation_component_rotation))
		{
			for (frame_index = 0; frame_index < frame_count; frame_index++)
			{
				correct_rotations(graph, &animation_data, workspace, frame_index, node_index, node_index);
			}

			make_rotations_continuous(graph, animation, node_index, &workspace->local);
		}

		if (TEST_BIT(correction_flags, _orientation_component_translation))
		{
			for (frame_index = 0; frame_index < frame_count; frame_index++)
			{
				correct_translations(graph, &animation_data, workspace, frame_index, node_index, node_index);
			}
		}

		if (TEST_BIT(correction_flags, _orientation_component_scale))
		{
			for (frame_index = 0; frame_index < frame_count; frame_index++)
			{
				correct_scales(graph, &animation_data, workspace, frame_index, node_index, node_index);
			}
		}
	}

	for (frame_index = 0; frame_index < frame_count; frame_index++)
	{
		workspace->node_orientations[frame_index] = workspace->local.frames[frame_index][node_index];
	}

	workspace->tolerances[0] = 0.0f;

	for (frame_index = 1; frame_index < frame_count; frame_index++)
	{
		workspace->tolerances[frame_index] = REAL_MAX;
		compute_frame_tolerance(graph, animation, workspace, node_index, frame_index);
		workspace->tolerances[frame_index] *= tolerance_scale;
		workspace->tolerances[frame_index] = PIN(workspace->tolerances[frame_index], k_minimum_node_tolerance, k_maximum_node_tolerance);
		workspace->tolerances[frame_index] = workspace->tolerances[frame_index] * workspace->tolerances[frame_index];
	}
}
