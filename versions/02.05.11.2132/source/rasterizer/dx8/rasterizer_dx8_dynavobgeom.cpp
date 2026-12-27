/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/dx8/rasterizer_dx8_errors.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_dynavobgeom.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "shaders/old_shader_definitions.h"
#include "shaders/shader_definitions.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\dx8\\rasterizer_dx8_dynavobgeom.cpp"

enum
{
	_rasterizer_geometry_viewspace_bit = 5,
	_rasterizer_geometry_sprite_bit
};

/* how a sprite is turned */
enum
{
	_sprite_orientation_camera_facing = 0,
	_sprite_orientation_direction_facing,
	_sprite_orientation_axis_aligned
};

/* ---------- structures */

struct s_legacy_dynamic_geometry_data
{
	shader const *shader;
	bitmap_data const *primary_map;
	render_animation const *animation;
	long dynamic_vertex_buffer_index;
	long vertex_count;
	unsigned long geometry_flags;
	long sprite_orientation;
};

struct s_unlit_geometry_data
{
	bitmap_data const *primary_map;
	long dynamic_vertex_buffer_index;
	long vertex_count;
	unsigned long geometry_flags;
};

/* ---------- prototypes */

static void legacy_dynamic_geometry_draw(byte *render_func_data);
static void mat_is_a_dirty_fuck_draw(byte *render_func_data);

/* ---------- public code */

void rasterizer_dynamic_unlit_geometry_draw_stopgate(shader const *shader, bitmap_data const *primary_map, render_animation const *animation, long dynamic_vertex_buffer_index, long vertex_count, real_point3d const *centroid, unsigned long geometry_flags, short sprite_orientation)
{
	s_rasterizer_transparent_node *node = rasterizer_transparent_geometry_new_node();

	if (node)
	{
		real_vector3d forward;
		s_legacy_dynamic_geometry_data *data = (s_legacy_dynamic_geometry_data *)node->render_func_data;

		match_assert(THIS_FILE, 54, centroid);

		vector_from_points3d(&global_window_parameters.camera.position, centroid, &forward);

		data->shader = shader;
		data->primary_map = primary_map;
		data->animation = animation;
		data->dynamic_vertex_buffer_index = dynamic_vertex_buffer_index;
		data->geometry_flags = geometry_flags;
		data->vertex_count = vertex_count;
		data->sprite_orientation = sprite_orientation;

		node->sort_layer = 0;
		node->sort_order = 0;
		node->render_func = legacy_dynamic_geometry_draw;
		node->z_sort = -dot_product3d(&global_window_parameters.camera.forward, &forward);

		if (shader->base.type == _shader_type_effect)
		{
			shader_effect const *effect = (shader_effect const *)shader_get_and_verify_type(shader, _shader_type_effect);

			if (TEST_FLAG(effect->effect.flags, _shader_effect_sort_bias_bit))
			{
				node->z_sort += 0.25f;
			}
		}

		node->centroid = *centroid;
	}
}

void rasterizer_dynamic_unlit_geometry_draw_in_the_worst_possible_way(bitmap_data const *primary_map, long dynamic_vertex_buffer_index, long vertex_count, real_point3d const *centroid, unsigned long geometry_flags)
{
	s_rasterizer_transparent_node *node = rasterizer_transparent_geometry_new_node();

	if (node)
	{
		real_vector3d forward;
		s_unlit_geometry_data *data = (s_unlit_geometry_data *)node->render_func_data;

		match_assert(THIS_FILE, 104, centroid);

		vector_from_points3d(&global_window_parameters.camera.position, centroid, &forward);

		data->primary_map = primary_map;
		data->dynamic_vertex_buffer_index = dynamic_vertex_buffer_index;
		data->vertex_count = vertex_count;
		data->geometry_flags = geometry_flags;

		node->sort_layer = 0;
		node->sort_order = 0;
		node->render_func = mat_is_a_dirty_fuck_draw;
		node->z_sort = -dot_product3d(&global_window_parameters.camera.forward, &forward);
		node->centroid = *centroid;
	}
}

