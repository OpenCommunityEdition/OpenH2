/* ---------- headers */

#include "cseries/cseries.h"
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
#include "rasterizer/xbox/rasterizer_xbox_fullscreen_passes.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_sky.h"
#include "render/render_water.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include "cseries/system_headers.h"

#ifdef TAG_BUILD
#include "geometry/geometry_block.h"

#include <math.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\render\\render_water.cpp"

enum
{
	k_water_reflection_width = 512,
	k_water_reflection_height = 256,

	/* The test is submitted as if it covered the whole screen. */
	k_water_visibility_test_pixel_count = 640 * 480,
	k_water_minimum_visible_pixel_count = 10
};

#ifdef TAG_BUILD
/* The water is a grid that is fine near the horizon of the camera. */
enum
{
	k_water_vertices_per_row = 29,
	k_water_quads_per_row = k_water_vertices_per_row - 1,
	k_water_maximum_vertex_count = 5000,
	k_max_index_buffer_size = 10000
};
#endif

/* Registers of the water's vertex shader. */
enum
{
	_water_vertex_constant_scale = -75,
	_water_vertex_constant_center_and_extents,
	_water_vertex_constant_sun_direction,
	_water_vertex_constant_fog,
	_water_vertex_constant_sun_spot_color
};

/* ---------- types */

#ifdef TAG_BUILD

struct water_geometry_data
{
	geometry_section section;
};

#endif // TAG_BUILD

/* ---------- prototypes */

#ifdef _XBOX
inline void matrix4x3_rotation_from_vectors_up_forward(real_matrix4x3 *matrix, real_vector3d const *forward, real_vector3d const *up);
inline void real_matrix4x3_to_s_model_skinning_matrix_scale_xy(s_model_skinning_matrix *skinning_matrix, real_matrix4x3 const *matrix, real scale_x, real scale_y);
static unsigned long FtoDW(real value);
#endif

/* ---------- globals */

#ifdef TAG_BUILD

extern tag_reference_definition global_shader_reference;
extern tag_struct_definition global_geometry_block_info_struct;
extern tag_struct_definition global_geometry_section_struct;

