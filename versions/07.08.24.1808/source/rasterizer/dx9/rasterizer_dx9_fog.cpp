/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_fullscreen_passes.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_fog.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_fog.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "scenario/fog_definitions.h"
#include "scenario/scenario_fog.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_fog.cpp"

enum
{
	VSH_CONSTANTS__FOG_START_INDEX = 12,
	VSH_CONSTANTS__FOG_COUNT = 6
};

/* The registers of rasterizer_fullscreen_quad_draw after the first texture; the color comes after the last of them. */
enum
{
	_fog_quad_texture1_register = _fullscreen_quad_texture0_register + 1,
	_fog_quad_texture2_register,
	_fog_quad_texture3_register
};

enum
{
	k_patchy_fog_layer_count = 4,
	k_patchy_fog_window_count = 5,
	k_patchy_fog_texture_camera_window_index = k_patchy_fog_window_count - 1
};

/* ---------- structures */

struct s_patchy_fog_wind
{
	real_vector2d direction;
	real_vector2d target_direction;
	real speed;
	real target_speed;
	real change_time;
	real change_period;
};

struct s_patchy_fog_window_data
{
	bool initialized;
	real_matrix4x3 previous_camera;
	long base_layer_index;
	real rotation;
	real base_z;
	real time;
	real_vector2d offsets[k_patchy_fog_layer_count];
	s_patchy_fog_wind wind;
};

struct s_patchy_fog_layer
{
	long frame_index;
	real animation_time;
	real_vector4d color;
	real_vector4d texture_transform_x;
	real_vector4d texture_transform_y;
};

struct s_patchy_fog_globals
{
	long player_window_index;
	s_patchy_fog_window_data data[k_patchy_fog_window_count];
	s_patchy_fog_layer layers[k_patchy_fog_layer_count];
	long rasterizer_target;
	real position_scale;
	real vertical_scale;
	real opacity_scale;
	bool separate_layers;
};

/* Surely real_rgba_constant of rasterizer_dx9.h with a second constructor, which only this file uses. */
struct s_pixel_shader_color
{
	s_pixel_shader_color(real red, real green, real blue, real alpha)
	{
		this->alpha= alpha;
		this->color.red= red;
		this->color.green= green;
		this->color.blue= blue;
	}

	real_rgb_color color;
	real alpha;
};

/* ---------- prototypes */

static bool rasterizer_fog_apply_setup(void *data);
static bool rasterizer_fog_apply_sky_only_setup(void *data);
static bool rasterizer_fog_apply_sky_only_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static bool rasterizer_fog_apply_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static bool rasterizer_patchy_fog_composite_setup(void *data);
static bool rasterizer_patchy_fog_composite_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static bool rasterizer_patchy_fog_apply_setup(void *data);
static bool rasterizer_patchy_fog_apply_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static bool rasterizer_patchy_fog_apply_from_stencil_setup(void *data);
static bool rasterizer_patchy_fog_apply_from_stencil_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static void rasterizer_patchy_fog_begin(void);
static void rasterizer_patchy_fog_wind_update(long patchy_fog_definition_index, real time, real_vector3d *wind_vector);

/* ---------- globals */

static s_patchy_fog_globals patchy_fog_globals;
static bool patchy_fog_composite;
static bool patchy_fog_from_stencil;

/* ---------- code */

