/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/animations/model_animation_production_status.h"

#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\animations\\model_animation_production_status.cpp"

enum
{
	k_test_orientation_count = 4096
};

/* ---------- types */

typedef bool (*model_animation_test_proc)(long animation_graph_index, c_model_animation *animation);

struct s_node_component_counts
{
	long rotation;
	long translation;
	long scale;
};

/* ---------- prototypes */

static bool test_production_flag(long animation_graph_index, c_model_animation *animation);
static bool count_animated_nodes(long animation_graph_index, c_model_animation *animation);
static void for_each_animation_in_directory(char const *directory, model_animation_test_proc test_animation, bool save_tags);
static void randomize_orientation(real_orientation *orientation);
static void truncate_orientation(real_orientation *orientation);

/* ---------- globals */

static s_node_component_counts total_nodes;
static s_node_component_counts total_frames;
static s_node_component_counts total_animations;
static s_node_component_counts total_single_component_animations;
static s_node_component_counts total_full_node_animations;
static s_node_component_counts total_root_animations;

/* ---------- code */

static bool test_production_flag(long animation_graph_index, c_model_animation *animation)
{
	if (TEST_FLAG(animation->production_flags, 1))
	{
		printf("%s => %s\n", tag_get_name(animation_graph_index), string_id_get_string_const(animation->name));

		return true;
	}

	return false;
}

static bool count_animated_nodes(long animation_graph_index, c_model_animation *animation)
{
	if (animation->data_sizes.contains_animated_node_flags_data())
	{
		c_animation_data animation_data;
		animation->get_local_animation_data(&animation_data);

		unsigned long const *rotation_flags = animation_data.get_animated_rotation_flags();
		unsigned long const *translation_flags = animation_data.get_animated_translation_flags();
		unsigned long const *scale_flags = animation_data.get_animated_scale_flags();
		long rotation_count = 0;
		long translation_count = 0;
		long scale_count = 0;
		long node_index = 0;
		long node_count = animation->node_count;

		for (; node_index < node_count; node_index++)
		{
			rotation_count += BIT_VECTOR_TEST_FLAG(rotation_flags, node_index);
			translation_count += BIT_VECTOR_TEST_FLAG(translation_flags, node_index);
			scale_count += BIT_VECTOR_TEST_FLAG(scale_flags, node_index);
		}

		if (rotation_count > 0 || translation_count > 0 || scale_count > 0)
		{
			if (rotation_count > 0 && translation_count == 0 && scale_count == 0)
			{
				total_single_component_animations.rotation++;
			}
			if (rotation_count == 0 && translation_count > 0 && scale_count == 0)
			{
				total_single_component_animations.translation++;
			}
			if (rotation_count == 0 && translation_count == 0 && scale_count > 0)
			{
				total_single_component_animations.scale++;
			}

			if (rotation_count == node_count)
			{
				total_full_node_animations.rotation++;
			}
			if (translation_count == node_count)
			{
				total_full_node_animations.translation++;
			}
			if (scale_count == node_count)
			{
				total_full_node_animations.scale++;
			}

			if (rotation_count == 1 && BIT_VECTOR_TEST_FLAG(rotation_flags, 0))
			{
				total_root_animations.rotation++;
			}
			if (translation_count == 1 && BIT_VECTOR_TEST_FLAG(translation_flags, 0))
			{
				total_root_animations.translation++;
			}
			if (scale_count == 1 && BIT_VECTOR_TEST_FLAG(scale_flags, 0))
			{
				total_root_animations.scale++;
			}

			total_animations.rotation += rotation_count > 0;
			total_animations.translation += translation_count > 0;
			total_animations.scale += scale_count > 0;
			total_nodes.rotation += rotation_count;
			total_nodes.translation += translation_count;
			total_nodes.scale += scale_count;
			total_frames.rotation += animation->frame_count * rotation_count;
			total_frames.translation += animation->frame_count * translation_count;
			total_frames.scale += animation->frame_count * scale_count;

			printf("%s => %s (r%i, t%i, s%i)\n",
				tag_get_name(animation_graph_index),
				string_id_get_string_const(animation->name),
				rotation_count,
				translation_count,
				scale_count);

			return true;
		}
	}

	return false;
}

