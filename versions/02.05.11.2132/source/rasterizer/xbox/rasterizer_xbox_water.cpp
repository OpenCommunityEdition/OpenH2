/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/xbox/rasterizer_xbox_water.h"
#include "math/real_math.h"

/* ---------- globals */

static bool water_needs_update_flag= false;
static bool water_visible_for_window_flag= false;

/* ---------- public code */

void rasterizer_water_set_visibility_for_frame(bool visibility)
{
	water_needs_update_flag= !visibility;
	water_visible_for_window_flag= visibility;
}

void rasterizer_water_set_visibility_for_window(bool visibility)
{
	water_visible_for_window_flag= visibility;
}

bool rasterizer_water_get_visibility_for_window(void)
{
	return water_visible_for_window_flag;
}

void rasterizer_water_build_bumpmap(shader const *shader)
{
}

void rasterizer_water_draw(transparent_geometry_group const *group)
{
}