void rasterizer_fog_scene_begin(s_render_fog const *fog, real_point3d const *camera_position, real_vector3d const *camera_forward)
{
	bool success= true;
	real camera_distance= dot_product3d((real_vector3d const *)camera_position, camera_forward);
	real atmospheric_range_inverse= 1.0f / MAX(0.0001f, fog->atmospheric_max_distance - fog->atmospheric_min_distance);
	real secondary_range_inverse= 1.0f / MAX(0.0001f, fog->secondary_max_distance - fog->secondary_min_distance);
	real planar_max_distance_inverse= 1.0f / MAX(0.0001f, fog->planar_max_distance);
	real planar_depth_inverse= 1.0f / MAX(0.0001f, fog->planar_max_depth);
	real fog_data[VSH_CONSTANTS__FOG_COUNT][4]=
	{
		{
			atmospheric_range_inverse * camera_forward->i,
			atmospheric_range_inverse * camera_forward->j,
			atmospheric_range_inverse * camera_forward->k,
			-atmospheric_range_inverse * (camera_distance + fog->atmospheric_min_distance)
		},
		{
			-planar_depth_inverse * fog->fog_plane.n.i,
			-planar_depth_inverse * fog->fog_plane.n.j,
			-planar_depth_inverse * fog->fog_plane.n.k,
			planar_depth_inverse * fog->fog_plane.d
		},
		{
			planar_max_distance_inverse * camera_forward->i,
			planar_max_distance_inverse * camera_forward->j,
			planar_max_distance_inverse * camera_forward->k,
			-planar_max_distance_inverse * (camera_distance + fog->planar_min_distance)
		},
		{
			PIN(-fog->planar_eye_distance_to_plane * planar_depth_inverse, 0.0f, 1.0f),
			0.0f,
			fog->atmospheric_max_density,
			fog->planar_max_density
		},
		{
			secondary_range_inverse * camera_forward->i,
			secondary_range_inverse * camera_forward->j,
			secondary_range_inverse * camera_forward->k,
			-secondary_range_inverse * (camera_distance + fog->secondary_min_distance)
		},
		{
			fog->atmospheric_secondary_max_density,
			0.0f,
			0.0f,
			0.0f
		}
	};

	rasterizer_submit_vertex_shader_constants(VSH_CONSTANTS__FOG_START_INDEX, fog_data, VSH_CONSTANTS__FOG_COUNT, true);

	rasterizer_submit_renderstate(D3DRS_FOGCOLOR, real_rgb_color_to_pixel32(&fog->atmospheric_color));
	rasterizer_patchy_fog_begin();
}

void rasterizer_planar_fog_setup(bool enabled)
{
	bool success= true;
	real inverse_planar_max_depth= 1.0f / MAX(0.0001f, render.fog.planar_max_depth);
	real fog_data[4]=
	{
		PIN(-render.fog.planar_eye_distance_to_plane * inverse_planar_max_depth, 0.0f, 1.0f),
		0.0f,
		render.fog.atmospheric_max_density,
		enabled ? render.fog.planar_max_density : 0.0f
	};

	rasterizer_submit_vertex_shader_constants(VSH_CONSTANTS__FOG_START_INDEX+3, fog_data, 1, true);
}

void rasterizer_fog_draw_fullscreen_atmospheric_fog(void)
{
	if (global_rasterizer_state.rendering_active_camo)
	{
		return;
	}

	rasterizer_profile_begin(_rasterizer_profile_atmospheric_fog);
	rasterizer_profile_insert_section_begin("atmospheric fog", NULL);

	if (global_window_parameters.fog.mode == _render_fog_mode_atmospheric ||
		global_window_parameters.fog.mode == _render_fog_mode_planar_immersed ||
		global_window_parameters.fog.mode == _render_fog_mode_planar_immersed_secondary ||
		global_window_parameters.fog.planar_separate_mode)
	{
		rasterizer_fullscreen_quad_draw(NULL, rasterizer_fog_apply_setup, rasterizer_fog_apply_get_register, NULL, NULL, 4, true);
	}
	else if (global_window_parameters.fog.mode == _render_fog_mode_sky_only ||
		global_window_parameters.fog.mode == _render_fog_mode_planar ||
		false)
	{
		rasterizer_fullscreen_quad_draw(NULL, rasterizer_fog_apply_sky_only_setup, rasterizer_fog_apply_sky_only_get_register, NULL, NULL, 0, true);
	}

	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_atmospheric_fog);
}

void rasterizer_fog_draw_fullscreen_patchy_fog(bool composite, bool from_stencil)
{
	rasterizer_profile_begin(_rasterizer_profile_patchy_fog);
	rasterizer_profile_insert_section_begin("patchy fog", NULL);

	if (global_window_parameters.fog.patchy_fog_definition_index != NONE &&
		global_window_parameters.fog.patchy_fog_definition_index != 0 &&
		global_window_parameters.fog.patchy_max_density > 0.0f)
	{
		patchy_fog_composite= composite;
		patchy_fog_from_stencil= from_stencil;

		if (composite)
		{
			rasterizer_fullscreen_quad_draw(NULL, rasterizer_patchy_fog_composite_setup, rasterizer_patchy_fog_composite_get_register, NULL, NULL, 4, true);
			rasterizer_fullscreen_quad_draw(NULL, rasterizer_patchy_fog_apply_setup, rasterizer_patchy_fog_apply_get_register, NULL, NULL, 3, true);
		}
		else if (from_stencil)
		{
			rasterizer_fullscreen_quad_draw(NULL, rasterizer_patchy_fog_apply_from_stencil_setup, rasterizer_patchy_fog_apply_from_stencil_get_register, NULL, NULL, 1, true);
		}
	}

	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_patchy_fog);
}

