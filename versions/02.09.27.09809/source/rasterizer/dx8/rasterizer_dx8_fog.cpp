/* The fog and the progress picture of the user interface, which the Windows programs do not draw. The name of this file is inferred. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/rasterizer_fog.h"
#include "rasterizer/xbox/rasterizer_xbox_fog.h"

/* ---------- code */

void rasterizer_ui_progress_start(real duration)
{
}

void rasterizer_ui_progress_stop(void)
{
}

void rasterizer_ui_progress_start_track(real const *progress_fraction_addr)
{
}

bool rasterizer_ui_progress_draw(void)
{
	return false;
}

bool rasterizer_ui_progress_running(void)
{
	return false;
}

bool rasterizer_fog_amazing_incredible_shit(void const *data, real zmin, real zmax, long mode, bool centered_adjustment, bool zmin_adjustment_allowed, bool zmax_adjustment_allowed, bool setup_only, real *distance)
{
	return true;
}
