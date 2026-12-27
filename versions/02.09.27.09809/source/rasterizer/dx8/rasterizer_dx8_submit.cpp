/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_visible_section.h"
#include "render/render_layers.h"
#include "render/render_primitive.h"
#include "render/render_visible_geometry.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\dx8\\rasterizer_dx8_submit.cpp"

/* ---------- code */

bool rasterizer_get_shader_level_of_detail(long shader_index, real screen_pixels, long shader_level_of_detail_bias, long *level_of_detail)
{
	match_assert(THIS_FILE, 102, level_of_detail!=NULL);
	*level_of_detail = 0;

	return true;
}
