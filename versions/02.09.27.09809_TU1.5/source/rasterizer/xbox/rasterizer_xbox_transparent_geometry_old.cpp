/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry_old.h"

#include <xtl.h>

/* ---------- globals */

/* Nothing reads these any more. */
static long transparent_geometry_node_count;
static bool transparent_geometry_nodes_overflowed;

/* ---------- public code */

void rasterizer_transparent_geometry_nodes_begin(void)
{
	transparent_geometry_node_count = 0;
	transparent_geometry_nodes_overflowed = false;

	rasterizer_set_target(global_rasterizer_state.rasterizer_target, 0, true);
	rasterizer_memory_flush_cache();
	rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, TRUE);
}

void rasterizer_transparent_geometry_nodes_end(void)
{
	rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, FALSE);
	rasterizer_submit_stipple(1.0f);
}