static bool rasterizer_fog_apply_setup(void *data)
{
	s_render_fog const *fog= &global_window_parameters.fog;

	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);

	rasterizer_set_target_as_texture(0, _rasterizer_target_z, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
	rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);

	rasterizer_set_texture_direct(2, global_rasterizer_data->gradients.index, 0, 0.0f);
	rasterizer_submit_sampler_state(2, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(2, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(2, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(2, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(2, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(2, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_sampler_state(2, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(2, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(2, D3DSAMP_MAXMIPLEVEL, 0);

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_BLENDFACTOR);
	rasterizer_submit_renderstate(D3DRS_BLENDFACTOR, 0x00ffffff);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	if (!g_rasterizer_stencil_in_use)
	{
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	}
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_SLOPESCALEDEPTHBIAS, 0);

	s_pixel_shader_color color_constants[3]=
	{
		s_pixel_shader_color(
			PIN(fog->atmospheric_max_density * fog->atmospheric_color.red, 0.0f, 1.0f),
			PIN(fog->atmospheric_max_density * fog->atmospheric_color.green, 0.0f, 1.0f),
			PIN(fog->atmospheric_max_density * fog->atmospheric_color.blue, 0.0f, 1.0f),
			PIN(fog->atmospheric_max_density, 0.0f, 1.0f)),
		s_pixel_shader_color(
			PIN(fog->atmospheric_secondary_max_density * fog->secondary_color.red, 0.0f, 1.0f),
			PIN(fog->atmospheric_secondary_max_density * fog->secondary_color.green, 0.0f, 1.0f),
			PIN(fog->atmospheric_secondary_max_density * fog->secondary_color.blue, 0.0f, 1.0f),
			PIN(fog->atmospheric_secondary_max_density, 0.0f, 1.0f)),
		s_pixel_shader_color(
			PIN(fog->sky_fog_color_adjusted.red, 0.0f, 1.0f),
			PIN(fog->sky_fog_color_adjusted.green, 0.0f, 1.0f),
			PIN(fog->sky_fog_color_adjusted.blue, 0.0f, 1.0f),
			PIN(fog->sky_fog_alpha, 0.0f, 1.0f))
	};

	rasterizer_submit_pixel_shader_constants(0, color_constants, NUMBEROF(color_constants), true);
	rasterizer_fog_set_pixel_shader(_rasterizer_dx9_fog_shader_atmospheric);
	rasterizer_submit_stream_and_declaration_flush();

	return true;
}

static bool rasterizer_fog_apply_sky_only_setup(void *data)
{
	s_render_fog const *fog= &global_window_parameters.fog;

	if (fog->sky_fog_alpha > 0.0f)
	{
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);

		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_BLENDFACTOR);
		rasterizer_submit_renderstate(D3DRS_BLENDFACTOR, 0x00ffffff);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		if (!g_rasterizer_stencil_in_use)
		{
			rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		}
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);

		real_rgba_constant color_constant(global_window_parameters.fog.sky_fog_color_adjusted, global_window_parameters.fog.sky_fog_alpha);

		rasterizer_submit_pixel_shader_constants(0, &color_constant, 1, true);
		rasterizer_fog_set_pixel_shader(_rasterizer_dx9_fog_shader_sky_only);
		rasterizer_submit_stream_and_declaration_flush();

		return true;
	}

	return false;
}

static bool rasterizer_fog_apply_sky_only_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
		break;
	case _fullscreen_quad_texture0_register:
		{
			pixel32 color= NONE;

			output->i= *(real *)&color;
		}
		break;
	default:
		return false;
	}

	return true;
}

static bool rasterizer_fog_apply_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
		break;
	case _fullscreen_quad_texture0_register:
		output->i= location->x;
		output->j= location->y;
		output->k= 0.0f;
		output->l= 1.0f;
		break;
	case _fog_quad_texture1_register:
		{
			real atmospheric_scale= 1.0f / MAX(0.0001f, global_window_parameters.fog.atmospheric_max_distance - global_window_parameters.fog.atmospheric_min_distance);

			output->i= atmospheric_scale * global_window_parameters.camera.z_far;
			output->j= 0.0f;
			output->k= -atmospheric_scale * global_window_parameters.fog.atmospheric_min_distance;
			output->l= 0.0f;
		}
		break;
	case _fog_quad_texture2_register:
		{
			real secondary_scale= 1.0f / MAX(0.0001f, global_window_parameters.fog.secondary_max_distance - global_window_parameters.fog.secondary_min_distance);

			output->i= secondary_scale * global_window_parameters.camera.z_far;
			output->j= 0.0f;
			output->k= -secondary_scale * global_window_parameters.fog.secondary_min_distance;
			output->l= 0.0f;
		}
		break;
	case _fog_quad_texture3_register:
		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		break;
	case _fog_quad_texture3_register + 1:
		{
			pixel32 color= NONE;

			output->i= *(real *)&color;
		}
		break;
	default:
		return false;
	}

	return true;
}

