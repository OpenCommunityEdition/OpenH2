/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry_old.h"

#include <xtl.h>

/* ---------- constants */

enum
{
	VSH_CONSTANTS__CIRCLE_OFFSET = 25,
	VSH_CONSTANTS__CIRCLE_COUNT = 22,

	k_circle_side_count = 15,
	k_circle_vertex_count = k_circle_side_count + 1
};

/* ---------- macros */

#define CIRCLE_ANGLE(index) ((index) * 2.0f * _pi / k_circle_side_count)

/* ---------- globals */

/* Nothing reads these any more. */
static long transparent_geometry_node_count;
static bool transparent_geometry_nodes_overflowed;

/* ---------- public code */

void rasterizer_transparent_geometry_nodes_begin(void)
{
	transparent_geometry_node_count = 0;
	transparent_geometry_nodes_overflowed = false;

	rasterizer_memory_flush_cache();

	real vsh_constants__circle[VSH_CONSTANTS__CIRCLE_COUNT][4] =
	{
		{ 26.0f, 15.0f, 0.0f, 1.0f / (2.0f * _pi) },
		{ sin(CIRCLE_ANGLE(0)), cos(CIRCLE_ANGLE(0)), 0.0f, 0.0f },
		{ sin(CIRCLE_ANGLE(1)), cos(CIRCLE_ANGLE(1)), 0.0f, 0.0f },
		{ sin(CIRCLE_ANGLE(2)), cos(CIRCLE_ANGLE(2)), 0.0f, 0.0f },
		{ sin(CIRCLE_ANGLE(3)), cos(CIRCLE_ANGLE(3)), 0.0f, 0.0f },
		{ sin(CIRCLE_ANGLE(4)), cos(CIRCLE_ANGLE(4)), 0.0f, 0.0f },
		{ sin(CIRCLE_ANGLE(5)), cos(CIRCLE_ANGLE(5)), 0.0f, 0.0f },
		{ sin(CIRCLE_ANGLE(6)), cos(CIRCLE_ANGLE(6)), 0.0f, 0.0f },
		{ sin(CIRCLE_ANGLE(7)), cos(CIRCLE_ANGLE(7)), 0.0f, 0.0f },
		{ sin(CIRCLE_ANGLE(8)), cos(CIRCLE_ANGLE(8)), 0.0f, 0.0f },
		{ sin(CIRCLE_ANGLE(9)), cos(CIRCLE_ANGLE(9)), 0.0f, 0.0f },
		{ sin(CIRCLE_ANGLE(10)), cos(CIRCLE_ANGLE(10)), 0.0f, 0.0f },
		{ sin(CIRCLE_ANGLE(11)), cos(CIRCLE_ANGLE(11)), 0.0f, 0.0f },
		{ sin(CIRCLE_ANGLE(12)), cos(CIRCLE_ANGLE(12)), 0.0f, 0.0f },
		{ sin(CIRCLE_ANGLE(13)), cos(CIRCLE_ANGLE(13)), 0.0f, 0.0f },
		{ sin(CIRCLE_ANGLE(14)), cos(CIRCLE_ANGLE(14)), 0.0f, 0.0f },
		{ sin(CIRCLE_ANGLE(15)), cos(CIRCLE_ANGLE(15)), 0.0f, 0.0f },
		{ global_window_parameters.projection.view_to_world.forward.i, global_window_parameters.projection.view_to_world.left.i, global_window_parameters.projection.view_to_world.up.i, 0.0f },
		{ global_window_parameters.projection.view_to_world.forward.j, global_window_parameters.projection.view_to_world.left.j, global_window_parameters.projection.view_to_world.up.j, 0.0f },
		{ global_window_parameters.projection.view_to_world.forward.k, global_window_parameters.projection.view_to_world.left.k, global_window_parameters.projection.view_to_world.up.k, 0.0f },
		{ 1.0f, 0.0f, 0.99f, 42.0f },
		{ 2.0f, 1.0f / SHORT_MAX, 1.0f, 42.0f }
	};
	long side_index;
	HRESULT hr;

	for (side_index = 1; side_index < 1 + k_circle_vertex_count; side_index++)
	{
		long next_index = side_index == k_circle_vertex_count ? 1 : side_index + 1;

		vsh_constants__circle[side_index][2] = vsh_constants__circle[next_index][0] - vsh_constants__circle[side_index][0];
		vsh_constants__circle[side_index][3] = vsh_constants__circle[next_index][1] - vsh_constants__circle[side_index][1];
	}

	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__CIRCLE_OFFSET, vsh_constants__circle, VSH_CONSTANTS__CIRCLE_COUNT);

	rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, TRUE);
}

void rasterizer_transparent_geometry_nodes_end(void)
{
	rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, FALSE);
	rasterizer_submit_stipple(1.0f);
}
