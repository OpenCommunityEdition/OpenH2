/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "interface/new_hud.h"
#include "interface/new_hud_definitions.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_fog.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_fog.h"
#include "rasterizer/xbox/rasterizer_xbox_fullscreen_passes.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "scenario/fog_definitions.h"
#include "scenario/scenario_fog.h"
#include "tag_files/tag_group_tags.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\xbox\\rasterizer_xbox_fog.cpp"

enum
{
	VSH_CONSTANTS__FOG_START_INDEX = -84,
	VSH_CONSTANTS__FOG_COUNT = 6
};

enum
{
	k_patchy_fog_layer_count = 4,
	k_patchy_fog_window_count = 5,
	k_patchy_fog_texture_camera_window_index = k_patchy_fog_window_count - 1
};

/* rasterizer_debug_options.pad3 */
enum
{
	_ui_progress_disable_prediction_bit = 0,
	_ui_progress_disable_samples_bit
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

struct s_rasterizer_ui_progress_globals
{
	bool reset;
	bool running;
	real const *progress_fraction_address;
	long start_frame_index;
	real start_time;
	real spinner_start_time;
	real duration;
};

struct s_rasterizer_ui_progress_prediction
{
	real unused;
	real progress;
	real velocity;
};

struct s_rasterizer_ui_progress_draw_globals
{
	bool accumulate;
	bool clear_secondary_target;
	real_rgb_color color;
	real_rgb_color fade_color;
	real zoom_scale_x;
	real zoom_scale_y;
	real texture_offset_x;
	real texture_offset_y;
	real ticker_offset;
	real ticker_alpha;
	long primary_target;
	long secondary_target;
	real zoom;
	bool additive;
	bool clear_target;
	long source_target;
	real progress;
};

struct s_rasterizer_ui_progress_ticker
{
	long vertical_offset;
	real speed;
	real unused;
};

/* ---------- prototypes */

static bool rasterizer_fog_apply_setup(void *data);
static bool rasterizer_fog_apply_sky_only_setup(void *data);
static bool rasterizer_fog_apply_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static bool rasterizer_patchy_fog_composite_setup(void *data);
static bool rasterizer_patchy_fog_composite_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static bool rasterizer_patchy_fog_apply_setup(void *data);
static bool rasterizer_patchy_fog_apply_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static bool rasterizer_patchy_fog_apply_from_stencil_setup(void *data);
static bool rasterizer_patchy_fog_apply_from_stencil_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static void rasterizer_patchy_fog_begin(void);
static real rasterizer_ui_progress_predict_for_new_frame(real progress);
static bool rasterizer_ui_progress_accumulate_setup(void *data);
static bool rasterizer_ui_progress_zoom_four_sample_additive_setup(void *data);
static bool rasterizer_ui_progress_copy_setup(void *data);
static bool rasterizer_ui_progress_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static bool rasterizer_first_person_scope_copy_to_aux1_setup(void *data);
static bool rasterizer_first_person_scope_copy_to_aux1_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);

static void rasterizer_ui_progress_draw_spinners(long bitmap_group_index, long bitmap_index0, real alpha0, real angle0, real size0, long bitmap_index1, real alpha1, real angle1, real size1, bool display_target);
static void rasterizer_ui_progress_draw_ticker(long bitmap_group_index, real alpha);
static void rasterizer_ui_progress_draw_bitmap(long bitmap_group_index, long bitmap_index, real_rectangle2d const *source_bounds, real_rectangle2d const *destination_bounds, long vertical_offset, real_rgb_color const *color, real alpha, bool signed_blend, bool multiply, bool secondary_target, bool display_target, bool alpha_only, bool opaque);
static void rasterizer_patchy_fog_wind_update(long patchy_fog_definition_index, real time, real_vector3d *wind_vector);

/* ---------- globals */

static s_rasterizer_ui_progress_globals rasterizer_ui_progress_globals= { false, false, NULL, 0, 0.0f, -1.0f, 0.0f };

/* A recorded load: the progress, as a fraction of 65535, and for how many frames it stayed there. */
static word rasterizer_ui_progress_samples[]=
{
#include "generated/ui_progress_samples.inl"
};

static s_rasterizer_ui_progress_prediction rasterizer_ui_progress_prediction;
static s_rasterizer_ui_progress_draw_globals rasterizer_ui_progress_draw_globals;
static s_patchy_fog_globals patchy_fog_globals;
static bool patchy_fog_composite;
static bool patchy_fog_from_stencil;
static real rasterizer_fog_distance;
static real_vector2d first_person_scope_size;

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

	RASTERIZER_XBOX_CALL(225, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__FOG_START_INDEX, fog_data, VSH_CONSTANTS__FOG_COUNT));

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

	RASTERIZER_XBOX_CALL(259, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__FOG_START_INDEX+3, fog_data, 1));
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
		rasterizer_fullscreen_quad_draw(NULL, rasterizer_fog_apply_setup, rasterizer_fog_apply_get_register, NULL, NULL);
	}
	else if (global_window_parameters.fog.mode == _render_fog_mode_sky_only ||
		global_window_parameters.fog.mode == _render_fog_mode_planar ||
		false)
	{
		rasterizer_fullscreen_quad_draw(NULL, rasterizer_fog_apply_sky_only_setup, rasterizer_fog_apply_get_register, NULL, NULL);
	}

	rasterizer_submit_renderstate(D3DRS_DEPTHCLIPCONTROL, 0);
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
			rasterizer_fullscreen_quad_draw(NULL, rasterizer_patchy_fog_composite_setup, rasterizer_patchy_fog_composite_get_register, NULL, NULL);
			rasterizer_fullscreen_quad_draw(NULL, rasterizer_patchy_fog_apply_setup, rasterizer_patchy_fog_apply_get_register, NULL, NULL);
		}
		else if (from_stencil)
		{
			rasterizer_fullscreen_quad_draw(NULL, rasterizer_patchy_fog_apply_from_stencil_setup, rasterizer_patchy_fog_apply_from_stencil_get_register, NULL, NULL);
		}
	}

	rasterizer_submit_renderstate(D3DRS_DEPTHCLIPCONTROL, 0);
	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_patchy_fog);
}

static bool rasterizer_fog_apply_setup(void *data)
{
	s_render_fog const *fog= &global_window_parameters.fog;
	real_argb_color atmospheric;
	real_argb_color secondary;
	real atmospheric_alpha;
	real secondary_alpha;
	real_argb_color sky_fog_color;

	if (fog->atmospheric_secondary_max_density == 0.0f &&
		rasterizer_fog_amazing_incredible_shit(fog, fog->atmospheric_min_distance, fog->atmospheric_max_distance, _rasterizer_fog_mode_atmospheric, false, false, false, false, &rasterizer_fog_distance))
	{
		return true;
	}

	rasterizer_fog_distance= rasterizer_globals.z_far_value;

	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);

	rasterizer_set_target_as_texture(0, _rasterizer_target_z, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_POINT);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, 0);

	rasterizer_set_texture_direct(2, global_rasterizer_data->gradients.index, 0, 0.0f);
	rasterizer_submit_texture_stage_state(2, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(2, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(2, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(2, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(2, D3DTSS_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_texture_stage_state(2, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_submit_texture_stage_state(2, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_submit_texture_stage_state(2, D3DTSS_MAXMIPLEVEL, 0);
	rasterizer_submit_texture_stage_state(2, D3DTSS_COLORSIGN, 0);
	rasterizer_submit_texture_stage_state(2, D3DTSS_ALPHAKILL, 0);

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_CONSTANTCOLOR);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, 0x00ffffff);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, fog->draw_sky_fog ? D3DZB_FALSE : D3DZB_USEW);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, fog->draw_sky_fog ? D3DCMP_ALWAYS : D3DCMP_GREATER);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

	atmospheric.alpha= PIN((1.0f - fog->atmospheric_secondary_blend) * fog->atmospheric_secondary_max_density, 0.0f, 1.0f);
	atmospheric.red= PIN(fog->atmospheric_max_density * fog->atmospheric_color.red, 0.0f, 1.0f);
	atmospheric.green= PIN(fog->atmospheric_max_density * fog->atmospheric_color.green, 0.0f, 1.0f);
	atmospheric.blue= PIN(fog->atmospheric_max_density * fog->atmospheric_color.blue, 0.0f, 1.0f);
	secondary.alpha= PIN(fog->atmospheric_max_density * fog->atmospheric_secondary_blend, 0.0f, 1.0f);
	secondary.red= PIN(fog->atmospheric_secondary_max_density * fog->secondary_color.red, 0.0f, 1.0f);
	secondary.green= PIN(fog->atmospheric_secondary_max_density * fog->secondary_color.green, 0.0f, 1.0f);
	secondary.blue= PIN(fog->atmospheric_secondary_max_density * fog->secondary_color.blue, 0.0f, 1.0f);
	atmospheric_alpha= PIN(fog->atmospheric_max_density, 0.0f, 1.0f);
	secondary_alpha= PIN(fog->atmospheric_secondary_max_density, 0.0f, 1.0f);
	sky_fog_color.alpha= PIN(fog->sky_fog_alpha, 0.0f, 1.0f);
	sky_fog_color.red= PIN(fog->sky_fog_color_adjusted.red, 0.0f, 1.0f);
	sky_fog_color.green= PIN(fog->sky_fog_color_adjusted.green, 0.0f, 1.0f);
	sky_fog_color.blue= PIN(fog->sky_fog_color_adjusted.blue, 0.0f, 1.0f);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOT_ST, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSDotMapping= PS_DOTMAPPING(0, PS_DOTMAPPING_HILO_1, PS_DOTMAPPING_HILO_1, PS_DOTMAPPING_ZERO_TO_ONE);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
	pixel_shader.definition.PSConstant0[0]= real_argb_color_to_pixel32(&atmospheric);
	pixel_shader.definition.PSConstant1[0]= real_argb_color_to_pixel32(&secondary);
	pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_T2, PS_REGISTER_C1, PS_REGISTER_T2 | PS_CHANNEL_ALPHA);
	pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_T2 | PS_CHANNEL_BLUE);
	pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSConstant0[1]= real_alpha_to_pixel32(atmospheric_alpha);
	pixel_shader.definition.PSConstant1[1]= real_alpha_to_pixel32(secondary_alpha);
	pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_R1, PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA);
	pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSAlphaInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T2 | PS_CHANNEL_BLUE, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_T2 | PS_CHANNEL_ALPHA);
	pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSAlphaInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_BLUE, PS_REGISTER_ONE);
	pixel_shader.definition.PSAlphaOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSConstant0[3]= real_argb_color_to_pixel32(&sky_fog_color);
	pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_R0, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_C0);
	pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSAlphaInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
	pixel_shader.definition.PSAlphaOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
	pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);

	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
	rasterizer_submit_stream_and_declaration_flush();

	return true;
}