static bool rasterizer_patchy_fog_composite_setup(void *data)
{
	rasterizer_set_target(_rasterizer_target_active_camo, 0, false);

	s_patchy_fog_definition const *definition= (s_patchy_fog_definition const *)tag_get(PATCHY_FOG_DEFINITION_TAG, global_window_parameters.fog.patchy_fog_definition_index);
	for (long stage_index= 0; stage_index < k_patchy_fog_layer_count; stage_index++)
	{
		rasterizer_set_texture_direct((short)stage_index, definition->noise_map.index, patchy_fog_globals.layers[stage_index].frame_index, 0.0f);
		rasterizer_submit_sampler_state(stage_index, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
		rasterizer_submit_sampler_state(stage_index, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
		rasterizer_submit_sampler_state(stage_index, D3DSAMP_ADDRESSW, D3DTADDRESS_WRAP);
		rasterizer_submit_sampler_state(stage_index, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage_index, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage_index, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		rasterizer_submit_sampler_state(stage_index, D3DSAMP_MAXANISOTROPY, 1);
		rasterizer_submit_sampler_state(stage_index, D3DSAMP_MIPMAPLODBIAS, 0);
		rasterizer_submit_sampler_state(stage_index, D3DSAMP_MAXMIPLEVEL, 0);
	}

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_SLOPESCALEDEPTHBIAS, 0);

	real_vector4d layer_animations[k_patchy_fog_layer_count]=
	{
		patchy_fog_globals.layers[0].color,
		patchy_fog_globals.layers[1].color,
		patchy_fog_globals.layers[2].color,
		patchy_fog_globals.layers[3].color
	};

	rasterizer_submit_pixel_shader_constants(0, layer_animations, k_patchy_fog_layer_count, true);
	if (!patchy_fog_globals.separate_layers)
	{
		rasterizer_fog_set_pixel_shader(_rasterizer_dx9_fog_shader_patchy_composite);
	}
	else
	{
		rasterizer_fog_set_pixel_shader(_rasterizer_dx9_fog_shader_patchy_composite_separate_layers);
	}
	rasterizer_submit_stream_and_declaration_flush();

	return true;
}

static bool rasterizer_patchy_fog_composite_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	s_patchy_fog_layer const *layer= &patchy_fog_globals.layers[register_index - 1];

	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		output->i= location->x - 1.0f;
		output->j= 1.0f - location->y;
		output->k= 0.0f;
		output->l= 1.0f;
		break;
	case _fullscreen_quad_texture0_register:
	case _fog_quad_texture1_register:
	case _fog_quad_texture2_register:
	case _fog_quad_texture3_register:
		output->i= (2.0f * location->x - 1.0f) * layer->texture_transform_x.i + -layer->texture_transform_x.j * (2.0f * location->y - 1.0f) * patchy_fog_globals.vertical_scale + layer->texture_transform_x.l;
		output->j= (2.0f * location->x - 1.0f) * layer->texture_transform_y.i + -layer->texture_transform_y.j * (2.0f * location->y - 1.0f) * patchy_fog_globals.vertical_scale + layer->texture_transform_y.l;
		output->k= 0.0f;
		output->l= 1.0f;
		break;
	case _fog_quad_texture3_register + 1:
		{
			pixel32 color= NONE;

			output->i= *(real *)&color;
		}
		break;
	default:
		return false;
	}

	return true;
}

