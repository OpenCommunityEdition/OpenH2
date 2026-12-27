/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_platform.h"
#include <d3dx8math.h>
#include "animations/animation_constants.h"
#include "animations/animation_graph_definitions.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "tag_files/tag_groups.h"
#include "tool/animations/import_animations.h"
#include "tool/animations/intermediate_animation.h"
#include "tool/animations/intermediate_animation_compression.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/skeletons/intermediate_skeleton.h"

/* ---------- constants */

#define THIS_FILE "animations\\intermediate_animation_compression.cpp"

#define DEGREES_PER_RADIAN 57.29578f
#define WORLD_RELATIVE_EPSILON_SCALE 0.1f
#define MAXIMUM_INTERPOLATION_TIME 255.0f

enum
{
	KEYFRAME_COUNT_BITS = 12,
	MINIMUM_KEYFRAMES_PER_STREAM = 2,
	NUMBER_OF_INTERPOLATION_TIME_ITERATIONS = 8
};

/* ---------- types */

/* the rotations, translations or scales of a node in all frames */
class intermediate_animation_stream
{
public:
	intermediate_animation *animation;
	intermediate_animation_actor *actor;
	intermediate_animation_actor_node *node;
	short node_index;
	short type;
	short animation_type;
	intermediate_animation_keyframe_tolerance const *tolerance;
	short first_frame_index;
	short last_frame_index;
	short keyframe_count;
	short keyframe_frame_indices[MAXIMUM_FRAMES_PER_INTERMEDIATE_ANIMATION];
	double velocities[MAXIMUM_FRAMES_PER_INTERMEDIATE_ANIMATION];
	byte interpolation_times[MAXIMUM_FRAMES_PER_INTERMEDIATE_ANIMATION];
};

struct quick_exit_test
{
	long frame_index;
	real error;
	real maximum_error;
};

/* ---------- prototypes */

void generate_breathe_array(short first_index, short last_index, short *indices);
void intermediate_animation_node__correct_compressed_info(intermediate_animation *animation, intermediate_animation_actor *actor, short node_index);
void get_estimated_quaternion(intermediate_animation_actor const *actor, short node_index, short key0_idx, short key1_idx, real interpolation_time, real_quaternion *result);
real convert_frame_index_to_interpolation_time(short key0_idx, short frame_index, short key1_idx);
double angle_between_quaternions(real_quaternion *q0, real_quaternion *q1);
real get_max_error(real velocity);
void calc_stream_velocities(intermediate_animation_stream *stream);
void fix_quaternion_flips(intermediate_animation_stream *stream);
void intermediate_animation_actor__flag_nodes_with_animation(animation *animation, intermediate_animation_actor const *actor);
real get_estimated_quaternion_time_of_frame(intermediate_animation_actor const *actor, short node_index, short key0_idx, short frame_index, short key1_idx);
void get_estimated_quaternion_time_and_error_of_frame(intermediate_animation_actor const *actor, short node_index, short key0_idx, short frame_index, short key1_idx, real *error, byte *interpolation_time);

static void intermediate_animation_actor__build_worldspace_info(intermediate_animation *animation, intermediate_animation_actor *actor);
static long recursive_get_max_child_count(intermediate_animation *animation, intermediate_animation_actor *actor, long node_index);
static long recursive_count_parent_nodes(intermediate_animation *animation, intermediate_animation_actor *actor, long node_index);
static void compute_max_angle_epsilon(intermediate_animation *animation, intermediate_animation_actor *actor, long node_index);
static bool intermediate_animation_node__save_compressed_keyframes(intermediate_animation_stream *stream);
static bool intermediate_animation_node__compress_builder(intermediate_animation *animation, intermediate_animation_actor *actor, short node_index, intermediate_animation_keyframe_tolerance const *tolerance);
static bool intermediate_animation_node__get_next_keyframe(intermediate_animation_stream *stream);
static bool intermediate_animation_node__test_next_frame_range_removable(intermediate_animation_stream *stream, short end_idx, quick_exit_test *test);
static bool intermediate_animation_frame__test_removable(intermediate_animation_stream *stream, short end_idx, short frame_index, quick_exit_test *test, byte *interpolation_time);

/* ---------- globals */

/* one value for each compression setting */
double default_compression_epsilon[NUMBER_OF_ANIMATION_COMPRESSION_SETTINGS] = { 1.8, _real_epsilon, _real_epsilon*_real_epsilon, 0.0 };
real translation_epsilons[NUMBER_OF_ANIMATION_COMPRESSION_SETTINGS] = { 0.001f, 0.0005f, 0.0001f, 0.0f };
real scale_epsilons[NUMBER_OF_ANIMATION_COMPRESSION_SETTINGS] = { 0.1f, 0.01f, 0.001f, 0.0f };

/* x is the velocity in degrees per frame, y the allowed error in degrees */
D3DXVECTOR2 vMinimalLow(0.0001f, 0.0001f);
D3DXVECTOR2 vMinimalHigh(0.0001f, 0.0001f);
D3DXVECTOR2 vLow = vMinimalLow;
D3DXVECTOR2 vHigh = vMinimalHigh;

D3DXVECTOR2 default_compression_settings_low[NUMBER_OF_ANIMATION_COMPRESSION_SETTINGS] =
{
	D3DXVECTOR2(0.13f, 0.05f),
	D3DXVECTOR2(0.5f, 0.0001f),
	D3DXVECTOR2(1.0f, 0.0000025f),
	D3DXVECTOR2(0.0f, 0.0f)
};

D3DXVECTOR2 default_compression_settings_high[NUMBER_OF_ANIMATION_COMPRESSION_SETTINGS] =
{
	D3DXVECTOR2(12.0f, 1.6f),
	D3DXVECTOR2(24.0f, 0.8f),
	D3DXVECTOR2(48.0f, 0.4f),
	D3DXVECTOR2(0.0f, 0.0f)
};

double minimum_world_root_angle_epsilon = default_compression_epsilon[_animation_compression_setting_low];
double max_angle_epsilon = minimum_world_root_angle_epsilon;

static long global_flagged_node_count;
static long global_unflagged_node_count;
static long global_compressed_frame_count;
static long global_compressed_animation_count;
static long global_keyframe_test_count;
static real global_minimum_error = 1.0f;

/* ---------- code */

static __forceinline bool quaternions_are_equal(real_quaternion const *q0, real_quaternion const *q1)
{
	return realcmp(q0->w, q1->w) && realcmp(q0->v.i, q1->v.i) && realcmp(q0->v.j, q1->v.j) && realcmp(q0->v.k, q1->v.k);
}


/* the same rotation, with the signs of all members changed */
static __forceinline bool quaternions_are_opposite(real_quaternion const *q0, real_quaternion const *q1)
{
	return realcmp(q0->w, -q1->w) && realcmp(q0->v.i, -q1->v.i) && realcmp(q0->v.j, -q1->v.j) && realcmp(q0->v.k, -q1->v.k);
}