static bool rasterizer_fog_apply_sky_only_setup(void *data)
{
	s_render_fog const *fog= &global_window_parameters.fog;

	rasterizer_fog_distance= rasterizer_globals.z_far_value;

	if (fog->sky_fog_alpha > 0.0f)
	{
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);

		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_CONSTANTCOLOR);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, 0x00ffffff);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSFinalCombinerConstant0= real_a_rgb_color_to_pixel32(global_window_parameters.fog.sky_fog_alpha, &global_window_parameters.fog.sky_fog_color_adjusted);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, 0);
		rasterizer_submit_pixel_shader(&pixel_shader);

		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
		rasterizer_submit_stream_and_declaration_flush();

		return true;
	}

	return false;
}

static bool rasterizer_fog_apply_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	real atmospheric_scale;
	real secondary_scale;

	if (rasterizer_fog_distance <= 0.0f)
	{
		rasterizer_fog_distance= rasterizer_globals.z_far_value;
	}

	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, rasterizer_fog_distance, output);
		break;
	case _fullscreen_quad_texture0_register:
		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		break;
	case _fullscreen_quad_texture1_register:
		atmospheric_scale= 1.0f / MAX(0.0001f, global_window_parameters.fog.atmospheric_max_distance - global_window_parameters.fog.atmospheric_min_distance);
		output->i= atmospheric_scale * global_window_parameters.camera.z_far;
		output->j= 0.0f;
		output->k= -atmospheric_scale * global_window_parameters.fog.atmospheric_min_distance;
		output->l= 0.0f;
		break;
	case _fullscreen_quad_texture2_register:
		secondary_scale= 1.0f / MAX(0.0001f, global_window_parameters.fog.secondary_max_distance - global_window_parameters.fog.secondary_min_distance);
		output->i= secondary_scale * global_window_parameters.camera.z_far;
		output->j= 0.0f;
		output->k= -secondary_scale * global_window_parameters.fog.secondary_min_distance;
		output->l= 0.0f;
		break;
	case _fullscreen_quad_texture3_register:
		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		break;
	default:
		return false;
	}

	return true;
}

static bool rasterizer_patchy_fog_composite_setup(void *data)
{
	long stage_index;
	s_patchy_fog_definition const *definition;

	rasterizer_set_target(_rasterizer_target_active_camo, 0, false);

	definition= (s_patchy_fog_definition const *)tag_get(PATCHY_FOG_DEFINITION_TAG, global_window_parameters.fog.patchy_fog_definition_index);
	for (stage_index= 0; stage_index < k_patchy_fog_layer_count; stage_index++)
	{
		rasterizer_set_texture_direct(stage_index, definition->noise_map.index, patchy_fog_globals.layers[stage_index].frame_index, 0.0f);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_ADDRESSW, D3DTADDRESS_WRAP);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MIPFILTER, D3DTEXF_NONE);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MAXANISOTROPY, 0);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MIPMAPLODBIAS, 0);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MAXMIPLEVEL, 0);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_COLORSIGN, 0);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_ALPHAKILL, 0);
	}

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
	if (!patchy_fog_globals.separate_layers)
	{
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSConstant0[0]= real_rgb_color_to_pixel32((real_rgb_color const *)&patchy_fog_globals.layers[0].color);
		pixel_shader.definition.PSConstant1[0]= real_rgb_color_to_pixel32((real_rgb_color const *)&patchy_fog_globals.layers[1].color);
		pixel_shader.definition.PSConstant0[1]= real_rgb_color_to_pixel32((real_rgb_color const *)&patchy_fog_globals.layers[2].color);
		pixel_shader.definition.PSConstant1[1]= real_rgb_color_to_pixel32((real_rgb_color const *)&patchy_fog_globals.layers[3].color);
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_T1, PS_REGISTER_C1);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_C0, PS_REGISTER_T3, PS_REGISTER_C1);
		pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_T2, PS_REGISTER_T3, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T1 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T2 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T3 | PS_INPUTMAPPING_UNSIGNED_INVERT);
		pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, 0);
	}
	else
	{
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(3, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSConstant0[0]= real_rgb_color_to_pixel32((real_rgb_color const *)&patchy_fog_globals.layers[0].color);
		pixel_shader.definition.PSConstant1[0]= real_rgb_color_to_pixel32((real_rgb_color const *)&patchy_fog_globals.layers[1].color);
		pixel_shader.definition.PSConstant0[1]= real_rgb_color_to_pixel32((real_rgb_color const *)&patchy_fog_globals.layers[2].color);
		pixel_shader.definition.PSConstant1[1]= real_rgb_color_to_pixel32((real_rgb_color const *)&patchy_fog_globals.layers[3].color);
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_T1, PS_REGISTER_C1);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_C0, PS_REGISTER_T3, PS_REGISTER_C1);
		pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_T2, PS_REGISTER_T3, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		pixel_shader.definition.PSConstant0[2]= 0x00ff0000;
		pixel_shader.definition.PSConstant1[2]= 0x0000ff00;
		pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_T1, PS_REGISTER_C0, PS_REGISTER_T2, PS_REGISTER_C1);
		pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSFinalCombinerConstant0= 0x000000ff;
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_T3, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_R0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0, 0);
	}
	rasterizer_submit_pixel_shader(&pixel_shader);

	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
	rasterizer_submit_stream_and_declaration_flush();

	return true;
}