TAG_BLOCK(water_geometry_section_block, 1, sizeof(struct water_geometry_data), NULL, NULL, NULL)
{
	{ _field_struct, "section*", &global_geometry_section_struct },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(global_water_definitions_block, 1, sizeof(struct s_water_definition), water_definition_postprocess, NULL, water_definition_delete)
{
	{ _field_tag_reference, "shader", &global_shader_reference },
	{ _field_block, "section", &water_geometry_section_block },
	{ _field_struct, "geometry block info*", &global_geometry_block_info_struct },
	{ _field_real_rgb_color, "sun spot color" },
	{ _field_real_rgb_color, "reflection tint" },
	{ _field_real_rgb_color, "refraction tint" },
	{ _field_real_rgb_color, "horizon color" },
	{ _field_real, "sun specular power" },
	{ _field_real, "reflection bump scale" },
	{ _field_real, "refraction bump scale" },
	{ _field_real, "fresnel scale" },
	{ _field_real, "sun dir heading" },
	{ _field_real, "sun dir pitch" },
	{ _field_real, "fov" },
	{ _field_real, "aspect" },
	{ _field_real, "height" },
	{ _field_real, "farz" },
	{ _field_real, "rotate_offset" },
	{ _field_real_vector2d, "center" },
	{ _field_real_vector2d, "extents" },
	{ _field_real, "fog near" },
	{ _field_real, "fog far" },
	{ _field_real, "dynamic_height_bias" },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

bool c_water_renderer::m_render_water_enable = true;
#ifdef _XBOX
unsigned long c_visiblity_test::id_count = 250;

shader_extern_info c_water_renderer::m_shader_extern_info;
real_point3d c_water_renderer::m_corner_points[k_water_corner_point_count];
s_model_skinning_matrix c_water_renderer::m_water_skinning_matrix;
real_matrix4x3 c_water_renderer::m_water_world_matrix;
real_matrix4x3 c_water_renderer::m_mat_bump;
bool c_water_renderer::m_refraction_rendered;
c_visiblity_test c_water_renderer::m_visibility_tests_OLD[k_water_maximum_visibility_tests];

/* ---------- public code */
#endif

#ifdef _XBOX
c_visiblity_test::c_visiblity_test()
{
	m_id = id_count;
	id_count++;
	m_result = 0xFFFFFFFF;
	m_active = false;
}

unsigned long c_visiblity_test::start_test()
{
	match_vassert(THIS_FILE, 289, false, "BAD PROGRAMMER!!");

	return E_FAIL;
}

unsigned long c_visiblity_test::end_test()
{
	match_vassert(THIS_FILE, 323, false, "BAD PROGRAMMER!!");

	return E_FAIL;
}

unsigned long c_visiblity_test::get_test_result() const
{
	match_vassert(THIS_FILE, 341, false, "BAD PROGRAMMER!!");

	return m_result;
}
#endif

bool c_water_renderer::render_reflection(real height, unsigned long clear_color)
{
#ifdef _XBOX
	long save_target = global_rasterizer_state.rasterizer_target;

	rasterizer_shader_submit_initialize();
	global_rasterizer_state.rasterizer_target = _rasterizer_target_water_reflection;

	render_projection save_projection = global_window_parameters.projection;
	render_projection local_projection = save_projection;
	render_camera save_camera = global_window_parameters.camera;
	render_camera local_camera = save_camera;

	rasterizer_set_target(_rasterizer_target_water_reflection, 0, false);
	rasterizer_clear(FLAG(_rasterizer_clear_target_bit), clear_color, 1.0f, 0);

	local_camera.viewport_bounds.x0 = 0;
	local_camera.viewport_bounds.x1 = k_water_reflection_width;
	local_camera.viewport_bounds.y0 = 0;
	local_camera.viewport_bounds.y1 = k_water_reflection_height;

	/* Mirrors the view in the plane of the water. */
	negate_vector3d(&local_projection.world_to_view.up, &local_projection.world_to_view.up);
	local_projection.world_to_view.position.z = -local_projection.world_to_view.position.z + 2.0f * height;
	matrix4x3_inverse(&local_projection.world_to_view, &local_projection.view_to_world);

	rasterizer_setup_windows_vertex_shader_constants(false, local_camera, local_projection, _rasterizer_target_water_reflection);
	render_sky();

	rasterizer_set_target((short)save_target, 0, true);
	global_rasterizer_state.rasterizer_target = save_target;
	global_window_parameters.camera = save_camera;
	global_window_parameters.projection = save_projection;
	rasterizer_setup_windows_vertex_shader_constants(false, save_camera, save_projection, save_target);
#endif

	return true;
}

bool c_water_renderer::render_refraction()
{
#ifdef _XBOX
	if (!m_refraction_rendered)
	{
		rasterizer_profile_begin(_rasterizer_profile_water_refraction);
		rasterizer_profile_insert_section_begin("water refraction", NULL);
		rasterizer_shader_submit_initialize();

		structure_bsp *bsp = global_structure_bsp_get();
		if (bsp->water_definitions.count > 0)
		{
			long old_target = global_rasterizer_state.rasterizer_target;

			rasterizer_fullscreen_quad_copy_backbuffer_to_target(_rasterizer_target_water_refraction, true);
			rasterizer_set_target((short)old_target, 0, true);
		}

		m_refraction_rendered = true;
		rasterizer_shader_submit_initialize();
		rasterizer_profile_insert_section_end();
		rasterizer_profile_end(_rasterizer_profile_water_refraction);
	}
#endif

	return true;
}

bool c_water_renderer::set_water_shader_constants(s_water_definition const *water_definition)
{
#ifdef _XBOX
	match_assert(THIS_FILE, 443, water_definition);

	update_bump_matrices(water_definition);
	set_water_constants(water_definition);
#endif

	return true;
}

#ifdef _XBOX
bool c_water_renderer::render_visibility_OLD(s_water_definition const *water)
{
	D3DPIXELSHADERDEF visibility_pixel_shader;

	match_assert(THIS_FILE, 456, water);

	if (SUCCEEDED(m_visibility_tests_OLD[render.player_window_index].start_test()))
	{
		rasterizer_shader_submit_initialize();
		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_debug, 0, 0);
		rasterizer_submit_stream_and_declaration_flush();
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);

		csmemset(&visibility_pixel_shader, 0, sizeof(visibility_pixel_shader));
		visibility_pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		visibility_pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		visibility_pixel_shader.PSInputTexture = PS_INPUTTEXTURE(0, 0, 0, 0);
		visibility_pixel_shader.PSDotMapping = PS_DOTMAPPING(0, 0, 0, 0);
		visibility_pixel_shader.PSCompareMode = PS_COMPAREMODE(0, 0, 0, 0);

		visibility_pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(
			PS_REGISTER_V0 | PS_INPUTMAPPING_SIGNED_IDENTITY,
			PS_REGISTER_ONE,
			PS_REGISTER_ZERO,
			PS_REGISTER_ZERO);
		visibility_pixel_shader.PSAlphaInputs[0] = PS_COMBINERINPUTS(
			PS_REGISTER_V0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
			PS_REGISTER_ONE | PS_CHANNEL_ALPHA,
			PS_REGISTER_ZERO | PS_CHANNEL_ALPHA,
			PS_REGISTER_ZERO | PS_CHANNEL_ALPHA);
		visibility_pixel_shader.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
		visibility_pixel_shader.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
		visibility_pixel_shader.PSConstant0[0] = 0;
		visibility_pixel_shader.PSConstant1[0] = 0;

		visibility_pixel_shader.PSC0Mapping = 0xFFFFFFFF;
		visibility_pixel_shader.PSC1Mapping = 0xFFFFFFFF;
		visibility_pixel_shader.PSFinalCombinerConstants = PS_FINALCOMBINERCONSTANTS(0xF, 0xF, PS_GLOBALFLAGS_TEXMODE_ADJUST);

		D3DDevice::SetPixelShaderProgram(&visibility_pixel_shader);

		rasterizer_setup_viewproj_xform(false, NULL, NULL);

		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(2, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(2, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(3, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(3, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);

		D3DDevice::SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		D3DDevice::SetRenderState(D3DRS_ZENABLE, D3DZB_USEW);
		D3DDevice::SetRenderState(D3DRS_COLORWRITEENABLE, 0);
		D3DDevice::SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
		D3DDevice::SetRenderState(D3DRS_STENCILENABLE, TRUE);
		D3DDevice::SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
		D3DDevice::SetRenderState(D3DRS_STENCILREF, 0);
		D3DDevice::SetRenderState(D3DRS_STENCILMASK, 0xFFFFFFFF);
		D3DDevice::SetRenderState(D3DRS_STENCILWRITEMASK, 0xFFFFFFFF);
		D3DDevice::SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		D3DDevice::SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_REPLACE);
		D3DDevice::SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
		D3DDevice::SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		D3DDevice::SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
		D3DDevice::SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		D3DDevice::SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);

		D3DDevice::Begin(D3DPT_QUADLIST);
		D3DDevice::SetVertexDataColor(D3DVSDE_TEXCOORD0, 0xFFFFFFFF);
		D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, m_corner_points[0].x, m_corner_points[0].y, m_corner_points[0].z, 1.0f);
		D3DDevice::SetVertexDataColor(D3DVSDE_TEXCOORD0, 0xFFFFFFFF);
		D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, m_corner_points[3].x, m_corner_points[3].y, m_corner_points[3].z, 1.0f);
		D3DDevice::SetVertexDataColor(D3DVSDE_TEXCOORD0, 0xFFFFFFFF);
		D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, m_corner_points[2].x, m_corner_points[2].y, m_corner_points[2].z, 1.0f);
		D3DDevice::SetVertexDataColor(D3DVSDE_TEXCOORD0, 0xFFFFFFFF);
		D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, m_corner_points[1].x, m_corner_points[1].y, m_corner_points[1].z, 1.0f);
		D3DDevice::End();

		D3DDevice::SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		D3DDevice::SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
		D3DDevice::SetRenderState(D3DRS_STENCILENABLE, FALSE);

		m_visibility_tests_OLD[render.player_window_index].end_test();
	}

	return m_visibility_tests_OLD[render.player_window_index].get_test_result() > k_water_minimum_visible_pixel_count;
}

