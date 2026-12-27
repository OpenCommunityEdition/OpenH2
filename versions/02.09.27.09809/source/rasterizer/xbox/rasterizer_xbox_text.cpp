#ifdef _XBOX

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "math/color_math.h"
#include "math/geometry.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_text.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\xbox\\rasterizer_xbox_text.cpp"

enum
{
	_rasterizer_vertex_register_texcoord = 3
};

/* ---------- macros */

#define xbox_memory_consumer_begin(name, file, line) \
	do \
	{ \
		debug_xbox_memory_consumer(name, file, line); \
	} while (0)

#ifdef DEBUG
#define rasterizer_d3d_call(line, success, call) \
	{ \
		HRESULT hr; \
		xbox_memory_consumer_begin(#call, THIS_FILE, line); \
		hr = call; \
		xbox_memory_consumer_end(); \
		success = success && SUCCEEDED(hr); \
		if (!success) \
		{ \
			rasterizer_error(hr, #call); \
		} \
	}
#else
#define rasterizer_d3d_call(line, success, call) call
#endif

/* ---------- structures */

struct s_rasterizer_xbox_text_globals
{
	bool restart_debug_rendering;
	bool software_rasterize_valid;
	IDirect3DSurface8 *target_surface;
	bitmap_data *text_cache_bitmap;
	long text_cache_bitmap_width;
	long text_cache_bitmap_height;
	short text_cache_bitmap_format;
	word *text_cache_bitmap_pixels;
	bool target_surface_locked;
	long target_surface_width;
	long target_surface_height;
	long target_surface_pitch;
	void *target_surface_pixels;
};

/* ---------- prototypes */

static bool rasterizer_text_software_rasterize_character(dynamic_screen_vertex const *vertices);

/* ---------- globals */

static s_rasterizer_xbox_text_globals rasterizer_xbox_text_globals;

/* ---------- code */

void rasterizer_text_begin(rasterizer_dynamic_screen_geometry_parameters const *parameters)
{
	bool success = true;

	if (rasterizer_debug_active())
	{
		rasterizer_debug_end();
		rasterizer_xbox_text_globals.restart_debug_rendering = true;
	}
	else
	{
		rasterizer_xbox_text_globals.restart_debug_rendering = false;
	}

	if (!parameters->use_shader)
	{
		rasterizer_shader_submit_initialize();
	}

	rasterizer_xbox_text_globals.software_rasterize_valid = false;
	if (rasterizer_frame_is_software())
	{
		rasterizer_xbox_text_globals.target_surface = NULL;
		rasterizer_xbox_text_globals.target_surface_locked = false;
		rasterizer_d3d_call(77, success, IDirect3DDevice8_GetBackBuffer(global_d3d_device, rasterizer_globals.gpu_crashed ? -1 : 0, D3DBACKBUFFER_TYPE_MONO, &rasterizer_xbox_text_globals.target_surface));

		if (rasterizer_xbox_text_globals.target_surface)
		{
			rasterizer_xbox_text_globals.target_surface_locked = rasterizer_surface_lock(rasterizer_xbox_text_globals.target_surface,
				&rasterizer_xbox_text_globals.target_surface_width,
				&rasterizer_xbox_text_globals.target_surface_height,
				&rasterizer_xbox_text_globals.target_surface_pitch,
				&rasterizer_xbox_text_globals.target_surface_pixels);
		}

		if (rasterizer_xbox_text_globals.target_surface_locked)
		{
			rasterizer_xbox_text_globals.text_cache_bitmap = rasterizer_text_cache_get_bitmap();
			if (rasterizer_xbox_text_globals.text_cache_bitmap &&
				!TEST_BIT(rasterizer_xbox_text_globals.text_cache_bitmap->flags, _bitmap_compressed_bit) &&
				!TEST_BIT(rasterizer_xbox_text_globals.text_cache_bitmap->flags, _bitmap_swizzled_bit))
			{
				rasterizer_xbox_text_globals.text_cache_bitmap_width = bitmap_mipmap_get_width(rasterizer_xbox_text_globals.text_cache_bitmap, 0);
				rasterizer_xbox_text_globals.text_cache_bitmap_height = bitmap_mipmap_get_height(rasterizer_xbox_text_globals.text_cache_bitmap, 0);
				rasterizer_xbox_text_globals.text_cache_bitmap_format = rasterizer_xbox_text_globals.text_cache_bitmap->format;
				rasterizer_xbox_text_globals.text_cache_bitmap_pixels = (word *)bitmap_mipmap_address(rasterizer_xbox_text_globals.text_cache_bitmap, 0);
				if (rasterizer_xbox_text_globals.text_cache_bitmap_width > 0 &&
					rasterizer_xbox_text_globals.text_cache_bitmap_height > 0 &&
					rasterizer_xbox_text_globals.text_cache_bitmap_format == _bitmap_format_a4r4g4b4 &&
					rasterizer_xbox_text_globals.text_cache_bitmap_pixels)
				{
					rasterizer_xbox_text_globals.software_rasterize_valid = true;
				}
			}
		}
	}
	else if (rasterizer_debug_options.draw_dynamic_screen_geometry && global_window_parameters.rasterizer_target == _rasterizer_target_render_primary)
	{
		match_assert(THIS_FILE, 118, global_d3d_device);
		match_assert(THIS_FILE, 120, parameters);
		match_assert(THIS_FILE, 122, parameters->map[0]);
		match_assert(THIS_FILE, 124, !parameters->map[2] || parameters->map[1]);
		match_assert(THIS_FILE, 126, !parameters->map[1] || !parameters->meter_parameters);

		if (!parameters->use_shader)
		{
			rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
			rasterizer_set_framebuffer_blend_function(parameters->framebuffer_blend_function);
		}

		{
			short viewport_width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short viewport_height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real_vector2d geometry_offset =
			{
				parameters->offset ? parameters->offset->i * 2.0f / viewport_width : 0.0f,
				parameters->offset ? -parameters->offset->j * 2.0f / viewport_height : 0.0f
			};
			real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4] =
			{
				{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width + geometry_offset.i },
				{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f / viewport_height + 1.0f + geometry_offset.j },
				{ 0.0f, 0.0f, 0.0f, 0.5f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ parameters->map_texture_scale[0].i, parameters->map_texture_scale[0].j, 0.0f, 1.0f }
			};
			real vsh_constants__screenproj2[VSH_CONSTANTS__SCREENPROJ2_COUNT][4] =
			{
				{ parameters->map_texture_scale[1].i, parameters->map_texture_scale[1].j, parameters->map_texture_scale[2].i, parameters->map_texture_scale[2].j },
				{ parameters->map_anchor_screen[0] ? 1.0f : 0.0f, parameters->map_anchor_screen[0] ? 0.0f : 1.0f, parameters->map_anchor_screen[1] ? 1.0f : 0.0f, parameters->map_anchor_screen[1] ? 0.0f : 1.0f },
				{ parameters->map_anchor_screen[2] ? 1.0f : 0.0f, parameters->map_anchor_screen[2] ? 0.0f : 1.0f, parameters->map_offset[0] ? parameters->map_offset[0]->x : 0.0f, parameters->map_offset[0] ? parameters->map_offset[0]->y : 0.0f },
				{ parameters->map_offset[1] ? parameters->map_offset[1]->x : 0.0f, parameters->map_offset[1] ? parameters->map_offset[1]->y : 0.0f, parameters->map_offset[2] ? parameters->map_offset[2]->x : 0.0f, parameters->map_offset[2] ? parameters->map_offset[2]->y : 0.0f },
				{ parameters->map_scale[0].i, parameters->map_scale[0].j, parameters->map_scale[1].i, parameters->map_scale[1].j },
				{ parameters->map_scale[2].i, parameters->map_scale[2].j, 0.0f, 0.0f }
			};

			rasterizer_d3d_call(196, success, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_START_INDEX, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT));
			rasterizer_d3d_call(201, success, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ2_START_INDEX, vsh_constants__screenproj2, VSH_CONSTANTS__SCREENPROJ2_COUNT));
		}

		for (short map_index = 0; map_index < k_maximum_dynamic_screen_geometry_maps; map_index++)
		{
			if (!parameters->map[map_index])
			{
				break;
			}

			rasterizer_set_texture_bitmap_data(map_index, parameters->map[map_index], 0.0f);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_ADDRESSU, parameters->map_wrapped[map_index] ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_ADDRESSV, parameters->map_wrapped[map_index] ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_MAGFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_MINFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_MIPFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_MAXANISOTROPY, 0);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_MIPMAPLODBIAS, 0);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_MAXMIPLEVEL, 0);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_COLORSIGN, 0);
			rasterizer_submit_texture_stage_state(map_index, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
		}

		if (parameters->map[0] && !parameters->use_shader)
		{
			real_argb_color tint_colors[k_maximum_dynamic_screen_geometry_maps];
			short combiner_count;

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			combiner_count = 0;
			pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(parameters->map[0] != NULL, parameters->map[1] != NULL, parameters->map[2] != NULL, PS_TEXTUREMODES_NONE);

			tint_colors[0].rgb = parameters->map_tint[0][0] ? *parameters->map_tint[0][0] : *global_real_rgb_white;
			tint_colors[1].rgb = parameters->map_tint[1][0] ? *parameters->map_tint[1][0] : *global_real_rgb_white;
			tint_colors[2].rgb = parameters->map_tint[2][0] ? *parameters->map_tint[2][0] : *global_real_rgb_white;
			tint_colors[0].alpha = parameters->map_fade[0] ? *parameters->map_fade[0] : 1.0f;
			tint_colors[1].alpha = parameters->map_fade[1] ? *parameters->map_fade[1] : 1.0f;
			tint_colors[2].alpha = parameters->map_fade[2] ? *parameters->map_fade[2] : 1.0f;
			pixel_shader.definition.PSConstant0[0] = real_argb_color_to_pixel32(&tint_colors[0]);
			pixel_shader.definition.PSConstant1[0] = real_argb_color_to_pixel32(&tint_colors[1]);
			pixel_shader.definition.PSConstant0[1] = real_argb_color_to_pixel32(&tint_colors[2]);
			pixel_shader.definition.PSConstant0[4] = real_argb_color_to_pixel32(&parameters->plasma_fade);
			pixel_shader.definition.PSConstant0[5] = real_argb_color_to_pixel32(&parameters->plasma_fade);
			pixel_shader.definition.PSConstant0[6] = real_argb_color_to_pixel32(&parameters->plasma_fade);
			pixel_shader.definition.PSConstant0[7] = real_argb_color_to_pixel32(&parameters->plasma_fade);

			pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_T1, PS_REGISTER_C1);
			pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_C1 | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			combiner_count++;

			pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_C0, PS_REGISTER_T0, PS_REGISTER_V0);
			pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_T2, PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_T2, PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			combiner_count++;

			pixel_shader.definition.PSCombinerCount = combiner_count | (PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1) << 8 | PS_COMBINERCOUNT_MUX_MSB << 8;
			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
			rasterizer_set_pixel_shader(&pixel_shader);
		}

		rasterizer_submit_hardcoded_vertex_shader(_vertex_shader_screen);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_text_begin failed");
	}
}

