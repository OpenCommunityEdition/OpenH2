/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "game/game_globals.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/rasterizer_widgets.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_widgets.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_widgets.cpp"

enum
{
	_rasterizer_vertex_register_texcoord = 3,
	k_maximum_occlusion_test_spin_count = 0x1000000
};

/* ---------- macros */

#define D3DCALL(success, call, line) \
	{ \
		HRESULT result; \
		DEBUG_XBOX_MEMORY_CONSUMER(#call, line); \
		result= (call); \
		xbox_memory_consumer_end(); \
		(success)= (success) && SUCCEEDED(result); \
		if (!(success)) \
		{ \
			rasterizer_error(result, #call); \
		} \
	}

/* ---------- structures */

typedef void (*widget_render_proc)(long object_index, long widget_index);

struct s_widget_node_data
{
	long object_index;
	long widget_index;
	widget_render_proc render_proc;
};

/* ---------- prototypes */

static bool rasterizer_widget_project_billboard(real_point3d const *point, real radius, real_point3d *projected_center, real_vector2d *projected_axes);
static void widget_node_draw(byte *data);

/* ---------- code */

void rasterizer_widget_submit(long object_index, long widget_index, real_point3d const *centroid, widget_render_proc render_proc)
{
	static bool warned= false;

	if (render_proc)
	{
		s_rasterizer_transparent_node *node= rasterizer_transparent_geometry_new_node();

		match_assert(THIS_FILE, 38, centroid);

		if (node)
		{
			s_widget_node_data *node_data= (s_widget_node_data *)node->render_func_data;
			real_vector3d forward;

			match_assert(THIS_FILE, 45, sizeof(s_widget_node_data)<=k_rasterizer_transparent_node_data_size);

			vector_from_points3d(&global_window_parameters.camera.position, centroid, &forward);
			node->sort_layer= 0;
			node->z_sort= -dot_product3d(&global_window_parameters.camera.forward, &forward);
			node->render_func= widget_node_draw;
			node->centroid= *centroid;

			node_data->object_index= object_index;
			node_data->widget_index= widget_index;
			node_data->render_proc= render_proc;
		}
		else if (!warned)
		{
			error(_error_silent, "### ERROR too many transparent geometry groups");
			warned= true;
		}
	}
}

void rasterizer_widget_begin(short type, word flags)
{
	bool success= true;

	match_assert(THIS_FILE, 82, global_d3d_device);

	switch (type)
	{
	case _rasterizer_widget_type_sprite:
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, TEST_FLAG(flags, _rasterizer_widget_zbuffer_bit) ? D3DZB_USEW : D3DZB_FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TEST_FLAG(flags, _rasterizer_widget_zbuffer_write_bit) ? TRUE : FALSE);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_widget_set_tint_factor(1.0f);
		rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_lens_flare);

		{
			short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4]=
			{
				{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width },
				{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f / viewport_height + 1.0f },
				{ 0.0f, 0.0f, 1.0f, 0.0f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ 0.0f, 0.0f, 0.0f, 1.0f }
			};

			D3DCALL(success, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT), 122);
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(3, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_V0, PS_REGISTER_T0, PS_REGISTER_V0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V1 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_V1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_V1, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_V0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);
		break;
	case _rasterizer_widget_type_occlusion_test:
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, rasterizer_debug_options.lens_flares_occlusion_debug ? D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE : 0);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, rasterizer_debug_options.lens_flares_occlusion_debug);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, rasterizer_debug_options.zbias);
		rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_lens_flare);

		{
			short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4]=
			{
				{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width },
				{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f / viewport_height + 1.0f },
				{ 0.0f, 0.0f, 1.0f, 0.0f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ 0.0f, 0.0f, 0.0f, 1.0f }
			};

			D3DCALL(success, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT), 176);
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE);
		rasterizer_set_pixel_shader(&pixel_shader);
		break;
	default:
		match_vassert(THIS_FILE, 190, false, "### ERROR unsupported widget type");
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_begin failed");
	}
}

bool rasterizer_widget_set_texture(short stage, long bitmap_group_index, short bitmap_index)
{
	bool success= true;
	bool missing;

	match_assert(THIS_FILE, 209, global_d3d_device);

	if (bitmap_group_index != NONE)
	{
		missing= rasterizer_set_texture_non_blocking(stage, _bitmap_type_2d, _bitmap_usage_multiplicative, bitmap_group_index, bitmap_index);
	}
	else
	{
		missing= rasterizer_set_texture_direct_non_blocking(stage, global_rasterizer_data->glow.index, bitmap_index);
	}

	if (!missing)
	{
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_set_texture failed");
	}

	return missing;
}

void rasterizer_widget_set_tint_factor(real tint_factor)
{
	bool success= true;

	match_assert(THIS_FILE, 242, global_d3d_device);

	D3DCALL(success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, 10, tint_factor, 0.0f), 244);

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_begin failed");
	}
}

