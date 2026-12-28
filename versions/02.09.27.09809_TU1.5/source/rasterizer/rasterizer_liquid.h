#ifndef __RASTERIZER_LIQUID_H__
#define __RASTERIZER_LIQUID_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- forward declarations */

struct s_liquid_arc;
struct s_liquid_state;

/* ---------- types */

/* What rasterizer_liquid_draw draws. */
struct s_liquid_render_data
{
	bool low_detail;
	byte alpha;
	long object_index;
	long definition_index;
	long liquid_index;
	real_point3d origin;
	real_point3d destination;
	real_vector3d direction;
	real_vector3d up;
};

/* ---------- prototypes */

#ifdef OPENH2_NATIVE
/* port: both persistent and transient arcs use the same sprite limits. */
void rasterizer_liquid_check_definition(struct liquid_definition const *definition);
#endif
void rasterizer_liquid_state_initialize(s_liquid_state *state);
void rasterizer_liquid_state_update(s_liquid_state *state, s_liquid_arc const *arc, real dt);
void rasterizer_liquid_draw(byte *render_data);

#endif // __RASTERIZER_LIQUID_H__
