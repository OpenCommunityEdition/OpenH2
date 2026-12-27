#ifndef __COLONY_DEFINITIONS_H__
#define __COLONY_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- macros */

#define COLONY_DEFINITION_TAG 'coln'

#define colony_definition_get(index) ((colony_definition *)tag_get(COLONY_DEFINITION_TAG, index))

/* ---------- types */

struct colony_definition
{
	word flags;
	word pad;
	byte unknown4[0x4];
	real radius_lower_bound;
	real radius_upper_bound;
	byte unknown10[0xC];
	real_argb_color debug_color;
	tag_reference base_map;
	tag_reference detail_map;
};

#endif // __COLONY_DEFINITIONS_H__