bool intermediate_animation_actor__compress(char *name, long model_index, array_template<intermediate_node> const *nodes, bool has_secondary_nodes, array_template<intermediate_node> const *secondary_nodes, intermediate_animation *animation, intermediate_animation_actor *actor, bool compress, intermediate_animation_keyframe_tolerance const *tolerance)
{
	bool success = true;
	short node_index;

	if (success)
	{
		global_compressed_animation_count++;
		global_compressed_frame_count += animation->animation->frame_count;
	}

	{
		intermediate_skeleton skeleton;

		skeleton.create(import_animation_globals->model_nodes.elements, import_animation_globals->model_nodes.size());
		skeleton.process_match(actor->nodes.elements, actor->nodes.count);
		import_animation_globals->model_node_remap.copy_from(&skeleton.original_to_sorted_indices);
	}

	if (import_animation_globals->first_person)
	{
		intermediate_skeleton skeleton;

		skeleton.create(import_animation_globals->first_person_hands_nodes.elements, import_animation_globals->first_person_hands_nodes.size());
		skeleton.process_match(actor->nodes.elements, actor->nodes.count);
		import_animation_globals->first_person_hands_node_remap.copy_from(&skeleton.original_to_sorted_indices);
	}

	intermediate_animation_actor__flag_nodes_with_animation(animation->animation, actor);
	intermediate_animation_actor__build_worldspace_info(animation, actor);

	for (node_index = 0; node_index<actor->node_count; node_index++)
	{
		if (actor->nodes[node_index].child_touches_world)
		{
			vHigh = vMinimalHigh;
			vLow = vMinimalLow;
			max_angle_epsilon = minimum_world_root_angle_epsilon;
		}
		else
		{
			vHigh = default_compression_settings_high[animation->animation->compression_setting];
			vLow = default_compression_settings_low[animation->animation->compression_setting];
			compute_max_angle_epsilon(animation, actor, node_index);
		}

		success = success && intermediate_animation_node__compress_builder(animation, actor, node_index, tolerance);
		intermediate_animation_node__correct_compressed_info(animation, actor, node_index);
	}

	return success;
}

/* finds the nodes that move at all */
void intermediate_animation_actor__flag_nodes_with_animation(animation *animation, intermediate_animation_actor const *actor)
{
	global_flagged_node_count = 0;
	global_unflagged_node_count = 0;
	bool verify_all_nodes_used[MAXIMUM_NODES_PER_INTERMEDIATE_ANIMATION] = { false };
	intermediate_animation_frame const *first_frame;
	short model_count;

	csmemset(verify_all_nodes_used, 0, sizeof(verify_all_nodes_used));

	first_frame = &actor->frames[0];

	model_count = import_animation_globals->first_person ? 2 : 1;

	do
	{
		array_template<intermediate_node> *model_nodes;
		array_template<long> *node_remap;
		short model_node_index;

		if (model_count==1)
		{
			model_nodes = &import_animation_globals->model_nodes;
			node_remap = &import_animation_globals->model_node_remap;
		}
		else if (model_count==2)
		{
			model_nodes = &import_animation_globals->first_person_hands_nodes;
			node_remap = &import_animation_globals->first_person_hands_node_remap;
		}

		for (model_node_index = 0; model_node_index<model_nodes->count; model_node_index++)
		{
			bool same_translation = true;
			bool same_rotation = true;
			bool same_scale = true;
			intermediate_node *model_node = model_nodes->get_element(model_node_index);
			long node_index = (*node_remap)[model_node_index];

			if (node_index!=NONE)
			{
				intermediate_animation_frame_node const *first_frame_node;
				short frame_index;

				verify_all_nodes_used[node_index] = true;
				first_frame_node = &first_frame->nodes[node_index];
				same_scale = first_frame_node->orientation.scale==1.0f;

				for (frame_index = 0; frame_index<actor->frames.count; frame_index++)
				{
					intermediate_animation_frame_node *frame_node = const_cast<intermediate_animation_frame_node *>(&actor->frames[frame_index].nodes[node_index]);
					bool equal_rotation = quaternions_are_equal(&first_frame_node->orientation.rotation, &frame_node->orientation.rotation);
					bool opposite_rotation = quaternions_are_opposite(&first_frame_node->orientation.rotation, &frame_node->orientation.rotation);

					same_rotation &= equal_rotation || opposite_rotation;

					bool equal_translation = realcmp(model_node->orientation.translation.x, frame_node->orientation.translation.x) &&
						realcmp(model_node->orientation.translation.y, frame_node->orientation.translation.y) &&
						realcmp(model_node->orientation.translation.z, frame_node->orientation.translation.z);
					same_translation &= equal_translation;
					frame_node->default_translation = model_node->orientation.translation;
					same_scale &= realcmp(frame_node->orientation.scale, 1.0f);
				}
			}

			BIT_VECTOR_SET_FLAG(animation->nodes_with_rotation_flags, node_index, !same_rotation);
			BIT_VECTOR_SET_FLAG(animation->nodes_with_translation_flags, node_index, !same_translation);
			BIT_VECTOR_SET_FLAG(animation->nodes_with_scale_flags, node_index, !same_scale);
		}

		model_count--;
	}
	while (model_count>0);

	long node_index;

	for (node_index = 0; node_index<animation->node_count; node_index++)
	{
		match_assert(THIS_FILE, 578, verify_all_nodes_used[node_index]);
	}
}

static void intermediate_animation_actor__build_worldspace_info(intermediate_animation *animation, intermediate_animation_actor *actor)
{
	long node_index;

	match_assert(THIS_FILE, 645, actor);

	for (node_index = 0; node_index<actor->node_count; node_index++)
	{
		intermediate_animation_actor_node *node = &actor->nodes[node_index];

		node->touches_world = strstr(node->name, "foot") || strstr(node->name, "toe") || strstr(node->name, "tentacles");

		if (node->parent_node_index!=NONE)
		{
			intermediate_animation_actor_node *parent_node = &actor->nodes[node->parent_node_index];

			parent_node->child_touches_world = node->touches_world;

			if (parent_node->parent_node_index!=NONE)
			{
				parent_node->descendant_touches_world = node->touches_world;
			}
		}
	}

	for (node_index = 0; node_index<actor->node_count; node_index++)
	{
		intermediate_animation_actor_node *node = &actor->nodes[node_index];
		short frame_index;

		for (frame_index = 0; frame_index<actor->frames.count; frame_index++)
		{
			intermediate_animation_frame *frame = &actor->frames[frame_index];
			intermediate_animation_frame_node *frame_node = &frame->nodes[node_index];

			quaternion_normalize(&frame_node->orientation.rotation);
			frame_node->compressed_orientation = frame_node->orientation;
			matrix4x3_from_orientation(&frame_node->local_matrix, &frame_node->orientation);
			frame_node->compressed_local_matrix = frame_node->local_matrix;

			if (node_index!=0)
			{
				matrix4x3_multiply(&frame->nodes[node->parent_node_index].world_matrix, &frame_node->local_matrix, &frame_node->world_matrix);
			}
			else
			{
				frame_node->world_matrix = frame_node->local_matrix;
			}

			frame_node->compressed_world_matrix = frame_node->world_matrix;
		}
	}
}