static void for_each_animation_in_directory(char const *directory, model_animation_test_proc test_animation, bool save_tags)
{
	void *tag_file_index;
	long total_animations_found;
	long total_graphs_found;

	match_assert(THIS_FILE, 185, directory);

	tag_file_index = tag_file_index_build(NULL, NULL, directory, false);
	total_animations_found = 0;
	total_graphs_found = 0;
	if (tag_file_index)
	{
		tag_file_index_iterator iterator;
		tag_file_index_file file;

		tag_file_index_iterator_new(&iterator, tag_file_index, MODEL_ANIMATION_GRAPH_TAG, NULL, false);
		printf("Searching \\tags\\%s and all subdirectories...\n", directory);

		while (tag_file_index_iterator_next(&iterator, &file))
		{
			long animation_graph_index = tag_load(file.group_tag, file.name, FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_accept_corrupt_data_bit));

			if (animation_graph_index != NONE)
			{
				bool save_tag = false;
				bool graph_counted = false;
				c_model_animation_graph *graph = c_model_animation_graph::get_writable(animation_graph_index);
				long animation_count = graph->get_animation_count();

				for (long animation_index = 0; animation_index < animation_count; animation_index++)
				{
					if (test_animation(animation_graph_index, graph->get_local_writable_animation(animation_index)))
					{
						save_tag = save_tags;
						total_animations_found++;

						if (!graph_counted)
						{
							graph_counted = true;
							total_graphs_found++;
						}
					}
				}

				if (save_tag)
				{
					if (tag_read_only(animation_graph_index))
					{
						printf("Unable to save tag %s. Maybe you should check it out Einstein.\n", tag_get_name(animation_graph_index));
					}
					tag_save(animation_graph_index);
				}
				else
				{
					tag_unload(animation_graph_index);
				}
			}
		}

		printf("Finished. %i Animations found in %i graphs\n", total_animations_found, total_graphs_found);
	}
}

void model_animation_status(char **arguments)
{
	for_each_animation_in_directory(arguments[0], test_production_flag, false);
}


#line 270 ".\\animations\\model_animation_production_status.cpp"
static void randomize_orientation(real_orientation *orientation)
{
	real_vector3d axis;

	axis.i = local_real_random_range(NULL, -100.0f, 100.0f);
	axis.j = local_real_random_range(NULL, -100.0f, 100.0f);
	axis.k = local_real_random_range(NULL, -100.0f, 100.0f);
	normalize3d(&axis);
	quaternion_from_angle_and_vector(&orientation->rotation, local_real_random_range(NULL, -100.0f, 100.0f), &axis);
	orientation->translation.x = local_real_random_range(NULL, -100.0f, 100.0f);
	orientation->translation.y = local_real_random_range(NULL, -100.0f, 100.0f);
	orientation->translation.z = local_real_random_range(NULL, -100.0f, 100.0f);
	orientation->scale = 1.0f;
}

/* what is left of an orientation after it was written to a text file */
static void truncate_orientation(real_orientation *orientation)
{
	char string[32];

	csnzprintf(string, sizeof(string), "%.010f", orientation->rotation.v.i);
	sscanf(string, "%f", &orientation->rotation.v.i);
	csnzprintf(string, sizeof(string), "%.010f", orientation->rotation.v.j);
	sscanf(string, "%f", &orientation->rotation.v.j);
	csnzprintf(string, sizeof(string), "%.010f", orientation->rotation.v.k);
	sscanf(string, "%f", &orientation->rotation.v.k);
	csnzprintf(string, sizeof(string), "%.010f", orientation->rotation.w);
	sscanf(string, "%f", &orientation->rotation.w);
	csnzprintf(string, sizeof(string), "%.010f", orientation->translation.x);
	sscanf(string, "%f", &orientation->translation.x);
	csnzprintf(string, sizeof(string), "%.010f", orientation->translation.y);
	sscanf(string, "%f", &orientation->translation.y);
	csnzprintf(string, sizeof(string), "%.010f", orientation->translation.z);
	sscanf(string, "%f", &orientation->translation.z);
	csnzprintf(string, sizeof(string), "%.010f", orientation->scale);
	sscanf(string, "%f", &orientation->scale);
}

