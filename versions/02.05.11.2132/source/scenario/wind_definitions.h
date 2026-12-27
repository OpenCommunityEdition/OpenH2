#ifndef __WIND_DEFINITIONS_H__
#define __WIND_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "math/real_math_types.h"
#include "tag_files/tag_group_tags.h"

/* ---------- types */

struct wind_definition
{
	real velocity_lower_bound;
	real velocity_upper_bound;
	real_euler_angles2d variation_area;
	real local_variation_weight;
	real local_variation_rate;
	real damping;
	byte unused[36];
};

#endif // __WIND_DEFINITIONS_H__