static bool rasterizer_patchy_fog_composite_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	s_patchy_fog_layer const *layer= &patchy_fog_globals.layers[register_index - 1];

	if (rasterizer_fog_distance <= 0.0f)
	{
		rasterizer_fog_distance= rasterizer_globals.z_far_value;
	}

	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
		output->i*= patchy_fog_globals.position_scale;
		output->j*= patchy_fog_globals.position_scale;
		break;
	case _fullscreen_quad_texture0_register:
	case _fullscreen_quad_texture1_register:
	case _fullscreen_quad_texture2_register:
	case _fullscreen_quad_texture3_register:
		output->i= (2.0f * location->x - 1.0f) * layer->texture_transform_x.i + -layer->texture_transform_x.j * (2.0f * location->y - 1.0f) * patchy_fog_globals.vertical_scale + layer->texture_transform_x.l;
		output->j= (2.0f * location->x - 1.0f) * layer->texture_transform_y.i + -layer->texture_transform_y.j * (2.0f * location->y - 1.0f) * patchy_fog_globals.vertical_scale + layer->texture_transform_y.l;
		output->k= 0.0f;
		output->l= 1.0f;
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
	s_rasterizer_fog_patchy_data fog_data;
	real_argb_color layer_opacities;
	real_argb_color minimum;
	real_argb_color maximum;

	if (!patchy_fog_globals.separate_layers)
	{
		csmemset(&fog_data, 0, sizeof(fog_data));
		fog_data.minimum_density= fog->patchy_min_density;
		fog_data.maximum_density= fog->patchy_max_density;
		fog_data.color= fog->patchy_color0;
		fog_data.separate_target= separate;
		if (rasterizer_fog_amazing_incredible_shit(&fog_data, fog->patchy_min_distance, fog->patchy_max_distance, _rasterizer_fog_mode_patchy, false, false, true, false, &rasterizer_fog_distance))
		{
			rasterizer_set_target_as_texture(1, _rasterizer_target_active_camo, 0);
			rasterizer_submit_texture_stage_state(1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
			rasterizer_submit_texture_stage_state(1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
			rasterizer_submit_texture_stage_state(1, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
			rasterizer_submit_texture_stage_state(1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(1, D3DTSS_MIPFILTER, D3DTEXF_NONE);
			rasterizer_submit_texture_stage_state(1, D3DTSS_MAXANISOTROPY, 0);
			rasterizer_submit_texture_stage_state(1, D3DTSS_MIPMAPLODBIAS, 0);
			rasterizer_submit_texture_stage_state(1, D3DTSS_MAXMIPLEVEL, 0);
			rasterizer_submit_texture_stage_state(1, D3DTSS_COLORSIGN, 0);
			rasterizer_submit_texture_stage_state(1, D3DTSS_ALPHAKILL, 0);

			return true;
		}
	}

	rasterizer_fog_distance= rasterizer_globals.z_far_value;

	rasterizer_set_target(separate ? _rasterizer_target_z : global_rasterizer_state.rasterizer_target, 0, false);

	rasterizer_set_target_as_texture(0, _rasterizer_target_z, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_POINT);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, 0);

	rasterizer_set_texture_direct(2, global_rasterizer_data->gradients.index, 0, 0.0f);
	rasterizer_submit_texture_stage_state(2, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(2, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(2, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(2, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(2, D3DTSS_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_texture_stage_state(2, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_submit_texture_stage_state(2, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_submit_texture_stage_state(2, D3DTSS_MAXMIPLEVEL, 0);
	rasterizer_submit_texture_stage_state(2, D3DTSS_COLORSIGN, 0);
	rasterizer_submit_texture_stage_state(2, D3DTSS_ALPHAKILL, 0);

	rasterizer_set_target_as_texture(3, _rasterizer_target_active_camo, 0);
	rasterizer_submit_texture_stage_state(3, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(3, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(3, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(3, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(3, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(3, D3DTSS_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_texture_stage_state(3, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_submit_texture_stage_state(3, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_submit_texture_stage_state(3, D3DTSS_MAXMIPLEVEL, 0);
	rasterizer_submit_texture_stage_state(3, D3DTSS_COLORSIGN, 0);
	rasterizer_submit_texture_stage_state(3, D3DTSS_ALPHAKILL, 0);

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_CONSTANTCOLOR);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, 0x00ffffff);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

	layer_opacities.alpha= PIN(patchy_fog_globals.layers[0].color.l, 0.0f, 1.0f);
	layer_opacities.red= PIN(patchy_fog_globals.layers[1].color.l, 0.0f, 1.0f);
	layer_opacities.green= PIN(patchy_fog_globals.layers[2].color.l, 0.0f, 1.0f);
	layer_opacities.blue= PIN(patchy_fog_globals.layers[3].color.l, 0.0f, 1.0f);
	minimum.alpha= PIN(fog->patchy_min_density, 0.0f, 1.0f);
	minimum.red= PIN(fog->patchy_min_density, 0.0f, 1.0f);
	minimum.green= PIN(fog->patchy_min_density, 0.0f, 1.0f);
	minimum.blue= PIN(fog->patchy_min_density, 0.0f, 1.0f);
	maximum.alpha= PIN(fog->patchy_max_density, 0.0f, 1.0f);
	maximum.red= PIN(fog->patchy_max_density, 0.0f, 1.0f);
	maximum.green= PIN(fog->patchy_max_density, 0.0f, 1.0f);
	maximum.blue= PIN(fog->patchy_max_density, 0.0f, 1.0f);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOT_ST, PS_TEXTUREMODES_PROJECT2D);
	pixel_shader.definition.PSDotMapping= PS_DOTMAPPING(0, PS_DOTMAPPING_HILO_1, PS_DOTMAPPING_HILO_1, PS_DOTMAPPING_ZERO_TO_ONE);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(6, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
	pixel_shader.definition.PSConstant0[0]= real_argb_color_to_pixel32(&layer_opacities);
	pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_INPUTMAPPING_HALFBIAS_NEGATE | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
	pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTLEFT_1);
	pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_INPUTMAPPING_HALFBIAS_NEGATE, PS_REGISTER_ONE);
	pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTLEFT_1);
	pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T3, PS_REGISTER_R0, PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA);
	pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSAlphaInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_BLUE, PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_BLUE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSAlphaOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSConstant0[2]= 0x00ff0000;
	pixel_shader.definition.PSConstant1[2]= 0x0000ff00;
	pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_R0, PS_REGISTER_C1, PS_REGISTER_R0);
	pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_V1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
	pixel_shader.definition.PSAlphaInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_BLUE, PS_REGISTER_V1 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_BLUE, PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_T2 | PS_CHANNEL_ALPHA);
	pixel_shader.definition.PSAlphaOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_V1, PS_REGISTER_T0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSConstant0[4]= real_argb_color_to_pixel32(&minimum);
	pixel_shader.definition.PSConstant1[4]= real_argb_color_to_pixel32(&maximum);
	pixel_shader.definition.PSAlphaInputs[4]= PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSAlphaOutputs[4]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSRGBInputs[4]= PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_C0, PS_REGISTER_T2, PS_REGISTER_C1);
	pixel_shader.definition.PSRGBOutputs[4]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSRGBInputs[5]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_R1);
	pixel_shader.definition.PSRGBOutputs[5]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
	if (separate)
	{
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
	}
	else
	{
		pixel_shader.definition.PSFinalCombinerConstant0= real_rgb_color_to_pixel32(&fog->patchy_color0);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0, 0);
	}
	rasterizer_submit_pixel_shader(&pixel_shader);

	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
	rasterizer_submit_stream_and_declaration_flush();

	return true;
}

static bool rasterizer_patchy_fog_apply_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	s_render_fog const *fog= &global_window_parameters.fog;

	if (rasterizer_fog_distance <= 0.0f)
	{
		rasterizer_fog_distance= rasterizer_globals.z_far_value;
	}

	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, rasterizer_fog_distance, output);
		break;
	case _fullscreen_quad_texture0_register:
		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		break;
	case _fullscreen_quad_texture1_register:
		if (!patchy_fog_globals.separate_layers)
		{
			rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
			output->i*= patchy_fog_globals.position_scale;
			output->j*= patchy_fog_globals.position_scale;
			break;
		}
		{
			real patchy_scale= 1.0f / MAX(0.0001f, fog->patchy_max_distance - fog->patchy_min_distance);

			output->i= patchy_scale * global_window_parameters.camera.z_far;
			output->j= 0.0f;
			output->k= -patchy_scale * fog->patchy_min_distance;
			output->l= 0.0f;
		}
		break;
	case _fullscreen_quad_texture2_register:
		{
			real patchy_scale= 1.0f / MAX(0.0001f, fog->patchy_max_distance - fog->patchy_min_distance);

			output->i= patchy_scale * global_window_parameters.camera.z_far;
			output->j= 0.0f;
			output->k= -patchy_scale * fog->patchy_min_distance;
			output->l= 0.0f;
		}
		break;
	case _fullscreen_quad_texture3_register:
		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		output->i*= patchy_fog_globals.position_scale;
		output->j*= patchy_fog_globals.position_scale;
		break;
	default:
		return false;
	}

	return true;
}

static bool rasterizer_patchy_fog_apply_from_stencil_setup(void *data)
{
	s_render_fog const *fog= &global_window_parameters.fog;

	rasterizer_fog_distance= rasterizer_globals.z_far_value;

	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, false);

	rasterizer_set_target_as_texture(0, _rasterizer_target_z, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_POINT);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, 0);

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_CONSTANTCOLOR);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, 0x00ffffff);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
	pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_BLUE, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSFinalCombinerConstant0= real_rgb_color_to_pixel32(&fog->patchy_color0);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);

	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
	rasterizer_submit_stream_and_declaration_flush();

	return true;
}

static bool rasterizer_patchy_fog_apply_from_stencil_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	if (rasterizer_fog_distance <= 0.0f)
	{
		rasterizer_fog_distance= rasterizer_globals.z_far_value;
	}

	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, rasterizer_fog_distance, output);
		break;
	case _fullscreen_quad_texture0_register:
		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		break;
	default:
		return false;
	}

	return true;
}

static void rasterizer_patchy_fog_wind_update(long patchy_fog_definition_index, real time, real_vector3d *wind_vector)
{
	s_patchy_fog_definition const *definition= (s_patchy_fog_definition const *)tag_get(PATCHY_FOG_DEFINITION_TAG, patchy_fog_definition_index);
	s_patchy_fog_wind *wind= &patchy_fog_globals.data[patchy_fog_globals.player_window_index].wind;
	real dt= time - patchy_fog_globals.data[patchy_fog_globals.player_window_index].time;

	match_assert(THIS_FILE, 2247, patchy_fog_globals.player_window_index>=0 && patchy_fog_globals.player_window_index<NUMBEROF(patchy_fog_globals.data));
	match_assert(THIS_FILE, 2248, wind_vector);

	patchy_fog_globals.data[patchy_fog_globals.player_window_index].time= time;

	if (definition->wind_velocity.max > 0.0f)
	{
		real direction_magnitude;

		scale_vector2d(&wind->direction, 1.0f - definition->wind_acceleration_weight, &wind->direction);
		point_from_line2d((real_point2d const *)&wind->direction, &wind->target_direction, (definition->wind_acceleration_weight), (real_point2d *)&wind->direction);
		direction_magnitude= normalize2d(&wind->direction);
		if (direction_magnitude == 0.0f)
		{
			set_real_vector2d(&wind->direction, 1.0f, 0.0f);
		}
		scalars_interpolate(wind->speed, wind->target_speed, definition->wind_acceleration_weight, &wind->speed);

		if (time - wind->change_time >= wind->change_period)
		{
			real perpendicular_amount= pow(_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 2290), 1.0f - definition->wind_perpendicular_weight);
			real_vector2d perpendicular_direction;
			real sign= _random_boolean(get_local_random_seed_address(), NULL, THIS_FILE, 2291) ? -1.0f : 1.0f;
			real target_magnitude;

			perpendicular2d(&wind->direction, &perpendicular_direction);
			scale_vector2d(&perpendicular_direction, perpendicular_amount * sign, &perpendicular_direction);
			point_from_line2d((real_point2d const *)&perpendicular_direction, &wind->direction, 1.0f - perpendicular_amount, (real_point2d *)&wind->target_direction);
			target_magnitude= normalize2d(&wind->target_direction);
			if (target_magnitude == 0.0f)
			{
				set_real_vector2d(&wind->target_direction, 1.0f, 0.0f);
			}
			wind->target_speed= _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 2319, definition->wind_velocity.min, definition->wind_velocity.max);
			wind->change_time= time;
			wind->change_period= _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 2325, definition->wind_period.min, definition->wind_period.max);
		}
	}

	wind_vector->i= wind->direction.i * wind->speed * dt;
	wind_vector->j= wind->direction.j * wind->speed * dt;
	wind_vector->k= 0.0f;
}