long c_water_renderer::submit_visibility_NEW(void const *occlusion_data, void *user_data)
{
	D3DPIXELSHADERDEF visibility_pixel_shader;
	s_water_definition const *water = (s_water_definition const *)user_data;

	match_assert(THIS_FILE, 574, water);

	rasterizer_shader_submit_initialize();
	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_debug, 0, 0);
	rasterizer_submit_stream_and_declaration_flush();
	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);

	csmemset(&visibility_pixel_shader, 0, sizeof(visibility_pixel_shader));
	visibility_pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
	visibility_pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	visibility_pixel_shader.PSInputTexture = PS_INPUTTEXTURE(0, 0, 0, 0);
	visibility_pixel_shader.PSDotMapping = PS_DOTMAPPING(0, 0, 0, 0);
	visibility_pixel_shader.PSCompareMode = PS_COMPAREMODE(0, 0, 0, 0);

	visibility_pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(
		PS_REGISTER_V0 | PS_INPUTMAPPING_SIGNED_IDENTITY,
		PS_REGISTER_ONE,
		PS_REGISTER_ZERO,
		PS_REGISTER_ZERO);
	visibility_pixel_shader.PSAlphaInputs[0] = PS_COMBINERINPUTS(
		PS_REGISTER_V0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
		PS_REGISTER_ONE | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO | PS_CHANNEL_ALPHA);
	visibility_pixel_shader.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	visibility_pixel_shader.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	visibility_pixel_shader.PSConstant0[0] = 0;
	visibility_pixel_shader.PSConstant1[0] = 0;

	visibility_pixel_shader.PSC0Mapping = 0xFFFFFFFF;
	visibility_pixel_shader.PSC1Mapping = 0xFFFFFFFF;
	visibility_pixel_shader.PSFinalCombinerConstants = PS_FINALCOMBINERCONSTANTS(0xF, 0xF, PS_GLOBALFLAGS_TEXMODE_ADJUST);

	D3DDevice::SetPixelShaderProgram(&visibility_pixel_shader);

	rasterizer_setup_viewproj_xform(false, NULL, NULL);

	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(2, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(2, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(3, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(3, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);

	D3DDevice::SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	D3DDevice::SetRenderState(D3DRS_ZENABLE, D3DZB_USEW);
	D3DDevice::SetRenderState(D3DRS_COLORWRITEENABLE, 0);
	D3DDevice::SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	D3DDevice::SetRenderState(D3DRS_STENCILENABLE, TRUE);
	D3DDevice::SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
	D3DDevice::SetRenderState(D3DRS_STENCILREF, 0);
	D3DDevice::SetRenderState(D3DRS_STENCILMASK, 0xFFFFFFFF);
	D3DDevice::SetRenderState(D3DRS_STENCILWRITEMASK, 0xFFFFFFFF);
	D3DDevice::SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
	D3DDevice::SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_REPLACE);
	D3DDevice::SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
	D3DDevice::SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	D3DDevice::SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	D3DDevice::SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	D3DDevice::SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);

	D3DDevice::Begin(D3DPT_QUADLIST);
	D3DDevice::SetVertexDataColor(D3DVSDE_TEXCOORD0, 0xFFFFFFFF);
	D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, m_corner_points[0].x, m_corner_points[0].y, m_corner_points[0].z, 1.0f);
	D3DDevice::SetVertexDataColor(D3DVSDE_TEXCOORD0, 0xFFFFFFFF);
	D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, m_corner_points[3].x, m_corner_points[3].y, m_corner_points[3].z, 1.0f);
	D3DDevice::SetVertexDataColor(D3DVSDE_TEXCOORD0, 0xFFFFFFFF);
	D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, m_corner_points[2].x, m_corner_points[2].y, m_corner_points[2].z, 1.0f);
	D3DDevice::SetVertexDataColor(D3DVSDE_TEXCOORD0, 0xFFFFFFFF);
	D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, m_corner_points[1].x, m_corner_points[1].y, m_corner_points[1].z, 1.0f);
	D3DDevice::End();

	D3DDevice::SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	D3DDevice::SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	D3DDevice::SetRenderState(D3DRS_STENCILENABLE, FALSE);

	return k_water_visibility_test_pixel_count;
}

