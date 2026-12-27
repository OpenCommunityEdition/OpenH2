#ifndef __RASTERIZER_GLOBALS_H__
#define __RASTERIZER_GLOBALS_H__
#pragma once

/* ---------- headers */

#include "math/integer_math.h"
#include "cseries/cseries.h"
#include "math/color_math.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render_cameras.h"
#include "render/render_screen_flash.h"
#include "scenario/scenario_fog.h"

/* ---------- constants */

enum
{
	RASTERIZER_TARGET_WIDTH = 640,
	RASTERIZER_TARGET_HEIGHT = 480
};

/* s_stencilshadow_control_info.shader_profile_mode */
enum
{
	_shader_profile_mode_none = 0,
	_shader_profile_mode_level_of_detail,
	_shader_profile_mode_pass_count,
	_shader_profile_mode_instruction_count,
	_shader_profile_mode_overdraw,
	_shader_profile_mode_overdraw_z,
	_shader_profile_mode_layers_overdraw,
	_shader_profile_mode_layers_overdraw_z
};

/* s_stencilshadow_control_info.shadow_mode */
enum
{
	_shadow_mode_shadow_buffer = 1
};

/* ---------- forward declarations */

struct bitmap_data;
struct light_definition;
struct s_model_skinning;
struct shader_extern_info;
struct s_game_globals_rasterizer_data;

/* ---------- types */

struct s_stencilshadow_control_info
{
	bool debug;
	bool debug_lights;
	bool debug_lights_gel;
	short debug_text_mode;
	bool debug_hulls;
	bool debug_edges;
	real viewport_scale;
	bool lightmaps;
	long lightmap_control;
	real lightmap_shadow_darkening;
	real lightmap_shadow_extrusion;
	bool lightmap_shadow_carmack_optimization;
	bool lightmap_force_non_bumped;
	bool scissor_enable;
	bool force_legacy;
	bool multisample_enable;
	byte unknown21; /* 0x21 */
	bool shadow;
	bool shadow_view;
	long shadow_mode;
	long shadow_debug_cluster;
	bool shadow_multi_region;
	bool shadow_cyborg;
	bool carmack_optimization;
	bool carmack_reverse;
	bool back_projection;
	bool single_pass_vol;
	bool dsq;
	bool dsq_vis;
	bool isq;
	bool isq_sse;
	bool isq_point_debug;
	bool subcluster_debug;
	bool subcluster_freeze;
	bool subcluster_optimization;
	bool subcluster_all_visible;
	real overbright;
	real ambient_diffuse;
	real ambient_diffuse_bump;
	real ambient_diffuse_radiosity;
	real ambient_envmap;
	bool light_gel;
	bool light_n_dot_e_mask;
	real light_diffuse;
	bool light_diffuse_shadow;
	long light_diffuse_mask_flags;
	bool light_diffuse_n_dot_l;
	real light_specular;
	bool light_specular_shadow;
	long light_specular_mask_flags;
	bool light_specular_enable;
	real texture_diffuse;
	real texture_specular;
	short texture_mode;
	short stencil_mode;
	short bump_mode;
	short bump_aniso;
	bool bump_mode_debug;
	bool env_zge;
	bool env_brev;
	bool env_voltex;
	bool env_malice;
	bool pop_fix;
	real pop_fix_factor;
	byte unknown90[0x5A]; /* 0x90 */
	short radiosity_hack;
	bool radiosity_hack_shadow;
	long shader_profile_mode;
	long shader_profile_layer;
	bool objects_env_map_enabled;
	bool environment_env_map_enabled;
	real e3_clip_scale;
};

/* s_rasterizer_debug_options.lens_flares_dof_region: the pass that draws the lens flares when there is depth of field */
enum
{
	_lens_flares_dof_region_near = 1,
	_lens_flares_dof_region_far
};