void rasterizer_psuedo_dynamic_screen_quad_draw(rasterizer_dynamic_screen_geometry_parameters const *parameters, dynamic_screen_vertex *vertices)
{
	bool success = true;

	match_assert(THIS_FILE, 131, global_d3d_device);

	if (rasterizer_debug_options.draw_dynamic_screen_geometry && global_window_parameters.rasterizer_target == _rasterizer_target_render_primary)
	{
		rasterizer_set_texture_bitmap_data(0, parameters->map[0], 0.0f);

		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTexture(global_d3d_device, 1, NULL));

		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR));

		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, true));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, false));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_FALSE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0));

		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLOROP, D3DTOP_MODULATE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAOP, D3DTOP_MODULATE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLOROP, D3DTOP_DISABLE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE));

		rasterizer_set_framebuffer_blend_function(parameters->framebuffer_blend_function);

		{
			short viewport_width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short viewport_height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real texture_scale_u = 1.0f;
			real texture_scale_v = 1.0f;

			if (TEST_FLAG(parameters->map[0]->flags, _bitmap_linear_bit))
			{
				texture_scale_u = 1.0f / parameters->map[0]->width;
				texture_scale_v = 1.0f / parameters->map[0]->height;
			}

			{
				real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4] =
				{
					{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width },
					{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f + 1.0f / viewport_height },
					{ 0.0f, 0.0f, 0.0f, 0.5f },
					{ 0.0f, 0.0f, 0.0f, 1.0f },
					{ texture_scale_u * parameters->map_texture_scale[0].i, texture_scale_v * parameters->map_texture_scale[0].j, 0.0f, 1.0f }
				};

				RASTERIZER_DX8_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT));
			}
		}

		if (success)
		{
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW));

			rasterizer_set_vertex_shader(_vertex_shader_screen);

			RASTERIZER_DX8_CALL(IDirect3DDevice8_DrawPrimitiveUP(global_d3d_device, D3DPT_TRIANGLEFAN, 2, vertices, sizeof(struct dynamic_screen_vertex)));
		}

		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_dynamic_screen_geometry_draw failed");
		}
	}
}

/* ---------- private code */