bool c_water_renderer::render_visibility_NEW(s_water_definition const *water)
{
	s_rasterizer_occlusion_attachment_info water_info;
	s_rasterizer_occlusion_result result;
	bool success;
	bool is_visible;

	csmemset(&water_info, 0, sizeof(water_info));
	water_info.first_person = false;
	water_info.player_window_index = render.player_window_index;
	water_info.type = _rasterizer_occlusion_attachment_type_water;
	water_info.index = 0;
	water_info.subindex = 0;

	long occlusion_index = rasterizer_occlusion_submit(&water_info, &water, sizeof(water));
	if (occlusion_index != NONE)
	{
		success = rasterizer_occlusion_query(occlusion_index, NULL, NULL, NULL, &result);
		rasterizer_occlusion_iterate(water_info.player_window_index, FLAG(water_info.type), &occlusion_index, 1, true, submit_visibility_NEW);
		is_visible = !success || result.stale || result.persistent_occlusion_fraction > 0.0f;
	}
	else
	{
		is_visible = false;
	}

	return is_visible;
}
#endif

bool c_water_renderer::render_water(bool enable, bool clear_alpha)
{
#ifdef _XBOX
	if (!m_render_water_enable)
	{
		return true;
	}

	bool result = true;
	structure_bsp *bsp = global_structure_bsp_get();

	rasterizer_profile_begin(_rasterizer_profile_water);
	rasterizer_profile_insert_section_begin("water", NULL);

	if (bsp->water_definitions.count > 0)
	{
		s_water_definition *water = TAG_BLOCK_GET_ELEMENT(&bsp->water_definitions, 0, s_water_definition);

		if (water->field_of_view != 0.0f && enable)
		{
			update_world_matrices(water);

			bool visible = render_visibility_NEW(water);
			if (visible && geometry_cache_block_load(&water->block_info) && water->shader.index != NONE)
			{
				long shader_index = water->shader.index;
				s_shader_pass_postprocess_implementation_new const *postprocess_implementation = shader_get_pass_implementation(shader_index, 0, _render_layer_lightmap_indirect, 0, 0);
				long vertex_shader_index = postprocess_implementation->vertex_shader_index;
				bool has_refraction = TEST_BIT(postprocess_implementation->required_texture_externs, _shader_pass_implementation_refraction_bit);
				bool has_reflection = TEST_BIT(postprocess_implementation->required_texture_externs, _shader_pass_implementation_reflection_bit);

				if (has_refraction)
				{
					render_refraction();
				}

				if (has_reflection)
				{
					render_reflection(water->height, real_rgb_color_to_pixel32(&water->horizon_color));
				}

				if (clear_alpha)
				{
					rasterizer_clear(FLAG(_rasterizer_clear_target_alpha_bit), 0x00FFFFFF, 0.0f, 0);
				}

				geometry_section *geometry = TAG_BLOCK_GET_ELEMENT(&water->section, 0, geometry_section);
				unsigned long attributes_required = rasterizer_submit_geometry_vertex_shader(vertex_shader_index, _geometry_classification_rigid, 1);

				rasterizer_set_rigid_node_matrix(&m_water_skinning_matrix);

				rasterizer_vertex_buffer *buffer = TAG_BLOCK_GET_ELEMENT(&geometry->vertex_buffers, 0, rasterizer_vertex_buffer);
				unsigned long attributes = rasterizer_vertex_get_attributes(buffer->type);

				attributes_required &= ~attributes;
				rasterizer_submit_vertex_buffer(buffer);
				rasterizer_submit_stream_and_declaration_flush();

				csmemset(&m_shader_extern_info, 0, sizeof(m_shader_extern_info));
				rasterizer_shader_signal_new_extern_info(&m_shader_extern_info);
				rasterizer_submit_geometry_decompression(0, NULL);
				rasterizer_shader_submit(shader_index, 0, _render_layer_lightmap_indirect, 0, 0, 100000.0f);
				rasterizer_setup_viewproj_xform(false, NULL, NULL);
				set_water_shader_constants(water);
				rasterizer_submit_indices(D3DPT_QUADLIST, TAG_BLOCK_GET_ELEMENT(&geometry->indices, 0, word), geometry->indices.count, shader_index);
			}

			long shader_index = water->shader.index;
			if (shader_index != NONE)
			{
				s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
				s_shader_postprocess_definition_new const *postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);

				for (long bitmap_index = 0; bitmap_index < postprocess->bitmaps.count; bitmap_index++)
				{
					s_shader_postprocess_bitmap_new const *bitmap = postprocess->get_bitmap(bitmap_index);

					if (bitmap->bitmap_group_index != NONE)
					{
						bitmap_group *group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, bitmap->bitmap_group_index);

						for (long group_bitmap_index = 0; group_bitmap_index < group->bitmaps.count; group_bitmap_index++)
						{
							bitmap_data *data = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, group_bitmap_index, bitmap_data);

							if (data)
							{
								texture_cache_bitmap_high_resolution_important_precache(data);
							}
						}
					}
				}
			}
		}
	}

	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_water);

	return result;
