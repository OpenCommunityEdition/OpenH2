#ifndef __COLOR_TABLE_GROUP_H__
#define __COLOR_TABLE_GROUP_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	COLOR_TABLE_GROUP_TAG = 'colo',
	COLOR_TABLE_GROUP_VERSION = 1,

	MAXIMUM_COLORS_PER_COLOR_TABLE_GROUP = 512
};

/* ---------- types */

struct color_table_color
{
	char name[32];
	real_argb_color color;
};

struct color_table
{
	tag_block colors; /* color_table_color */
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_reference_definition global_color_table_reference;
#endif

#endif // __COLOR_TABLE_GROUP_H__
