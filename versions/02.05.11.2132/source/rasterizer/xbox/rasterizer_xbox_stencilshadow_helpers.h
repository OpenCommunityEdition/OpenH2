#ifndef __RASTERIZER_XBOX_STENCILSHADOW_HELPERS_H__
#define __RASTERIZER_XBOX_STENCILSHADOW_HELPERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"

/* ---------- constants */

enum
{
	MAXIMUM_ISQ_PLANES = 32768,
	MAXIMUM_ISQ_STRIP_INDICES = 0x7FFF,
	MAXIMUM_ISQ_STITCH_QUADS = 0x7FFF,
	MAXIMUM_ISQ_SHARED_EDGES = 16384,
	k_maximum_isq_skinned_points = 4096
};

/* ---------- types */

/* Skinning is done before the shadows are built, so both use the same memory. */
struct s_isq_globals
{
	union
	{
		struct
		{
			/* a 4x4 matrix for every node */
			real curr_skinning_matrices[MAXIMUM_NODES_PER_MODEL * 16];

			real_point3d skinned_points[k_maximum_isq_skinned_points];
		};

		struct
		{
			/* a bit for every plane: whether it faces the light */
			unsigned long facing_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_ISQ_PLANES)];

			word front_strip_indices[MAXIMUM_ISQ_STRIP_INDICES];
			word back_strip_indices[MAXIMUM_ISQ_STRIP_INDICES];
			word front_stitch_indices[MAXIMUM_ISQ_STITCH_QUADS * 4];
			word back_stitch_indices[MAXIMUM_ISQ_STITCH_QUADS * 4];
			byte unknowna0fec[4];

			/* the same for the forward edges of the regions of a model */
			unsigned long region_shared_edge_facing_bitvectors[MAXIMUM_REGIONS_PER_MODEL][BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_ISQ_SHARED_EDGES)];
		};
	};
};

/* ---------- prototypes */

void rasterizer_stencilshadow_isq_initialize(void);
void rasterizer_stencilshadow_isq_begin_frame(void);
void rasterizer_stencilshadow_isq_end_frame(void);

/* ---------- globals */

extern s_isq_globals isq_globals;

#endif // __RASTERIZER_XBOX_STENCILSHADOW_HELPERS_H__