#else
	return true;
#endif
}

#ifdef _XBOX
void c_water_renderer::update_bump_matrices(s_water_definition const *water)
{
	match_assert(THIS_FILE, 898, water);

	real_vector3d camera_forward = render.camera.forward;
	real angle = atan2f(camera_forward.i, camera_forward.j);

	angle += water->rotate_offset;
	matrix4x3_rotation_from_axis_and_angle(&m_mat_bump, global_up3d, sinf(angle), cosf(angle));

	D3DDevice::SetTextureStageState(1, D3DTSS_BUMPENVMAT00, FtoDW(m_mat_bump.forward.i * water->reflection_bump_scale));
	D3DDevice::SetTextureStageState(1, D3DTSS_BUMPENVMAT01, FtoDW(m_mat_bump.forward.j * water->reflection_bump_scale));
	D3DDevice::SetTextureStageState(1, D3DTSS_BUMPENVMAT10, FtoDW(m_mat_bump.left.i * water->reflection_bump_scale));
	D3DDevice::SetTextureStageState(1, D3DTSS_BUMPENVMAT11, FtoDW(m_mat_bump.left.j * water->reflection_bump_scale));

	D3DDevice::SetTextureStageState(2, D3DTSS_BUMPENVMAT00, FtoDW(-m_mat_bump.forward.i * water->refraction_bump_scale));
	D3DDevice::SetTextureStageState(2, D3DTSS_BUMPENVMAT01, FtoDW(-m_mat_bump.forward.j * water->refraction_bump_scale));
	D3DDevice::SetTextureStageState(2, D3DTSS_BUMPENVMAT10, FtoDW(-m_mat_bump.left.i * water->refraction_bump_scale));
	D3DDevice::SetTextureStageState(2, D3DTSS_BUMPENVMAT11, FtoDW(-m_mat_bump.left.j * water->refraction_bump_scale));

	D3DDevice::SetTextureStageState(3, D3DTSS_BUMPENVMAT00, FtoDW(m_mat_bump.forward.i * water->fresnel_scale));
	D3DDevice::SetTextureStageState(3, D3DTSS_BUMPENVMAT01, FtoDW(m_mat_bump.forward.j * water->fresnel_scale));
	D3DDevice::SetTextureStageState(3, D3DTSS_BUMPENVMAT10, FtoDW(m_mat_bump.left.i * water->fresnel_scale));
	D3DDevice::SetTextureStageState(3, D3DTSS_BUMPENVMAT11, FtoDW(m_mat_bump.left.j * water->fresnel_scale));
}