void model_animation_count(char **arguments)
{
	char const *directory = arguments[0];

	printf("*\n");
	printf("*\n");
	printf("* ANIMATED NODE STATS\n");
	printf("*\n");
	printf("*\n");
	for_each_animation_in_directory(directory, count_animated_nodes, false);
	printf("TOTAL NODES: (r:%i, t:%i, s:%i)\n", total_nodes.rotation, total_nodes.translation, total_nodes.scale);
	printf("TOTAL FRAMES: (r:%i, t:%i, s:%i)\n", total_frames.rotation, total_frames.translation, total_frames.scale);
	printf("TOTAL ANIMS WITH EACH COMPONENT: (r:%i, t:%i, s:%i)\n", total_animations.rotation, total_animations.translation, total_animations.scale);
	printf("TOTAL ANIMS WITH ONE COMPONENT ONLY: (r:%i, t:%i, s:%i) \n", total_single_component_animations.rotation, total_single_component_animations.translation, total_single_component_animations.scale);
	printf("TOTAL ANIMS WITH FULL NODE ANIMATION: (r:%i, t:%i, s:%i) \n", total_full_node_animations.rotation, total_full_node_animations.translation, total_full_node_animations.scale);
	printf("TOTAL ANIMS WITH ROOT ANIMATION ONLY: (r:%i, t:%i, s:%i) \n", total_root_animations.rotation, total_root_animations.translation, total_root_animations.scale);
	printf("\n");
	printf("\n");
	printf("*\n");
	printf("*\n");
	printf("* NON-ROOT TRANSLATION STATS\n");
	printf("*\n");
	printf("*\n");
	printf("*\n");
	printf("*\n");
	printf("* TESTING ACCURACY\n");
	printf("*\n");
	printf("*\n");

	{
		real_orientation local_orientations[k_test_orientation_count];
		real_orientation solved_orientations[k_test_orientation_count];
		real_orientation world_orientations[k_test_orientation_count];
		real_orientation inverse;
		real_orientation truncated_parent;
		real_orientation parent;
		real maximum_error;
		real maximum_truncated_error;
		long i;

		randomize_orientation(&parent);
		for (i = 0; i < k_test_orientation_count; i++)
		{
			randomize_orientation(&local_orientations[i]);
			orientations_multiply(&local_orientations[i], &parent, &world_orientations[i]);
		}

		for (i = 0; i < k_test_orientation_count; i++)
		{
			orientation_inverse(&local_orientations[i], &inverse);
			orientations_multiply(&inverse, &world_orientations[i], &solved_orientations[i]);
		}

		maximum_error = 0.0f;
		for (i = 0; i < k_test_orientation_count; i++)
		{
			real error = (real)fabs(distance3d(&parent.translation, &solved_orientations[i].translation));

			maximum_error = MAX(maximum_error, error);
		}

		printf("Testing parent-relative orientation solving...\n");
		printf("Max Error %.08f\n", maximum_error);

		csmemcpy(&truncated_parent, &parent, sizeof(truncated_parent));
		truncate_orientation(&truncated_parent);

		maximum_error = 0.0f;
		maximum_truncated_error = 0.0f;
		for (i = 0; i < k_test_orientation_count; i++)
		{
			real error;
			real truncated_error;

			truncate_orientation(&world_orientations[i]);
			truncate_orientation(&local_orientations[i]);
			orientation_inverse(&local_orientations[i], &inverse);
			orientations_multiply(&inverse, &world_orientations[i], &solved_orientations[i]);

			error = (real)fabs(distance3d(&parent.translation, &solved_orientations[i].translation));
			maximum_error = MAX(maximum_error, error);
			truncated_error = (real)fabs(distance3d(&truncated_parent.translation, &solved_orientations[i].translation));
			maximum_truncated_error = MAX(maximum_truncated_error, truncated_error);
		}

		printf("\n");
		printf("Testing truncated parent-relative orientation solving...\n");
		printf("Max Error %.08f\n", maximum_error);
		printf("Max Truncated Error %.08f\n", maximum_truncated_error);
	}
}
