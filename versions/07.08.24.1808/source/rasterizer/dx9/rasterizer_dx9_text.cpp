/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/system_headers.h"
#include "math/color_math.h"
#include "math/geometry.h"
#include "math/integer_math.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/dx9/rasterizer_dx9_vertex_shaders.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_text.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_text.cpp"

enum
{
	k_rasterizer_text_vertices_per_character= 6,
	k_rasterizer_text_vertex_count= 256 * k_rasterizer_text_vertices_per_character
};

enum
{
	_shader_text_default_text= 0,
	_shader_text_box,
	NUMBER_OF_TEXT_SHADERS
};

enum
{
	VSH_CONSTANTS__SCREENPROJ_START_INDEX= 177,
	VSH_CONSTANTS__SCREENPROJ_COUNT= 5,
	VSH_CONSTANTS__SCREENPROJ2_START_INDEX= 182,
	VSH_CONSTANTS__SCREENPROJ2_COUNT= 6
};

/* ---------- structures */

struct s_rasterizer_dx9_text_globals
{
	bool restart_debug_rendering;
	bool software_rasterize_valid;
	byte unknown2[0x2E]; /* 0x02; the software text of 2004 had its surface and bitmap here */
	dynamic_screen_vertex string_vertices[k_rasterizer_text_vertex_count];
	long string_vertex_index;
};

/* ---------- globals */

/* the compiled pixel shaders, which are not here */
extern DWORD const *rasterizer_dx9_text[NUMBER_OF_TEXT_SHADERS];

static IDirect3DPixelShader9 *local_pixel_shaders[NUMBER_OF_TEXT_SHADERS];
static s_rasterizer_dx9_text_globals rasterizer_dx9_text_globals;

/* ---------- code */

void rasterizer_text_initialize(void)
{
	bool success= true;

	for (long i= 0; i<NUMBER_OF_TEXT_SHADERS && success; i++)
	{
		RASTERIZER_DX9_CALL(global_d3d_device->CreatePixelShader(rasterizer_dx9_text[i], &local_pixel_shaders[i]));
	}

	match_assert(THIS_FILE, 63, success);
}

void rasterizer_text_dispose(void)
{
	for (long i= 0; i<NUMBER_OF_TEXT_SHADERS; i++)
	{
		if (local_pixel_shaders[i])
		{
			local_pixel_shaders[i]->Release();
			local_pixel_shaders[i]= NULL;
		}
	}
}

static void rasterizer_text_draw_and_flush(void)
{
	bool success= true;

	if (rasterizer_dx9_text_globals.string_vertex_index>0)
	{
		match_assert(THIS_FILE, 82, global_d3d_device);

		rasterizer_submit_primitive_up(D3DPT_TRIANGLELIST, rasterizer_dx9_text_globals.string_vertex_index / 3, rasterizer_dx9_text_globals.string_vertices, sizeof(dynamic_screen_vertex));
		rasterizer_dx9_text_globals.string_vertex_index= 0;
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_text_draw_and_flush failed to draw string");
	}
}

void rasterizer_text_begin(rasterizer_dynamic_screen_geometry_parameters const *parameters)
{
	bool success= true;

	rasterizer_submit_renderstate(D3DRS_FOGENABLE, FALSE);

	if (rasterizer_debug_active())
	{
		rasterizer_debug_end();
		rasterizer_dx9_text_globals.restart_debug_rendering= true;
	}
	else
	{
		rasterizer_dx9_text_globals.restart_debug_rendering= false;
	}

	rasterizer_dx9_text_globals.string_vertex_index= 0;

	if (!parameters->use_shader)
	{
		rasterizer_shader_submit_reset();
	}

	rasterizer_dx9_text_globals.software_rasterize_valid= false;

	if (rasterizer_debug_options.draw_dynamic_screen_geometry && global_window_parameters.rasterizer_target==_rasterizer_target_render_primary)
	{
		match_assert(THIS_FILE, 127, global_d3d_device);
		match_assert(THIS_FILE, 128, parameters);
		match_assert(THIS_FILE, 131, parameters->map[0]);
		match_assert(THIS_FILE, 134, parameters->map[1] == NULL && parameters->map[2] == NULL);

		if (!parameters->use_shader)
		{
			rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
			rasterizer_set_framebuffer_blend_function(parameters->framebuffer_blend_function);
		}

		short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
		real_vector2d geometry_offset=
		{
			parameters->offset ? parameters->offset->i * 2.0f / viewport_width : 0.0f,
			parameters->offset ? -parameters->offset->j * 2.0f / viewport_height : 0.0f
		};
		real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4]=
		{
			{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width + geometry_offset.i },
			{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f + 1.0f / viewport_height + geometry_offset.j },
			{ 0.0f, 0.0f, 0.0f, 0.5f },
			{ 0.0f, 0.0f, 0.0f, 1.0f },
			{ parameters->map_texture_scale[0].i, parameters->map_texture_scale[0].j, 0.0f, 1.0f }
		};

		rasterizer_submit_vertex_shader_constants(VSH_CONSTANTS__SCREENPROJ_START_INDEX, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT, true);

		rasterizer_set_texture_bitmap_data(0, parameters->map[0], 0.0f);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, parameters->map_wrapped[0] ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, parameters->map_wrapped[0] ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);

		if (!parameters->use_shader)
		{
			RASTERIZER_DX9_CALL(global_d3d_device->SetPixelShader(local_pixel_shaders[_shader_text_default_text]));

			real_rgba_constant tint_color(parameters->map_tint[0][0] ? *parameters->map_tint[0][0] : *global_real_rgb_white, parameters->map_fade[0] ? *parameters->map_fade[0] : 1.0f);

			rasterizer_submit_pixel_shader_constants(0, &tint_color, 1, true);
		}

		rasterizer_submit_hardcoded_vertex_shader(_vertex_shader_screen);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen);
		rasterizer_submit_stream_and_declaration_flush();
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_text_begin failed");
	}
}