/* rotates a node so that its children end up as close as possible to where they were before the compression */
void intermediate_animation_node__correct_compressed_info(intermediate_animation *animation, intermediate_animation_actor *actor, short node_index)
{
	intermediate_animation_actor_node *node = &actor->nodes[node_index];
	intermediate_animation_actor_node *child_node;
	short child_node_index;
	long frame_index;

	for (frame_index = 0; frame_index<actor->frames.count; frame_index++)
	{
		intermediate_animation_frame *frame = &actor->frames[frame_index];
		intermediate_animation_frame_node *frame_node = &frame->nodes[node_index];

		matrix4x3_from_orientation(&frame_node->compressed_local_matrix, &frame_node->compressed_orientation);

		if (node_index!=0)
		{
			matrix4x3_multiply(&frame->nodes[node->parent_node_index].compressed_world_matrix, &frame_node->compressed_local_matrix, &frame_node->compressed_world_matrix);
		}
		else
		{
			frame_node->compressed_world_matrix = frame_node->compressed_local_matrix;
		}
	}

	for (child_node_index = node->first_child_node_index; child_node_index!=NONE; child_node_index = child_node->next_sibling_node_index)
	{
		child_node = &actor->nodes[child_node_index];

		if (BIT_VECTOR_TEST_FLAG(animation->animation->nodes_with_rotation_flags, child_node_index))
		{
			for (frame_index = 0; frame_index<actor->frames.count; frame_index++)
			{
				intermediate_animation_frame *frame = &actor->frames[frame_index];
				intermediate_animation_frame_node *frame_node = &frame->nodes[node_index];
				intermediate_animation_frame_node *child_frame_node;
				real_vector3d original_vector;
				real_vector3d compressed_vector;

				if (node->parent_node_index!=NONE)
				{
					matrix4x3_multiply(&frame->nodes[node->parent_node_index].compressed_world_matrix, &frame_node->compressed_local_matrix, &frame_node->compressed_world_matrix);
				}

				child_frame_node = &frame->nodes[child_node_index];
				matrix4x3_multiply(&frame_node->compressed_world_matrix, &child_frame_node->compressed_local_matrix, &child_frame_node->compressed_world_matrix);
				matrix4x3_inverse_transform_point(&frame_node->compressed_world_matrix, &child_frame_node->world_matrix.position, (real_point3d *)&original_vector);
				matrix4x3_inverse_transform_point(&frame_node->compressed_world_matrix, &child_frame_node->compressed_world_matrix.position, (real_point3d *)&compressed_vector);

				if (valid_real_vector3d(&compressed_vector) && valid_real_vector3d(&original_vector))
				{
					real_vector3d difference;
					real distance;

					difference.i = original_vector.i - compressed_vector.i;
					difference.j = original_vector.j - compressed_vector.j;
					difference.k = original_vector.k - compressed_vector.k;
					distance = magnitude3d(&difference);

					if (distance!=0.0f)
					{
						real compressed_length = magnitude3d(&compressed_vector);
						real original_length = magnitude3d(&original_vector);
						real cosine = (original_length*original_length + compressed_length*compressed_length - distance*distance)/(2.0f*original_length*compressed_length);
						real angle;

						if (cosine>1.0f)
						{
							cosine = 1.0f;
						}
						else if (cosine<-1.0f)
						{
							cosine = -1.0f;
						}

						angle = acos(cosine);

						if (angle!=0.0f)
						{
							real_vector3d axis;
							real_matrix4x3 rotation;

							cross_product3d(&compressed_vector, &original_vector, &axis);
							normalize3d(&axis);
							rotation = *global_identity4x3;
							matrix4x3_rotation_from_axis_and_angle(&rotation, &axis, sin(angle), cos(angle));
							matrix4x3_multiply(&frame_node->compressed_local_matrix, &rotation, &frame_node->compressed_local_matrix);
							matrix4x3_rotation_to_quaternion(&frame_node->compressed_local_matrix, &frame_node->compressed_orientation.rotation);
							quaternion_normalize(&frame_node->compressed_orientation.rotation);
							frame_node->compressed_orientation.translation = frame_node->compressed_local_matrix.position;
							frame_node->compressed_orientation.scale = frame_node->compressed_local_matrix.scale;
							matrix4x3_from_orientation(&frame_node->compressed_local_matrix, &frame_node->compressed_orientation);
						}
					}
				}
			}
		}
	}
}

static bool intermediate_animation_node__save_compressed_keyframes(intermediate_animation_stream *stream)
{
	short keyframe_index;

	match_assert(THIS_FILE, 1114, stream);
	match_assert(THIS_FILE, 1115, stream->keyframe_count >= 2);

	stream->node->keyframe_frame_indices[stream->type].resize_fill(stream->keyframe_count, 0);

	match_assert(THIS_FILE, 1121, stream->keyframe_frame_indices[0]==stream->first_frame_index);
	match_assert(THIS_FILE, 1122, stream->keyframe_frame_indices[stream->keyframe_count-1]==stream->last_frame_index);

	for (keyframe_index = 0; keyframe_index<stream->keyframe_count; keyframe_index++)
	{
		short frame_index = stream->keyframe_frame_indices[keyframe_index];

		match_assert(THIS_FILE, 1128, frame_index>=stream->first_frame_index);
		match_assert(THIS_FILE, 1129, frame_index<=stream->last_frame_index);

		stream->node->keyframe_frame_indices[stream->type][keyframe_index] = frame_index;
	}

	return true;
}

static long recursive_get_max_child_count(intermediate_animation *animation, intermediate_animation_actor *actor, long node_index)
{
	long child_node_index;
	long depth;

	match_assert(THIS_FILE, 1178, node_index != NONE);

	depth = 0;
	child_node_index = actor->nodes[node_index].first_child_node_index;

	if (child_node_index!=NONE)
	{
		long max_child_count = 0;

		while (child_node_index!=NONE)
		{
			intermediate_animation_actor_node *child_node;

			max_child_count = MAX(max_child_count, recursive_get_max_child_count(animation, actor, child_node_index));
			child_node = &actor->nodes[child_node_index];
			match_assert(THIS_FILE, 1194, child_node != 0);
			child_node_index = child_node->next_sibling_node_index;
		}

		depth = max_child_count + 1;
	}

	return depth;
}

static long recursive_count_parent_nodes(intermediate_animation *animation, intermediate_animation_actor *actor, long node_index)
{
	long parent_count;
	long parent_node_index;

	match_assert(THIS_FILE, 1217, node_index != NONE);

	parent_count = 0;
	parent_node_index = actor->nodes[node_index].parent_node_index;

	while (parent_node_index!=NONE)
	{
		parent_node_index = actor->nodes[parent_node_index].parent_node_index;
		parent_count++;
	}

	return parent_count;
}