static void rasterizer_patchy_fog_begin(void)
{
	if (global_window_parameters.fog.patchy_fog_definition_index != NONE &&
		global_window_parameters.fog.patchy_fog_definition_index != 0)
	{
		s_render_fog const *fog= &global_window_parameters.fog;
		s_patchy_fog_definition const *definition= (s_patchy_fog_definition const *)tag_get(PATCHY_FOG_DEFINITION_TAG, fog->patchy_fog_definition_index);
		render_camera const *camera= &global_window_parameters.camera;
		real_matrix4x3 const *world_to_view= &global_window_parameters.projection.world_to_view;
		rectangle2d const *viewport_bounds= &global_window_parameters.camera.viewport_bounds;
		bitmap_group const *group= bitmap_group_get(definition->noise_map.index);
		s_patchy_fog_window_data *data= &patchy_fog_globals.data[patchy_fog_globals.player_window_index];
		real rasterizer_time= (real)rasterizer_time_get();
		real vertical_blend;
		real_matrix4x3 delta_matrix;

		match_assert(THIS_FILE, 2001, group && group->bitmaps.count>0);

		patchy_fog_globals.player_window_index= global_window_parameters.window_index;
		if (global_window_parameters.is_texture_camera)
		{
			patchy_fog_globals.player_window_index= k_patchy_fog_texture_camera_window_index;
		}
		patchy_fog_globals.rasterizer_target= _rasterizer_target_active_camo;
		patchy_fog_globals.position_scale= 0.5f;

		vertical_blend= cosine(k_pi * camera->forward.k) * 0.5f + 0.5f;
		patchy_fog_globals.vertical_scale= definition->noise_vertical_scale_forward * vertical_blend + (1.0f - vertical_blend) * definition->noise_vertical_scale_up;
		patchy_fog_globals.opacity_scale= (1.0f - vertical_blend) * definition->noise_opacity_scale_up + vertical_blend;
		patchy_fog_globals.separate_layers= TEST_BIT(definition->flags, _patchy_fog_separate_layer_depths_bit);

		{
			real_matrix4x3 *previous_camera= &data->previous_camera;
			real_matrix4x3 const *current_camera= world_to_view;
			real_matrix4x3 wind_matrix= *global_identity4x3;

			if (!data->initialized)
			{
				csmemset(data, 0, sizeof(*data));
				for (long offset_index= 0; offset_index < k_patchy_fog_layer_count; offset_index++)
				{
					set_real_vector2d(&data->offsets[offset_index],
						_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 2045),
						_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 2046));
				}
				data->previous_camera= *world_to_view;
				data->initialized= true;
			}

			{
				real_vector3d wind_vector;

				rasterizer_patchy_fog_wind_update(global_window_parameters.fog.patchy_fog_definition_index, rasterizer_time, &wind_vector);
				wind_matrix.position.x= wind_vector.i + definition->wind_constant_velocity.i;
				wind_matrix.position.y= wind_vector.j + definition->wind_constant_velocity.j;
				wind_matrix.position.z= wind_vector.k + definition->wind_constant_velocity.k;
			}

			matrix4x3_inverse(previous_camera, &delta_matrix);
			matrix4x3_multiply(&wind_matrix, &delta_matrix, &delta_matrix);
			matrix4x3_multiply(current_camera, &delta_matrix, &delta_matrix);
			data->previous_camera= *current_camera;
		}

		if (fog->patchy_max_distance > fog->patchy_min_distance)
		{
			real inverse_max_distance;
			real inverse_depth_range;
			real sin_theta;
			long layer_index;
			real texture_scale;
			real viewport_width;
			real viewport_aspect;
			real depth_spacing;
			real viewport_height;
			real cos_theta;

			depth_spacing= (fog->patchy_max_distance - fog->patchy_min_distance) / 4.0f;
			inverse_max_distance= 1.0f / MAX(0.0001f, fog->patchy_max_distance);
			inverse_depth_range= 1.0f / MAX(0.0001f, fog->patchy_max_distance - fog->patchy_min_distance);
			viewport_width= (real)viewport_bounds->x1 - (real)viewport_bounds->x0;
			viewport_height= (real)viewport_bounds->y1 - (real)viewport_bounds->y0;
			viewport_aspect= viewport_height / viewport_width;
			texture_scale= 0.5f * definition->noise_map_scale / (tangent(camera->vertical_field_of_view / 2.0f) * viewport_aspect * MAX(0.0001f, fog->patchy_max_distance));
			cos_theta= 1.0f;
			sin_theta= 0.0f;
			inverse_max_distance= 0.0f;
			{
				real_vector3d camera_forward;

				camera_forward.i= 1.0f;
				camera_forward.j= 0.0f;
				camera_forward.k= 0.0f;
				matrix4x3_transform_normal(&delta_matrix, &camera_forward, &camera_forward);
				data->rotation-= -arctangent(camera_forward.j, camera_forward.i) * definition->rotation_multiplier;
			}
			cos_theta= cosine(data->rotation);
			sin_theta= sine(data->rotation);

			{
				real z_shift;

				z_shift= 0.0f;
				data->base_z-= delta_matrix.position.z * definition->zoom_multiplier / MAX(0.0001f, depth_spacing);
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

					match_assert(THIS_FILE, 2114, previous_layer_index>=0 && previous_layer_index<NUMBEROF(data->offsets));
					set_real_vector2d(&data->offsets[previous_layer_index],
						_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 2116),
						_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 2117));
				}
				else if (z_shift > 0.0f)
				{
					match_assert(THIS_FILE, 2121, data->base_layer_index>=0 && data->base_layer_index<NUMBEROF(data->offsets));
					set_real_vector2d(&data->offsets[data->base_layer_index],
						_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 2123),
						_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 2124));
				}

				if (data->base_z < 0.0f || data->base_z >= 1.0f)
				{
					error(_error_silent, "### ERROR patchy fog base z failure (near=%f, far=%f, z=%f, offset=%d) -- tell Bernie!", fog->patchy_min_distance, fog->patchy_max_distance, data->base_z, (long)z_shift);
				}
				else
				{
					for (layer_index= 0; layer_index < k_patchy_fog_layer_count; layer_index++)
					{
						real phases[k_patchy_fog_layer_count]= { 0.0f, 0.7135f, 0.3422f, 0.5798f };

						if (definition->animation_period > 0.0f)
						{
							real frame= data->time / definition->animation_period + group->bitmaps.count * phases[layer_index];

							patchy_fog_globals.layers[layer_index].frame_index= (long)floor(frame) % group->bitmaps.count;
							patchy_fog_globals.layers[layer_index].animation_time= PIN(frame - floor(frame), 0.0f, 1.0f);
							match_assert(THIS_FILE, 2153, patchy_fog_globals.layers[layer_index].frame_index>=0 && patchy_fog_globals.layers[layer_index].frame_index<group->bitmaps.count);
							if (patchy_fog_globals.layers[layer_index].frame_index < 0)
							{
								static bool error_reported= false;

								if (!error_reported)
								{
									error(_error_silent, "### ERROR patchy fog frame index is invalid -- tell Bernie!!");
									error(_error_silent, "\tindex=%d", patchy_fog_globals.layers[layer_index].frame_index);
									error(_error_silent, "\ttime=%f[%x]", data->time, *(unsigned long const *)&data->time);
									error(_error_silent, "\tperiod=%f[%x]", definition->animation_period, *(unsigned long const *)&definition->animation_period);
									error(_error_silent, "\tphase=%f[%x]", phases[layer_index], *(unsigned long const *)&phases[layer_index]);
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
						long depth_index;
						real opacity;
						long slot;
						real z;
						real size;
						real normalized_depth;
						real_point3d point;

						slot= (data->base_layer_index + layer_index) % k_patchy_fog_layer_count;
						depth_index= layer_index;
						z= (depth_index + data->base_z) * depth_spacing + fog->patchy_min_distance;
						normalized_depth= (z - fog->patchy_min_distance) * inverse_depth_range;
						opacity= power(1.0f - power(ABS(2.0f * normalized_depth - 1.0f), 3.0f), 2.0f) * patchy_fog_globals.opacity_scale;
						size= definition->noise_map_scale * z / MAX(0.0001f, fog->patchy_max_distance);
						point.x= 0.0f;
						point.y= 0.0f;
						point.z= -z;
						matrix4x3_transform_point(&delta_matrix, &point, &point);
						data->offsets[slot].i-= (cos_theta * point.x + sin_theta * point.y * patchy_fog_globals.vertical_scale) * 0.5f * texture_scale * definition->strafing_multiplier;
						data->offsets[slot].j-= (-sin_theta * point.x + cos_theta * point.y * patchy_fog_globals.vertical_scale) * 0.5f * texture_scale * definition->strafing_multiplier;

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

void rasterizer_ui_progress_start(real duration)
{
	csmemset(&rasterizer_ui_progress_prediction, 0, sizeof(rasterizer_ui_progress_prediction));
	rasterizer_ui_progress_globals.reset= true;
	rasterizer_ui_progress_globals.running= true;
	rasterizer_ui_progress_globals.progress_fraction_address= NULL;
	rasterizer_ui_progress_globals.start_frame_index= NONE;
	rasterizer_ui_progress_globals.start_time= game_time_get_safe_in_seconds();
	rasterizer_ui_progress_globals.spinner_start_time= 0.0f;
	rasterizer_ui_progress_globals.duration= duration;
}

void rasterizer_ui_progress_stop(void)
{
	csmemset(&rasterizer_ui_progress_globals, 0, sizeof(rasterizer_ui_progress_globals));
	csmemset(&rasterizer_ui_progress_draw_globals, 0, sizeof(rasterizer_ui_progress_draw_globals));
}

void rasterizer_ui_progress_start_track(real const *progress_fraction_addr)
{
	match_assert(THIS_FILE, 2507, progress_fraction_addr);

	csmemset(&rasterizer_ui_progress_prediction, 0, sizeof(rasterizer_ui_progress_prediction));
	rasterizer_ui_progress_globals.reset= true;
	rasterizer_ui_progress_globals.running= true;
	rasterizer_ui_progress_globals.progress_fraction_address= progress_fraction_addr;
	rasterizer_ui_progress_globals.start_time= game_time_get_safe_in_seconds();
	rasterizer_ui_progress_globals.spinner_start_time= 0.0f;
	rasterizer_ui_progress_globals.duration= 0.0f;
}

bool rasterizer_ui_progress_draw(void)
{
	if (rasterizer_ui_progress_globals.running && global_rasterizer_data)
	{
		long loading_screen_bitmap_group_index= global_rasterizer_data->loading_screen.index;
		long loading_screen_sweep_bitmap_group_index= global_rasterizer_data->loading_screen_sweep.index;
		long loading_screen_spinner_bitmap_group_index= global_rasterizer_data->loading_screen_spinner.index;
		long loading_screen_logos_bitmap_group_index= global_rasterizer_data->loading_screen_logos.index;
		long loading_screen_ticker_bitmap_group_index= global_rasterizer_data->loading_screen_ticker.index;
		real const fade_amount= 0.3f;
		real const zoom_blur_strength= 0.05f;
		real const forward_rotation_opacity= 52.0f / 255.0f;
		real const forward_spin_revolution_period= 15.0f;
		real const spinner_base_size= 0.9f;
		real const reverse_rotation_opacity= 68.0f / 255.0f;
		real const reverse_spin_revolution_period= 10.0f;
		real sweep_offset;
		real fade_out_alpha;
		real_rectangle2d fullscreen_bounds;
		real_rectangle2d sweep_bounds;

		rasterizer_ui_progress_draw_globals.accumulate= true;
		rasterizer_ui_progress_draw_globals.clear_secondary_target= false;
		rasterizer_ui_progress_draw_globals.color= global_real_argb_white->rgb;
		rasterizer_ui_progress_draw_globals.fade_color.red= PIN(1.0f - fade_amount, 0.0f, 1.0f);
		rasterizer_ui_progress_draw_globals.fade_color.green= PIN(1.0f - fade_amount, 0.0f, 1.0f);
		rasterizer_ui_progress_draw_globals.fade_color.blue= PIN(1.0f - fade_amount, 0.0f, 1.0f);
		rasterizer_ui_progress_draw_globals.zoom_scale_x= zoom_blur_strength;
		rasterizer_ui_progress_draw_globals.zoom_scale_y= zoom_blur_strength;
		rasterizer_ui_progress_draw_globals.texture_offset_x= 0.0f;
		rasterizer_ui_progress_draw_globals.texture_offset_y= 0.0f;

		if (rasterizer_ui_progress_globals.reset)
		{
			rasterizer_ui_progress_draw_globals.primary_target= _rasterizer_target_texture_accumulate;
			rasterizer_ui_progress_draw_globals.secondary_target= _rasterizer_target_z;
		}
		if (rasterizer_ui_progress_draw_globals.accumulate && rasterizer_ui_progress_globals.reset)
		{
			rasterizer_set_target(rasterizer_ui_progress_draw_globals.primary_target, 0, false);
			rasterizer_clear(FLAG(_rasterizer_clear_target_bit), 0, 1.0f, 0);
		}
		if (rasterizer_ui_progress_draw_globals.clear_secondary_target)
		{
			rasterizer_set_target(rasterizer_ui_progress_draw_globals.secondary_target, 0, false);
			rasterizer_clear(FLAG(_rasterizer_clear_target_bit), 0x008080ff, 1.0f, 0);
		}

		{
			real progress= 0.0f;
			bool predict_for_new_frame= !TEST_BIT(rasterizer_debug_options.pad3, _ui_progress_disable_prediction_bit);

			if (rasterizer_ui_progress_globals.progress_fraction_address)
			{
				progress= PIN(*rasterizer_ui_progress_globals.progress_fraction_address, 0.0f, 1.0f);
			}
			else if (rasterizer_ui_progress_globals.duration > 0.0f)
			{
				real elapsed_time= MAX(0.0f, game_time_get_safe_in_seconds() - rasterizer_ui_progress_globals.start_time);
				bool use_samples;

				progress= PIN(elapsed_time / rasterizer_ui_progress_globals.duration, 0.0f, 1.0f);
				use_samples= !TEST_BIT(rasterizer_debug_options.pad3, _ui_progress_disable_samples_bit);
				if (use_samples)
				{
					bool found= false;
					long accumulated_frames= 0;
					long sample_index;

					if (rasterizer_ui_progress_globals.start_frame_index == NONE || rasterizer_ui_progress_globals.start_frame_index == 0)
					{
						rasterizer_ui_progress_globals.start_frame_index= (long)rasterizer_globals.frame_index;
					}
					for (sample_index= 0; sample_index < NUMBEROF(rasterizer_ui_progress_samples); sample_index+= 2)
					{
						accumulated_frames+= rasterizer_ui_progress_samples[sample_index + 1];
						if (accumulated_frames > (rasterizer_globals.frame_index - rasterizer_ui_progress_globals.start_frame_index) * rasterizer_ui_progress_globals.duration)
						{
							progress= PIN(rasterizer_ui_progress_samples[sample_index] / 65535.0f, 0.0f, 1.0f);
							found= true;
							break;
						}
					}
					if (!found)
					{
						progress= 1.0f;
					}
				}
			}

			if (predict_for_new_frame)
			{
				rasterizer_ui_progress_draw_globals.progress= rasterizer_ui_progress_predict_for_new_frame(progress);
			}
			else
			{
				rasterizer_ui_progress_draw_globals.progress= progress;
			}
		}

		if (rasterizer_ui_progress_draw_globals.progress > 0.15f && rasterizer_ui_progress_globals.spinner_start_time == 0.0f)
		{
			rasterizer_ui_progress_globals.spinner_start_time= game_time_get_safe_in_seconds();
		}

		sweep_offset= (1.0f - rasterizer_ui_progress_draw_globals.progress) * 640.0f;
		fade_out_alpha= PIN(1.0f - SQR(rasterizer_ui_progress_draw_globals.progress), 0.0f, 1.0f);
		fullscreen_bounds.x0= 0.0f;
		fullscreen_bounds.y0= 0.0f;
		fullscreen_bounds.x1= 640.0f;
		fullscreen_bounds.y1= 480.0f;
		sweep_bounds.x0= fullscreen_bounds.x0 + sweep_offset;
		sweep_bounds.y0= fullscreen_bounds.y0;
		sweep_bounds.x1= fullscreen_bounds.x1 + sweep_offset;
		sweep_bounds.y1= fullscreen_bounds.y1;
		rasterizer_ui_progress_draw_globals.ticker_offset= power(rasterizer_ui_progress_draw_globals.progress, 3.0f) - 0.25f;
		rasterizer_ui_progress_draw_globals.ticker_alpha= 1.0f - SQR(1.0f - SQR(2.0f * rasterizer_ui_progress_draw_globals.progress - 1.0f)) * 0.66f;

		rasterizer_ui_progress_draw_bitmap(loading_screen_bitmap_group_index, 0, &fullscreen_bounds, &fullscreen_bounds, 0, &global_real_argb_white->rgb, 1.0f, false, false, false, false, false, false);
		for (long spinner_index= 0; spinner_index < 3; spinner_index++)
		{
			real forward_spin_rotation;
			real forward_spin_scale;
			real forward_spin_opacity;
			real reverse_spin_rotation;
			real reverse_spin_scale;
			real reverse_spin_opacity;
			real ramp_duration= 0.0f;
			real ease_exponent= 2.0f;
			real spinner_phase= 0.0f;

			if (rasterizer_ui_progress_globals.spinner_start_time != 0.0f)
			{
				spinner_phase= MAX(0.0f, game_time_get_safe_in_seconds() - rasterizer_ui_progress_globals.spinner_start_time);
				ramp_duration= spinner_index * 0.5f + (rasterizer_ui_progress_globals.spinner_start_time - rasterizer_ui_progress_globals.start_time) * 1.1f;
				if (ramp_duration > 0.0f)
				{
					if (ramp_duration >= spinner_phase)
					{
						spinner_phase= power(spinner_phase / ramp_duration, ease_exponent);
					}
					else
					{
						spinner_phase= (spinner_phase - ramp_duration) * ease_exponent / ramp_duration + 1.0f;
					}
				}
				else
				{
					spinner_phase= spinner_phase * ease_exponent;
				}
			}

			forward_spin_opacity= forward_rotation_opacity * fade_out_alpha;
			reverse_spin_opacity= reverse_rotation_opacity * fade_out_alpha;
			forward_spin_rotation= (0.0f + spinner_phase) * k_2pi / forward_spin_revolution_period;
			reverse_spin_rotation= -k_2pi * (0.0f + spinner_phase) / reverse_spin_revolution_period;
			forward_spin_scale= 0.8f * spinner_base_size / (1.0f - rasterizer_ui_progress_draw_globals.progress * 0.7f);
			reverse_spin_scale= 0.8f * spinner_base_size / (1.0f - rasterizer_ui_progress_draw_globals.progress * 0.7f);
			forward_spin_scale/= 2.0f * rasterizer_ui_progress_draw_globals.progress * spinner_index + 1.0f;
			reverse_spin_scale/= 2.0f * rasterizer_ui_progress_draw_globals.progress * spinner_index + 1.0f;
			forward_spin_rotation*= (spinner_index + 1.0f) * 1.1f;
			reverse_spin_rotation*= (spinner_index + 1.0f) * 1.1f;
			rasterizer_ui_progress_draw_spinners(loading_screen_spinner_bitmap_group_index, 0, forward_spin_opacity, forward_spin_rotation, forward_spin_scale, 1, reverse_spin_opacity, reverse_spin_rotation, reverse_spin_scale, false);
		}
		rasterizer_ui_progress_draw_bitmap(loading_screen_sweep_bitmap_group_index, 0, &sweep_bounds, &fullscreen_bounds, 0, &global_real_argb_white->rgb, 1.0f, false, true, false, false, false, false);

		if (rasterizer_ui_progress_draw_globals.accumulate || rasterizer_ui_progress_draw_globals.clear_secondary_target)
		{
			rasterizer_ui_progress_draw_globals.zoom= 0.0f;
			rasterizer_ui_progress_draw_globals.additive= false;
			rasterizer_ui_progress_draw_globals.clear_target= rasterizer_ui_progress_draw_globals.clear_secondary_target;
			rasterizer_ui_progress_draw_globals.source_target= rasterizer_ui_progress_draw_globals.primary_target;
			rasterizer_fullscreen_quad_draw(NULL, rasterizer_ui_progress_accumulate_setup, rasterizer_ui_progress_get_register, NULL, NULL);

			rasterizer_ui_progress_draw_globals.zoom= 0.0f;
			rasterizer_ui_progress_draw_globals.additive= false;
			rasterizer_ui_progress_draw_globals.clear_target= false;
			rasterizer_ui_progress_draw_globals.source_target= _rasterizer_target_render_primary;
			rasterizer_fullscreen_quad_draw(NULL, rasterizer_ui_progress_copy_setup, rasterizer_ui_progress_get_register, NULL, NULL);

			rasterizer_ui_progress_draw_bitmap(loading_screen_logos_bitmap_group_index, 0, NULL, NULL, -14, &global_real_argb_white->rgb, fade_out_alpha, true, false, false, true, true, false);
			rasterizer_ui_progress_draw_ticker(loading_screen_ticker_bitmap_group_index, fade_out_alpha);
		}
		if (rasterizer_ui_progress_draw_globals.accumulate)
		{
			rasterizer_ui_progress_draw_globals.zoom= 1.0f;
			rasterizer_ui_progress_draw_globals.additive= false;
			rasterizer_ui_progress_draw_globals.clear_target= false;
			rasterizer_ui_progress_draw_globals.source_target= rasterizer_ui_progress_draw_globals.secondary_target;
			rasterizer_fullscreen_quad_draw(NULL, rasterizer_ui_progress_copy_setup, rasterizer_ui_progress_get_register, NULL, NULL);

			rasterizer_ui_progress_draw_globals.zoom= 2.0f;
			rasterizer_ui_progress_draw_globals.additive= true;
			rasterizer_ui_progress_draw_globals.clear_target= false;
			rasterizer_ui_progress_draw_globals.source_target= rasterizer_ui_progress_draw_globals.primary_target;
			rasterizer_fullscreen_quad_draw(NULL, rasterizer_ui_progress_zoom_four_sample_additive_setup, rasterizer_ui_progress_get_register, NULL, NULL);
		}
		rasterizer_ui_progress_globals.reset= false;
	}

	if (!rasterizer_ui_progress_globals.progress_fraction_address && rasterizer_ui_progress_draw_globals.progress == 1.0f)
	{
		rasterizer_ui_progress_stop();
	}

	return rasterizer_ui_progress_globals.running;
}

static real rasterizer_ui_progress_predict_for_new_frame(real progress)
{
	real delta= MAX(0.0f, progress - rasterizer_ui_progress_prediction.progress);
	real predicted_progress= 0.0f;
	real const k_velocity_damping= 0.92f;

	rasterizer_ui_progress_prediction.velocity= rasterizer_ui_progress_prediction.velocity * k_velocity_damping + (1.0f - k_velocity_damping) * delta;
	predicted_progress= rasterizer_ui_progress_prediction.progress + rasterizer_ui_progress_prediction.velocity;
	if (progress >= 0.999f)
	{
		predicted_progress= 1.0f;
	}

	return PIN(predicted_progress, 0.0f, 1.0f);
}

bool rasterizer_ui_progress_running(void)
{
	return rasterizer_ui_progress_globals.running;
}

static bool rasterizer_ui_progress_accumulate_setup(void *data)
{
	if (!rasterizer_ui_progress_draw_globals.accumulate && !rasterizer_ui_progress_draw_globals.clear_secondary_target)
	{
		return false;
	}

	rasterizer_fog_distance= rasterizer_globals.z_far_value;

	rasterizer_set_target(rasterizer_ui_progress_draw_globals.source_target, 0, false);

	rasterizer_set_target_as_texture(0, rasterizer_ui_progress_draw_globals.clear_secondary_target ? rasterizer_ui_progress_draw_globals.secondary_target : _rasterizer_target_render_primary, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_POINT);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, 0);

	if (rasterizer_ui_progress_draw_globals.clear_secondary_target)
	{
		rasterizer_set_target_as_texture(2, _rasterizer_target_render_primary, 0);
		rasterizer_submit_texture_stage_state(2, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(2, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(2, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(2, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(2, D3DTSS_MIPFILTER, D3DTEXF_NONE);
		rasterizer_submit_texture_stage_state(2, D3DTSS_MAXANISOTROPY, 0);
		rasterizer_submit_texture_stage_state(2, D3DTSS_MIPMAPLODBIAS, 0);
		rasterizer_submit_texture_stage_state(2, D3DTSS_MAXMIPLEVEL, 0);
		rasterizer_submit_texture_stage_state(2, D3DTSS_COLORSIGN, 0);
		rasterizer_submit_texture_stage_state(2, D3DTSS_ALPHAKILL, 0);
	}

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, rasterizer_ui_progress_draw_globals.accumulate);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_CONSTANTCOLOR);
	rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, real_rgb_color_to_pixel32(&rasterizer_ui_progress_draw_globals.fade_color));
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

	if (rasterizer_ui_progress_draw_globals.clear_secondary_target)
	{
		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOT_ST, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSDotMapping= PS_DOTMAPPING(0, PS_DOTMAPPING_MINUS1_TO_1_D3D, PS_DOTMAPPING_MINUS1_TO_1_D3D, PS_DOTMAPPING_ZERO_TO_ONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSFinalCombinerConstant0= real_rgb_color_to_pixel32(&rasterizer_ui_progress_draw_globals.color);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
		rasterizer_submit_pixel_shader(&pixel_shader);
	}
	else
	{
		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSFinalCombinerConstant0= real_rgb_color_to_pixel32(&rasterizer_ui_progress_draw_globals.color);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
		rasterizer_submit_pixel_shader(&pixel_shader);
	}

	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
	rasterizer_submit_stream_and_declaration_flush();

	return true;
}

static bool rasterizer_ui_progress_zoom_four_sample_additive_setup(void *data)
{
	long stage_index;

	if (!rasterizer_ui_progress_draw_globals.accumulate && !rasterizer_ui_progress_draw_globals.clear_secondary_target)
	{
		return false;
	}

	rasterizer_fog_distance= rasterizer_globals.z_far_value;

	rasterizer_set_target(rasterizer_ui_progress_draw_globals.source_target, 0, false);

	for (stage_index= 0; stage_index < 4; stage_index++)
	{
		rasterizer_set_target_as_texture(stage_index, rasterizer_ui_progress_draw_globals.secondary_target, 0);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MIPFILTER, D3DTEXF_NONE);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MAXANISOTROPY, 0);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MIPMAPLODBIAS, 0);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MAXMIPLEVEL, 0);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_COLORSIGN, 0);
		rasterizer_submit_texture_stage_state(stage_index, D3DTSS_ALPHAKILL, 0);
	}

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_CONSTANTCOLOR);
	rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, real_rgb_color_to_pixel32(&rasterizer_ui_progress_draw_globals.fade_color));
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(3, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
	pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_T1, PS_REGISTER_ONE);
	pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
	pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_ONE, PS_REGISTER_T3, PS_REGISTER_ONE);
	pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
	pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1, PS_REGISTER_ONE);
	pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R1);
	rasterizer_submit_pixel_shader(&pixel_shader);

	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
	rasterizer_submit_stream_and_declaration_flush();

	return true;
}