struct s_rasterizer_debug_options
{
	short vblank_interval;
	long flicker_filter;
	bool soft_display_filter;
	byte unknown9[0x5]; /* 0x09 */
	short stats;
	short mode;
	byte unknown12[0x2]; /* 0x12 */
	bool wireframe_enabled;
	real gamma_power;
	byte unknown1C[0x2]; /* 0x1C */
	short debug_model_lod;
	bool debug_transparents;
	bool debug_meter_shader;
	bool models;
	bool model_transparents;
	bool draw_first_person_weapon_first;
	bool stencil_mask;
	bool environment;
	bool decals;
	bool water;
	bool lens_flares;
	short lens_flares_dof_region;
	bool dynamic_unlit_geometry;
	bool dynamic_lit_geometry;
	bool draw_dynamic_screen_geometry;
	bool draw_hud_motion_sensor;
	bool detail_objects;
	bool debug_geometry;
	bool debug_geometry_multipass;
	bool fog_atmosphere;
	bool fog_plane;
	bool bump_mapping;
	real lightmap_ambient;
	short _lightmap_mode;
	short pad3;
	short taco_salad;
	short anisotropic_binormal;
	bool lightmap_incident_radiosity;
	bool lightmap_filtering;
	real model_lighting_ambient;
	bool environment_alpha_testing;
	bool environment_specular_mask;
	bool shadows_convolution;
	bool shadows_debug;
	bool water_mipmapping;
	bool active_camouflage;
	bool active_camouflage_multipass;
	bool plasma_energy;
	bool lens_flares_occlusion;
	bool lens_flares_occlusion_debug;
	bool ray_of_buddha;
	bool lens_flares_occluded_by_active_camo;
	bool screen_flashes;
	bool screen_effects;
	bool DXTC_noise;
	bool profile_log;
	real detail_objects_offset_multiplier;
	bool decal_flush_on_create;
	long decal_z_bias;
	bool decal_z_offset_slopescale_enabled;
	real decal_z_offset;
	real decal_z_slopescale;
	real decal_z_geometry_offset;
	long decal_debug_draw_grid;
	bool safe_frame_bounds;
	bool zsprites;
	bool filthy_decal_fog_hack;
	bool smart;
	bool splitscreen_VB_optimization;
	bool counters_enabled;
	bool markers_enabled;
	bool profile_print_locks;
	real profile_objectlock_time;
	real pad3_scale;
	real pad_thai;
	real f0;
	real f1;
	real f2;
	real f3;
	real f4;
	real f5;
	real g0;
	real g1;
	real g2;
	real g3;
	real g4;
	real g5;
	real g6;
	real g7;
	real g8;
	real g9;
	real g10;
	real g11;
	byte unknownD8[0x50]; /* 0xD8 */
	bool frame_dump;
	byte unknown129; /* 0x129 */
	bool transparent_pixel_counter;
	long debug_view;

	/* Drawn on the screen by texture_cache_debug_render. */
	bitmap_data *debug_bitmap;

	short pad4;
	bool shaders;
	bool karma_events;
	bool karma_events_detailed;
	bool tiny;
	long busywork;
	bool wbuffer_clip_enable;
	bool far_clip_nudge;
	bool shader_submit_unified;
	bool shader_submit_unified_safe;
	bool shader_submit_unified_super_safe;
	bool shader_submit_force_extern_refresh;
	bool sort;
	short sort_force_layer;
	short sort_force_order;
	bool shadow_buffer_use_offsets;
	real shadow_buffer_z_offset;
	real shadow_buffer_z_slope;
	real shadow_buffer_env_z_offset;
	real shadow_buffer_env_z_slope;
	real shadow_buffer_blur;
	bool shadow_buffer_cinematic_debug;
	real shadow_buffer_lod_resolution_area_scale;
	real shadow_buffer_lod_resolution_light_bias_scale;
	real shadow_buffer_lod_resolution_minimum;
	real shadow_buffer_lod_samples_area_scale;
	real shadow_buffer_lod_samples_light_bias_scale;
	bool shadow_buffer_debug;
	short dynamic_gamma_mode;
	real dynamic_gamma_bias;
	real dynamic_gamma_dark_clamp;
	real dynamic_gamma_light_clamp;
	real dynamic_gamma_dark_adjust_dt;
	real dynamic_gamma_light_adjust_dt;
	real dynamic_gamma_contrast_adjust_dt;
	real dynamic_gamma_dark_threshold;
	real dynamic_gamma_light_threshold;
	real dynamic_gamma_bloom_scale;
	bool dynamic_gamma_debug;
	real vision_distance;
	real vision_jitter_scale;
	real vision_noise_scale;
	real vision_scan_scale;
	real vision_scan_speed;
	real bloom_default_threshold;
	real selfibloomination_scale;
	real selfibloomination_to_bloom_amount;
	bool selfibloomination_is_fogged;
	real depth_of_field_near_filter_box_factor;
	real depth_of_field_near_filter_max_factor;
	real depth_of_field_far_filter_box_factor;
	real depth_of_field_far_filter_max_factor;
	bool colorbars;
	real LMO_ambient;
	real LMO_direct;
	real LMO_indirect;
	real LMO_specular;
	real lightmap_shadow_falloff_scale;
	real lightmap_shadow_cutoff_scale;
	bool new_submission_interface;
	real line_width;
	bool linear_gradients;
	bool fog_atmospheric_auto_blend;
	long test_screen;
	real test_screen_parameter0;
	real test_screen_parameter1;
	real test_screen_supablur_parameter0;
	real test_screen_supablur_parameter1;
	real test_screen_supablur_parameter2;
	real test_screen_supablur_parameter3;
	real test_screen_supablur_parameter4;
	long solid_color_mode;
	real_argb_color solid_model_color;
	real_argb_color solid_structure_color;
	real_argb_color solid_structure_instanced_geometry_color;
	real_argb_color solid_sky_color;
	real_argb_color solid_decorator_model_color;
	real_argb_color solid_decorator_decal_color;
	real_argb_color solid_decorator_sprite_color;
	real_argb_color unknown298; /* 0x298 */
	real decorator_accuracy_min;
	real decorator_accuracy_max;
	real first_person_w_scale;
	long tessellation_scale;
	bool patchy_fog_alpha_modulate;
	bool patchy_fog_force_100_percent;
	bool fog_planar_separate_enabled;
	bool force_specular;
	bool fog_planar_give_a_shit;
	long rz_mode;
	long rz_gradient_index;
	real rz_amount;
	real rz_0;
	real unknown2D0; /* 0x2D0 */
	real rz_slope;
	bool light_volume_debug;
	bool light_volume_perspective_midpoints;
	real light_offset;
	bool debug_fog_geometry;
	real decal_depth_bias;
	real decal_depth_bias_slope_scale;
};