void rasterizer_widget_set_zbuffer_enable(bool zbuffer_enable)
{
	bool success= true;

	match_assert(THIS_FILE, 258, global_d3d_device);

	rasterizer_submit_renderstate(D3DRS_ZENABLE, zbuffer_enable ? D3DZB_USEW : D3DZB_FALSE);

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_set_zbuffer_read failed");
	}
}

void rasterizer_widget_draw_sprite2d(real_point2d const *point, real radius, real_vector2d const *scale, real_vector2d const *texture_size, real rotation, unsigned long color)
{
	bool success= true;

	match_assert(THIS_FILE, 280, point);
	match_assert(THIS_FILE, 281, global_d3d_device);

	if (radius > 0.0f)
	{
		real dx;
		real dy;
		real sx;
		real sy;
		short u1;
		short v1;

		if (rotation != 0.0f)
		{
			real cos_theta= cosine(rotation);
			real sin_theta= sine(rotation);

			match_assert(THIS_FILE, 293, fabs(cos_theta*cos_theta + sin_theta*sin_theta - 1.0f)<_real_epsilon);

			dx= cos_theta - sin_theta;
			dy= sin_theta + cos_theta;
		}
		else
		{
			dx= dy= 1.0f;
		}

		if (scale)
		{
			sx= scale->i;
			sy= scale->j;
		}
		else
		{
			sx= sy= 1.0f;
		}

		u1= texture_size ? (short)texture_size->i : 1;
		v1= texture_size ? (short)texture_size->j : 1;

		rasterizer_synchronize_textures();

		D3DCALL(success, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN), 317);
		D3DCALL(success, IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 9, color), 318);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0), 319);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, point->x - dx*sx, point->y - dy*sy), 320);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, u1, 0), 321);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, point->x + dy*sx, point->y - dx*sy), 322);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, u1, v1), 323);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, point->x + dx*sx, point->y + dy*sy), 324);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, v1), 325);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, point->x - dy*sx, point->y + dx*sy), 326);
		D3DCALL(success, IDirect3DDevice8_End(global_d3d_device), 327);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_draw_sprite2d failed");
	}
}

void rasterizer_widget_draw_sprite3d(real_point3d const *point, real radius, real_vector2d const *scale, real rotation, unsigned long color)
{
	bool success= true;
	real_point3d center;
	real_vector2d axes;

	match_assert(THIS_FILE, 350, point);
	match_assert(THIS_FILE, 351, global_d3d_device);

	if (radius > 0.0f && rasterizer_widget_project_billboard(point, radius, &center, &axes))
	{
		real dx;
		real dy;
		real sx;
		real sy;

		if (rotation != 0.0f)
		{
			real cos_theta= cosine((_pi / 180.0f) * rotation);
			real sin_theta= sine((_pi / 180.0f) * rotation);

			match_assert(THIS_FILE, 362, fabs(cos_theta*cos_theta + sin_theta*sin_theta - 1.0f)<_real_epsilon);

			dx= cos_theta * axes.i - sin_theta * axes.j;
			dy= sin_theta * axes.i + cos_theta * axes.j;
		}
		else
		{
			dx= axes.i;
			dy= axes.j;
		}

		if (scale)
		{
			sx= scale->i;
			sy= scale->j;
		}
		else
		{
			sx= sy= 1.0f;
		}

		rasterizer_synchronize_textures();

		D3DCALL(success, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN), 384);
		D3DCALL(success, IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 9, color), 385);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0), 386);
		D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.x - dx*sx, center.y - dy*sy, center.z, 1.0f), 387);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0), 388);
		D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.x + dy*sx, center.y - dx*sy, center.z, 1.0f), 389);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1), 390);
		D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.x + dx*sx, center.y + dy*sy, center.z, 1.0f), 391);
		D3DCALL(success, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1), 392);
		D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.x - dy*sx, center.y + dx*sy, center.z, 1.0f), 393);
		D3DCALL(success, IDirect3DDevice8_End(global_d3d_device), 394);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_draw_sprite3d failed");
	}
}

void rasterizer_widget_end(void)
{
}

