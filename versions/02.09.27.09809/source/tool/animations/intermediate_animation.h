#ifndef __INTERMEDIATE_ANIMATION_H__
#define __INTERMEDIATE_ANIMATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/array.h"

/* ---------- constants */

enum
{
	MAXIMUM_FRAMES_PER_INTERMEDIATE_ANIMATION = 2048,
	MAXIMUM_ACTORS_PER_INTERMEDIATE_ANIMATION = 32,
	MAXIMUM_NODES_PER_INTERMEDIATE_ANIMATION = 256
};

/* global_version_number: the versions of the exported files */
enum
{
	FIRST_INTERMEDIATE_ANIMATION_VERSION = 16390,
	INTERMEDIATE_ANIMATION_NODE_NAMES_VERSION = 16391,
	INTERMEDIATE_ANIMATION_NODE_HIERARCHY_VERSION = 16392,
	INTERMEDIATE_ANIMATION_VERSION = 16394,
	INTERMEDIATE_ANIMATION_BIPED_CONTROL_VERSION = 16395
};

/* intermediate_animation_actor_node.keyframe_frame_indices */
enum
{
	_intermediate_animation_stream_rotation = 0,
	_intermediate_animation_stream_translation,
	_intermediate_animation_stream_scale,
	NUMBER_OF_INTERMEDIATE_ANIMATION_STREAMS
};

/* ---------- types */

enum string_id;
struct animation;
struct s_file_reference;

class intermediate_animation_frame_node
{
public:
	intermediate_animation_frame_node()
	{
		orientation = *global_identity_orientation;
		compressed_orientation = *global_identity_orientation;
		local_matrix = *global_identity4x3;
		world_matrix = *global_identity4x3;
		compressed_local_matrix = *global_identity4x3;
		compressed_world_matrix = *global_identity4x3;
		default_translation = *global_origin3d;
		unknown_11C = *global_origin3d;
		unknown_128 = *global_origin3d;
	}

	real_orientation orientation;
	real_orientation compressed_orientation;
	real_orientation exported_orientation;
	real_matrix4x3 local_matrix;
	real_matrix4x3 world_matrix;
	real_matrix4x3 compressed_local_matrix;
	real_matrix4x3 compressed_world_matrix;
	real_point3d default_translation;
	real_point3d unknown_11C;
	real_point3d unknown_128;
};

class intermediate_animation_frame
{
public:
	array_template<intermediate_animation_frame_node> nodes;
};

class intermediate_animation_actor_node
{
public:
	intermediate_animation_actor_node()
	{
		name[0] = '\0';
		parent_node_index = NONE;
		first_child_node_index = NONE;
		next_sibling_node_index = NONE;
		touches_world = false;
		child_touches_world = false;
		descendant_touches_world = false;
	}

	void operator=(intermediate_animation_actor_node const &node)
	{
		long index;

		csmemcpy(name, node.name, sizeof(name));
		parent_node_index = node.parent_node_index;
		first_child_node_index = node.first_child_node_index;
		next_sibling_node_index = node.next_sibling_node_index;
		touches_world = node.touches_world;
		child_touches_world = node.child_touches_world;
		descendant_touches_world = node.descendant_touches_world;

		unknown_50.resize_fill(node.unknown_50.count, 0);
		for (index = 0; index<unknown_50.count; index++)
		{
			*unknown_50.get_element(index) = *node.unknown_50.get_element(index);
		}

		for (long stream_index = 0; stream_index<NUMBER_OF_INTERMEDIATE_ANIMATION_STREAMS; stream_index++)
		{
			keyframe_frame_indices[stream_index].resize_fill(node.keyframe_frame_indices[stream_index].count, 0);

			/* an original bug: the count of the other array */
			for (index = 0; index<unknown_50.count; index++)
			{
				*keyframe_frame_indices[stream_index].get_element(index) = *node.keyframe_frame_indices[stream_index].get_element(index);
			}
		}
	}

	char name[32];
	short parent_node_index;
	short first_child_node_index;
	short next_sibling_node_index;
	bool touches_world;
	bool child_touches_world;
	bool descendant_touches_world;
	array_template<short> keyframe_frame_indices[NUMBER_OF_INTERMEDIATE_ANIMATION_STREAMS];
	array_template<long> unknown_50;
};

class intermediate_animation_actor
{
public:
	intermediate_animation_actor()
	{
		name[0] = '\0';
		node_count = NONE;
		node_list_checksum = 0;
		biped_control_orientations.clear();
	}

	real_orientation *get_biped_control_orientation(long frame_index);

	char name[32];
	short node_count;
	long node_list_checksum;
	array_template<intermediate_animation_frame> frames;
	array_template<intermediate_animation_actor_node> nodes;
	array_template<real_orientation> biped_control_orientations;
};

class intermediate_animation
{
public:
	intermediate_animation()
	{
		parent_directory_name[0] = '\0';
		name[0] = '\0';
		export_time = NONE;
		frame_rate = -1.0f;
		frame_count = NONE;
	}

	char parent_directory_name[256];
	char name[256];
	long export_time;
	unsigned long file_checksum;
	real frame_rate;
	short frame_count;
	array_template<intermediate_animation_actor> actors;
};

/* ---------- prototypes/INTERMEDIATE_ANIMATION.CPP */

intermediate_animation *intermediate_animation_new_from_jma(s_file_reference *file);
void intermediate_animation_delete(intermediate_animation *animation);
void intermediate_actor_get_animated_node_flags(long animation_type, unsigned long *translation_flags, unsigned long *rotation_flags, unsigned long *scale_flags, long bit_count, intermediate_animation_actor const *actor);
bool intermediate_actor_build_frame_info(long frame_info_type, long animation_type, long frame_count, dynamic_array *frame_info_data, intermediate_animation_actor *intermediate_actor, string_id root_node_name);
bool intermediate_actor_build_uncompressed_data(unsigned long const *translation_flags, unsigned long const *rotation_flags, unsigned long const *scale_flags, array_template<byte> *uncompressed_data, long node_count, long frame_count, long animation_type, intermediate_animation_actor const *intermediate_actor);

/* ---------- globals */

extern long global_version_number;

#endif // __INTERMEDIATE_ANIMATION_H__