static bool rasterizer_ui_progress_copy_setup(void *data)
{
	if (!rasterizer_ui_progress_draw_globals.accumulate && !rasterizer_ui_progress_draw_globals.clear_secondary_target)
	{
		return false;
	}

	rasterizer_fog_distance= rasterizer_globals.z_far_value;

	rasterizer_set_target(rasterizer_ui_progress_draw_globals.source_target, 0, false);

	rasterizer_set_target_as_texture(0, rasterizer_ui_progress_draw_globals.primary_target, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_POINT);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, 0);

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
	pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);

	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
	rasterizer_submit_stream_and_declaration_flush();

	return true;
}

static bool rasterizer_ui_progress_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	if (rasterizer_fog_distance <= 0.0f)
	{
		rasterizer_fog_distance= rasterizer_globals.z_far_value;
	}

	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, rasterizer_fog_distance, output);
		break;
	case _fullscreen_quad_texture1_register:
		if (rasterizer_ui_progress_draw_globals.clear_target && rasterizer_ui_progress_draw_globals.clear_secondary_target)
		{
			output->i= rasterizer_ui_progress_draw_globals.texture_offset_x;
			output->j= 0.0f;
			output->k= location->x * 640.0f;
			output->l= 0.0f;
			break;
		}
	case _fullscreen_quad_texture2_register:
		if (rasterizer_ui_progress_draw_globals.clear_target && rasterizer_ui_progress_draw_globals.clear_secondary_target)
		{
			output->i= 0.0f;
			output->j= rasterizer_ui_progress_draw_globals.texture_offset_y;
			output->k= location->y * 480.0f;
			output->l= 0.0f;
			break;
		}
	case _fullscreen_quad_texture0_register:
	case _fullscreen_quad_texture3_register:
		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		if (rasterizer_ui_progress_draw_globals.zoom != 0.0f)
		{
			real sample_scale_y;
			real inverse_scale_x;
			real sample_offset;
			real sample_scale_x;
			real one_over_scale_y;

			sample_offset= (5 - register_index) * 0.25f;
			sample_scale_x= sample_offset * rasterizer_ui_progress_draw_globals.zoom_scale_x * rasterizer_ui_progress_draw_globals.zoom + 1.0f;
			sample_scale_y= sample_offset * rasterizer_ui_progress_draw_globals.zoom_scale_y * rasterizer_ui_progress_draw_globals.zoom + 1.0f;
			inverse_scale_x= sample_scale_x > 0.0f ? 1.0f / sample_scale_x : 0.0f;
			one_over_scale_y= sample_scale_y > 0.0f ? 1.0f / sample_scale_y : 0.0f;
			output->i= output->i * inverse_scale_x + (1.0f - inverse_scale_x) * (bounds->x1 - bounds->x0) * 0.5f;
			output->j= output->j * one_over_scale_y + (1.0f - one_over_scale_y) * (bounds->y1 - bounds->y0) * 0.5f;
			break;
		}
		if (register_index == _fullscreen_quad_texture0_register)
		{
			break;
		}
	default:
		return false;
	}

	return true;
}

