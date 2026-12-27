#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "effects/light_volume_definitions.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_light_volumes.h"
#include "rasterizer/rasterizer_widgets.h"
/* It brings <xmmintrin.h>, without which cl passes one parameter more in a register. Which header did that in the original is not known. */
#include "rasterizer/xbox/rasterizer_xbox_widgets.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <math.h>

/* ---------- globals */

static bool light_volume_widget_ended = true;

/* ---------- public code */

void rasterizer_light_volume_stop(void)
{
	if (!light_volume_widget_ended)
	{
		rasterizer_widget_end();
	}
	light_volume_widget_ended = true;
}
