/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/animations/animation_joints.h"

/* ---------- constants */

#define THIS_FILE "animations\\animation_joints.cpp"

#define BALL_AND_SOCKET_RANGE_SCALE 0.08f

enum
{
	MAXIMUM_FRAMES_PER_NODE = 10000
};

/* the axes of a node */
enum
{
	_joint_axis_primary = 0,
	_joint_axis_secondary,
	NUMBER_OF_JOINT_AXES
};

/* ball_and_socket_data.type */
enum
{
	_joint_type_ball_and_socket = 0,
	_joint_type_hinge,
	_joint_type_no_movement
};

/* ---------- types */

/* the directions of one axis of a node in all frames */
struct ball_and_socket_data
{
	real_vector3d vectors[MAXIMUM_FRAMES_PER_NODE];
	real_vector3d base_vector;
	real rotations[MAXIMUM_FRAMES_PER_NODE];
	long sorted_indices[MAXIMUM_FRAMES_PER_NODE];
	real_vector3d unknown_30D4C;
	long number_vectors;
	long unknown_30D5C[2][MAXIMUM_FRAMES_PER_NODE];
	long unknown_445DC;
	real average_range;
	long type;
	real range;
	real range_scale;
};

/* ---------- prototypes */

static long get_model_from_file_reference(file_reference *data_reference);
static int global_qsort_current_bs_rotations(int const *index_one, int const *index_two);
static void calc_joint_statistics(ball_and_socket_data *primary_axes, ball_and_socket_data *secondary_axes, int node_count, long animation_graph_index);
static void calc_object_animation_joints(long animation_graph_index);

/* ---------- globals */

static char const *joint_names[] =
{
	"floodcombat elite",
	"floodcombat elite",
	"spine",
	"l forearm",
	"l hand",
	"grunt",
	"elite",
	"neck",
	"mandible"
};
static real joint_fraction = 0.9f;

static char global_parent_directory_name[256];
static long global_model_index;
static ball_and_socket_data *global_bs;

/* ---------- code */

bool get_animation_joints(long animation_graph_index, file_reference *data_reference)
{
	if (data_reference)
	{
		global_model_index = get_model_from_file_reference(data_reference);

		if (global_model_index!=NONE)
		{
			calc_object_animation_joints(animation_graph_index);
		}
	}

	return true;
}

static long get_model_from_file_reference(file_reference *data_reference)
{
	file_reference model_reference;
	char animations_directory_name[256];
	char model_name[256];
	char *animations_directory;

	match_assert(THIS_FILE, 110, data_reference);

	model_reference = *data_reference;
	file_reference_get_name(&model_reference, FLAG(_name_parent_directory_bit), animations_directory_name);
	file_reference_get_name(&model_reference, FLAG(_name_directory_bit), model_name);

	animations_directory = strstr(model_name, animations_directory_name);

	if (animations_directory)
	{
		*animations_directory = '\0';
		file_reference_create_from_path(&model_reference, model_name, true);
		file_reference_get_name(&model_reference, FLAG(_name_parent_directory_bit), global_parent_directory_name);
		global_parent_directory_name[strlen(global_parent_directory_name)-1] = '\0';
		strcat(model_name, global_parent_directory_name);

		return tag_load(RENDER_MODEL_DEFINITION_TAG, &model_name[sizeof("data\\")-1], FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit));
	}

	return NONE;
}

static int global_qsort_current_bs_rotations(int const *index_one, int const *index_two)
{
	match_assert(THIS_FILE, 145, global_bs);
	match_assert(THIS_FILE, 146, *index_one >= 0 && *index_one < MAXIMUM_FRAMES_PER_NODE);
	match_assert(THIS_FILE, 147, *index_two >= 0 && *index_two < MAXIMUM_FRAMES_PER_NODE);

	if (realcmp(global_bs->rotations[*index_one], global_bs->rotations[*index_two]))
	{
		return 0;
	}

	return global_bs->rotations[*index_one]*10000000.0f - global_bs->rotations[*index_two]*10000000.0f;
}

