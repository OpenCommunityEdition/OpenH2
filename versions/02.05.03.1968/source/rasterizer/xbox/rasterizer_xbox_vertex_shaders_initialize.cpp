/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders_initialize.h"

/* ---------- public code */

bool rasterizer_vertex_shaders_initialize(void)
{
	bool success= true;

	vertex_shader_table[_rasterizer_global_vertex_shader_debug].vertex_declaration_index= _rasterizer_vertex_declaration_debug;
	vertex_shader_table[_rasterizer_global_vertex_shader_decal].vertex_declaration_index= _rasterizer_vertex_declaration_decal;
	vertex_shader_table[_rasterizer_global_vertex_shader_screen2].vertex_declaration_index= _rasterizer_vertex_declaration_dynamic_screen;
	vertex_shader_table[_rasterizer_global_vertex_shader_screen].vertex_declaration_index= _rasterizer_vertex_declaration_dynamic_screen;
	vertex_shader_table[_rasterizer_global_vertex_shader_convolution].vertex_declaration_index= _rasterizer_vertex_declaration_dynamic_screen;
	vertex_shader_table[_rasterizer_global_vertex_shader_effect].vertex_declaration_index= _rasterizer_vertex_declaration_dynamic_unlit_compressed;
	vertex_shader_table[_rasterizer_global_vertex_shader_lens_flare].vertex_declaration_index= _rasterizer_vertex_declaration_dynamic_unlit_compressed;
	vertex_shader_table[_rasterizer_global_vertex_shader_dynamic_reflect_copy].vertex_declaration_index= _rasterizer_vertex_declaration_dynamic_screen_transformed_4_texcoords;
	vertex_shader_table[_rasterizer_global_vertex_shader_fullscreen_quad].vertex_declaration_index= _rasterizer_vertex_declaration_dynamic_screen_transformed_4_texcoords;
	vertex_shader_table[_rasterizer_global_vertex_shader_particle_camera_facing].vertex_declaration_index= _rasterizer_vertex_declaration_particle;
	vertex_shader_table[_rasterizer_global_vertex_shader_particle_direction_facing].vertex_declaration_index= _rasterizer_vertex_declaration_particle;
	vertex_shader_table[_rasterizer_global_vertex_shader_particle_drawprim].vertex_declaration_index= _rasterizer_vertex_declaration_particle_drawprim;
	vertex_shader_table[_rasterizer_global_vertex_shader_particle_axis_aligned].vertex_declaration_index= _rasterizer_vertex_declaration_particle;

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_vertex_shaders_initialize failed");
	}

	return success;
}

void rasterizer_vertex_shaders_dispose(void)
{
	bool success= true;

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_vertex_shaders_dispose failed");
	}
}