struct render_screen_effect
{
	long type;
	real intensity;
};

struct rasterizer_window_begin_parameters
{
	short window_index;
	short rasterizer_target;
	short mirror_index;
	bool has_mirror;
	bool is_texture_camera;
	short clear_mode;
	real_rgb_color clear_color;
	render_camera camera;
	render_projection projection;
	s_render_fog fog;
	bool fog_valid;
	render_screen_flash screen_flash;
	render_screen_effect screen_effect;
	class c_rasterizer_autoexposure_settings *autoexposure_settings;
	bool vision_mode;
};

struct rasterizer_light_constants
{
	real_point3d position;
	real position_w;
	real_point3d specular_position;
	real specular_position_w;
	real_plane3d gel_x;
	real_plane3d gel_y;
	real_plane3d falloff;
	real_plane3d cutoff;
	real_rgb_color diffuse_color;
	real diffuse_color_alpha;
	real_rgb_color specular_color;
	real specular_color_alpha;
	real_vector4d unknown80; /* 0x80 */
};

struct rasterizer_light_state
{
	bool valid;
	char const *debug_name;
	light_definition const *definition;
	short type;
	long attached_object_index;
	bool bounding_sphere_valid;
	long unknown18[24]; /* 0x18 */
	real_point3d bounding_center;
	real bounding_radius;
	real_rgb_color diffuse_color;
	real_rgb_color specular_color;
	real brightness;
	real unknownA4; /* 0xA4 */
	real_rectangle3d projected_bounds;
	union
	{
		real_vector4d vertex_shader_constants[9];
		rasterizer_light_constants constants;
	};
	real_vector4d shadow_buffer_xform_x;
	real_vector4d shadow_buffer_xform_y;
	long overbrighten_scale;
	real shadow_fade;
	real shadow_quality_fade;
	real diffuse_scale;
	real specular_scale;
	real shadow_tap_fade;
	bool cast_shadows;
	bool unknown189; /* 0x189 */
	bool rendering_lightmap_shadows;

	/* Written by rasterizer_xbox_shadowbuffer.cpp. */
	byte importance;
};

struct rasterizer_state
{
	long current_render_layer;
	long layer_target;
	long rasterizer_target;
	rasterizer_light_state light;
	byte unknown198[0x10]; /* 0x198 */
	shader_extern_info const *extern_info;
	s_model_skinning const *model_skinning;
	long lightmap_bitmap_index;
	long shader_specular_type;
	long shader_lightmap_type;
	real shader_lightmap_specular_brightness;
	real shader_lightmap_ambient_bias;
	bool transparent_node_names_enabled;
	bool selfibloomination;
	bool rendering_active_camo;
	bool first_person;
	bool light_rendering_shader;
	long convolution_targets[2];
	real shader_depth_bias;
	real shader_slope_scale_depth_bias;
	real shader_pass_depth_bias;
	real shader_pass_slope_scale_depth_bias;
};

struct rasterizer_clip_planes
{
	real z_near;
	real z_far;
};

