/* The flash of the screen, which takes the place of rasterizer_xbox_screen_effect.cpp. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/color_math.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"
#include "rasterizer/dx9/rasterizer_dx9_screen_effect.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_screen_effect.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "render/render_screen_flash.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_screen_effect.cpp"

/* ---------- types */

struct s_screen_flash_vertex
{
	real_point3d position;
	real w;
	real_point2d texcoord;
	unsigned long color;
};

/* ---------- globals */

/* The compiled shaders are not part of this source: only the table that the program fills with their addresses is. */
extern DWORD const *const rasterizer_dx9_screen_effect[_NUM_rasterizer_dx9_screen_effect];

static IDirect3DPixelShader9 *local_pixel_shaders[_NUM_rasterizer_dx9_screen_effect];

/* ---------- public code */

void rasterizer_screen_effect_initialize(void)
{
	HRESULT hr;

	for (long shader_index= 0; shader_index < _NUM_rasterizer_dx9_screen_effect; shader_index++)
	{
		hr= global_d3d_device->CreatePixelShader(rasterizer_dx9_screen_effect[shader_index], &local_pixel_shaders[shader_index]);
		match_assert(THIS_FILE, 269, SUCCEEDED(hr));
	}
}

void rasterizer_screen_effect_dispose(void)
{
	for (long shader_index= 0; shader_index < _NUM_rasterizer_dx9_screen_effect; shader_index++)
	{
		if (local_pixel_shaders[shader_index])
		{
			local_pixel_shaders[shader_index]->Release();
			local_pixel_shaders[shader_index]= NULL;
		}
	}
}

void rasterizer_screen_effect_set_pixel_shader(long shader_index)
{
	match_assert(THIS_FILE, 283, shader_index<_NUM_rasterizer_dx9_screen_effect);
	global_d3d_device->SetPixelShader(local_pixel_shaders[shader_index]);
}

