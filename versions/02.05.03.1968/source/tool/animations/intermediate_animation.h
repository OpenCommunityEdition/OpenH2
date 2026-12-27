#ifndef __INTERMEDIATE_ANIMATION_H__
#define __INTERMEDIATE_ANIMATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "memory/array.h"

/* ---------- constants */

enum
{
	MAXIMUM_FRAMES_PER_INTERMEDIATE_ANIMATION = 2048,
	MAXIMUM_ACTORS_PER_INTERMEDIATE_ANIMATION = 32,
	MAXIMUM_NODES_PER_INTERMEDIATE_ANIMATION = 128
};

/* global_version_number: the versions of the exported files */
enum
{
	FIRST_INTERMEDIATE_ANIMATION_VERSION = 16390,
	INTERMEDIATE_ANIMATION_NODE_NAMES_VERSION = 16391,
	INTERMEDIATE_ANIMATION_NODE_HIERARCHY_VERSION = 16392,
	INTERMEDIATE_ANIMATION_VERSION = 16394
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

struct animation;
struct file_reference;

class intermediate_animation_frame_node
{
public:
	intermediate_animation_frame_node();

	real_orientation orientation;
	real_orientation compressed_orientation;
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
	intermediate_animation_actor_node();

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
	intermediate_animation_actor();

	char name[32];
	short node_count;
	long node_list_checksum;
	array_template<intermediate_animation_frame> frames;
	array_template<intermediate_animation_actor_node> nodes;
};

class intermediate_animation
{
public:
	intermediate_animation();

	animation *animation;
	char parent_directory_name[256];
	char name[256];
	long export_time;
	real frame_rate;
	short frame_count;
	array_template<intermediate_animation_actor> actors;
};

/* ---------- prototypes/INTERMEDIATE_ANIMATION.CPP */

intermediate_animation *intermediate_animation_new_from_jma(file_reference *file);
void intermediate_animation_delete(intermediate_animation *animation);

/* ---------- globals */

extern long global_version_number;

#endif // __INTERMEDIATE_ANIMATION_H__