struct rasterizer_device_parameters
{
	short vblank_interval;
	long flicker_filter;
	bool soft_display_filter;
};

/* s_rasterizer_globals.display_mode */
enum
{
	_rasterizer_display_mode_fullscreen = 0,
	_rasterizer_display_mode_windowed,
	_rasterizer_display_mode_borderless
};

/* Textures that are drawn once while a map loads, so that they are in video memory when they are needed. */
struct s_rasterizer_texture_preload_queue
{
	bitmap_data *bitmaps[1024];
	long first_index;
	long count;
};

struct s_rasterizer_globals
{
	bool initialized;
	bool use_d3d9_ex;
	long (__stdcall *Direct3DCreate9Ex)(unsigned int sdk_version, struct IDirect3D9Ex **d3d);
	long width;
	long height;
	rectangle2d screen_bounds;
	rectangle2d frame_bounds;
	short offset_x;
	short offset_y;
	real aspect_scale;
	short unknown28[4]; /* 0x28: the first is 7500 (3 / 4) on a screen of 4:3 */
	__int64 frame_index;
	byte unknown38[0x8]; /* 0x38 */
	__int64 volatile vblank_index;
	__int64 volatile last_swap_vblank_index;
	short refresh_rate;
	long back_buffer_format;
	long depth_stencil_format;
	short display_width;
	short display_height;
	bool widescreen;
	bool unknown61; /* 0x61 */
	long display_mode;
	rasterizer_device_parameters device_parameters;
	rasterizer_clip_planes clip_planes;
	real z_near_value;
	real z_far_value;
	void *default_2d_bitmap_hardware_format;
	void *default_3d_bitmap_hardware_format;
	void *default_cm_bitmap_hardware_format;
	bool particle_constants_dirty;
	bool geometry_decompression_dirty;
	long texture_widths[4];
	long texture_heights[4];
	real_vector3d camera_forward;
	real unknownC0; /* 0xC0 */
	real unknownC4; /* 0xC4 */
	real unknownC8; /* 0xC8 */
	real unknownCC; /* 0xCC */
	real frame_dt;
	bool device_lost;
	bool unknownD5; /* 0xD5 */
	real render_scale;
	long bloom_quality;
	bool unknownE0; /* 0xE0 */
	bool unknownE1; /* 0xE1 */
	s_rasterizer_texture_preload_queue texture_preload_queue;
	bool saved_display_settings_valid;
	bool display_settings_changed;
	unsigned long saved_display_settings[0x37]; /* a DEVMODEW */
};

/* ---------- prototypes */

void rasterizer_get_frame_bounds(rectangle2d *frame_bounds);
__int64 rasterizer_get_vblank_index(void);
void rasterizer_get_screen_bounds(rectangle2d *screen_bounds);
void *rasterizer_get_default_bitmap_hardware_format(bitmap_data const *bitmap);
bool rasterizer_get_is_pal(void);
long rasterizer_get_vblank_rate(void);
bool rasterizer_get_is_widescreen(void);
double rasterizer_time_get(void);
real rasterizer_time_get_cyclic(real phase, real period);
void rasterizer_get_z_planes(real *z_near, real *z_far);
bool rasterizer_screenshot_in_progress(void);
real rasterizer_screenshot_mipmap_lod_bias(void);
void rasterizer_globals_initialize(void);
void rasterizer_globals_set_bounds(long width, long height, long border_x, long border_y, long offset_x, long offset_y, real aspect_scale, real scale);
void rasterizer_globals_unused(long unused0, long unused1);
void rasterizer_set_bloom_quality(long bloom_quality);
bool rasterizer_multiple_page_screenshot_in_progress(void);
long rasterizer_get_target_width(void);
long rasterizer_get_target_height(void);

/* ---------- globals */

extern s_rasterizer_debug_options rasterizer_debug_options;
extern s_stencilshadow_control_info stencilshadow_control;
extern rasterizer_clip_planes rasterizer_clip_defaults;
extern rasterizer_window_begin_parameters global_window_parameters;
extern rasterizer_state global_rasterizer_state;
extern s_rasterizer_globals rasterizer_globals;
extern real g_safe_area_offset;
extern s_game_globals_rasterizer_data const *global_rasterizer_data;
extern long g_rasterizer_window_stack_top;
extern rasterizer_window_begin_parameters g_window_parameters_stack[2];
extern rasterizer_scene_begin_parameters global_scene_parameters;
extern rasterizer_frame_begin_parameters global_frame_parameters;

#endif // __RASTERIZER_GLOBALS_H__