void c_water_renderer::update_world_matrices(s_water_definition const *water)
{
	match_assert(THIS_FILE, 963, water);

	if (water->field_of_view != 0.0f)
	{
		real bias = water->dynamic_height_bias;
		real water_height = water->height;
		real_point3d origin = global_window_parameters.camera.position;
		real scale = origin.z - water_height;

		if (scale < 0.0f)
		{
			scale = -scale;
		}

		if (scale < k_real_epsilon)
		{
			scale = k_real_epsilon;
		}

		water_height = water_height - (bias * scale);

		matrix4x3_rotation_from_vectors_up_forward(&m_water_world_matrix, &render.camera.forward, global_up3d);
		m_water_world_matrix.position.x = origin.x;
		m_water_world_matrix.position.y = origin.y;
		m_water_world_matrix.position.z = water_height;
		m_water_world_matrix.scale = scale;

		real water_half_width = tanf(water->field_of_view / 2.0f) * water->aspect;
		real camera_aspect = ((real)global_window_parameters.camera.viewport_bounds.x1 - (real)global_window_parameters.camera.viewport_bounds.x0) /
			(global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0);

		if (rasterizer_get_is_widescreen())
		{
			camera_aspect *= 1.5f;
		}

		real screen_half_width = (tanf(global_window_parameters.camera.vertical_field_of_view / 2.0f < k_half_pi * 0.497f ?
			global_window_parameters.camera.vertical_field_of_view / 2.0f :
			k_half_pi * 0.497f) * camera_aspect);
		real width_scale = MAX(screen_half_width / water_half_width, 1.0f);

		if (width_scale > 1.0f)
		{
			width_scale *= 1.13f;
		}

		real_matrix4x3_to_s_model_skinning_matrix_scale_xy(&m_water_skinning_matrix, &m_water_world_matrix, scale, scale * width_scale);

		/* The corners of the water in its own space: the near edge is behind the camera, the far edge at the far plane. */
		real offset_angle = -(water->field_of_view / 25.0f) * 12.0f;
		real distance = tanf(offset_angle);
		real half_width = tanf(water->field_of_view / 2.0f) * water->aspect;
		real y = sqrtf(distance * distance + 1.0f) * half_width;

		m_corner_points[0].x = distance;
		m_corner_points[0].y = -y;
		m_corner_points[0].z = 0.0f;
		m_corner_points[1].x = distance;
		m_corner_points[1].y = y;
		m_corner_points[1].z = 0.0f;

		distance = water->far_z;
		y = sqrtf(distance * distance + 1.0f) * half_width;

		m_corner_points[3].x = distance;
		m_corner_points[3].y = -y;
		m_corner_points[3].z = 0.0f;
		m_corner_points[2].x = distance;
		m_corner_points[2].y = y;
		m_corner_points[2].z = 0.0f;

		real_point3d temp_points[k_water_corner_point_count];

		temp_points[0].x = (dot_product3d((real_vector3d const *)&m_corner_points[0], (real_vector3d const *)&m_water_skinning_matrix.x) + m_water_skinning_matrix.x.l);
		temp_points[1].x = dot_product3d((real_vector3d const *)&m_corner_points[1], (real_vector3d const *)&m_water_skinning_matrix.x) + m_water_skinning_matrix.x.l;
		temp_points[2].x = dot_product3d((real_vector3d const *)&m_corner_points[2], (real_vector3d const *)&m_water_skinning_matrix.x) + m_water_skinning_matrix.x.l;
		temp_points[3].x = dot_product3d((real_vector3d const *)&m_corner_points[3], (real_vector3d const *)&m_water_skinning_matrix.x) + m_water_skinning_matrix.x.l;

		temp_points[0].y = (dot_product3d((real_vector3d const *)&m_corner_points[0], (real_vector3d const *)&m_water_skinning_matrix.y) + m_water_skinning_matrix.y.l);
		temp_points[1].y = dot_product3d((real_vector3d const *)&m_corner_points[1], (real_vector3d const *)&m_water_skinning_matrix.y) + m_water_skinning_matrix.y.l;
		temp_points[2].y = dot_product3d((real_vector3d const *)&m_corner_points[2], (real_vector3d const *)&m_water_skinning_matrix.y) + m_water_skinning_matrix.y.l;
		temp_points[3].y = dot_product3d((real_vector3d const *)&m_corner_points[3], (real_vector3d const *)&m_water_skinning_matrix.y) + m_water_skinning_matrix.y.l;

		temp_points[0].z = dot_product3d((real_vector3d const *)&m_corner_points[0], (real_vector3d const *)&m_water_skinning_matrix.z) + m_water_skinning_matrix.z.l;
		temp_points[1].z = (dot_product3d((real_vector3d const *)&m_corner_points[1], (real_vector3d const *)&m_water_skinning_matrix.z) + m_water_skinning_matrix.z.l);
		temp_points[2].z = dot_product3d((real_vector3d const *)&m_corner_points[2], (real_vector3d const *)&m_water_skinning_matrix.z) + m_water_skinning_matrix.z.l;
		temp_points[3].z = dot_product3d((real_vector3d const *)&m_corner_points[3], (real_vector3d const *)&m_water_skinning_matrix.z) + m_water_skinning_matrix.z.l;

		csmemcpy(m_corner_points, temp_points, sizeof(m_corner_points));
	}
}

inline void matrix4x3_rotation_from_vectors_up_forward(real_matrix4x3 *matrix, real_vector3d const *forward, real_vector3d const *up)
{
	matrix->scale = 1.0f;
	matrix->up = *up;
	cross_product3d(up, forward, &matrix->left);
	normalize3d(&matrix->left);
	cross_product3d(&matrix->left, up, &matrix->forward);
	normalize3d(&matrix->forward);
	set_real_point3d(&matrix->position, 0.0f, 0.0f, 0.0f);
}

