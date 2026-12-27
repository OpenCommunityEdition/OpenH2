/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "main/main_screenshot.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/render.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\rasterizer_globals.cpp"

/* ---------- globals */

rasterizer_clip_planes rasterizer_clip_defaults = { 0.015625f, 1024.0f };
s_rasterizer_debug_options rasterizer_debug_options =
{
	false, /* floating_point_zbuffer */
	false, /* allow_lazy_swap */
#ifdef TAG_BUILD
	0, /* vblank_interval */
	0, /* flicker_filter */
	false, /* soft_display_filter */
#else
	1, /* vblank_interval */
	3, /* flicker_filter */
	true, /* soft_display_filter */
#endif
	{ 0 }, /* unknown9 */
	0, /* stats */
	0, /* mode */
	{ 255, 255 }, /* unknown12 */
	false, /* wireframe */
	1.0f, /* gamma_power */
	{ 0 }, /* unknown1C */
	NONE, /* debug_model_lod */
	false, /* debug_transparents */
	false, /* debug_meter_shader */
	true, /* models */
#ifdef TAG_BUILD
	false, /* model_transparents */
	true, /* draw_first_person_weapon_first */
	false, /* stencil_mask */
	true, /* environment */
	false, /* decals */
	false, /* water */
	false, /* lens_flares */
	0, /* lens_flares_dof_region */
	false, /* dynamic_unlit_geometry */
	false, /* dynamic_lit_geometry */
	true, /* draw_dynamic_screen_geometry */
	false, /* draw_hud_motion_sensor */
	false, /* detail_objects */
	true, /* debug_geometry */
	false, /* debug_geometry_multipass */
	true, /* fog_atmosphere */
	false, /* fog_plane */
	false, /* bump_mapping */
#else
	true, /* model_transparents */
	true, /* draw_first_person_weapon_first */
	true, /* stencil_mask */
	true, /* environment */
	true, /* decals */
	true, /* water */
	true, /* lens_flares */
	0, /* lens_flares_dof_region */
	true, /* dynamic_unlit_geometry */
	true, /* dynamic_lit_geometry */
	true, /* draw_dynamic_screen_geometry */
	true, /* draw_hud_motion_sensor */
	true, /* detail_objects */
	true, /* debug_geometry */
	false, /* debug_geometry_multipass */
	true, /* fog_atmosphere */
	true, /* fog_plane */
	true, /* bump_mapping */
#endif
	1.0f, /* lightmap_ambient */
	0, /* _lightmap_mode */
	0, /* pad3 */
	0, /* taco_salad */
	0, /* anisotropic_binormal */
#ifdef TAG_BUILD
	false, /* lightmap_incident_radiosity */
	true, /* lightmap_filtering */
	0.0f, /* model_lighting_ambient */
	true, /* environment_alpha_testing */
	false, /* environment_specular_mask */
	false, /* shadows_convolution */
	false, /* shadows_debug */
	false, /* water_mipmapping */
	false, /* active_camouflage */
	false, /* active_camouflage_multipass */
	false, /* plasma_energy */
	false, /* lens_flares_occlusion */
	false, /* lens_flares_occlusion_debug */
	false, /* ray_of_buddha */
	true, /* lens_flares_occluded_by_active_camo */
	false, /* screen_flashes */
	false, /* screen_effects */
#else
	true, /* lightmap_incident_radiosity */
	true, /* lightmap_filtering */
	0.0f, /* model_lighting_ambient */
	true, /* environment_alpha_testing */
	true, /* environment_specular_mask */
	true, /* shadows_convolution */
	false, /* shadows_debug */
	false, /* water_mipmapping */
	true, /* active_camouflage */
	true, /* active_camouflage_multipass */
	true, /* plasma_energy */
	true, /* lens_flares_occlusion */
	false, /* lens_flares_occlusion_debug */
	true, /* ray_of_buddha */
	true, /* lens_flares_occluded_by_active_camo */
	true, /* screen_flashes */
	true, /* screen_effects */
#endif
	false, /* DXTC_noise */
	false, /* profile_log */
	0.4f, /* detail_objects_offset_multiplier */
	false, /* decal_flush_on_create */
	8, /* decal_z_bias */
	true, /* decal_z_offset_slopescale_enabled */
	-200.0f, /* decal_z_offset */
	0.0f, /* decal_z_slopescale */
	0.00390625f, /* decal_z_geometry_offset */
	0, /* decal_debug_draw_grid */
	false, /* safe_frame_bounds */
#ifdef TAG_BUILD
	true, /* zsprites */
	false, /* filthy_decal_fog_hack */
#else
	false, /* zsprites */
	true, /* filthy_decal_fog_hack */
#endif
	true, /* smart */
	false, /* splitscreen_VB_optimization */
	false, /* counters_enabled */
	false, /* markers_enabled */
	false, /* profile_print_locks */
	0.0f, /* profile_objectlock_time */
	1.0f, /* pad3_scale */
	0.0f, /* pad_thai */
	0.0f, /* f0 */
	0.0f, /* f1 */
	0.0f, /* f2 */
	0.0f, /* f3 */
	0.0f, /* f4 */
	0.0f, /* f5 */
	1.0f, /* g0 */
	1.0f, /* g1 */
	1.0f, /* g2 */
	1.0f, /* g3 */
	1.0f, /* g4 */
	1.0f, /* g5 */
	1.0f, /* g6 */
	1.0f, /* g7 */
	1.0f, /* g8 */
	1.0f, /* g9 */
	1.0f, /* g10 */
	1.0f, /* g11 */
	{ 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63, 0, 0, 128, 63 }, /* unknownD8 */
	false, /* frame_dump */
	0, /* unknown129 */
	false, /* transparent_pixel_counter */
	0, /* debug_view */
	NULL, /* debug_bitmap */
	0, /* pad4 */
	true, /* shaders */
	false, /* karma_events */
	false, /* karma_events_detailed */
	false, /* tiny */
	0, /* busywork */
	false, /* wbuffer_clip_enable */
	false, /* far_clip_nudge */
	true, /* shader_submit_unified */
	false, /* shader_submit_unified_safe */
	false, /* shader_submit_unified_super_safe */
	false, /* shader_submit_force_extern_refresh */
	true, /* sort */
	NONE, /* sort_force_layer */
	NONE, /* sort_force_order */
#ifdef TAG_BUILD
	false, /* shadow_buffer_use_offsets */
#else
	true, /* shadow_buffer_use_offsets */
#endif
	550.0f, /* shadow_buffer_z_offset */
	2.0f, /* shadow_buffer_z_slope */
	550.0f, /* shadow_buffer_env_z_offset */
	2.0f, /* shadow_buffer_env_z_slope */
#ifdef TAG_BUILD
	0.0f, /* shadow_buffer_blur */
#else
	0.75f, /* shadow_buffer_blur */
#endif
	false, /* shadow_buffer_cinematic_debug */
	3.0f, /* shadow_buffer_lod_resolution_area_scale */
	0.125f, /* shadow_buffer_lod_resolution_light_bias_scale */
	128.0f, /* shadow_buffer_lod_resolution_minimum */
	1.0f, /* shadow_buffer_lod_samples_area_scale */
	1.0f, /* shadow_buffer_lod_samples_light_bias_scale */
	false, /* shadow_buffer_debug */
	0, /* dynamic_gamma_mode */
	0.8f, /* dynamic_gamma_bias */
	0.7f, /* dynamic_gamma_dark_clamp */
	0.0f, /* dynamic_gamma_light_clamp */
	0.16f, /* dynamic_gamma_dark_adjust_dt */
	0.16f, /* dynamic_gamma_light_adjust_dt */
	0.2f, /* dynamic_gamma_contrast_adjust_dt */
	0.0f, /* dynamic_gamma_dark_threshold */
#ifdef TAG_BUILD
	0.05f, /* dynamic_gamma_light_threshold */
	1.0f, /* dynamic_gamma_bloom_scale */
	false, /* dynamic_gamma_debug */
	4.0f, /* vision_distance */
	1.0f, /* vision_jitter_scale */
	1.0f, /* vision_noise_scale */
	1.0f, /* vision_scan_scale */
	1.0f, /* vision_scan_speed */
	0.66f, /* bloom_default_threshold */
#else
	0.01f, /* dynamic_gamma_light_threshold */
	1.0f, /* dynamic_gamma_bloom_scale */
	false, /* dynamic_gamma_debug */
	8.0f, /* vision_distance */
	0.1f, /* vision_jitter_scale */
	1.0f, /* vision_noise_scale */
	1.0f, /* vision_scan_scale */
	1.0f, /* vision_scan_speed */
	0.9f, /* bloom_default_threshold */
#endif
	0.25f, /* selfibloomination_scale */
	0.0f, /* selfibloomination_to_bloom_amount */
	false, /* selfibloomination_is_fogged */
	0.0f, /* depth_of_field_near_filter_box_factor */
	0.0f, /* depth_of_field_near_filter_max_factor */
	0.0f, /* depth_of_field_far_filter_box_factor */
	0.0f, /* depth_of_field_far_filter_max_factor */
	false, /* colorbars */
	1.0f, /* LMO_ambient */
	1.0f, /* LMO_direct */
	1.0f, /* LMO_indirect */
	1.0f, /* LMO_specular */
	2.0f, /* lightmap_shadow_falloff_scale */
	1.0f, /* lightmap_shadow_cutoff_scale */
	true, /* new_submission_interface */
	1.0f, /* line_width */
	false, /* linear_gradients */
	false, /* fog_atmospheric_auto_blend */
	0, /* test_screen */
	0.0f, /* test_screen_parameter0 */
	0.0f, /* test_screen_parameter1 */
	0.0f, /* test_screen_supablur_parameter0 */
	0.0f, /* test_screen_supablur_parameter1 */
	1.0f, /* test_screen_supablur_parameter2 */
	0.0f, /* test_screen_supablur_parameter3 */
	0.0f, /* test_screen_supablur_parameter4 */
	0, /* solid_color_mode */
	{ 1.0f, 1.0f, 0.0f, 0.0f }, /* solid_model_color */
	{ 1.0f, 0.0f, 1.0f, 0.0f }, /* solid_structure_color */
	{ 1.0f, 0.0f, 1.0f, 0.0f }, /* solid_structure_instanced_geometry_color */
	{ 1.0f, 0.0f, 0.0f, 1.0f }, /* solid_sky_color */
	{ 1.0f, 0.5f, 0.5f, 0.5f }, /* solid_decorator_model_color */
	{ 1.0f, 0.5f, 0.5f, 0.5f }, /* solid_decorator_decal_color */
	{ 1.0f, 0.5f, 0.5f, 0.5f }, /* solid_decorator_sprite_color */
	{ 0, 0, 128, 63, 0, 0, 0, 63, 0, 0, 0, 63, 0, 0, 0, 63 }, /* unknown298 */
	0.4f, /* decorator_accuracy_min */
	2.0f, /* decorator_accuracy_max */
	0.15f, /* first_person_w_scale */
	2, /* tessellation_scale */
	false, /* patchy_fog_alpha_modulate */
	false, /* patchy_fog_force_100_percent */
	true, /* fog_planar_separate_enabled */
	false, /* force_specular */
	true, /* fog_planar_give_a_shit */
	0, /* rz_mode */
	0, /* rz_gradient_index */
	1.0f, /* rz_amount */
	0.0f, /* rz_0 */
	{ 0 }, /* unknown2D0 */
	0.0f, /* rz_slope */
	false, /* light_volume_debug */
	true, /* light_volume_perspective_midpoints */
	0.0f, /* light_offset */
	false, /* debug_fog_geometry */
	{ 0 }, /* unknown2E1 */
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
	if (rasterizer_globals.vblank_rate == 0)
	{
		rasterizer_globals.vblank_rate = 60;
	}
}

