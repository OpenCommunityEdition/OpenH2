#ifndef __METER_DEFINITIONS_H__
#define __METER_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define METER_DEFINITION_TAG 'metr'

enum
{
	METER_DEFINITION_VERSION = 1,
	MAXIMUM_METER_DEFINITION_ENCODED_STENCIL_SIZE = 65536
};

enum
{
	_meter_interpolate_colors_linearly = 0,
	_meter_interpolate_colors_faster_near_empty,
	_meter_interpolate_colors_faster_near_full,
	_meter_interpolate_colors_through_random_noise,
	NUMBER_OF_METER_COLOR_INTERPOLATION_MODES
};

enum
{
	_meter_anchor_colors_at_both_ends = 0,
	_meter_anchor_colors_at_empty,
	_meter_anchor_colors_at_full,
	NUMBER_OF_METER_COLOR_ANCHORS
};

/* ---------- macros */

#define meter_definition_get(index) ((meter_definition *)tag_get(METER_DEFINITION_TAG, index))

/* ---------- types */

/* The encoded stencil consists of runs of pixels that are not masked. The pixels follow their run. */
struct meter_stencil_run
{
	short x;
	short y;
	short pixel_count;
};

struct meter_stencil_pixel
{
	byte mask;
	byte pad;
	word level;
};

struct meter_definition
{
	unsigned long flags;
	tag_reference stencil_bitmaps; /* bitmap_group */
	tag_reference source_bitmap; /* bitmap_group */
	short stencil_sequence_index;
	short source_sequence_index;
	long unused0[4];
	long unused1;
	short color_interpolation_mode;
	short color_anchor;
	long unused2[2];
	real_argb_color empty_color;
	real_argb_color full_color;
	long unused3[5];
	real unmask_distance;
	real mask_distance;
	long unused4[3];
	point2d registration_point;
	short width;
	short height;
	tag_data encoded_stencil; /* meter_stencil_run, meter_stencil_pixel */
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_reference_definition global_meter_reference;
#endif

#endif // __METER_DEFINITIONS_H__