void rasterizer_screen_flash(void)
{
	match_assert(THIS_FILE, 292, global_d3d_device);

	if (rasterizer_debug_options.screen_flashes && global_window_parameters.screen_flash.type != _render_screen_flash_type_none)
	{
		real_argb_color positive_adjusted_color;
		real_argb_color negative_adjusted_color;
		D3DCOLOR positive_blend_color;
		D3DCOLOR negative_blend_color;
		real_argb_color constant_color;
		real color_scale;
		real cmin_max_invert[3];
		real invert_scale;

		positive_adjusted_color.alpha= global_window_parameters.screen_flash.intensity * global_window_parameters.screen_flash.color.alpha;
		positive_adjusted_color.red= global_window_parameters.screen_flash.intensity * global_window_parameters.screen_flash.color.red;
		positive_adjusted_color.green= global_window_parameters.screen_flash.intensity * global_window_parameters.screen_flash.color.green;
		positive_adjusted_color.blue= global_window_parameters.screen_flash.intensity * global_window_parameters.screen_flash.color.blue;
		negative_adjusted_color.alpha= global_window_parameters.screen_flash.intensity * global_window_parameters.screen_flash.color.alpha;
		negative_adjusted_color.red= global_window_parameters.screen_flash.intensity * (1.0f - global_window_parameters.screen_flash.color.red);
		negative_adjusted_color.green= global_window_parameters.screen_flash.intensity * (1.0f - global_window_parameters.screen_flash.color.green);
		negative_adjusted_color.blue= global_window_parameters.screen_flash.intensity * (1.0f - global_window_parameters.screen_flash.color.blue);

		positive_blend_color= D3DCOLOR_COLORVALUE(1.0f - positive_adjusted_color.red, 1.0f - positive_adjusted_color.green, 1.0f - positive_adjusted_color.blue, 1.0f - positive_adjusted_color.alpha);
		negative_blend_color= D3DCOLOR_COLORVALUE(1.0f - negative_adjusted_color.red, 1.0f - negative_adjusted_color.green, 1.0f - negative_adjusted_color.blue, 1.0f - negative_adjusted_color.alpha);

		color_scale= 0.0f;
		cmin_max_invert[0]= 0.0f;
		cmin_max_invert[1]= 0.0f;
		cmin_max_invert[2]= 0.0f;
		invert_scale= 0.0f;

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);

		switch (global_window_parameters.screen_flash.type)
		{
		case _render_screen_flash_type_lighten:
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			constant_color= positive_adjusted_color;
			color_scale= 1.0f;
			break;
		case _render_screen_flash_type_darken:
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_REVSUBTRACT);
			constant_color= positive_adjusted_color;
			color_scale= 1.0f;
			break;
		case _render_screen_flash_type_max:
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_INVDESTCOLOR);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_BLENDFACTOR);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_MAX);
			rasterizer_submit_renderstate(D3DRS_BLENDFACTOR, positive_blend_color);
			constant_color= positive_adjusted_color;
			cmin_max_invert[0]= 1.0f;
			cmin_max_invert[1]= -1.0f;
			break;
		case _render_screen_flash_type_min:
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_INVDESTCOLOR);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_BLENDFACTOR);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_MIN);
			rasterizer_submit_renderstate(D3DRS_BLENDFACTOR, positive_blend_color);
			constant_color= positive_adjusted_color;
			cmin_max_invert[0]= 1.0f;
			cmin_max_invert[1]= 1.0f;
			break;
		case _render_screen_flash_type_invert:
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_INVDESTCOLOR);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_BLENDFACTOR);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			rasterizer_submit_renderstate(D3DRS_BLENDFACTOR, positive_blend_color);
			constant_color= positive_adjusted_color;
			cmin_max_invert[0]= 1.0f;
			cmin_max_invert[1]= 1.0f;
			cmin_max_invert[2]= 1.0f;
			break;
		case _render_screen_flash_type_tint:
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_BLENDFACTOR);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			rasterizer_submit_renderstate(D3DRS_BLENDFACTOR, negative_blend_color);
			constant_color= negative_adjusted_color;
			invert_scale= 1.0f;
			break;
		default:
			match_vassert(THIS_FILE, 405, false, "### ERROR unsupported screen flash type");
			match_unreachable(THIS_FILE, 406);
			break;
		}

		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
		rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
		rasterizer_submit_global_vertex_shader(20);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen_transformed);
		rasterizer_submit_stream_and_declaration_flush();

		{
			real psconstants[4][4];
			short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real vsh_constants__screenproj[5][4];
			bool success;
			s_screen_flash_vertex vertices[4];
			real z;
			real w;

			vsh_constants__screenproj[0][0]= 2.0f / viewport_width;
			vsh_constants__screenproj[0][1]= 0.0f;
			vsh_constants__screenproj[0][2]= 0.0f;
			vsh_constants__screenproj[0][3]= -1.0f - 1.0f / viewport_width;
			vsh_constants__screenproj[1][0]= 0.0f;
			vsh_constants__screenproj[1][1]= -2.0f / viewport_height;
			vsh_constants__screenproj[1][2]= 0.0f;
			vsh_constants__screenproj[1][3]= 1.0f + 1.0f / viewport_height;
			vsh_constants__screenproj[2][0]= 0.0f;
			vsh_constants__screenproj[2][1]= 0.0f;
			vsh_constants__screenproj[2][2]= 0.0f;
			vsh_constants__screenproj[2][3]= 0.5f;
			vsh_constants__screenproj[3][0]= 0.0f;
			vsh_constants__screenproj[3][1]= 0.0f;
			vsh_constants__screenproj[3][2]= 0.0f;
			vsh_constants__screenproj[3][3]= 1.0f;
			vsh_constants__screenproj[4][0]= 0.0f;
			vsh_constants__screenproj[4][1]= 0.0f;
			vsh_constants__screenproj[4][2]= 0.0f;
			vsh_constants__screenproj[4][3]= 1.0f;
			rasterizer_submit_vertex_shader_constants(177, vsh_constants__screenproj, 5, true);

			csmemset(psconstants, 0, sizeof(psconstants));
			psconstants[0][0]= constant_color.red;
			psconstants[0][1]= constant_color.green;
			psconstants[0][2]= constant_color.blue;
			psconstants[0][3]= constant_color.alpha;
			psconstants[1][0]= color_scale;
			psconstants[2][0]= cmin_max_invert[0];
			psconstants[2][1]= cmin_max_invert[1];
			psconstants[2][2]= cmin_max_invert[2];
			psconstants[3][0]= invert_scale;

			success= true;
			vertices[0].color= vertices[1].color= vertices[2].color= vertices[3].color= 0xFFFFFFFF;
			z= 0.0f;
			w= 1.0f;
			vertices[0].position.x= 0.0f;
			vertices[0].position.y= 0.0f;
			vertices[1].position.x= (real)rasterizer_globals.width;
			vertices[1].position.y= 0.0f;
			vertices[2].position.x= (real)rasterizer_globals.width;
			vertices[2].position.y= (real)rasterizer_globals.height;
			vertices[3].position.x= 0.0f;
			vertices[3].position.y= (real)rasterizer_globals.height;
			vertices[0].position.z= vertices[1].position.z= vertices[2].position.z= vertices[3].position.z= z;
			vertices[0].w= vertices[1].w= vertices[2].w= vertices[3].w= w;

			rasterizer_submit_pixel_shader_constants(0, psconstants, 4, true);
			RASTERIZER_DX9_CALL(global_d3d_device->SetPixelShader(local_pixel_shaders[_shader_flash]));
			rasterizer_submit_primitive_up(D3DPT_TRIANGLEFAN, 2, vertices, sizeof(vertices[0]));
		}
	}
}