void rasterizer_text_draw_character(dynamic_screen_vertex const *vertices)
{
	if (rasterizer_debug_options.draw_dynamic_screen_geometry && global_window_parameters.rasterizer_target==_rasterizer_target_render_primary)
	{
		if (rasterizer_dx9_text_globals.string_vertex_index + k_rasterizer_text_vertices_per_character>_countof(rasterizer_dx9_text_globals.string_vertices))
		{
			rasterizer_text_draw_and_flush();
		}

		match_assert(THIS_FILE, 220, rasterizer_dx9_text_globals.string_vertex_index + k_rasterizer_text_vertices_per_character <= _countof(rasterizer_dx9_text_globals.string_vertices));

		csmemcpy(&rasterizer_dx9_text_globals.string_vertices[rasterizer_dx9_text_globals.string_vertex_index], vertices, k_rasterizer_text_vertices_per_character * sizeof(dynamic_screen_vertex));
		rasterizer_dx9_text_globals.string_vertex_index+= k_rasterizer_text_vertices_per_character;
	}
}

void rasterizer_text_end(void)
{
	rasterizer_text_draw_and_flush();

	if (rasterizer_dx9_text_globals.restart_debug_rendering)
	{
		rasterizer_debug_begin(true);
		rasterizer_dx9_text_globals.restart_debug_rendering= false;
	}
}

void rasterizer_screen_box_begin(void)
{
	bool success= true;

	rasterizer_shader_submit_reset();
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);

	{
		short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
		real_vector2d geometry_offset= { 0.0f, 0.0f };
		real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4]=
		{
			{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width + geometry_offset.i },
			{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f + 1.0f / viewport_height + geometry_offset.j },
			{ 0.0f, 0.0f, 0.0f, 0.5f },
			{ 0.0f, 0.0f, 0.0f, 1.0f },
			{ 1.0f, 1.0f, 0.0f, 1.0f }
		};
		real vsh_constants__screenproj2[VSH_CONSTANTS__SCREENPROJ2_COUNT][4];

		csmemset(vsh_constants__screenproj2, 0, sizeof(vsh_constants__screenproj2));
		rasterizer_submit_vertex_shader_constants(VSH_CONSTANTS__SCREENPROJ_START_INDEX, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT, true);
		rasterizer_submit_vertex_shader_constants(VSH_CONSTANTS__SCREENPROJ2_START_INDEX, vsh_constants__screenproj2, VSH_CONSTANTS__SCREENPROJ2_COUNT, true);
	}

	RASTERIZER_DX9_CALL(global_d3d_device->SetPixelShader(local_pixel_shaders[_shader_text_box]));

	rasterizer_submit_hardcoded_vertex_shader(_vertex_shader_screen);
	rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen);
	rasterizer_submit_stream_and_declaration_flush();

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer__begin failed");
	}
}

void rasterizer_screen_box_draw(rectangle2d const *box, real_argb_color const *color)
{
	short vertex_index;
	dynamic_screen_vertex quad[k_vertices_per_quadrilateral_count];
	pixel32 pixel_color;

	match_assert(THIS_FILE, 320, global_d3d_device);

	pixel_color= real_argb_color_to_pixel32(color);

	for (vertex_index= 0; vertex_index<k_vertices_per_quadrilateral_count; vertex_index++)
	{
		bool top= vertex_index<2;
		bool right= vertex_index==1 || vertex_index==2;

		quad[vertex_index].position.x= right ? box->x1 : box->x0;
		quad[vertex_index].position.y= top ? box->y0 : box->y1;
		quad[vertex_index].color= pixel_color;
		quad[vertex_index].texcoord.x= right ? 1.0f : 0.0f;
		quad[vertex_index].texcoord.y= top ? 0.0f : 1.0f;
	}

	rasterizer_submit_primitive_up(D3DPT_TRIANGLEFAN, 2, quad, sizeof(dynamic_screen_vertex));
}

void rasterizer_screen_box_end(void)
{
}
