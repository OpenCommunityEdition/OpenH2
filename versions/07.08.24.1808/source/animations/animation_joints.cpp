/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/animations/animation_joints.h"

#include "animations/animation_constants.h"
#include "animations/animation_definitions.h"
#include "cseries/debug_memory.h"
#include "math/real_math.h"
#include "tag_files/files.h"
#include "tag_files/tag_groups.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Written from the code of tool: nothing of 2004 has this file. Only the names in the assertions and in the /RTC tables are the original's
   (bs, global_bs, number_vectors, index_one, index_two, MAXIMUM_FRAMES_PER_NODE, data_reference, reference, parent_directory, filename);
   everything else is named after what it does. */

/* ---------- constants */

#define THIS_FILE ".\\animations\\animation_joints.cpp"

enum
{
	MAXIMUM_FRAMES_PER_NODE = 10000
};

/* s_node_joint.type */
enum
{
	_node_joint_ball_socket = 0,
	_node_joint_hinge,
	_node_joint_no_movement,
	NUMBER_OF_NODE_JOINT_TYPES
};

/* animation_graph_node.flags, "node joint flags" of the tag */
enum
{
	_animation_node_ball_socket_bit = 0,
	_animation_node_hinge_bit,
	_animation_node_no_movement_bit
};

/* the two joints that each node is tested for */
enum
{
	_joint_pass_first = 0,
	_joint_pass_second,
	NUMBER_OF_JOINT_PASSES
};

/* ---------- types */

/* the directions of a node in all frames, and the cone that they lie in */
struct s_node_joint
{
	real_vector3d vectors[MAXIMUM_FRAMES_PER_NODE];
	real_vector3d base_vector;
	real angles[MAXIMUM_FRAMES_PER_NODE]; /* between each vector and the base vector */
	long sorted_indices[MAXIMUM_FRAMES_PER_NODE]; /* by angle */
	real_vector3d unused_vector; /* a guess: the code here does not use these 12 bytes */
	long number_vectors;
	real unused_values[2 * MAXIMUM_FRAMES_PER_NODE]; /* a guess, too */
	long unused_index; /* is only cleared */
	real scaled_maximum_angle;
	long type;
	real angle;
	real range_scale;
};

/* ---------- prototypes */

static long load_render_model(s_file_reference *data_reference);
static int __cdecl compare_node_angles(long const *index_one, long const *index_two);
static void compute_node_joints(s_node_joint *first_joints, s_node_joint *second_joints, long node_count, long animation_graph_index);
static void compute_animation_joints(long animation_graph_index);
static void collect_node_vectors(long animation_graph_index, real_orientation *second_orientations, real_matrix4x3 *first_matrices, real_orientation *first_orientations, real_matrix4x3 *second_matrices, s_node_joint *first_joints, s_node_joint *second_joints);

/* ---------- globals */

static char global_render_model_directory[256];
static long global_render_model_index;
static s_node_joint *global_bs;

/* ---------- public code */

bool get_animation_joints(long animation_graph_index, s_file_reference *data_reference)
{
	if (data_reference)
	{
		global_render_model_index = load_render_model(data_reference);

		if (global_render_model_index != NONE)
		{
			compute_animation_joints(animation_graph_index);
		}
	}

	return true;
}

/* ---------- private code */

/* data\a\b\animations\... -> the render model a\b\b */
static long load_render_model(s_file_reference *data_reference)
{
	char filename[256];
	char parent_directory[256];
	char *name;
	s_file_reference reference;

	match_assert(THIS_FILE, 110, data_reference);

	reference = *data_reference;
	file_reference_get_parent_directory(&reference, parent_directory);
	file_reference_get_directory(&reference, filename);
	name = strstr(filename, parent_directory);

	if (name)
	{
		*name = '\0';
		file_reference_create_from_path(&reference, filename, true);
		file_reference_get_parent_directory(&reference, global_render_model_directory);
		global_render_model_directory[strlen(global_render_model_directory) - 1] = '\0';
		csstrnzcat(filename, global_render_model_directory, sizeof(filename));
		name = filename + 5;

		return tag_load('mode', name, 3);
	}

	return NONE;
}

static int __cdecl compare_node_angles(long const *index_one, long const *index_two)
{
	int result = 0;

	match_assert(THIS_FILE, 145, global_bs);
	match_assert(THIS_FILE, 146, *index_one >= 0 && *index_one < MAXIMUM_FRAMES_PER_NODE);
	match_assert(THIS_FILE, 147, *index_two >= 0 && *index_two < MAXIMUM_FRAMES_PER_NODE);

	if (realcmp(global_bs->angles[*index_one] - global_bs->angles[*index_two], 0.0f))
	{
		return 0;
	}

	result = (int)(global_bs->angles[*index_one] * 10000000.0f - global_bs->angles[*index_two] * 10000000.0f);

	return result;
}