/* the closer to the root, the more an error matters */
static void compute_max_angle_epsilon(intermediate_animation *animation, intermediate_animation_actor *actor, long node_index)
{
	bool world_relative = TEST_FLAG(animation->animation->flags, _animation_world_relative_bit);
	long child_count = recursive_get_max_child_count(animation, actor, node_index);
	long parent_count = recursive_count_parent_nodes(animation, actor, node_index);
	real depth = (real)parent_count/(real)(parent_count + child_count + 1);
	double minimum_epsilon;
	double epsilon_range;

	depth = PIN(depth, 0.0f, 1.0f);

	if (world_relative)
	{
		minimum_epsilon = default_compression_epsilon[animation->animation->compression_setting]*WORLD_RELATIVE_EPSILON_SCALE;
	}
	else
	{
		minimum_epsilon = default_compression_epsilon[animation->animation->compression_setting];
	}

	epsilon_range = default_compression_epsilon[animation->animation->compression_setting] - minimum_epsilon;
	epsilon_range = MAX(epsilon_range, 0.0);
	max_angle_epsilon = depth*epsilon_range + minimum_epsilon;
}

/* appends the compressed data to the data of the animation */
bool intermediate_animation__frame_compressed_data(animation *animation, intermediate_animation_actor const *actor)
{
	unsigned long *nodes_with_rotation_flags = animation->nodes_with_rotation_flags;
	unsigned long *nodes_with_translation_flags = animation->nodes_with_translation_flags;
	unsigned long *nodes_with_scale_flags = animation->nodes_with_scale_flags;
	tag_data *data = &animation->data;
	short animation_type = animation->type;
	long &data_compressed_offset = animation->compressed_data_offset;
	long rotation_keyframe_counts[MAXIMUM_NODES_PER_INTERMEDIATE_ANIMATION+1] = { 0 };
	long translation_keyframe_counts[MAXIMUM_NODES_PER_INTERMEDIATE_ANIMATION+1] = { 0 };
	long scale_keyframe_counts[MAXIMUM_NODES_PER_INTERMEDIATE_ANIMATION+1] = { 0 };
	short rotation_node_count = 0;
	short translation_node_count = 0;
	short scale_node_count = 0;
	animation_compression_table_of_contents table_of_contents;
	long data_compressed_size;
	short compressed_node_index = 0;
	short node_index;
	short keyframe_index = 0;
	bool success = true;

	SET_FLAG(animation->flags, _animation_compressed_bit, true);

	match_assert(THIS_FILE, 1460, actor);
	match_assert(THIS_FILE, 1461, actor->nodes.count>0 && actor->nodes.count<MAXIMUM_NODES_PER_INTERMEDIATE_ANIMATION);
	match_assert(THIS_FILE, 1462, nodes_with_rotation_flags);
	match_assert(THIS_FILE, 1463, nodes_with_translation_flags);
	match_assert(THIS_FILE, 1464, nodes_with_scale_flags);
	match_assert(THIS_FILE, 1465, data);

	for (node_index = 0; node_index<actor->nodes.count; node_index++)
	{
		intermediate_animation_actor_node const *node = &actor->nodes[node_index];

		if (BIT_VECTOR_TEST_FLAG(nodes_with_rotation_flags, node_index))
		{
			rotation_keyframe_counts[rotation_node_count+1] = rotation_keyframe_counts[rotation_node_count] + node->keyframe_frame_indices[_intermediate_animation_stream_rotation].count;
			rotation_node_count++;
		}

		if (BIT_VECTOR_TEST_FLAG(nodes_with_translation_flags, node_index))
		{
			translation_keyframe_counts[translation_node_count+1] = translation_keyframe_counts[translation_node_count] + node->keyframe_frame_indices[_intermediate_animation_stream_translation].count;
			translation_node_count++;
		}

		if (BIT_VECTOR_TEST_FLAG(nodes_with_scale_flags, node_index))
		{
			scale_keyframe_counts[scale_node_count+1] = scale_keyframe_counts[scale_node_count] + node->keyframe_frame_indices[_intermediate_animation_stream_scale].count;
			scale_node_count++;
		}
	}

	data_compressed_offset = data->size;

	csmemset(&table_of_contents, 0, sizeof(table_of_contents));
	table_of_contents.rotation_keyframe_indices_offset = sizeof(animation_compression_table_of_contents) + rotation_node_count*sizeof(unsigned long);
	table_of_contents.rotation_first_frame_data_offset = table_of_contents.rotation_keyframe_indices_offset + rotation_keyframe_counts[rotation_node_count]*sizeof(short);
	table_of_contents.rotation_keyframe_data_offset = table_of_contents.rotation_first_frame_data_offset + (animation->type!=_animation_base ? 0 : (actor->nodes.count - rotation_node_count)*sizeof(compressed_quaternion_6byte));
	table_of_contents.translation_keyframe_node_info_offset = table_of_contents.rotation_keyframe_data_offset + rotation_node_count*animation->frame_count + rotation_keyframe_counts[rotation_node_count]*(sizeof(compressed_quaternion_6byte)-1);
	table_of_contents.translation_keyframe_indices_offset = table_of_contents.translation_keyframe_node_info_offset + translation_node_count*sizeof(unsigned long);
	table_of_contents.translation_first_frame_data_offset = table_of_contents.translation_keyframe_indices_offset + translation_keyframe_counts[translation_node_count]*sizeof(short);
	table_of_contents.translation_keyframe_data_offset = table_of_contents.translation_first_frame_data_offset;
	table_of_contents.scale_keyframe_node_info_offset = table_of_contents.translation_keyframe_data_offset + translation_keyframe_counts[translation_node_count]*sizeof(real_point3d);
	table_of_contents.scale_keyframe_indices_offset = table_of_contents.scale_keyframe_node_info_offset + scale_node_count*sizeof(unsigned long);
	table_of_contents.scale_first_frame_data_offset = table_of_contents.scale_keyframe_indices_offset + scale_keyframe_counts[scale_node_count]*sizeof(short);
	table_of_contents.scale_keyframe_data_offset = table_of_contents.scale_first_frame_data_offset;
	data_compressed_size = table_of_contents.scale_keyframe_data_offset + scale_keyframe_counts[scale_node_count]*sizeof(real);

	if (tag_data_resize(data, data_compressed_offset + data_compressed_size))
	{
		animation_compression_table_of_contents &TOC = *(animation_compression_table_of_contents *)((byte *)data->address + data_compressed_offset);
		byte *pointer = (byte *)&TOC;

		hs_model_animation_data_compression_savings_in_bytes_at_import += data_compressed_offset - data_compressed_size;
		csmemcpy(&TOC, &table_of_contents, sizeof(TOC));
		pointer += sizeof(animation_compression_table_of_contents);
		match_assert(THIS_FILE, 1600, sizeof(struct animation_compression_table_of_contents)+data_compressed_offset==(long)pointer-(long)data->address);

		compressed_node_index = 0;

		for (node_index = 0; node_index<actor->nodes.count; node_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(nodes_with_rotation_flags, node_index))
			{
				short keyframe_count = actor->nodes[node_index].keyframe_frame_indices[_intermediate_animation_stream_rotation].count;

				match_assert(THIS_FILE, 1611, keyframe_count>=1);

				*(unsigned long *)pointer = keyframe_count | (rotation_keyframe_counts[compressed_node_index] << KEYFRAME_COUNT_BITS);
				pointer += sizeof(unsigned long);
				compressed_node_index++;
			}
		}

		match_assert(THIS_FILE, 1623, TOC.rotation_keyframe_indices_offset+data_compressed_offset==(long)pointer-(long)data->address);

		for (node_index = 0; node_index<actor->nodes.count; node_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(nodes_with_rotation_flags, node_index))
			{
				intermediate_animation_actor_node const *node = &actor->nodes[node_index];
				short keyframe_count = node->keyframe_frame_indices[_intermediate_animation_stream_rotation].count;

				match_assert(THIS_FILE, 1633, keyframe_count>=1);

				for (keyframe_index = 0; keyframe_index<keyframe_count; keyframe_index++)
				{
					word frame_index = node->keyframe_frame_indices[_intermediate_animation_stream_rotation][keyframe_index];

					if (animation_type==_animation_overlay)
					{
						frame_index--;
					}

					match_assert(THIS_FILE, 1644, frame_index < animation->frame_count);

					if (keyframe_index==keyframe_count-1)
					{
						match_assert(THIS_FILE, 1647, frame_index == animation->frame_count-1);
					}

					*(word *)pointer = frame_index;
					pointer += sizeof(word);
				}
			}
		}

		match_assert(THIS_FILE, 1655, TOC.rotation_first_frame_data_offset+data_compressed_offset==(long)pointer-(long)data->address);

		if (animation->type==_animation_base)
		{
			for (node_index = 0; node_index<actor->nodes.count; node_index++)
			{
				if (!BIT_VECTOR_TEST_FLAG(nodes_with_rotation_flags, node_index))
				{
					intermediate_animation_frame_node const *frame_node = &actor->frames[animation_type==_animation_overlay ? 1 : 0].nodes[node_index];
					intermediate_animation_frame_node const *reference = &actor->frames[0].nodes[node_index];
					real_quaternion rotation;

					if (animation_type==_animation_overlay)
					{
						real_quaternion inverse_reference;

						match_assert(THIS_FILE, 1672, reference!=frame_node);

						inverse_reference = reference->compressed_orientation.rotation;
						quaternion_inverse(&inverse_reference);
						quaternions_multiply(&inverse_reference, &frame_node->compressed_orientation.rotation, &rotation);
					}
					else
					{
						rotation = frame_node->compressed_orientation.rotation;
					}

					quaternion_normalize(&rotation);
					quaternion_compress_6byte(&rotation, (compressed_quaternion_6byte *)pointer);
					pointer += sizeof(compressed_quaternion_6byte);
				}
			}
		}

		match_assert(THIS_FILE, 1693, TOC.rotation_keyframe_data_offset+data_compressed_offset==(long)pointer-(long)data->address);

		for (node_index = 0; node_index<actor->nodes.count; node_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(nodes_with_rotation_flags, node_index))
			{
				intermediate_animation_actor_node const *node = &actor->nodes[node_index];
				intermediate_animation_frame_node const *reference = &actor->frames[0].nodes[node_index];
				short keyframe_count = node->keyframe_frame_indices[_intermediate_animation_stream_rotation].count;

				match_assert(THIS_FILE, 1704, keyframe_count>=1);

				for (keyframe_index = 0; keyframe_index<keyframe_count; keyframe_index++)
				{
					intermediate_animation_frame_node const *frame_node = &actor->frames[actor->nodes[node_index].keyframe_frame_indices[_intermediate_animation_stream_rotation][keyframe_index]].nodes[node_index];
					real_quaternion rotation;

					if (animation_type==_animation_overlay)
					{
						real_quaternion inverse_reference;

						match_assert(THIS_FILE, 1715, reference!=frame_node);

						inverse_reference = reference->compressed_orientation.rotation;
						quaternion_inverse(&inverse_reference);
						quaternions_multiply(&inverse_reference, &frame_node->compressed_orientation.rotation, &rotation);
					}
					else
					{
						rotation = frame_node->compressed_orientation.rotation;
					}

					quaternion_normalize(&rotation);
					quaternion_compress_6byte(&rotation, (compressed_quaternion_6byte *)pointer);
					pointer += sizeof(compressed_quaternion_6byte);

					if (keyframe_index<keyframe_count-1)
					{
						short key0_idx = node->keyframe_frame_indices[_intermediate_animation_stream_rotation][keyframe_index];
						word key1_idx = node->keyframe_frame_indices[_intermediate_animation_stream_rotation][keyframe_index+1];
						word frame_index;

						for (frame_index = key0_idx+1; frame_index<key1_idx; frame_index++)
						{
							real error;
							byte interpolation_time;

							get_estimated_quaternion_time_and_error_of_frame(actor, node_index, key0_idx, frame_index, key1_idx, &error, &interpolation_time);
							*pointer++ = interpolation_time;
						}
					}
				}
			}
		}

		match_assert(THIS_FILE, 1760, TOC.translation_keyframe_node_info_offset+data_compressed_offset==(long)pointer-(long)data->address);

		compressed_node_index = 0;

		for (node_index = 0; node_index<actor->nodes.count; node_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(nodes_with_translation_flags, node_index))
			{
				short keyframe_count = actor->nodes[node_index].keyframe_frame_indices[_intermediate_animation_stream_translation].count;

				match_assert(THIS_FILE, 1771, keyframe_count>=1);

				*(unsigned long *)pointer = keyframe_count | (translation_keyframe_counts[compressed_node_index] << KEYFRAME_COUNT_BITS);
				pointer += sizeof(unsigned long);
				compressed_node_index++;
			}
		}

		match_assert(THIS_FILE, 1782, TOC.translation_keyframe_indices_offset+data_compressed_offset==(long)pointer-(long)data->address);

		for (node_index = 0; node_index<actor->nodes.count; node_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(nodes_with_translation_flags, node_index))
			{
				intermediate_animation_actor_node const *node = &actor->nodes[node_index];
				short keyframe_count = node->keyframe_frame_indices[_intermediate_animation_stream_translation].count;

				match_assert(THIS_FILE, 1792, keyframe_count>=1);

				for (keyframe_index = 0; keyframe_index<keyframe_count; keyframe_index++)
				{
					word frame_index = node->keyframe_frame_indices[_intermediate_animation_stream_translation][keyframe_index];

					if (animation_type==_animation_overlay)
					{
						frame_index--;
					}

					match_assert(THIS_FILE, 1804, frame_index < animation->frame_count);

					if (keyframe_index==keyframe_count-1)
					{
						match_assert(THIS_FILE, 1807, frame_index == animation->frame_count-1);
					}

					*(word *)pointer = frame_index;
					pointer += sizeof(word);
				}
			}
		}

		match_assert(THIS_FILE, 1816, TOC.translation_first_frame_data_offset+data_compressed_offset==(long)pointer-(long)data->address);

		match_assert(THIS_FILE, 1850, TOC.translation_keyframe_data_offset+data_compressed_offset==(long)pointer-(long)data->address);

		for (node_index = 0; node_index<actor->nodes.count; node_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(nodes_with_translation_flags, node_index))
			{
				intermediate_animation_frame_node const *reference = &actor->frames[0].nodes[node_index];
				short keyframe_count = actor->nodes[node_index].keyframe_frame_indices[_intermediate_animation_stream_translation].count;

				match_assert(THIS_FILE, 1861, keyframe_count>=1);

				for (keyframe_index = 0; keyframe_index<keyframe_count; keyframe_index++)
				{
					intermediate_animation_frame_node const *frame_node = &actor->frames[actor->nodes[node_index].keyframe_frame_indices[_intermediate_animation_stream_translation][keyframe_index]].nodes[node_index];
					real_vector3d translation;

					if (animation_type==_animation_overlay)
					{
						match_assert(THIS_FILE, 1872, reference!=frame_node);
						vector_from_points3d(&reference->orientation.translation, &frame_node->orientation.translation, &translation);
					}
					else
					{
						vector_from_points3d(&frame_node->default_translation, &frame_node->orientation.translation, &translation);
					}

					*(real_vector3d *)pointer = translation;
					pointer += sizeof(real_vector3d);
				}
			}
		}

		match_assert(THIS_FILE, 1895, TOC.scale_keyframe_node_info_offset+data_compressed_offset==(long)pointer-(long)data->address);

		compressed_node_index = 0;

		for (node_index = 0; node_index<actor->nodes.count; node_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(nodes_with_scale_flags, node_index))
			{
				short keyframe_count = actor->nodes[node_index].keyframe_frame_indices[_intermediate_animation_stream_scale].count;

				match_assert(THIS_FILE, 1906, keyframe_count>=1);

				*(unsigned long *)pointer = keyframe_count | (scale_keyframe_counts[compressed_node_index] << KEYFRAME_COUNT_BITS);
				pointer += sizeof(unsigned long);
				compressed_node_index++;
			}
		}

		match_assert(THIS_FILE, 1918, TOC.scale_keyframe_indices_offset+data_compressed_offset==(long)pointer-(long)data->address);

		for (node_index = 0; node_index<actor->nodes.count; node_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(nodes_with_scale_flags, node_index))
			{
				intermediate_animation_actor_node const *node = &actor->nodes[node_index];
				short keyframe_count = node->keyframe_frame_indices[_intermediate_animation_stream_scale].count;

				match_assert(THIS_FILE, 1928, keyframe_count>=1);

				for (keyframe_index = 0; keyframe_index<keyframe_count; keyframe_index++)
				{
					word frame_index = node->keyframe_frame_indices[_intermediate_animation_stream_scale][keyframe_index];

					if (animation_type==_animation_overlay)
					{
						frame_index--;
					}

					match_assert(THIS_FILE, 1940, frame_index < animation->frame_count);

					if (keyframe_index==keyframe_count-1)
					{
						match_assert(THIS_FILE, 1943, frame_index == animation->frame_count-1);
					}

					*(word *)pointer = frame_index;
					pointer += sizeof(word);
				}
			}
		}

		match_assert(THIS_FILE, 1951, TOC.scale_first_frame_data_offset+data_compressed_offset==(long)pointer-(long)data->address);

		match_assert(THIS_FILE, 1984, TOC.scale_keyframe_data_offset+data_compressed_offset==(long)pointer-(long)data->address);

		for (node_index = 0; node_index<actor->nodes.count; node_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(nodes_with_scale_flags, node_index))
			{
				intermediate_animation_frame_node const *reference = &actor->frames[0].nodes[node_index];
				short keyframe_count = actor->nodes[node_index].keyframe_frame_indices[_intermediate_animation_stream_scale].count;

				match_assert(THIS_FILE, 1995, keyframe_count>=1);

				for (keyframe_index = 0; keyframe_index<keyframe_count; keyframe_index++)
				{
					intermediate_animation_frame_node const *frame_node = &actor->frames[actor->nodes[node_index].keyframe_frame_indices[_intermediate_animation_stream_scale][keyframe_index]].nodes[node_index];
					real scale;

					if (animation_type==_animation_overlay)
					{
						match_assert(THIS_FILE, 2006, reference->orientation.scale!=0.0f);
						match_assert(THIS_FILE, 2007, reference!=frame_node);
						scale = frame_node->orientation.scale/reference->orientation.scale;
					}
					else
					{
						scale = frame_node->orientation.scale;
					}

					*(real *)pointer = scale;
					pointer += sizeof(real);
				}
			}
		}

		match_assert(THIS_FILE, 2022, data_compressed_size+data_compressed_offset==(long)pointer-(long)data->address);
	}
	else
	{
		error(_error_immediate, "### FATAL_ERROR intermediate_animation_compression: out of memory");
		data_compressed_offset = 0;
		success = false;
	}

	return success;
}