void rasterizer_first_person_scope_copy_to_aux1(real_vector2d const *size)
{
	long target_width;
	long target_height;
	real_rectangle2d target_bounds;

	match_assert(THIS_FILE, 3702, size);

	first_person_scope_size= *size;
	rasterizer_target_get_resolution(_rasterizer_target_sun_glow_primary, &target_width, &target_height);
	target_width= 64;
	target_height= 64;
	target_bounds.x0= 0.0f;
	target_bounds.y0= 0.0f;
	target_bounds.x1= (real)target_width;
	target_bounds.y1= (real)target_height;
	rasterizer_fullscreen_quad_draw(&target_bounds, rasterizer_first_person_scope_copy_to_aux1_setup, rasterizer_first_person_scope_copy_to_aux1_get_register, NULL, NULL);
}

static bool rasterizer_first_person_scope_copy_to_aux1_setup(void *data)
{
	rasterizer_fog_distance= rasterizer_globals.z_far_value;

	rasterizer_set_target(_rasterizer_target_sun_glow_primary, 0, false);
	rasterizer_set_target_as_texture(0, global_rasterizer_state.rasterizer_target, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, 0);

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
	pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);

	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
	rasterizer_submit_stream_and_declaration_flush();

	return true;
}

static bool rasterizer_first_person_scope_copy_to_aux1_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	real_point2d anchor_point;
	real height;
	real mid_y;
	real width;
	real mid_x;

	if (rasterizer_fog_distance <= 0.0f)
	{
		rasterizer_fog_distance= rasterizer_globals.z_far_value;
	}

	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, rasterizer_fog_distance, output);
		break;
	case _fullscreen_quad_texture0_register:
		mid_x= (global_window_parameters.camera.viewport_bounds.x1 + global_window_parameters.camera.viewport_bounds.x0) * 0.5f;
		mid_y= (global_window_parameters.camera.viewport_bounds.y1 + global_window_parameters.camera.viewport_bounds.y0) * 0.5f;
		width= 0.5f * first_person_scope_size.i * (global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0);
		height= 0.5f * first_person_scope_size.j * (global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0);
		new_hud_get_anchor_position(_hud_widget_anchor_crosshair, &anchor_point);
		mid_x= anchor_point.x;
		mid_y= anchor_point.y;
		output->i= (1.0f - location->x) * (mid_x - width) + (mid_x + width) * location->x;
		output->j= (1.0f - location->y) * (mid_y - height) + (mid_y + height) * location->y;
		break;
	default:
		return false;
	}

	return true;
}