static void legacy_dynamic_geometry_draw(byte *render_func_data)
{
	bool success = true;
	s_legacy_dynamic_geometry_data const *data = (s_legacy_dynamic_geometry_data const *)render_func_data;
	shader_effect const *effect;

	match_assert(THIS_FILE, 221, data);

	effect = (shader_effect const *)shader_get_and_verify_type(data->shader, _shader_type_effect);

	rasterizer_set_texture_bitmap_data(0, data->primary_map, 0.0f);
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));

	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, true);
	rasterizer_set_framebuffer_blend_function(effect->effect.framebuffer_blend_function);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, false);

	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLOROP, D3DTOP_MODULATE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

	if (TEST_FLAG(data->geometry_flags, _rasterizer_geometry_sprite_bit))
	{
		switch (data->sprite_orientation)
		{
		case _sprite_orientation_camera_facing:
			rasterizer_set_vertex_shader(_vertex_shader_particle_camera_facing);
			break;
		case _sprite_orientation_direction_facing:
			rasterizer_set_vertex_shader(_vertex_shader_particle_direction_facing);
			break;
		case _sprite_orientation_axis_aligned:
			rasterizer_set_vertex_shader(_vertex_shader_particle_axis_aligned);
			break;
		default:
			match_unreachable(THIS_FILE, 262);
		}
	}
	else
	{
		rasterizer_set_vertex_shader(_vertex_shader_effect);
	}

	{
		real vsh_constants__inverse[VSH_CONSTANTS__INVERSE_COUNT][4] =
		{
			{ 1.0f, 0.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f, 0.0f },
			{ 0.0f, 0.0f, 1.0f, 0.0f }
		};

		if (TEST_FLAG(data->geometry_flags, _rasterizer_geometry_viewspace_bit))
		{
			vsh_constants__inverse[0][0] = global_window_parameters.projection.view_to_world.forward.i;
			vsh_constants__inverse[0][1] = global_window_parameters.projection.view_to_world.left.i;
			vsh_constants__inverse[0][2] = global_window_parameters.projection.view_to_world.up.i;
			vsh_constants__inverse[0][3] = global_window_parameters.camera.position.x;
			vsh_constants__inverse[1][0] = global_window_parameters.projection.view_to_world.forward.j;
			vsh_constants__inverse[1][1] = global_window_parameters.projection.view_to_world.left.j;
			vsh_constants__inverse[1][2] = global_window_parameters.projection.view_to_world.up.j;
			vsh_constants__inverse[1][3] = global_window_parameters.camera.position.y;
			vsh_constants__inverse[2][0] = global_window_parameters.projection.view_to_world.forward.k;
			vsh_constants__inverse[2][1] = global_window_parameters.projection.view_to_world.left.k;
			vsh_constants__inverse[2][2] = global_window_parameters.projection.view_to_world.up.k;
			vsh_constants__inverse[2][3] = global_window_parameters.camera.position.z;
		}

		IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__INVERSE_OFFSET, vsh_constants__inverse, VSH_CONSTANTS__INVERSE_COUNT);
	}

	{
		real billboarded_constants[20][4] =
		{
			{ 26.0f, 15.0f, 0.0f, 1.0f / _full_circle },
			{ sin(0.0f * _full_circle / 15.0f), cos(0.0f * _full_circle / 15.0f), 0.0f, 0.0f },
			{ sin(1.0f * _full_circle / 15.0f), cos(1.0f * _full_circle / 15.0f), 0.0f, 0.0f },
			{ sin(2.0f * _full_circle / 15.0f), cos(2.0f * _full_circle / 15.0f), 0.0f, 0.0f },
			{ sin(3.0f * _full_circle / 15.0f), cos(3.0f * _full_circle / 15.0f), 0.0f, 0.0f },
			{ sin(4.0f * _full_circle / 15.0f), cos(4.0f * _full_circle / 15.0f), 0.0f, 0.0f },
			{ sin(5.0f * _full_circle / 15.0f), cos(5.0f * _full_circle / 15.0f), 0.0f, 0.0f },
			{ sin(6.0f * _full_circle / 15.0f), cos(6.0f * _full_circle / 15.0f), 0.0f, 0.0f },
			{ sin(7.0f * _full_circle / 15.0f), cos(7.0f * _full_circle / 15.0f), 0.0f, 0.0f },
			{ sin(8.0f * _full_circle / 15.0f), cos(8.0f * _full_circle / 15.0f), 0.0f, 0.0f },
			{ sin(9.0f * _full_circle / 15.0f), cos(9.0f * _full_circle / 15.0f), 0.0f, 0.0f },
			{ sin(10.0f * _full_circle / 15.0f), cos(10.0f * _full_circle / 15.0f), 0.0f, 0.0f },
			{ sin(11.0f * _full_circle / 15.0f), cos(11.0f * _full_circle / 15.0f), 0.0f, 0.0f },
			{ sin(12.0f * _full_circle / 15.0f), cos(12.0f * _full_circle / 15.0f), 0.0f, 0.0f },
			{ sin(13.0f * _full_circle / 15.0f), cos(13.0f * _full_circle / 15.0f), 0.0f, 0.0f },
			{ sin(14.0f * _full_circle / 15.0f), cos(14.0f * _full_circle / 15.0f), 0.0f, 0.0f },
			{ sin(15.0f * _full_circle / 15.0f), cos(15.0f * _full_circle / 15.0f), 0.0f, 0.0f },
			{ global_window_parameters.projection.view_to_world.forward.i, global_window_parameters.projection.view_to_world.left.i, global_window_parameters.projection.view_to_world.up.i, 0.0f },
			{ global_window_parameters.projection.view_to_world.forward.j, global_window_parameters.projection.view_to_world.left.j, global_window_parameters.projection.view_to_world.up.j, 0.0f },
			{ global_window_parameters.projection.view_to_world.forward.k, global_window_parameters.projection.view_to_world.left.k, global_window_parameters.projection.view_to_world.up.k, 0.0f }
		};

		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, 25, billboarded_constants, 20));
	}

	rasterizer_dynamic_geometry_draw_subset(data->dynamic_vertex_buffer_index, 0, data->vertex_count);
}

static void mat_is_a_dirty_fuck_draw(byte *render_func_data)
{
	bool success = true;
	s_unlit_geometry_data const *data = (s_unlit_geometry_data const *)render_func_data;

	match_assert(THIS_FILE, 353, global_d3d_device);

	if ((data->geometry_flags & ~3) == ~3)
	{
		match_assert(THIS_FILE, 357, data->primary_map && data->primary_map->base_address);

		rasterizer_set_texture_bitmap_data(0, data->primary_map, 0.0f);
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));

		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_LIGHTING, FALSE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, true));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, false));
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, false);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE);
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, (data->geometry_flags & 1) ? D3DCMP_LESSEQUAL : D3DCMP_ALWAYS));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0));

		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLOROP, D3DTOP_MODULATE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLOROP, D3DTOP_DISABLE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE));

		rasterizer_set_vertex_shader(_vertex_shader_particle_drawprim);

		if (data->dynamic_vertex_buffer_index != NONE)
		{
			rasterizer_dynamic_geometry_draw_subset(data->dynamic_vertex_buffer_index, 0, data->vertex_count);
		}

		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_dynamic_unlit_geometry_draw failed");
		}
	}
}