static bool intermediate_animation_node__compress_builder(intermediate_animation *animation, intermediate_animation_actor *actor, short node_index, intermediate_animation_keyframe_tolerance const *tolerance)
{
	intermediate_animation_actor_node *node;
	bool success;
	short stream_type;

	match_assert(THIS_FILE, 2119, animation);
	match_assert(THIS_FILE, 2120, actor);

	node = &actor->nodes[node_index];
	match_assert(THIS_FILE, 2124, node);

	success = true;

	for (stream_type = 0; success && stream_type<NUMBER_OF_INTERMEDIATE_ANIMATION_STREAMS; stream_type++)
	{
		intermediate_animation_stream stream;

		match_assert(THIS_FILE, 2130, success);

		switch (stream_type)
		{
		case _intermediate_animation_stream_rotation:
			if (!BIT_VECTOR_TEST_FLAG(animation->animation->nodes_with_rotation_flags, node_index))
			{
				continue;
			}
			break;

		case _intermediate_animation_stream_translation:
			if (!BIT_VECTOR_TEST_FLAG(animation->animation->nodes_with_translation_flags, node_index))
			{
				continue;
			}
			break;

		case _intermediate_animation_stream_scale:
			if (!BIT_VECTOR_TEST_FLAG(animation->animation->nodes_with_scale_flags, node_index))
			{
				continue;
			}
			break;
		}

		stream.animation = animation;
		stream.actor = actor;
		stream.node = node;
		stream.node_index = node_index;
		stream.type = stream_type;
		stream.animation_type = animation->animation->type;
		stream.tolerance = tolerance;
		stream.first_frame_index = stream.animation_type==_animation_overlay ? 1 : 0;
		stream.last_frame_index = actor->frames.count - (stream.animation_type!=_animation_overlay ? 1 : 0) - 1;

		match_assert(THIS_FILE, 2174, stream.animation->animation->frame_count == (stream.last_frame_index - stream.first_frame_index + 1));

		fix_quaternion_flips(&stream);
		calc_stream_velocities(&stream);

		stream.keyframe_frame_indices[0] = stream.first_frame_index;
		stream.keyframe_count = 1;

		match_assert(THIS_FILE, 2184, stream.keyframe_frame_indices[stream.keyframe_count-1]!=NONE);

		while (success && stream.keyframe_frame_indices[stream.keyframe_count-1]<stream.last_frame_index)
		{
			match_assert(THIS_FILE, 2187, stream.keyframe_count<=MAXIMUM_FRAMES_PER_INTERMEDIATE_ANIMATION);

			success = intermediate_animation_node__get_next_keyframe(&stream);

			match_assert(THIS_FILE, 2192, stream.keyframe_frame_indices[stream.keyframe_count-1]>stream.keyframe_frame_indices[stream.keyframe_count-2]);
		}

		match_assert(THIS_FILE, 2195, stream.keyframe_frame_indices[stream.keyframe_count-1]==stream.last_frame_index);

		if (success)
		{
			success = intermediate_animation_node__save_compressed_keyframes(&stream) ? true : false;
		}
	}

	return success;
}