inline void real_matrix4x3_to_s_model_skinning_matrix_scale_xy(s_model_skinning_matrix *skinning_matrix, real_matrix4x3 const *matrix, real scale_x, real scale_y)
{
	skinning_matrix->x.i = matrix->forward.i * scale_x;
	skinning_matrix->x.j = matrix->left.i * scale_y;
	skinning_matrix->x.k = matrix->up.i;
	skinning_matrix->x.l = matrix->position.x;
	skinning_matrix->y.i = matrix->forward.j * scale_x;
	skinning_matrix->y.j = matrix->left.j * scale_y;
	skinning_matrix->y.k = matrix->up.j;
	skinning_matrix->y.l = matrix->position.y;
	skinning_matrix->z.i = matrix->forward.k * scale_x;
	skinning_matrix->z.j = matrix->left.k * scale_y;
	skinning_matrix->z.k = matrix->up.k;
	skinning_matrix->z.l = matrix->position.z;
}

void c_water_renderer::set_water_constants(s_water_definition const *water)
{
	real_vector4d vector;
	real_vector4d sun_direction;
	real_vector4d constant_data;

	vector.i = 1.0f;
	vector.j = -1.0f;
	vector.k = -1.0f;
	vector.l = 0.5f;
	D3DDevice::SetVertexShaderConstant(_water_vertex_constant_scale, &vector, 1);

	real sin_theta = sinf(water->sun_direction_heading);
	real cos_theta = cosf(water->sun_direction_heading);
	real sin_phi = sinf(water->sun_direction_pitch);
	real cos_phi = cosf(water->sun_direction_pitch);

	vector.i = cos_theta * sin_phi;
	vector.j = sin_theta * sin_phi;
	vector.k = cos_phi;
	vector.l = water->sun_specular_power;

	sun_direction.i = -vector.j;
	sun_direction.j = vector.k;
	sun_direction.k = vector.i;

	sun_direction.i = -sun_direction.i;
	real swap = sun_direction.j;
	sun_direction.j = sun_direction.k;
	sun_direction.k = swap;

	sun_direction.i = vector.i * 0.5f + 0.5f;
	sun_direction.j = vector.j * 0.5f + 0.5f;
	sun_direction.k = vector.k * 0.5f + 0.5f;
	sun_direction.l = 0.497f;
	D3DDevice::SetVertexShaderConstant(_water_vertex_constant_sun_direction, &sun_direction, 1);

	if (water->far_z > k_real_epsilon &&
		water->fog_near > k_real_epsilon &&
		water->fog_far > k_real_epsilon &&
		water->fog_far - water->fog_near > k_real_epsilon)
	{
		real fog_near = water->fog_near / water->far_z * D3DZ_MAX_D24S8;
		real fog_far = water->fog_far / water->far_z * D3DZ_MAX_D24S8;

		vector.i = 1.0f / (fog_far - fog_near);
		vector.j = -fog_near * 1.0f / (fog_far - fog_near);
		vector.k = 0.0f;
		vector.l = 0.0f;
		D3DDevice::SetVertexShaderConstant(_water_vertex_constant_fog, &vector, 1);
	}
	else
	{
		vector.i = 0.0f;
		vector.j = 0.0f;
		vector.k = 0.0f;
		vector.l = 0.0f;
		D3DDevice::SetVertexShaderConstant(_water_vertex_constant_fog, &vector, 1);
	}

	pixel32 fog_color = real_rgb_color_to_pixel32(&water->horizon_color);
	D3DDevice::SetRenderState(D3DRS_FOGCOLOR, fog_color);

	constant_data = water->center_and_extents;
	if (constant_data.k > k_real_epsilon)
	{
		constant_data.k = 1.0f / constant_data.k;
	}
	if (constant_data.l > k_real_epsilon)
	{
		constant_data.l = 1.0f / constant_data.l;
	}
	constant_data.j = -water->center_and_extents.j;
	D3DDevice::SetVertexShaderConstant(_water_vertex_constant_center_and_extents, &constant_data, 1);

	constant_data.i = water->sun_spot_color.red;
	constant_data.j = water->sun_spot_color.green;
	constant_data.k = water->sun_spot_color.blue;
	constant_data.l = 1.0f;
	D3DDevice::SetVertexShaderConstant(_water_vertex_constant_sun_spot_color, &constant_data, 1);
}
#endif

#ifdef TAG_BUILD
void water_definition_delete(tag_block *block, long element_index)
{
	if (block->count > 0)
	{
		s_water_definition *water_definition = TAG_BLOCK_GET_ELEMENT(block, element_index, s_water_definition);

		geometry_cache_block_delete(&water_definition->block_info);

		if (water_definition->section.count > 0)
		{
			geometry_section *section = TAG_BLOCK_GET_ELEMENT(&water_definition->section, 0, geometry_section);

			if (section && section->vertex_buffers.count > 0)
			{
				rasterizer_vertex_buffer *vertex_buffer = TAG_BLOCK_GET_ELEMENT(&section->vertex_buffers, 0, rasterizer_vertex_buffer);

				geometry_vertex_buffer_interface_get()->vertex_buffer_delete(vertex_buffer);
			}
		}
	}
}

