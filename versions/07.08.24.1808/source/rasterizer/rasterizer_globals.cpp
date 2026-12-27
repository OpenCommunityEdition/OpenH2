/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "game/game.h"
#include "game/game_globals.h"
#ifndef TAG_BUILD
#include "interface/new_hud.h"
#endif
#include "main/main_screenshot.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_globals.h"
#ifndef TAG_BUILD
#include "rasterizer/rasterizer_settings.h"
#endif
#include "render/render.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\rasterizer_globals.cpp"

/* ---------- globals */

rasterizer_clip_planes rasterizer_clip_defaults = { 0.015625f, 1024.0f };
/* from shadow_buffer_lod_resolution_light_bias_scale on this is filled in by code, because that value is not a constant */
s_rasterizer_debug_options rasterizer_debug_options =
{
	/* vblank_interval */ 0,
	/* flicker_filter */ 0,
	/* soft_display_filter */ false,
	/* unknown9 */ { 0 },
	/* stats */ 0,
	/* mode */ 0,
	/* unknown12 */ { 255, 255 },
	/* wireframe_enabled */ false,
	/* gamma_power */ 1.0f,
	/* unknown1C */ { 0 },
	/* debug_model_lod */ NONE,
	/* debug_transparents */ false,
	/* debug_meter_shader */ false,
	/* models */ true,
	/* model_transparents */ true,
	/* draw_first_person_weapon_first */ true,
	/* stencil_mask */ true,
	/* environment */ true,
	/* decals */ true,
	/* water */ true,
	/* lens_flares */ true,
	/* lens_flares_dof_region */ 0,
	/* dynamic_unlit_geometry */ true,
	/* dynamic_lit_geometry */ true,
	/* draw_dynamic_screen_geometry */ true,
	/* draw_hud_motion_sensor */ true,
	/* detail_objects */ true,
	/* debug_geometry */ true,
	/* debug_geometry_multipass */ false,
	/* fog_atmosphere */ true,
	/* fog_plane */ false,
	/* bump_mapping */ true,
	/* lightmap_ambient */ 1.0f,
	/* _lightmap_mode */ 0,
	/* pad3 */ 0,
	/* taco_salad */ 0,
	/* anisotropic_binormal */ 0,
	/* lightmap_incident_radiosity */ true,
	/* lightmap_filtering */ true,
	/* model_lighting_ambient */ 0.0f,
	/* environment_alpha_testing */ true,
	/* environment_specular_mask */ true,
	/* shadows_convolution */ true,
	/* shadows_debug */ false,
	/* water_mipmapping */ false,
	/* active_camouflage */ true,
	/* active_camouflage_multipass */ true,
	/* plasma_energy */ true,
	/* lens_flares_occlusion */ true,
	/* lens_flares_occlusion_debug */ false,
	/* ray_of_buddha */ true,
	/* lens_flares_occluded_by_active_camo */ true,
	/* screen_flashes */ true,
	/* screen_effects */ true,
	/* DXTC_noise */ false,
	/* profile_log */ false,
	/* detail_objects_offset_multiplier */ 0.4f,
	/* decal_flush_on_create */ false,
	/* decal_z_bias */ 8,
	/* decal_z_offset_slopescale_enabled */ true,
	/* decal_z_offset */ -200.0f,
	/* decal_z_slopescale */ 0.0f,
	/* decal_z_geometry_offset */ 0.00390625f,
	/* decal_debug_draw_grid */ 0,
	/* safe_frame_bounds */ false,
	/* zsprites */ false,
	/* filthy_decal_fog_hack */ true,
	/* smart */ true,
	/* splitscreen_VB_optimization */ false,
	/* counters_enabled */ false,
	/* markers_enabled */ false,
	/* profile_print_locks */ false,
	/* profile_objectlock_time */ 0.0f,
	/* pad3_scale */ 1.0f,
	/* pad_thai */ 0.0f,
	/* f0 */ 0.0f,
	/* f1 */ 0.0f,
	/* f2 */ 0.0f,
	/* f3 */ 0.0f,
	/* f4 */ 0.0f,
	/* f5 */ 0.0f,
	/* g0 */ 1.0f,
	/* g1 */ 1.0f,
	/* g2 */ 1.0f,
	/* g3 */ 1.0f,
	/* g4 */ 1.0f,
	/* g5 */ 1.0f,
	/* g6 */ 1.0f,
	/* g7 */ 1.0f,
	/* g8 */ 1.0f,
	/* g9 */ 1.0f,
	/* g10 */ 1.0f,
	/* g11 */ 1.0f,
	/* unknownD8 */ { 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63 },
	/* frame_dump */ false,
	/* unknown129 */ 0,
	/* transparent_pixel_counter */ false,
	/* debug_view */ 0,
	/* debug_bitmap */ NULL,
	/* pad4 */ 0,
	/* shaders */ true,
	/* karma_events */ false,
	/* karma_events_detailed */ false,
	/* tiny */ false,
	/* busywork */ 0,
	/* wbuffer_clip_enable */ false,
	/* far_clip_nudge */ false,
	/* shader_submit_unified */ true,
	/* shader_submit_unified_safe */ false,
	/* shader_submit_unified_super_safe */ false,
	/* shader_submit_force_extern_refresh */ false,
	/* sort */ true,
	/* sort_force_layer */ NONE,
	/* sort_force_order */ NONE,
	/* shadow_buffer_use_offsets */ false,
	/* shadow_buffer_z_offset */ 550.0f,
	/* shadow_buffer_z_slope */ 2.0f,
	/* shadow_buffer_env_z_offset */ 550.0f,
	/* shadow_buffer_env_z_slope */ 2.0f,
	/* shadow_buffer_blur */ 0.325f,
	/* shadow_buffer_cinematic_debug */ false,
	/* shadow_buffer_lod_resolution_area_scale */ 3.0f,
	/* shadow_buffer_lod_resolution_light_bias_scale */ 64.0f / (real)g_shadow_buffer_resolution,
	/* shadow_buffer_lod_resolution_minimum */ 128.0f,
	/* shadow_buffer_lod_samples_area_scale */ 1.0f,
	/* shadow_buffer_lod_samples_light_bias_scale */ 1.0f,
	/* shadow_buffer_debug */ false,
	/* dynamic_gamma_mode */ 0,
	/* dynamic_gamma_bias */ 0.8f,
	/* dynamic_gamma_dark_clamp */ 0.7f,
	/* dynamic_gamma_light_clamp */ 0.0f,
	/* dynamic_gamma_dark_adjust_dt */ 0.16f,
	/* dynamic_gamma_light_adjust_dt */ 0.16f,
	/* dynamic_gamma_contrast_adjust_dt */ 0.2f,
	/* dynamic_gamma_dark_threshold */ 0.0f,
	/* dynamic_gamma_light_threshold */ 0.05f,
	/* dynamic_gamma_bloom_scale */ 1.0f,
	/* dynamic_gamma_debug */ false,
	/* vision_distance */ 4.0f,
	/* vision_jitter_scale */ 1.0f,
	/* vision_noise_scale */ 1.0f,
	/* vision_scan_scale */ 1.0f,
	/* vision_scan_speed */ 1.0f,
	/* bloom_default_threshold */ 0.9f,
	/* selfibloomination_scale */ 0.75f,
	/* selfibloomination_to_bloom_amount */ 0.0f,
	/* selfibloomination_is_fogged */ false,
	/* depth_of_field_near_filter_box_factor */ 0.0f,
	/* depth_of_field_near_filter_max_factor */ 0.0f,
	/* depth_of_field_far_filter_box_factor */ 0.0f,
	/* depth_of_field_far_filter_max_factor */ 0.0f,
	/* colorbars */ false,
	/* LMO_ambient */ 1.0f,
	/* LMO_direct */ 1.0f,
	/* LMO_indirect */ 1.0f,
	/* LMO_specular */ 1.0f,
	/* lightmap_shadow_falloff_scale */ 2.0f,
	/* lightmap_shadow_cutoff_scale */ 1.0f,
	/* new_submission_interface */ true,
	/* line_width */ 1.0f,
	/* linear_gradients */ false,
	/* fog_atmospheric_auto_blend */ false,
	/* test_screen */ 0,
	/* test_screen_parameter0 */ 0.0f,
	/* test_screen_parameter1 */ 0.0f,
	/* test_screen_supablur_parameter0 */ 0.0f,
	/* test_screen_supablur_parameter1 */ 0.0f,
	/* test_screen_supablur_parameter2 */ 1.0f,
	/* test_screen_supablur_parameter3 */ 0.0f,
	/* test_screen_supablur_parameter4 */ 0.0f,
	/* solid_color_mode */ 0,
	/* solid_model_color */ { 1.0f, 1.0f, 0.0f, 0.0f },
	/* solid_structure_color */ { 1.0f, 0.0f, 1.0f, 0.0f },
	/* solid_structure_instanced_geometry_color */ { 1.0f, 0.0f, 1.0f, 0.0f },
	/* solid_sky_color */ { 1.0f, 0.0f, 0.0f, 1.0f },
	/* solid_decorator_model_color */ { 1.0f, 0.5f, 0.5f, 0.5f },
	/* solid_decorator_decal_color */ { 1.0f, 0.5f, 0.5f, 0.5f },
	/* solid_decorator_sprite_color */ { 1.0f, 0.5f, 0.5f, 0.5f },
	/* unknown298 */ { 1.0f, 0.5f, 0.5f, 0.5f },
	/* decorator_accuracy_min */ 0.4f,
	/* decorator_accuracy_max */ 2.0f,
	/* first_person_w_scale */ 0.15f,
	/* tessellation_scale */ 2,
	/* patchy_fog_alpha_modulate */ false,
	/* patchy_fog_force_100_percent */ false,
	/* fog_planar_separate_enabled */ true,
	/* force_specular */ false,
	/* fog_planar_give_a_shit */ true,
	/* rz_mode */ 0,
	/* rz_gradient_index */ 0,
	/* rz_amount */ 1.0f,
	/* rz_0 */ 0.0f,
	/* unknown2D0 */ 0.0f,
	/* rz_slope */ 0.0f,
	/* light_volume_debug */ false,
	/* light_volume_perspective_midpoints */ true,
	/* light_offset */ 0.0f,
	/* debug_fog_geometry */ false,
	/* decal_depth_bias */ -0.0001f,
	/* decal_depth_bias_slope_scale */ 0.0f,
};
s_stencilshadow_control_info stencilshadow_control =
{
	false, /* debug */
	true, /* debug_lights */
	true, /* debug_lights_gel */
	0, /* debug_text_mode */
	false, /* debug_hulls */
	true, /* debug_edges */
	1.0f, /* viewport_scale */
	true, /* lightmaps */
	0, /* lightmap_control */
	1.0f, /* lightmap_shadow_darkening */
	1.0f, /* lightmap_shadow_extrusion */
	true, /* lightmap_shadow_carmack_optimization */
	false, /* lightmap_force_non_bumped */
	true, /* scissor_enable */
	false, /* force_legacy */
	true, /* multisample_enable */
	1, /* unknown21 */
	true, /* shadow */
	false, /* shadow_view */
	1, /* shadow_mode */
	0, /* shadow_debug_cluster */
	true, /* shadow_multi_region */
	true, /* shadow_cyborg */
	true, /* carmack_optimization */
	true, /* carmack_reverse */
	false, /* back_projection */
	false, /* single_pass_vol */
	true, /* dsq */
	false, /* dsq_vis */
	true, /* isq */
	true, /* isq_sse */
	false, /* isq_point_debug */
	false, /* subcluster_debug */
	false, /* subcluster_freeze */
	true, /* subcluster_optimization */
	false, /* subcluster_all_visible */
	1.0f, /* overbright */
	1.0f, /* ambient_diffuse */
	0.5f, /* ambient_diffuse_bump */
	1.0f, /* ambient_diffuse_radiosity */
	1.0f, /* ambient_envmap */
	true, /* light_gel */
	false, /* light_n_dot_e_mask */
	1.0f, /* light_diffuse */
	true, /* light_diffuse_shadow */
	1, /* light_diffuse_mask_flags */
	true, /* light_diffuse_n_dot_l */
	1.0f, /* light_specular */
	true, /* light_specular_shadow */
	15, /* light_specular_mask_flags */
	true, /* light_specular_enable */
	1.0f, /* texture_diffuse */
	1.0f, /* texture_specular */
	0, /* texture_mode */
	0, /* stencil_mode */
	2, /* bump_mode */
	4, /* bump_aniso */
	false, /* bump_mode_debug */
	true, /* env_zge */
	true, /* env_brev */
	true, /* env_voltex */
	true, /* env_malice */
	false, /* pop_fix */
	0.1f, /* pop_fix_factor */
	{ 0, 0, 0, 0, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 128, 66, 0, 0, 128, 62, 0, 0, 128, 62, 0, 0, 128, 62, 0, 0, 0, 61, 0, 0, 128, 62, 0, 0, 128, 62, 0, 0, 128, 62, 0, 0, 0, 0, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 0, 64, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, /* unknown90 */
	0, /* radiosity_hack */
	true, /* radiosity_hack_shadow */
	0, /* shader_profile_mode */
	2, /* shader_profile_layer */
	true, /* objects_env_map_enabled */
	true, /* environment_env_map_enabled */
	40.0f, /* e3_clip_scale */
};
long g_rasterizer_window_stack_top = NONE;

rasterizer_scene_begin_parameters global_scene_parameters;
rasterizer_window_begin_parameters g_window_parameters_stack[2];
rasterizer_window_begin_parameters global_window_parameters;
rasterizer_frame_begin_parameters global_frame_parameters;
rasterizer_state global_rasterizer_state;
s_game_globals_rasterizer_data const *global_rasterizer_data = NULL;
s_rasterizer_globals rasterizer_globals;

/* ---------- public code */

void rasterizer_globals_initialize(void)
{
	rasterizer_globals.frame_index = 1;
	rasterizer_globals.clip_planes = rasterizer_clip_defaults;
	rasterizer_globals.refresh_rate = 60;
	rasterizer_globals.back_buffer_format = 21; /* D3DFMT_A8R8G8B8 */
	rasterizer_globals.depth_stencil_format = 75; /* D3DFMT_D24S8 */
	rasterizer_globals.display_mode = _rasterizer_display_mode_borderless;
	rasterizer_globals.widescreen = false;
	rasterizer_globals.unknown61 = true;
	rasterizer_globals.display_width = 800;
	rasterizer_globals.display_height = 600;
	rasterizer_globals.width = 800;
	rasterizer_globals.height = 600;
	rasterizer_globals.render_scale = 1.0f;
	rasterizer_globals.screen_bounds.x1 = 800;
	rasterizer_globals.screen_bounds.x0 = 0;
	rasterizer_globals.screen_bounds.y1 = 600;
	rasterizer_globals.screen_bounds.y0 = 0;
	rasterizer_globals.frame_bounds = rasterizer_globals.screen_bounds;
	rasterizer_globals.unknownC0 = 1.0f;
	rasterizer_globals.unknownC4 = 0.0f;
	rasterizer_globals.unknownC8 = 0.05f;
	rasterizer_globals.unknownCC = 1.0f;
	rasterizer_globals.device_lost = false;
	rasterizer_globals.unknownD5 = false;
	rasterizer_globals.unknownE0 = false;
}

void rasterizer_globals_set_bounds(long width, long height, long border_x, long border_y, long offset_x, long offset_y, real aspect_scale, real scale)
{
	rasterizer_globals.screen_bounds.x0 = 0;
	rasterizer_globals.screen_bounds.y0 = 0;
	rasterizer_globals.width = width;
	rasterizer_globals.height = height;
	rasterizer_globals.screen_bounds.x1 = (short)((real)width * scale);
	rasterizer_globals.screen_bounds.y1 = (short)((real)height * scale);
	rasterizer_globals.frame_bounds.x0 = rasterizer_globals.screen_bounds.x0 + border_x;
	rasterizer_globals.frame_bounds.x1 = rasterizer_globals.screen_bounds.x1 - border_x;
	rasterizer_globals.frame_bounds.y0 = rasterizer_globals.screen_bounds.y0 + border_y;
	rasterizer_globals.frame_bounds.y1 = rasterizer_globals.screen_bounds.y1 - border_y;
	rasterizer_globals.offset_x = offset_x;
	rasterizer_globals.offset_y = offset_y;
	rasterizer_globals.aspect_scale = aspect_scale;
}

/* Empty in the tools, which gave it its name. The game takes the scales of the hud from the height of the screen; NONE stands for the setting of the player. */
void rasterizer_globals_unused(long hud_size, long safe_area)
{
#ifndef TAG_BUILD
	long height = rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;

	if (safe_area == NONE)
	{
		safe_area = rasterizer_settings_get_safe_area();
	}

	if (hud_size == NONE)
	{
		hud_size = rasterizer_settings_get_hud_size();
	}

	new_hud_safe_area_offset = safe_area ? height * 0.05f : 0.0f;

	real scale = height / 960.0;

	new_hud_screen_scale = scale;

	switch (hud_size)
	{
	case 0:
		new_hud_scale = scale * 0.8f;
		break;

	case 1:
		new_hud_scale = scale * 0.9f;
		break;

	case 2:
		new_hud_scale = scale;
		break;

	default:
		new_hud_scale = scale * 0.8f;
		break;
	}
#endif
}

void rasterizer_set_bloom_quality(long bloom_quality)
{
	if (bloom_quality >= 0 && bloom_quality < 3)
	{
		rasterizer_globals.bloom_quality = bloom_quality;
	}
}

__int64 rasterizer_get_vblank_index(void)
{
	return rasterizer_globals.vblank_index;
}

long rasterizer_get_vblank_rate(void)
{
	return 60;
}

long rasterizer_get_target_width(void)
{
	return rasterizer_globals.width;
}

long rasterizer_get_target_height(void)
{
	return rasterizer_globals.height;
}

void rasterizer_get_screen_bounds(rectangle2d *screen_bounds)
{
	match_assert(THIS_FILE, 218, screen_bounds);
	*screen_bounds = rasterizer_globals.screen_bounds;
}

void rasterizer_get_frame_bounds(rectangle2d *frame_bounds)
{
	match_assert(THIS_FILE, 226, frame_bounds);
	*frame_bounds = rasterizer_globals.frame_bounds;
}

void rasterizer_get_z_planes(real *z_near, real *z_far)
{
	match_assert(THIS_FILE, 235, z_near && z_far);
	*z_near = rasterizer_globals.clip_planes.z_near;
	*z_far = rasterizer_globals.clip_planes.z_far;
}

bool rasterizer_get_is_pal(void)
{
	return false;
}

bool rasterizer_get_is_widescreen(void)
{
	if (game_is_available() && game_is_ui_shell())
	{
		return false;
	}
	return rasterizer_globals.widescreen;
}

void *rasterizer_get_default_bitmap_hardware_format(bitmap_data const *bitmap)
{
	void *hardware_format;

	match_assert(THIS_FILE, 267, bitmap);
	switch (bitmap->type)
	{
	default:
		match_unreachable(THIS_FILE, 272);
		do { } while (0); // falls through
	case _bitmap_type_2d:
		hardware_format = rasterizer_globals.default_2d_bitmap_hardware_format;
		break;
	case _bitmap_type_3d:
		hardware_format = rasterizer_globals.default_3d_bitmap_hardware_format;
		break;
	case _bitmap_type_cube_map:
		hardware_format = rasterizer_globals.default_cm_bitmap_hardware_format;
		break;
	}
	return hardware_format;
}

bool rasterizer_screenshot_in_progress(void)
{
	return IN_RANGE_INCLUSIVE(global_frame_parameters.frame_type, _render_frame_screenshot, _render_frame_screenshot_page_no_bloom);
}

bool rasterizer_multiple_page_screenshot_in_progress(void)
{
	return IN_RANGE_INCLUSIVE(global_frame_parameters.frame_type, _render_frame_screenshot_page, _render_frame_screenshot_page_no_bloom);
}

real rasterizer_screenshot_mipmap_lod_bias(void)
{
	return rasterizer_screenshot_in_progress() ? screenshot_mipmap_lod_bias() : 0.0f;
}

double rasterizer_time_get(void)
{
	return global_frame_parameters.time;
}

#pragma intrinsic(fmod)

real rasterizer_time_get_cyclic(real phase, real period)
{
	real cycle = global_frame_parameters.time;

	if (period > 0.0f)
	{
		double periods = (phase + global_frame_parameters.time) / period;
		cycle = fmod(periods, 1.0);
	}
	match_assert(THIS_FILE, 335, cycle>=0.0f && cycle<=1.0f);
	return cycle;
}

#ifdef TAG_BUILD
/* stands in for the one of main/main_screenshot.cpp, which the tools do not have */
real screenshot_mipmap_lod_bias(void)
{
	return 0.0f;
}
#endif