/* binary search for the last frame up to which all frames can be interpolated */
static bool intermediate_animation_node__get_next_keyframe(intermediate_animation_stream *stream)
{
	short low_index = stream->keyframe_frame_indices[stream->keyframe_count-1] + 1;
	short high_index = stream->last_frame_index;
	short keyframe_index = low_index;
	quick_exit_test test;

	if (low_index>high_index)
	{
		return false;
	}

	while (true)
	{
		short middle_index;

		global_keyframe_test_count++;
		middle_index = ceil((low_index + high_index)*0.5f);

		if (intermediate_animation_node__test_next_frame_range_removable(stream, middle_index, &test)==true)
		{
			keyframe_index = middle_index;

			if (middle_index==high_index)
			{
				break;
			}

			low_index = middle_index;
		}
		else
		{
			if (middle_index==high_index)
			{
				break;
			}

			low_index = keyframe_index;
			high_index = middle_index;
		}
	}

	stream->keyframe_frame_indices[stream->keyframe_count] = keyframe_index;
	stream->keyframe_count++;

	return true;
}

static bool intermediate_animation_node__test_next_frame_range_removable(intermediate_animation_stream *stream, short end_idx, quick_exit_test *test)
{
	short start_idx = stream->keyframe_frame_indices[stream->keyframe_count-1];
	short frame_indices[MAXIMUM_FRAMES_PER_INTERMEDIATE_ANIMATION];
	byte interpolation_times[MAXIMUM_FRAMES_PER_INTERMEDIATE_ANIMATION];
	short index;

	match_assert(THIS_FILE, 2448, start_idx < end_idx);

	generate_breathe_array(start_idx + 1, end_idx - 1, frame_indices);

	for (index = 0; index<=end_idx - start_idx - 2; index++)
	{
		short frame_index = frame_indices[index];

		if (!intermediate_animation_frame__test_removable(stream, end_idx, frame_index, test, &interpolation_times[frame_index]))
		{
			return false;
		}
	}

	return true;
}