bool water_definition_postprocess(long tag_index, s_water_definition *water_definition, bool for_editing)
{
	if (!for_editing && water_definition->field_of_view != 0.0f && !water_definition->block_info.flags.test(_geometry_block_cached_bit))
	{
		tag_block_resize(&water_definition->section, 1);
		geometry_section *section = TAG_BLOCK_GET_ELEMENT(&water_definition->section, 0, geometry_section);

		geometry_block_info_initialize(&water_definition->block_info);
		tag_block_resize(&section->vertex_buffers, 1);

		rasterizer_vertex_buffer *vertex_buffer = TAG_BLOCK_GET_ELEMENT(&section->vertex_buffers, 0, rasterizer_vertex_buffer);
		rasterizer_vertex_declaration const *declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_rigid);
		word row_count = 0;
		long vertices_per_row = k_water_vertices_per_row;
		geometry_vertex_buffer_interface const *vertex_buffer_interface = geometry_vertex_buffer_interface_get();

		if (vertex_buffer_interface->geometry_is_prebuilt && vertex_buffer_interface->geometry_is_prebuilt())
		{
			geometry_section_verify_block_info(tag_index, &water_definition->section, &water_definition->block_info);
		}
		else if (vertex_buffer_interface->vertex_buffer_new(vertex_buffer, declaration, k_water_maximum_vertex_count, 0, 0, true, NULL, 0, tag_index))
		{
			real field_of_view = water_definition->field_of_view == 0.0f ? 1.0f : water_definition->field_of_view;
			real aspect = water_definition->aspect == 0.0f ? 4.0f / 3.0f : water_definition->aspect;
			real far_z = water_definition->far_z == 0.0f ? 256.0f : water_definition->far_z;
			real angle_step = field_of_view * 0.04f;
			real half_width = aspect * tangent(field_of_view * 0.5f);
			real half_width_squared = half_width * half_width;
			real side_length = square_root(half_width_squared + 1.0f);
			real_point3d *vertices;
			long expected_buffer_size;

			if (vertex_buffer_interface->vertex_buffer_lock(vertex_buffer, 0, k_water_maximum_vertex_count, (void **)&vertices, &expected_buffer_size))
			{
				real x = 0.0f;
				real angle = -(angle_step * 12.0f);
				real maximum_angle = 1.5707964f - angle_step * (1.0f / 3.0f);
				long bytes_written = 0;

				for (; angle < maximum_angle; angle += angle_step)
				{
					x = tangent(angle);
					real y = square_root((x * x + 1.0f) * (half_width_squared / (side_length * side_length - half_width_squared)));

					row_count++;
					for (word column = 0; column < vertices_per_row; column++)
					{
						vertices->x = x;
						vertices->y = -((real)column * (2.0f / k_water_quads_per_row * y) - y);
						vertices->z = 0.0f;
						vertices++;
						bytes_written += sizeof(real_point3d);
					}
				}

				/* the last row lies at the far plane */
				if (x < far_z)
				{
					real y = square_root((far_z * far_z + 1.0f) * (half_width_squared / (side_length * side_length - half_width_squared)));

					row_count++;
					for (word column = 0; column < vertices_per_row; column++)
					{
						vertices->x = far_z;
						vertices->y = -((real)column * (2.0f / k_water_quads_per_row * y) - y);
						vertices->z = 0.0f;
						vertices++;
						bytes_written += sizeof(real_point3d);
					}
				}

				vertex_buffer_interface->vertex_buffer_unlock(vertex_buffer);
				match_assert(THIS_FILE, 213, bytes_written<= expected_buffer_size);
			}

			long num_indices = (row_count - 1) * k_water_quads_per_row * 4;
			match_assert(THIS_FILE, 219, num_indices < k_max_index_buffer_size);

			tag_block_resize(&section->indices, num_indices);
			word *indices = (word *)section->indices.address;

			for (word row = 0; row < row_count - 1; row++)
			{
				word row_start = row * k_water_vertices_per_row;
				word next_row_start = (row + 1) * k_water_vertices_per_row;

				for (word column = 0; column < k_water_quads_per_row; column++)
				{
					*indices++ = row_start + column;
					*indices++ = next_row_start + column;
					*indices++ = next_row_start + column + 1;
					*indices++ = row_start + column + 1;
				}
			}

			geometry_section_build_block_info(tag_index, &water_definition->section, &water_definition->block_info);
		}
	}

	return true;
}
#endif

/* ---------- private code */

#ifdef _XBOX
/* The render states take the bits of a real. */
static unsigned long FtoDW(real value)
{
	return *(unsigned long *)&value;
}
#endif