static bool rasterizer_patchy_fog_apply_setup(void *data)
{
	s_render_fog const *fog= &global_window_parameters.fog;
	bool separate= !patchy_fog_from_stencil;

	rasterizer_set_target(separate ? _rasterizer_target_texture_accumulate : global_rasterizer_state.rasterizer_target, 0, false);

	rasterizer_set_target_as_texture(0, _rasterizer_target_z, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
	rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);

	rasterizer_set_target_as_texture(2, _rasterizer_target_active_camo, 0);
	rasterizer_submit_sampler_state(2, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(2, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(2, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(2, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(2, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(2, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_sampler_state(2, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(2, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(2, D3DSAMP_MAXMIPLEVEL, 0);

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_BLENDFACTOR);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_BLENDFACTOR, 0x00ffffff);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_SLOPESCALEDEPTHBIAS, 0);

	s_pixel_shader_color color_constants[4]=
	{
		s_pixel_shader_color(
			PIN(patchy_fog_globals.layers[0].color.l, 0.0f, 1.0f),
			PIN(patchy_fog_globals.layers[1].color.l, 0.0f, 1.0f),
			PIN(patchy_fog_globals.layers[2].color.l, 0.0f, 1.0f),
			PIN(patchy_fog_globals.layers[3].color.l, 0.0f, 1.0f)),
		s_pixel_shader_color(fog->patchy_color0.red, fog->patchy_color0.green, fog->patchy_color0.blue, 1.0f),
		s_pixel_shader_color(PIN(fog->patchy_min_density, 0.0f, 1.0f), 0.0f, 0.0f, 0.0f),
		s_pixel_shader_color(PIN(fog->patchy_max_density, 0.0f, 1.0f), 0.0f, 0.0f, 0.0f)
	};

	rasterizer_submit_pixel_shader_constants(0, color_constants, NUMBEROF(color_constants), true);
	if (separate)
	{
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_fog_set_pixel_shader(patchy_fog_globals.separate_layers ? _rasterizer_dx9_fog_shader_patchy_apply_separate_layers_separate_target : _rasterizer_dx9_fog_shader_patchy_apply_separate_target);
	}
	else
	{
		rasterizer_fog_set_pixel_shader(patchy_fog_globals.separate_layers ? _rasterizer_dx9_fog_shader_patchy_apply_separate_layers : _rasterizer_dx9_fog_shader_patchy_apply);
	}
	rasterizer_submit_stream_and_declaration_flush();

	return true;
}

static bool rasterizer_patchy_fog_apply_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	s_render_fog const *fog= &global_window_parameters.fog;

	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
		break;
	case _fullscreen_quad_texture0_register:
		output->i= location->x;
		output->j= location->y;
		output->k= 0.0f;
		output->l= 1.0f;
		break;
	case _fog_quad_texture1_register:
		{
			real patchy_scale= 1.0f / MAX(0.0001f, fog->patchy_max_distance - fog->patchy_min_distance);

			output->i= patchy_scale * global_window_parameters.camera.z_far;
			output->j= 0.0f;
			output->k= -patchy_scale * fog->patchy_min_distance;
			output->l= 0.0f;
		}
		break;
	case _fog_quad_texture2_register:
		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		output->i*= patchy_fog_globals.position_scale;
		output->j*= patchy_fog_globals.position_scale;
		break;
	case _fog_quad_texture2_register + 1:
		{
			pixel32 color= NONE;

			output->i= *(real *)&color;
		}
		break;
	default:
		return false;
	}

	return true;
}

static bool rasterizer_patchy_fog_apply_from_stencil_setup(void *data)
{
	s_render_fog const *fog= &global_window_parameters.fog;

	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, false);

	rasterizer_set_target_as_texture(0, _rasterizer_target_texture_accumulate, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
	rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_BLENDFACTOR);
	rasterizer_submit_renderstate(D3DRS_BLENDFACTOR, 0x00ffffff);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	if (!g_rasterizer_stencil_in_use)
	{
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	}
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);

	rasterizer_submit_pixel_shader_constants(0, &fog->patchy_color0, 1, true);
	rasterizer_fog_set_pixel_shader(_rasterizer_dx9_fog_shader_patchy_apply_from_stencil);
	rasterizer_submit_stream_and_declaration_flush();

	return true;
}

static bool rasterizer_patchy_fog_apply_from_stencil_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
		break;
	case _fullscreen_quad_texture0_register:
		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		break;
	case _fullscreen_quad_texture0_register + 1:
		{
			pixel32 color= NONE;

			output->i= *(real *)&color;
		}
		break;
	default:
		return false;
	}

	return true;
}