static void calc_joint_statistics(ball_and_socket_data *primary_axes, ball_and_socket_data *secondary_axes, int node_count, long animation_graph_index)
{
	animation_graph *graph = static_cast<animation_graph *>(tag_get(MODEL_ANIMATION_GRAPH_TAG, animation_graph_index));
	short node_index;

	for (node_index = 0; node_index<node_count; node_index++)
	{
		short axis;

		for (axis = 0; axis<NUMBER_OF_JOINT_AXES; axis++)
		{
			ball_and_socket_data *primary_bs = &primary_axes[node_index];
			ball_and_socket_data *secondary_bs = &secondary_axes[node_index];
			ball_and_socket_data *bs;

			if (axis==_joint_axis_primary)
			{
				global_bs = primary_bs;
			}
			else
			{
				global_bs = secondary_bs;
			}
			bs = global_bs;

			if (bs->number_vectors>0)
			{
				long index;
				long vector_count = bs->number_vectors;

				scale_vector3d(&bs->base_vector, 1.0f/vector_count, &bs->base_vector);
				normalize3d(&bs->base_vector);

				for (index = 0; index<bs->number_vectors; index++)
				{
					real rotation = 0.0f;
					real cosine = dot_product3d(&bs->vectors[index], &bs->base_vector);

					if (!realcmp(cosine, 1.0f))
					{
						rotation = fabs(acos(cosine));
					}

					bs->rotations[index] = rotation;
					bs->sorted_indices[index] = index;
				}

				qsort(bs->sorted_indices, bs->number_vectors, sizeof(long), reinterpret_cast<int (__cdecl *)(void const *, void const *)>(global_qsort_current_bs_rotations));

				bs->unknown_445DC = 0;
				real average_range = bs->rotations[bs->number_vectors-1]/bs->number_vectors;
				real scale = bs->number_vectors*BALL_AND_SOCKET_RANGE_SCALE;

				bs->average_range = average_range*scale;

				if (realcmp(bs->average_range, 0.0f))
				{
					if (axis==_joint_axis_primary)
					{
						bs->range = 0.0f;
						bs->type = _joint_type_no_movement;
					}
					else if (primary_bs->type!=_joint_type_no_movement)
					{
						bs->type = _joint_type_hinge;
						bs->range = primary_bs->range;
					}
					else
					{
						bs->type = _joint_type_no_movement;
						bs->range = 0.0f;
					}
				}
				else
				{
					long index = bs->number_vectors-1;

					match_assert(THIS_FILE, 245, index >= 0 && index < bs->number_vectors);

					bs->type = _joint_type_ball_and_socket;
					long rotation_index = bs->sorted_indices[index];

					bs->range = bs->rotations[rotation_index];
				}

				if (realcmp(bs->range, 0.0f) || (axis==_joint_axis_secondary && primary_bs->type==_joint_type_no_movement))
				{
					bs->type = _joint_type_no_movement;
				}

				if (axis==_joint_axis_secondary)
				{
					animation_graph_node *node = TAG_BLOCK_GET_ELEMENT(&graph->nodes, node_index, animation_graph_node);
					long type = bs->type;

					switch (type)
					{
					case _joint_type_ball_and_socket:
						node->flags = FLAG(_animation_graph_node_ball_socket_bit);
						node->base_vector = primary_bs->base_vector;
						node->range = fabs(primary_bs->range)*primary_bs->range_scale;
						break;

					case _joint_type_hinge:
						node->flags = FLAG(_animation_graph_node_hinge_bit);
						node->base_vector = primary_bs->base_vector;
						node->range = fabs(primary_bs->range)*primary_bs->range_scale;

						if (!realcmp(primary_bs->range_scale, 1.0f))
						{
							node->flags = FLAG(_animation_graph_node_ball_socket_bit);
						}
						break;

					case _joint_type_no_movement:
						node->flags = FLAG(_animation_graph_node_no_movement_bit);
						node->base_vector = *global_zero_vector3d;
						node->range = 0.0f;
						break;

					default:
						match_halt(THIS_FILE, 298);
						break;
					}
				}
			}
			else
			{
				animation_graph_node *node = TAG_BLOCK_GET_ELEMENT(&graph->nodes, node_index, animation_graph_node);

				node->flags = FLAG(_animation_graph_node_no_movement_bit);
				node->base_vector = *global_zero_vector3d;
				node->range = 0.0f;
			}
		}
	}
}

static void calc_object_animation_joints(long animation_graph_index)
{
	animation_graph *graph = static_cast<animation_graph *>(tag_get(MODEL_ANIMATION_GRAPH_TAG, animation_graph_index));
	real_orientation *current_node_orientations = static_cast<real_orientation *>(match_malloc(THIS_FILE, 341, MAXIMUM_NODES_PER_ANIMATION*sizeof(real_orientation)));
	real_orientation *previous_node_orientations = static_cast<real_orientation *>(match_malloc(THIS_FILE, 342, MAXIMUM_NODES_PER_ANIMATION*sizeof(real_orientation)));
	real_matrix4x3 *current_node_matrices = static_cast<real_matrix4x3 *>(match_malloc(THIS_FILE, 343, MAXIMUM_NODES_PER_ANIMATION*sizeof(real_matrix4x3)));
	real_matrix4x3 *previous_node_matrices = static_cast<real_matrix4x3 *>(match_malloc(THIS_FILE, 344, MAXIMUM_NODES_PER_ANIMATION*sizeof(real_matrix4x3)));
	ball_and_socket_data *primary_axes = static_cast<ball_and_socket_data *>(match_malloc(THIS_FILE, 345, MAXIMUM_NODES_PER_ANIMATION*sizeof(ball_and_socket_data)));
	ball_and_socket_data *secondary_axes = static_cast<ball_and_socket_data *>(match_malloc(THIS_FILE, 346, MAXIMUM_NODES_PER_ANIMATION*sizeof(ball_and_socket_data)));

	csmemset(primary_axes, 0, MAXIMUM_NODES_PER_ANIMATION*sizeof(ball_and_socket_data));
	csmemset(secondary_axes, 0, MAXIMUM_NODES_PER_ANIMATION*sizeof(ball_and_socket_data));

	calc_joint_statistics(primary_axes, secondary_axes, graph->nodes.count, animation_graph_index);

	match_free(THIS_FILE, 356, current_node_orientations);
	match_free(THIS_FILE, 357, previous_node_orientations);
	match_free(THIS_FILE, 358, current_node_matrices);
	match_free(THIS_FILE, 359, previous_node_matrices);
}