void rasterizer_text_draw_character(dynamic_screen_vertex const *vertices)
{
	bool success = true;

	if (rasterizer_frame_is_software())
	{
		rasterizer_text_software_rasterize_character(vertices);
	}
	else if (rasterizer_debug_options.draw_dynamic_screen_geometry && global_window_parameters.rasterizer_target == _rasterizer_target_render_primary)
	{
		short vertex_index;

		match_assert(THIS_FILE, 327, global_d3d_device);

		rasterizer_synchronize_textures();
		rasterizer_d3d_call(331, success, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
		for (vertex_index = 0; vertex_index < k_vertices_per_quadrilateral_count; vertex_index++)
		{
			rasterizer_d3d_call(336, success, IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 9, vertices[vertex_index].color));
			rasterizer_d3d_call(339, success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, _rasterizer_vertex_register_texcoord, vertices[vertex_index].texcoord.u, vertices[vertex_index].texcoord.v));
			rasterizer_d3d_call(342, success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, vertices[vertex_index].position.x, vertices[vertex_index].position.y));
		}
		rasterizer_d3d_call(345, success, IDirect3DDevice8_End(global_d3d_device));
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_text_draw_character failed");
	}
}

void rasterizer_text_end(void)
{
	if (rasterizer_frame_is_software())
	{
		if (rasterizer_xbox_text_globals.target_surface)
		{
			IDirect3DSurface8_Release(rasterizer_xbox_text_globals.target_surface);
			rasterizer_xbox_text_globals.target_surface = NULL;
		}
		rasterizer_xbox_text_globals.text_cache_bitmap = NULL;
		rasterizer_xbox_text_globals.target_surface_locked = false;
	}

	if (rasterizer_xbox_text_globals.restart_debug_rendering)
	{
		rasterizer_debug_begin(true);
		rasterizer_xbox_text_globals.restart_debug_rendering = false;
	}
}