static void rasterizer_patchy_fog_begin(void)
{
	if (global_window_parameters.fog.patchy_fog_definition_index != NONE &&
		global_window_parameters.fog.patchy_fog_definition_index != 0)
	{
		s_render_fog const *fog= &global_window_parameters.fog;
		s_patchy_fog_definition const *definition= (s_patchy_fog_definition const *)tag_get(PATCHY_FOG_DEFINITION_TAG, fog->patchy_fog_definition_index);

		match_assert(THIS_FILE, 932, definition);

		render_camera const *camera= &global_window_parameters.camera;
		real_matrix4x3 const *world_to_view= &global_window_parameters.projection.world_to_view;
		rectangle2d const *viewport_bounds= &global_window_parameters.camera.viewport_bounds;
		bitmap_group const *group= bitmap_group_get(definition->noise_map.index);
		s_patchy_fog_window_data *data= &patchy_fog_globals.data[patchy_fog_globals.player_window_index];
		real rasterizer_time= (real)rasterizer_time_get();

		match_assert(THIS_FILE, 943, group && group->bitmaps.count>0);

		patchy_fog_globals.player_window_index= global_window_parameters.window_index;
		if (global_window_parameters.is_texture_camera)
		{
			patchy_fog_globals.player_window_index= k_patchy_fog_texture_camera_window_index;
		}
		patchy_fog_globals.rasterizer_target= _rasterizer_target_active_camo;
		patchy_fog_globals.position_scale= 0.5f;

		real_matrix4x3 transform;
		real vertical_blend= cosine(k_pi * camera->forward.k) * 0.5f + 0.5f;
		patchy_fog_globals.vertical_scale= definition->noise_vertical_scale_forward * vertical_blend + (1.0f - vertical_blend) * definition->noise_vertical_scale_up;
		patchy_fog_globals.opacity_scale= (1.0f - vertical_blend) * definition->noise_opacity_scale_up + vertical_blend;
		patchy_fog_globals.separate_layers= TEST_BIT(definition->flags, _patchy_fog_separate_layer_depths_bit);

		{
			real_matrix4x3 *previous_camera= &data->previous_camera;
			real_matrix4x3 const *current_camera= world_to_view;
			real_matrix4x3 wind_transform= *global_identity4x3;

			if (!data->initialized)
			{
				csmemset(data, 0, sizeof(*data));
				for (long offset_index= 0; offset_index < k_patchy_fog_layer_count; offset_index++)
				{
					set_real_vector2d(&data->offsets[offset_index],
						_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 987),
						_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 988));
				}
				data->previous_camera= *world_to_view;
				data->initialized= true;
			}

			{
				real_vector3d wind_vector;

				rasterizer_patchy_fog_wind_update(global_window_parameters.fog.patchy_fog_definition_index, rasterizer_time, &wind_vector);
				wind_transform.position.x= wind_vector.i + definition->wind_constant_velocity.i;
				wind_transform.position.y= wind_vector.j + definition->wind_constant_velocity.j;
				wind_transform.position.z= wind_vector.k + definition->wind_constant_velocity.k;
			}

			matrix4x3_inverse(previous_camera, &transform);
			matrix4x3_multiply(&wind_transform, &transform, &transform);
			matrix4x3_multiply(current_camera, &transform, &transform);
			data->previous_camera= *current_camera;
		}

		if (fog->patchy_max_distance > fog->patchy_min_distance)
		{
			real depth_spacing= (fog->patchy_max_distance - fog->patchy_min_distance) / 4.0f;
			real inverse_max_distance= 1.0f / MAX(0.0001f, fog->patchy_max_distance);
			real inverse_depth_range= 1.0f / MAX(0.0001f, fog->patchy_max_distance - fog->patchy_min_distance);
			real viewport_width= (real)viewport_bounds->x1 - (real)viewport_bounds->x0;
			real viewport_height= (real)viewport_bounds->y1 - (real)viewport_bounds->y0;
			real viewport_aspect= viewport_height / viewport_width;
			real texture_scale= 0.5f * definition->noise_map_scale / (tangent(camera->vertical_field_of_view / 2.0f) * viewport_aspect * MAX(0.0001f, fog->patchy_max_distance));
			real cos_theta= 1.0f;
			real sin_theta= 0.0f;
			inverse_max_distance= 0.0f;

			long layer_index;

			{
				real_vector3d right;

				right.i= 1.0f;
				right.j= 0.0f;
				right.k= 0.0f;
				matrix4x3_transform_normal(&transform, &right, &right);
				data->rotation-= -arctangent(right.j, right.i) * definition->rotation_multiplier;
			}
			cos_theta= cosine(data->rotation);
			sin_theta= sine(data->rotation);

			{
				real z_shift= 0.0f;

				data->base_z-= transform.position.z * definition->zoom_multiplier / MAX(0.0001f, depth_spacing);
				z_shift= floor(data->base_z);
				data->base_z-= z_shift;
				data->base_layer_index-= (long)z_shift;
				while (data->base_layer_index < 0)
					data->base_layer_index+= k_patchy_fog_layer_count;
				while (data->base_layer_index >= k_patchy_fog_layer_count)
					data->base_layer_index-= k_patchy_fog_layer_count;

				if (z_shift < 0.0f)
				{
					long previous_layer_index= (data->base_layer_index + (k_patchy_fog_layer_count - 1)) % k_patchy_fog_layer_count;

					match_assert(THIS_FILE, 1056, previous_layer_index>=0 && previous_layer_index<NUMBEROF(data->offsets));
					set_real_vector2d(&data->offsets[previous_layer_index],
						_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 1058),
						_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 1059));
				}
				else if (z_shift > 0.0f)
				{
					match_assert(THIS_FILE, 1063, data->base_layer_index>=0 && data->base_layer_index<NUMBEROF(data->offsets));
					set_real_vector2d(&data->offsets[data->base_layer_index],
						_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 1065),
						_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 1066));
				}

				if (data->base_z < 0.0f || data->base_z >= 1.0f)
				{
					error(_error_silent, "### ERROR patchy fog base z failure (near=%f, far=%f, z=%f, offset=%d) -- tell Bernie!", fog->patchy_min_distance, fog->patchy_max_distance, data->base_z, (long)z_shift);
				}
				else
				{
					for (layer_index= 0; layer_index < k_patchy_fog_layer_count; layer_index++)
					{
						real animation_phases[k_patchy_fog_layer_count]= { 0.0f, 0.7135f, 0.3422f, 0.5798f };

						if (definition->animation_period > 0.0f)
						{
							real frame= data->time / definition->animation_period + group->bitmaps.count * animation_phases[layer_index];

							patchy_fog_globals.layers[layer_index].frame_index= (long)floor(frame) % group->bitmaps.count;
							patchy_fog_globals.layers[layer_index].animation_time= PIN(frame - floor(frame), 0.0f, 1.0f);
							match_assert(THIS_FILE, 1095, patchy_fog_globals.layers[layer_index].frame_index>=0 && patchy_fog_globals.layers[layer_index].frame_index<group->bitmaps.count);
							if (patchy_fog_globals.layers[layer_index].frame_index < 0)
							{
								static bool error_reported= false;

								if (!error_reported)
								{
									error(_error_silent, "### ERROR patchy fog frame index is invalid -- tell Bernie!!");
									error(_error_silent, "\tindex=%d", patchy_fog_globals.layers[layer_index].frame_index);
									error(_error_silent, "\ttime=%f[%x]", data->time, *(unsigned long const *)&data->time);
									error(_error_silent, "\tperiod=%f[%x]", definition->animation_period, *(unsigned long const *)&definition->animation_period);
									error(_error_silent, "\tphase=%f[%x]", animation_phases[layer_index], *(unsigned long const *)&animation_phases[layer_index]);
									error(_error_silent, "\tanimation_time=%f[%x]", patchy_fog_globals.layers[layer_index].animation_time, *(unsigned long const *)&patchy_fog_globals.layers[layer_index].animation_time);
									error_reported= true;
								}
								patchy_fog_globals.layers[layer_index].frame_index= 0;
							}
						}
						else
						{
							patchy_fog_globals.layers[layer_index].frame_index= layer_index % group->bitmaps.count;
							patchy_fog_globals.layers[layer_index].animation_time= 0.0f;
						}
					}

					for (layer_index= 0; layer_index < k_patchy_fog_layer_count; layer_index++)
					{
						long slot= (data->base_layer_index + layer_index) % k_patchy_fog_layer_count;
						long depth_index= layer_index;
						real z= (depth_index + data->base_z) * depth_spacing + fog->patchy_min_distance;
						real normalized_depth= (z - fog->patchy_min_distance) * inverse_depth_range;
						real opacity= power(1.0f - power(ABS(2.0f * normalized_depth - 1.0f), 3.0f), 2.0f) * patchy_fog_globals.opacity_scale;
						real size= definition->noise_map_scale * z / MAX(0.0001f, fog->patchy_max_distance);
						real_point3d center;

						center.x= 0.0f;
						center.y= 0.0f;
						center.z= -z;
						matrix4x3_transform_point(&transform, &center, &center);
						data->offsets[slot].i-= (cos_theta * center.x + sin_theta * center.y * patchy_fog_globals.vertical_scale) * 0.5f * texture_scale * definition->strafing_multiplier;
						data->offsets[slot].j-= (-sin_theta * center.x + cos_theta * center.y * patchy_fog_globals.vertical_scale) * 0.5f * texture_scale * definition->strafing_multiplier;

						if (definition->animation_period != 0.0f)
						{
							real animation_time= patchy_fog_globals.layers[slot].animation_time;

							set_real_vector4d(&patchy_fog_globals.layers[slot].color,
								PIN((1.0f - animation_time) * opacity * (1.0f - animation_time), 0.0f, 1.0f),
								PIN((1.0f - animation_time) * opacity * (2.0f * animation_time), 0.0f, 1.0f),
								PIN(animation_time * animation_time * opacity, 0.0f, 1.0f),
								PIN(normalized_depth, 0.0f, 1.0f));
						}
						else
						{
							set_real_vector4d(&patchy_fog_globals.layers[slot].color, 0.0f, PIN(opacity, 0.0f, 1.0f), 0.0f, PIN(normalized_depth, 0.0f, 1.0f));
						}
						set_real_vector4d(&patchy_fog_globals.layers[slot].texture_transform_x, cos_theta * 0.5f * size, sin_theta * 0.5f * size * viewport_aspect, 0.0f, data->offsets[slot].i);
						set_real_vector4d(&patchy_fog_globals.layers[slot].texture_transform_y, -sin_theta * 0.5f * size, cos_theta * 0.5f * size * viewport_aspect, 0.0f, data->offsets[slot].j);
					}
				}
			}
		}
	}
}