long rasterizer_widget_submit_occlusion_test(real_point3d const *point, real radius, long index)
{
	bool success= true;
	long occlusion_pixels= 0;
	real_point3d center;
	real_vector2d axes;

	if (rasterizer_debug_options.lens_flares_occlusion)
	{
		if (rasterizer_widget_project_billboard(point, radius, &center, &axes))
		{
			rectangle2d bounds;

			axes.i= MAX(1.0f, axes.i);
			axes.j= MAX(1.0f, axes.j);
			bounds.x0= (short)real_to_long_floor(PIN(center.x - axes.i, -SHORT_MAX, SHORT_MAX));
			bounds.y0= (short)real_to_long_floor(PIN(center.y - axes.j, -SHORT_MAX, SHORT_MAX));
			bounds.x1= (short)real_to_long_floor(PIN(center.x + axes.i, -SHORT_MAX, SHORT_MAX));
			bounds.y1= (short)real_to_long_floor(PIN(center.y + axes.j, -SHORT_MAX, SHORT_MAX));
			occlusion_pixels= MAX(0, (bounds.x1 - bounds.x0) * (bounds.y1 - bounds.y0));

			if (occlusion_pixels > 0)
			{
				rasterizer_synchronize_textures();

				D3DCALL(success, IDirect3DDevice8_BeginVisibilityTest(global_d3d_device), 445);
				D3DCALL(success, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN), 446);
				D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, (real)bounds.x0, (real)bounds.y0, center.z, 1.0f), 447);
				D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, (real)bounds.x1, (real)bounds.y0, center.z, 1.0f), 448);
				D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, (real)bounds.x1, (real)bounds.y1, center.z, 1.0f), 449);
				D3DCALL(success, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, (real)bounds.x0, (real)bounds.y1, center.z, 1.0f), 450);
				D3DCALL(success, IDirect3DDevice8_End(global_d3d_device), 451);
				D3DCALL(success, IDirect3DDevice8_EndVisibilityTest(global_d3d_device, index), 452);
			}
		}
		else
		{
			occlusion_pixels= 0;
		}
	}
	else
	{
		occlusion_pixels= 1;
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_submit_occlusion_test failed");
	}

	return occlusion_pixels;
}

long rasterizer_widget_get_occlusion_test_result(long index)
{
	bool success= true;
	UINT occlusion_test_result= NONE;

	if (rasterizer_debug_options.lens_flares_occlusion)
	{
		ULONGLONG timestamp;
		HRESULT hr= IDirect3DDevice8_GetVisibilityTestResult(global_d3d_device, index, &occlusion_test_result, &timestamp);

		if (hr == D3DERR_TESTINCOMPLETE)
		{
			long spin_count= 0;

			rasterizer_profile_stall_spin_begin(_rasterizer_profile_stall_occlusion_test);
			while (hr == D3DERR_TESTINCOMPLETE)
			{
				hr= IDirect3DDevice8_GetVisibilityTestResult(global_d3d_device, index, &occlusion_test_result, &timestamp);
				spin_count++;
				if (spin_count > k_maximum_occlusion_test_spin_count)
				{
					error(_error_silent, "### WARNING widget occlusion failed - filthy hobbitses!");
					occlusion_test_result= 0;
					timestamp= 0;
					break;
				}
			}
			rasterizer_profile_stall_spin_end();
		}

		D3DCALL(success, hr, 512);

		match_assert(THIS_FILE, 514, (occlusion_test_result&0x80000000)==0);
	}
	else
	{
		occlusion_test_result= 1;
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_get_occlusion_test_result failed");
	}

	return occlusion_test_result;
}

static bool rasterizer_widget_project_billboard(real_point3d const *point, real radius, real_point3d *projected_center, real_vector2d *projected_axes)
{
	bool result= false;

	if (radius > 0.0f)
	{
		real dx;
		real z;
		real x;
		real y;
		real dy;
		real w;
		short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;

		{
			real_point3d p_view;

			matrix4x3_transform_point(&global_window_parameters.projection.world_to_view, point, &p_view);
			x= global_window_parameters.projection.projection_matrix[0][0] * p_view.x + global_window_parameters.projection.projection_matrix[1][0] * p_view.y + global_window_parameters.projection.projection_matrix[2][0] * p_view.z + global_window_parameters.projection.projection_matrix[3][0];
			y= global_window_parameters.projection.projection_matrix[0][1] * p_view.x + global_window_parameters.projection.projection_matrix[1][1] * p_view.y + global_window_parameters.projection.projection_matrix[2][1] * p_view.z + global_window_parameters.projection.projection_matrix[3][1];
			z= global_window_parameters.projection.projection_matrix[0][2] * p_view.x + global_window_parameters.projection.projection_matrix[1][2] * p_view.y + global_window_parameters.projection.projection_matrix[2][2] * p_view.z + global_window_parameters.projection.projection_matrix[3][2];
			w= global_window_parameters.projection.projection_matrix[0][3] * p_view.x + global_window_parameters.projection.projection_matrix[1][3] * p_view.y + global_window_parameters.projection.projection_matrix[2][3] * p_view.z + global_window_parameters.projection.projection_matrix[3][3];

			dx= global_window_parameters.projection.projection_matrix[0][0] * radius;
			dy= global_window_parameters.projection.projection_matrix[1][1] * radius;
		}

		if (z > 0.0f)
		{
			real one_over_w= 1.0f / w;

			projected_center->x= ((x * one_over_w + 1.0f) * viewport_width - 1.0f) * 0.5f;
			projected_center->y= ((1.0f - y * one_over_w) * viewport_height - 1.0f) * 0.5f;
			projected_center->z= MIN(1.0f, z * one_over_w);
			projected_axes->i= 0.5f * dx * one_over_w * viewport_width;
			projected_axes->j= 0.5f * dy * one_over_w * viewport_height;
			result= true;
		}
	}

	return result;
}

static void widget_node_draw(byte *data)
{
	s_widget_node_data *node_data= (s_widget_node_data *)data;

	node_data->render_proc(node_data->object_index, node_data->widget_index);
}
