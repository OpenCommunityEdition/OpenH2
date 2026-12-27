/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_globals.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\rasterizer_globals.cpp"

/* ---------- globals */

rasterizer_clip_planes rasterizer_clip_defaults = { 0.015625f, 1024.0f };
#ifdef _XBOX
struct rasterizer_debug_options rasterizer_debug_options =
{
	false, /* floating_point_zbuffer */
	2, /* vblank_interval */
	1, /* flicker_filter */
	false, /* soft_display_filter */
	{ 0 }, /* unknown9 */
	0, /* stats */
	0, /* mode */
	{ 255, 255 }, /* unknown12 */
	false, /* wireframe_enabled */
	NONE, /* debug_model_lod */
	false, /* debug_transparents */
	false, /* debug_meter_shader */
	true, /* models */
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
	1.0f, /* lightmap_ambient */
	0, /* _lightmap_mode */
	0, /* pad3 */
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
	true, /* screen_flashes */
	true, /* screen_effects */
	false, /* DXTC_noise */
	false, /* secondary_render_target_debug */
	false, /* profile_log */
	0.4f, /* detail_objects_offset_multiplier */
	8, /* zbias */
	0.00390625f, /* zoffset */
	false, /* safe_frame_bounds */
	false, /* zsprites */
	true, /* filthy_decal_fog_hack */
	true, /* smart */
	false, /* splitscreen_VB_optimization */
	false, /* counters_enabled */
	false, /* markers_enabled */
	false, /* profile_print_locks */
	0.0f, /* profile_objectlock_time */
	1.0f, /* pad3_scale */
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
	{ 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f }, /* unknownB4 */
	false, /* frame_dump */
	0, /* unknown105 */
	false, /* transparent_pixel_counter */
	0, /* debug_view */
	NULL, /* debug_bitmap */
	0, /* pad4 */
	true, /* shaders */
	true, /* karma_events */
	false, /* karma_events_detailed */
	false, /* tiny */
	0, /* busywork */
	false, /* wbuffer_clip_enable */
	false, /* far_clip_nudge */
};
#else
struct rasterizer_debug_options rasterizer_debug_options =
{
	false, /* floating_point_zbuffer */
	0, /* vblank_interval */
	0, /* flicker_filter */
	false, /* soft_display_filter */
	{ 0 }, /* unknown9 */
	0, /* stats */
	0, /* mode */
	{ 255, 255 }, /* unknown12 */
	false, /* wireframe_enabled */
	NONE, /* debug_model_lod */
	false, /* debug_transparents */
	false, /* debug_meter_shader */
	true, /* models */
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
	1.0f, /* lightmap_ambient */
	0, /* _lightmap_mode */
	0, /* pad3 */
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
	false, /* screen_flashes */
	false, /* screen_effects */
	false, /* DXTC_noise */
	false, /* secondary_render_target_debug */
	false, /* profile_log */
	0.4f, /* detail_objects_offset_multiplier */
	8, /* zbias */
	0.00390625f, /* zoffset */
	false, /* safe_frame_bounds */
	true, /* zsprites */
	false, /* filthy_decal_fog_hack */
	true, /* smart */
	false, /* splitscreen_VB_optimization */
	false, /* counters_enabled */
	false, /* markers_enabled */
	false, /* profile_print_locks */
	0.0f, /* profile_objectlock_time */
	1.0f, /* pad3_scale */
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
	{ 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f }, /* unknownB4 */
	false, /* frame_dump */
	0, /* unknown105 */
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
};
#endif
stencilshadow_control_info stencilshadow_control =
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
	0.4f, /* lightmap_shadow_darkening */
	3.0f, /* lightmap_shadow_extrusion */
	true, /* lightmap_shadow_carmack_optimization */
	true, /* lightmap_force_non_bumped */
	false, /* unknown1e */
	true, /* unknown1f */
	true, /* scissor_enable */
	true, /* shadow */
	false, /* shadow_view */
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
	false, /* bloom */
	false, /* bloom_lights_always_bloom */
	1.0f, /* bloom_diffuse */
	1.0f, /* bloom_specular */
	1.0f, /* bloom_emissive */
	0, /* bloom_mode */
	0, /* bloom_point_sprites */
	64.0f, /* bloom_point_sprite_size */
	0.25f, /* bloom_red */
	0.25f, /* bloom_green */
	0.25f, /* bloom_blue */
	0.03125f, /* bloom_persistence_bias */
	0.25f, /* bloom_persistence_red */
	0.25f, /* bloom_persistence_green */
	0.25f, /* bloom_persistence_blue */
	0, /* bloom_composite_mode */
	1.0f, /* bloom_alpha_factor */
	1.0f, /* bloom_blur_amount */
	2.0f, /* bloom_diffuse_texture_response */
	0, /* bloom_diffuse_texture_mode */
	0, /* bloom_diffuse_fresnel_mode */
	0, /* bloom_specular_texture_mode */
	0, /* bloom_specular_fresnel_mode */
	false, /* bloom2 */
	0, /* radiosity_hack */
	true, /* radiosity_hack_shadow */
};

rasterizer_scene_begin_parameters global_scene_parameters;
rasterizer_window_begin_parameters global_window_parameters;
rasterizer_frame_begin_parameters global_frame_parameters;
rasterizer_state global_rasterizer_state;
s_game_globals_rasterizer_data const *global_rasterizer_data = NULL;
s_rasterizer_globals rasterizer_globals;

/* ---------- public code */

__int64 rasterizer_get_vblank_index(void)
{
	return rasterizer_globals.vblank_index;
}

void rasterizer_get_screen_bounds(rectangle2d *screen_bounds)
{
	match_assert(THIS_FILE, 52, screen_bounds);
	*screen_bounds = rasterizer_globals.screen_bounds;
}

void rasterizer_get_frame_bounds(rectangle2d *frame_bounds)
{
	match_assert(THIS_FILE, 60, frame_bounds);
	*frame_bounds = rasterizer_globals.frame_bounds;
}

void rasterizer_get_z_planes(real *z_near, real *z_far)
{
	match_assert(THIS_FILE, 69, z_near && z_far);
	*z_near = rasterizer_globals.clip_planes.z_near;
	*z_far = rasterizer_globals.clip_planes.z_far;
}

bool rasterizer_get_bloom_enabled(void)
{
	bool result = false;

#ifdef _XBOX
	result = stencilshadow_control.bloom;
#endif
	return result;
}

void *rasterizer_get_default_bitmap_hardware_format(bitmap_data const *bitmap)
{
	void *hardware_format;

	match_assert(THIS_FILE, 92, bitmap);
	switch (bitmap->type)
	{
	case _bitmap_type_2d:
		hardware_format = rasterizer_globals.default_2d_bitmap_hardware_format;
		break;
	case _bitmap_type_3d:
		hardware_format = rasterizer_globals.default_3d_bitmap_hardware_format;
		break;
	case _bitmap_type_cube_map:
		hardware_format = rasterizer_globals.default_cm_bitmap_hardware_format;
		break;
	default:
		match_unreachable(THIS_FILE, 106);
	}
	return hardware_format;
}