static void rasterizer_patchy_fog_wind_update(long patchy_fog_definition_index, real time, real_vector3d *wind_vector)
{
	s_patchy_fog_definition const *definition= (s_patchy_fog_definition const *)tag_get(PATCHY_FOG_DEFINITION_TAG, patchy_fog_definition_index);

	match_assert(THIS_FILE, 1186, definition);

	s_patchy_fog_wind *wind= &patchy_fog_globals.data[patchy_fog_globals.player_window_index].wind;
	real dt= time - patchy_fog_globals.data[patchy_fog_globals.player_window_index].time;

	match_assert(THIS_FILE, 1190, patchy_fog_globals.player_window_index>=0 && patchy_fog_globals.player_window_index<NUMBEROF(patchy_fog_globals.data));
	match_assert(THIS_FILE, 1191, wind_vector);

	patchy_fog_globals.data[patchy_fog_globals.player_window_index].time= time;

	if (definition->wind_velocity.max > 0.0f)
	{
		scale_vector2d(&wind->direction, 1.0f - definition->wind_acceleration_weight, &wind->direction);
		point_from_line2d((real_point2d const *)&wind->direction, &wind->target_direction, (definition->wind_acceleration_weight), (real_point2d *)&wind->direction);
		real direction_magnitude= normalize2d(&wind->direction);
		if (direction_magnitude == 0.0f)
		{
			set_real_vector2d(&wind->direction, 1.0f, 0.0f);
		}
		scalars_interpolate(wind->speed, wind->target_speed, definition->wind_acceleration_weight, &wind->speed);

		if (time - wind->change_time >= wind->change_period)
		{
			real_vector2d wind_direction_perpendicular;
			real perpendicular_amount= pow(_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 1233), 1.0f - definition->wind_perpendicular_weight);
			real sign= _random_boolean(get_local_random_seed_address(), NULL, THIS_FILE, 1234) ? -1.0f : 1.0f;

			perpendicular2d(&wind->direction, &wind_direction_perpendicular);
			scale_vector2d(&wind_direction_perpendicular, perpendicular_amount * sign, &wind_direction_perpendicular);
			point_from_line2d((real_point2d const *)&wind_direction_perpendicular, &wind->direction, 1.0f - perpendicular_amount, (real_point2d *)&wind->target_direction);
			real target_magnitude= normalize2d(&wind->target_direction);
			if (target_magnitude == 0.0f)
			{
				set_real_vector2d(&wind->target_direction, 1.0f, 0.0f);
			}
			wind->target_speed= _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1262, definition->wind_velocity.min, definition->wind_velocity.max);
			wind->change_time= time;
			wind->change_period= _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1268, definition->wind_period.min, definition->wind_period.max);
		}
	}

	wind_vector->i= wind->direction.i * wind->speed * dt;
	wind_vector->j= wind->direction.j * wind->speed * dt;
	wind_vector->k= 0.0f;
}

/* The progress picture of the user interface, which the Windows programs do not draw. Where these are is not known. */

void rasterizer_ui_progress_start(real duration)
{
}

void rasterizer_ui_progress_stop(void)
{
}

void rasterizer_ui_progress_start_track(real const *progress_fraction_addr)
{
}

bool rasterizer_ui_progress_draw(void)
{
	return false;
}

bool rasterizer_ui_progress_running(void)
{
	return false;
}

#ifndef TAG_BUILD
/* Nobody calls these in the game; the names are ours. */
bool rasterizer_ui_progress_unused0(void)
{
	return false;
}

long rasterizer_ui_progress_unused1(void)
{
	return 0;
}
#endif