static void rasterizer_ui_progress_draw_bitmap(long bitmap_group_index, long bitmap_index, real_rectangle2d const *source_bounds, real_rectangle2d const *destination_bounds, long vertical_offset, real_rgb_color const *color, real alpha, bool signed_blend, bool multiply, bool secondary_target, bool display_target, bool alpha_only, bool opaque)
{
	real depth;
	real_rectangle2d default_source_bounds;
	real position_w;
	real_vector2d size;
	real_rectangle2d default_destination;

	if (rasterizer_ui_progress_draw_globals.accumulate || rasterizer_ui_progress_draw_globals.clear_secondary_target)
	{
		alpha= PIN(alpha, 0.0f, 1.0f);
		if (alpha > 0.0f && (rasterizer_ui_progress_draw_globals.clear_secondary_target || !secondary_target))
		{
			size.i= 1.0f;
			size.j= 1.0f;
			if (bitmap_group_index != NONE)
			{
				bitmap_group const *group= bitmap_group_get(bitmap_group_index);

				if (bitmap_index >= 0 && bitmap_index < group->bitmaps.count)
				{
					bitmap_data const *bitmap= TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);

					size.i= MAX(1.0f, (real)bitmap->width);
					size.j= MAX(1.0f, (real)bitmap->height);
				}
			}

			if (secondary_target)
			{
				rasterizer_set_target(rasterizer_ui_progress_draw_globals.secondary_target, 0, false);
			}
			else if (display_target)
			{
				rasterizer_set_target(_rasterizer_target_render_primary, 0, false);
			}
			else
			{
				rasterizer_set_target(rasterizer_ui_progress_draw_globals.primary_target, 0, false);
			}

			rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, multiply ? D3DBLEND_DESTCOLOR : D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, multiply ? D3DBLEND_ZERO : D3DBLEND_INVSRCALPHA);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, signed_blend && secondary_target ? D3DBLENDOP_ADDSIGNED : D3DBLENDOP_ADD);
			rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
			rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
			rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

			rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_additive, bitmap_group_index, bitmap_index, 0.0f);
			rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
			rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
			rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
			rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
			rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
			rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
			rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
			rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, 0);
			rasterizer_synchronize_textures();

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			if (!alpha_only && !opaque)
			{
				pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
				pixel_shader.definition.PSConstant0[0]= real_alpha_to_pixel32(PIN(1.0f - rasterizer_ui_progress_draw_globals.ticker_alpha, 0.0f, 1.0f));
				pixel_shader.definition.PSConstant1[0]= 0x000000ff;
				pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_C1, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
				pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, (multiply ? PS_REGISTER_T0 : PS_REGISTER_DISCARD) & 0xf, PS_COMBINEROUTPUT_IDENTITY);
				pixel_shader.definition.PSConstant0[1]= real_a_rgb_color_to_pixel32(alpha, color);
				pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
				pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
				pixel_shader.definition.PSFinalCombinerConstant0= real_alpha_to_pixel32(PIN(1.0f - rasterizer_ui_progress_draw_globals.ticker_offset, 0.0f, 1.0f));
				pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_EF_PROD, multiply ? PS_REGISTER_C0 | PS_CHANNEL_ALPHA : PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R1, signed_blend ? PS_REGISTER_ZERO : PS_REGISTER_R1 | PS_CHANNEL_ALPHA, 0);
			}
			else
			{
				pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
				pixel_shader.definition.PSConstant0[0]= real_alpha_to_pixel32(PIN(alpha, 0.0f, 1.0f));
				pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
				pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, opaque ? PS_REGISTER_ZERO : PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
			}
			rasterizer_submit_pixel_shader(&pixel_shader);

			rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
			rasterizer_submit_stream_and_declaration_flush();

			default_source_bounds.x0= 0.0f;
			default_source_bounds.y0= 0.0f;
			default_source_bounds.x1= size.i;
			default_source_bounds.y1= size.j;
			default_destination.x0= 320.0f - size.i / 2.0f;
			default_destination.y0= 240.0f - size.j / 2.0f + vertical_offset;
			default_destination.x1= size.i / 2.0f + 320.0f;
			default_destination.y1= size.j / 2.0f + 240.0f + vertical_offset;
			if (!source_bounds)
			{
				source_bounds= &default_source_bounds;
			}
			if (!destination_bounds)
			{
				destination_bounds= &default_destination;
			}

			depth= 16777215.0f;
			position_w= 16777215.0f;
			D3DDevice::Begin(D3DPT_TRIANGLEFAN);
			D3DDevice::SetVertexData2f(_fullscreen_quad_texture0_register, source_bounds->x0 / size.i, source_bounds->y0 / size.j);
			D3DDevice::SetVertexData4f(D3DVSDE_POSITION, destination_bounds->x0, destination_bounds->y0, depth, position_w);
			D3DDevice::SetVertexData2f(_fullscreen_quad_texture0_register, source_bounds->x1 / size.i, source_bounds->y0 / size.j);
			D3DDevice::SetVertexData4f(D3DVSDE_POSITION, destination_bounds->x1, destination_bounds->y0, depth, position_w);
			D3DDevice::SetVertexData2f(_fullscreen_quad_texture0_register, source_bounds->x1 / size.i, source_bounds->y1 / size.j);
			D3DDevice::SetVertexData4f(D3DVSDE_POSITION, destination_bounds->x1, destination_bounds->y1, depth, position_w);
			D3DDevice::SetVertexData2f(_fullscreen_quad_texture0_register, source_bounds->x0 / size.i, source_bounds->y1 / size.j);
			D3DDevice::SetVertexData4f(D3DVSDE_POSITION, destination_bounds->x0, destination_bounds->y1, depth, position_w);
			D3DDevice::End();
		}
	}
}

