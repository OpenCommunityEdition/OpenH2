#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_screen_effect_definitions.h"
#include "rasterizer/rasterizer_screen_effects.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_groups.h"


/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_screen_effects.cpp"

enum
{
	k_screen_effect_input_count = 4
};

/* ---------- globals */

static real x_rasterizer_screen_effect_inputs[k_screen_effect_input_count];


/* ---------- public code */

real rasterizer_screen_effect_get_input_value(long index)
{
	match_assert(THIS_FILE, 41, index>=0 && index<NUMBEROF(x_rasterizer_screen_effect_inputs));

	return x_rasterizer_screen_effect_inputs[index];
}
