#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "effects/beam_definitions.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_particles.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_visible_section.h"
#include "render/render_debug.h"
#include "render/render_layers.h"
#include "render/render_primitive.h"
#include "render/render_submit.h"
#include "render/shader_extern_info.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\beam_definitions.cpp"

enum
{
	k_maximum_queued_beams = 64
};

/* ---------- types */

/* Beams are drawn later than the effects ask for it, so everything needed until then is kept here. */
struct s_queued_beam
{
	c_beam_definition const *definition;
	real_point3d position;
	real_vector3d direction;
	real age;
};

/* ---------- globals */

bool render_debug_beams = true;

static shader_extern_info g_beam_extern_info;
static long g_queued_beam_count;
static s_queued_beam g_queued_beams[k_maximum_queued_beams];

/* ---------- code */

void c_beam_definition::render_geometry(
	long shader_index,
	short lightmap_instance_index,
	long level_of_detail,
	long layer_index,
	long pass_index,
	long user_data,
	s_rendered_geometry const *rendered_geometry)
{
	s_queued_beam const *pending_beam = &g_queued_beams[user_data];

	pending_beam->definition->render_internal(pending_beam->position, pending_beam->direction, pending_beam->age, level_of_detail, layer_index, pass_index, user_data);
}