static void rasterizer_ui_progress_draw_ticker(long bitmap_group_index, real alpha)
{
	if (bitmap_group_index != NONE)
	{
		s_rasterizer_ui_progress_ticker tickers[]=
		{
			{ 58, 0.01f },
			{ 64, 0.03f },
			{ -19, 0.05f },
			{ -22, 0.08f },
			{ 60, 0.02f }
		};
		long ticker_index;

		rasterizer_set_target(_rasterizer_target_render_primary, 0, false);

		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSConstant0[0]= real_alpha_to_pixel32(PIN(alpha, 0.0f, 1.0f));
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
		rasterizer_submit_pixel_shader(&pixel_shader);

		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
		rasterizer_submit_stream_and_declaration_flush();

		for (ticker_index= 0; ticker_index < NUMBEROF(tickers); ticker_index++)
		{
			bitmap_group const *bitmap_group;
			real depth;
			real height;
			real width;
			real_rectangle2d bounds;
			real vertex_w;
			real u;

			height= 1.0f;
			width= 1.0f;
			bitmap_group= bitmap_group_get(bitmap_group_index);
			if (ticker_index < bitmap_group->bitmaps.count)
			{
				bitmap_data const *bitmap= TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, ticker_index, bitmap_data);

				width= MAX(1.0f, (real)bitmap->width);
				height= MAX(1.0f, (real)bitmap->height);
			}

			rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_additive, bitmap_group_index, (short)ticker_index, 0.0f);
			rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
			rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
			rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
			rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
			rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
			rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
			rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
			rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
			rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, 0);
			rasterizer_synchronize_textures();

			depth= 16777215.0f;
			vertex_w= 16777215.0f;
			bounds.x0= 0.0f;
			bounds.y0= 240.0f - (tickers[ticker_index].vertical_offset - height / 2.0f) - height / 2.0f;
			bounds.x1= 640.0f;
			bounds.y1= 240.0f - (tickers[ticker_index].vertical_offset - height / 2.0f) + height / 2.0f;
			u= -game_time_get_safe_in_seconds() * tickers[ticker_index].speed;

			D3DDevice::Begin(D3DPT_TRIANGLEFAN);
			D3DDevice::SetVertexData2f(_fullscreen_quad_texture0_register, u, 0.0f);
			D3DDevice::SetVertexData4f(D3DVSDE_POSITION, bounds.x0, bounds.y0, depth, vertex_w);
			D3DDevice::SetVertexData2f(_fullscreen_quad_texture0_register, 640.0f / width + u, 0.0f);
			D3DDevice::SetVertexData4f(D3DVSDE_POSITION, bounds.x1, bounds.y0, depth, vertex_w);
			D3DDevice::SetVertexData2f(_fullscreen_quad_texture0_register, 640.0f / width + u, 1.0f);
			D3DDevice::SetVertexData4f(D3DVSDE_POSITION, bounds.x1, bounds.y1, depth, vertex_w);
			D3DDevice::SetVertexData2f(_fullscreen_quad_texture0_register, u, 1.0f);
			D3DDevice::SetVertexData4f(D3DVSDE_POSITION, bounds.x0, bounds.y1, depth, vertex_w);
			D3DDevice::End();
		}
	}
}

static void rasterizer_ui_progress_draw_spinners(long bitmap_group_index, long bitmap_index0, real alpha0, real angle0, real size0, long bitmap_index1, real alpha1, real angle1, real size1, bool display_target)
{
	if ((rasterizer_ui_progress_draw_globals.accumulate || rasterizer_ui_progress_draw_globals.clear_secondary_target) && bitmap_group_index != NONE)
	{
		bitmap_group const *bitmap_group;
		real rotated0_sin_angle;
		real far_z;
		real_point2d spin_texcoords0[4];
		real rotated1_sin_angle;
		real rotated1_cos_angle;
		real overall_size;
		real_point2d spin_texcoords1[4];
		real far_w;
		real_vector2d size;
		real_rectangle2d bounds;
		real rotated0_cos_angle;

		size.i= 1.0f;
		size.j= 1.0f;
		bitmap_group= bitmap_group_get(bitmap_group_index);
		if (bitmap_group->bitmaps.count > 0)
		{
			bitmap_data const *bitmap= TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, 0, bitmap_data);

			size.i= bitmap->width;
			size.j= bitmap->height;
		}

		if (display_target)
		{
			rasterizer_set_target(_rasterizer_target_render_primary, 0, false);
		}
		else
		{
			rasterizer_set_target(rasterizer_ui_progress_draw_globals.primary_target, 0, false);
		}

		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

		for (long stage_index= 0; stage_index < 2; stage_index++)
		{
			rasterizer_set_texture(stage_index, _bitmap_type_2d, _bitmap_usage_additive, bitmap_group_index, stage_index == 0 ? bitmap_index0 : bitmap_index1, 0.0f);
			rasterizer_submit_texture_stage_state(stage_index, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
			rasterizer_submit_texture_stage_state(stage_index, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
			rasterizer_submit_texture_stage_state(stage_index, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
			rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MAXANISOTROPY, 0);
			rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MIPMAPLODBIAS, 0);
			rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MAXMIPLEVEL, 0);
			rasterizer_submit_texture_stage_state(stage_index, D3DTSS_COLORSIGN, 0);
			rasterizer_submit_texture_stage_state(stage_index, D3DTSS_ALPHAKILL, 0);
		}
		rasterizer_synchronize_textures();

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSConstant0[0]= real_alpha_to_pixel32(PIN(alpha0, 0.0f, 1.0f));
		pixel_shader.definition.PSConstant1[0]= real_alpha_to_pixel32(PIN(alpha1, 0.0f, 1.0f));
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1, PS_REGISTER_C1 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
		rasterizer_submit_pixel_shader(&pixel_shader);

		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
		rasterizer_submit_stream_and_declaration_flush();

		overall_size= MAX(size0, size1);
		if (overall_size > 0.0f)
		{
			size0/= overall_size;
			size1/= overall_size;
		}
		bounds.x0= 320.0f - overall_size * size.i / 2.0f;
		bounds.y0= 240.0f - overall_size * size.j / 2.0f;
		bounds.x1= overall_size * size.i / 2.0f + 320.0f;
		bounds.y1= overall_size * size.j / 2.0f + 240.0f;
		if (size0 == 0.0f)
		{
			size0= 1.0f;
			alpha0= 0.0f;
		}
		if (size1 == 0.0f)
		{
			size1= 1.0f;
			alpha1= 0.0f;
		}

		rotated0_cos_angle= cosine(angle0);
		rotated0_sin_angle= sine(angle0);
		spin_texcoords0[0].x= (rotated0_cos_angle * -1.0f - rotated0_sin_angle * -1.0f) * 0.5f * size0 + 0.5f;
		spin_texcoords0[0].y= (rotated0_sin_angle * -1.0f + rotated0_cos_angle * -1.0f) * 0.5f * size0 + 0.5f;
		spin_texcoords0[1].x= (rotated0_cos_angle * 1.0f - rotated0_sin_angle * -1.0f) * 0.5f * size0 + 0.5f;
		spin_texcoords0[1].y= (rotated0_sin_angle * 1.0f + rotated0_cos_angle * -1.0f) * 0.5f * size0 + 0.5f;
		spin_texcoords0[2].x= (rotated0_cos_angle * 1.0f - rotated0_sin_angle * 1.0f) * 0.5f * size0 + 0.5f;
		spin_texcoords0[2].y= (rotated0_sin_angle * 1.0f + rotated0_cos_angle * 1.0f) * 0.5f * size0 + 0.5f;
		spin_texcoords0[3].x= (rotated0_cos_angle * -1.0f - rotated0_sin_angle * 1.0f) * 0.5f * size0 + 0.5f;
		spin_texcoords0[3].y= (rotated0_sin_angle * -1.0f + rotated0_cos_angle * 1.0f) * 0.5f * size0 + 0.5f;

		rotated1_cos_angle= cosine(angle1);
		rotated1_sin_angle= sine(angle1);
		spin_texcoords1[0].x= (rotated1_cos_angle * -1.0f - rotated1_sin_angle * -1.0f) * 0.5f * size1 + 0.5f;
		spin_texcoords1[0].y= (rotated1_sin_angle * -1.0f + rotated1_cos_angle * -1.0f) * 0.5f * size1 + 0.5f;
		spin_texcoords1[1].x= (rotated1_cos_angle * 1.0f - rotated1_sin_angle * -1.0f) * 0.5f * size1 + 0.5f;
		spin_texcoords1[1].y= (rotated1_sin_angle * 1.0f + rotated1_cos_angle * -1.0f) * 0.5f * size1 + 0.5f;
		spin_texcoords1[2].x= (rotated1_cos_angle * 1.0f - rotated1_sin_angle * 1.0f) * 0.5f * size1 + 0.5f;
		spin_texcoords1[2].y= (rotated1_sin_angle * 1.0f + rotated1_cos_angle * 1.0f) * 0.5f * size1 + 0.5f;
		spin_texcoords1[3].x= (rotated1_cos_angle * -1.0f - rotated1_sin_angle * 1.0f) * 0.5f * size1 + 0.5f;
		spin_texcoords1[3].y= (rotated1_sin_angle * -1.0f + rotated1_cos_angle * 1.0f) * 0.5f * size1 + 0.5f;

		far_z= 16777215.0f;
		far_w= 16777215.0f;
		D3DDevice::Begin(D3DPT_TRIANGLEFAN);
		D3DDevice::SetVertexData2f(_fullscreen_quad_texture0_register, spin_texcoords0[0].x, spin_texcoords0[0].y);
		D3DDevice::SetVertexData2f(_fullscreen_quad_texture1_register, spin_texcoords1[0].x, spin_texcoords1[0].y);
		D3DDevice::SetVertexData4f(D3DVSDE_POSITION, bounds.x0, bounds.y0, far_z, far_w);
		D3DDevice::SetVertexData2f(_fullscreen_quad_texture0_register, spin_texcoords0[1].x, spin_texcoords0[1].y);
		D3DDevice::SetVertexData2f(_fullscreen_quad_texture1_register, spin_texcoords1[1].x, spin_texcoords1[1].y);
		D3DDevice::SetVertexData4f(D3DVSDE_POSITION, bounds.x1, bounds.y0, far_z, far_w);
		D3DDevice::SetVertexData2f(_fullscreen_quad_texture0_register, spin_texcoords0[2].x, spin_texcoords0[2].y);
		D3DDevice::SetVertexData2f(_fullscreen_quad_texture1_register, spin_texcoords1[2].x, spin_texcoords1[2].y);
		D3DDevice::SetVertexData4f(D3DVSDE_POSITION, bounds.x1, bounds.y1, far_z, far_w);
		D3DDevice::SetVertexData2f(_fullscreen_quad_texture0_register, spin_texcoords0[3].x, spin_texcoords0[3].y);
		D3DDevice::SetVertexData2f(_fullscreen_quad_texture1_register, spin_texcoords1[3].x, spin_texcoords1[3].y);
		D3DDevice::SetVertexData4f(D3DVSDE_POSITION, bounds.x0, bounds.y1, far_z, far_w);
		D3DDevice::End();
	}
}