static bool intermediate_animation_frame__test_removable(intermediate_animation_stream *stream, short end_idx, short frame_index, quick_exit_test *test, byte *interpolation_time)
{
	short start_idx = stream->keyframe_frame_indices[stream->keyframe_count-1];
	intermediate_animation_frame_node *start_node = &stream->actor->frames[start_idx].nodes[stream->node_index];
	intermediate_animation_frame_node *end_node = &stream->actor->frames[end_idx].nodes[stream->node_index];
	intermediate_animation_frame_node *frame_node = &stream->actor->frames[frame_index].nodes[stream->node_index];
	real time = convert_frame_index_to_interpolation_time(start_idx, frame_index, end_idx);
	real error = 0.0f;
	double max_error = get_max_error(stream->velocities[frame_index]);

	switch (stream->type)
	{
	case _intermediate_animation_stream_rotation:
		get_estimated_quaternion_time_and_error_of_frame(stream->actor, stream->node_index, start_idx, frame_index, end_idx, &error, interpolation_time);
		break;

	case _intermediate_animation_stream_translation:
		{
			real_point3d translation;
			real_vector3d difference;

			points_interpolate(&start_node->orientation.translation, &end_node->orientation.translation, time, &translation);
			vector_from_points3d(&translation, &frame_node->orientation.translation, &difference);
			error = magnitude3d(&difference);
			max_error = translation_epsilons[stream->animation->animation->compression_setting];
		}
		break;

	case _intermediate_animation_stream_scale:
		{
			real scale;

			scalars_interpolate(start_node->orientation.scale, end_node->orientation.scale, time, &scale);
			error = fabs(scale - frame_node->orientation.scale);
			max_error = scale_epsilons[stream->animation->animation->compression_setting];
		}
		break;

	default:
		match_vassert(THIS_FILE, 2576, false, "false");
		break;
	}

	return error>=0.0f && error<=max_error;
}

void get_estimated_quaternion(intermediate_animation_actor const *actor, short node_index, short key0_idx, short key1_idx, real interpolation_time, real_quaternion *result)
{
	intermediate_animation_frame_node const *key0_node = &actor->frames[key0_idx].nodes[node_index];
	real_quaternion q0 = key0_node->compressed_orientation.rotation;
	intermediate_animation_frame_node const *key1_node = &actor->frames[key1_idx].nodes[node_index];
	real_quaternion q1 = key1_node->compressed_orientation.rotation;

	quaternions_interpolate_and_normalize(&q0, &q1, interpolation_time, result);
}

real convert_frame_index_to_interpolation_time(short key0_idx, short frame_index, short key1_idx)
{
	match_assert(THIS_FILE, 2728, key0_idx<frame_index);
	match_assert(THIS_FILE, 2729, key1_idx>frame_index);

	return (real)(frame_index - key0_idx)/(real)(key1_idx - key0_idx);
}

/* linear between vLow and vHigh */
real get_max_error(real velocity)
{
	real result;

	if (velocity<=vLow.x)
	{
		result = vLow.y;
	}
	else if (velocity>=vHigh.x)
	{
		result = vHigh.y;
	}
	else
	{
		double slope = (vHigh.y - vLow.y)/(vHigh.x - vLow.x);
		real intercept = vLow.y - vLow.x*slope;

		result = velocity*slope + intercept;

		match_assert(THIS_FILE, 2780, result < vHigh.y);
		match_assert(THIS_FILE, 2781, result > vLow.y);
	}
	return result;
}