static bool rasterizer_text_software_rasterize_character(dynamic_screen_vertex const *vertices)
{
	bool success = true;

	if (rasterizer_xbox_text_globals.target_surface && rasterizer_xbox_text_globals.text_cache_bitmap && rasterizer_xbox_text_globals.target_surface_locked)
	{
		point2d origin;
		point2d size;

		origin.x = (short)real_to_long_floor(vertices[0].position.x);
		origin.y = (short)real_to_long_floor(vertices[0].position.y);
		size.x = (short)real_to_long_floor(vertices[1].position.x - vertices[0].position.x);
		size.y = (short)real_to_long_floor(vertices[3].position.y - vertices[0].position.y);
		if (size.x > 0 && size.y > 0)
		{
			point2d screen_point;
			real_point2d texcoord = vertices[0].texcoord;
			point2d bitmap_point;
			long dx;
			long dy;
			real_vector2d texcoord_delta;

			vector_from_points2d(&vertices[0].texcoord, &vertices[2].texcoord, &texcoord_delta);
			texcoord_delta.i /= size.x;
			texcoord_delta.j /= size.y;
			for (dy = 0; dy < size.y; dy++)
			{
				screen_point.y = origin.y + dy;
				if (screen_point.y >= 0 && screen_point.y < rasterizer_xbox_text_globals.target_surface_height)
				{
					bitmap_point.y = (short)real_to_long_round(dy * texcoord_delta.j + texcoord.v);
					bitmap_point.y = PIN(bitmap_point.y, 0, rasterizer_xbox_text_globals.text_cache_bitmap_height - 1);
					for (dx = 0; dx < size.x; dx++)
					{
						screen_point.x = origin.x + dx;
						if (screen_point.x >= 0 && screen_point.x < rasterizer_xbox_text_globals.target_surface_width)
						{
							word pixel;
							long pixel_index;

							bitmap_point.x = (short)real_to_long_round(dx * texcoord_delta.i + texcoord.u);
							bitmap_point.x = PIN(bitmap_point.x, 0, rasterizer_xbox_text_globals.text_cache_bitmap_width - 1);
							pixel_index = bitmap_point.x + bitmap_point.y * rasterizer_xbox_text_globals.text_cache_bitmap_width;
							pixel = rasterizer_xbox_text_globals.text_cache_bitmap_pixels[pixel_index];
							match_assert(THIS_FILE, 439, rasterizer_xbox_text_globals.text_cache_bitmap_format==_bitmap_format_a4r4g4b4);
							if (pixel & 0xf000)
							{
								long target_index = screen_point.y * rasterizer_xbox_text_globals.target_surface_pitch / sizeof(pixel32) + screen_point.x;

								((pixel32 *)rasterizer_xbox_text_globals.target_surface_pixels)[target_index] = vertices[0].color;
							}
						}
					}
				}
			}
		}
	}
	else
	{
		success = false;
	}

	return success;
}

