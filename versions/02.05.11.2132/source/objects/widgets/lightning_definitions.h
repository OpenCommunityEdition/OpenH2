#ifndef __LIGHTNING_DEFINITIONS_H__
#define __LIGHTNING_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_MARKERS_PER_LIGHTNING = 16,
	MAXIMUM_LIGHTNING_MARKER_OCTAVES = 8
};

/* lightning_marker_definition.flags */
enum
{
	_lightning_marker_not_connected_to_next_marker_bit = 0,
	NUMBER_OF_LIGHTNING_MARKER_FLAGS
};

/* ---------- types */

struct lightning_marker_definition
{
	char attachment_marker[32];
	word flags;
	word pad0;
	short octaves_to_next_marker;
	word pad1;
	long unused0[19];
	real_vector3d random_position_bounds;
	real random_jitter;
	real thickness;
	real_argb_color tint;
	long unused1[19];
};

struct lightning_definition
{
	word pad;
	short count;
	long unused0[4];
	real near_fade_distance;
	real far_fade_distance;
	long unused1[4];
	short jitter_scale_source;
	short thickness_scale_source;
	short tint_modulation_source;
	short brightness_scale_source;
	tag_reference map;                            /* 'bitm' */
	long unused2[21];
	tag_block markers;                            /* lightning_marker_definition */
	tag_block shaders;                            /* shader_effect */
	long unused3[22];
};

#endif // __LIGHTNING_DEFINITIONS_H__
