#ifndef __ANTENNA_DEFINITIONS_H__
#define __ANTENNA_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "math/real_math.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_NUMBER_OF_ANTENNA_VERTICES = 20
};

/* ---------- macros */

#define antenna_definition_get(index) ((struct antenna_definition *)tag_get(ANTENNA_DEFINITION_TAG, index))

/* ---------- types */

struct antenna_vertex
{
	real spring_coefficient;
	long physics_unused[6];
	real_euler_angles2d angle_to_next;
	real length_to_next;
	short sequence_index;
	word pad;
	real_argb_color color;
	real_argb_color lod_color;
	long unused[10];
	real_vector3d vector_to_next;
};

struct antenna_definition
{
	string_id attachment_marker_name;
	tag_reference texture;
	tag_reference physics;
	long reference_unused[20];
	real spring_coefficient;
	real falloff_pixels;
	real cutoff_pixels;
	real runtime_total_length;
	long unused[9];

	/* antenna_vertex */
	tag_block vertices;
};

#endif // __ANTENNA_DEFINITIONS_H__