void rasterizer_screen_box_begin(void)
{
	bool success = true;

	rasterizer_shader_submit_initialize();
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);

	{
		short viewport_width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		short viewport_height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
		real_vector2d geometry_offset = { 0.0f, 0.0f };
		real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4] =
		{
			{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width + geometry_offset.i },
			{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f / viewport_height + 1.0f + geometry_offset.j },
			{ 0.0f, 0.0f, 0.0f, 0.5f },
			{ 0.0f, 0.0f, 0.0f, 1.0f },
			{ 1.0f, 1.0f, 0.0f, 1.0f }
		};
		real vsh_constants__screenproj2[VSH_CONSTANTS__SCREENPROJ2_COUNT][4];

		csmemset(vsh_constants__screenproj2, 0, sizeof(vsh_constants__screenproj2));
		rasterizer_d3d_call(505, success, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_START_INDEX, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT));
		rasterizer_d3d_call(510, success, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ2_START_INDEX, vsh_constants__screenproj2, VSH_CONSTANTS__SCREENPROJ2_COUNT));
	}

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
	pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_ONE, PS_REGISTER_V0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_ONE, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
	pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
	rasterizer_set_pixel_shader(&pixel_shader);

	rasterizer_submit_hardcoded_vertex_shader(_vertex_shader_screen);

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer__begin failed");
	}
}

void rasterizer_screen_box_draw(rectangle2d const *box, real_argb_color const *color)
{
	bool success = true;
	short vertex_index;

	match_assert(THIS_FILE, 545, global_d3d_device);

	rasterizer_synchronize_textures();
	rasterizer_d3d_call(549, success, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
	rasterizer_d3d_call(552, success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, color->red, color->green, color->blue, color->alpha));
	for (vertex_index = 0; vertex_index < k_vertices_per_quadrilateral_count; vertex_index++)
	{
		bool top = vertex_index < 2;
		bool right = vertex_index == 1 || vertex_index == 2;

		rasterizer_d3d_call(561, success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, right ? box->x1 : box->x0, top ? box->y0 : box->y1));
	}
	rasterizer_d3d_call(564, success, IDirect3DDevice8_End(global_d3d_device));
}

void rasterizer_screen_box_end(void)
{
}

#else

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_text.h"

/* ---------- code */

void rasterizer_screen_box_begin(void)
{
}

void rasterizer_screen_box_draw(rectangle2d const *box, real_argb_color const *color)
{
}

void rasterizer_screen_box_end(void)
{
}

#endif // _XBOX