void rasterizer_globals_set_bounds(long x, long y, real scale)
{
	rasterizer_globals.screen_bounds.x0 = 0;
	rasterizer_globals.screen_bounds.y0 = 0;
	rasterizer_globals.screen_bounds.x1 = (short)((real)RASTERIZER_TARGET_WIDTH * scale);
	rasterizer_globals.screen_bounds.y1 = (short)((real)RASTERIZER_TARGET_HEIGHT * scale);
	rasterizer_globals.frame_bounds.x0 = rasterizer_globals.screen_bounds.x0 + x;
	rasterizer_globals.frame_bounds.x1 = rasterizer_globals.screen_bounds.x1 - x;
	rasterizer_globals.frame_bounds.y0 = rasterizer_globals.screen_bounds.y0 + y;
	rasterizer_globals.frame_bounds.y1 = rasterizer_globals.screen_bounds.y1 - y;
}

__int64 rasterizer_get_vblank_index(void)
{
	return rasterizer_globals.vblank_index;
}

long rasterizer_get_vblank_rate(void)
{
	return rasterizer_globals.vblank_rate;
}

void rasterizer_get_screen_bounds(rectangle2d *screen_bounds)
{
	match_assert(THIS_FILE, 101, screen_bounds);
	*screen_bounds = rasterizer_globals.screen_bounds;
}

void rasterizer_get_frame_bounds(rectangle2d *frame_bounds)
{
	match_assert(THIS_FILE, 109, frame_bounds);
	*frame_bounds = rasterizer_globals.frame_bounds;
}

void rasterizer_get_z_planes(real *z_near, real *z_far)
{
	match_assert(THIS_FILE, 118, z_near && z_far);
	*z_near = rasterizer_globals.clip_planes.z_near;
	*z_far = rasterizer_globals.clip_planes.z_far;
}

bool rasterizer_get_is_pal(void)
{
	return rasterizer_globals.pal;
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

	match_assert(THIS_FILE, 146, bitmap);
	switch (bitmap->type)
	{
	default:
		match_unreachable(THIS_FILE, 151);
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

real rasterizer_time_get_cyclic(real phase, real period)
{
	real cycle = global_frame_parameters.time;

	if (period > 0.0f)
	{
		double periods = (phase + global_frame_parameters.time) / period;
		cycle = fmod(periods, 1.0);
	}
	match_assert(THIS_FILE, 212, cycle>=0.0f && cycle<=1.0f);
	return cycle;
}