static void compute_node_joints(s_node_joint *first_joints, s_node_joint *second_joints, long node_count, long animation_graph_index)
{
	short node_index;
	short pass_index;
	c_model_animation_graph const *graph = c_model_animation_graph::get(animation_graph_index);

	for (node_index = 0; node_index < node_count; node_index++)
	{
		for (pass_index = 0; pass_index < NUMBER_OF_JOINT_PASSES; pass_index++)
		{
			s_node_joint *bs;
			s_node_joint *first_joint = &first_joints[node_index];
			long vector_index;
			long unused_0 = 0;
			long unused_1 = 0;

			global_bs = pass_index == _joint_pass_first ? &first_joints[node_index] : &second_joints[node_index];
			bs = global_bs;

			if (bs->number_vectors > 0)
			{
				scale_vector3d(&bs->base_vector, 1.0f / (real)bs->number_vectors, &bs->base_vector);
				normalize3d(&bs->base_vector);

				for (vector_index = 0; vector_index < bs->number_vectors; vector_index++)
				{
					real cosine;
					real angle = 0.0f;

					cosine = dot_product3d(&bs->vectors[vector_index], &bs->base_vector);

					if (!realcmp(cosine, 1.0f))
					{
						angle = fabs(acos(cosine));
					}

					bs->angles[vector_index] = angle;
					bs->sorted_indices[vector_index] = vector_index;
				}

				qsort(bs->sorted_indices, bs->number_vectors, sizeof(bs->sorted_indices[0]), (int (__cdecl *)(void const *, void const *))compare_node_angles);

				long unused_2 = 0;
				bool unused_3 = false;
				real fraction = 0.08f;
				real unused_4 = 0.0f;

				bs->unused_index = 0;
				bs->scaled_maximum_angle = bs->angles[bs->number_vectors - 1] / (real)bs->number_vectors * ((real)bs->number_vectors * fraction);

				if (realcmp(bs->scaled_maximum_angle, 0.0f))
				{
					if (pass_index == _joint_pass_first)
					{
						bs->angle = 0.0f;
						bs->type = _node_joint_no_movement;
					}
					else if (first_joint->type != _node_joint_no_movement)
					{
						bs->type = _node_joint_hinge;
						bs->angle = first_joint->angle;
					}
					else
					{
						bs->type = _node_joint_no_movement;
						bs->angle = 0.0f;
					}
				}
				else
				{
					long index = bs->number_vectors - 1;

					match_assert(THIS_FILE, 245, index >= 0 && index < bs->number_vectors);

					bs->type = _node_joint_ball_socket;
					bs->angle = bs->angles[bs->sorted_indices[index]];
				}

				if (realcmp(bs->angle, 0.0f) || (pass_index == _joint_pass_second && first_joints[node_index].type == _node_joint_no_movement))
				{
					bs->type = _node_joint_no_movement;
				}

				if (pass_index == _joint_pass_second)
				{
					animation_graph_node *node = graph->get_node(node_index);

					switch (bs->type)
					{
						case _node_joint_ball_socket:
						{
							s_node_joint *joint = &first_joints[node_index];

							node->flags = FLAG(_animation_node_ball_socket_bit);
							node->base_vector = joint->base_vector;
							node->range = fabs(joint->angle) * joint->range_scale;
							break;
						}
						case _node_joint_hinge:
						{
							node->flags = FLAG(_animation_node_hinge_bit);
							node->base_vector = first_joint->base_vector;
							node->range = fabs(first_joint->angle) * first_joint->range_scale;

							if (!realcmp(first_joint->range_scale, 1.0f))
							{
								node->flags = FLAG(_animation_node_ball_socket_bit);
							}
							break;
						}
						case _node_joint_no_movement:
						{
							node->flags = FLAG(_animation_node_no_movement_bit);
							node->base_vector = *global_zero_vector3d;
							node->range = 0.0f;
							break;
						}
						default:
						{
							match_halt(THIS_FILE, 298);
							break;
						}
					}
				}
			}
			else
			{
				animation_graph_node *node = graph->get_node(node_index);

				node->flags = FLAG(_animation_node_no_movement_bit);
				node->base_vector = *global_zero_vector3d;
				node->range = 0.0f;
			}
		}
	}
}

static void compute_animation_joints(long animation_graph_index)
{
	real_orientation *first_orientations;
	real_orientation *second_orientations;
	real_matrix4x3 *first_matrices;
	real_matrix4x3 *second_matrices;
	long node_count;
	c_model_animation_graph const *graph;
	s_node_joint *first_joints;
	s_node_joint *second_joints;

	graph = c_model_animation_graph::get(animation_graph_index);
	node_count = k_max_nodes_per_animation;

	match_assert(THIS_FILE, 339, node_count <= k_max_nodes_per_animation);

	first_orientations = (real_orientation *)match_malloc(THIS_FILE, 342, node_count * sizeof(real_orientation));
	second_orientations = (real_orientation *)match_malloc(THIS_FILE, 343, node_count * sizeof(real_orientation));
	first_matrices = (real_matrix4x3 *)match_malloc(THIS_FILE, 344, node_count * sizeof(real_matrix4x3));
	second_matrices = (real_matrix4x3 *)match_malloc(THIS_FILE, 345, node_count * sizeof(real_matrix4x3));
	first_joints = (s_node_joint *)match_malloc(THIS_FILE, 346, node_count * sizeof(s_node_joint));
	second_joints = (s_node_joint *)match_malloc(THIS_FILE, 347, node_count * sizeof(s_node_joint));

	csmemset(first_joints, 0, node_count * sizeof(s_node_joint));
	csmemset(second_joints, 0, node_count * sizeof(s_node_joint));
	collect_node_vectors(animation_graph_index, second_orientations, first_matrices, first_orientations, second_matrices, first_joints, second_joints);
	compute_node_joints(first_joints, second_joints, graph->get_node_count(), animation_graph_index);

	match_free(THIS_FILE, 357, first_joints);
	match_free(THIS_FILE, 358, second_joints);
	match_free(THIS_FILE, 359, first_orientations);
	match_free(THIS_FILE, 360, second_orientations);
	match_free(THIS_FILE, 361, first_matrices);
	match_free(THIS_FILE, 362, second_matrices);
}

/* empty in the original, too; the name is a guess: it stands where the vectors of the frames would be collected */
static void collect_node_vectors(long animation_graph_index, real_orientation *second_orientations, real_matrix4x3 *first_matrices, real_orientation *first_orientations, real_matrix4x3 *second_matrices, s_node_joint *first_joints, s_node_joint *second_joints)
{
}