/* degrees */
double angle_between_quaternions(real_quaternion *q0, real_quaternion *q1)
{
	real cosine = 0.0f;
	real angle;

	quaternions_dot(q0, q1, &cosine);

	if (cosine>1.0)
	{
		cosine = 1.0f;
	}

	if (cosine<-1.0)
	{
		cosine = -1.0f;
	}

	angle = 2.0f*acos(cosine);
	angle *= DEGREES_PER_RADIAN;

	if (angle==0.0f)
	{
		real di = q0->v.i - q1->v.i;
		real dj = q0->v.j - q1->v.j;
		real dk = q0->v.k - q1->v.k;
		real dw = q0->w - q1->w;

		angle = dw*dw;
		angle += di*di;
		angle += dk*dk;
		angle += dj*dj;
		angle = sqrt(angle);
	}

	return angle;
}

void calc_stream_velocities(intermediate_animation_stream *stream)
{
	short frame_index;

	for (frame_index = stream->first_frame_index+1; frame_index<=stream->last_frame_index-1; frame_index++)
	{
		intermediate_animation_frame_node *frame_node = &stream->actor->frames[frame_index].nodes[stream->node_index];
		real_quaternion current = frame_node->orientation.rotation;
		intermediate_animation_frame_node *next_frame_node = &stream->actor->frames[frame_index+1].nodes[stream->node_index];
		real_quaternion next = next_frame_node->orientation.rotation;
		double velocity = angle_between_quaternions(&current, &next);

		stream->velocities[frame_index] = velocity;
	}
}

void fix_quaternion_flips(intermediate_animation_stream *stream)
{
	short frame_index;

	for (frame_index = stream->first_frame_index+1; frame_index<=stream->last_frame_index-1; frame_index++)
	{
		real_quaternion *current = &stream->actor->frames[frame_index].nodes[stream->node_index].compressed_orientation.rotation;
		real_quaternion *next = &stream->actor->frames[frame_index+1].nodes[stream->node_index].compressed_orientation.rotation;
		real dot;

		quaternions_dot(current, next, &dot);

		if (dot<0.0)
		{
			next->v.i = -next->v.i;
			next->v.j = -next->v.j;
			next->v.k = -next->v.k;
			next->w = -next->w;
		}
	}
}

/* searches the time at which the interpolation comes closest to the frame */
real get_estimated_quaternion_time_of_frame(intermediate_animation_actor const *actor, short node_index, short key0_idx, short frame_index, short key1_idx)
{
	real time = 0.0f;
	intermediate_animation_frame_node const *key0_node = &actor->frames[key0_idx].nodes[node_index];
	intermediate_animation_frame_node const *key1_node = &actor->frames[key1_idx].nodes[node_index];
	intermediate_animation_frame_node const *frame_node = &actor->frames[frame_index].nodes[node_index];
	real_quaternion rotation = frame_node->compressed_orientation.rotation;
	real_quaternion q0 = key0_node->compressed_orientation.rotation;
	real_quaternion q1 = key1_node->compressed_orientation.rotation;

	quaternion_normalize(&rotation);
	quaternion_normalize(&q0);
	quaternion_normalize(&q1);

	if (!quaternions_are_equal(&q0, &q1))
	{
		double error1 = angle_between_quaternions(&rotation, &q1);
		double error0 = angle_between_quaternions(&rotation, &q0);
		double time1 = 1.0;
		double time0 = 0.0;
		long iteration;

		for (iteration = 0; iteration<NUMBER_OF_INTERPOLATION_TIME_ITERATIONS; iteration++)
		{
			real_quaternion estimated_rotation;
			double middle_time = (time0 + time1)*0.5;
			double middle_error;

			get_estimated_quaternion(actor, node_index, key0_idx, key1_idx, middle_time, &estimated_rotation);
			middle_error = angle_between_quaternions(&rotation, &estimated_rotation);

			if (error0<error1)
			{
				if (middle_error>error1)
				{
					break;
				}

				error1 = middle_error;
				time1 = middle_time;
			}
			else
			{
				if (middle_error>error0)
				{
					break;
				}

				error0 = middle_error;
				time0 = middle_time;
			}
		}

		time = error1<error0 ? time1 : time0;
	}

	return time;
}

void get_estimated_quaternion_time_and_error_of_frame(intermediate_animation_actor const *actor, short node_index, short key0_idx, short frame_index, short key1_idx, real *error, byte *interpolation_time)
{
	short end_idx = key1_idx;
	real time = get_estimated_quaternion_time_of_frame(actor, node_index, key0_idx, frame_index, end_idx);
	real byte_time = time*MAXIMUM_INTERPOLATION_TIME;
	real_quaternion *rotation = const_cast<real_quaternion *>(&actor->frames[frame_index].nodes[node_index].compressed_orientation.rotation);
	real_quaternion estimated_rotation;
	real floor_error;
	real ceiling_error;

	get_estimated_quaternion(actor, node_index, key0_idx, end_idx, floor(byte_time)/255.0, &estimated_rotation);
	floor_error = angle_between_quaternions(&estimated_rotation, rotation);
	get_estimated_quaternion(actor, node_index, key0_idx, end_idx, ceil(byte_time)/255.0, &estimated_rotation);
	ceiling_error = angle_between_quaternions(&estimated_rotation, rotation);
	get_estimated_quaternion(actor, node_index, key0_idx, end_idx, time, &estimated_rotation);
	angle_between_quaternions(&estimated_rotation, rotation);

	if (floor_error!=0.0f)
	{
		global_minimum_error = global_minimum_error<floor_error ? global_minimum_error : floor_error;
	}

	if (ceiling_error!=0.0f)
	{
		global_minimum_error = global_minimum_error<ceiling_error ? global_minimum_error : ceiling_error;
	}

	if (floor_error<ceiling_error)
	{
		*error = floor_error;
		*interpolation_time = floor(byte_time);
	}
	else
	{
		*error = ceiling_error;
		*interpolation_time = ceil(byte_time);
	}
}

/* the numbers from first_index to last_index: first the middle, then the middles of the halves, and so on */
void generate_breathe_array(short first_index, short last_index, short *indices)
{
	short last_indices[MAXIMUM_FRAMES_PER_INTERMEDIATE_ANIMATION];
	short first_indices[MAXIMUM_FRAMES_PER_INTERMEDIATE_ANIMATION];
	short write_index = 0;
	short range_index = 0;
	short range_count;

	first_indices[0] = first_index;
	last_indices[0] = last_index;
	range_count = 1;

	do
	{
		short first = first_indices[range_index];
		short last = last_indices[range_index];

		range_index++;

		if (first==last)
		{
			indices[write_index++] = first;
		}
		else if (fabs(last - first)==1.0)
		{
			indices[write_index++] = first;
			indices[write_index++] = last;
		}
		else
		{
			short middle = (first + last)*0.5;

			indices[write_index++] = middle;
			first_indices[range_count] = first;
			last_indices[range_count] = middle - 1;
			range_count++;
			first_indices[range_count] = middle + 1;
			last_indices[range_count] = last;
			range_count++;
		}
	}
	while (range_index<range_count);
}
