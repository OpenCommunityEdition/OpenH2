#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
#include "bitmaps/bitmap_group.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_occlusion.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_sky.h"
#include "render/render_water.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD
#include "geometry/geometry_block.h"

#include <math.h>
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_water.cpp"

enum
{
	k_water_reflection_target = 21,
	k_water_reflection_width = 512,
	k_water_reflection_height = 256,

	/* its place in the list of rasterizer_dx9_vertex_shaders.h, where it has no name yet */
	k_water_corner_vertex_shader_index = 2
};

#ifdef TAG_BUILD
/* The water is a grid that is fine near the horizon of the camera. */
enum
{
	k_water_vertices_per_row = 29,
	k_water_maximum_vertex_count = 5000,
	k_max_index_buffer_size = 10000
};
#endif

/* Registers of the water's vertex shader. */
enum
{
	_water_vertex_constant_scale = 21,
	_water_vertex_constant_center_and_extents,
	_water_vertex_constant_sun_direction,
	_water_vertex_constant_fog,
	_water_vertex_constant_sun_spot_color
};

/* Registers of the water's pixel shader. */
enum
{
	_water_pixel_constant_bump_matrices = 0,
	_water_pixel_constant_fog_color = 3
};

/* ---------- types */

#ifdef TAG_BUILD

struct water_geometry_data
{
	geometry_section section;
};

#endif // TAG_BUILD

/* The vertex of a water's corner when its visibility is tested. */
struct s_water_corner_vertex
{
	real_vector4d position;
	pixel32 color;
};

/* ---------- prototypes */

inline void matrix4x3_rotation_from_vectors_up_forward(real_matrix4x3 *matrix, real_vector3d const *forward, real_vector3d const *up);
inline void real_matrix4x3_to_s_model_skinning_matrix_scale_xy(s_model_skinning_matrix *skinning_matrix, real_matrix4x3 const *matrix, real scale_x, real scale_y);

/* ---------- globals */

#ifdef TAG_BUILD

extern tag_reference_definition global_shader_reference;
extern tag_struct_definition global_geometry_block_info_struct;
extern tag_struct_definition global_geometry_section_struct;

#endif

bool c_water_renderer::render_reflection(real height, unsigned long clear_color)
{
	long save_target = global_rasterizer_state.rasterizer_target;

	rasterizer_shader_submit_reset();
	global_rasterizer_state.rasterizer_target = k_water_reflection_target;

	render_projection projection_saved = global_window_parameters.projection;
	render_projection temp_projection = projection_saved;
	render_camera camera_saved = global_window_parameters.camera;
	render_camera temp_camera = camera_saved;

	rasterizer_set_target(k_water_reflection_target, 0, false);
	rasterizer_clear(FLAG(_rasterizer_clear_target_bit), clear_color, 1.0f, 0);

	temp_camera.viewport_bounds.x0 = 0;
	temp_camera.viewport_bounds.x1 = k_water_reflection_width;
	temp_camera.viewport_bounds.y0 = 0;
	temp_camera.viewport_bounds.y1 = k_water_reflection_height;

	/* Mirrors the view in the plane of the water. */
	negate_vector3d(&temp_projection.world_to_view.up, &temp_projection.world_to_view.up);
	temp_projection.world_to_view.position.z = -temp_projection.world_to_view.position.z + 2.0f * height;
	matrix4x3_inverse(&temp_projection.world_to_view, &temp_projection.view_to_world);

	rasterizer_setup_windows_vertex_shader_constants(false, temp_camera, temp_projection, k_water_reflection_target);
	render_sky();

	rasterizer_set_target((short)save_target, 0, true);
	global_rasterizer_state.rasterizer_target = save_target;
	global_window_parameters.camera = camera_saved;
	global_window_parameters.projection = projection_saved;
	rasterizer_setup_windows_vertex_shader_constants(false, camera_saved, projection_saved, save_target);

	return true;
}
