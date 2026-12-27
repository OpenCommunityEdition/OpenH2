#ifndef __RASTERIZER_GLOBALS_H__
#define __RASTERIZER_GLOBALS_H__
#pragma once

/* ---------- headers */

#include "math/integer_math.h"
#include "cseries/cseries.h"
#include "math/color_math.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_screen_flash.h"
#include "scenario/scenario_fog.h"

/* ---------- constants */

enum
{
	RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH = 640,
	RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT = 480,
	RASTERIZER_SECONDARY_RENDER_TARGET_DEBUG_WIDTH = RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH / 5,
	RASTERIZER_SECONDARY_RENDER_TARGET_DEBUG_HEIGHT = RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT / 5
};

/* ---------- forward declarations */

struct bitmap_data;
struct light_definition;
struct render_lighting;
struct render_model_section;
struct s_model_skinning;
struct s_rasterizer_model;
struct s_game_globals_rasterizer_data;

/* ---------- types */

struct stencilshadow_control_info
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
	bool unknown1e;
	bool unknown1f;
	bool scissor_enable;
	bool shadow;
	bool shadow_view;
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
	bool bloom;
	bool bloom_lights_always_bloom;
	real bloom_diffuse;
	real bloom_specular;
	real bloom_emissive;
	long bloom_mode;
	bool bloom_point_sprites;
	real bloom_point_sprite_size;
	real bloom_red;
	real bloom_green;
	real bloom_blue;
	real bloom_persistence_bias;
	real bloom_persistence_red;
	real bloom_persistence_green;
	real bloom_persistence_blue;
	long bloom_composite_mode;
	real bloom_alpha_factor;
	real bloom_blur_amount;
	real bloom_diffuse_texture_response;
	long bloom_diffuse_texture_mode;
	long bloom_diffuse_fresnel_mode;
	long bloom_specular_texture_mode;
	long bloom_specular_fresnel_mode;
	bool bloom2;
	short radiosity_hack;
	bool radiosity_hack_shadow;
};

/* rasterizer_debug_options.lens_flares_dof_region: the pass that draws the lens flares when there is depth of field */
enum
{
	_lens_flares_dof_region_near = 1,
	_lens_flares_dof_region_far
};

struct rasterizer_debug_options
{
	bool floating_point_zbuffer;
	short vblank_interval;
	long flicker_filter;
	bool soft_display_filter;
	byte unknown9[0x5]; /* 0x09 */
	short stats;
	short mode;
	byte unknown12[0x2]; /* 0x12 */
	bool wireframe_enabled;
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
	bool screen_flashes;
	bool screen_effects;
	bool DXTC_noise;
	bool secondary_render_target_debug;
	bool profile_log;
	real detail_objects_offset_multiplier;
	long zbias;
	real zoffset;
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
	real unknownB4[20]; /* 0xB4 */
	bool frame_dump;
	byte unknown105; /* 0x105 */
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
};

struct render_screen_effect
{
	long type;
	real intensity;
};

struct rasterizer_window_begin_parameters
{
	short player_window_index;
	short rasterizer_target;
	short mirror_index;
	bool has_mirror;
	bool is_texture_camera;
	short clear_mode;
	real_rgb_color clear_color;
	render_camera camera;
	render_projection projection;
	render_fog fog;
	real_rgb_color ambient_color;
	render_screen_flash screen_flash;
	render_screen_effect screen_effect;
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
	real_vector2d unknown50; /* 0x50 */
	real shadow_offset;
	real shadow_extrusion;
	real_rgb_color diffuse_color;
	real diffuse_color_alpha;
	real_rgb_color specular_color;
	real specular_color_alpha;
};

struct rasterizer_light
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
	real bloom;
	real_rectangle3d projected_bounds;
	union
	{
		real_vector4d vertex_shader_constants[9];
		rasterizer_light_constants constants;
	};
	long overbrighten_scale;
	real shadow_fade;
	real illumination_fade;
	real specular_fade;
	bool cast_shadows;
};

struct rasterizer_state
{
	/* An e_render_layer. */
	long pass_index;

	long rasterizer_target;
	long environment_scene_type;
	rasterizer_light light;
	s_rasterizer_model const *model;
	s_model_skinning const *model_skinning;
	bool model_first_person;
	render_lighting const *lighting;
	long lightmap_bitmap_index;
	long model_region_index;
	long model_section_index;
	render_model_section const *model_section;
	long object_index;
	char const *object_name;
	long unknown180; /* 0x180 */

	/* counted for the error report of the model */
	long error_report_point_count;
	long error_report_vertex_count;
	long error_report_triangle_count;
};

struct rasterizer_clip_planes
{
	real z_near;
	real z_far;
};

struct rasterizer_device_parameters
{
	bool floating_point_zbuffer;
	bool allow_lazy_swap;
	short vblank_interval;
	long flicker_filter;
	bool soft_display_filter;
};

struct s_rasterizer_globals
{
	bool initialized;
	bool gpu_crashed;
	rectangle2d screen_bounds;
	rectangle2d frame_bounds;
	__int64 frame_index;
	byte unknown20[0x8]; /* 0x20 */
	__int64 volatile vblank_index;
	__int64 volatile last_swap_vblank_index;
	rasterizer_device_parameters device_parameters;
	rasterizer_clip_planes clip_planes;
	real z_near_value;
	real z_far_value;
	void *default_2d_bitmap_hardware_format;
	void *default_3d_bitmap_hardware_format;
	void *default_cm_bitmap_hardware_format;
};

/* ---------- prototypes */

void rasterizer_get_frame_bounds(rectangle2d *frame_bounds);
__int64 rasterizer_get_vblank_index(void);
void rasterizer_get_screen_bounds(rectangle2d *screen_bounds);
void *rasterizer_get_default_bitmap_hardware_format(bitmap_data const *bitmap);
void rasterizer_get_z_planes(real *z_near, real *z_far);
bool rasterizer_multiple_page_screenshot_in_progress(void);
bool rasterizer_get_bloom_enabled(void);

/* ---------- globals */

extern struct rasterizer_debug_options rasterizer_debug_options;
extern stencilshadow_control_info stencilshadow_control;
extern rasterizer_clip_planes rasterizer_clip_defaults;
extern rasterizer_window_begin_parameters global_window_parameters;
extern rasterizer_state global_rasterizer_state;
extern s_rasterizer_globals rasterizer_globals;
extern s_game_globals_rasterizer_data const *global_rasterizer_data;
extern rasterizer_scene_begin_parameters global_scene_parameters;
extern rasterizer_frame_begin_parameters global_frame_parameters;

/* ---------- inline code */

inline bool rasterizer_screenshot_in_progress(void)
{
	return IN_RANGE_INCLUSIVE(global_frame_parameters.frame_type, _render_frame_screenshot, _render_frame_screenshot_page_no_bloom);
}

#endif // __RASTERIZER_GLOBALS_H__
