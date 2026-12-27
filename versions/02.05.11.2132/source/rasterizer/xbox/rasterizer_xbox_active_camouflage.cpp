/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/xbox/rasterizer_xbox_active_camouflage.h"
#include "math/real_math.h"

/* ---------- globals */

static bool local_active_camouflage_visibility_flag;
static bool local_active_camouflage_debug_cached_flag;
static short local_active_camouflage_debug_cache_count;

/* ---------- code */

void rasterizer_active_camouflage_set_visibility(bool visibility)
{
	if (!visibility)
	{
		local_active_camouflage_debug_cache_count = 0;
		local_active_camouflage_debug_cached_flag = false;
	}
	local_active_camouflage_visibility_flag = visibility;
}

void rasterizer_active_camouflage_cache_primary_render_target(void)
{
}

void rasterizer_active_camouflage_draw(transparent_geometry_group const *group)
{
}
