#ifndef __RENDER_H__
#define __RENDER_H__
#pragma once

/* ---------- headers */

#include "rasterizer/xbox/rasterizer_xbox_autoexposure.h"
#include "render/render_cameras.h"
#include "math/real_math.h"
#include "render/render_screen_flash.h"
#include "scenario/scenario_fog.h"

/* ---------- constants */

enum
{
	_render_pass_all = 0,
	_render_pass_first,
	_render_pass_second
};

enum
{
	_render_frame_none = 0,
	_render_frame_pregame,
	_render_frame_blank,
	_render_frame_normal,
	_render_frame_screenshot,
	_render_frame_screenshot_page,
	_render_frame_screenshot_page_bloom,
	_render_frame_screenshot_page_no_bloom,
	NUMBER_OF_RENDER_FRAME_TYPES = 8
};

enum
{
	_render_window_type_player = 0,
	_render_window_type_console
};

enum
{
	_render_scene_type_untextured = 0,
	_render_scene_type_normal,
	_render_scene_type_ui,
	_render_scene_type_stencil_shadows = 4,
	_render_scene_type_debug_view
};

/* Which part of the depth range a scene covers when the depth of field needs two of them. */
enum
{
	_render_scene_depth_range_all = 0,
	_render_scene_depth_range_far,
	_render_scene_depth_range_near
};

enum
{
	MAXIMUM_PLAYER_WINDOWS = 4,
	MAXIMUM_CINEMATIC_SHADOWS = 16
};

/* ---------- forward declarations */

enum string_id;
struct bitmap_data;
union point2d;
union real_point3d;
union real_rgb_color;
union real_vector3d;

/* ---------- types */

/* What render_compute_split_screen_lod_parameters sets for the number of windows on the screen. */
struct render_split_screen_lod_parameters
{
	long maximum_level_of_detail;
	bool light_shadows_enabled;
	bool splitscreen_lights_only;
	bool draw_environment_maps;
	bool draw_overlays;
	bool draw_selfibloomination;
	bool draw_decorators;
	real object_screen_pixels_scale;
	real window_scale;
};

struct render_parameters
{
	render_camera camera;
	render_projection projection;
	long player_window_index;
	long user_index;
	long controller_index;
	long leaf_index;
	long camera_cluster_index;
	bool lost_camera;
	bool visible_sky_model;
	long visible_sky_index;
	s_render_fog fog;
	bool is_ui_view;
	unsigned long __render_light_flags;
	bool __render_light_flags_are_enabled;
	bool force_highest_level_of_detail;
	render_split_screen_lod_parameters split_screen_lod;
};

struct render_radiosity
{
	real_vector3d incident_radiosity_vector;
	pixel32 diffuse_color;
	pixel32 lightmap_color;
};

struct render_window
{
	long window_type;
	long player_window_index;
	long user_index;
	::render_camera render_camera;
	::render_camera rasterizer_camera;
	c_rasterizer_autoexposure_settings autoexposure_settings;
};

struct render_distant_light
{
	real_rgb_color color;
	real_vector3d direction;
};

/* What an object is lit with. */
struct render_lighting
{
	real_rgb_color ambient_color;
	real_vector3d shadow_vector;
	real radiosity_accuracy;
	real shadow_opacity;
	render_distant_light distant_lights[2];
	short cinematic_light_index;
	word pad;
};

struct s_render_cinematic_shadow
{
	long object_index;
	string_id marker_id;
	real radius;
};

struct s_render_globals
{
	long frame_type;
	long frame_index;
	long view_index;
	long scene_index;
	double render_time;
	long player_window_arrangement;
	long player_window_count;
	long player_window_index;

	/* where the camera of each window was last inside of the structure */
	long camera_cluster_indices[MAXIMUM_PLAYER_WINDOWS];
	long camera_leaf_indices[MAXIMUM_PLAYER_WINDOWS];

	s_render_cinematic_shadow cinematic_shadows[MAXIMUM_CINEMATIC_SHADOWS];
	long cinematic_shadow_count;
};

struct s_render_fullscreen_text_context
{
	char const *text;
	real_rgb_color const *text_color;
	real_rgb_color const *shadow_color;
};

/* ---------- prototypes */

void render_initialize(void);
void render_initialize_for_new_map(void);
void render_dispose_from_old_map(void);
void render_dispose(void);
double render_time_get(void);
void render_time_set(double render_time);
void render_time_advance(real seconds_elapsed);
bool render_structure_find_camera(render_camera const *camera, long *out_cluster_index, long *out_leaf_index);
void render_player_window(render_window *window, bool is_texture_camera);
void render_scene(long scene_type, bool draw_transparent_geometry, bool draw_lens_flares, bool draw_bloom, long render_pass, long depth_range, real depth);
void render_effects(bool enable);
void render_ui_view(short x0, short y0, short x1, short y1, real_vector3d *camera_forward, real_vector3d *camera_up, real_point3d *camera_position, real camera_field_of_view);
void render_frame_present(bitmap_data *screenshot_bitmap);
void render_scene_geometry(long collection_type, long render_layer, long unused);
void render_frame(long frame_type, long window_count, long player_window_count, long player_window_arrangement, render_window const *windows);
void render_frame_present_depth_buffer(bitmap_data *depth_bitmap);
void render_frame_pregame(render_window const *window);
void render_blank_frame(void (*render_proc)(void *context), void *context, real_rgb_color const *background_color);
void render_fullscreen_text_proc(s_render_fullscreen_text_context *context);
void render_compute_split_screen_lod_parameters(long player_window_count, point2d const *view_size); /* gone in 2007; for main_render.cpp until it is converted */
void render_set_quality(long level_of_detail);
void render_first_person(long scene_type, bool draw_transparent_geometry, bool draw_lens_flares, bool draw_bloom, long render_pass, long depth_range, real depth);

/* ---------- globals */

extern render_parameters render;
extern long global_profile_lights_total;
extern long global_profile_lights_active;
extern long global_profile_objects_lit;
extern long global_profile_objects_shadow_casting;
extern bool render_environment_enabled;
extern bool render_objects_enabled;
extern bool render_instanced_geometry_enabled;
extern s_render_globals render_globals;
extern bool render_colonies_enabled;
extern bool render_particle_systems_enabled;
extern bool render_contrails_enabled;
extern bool render_sky_enabled;
extern bool render_fog_enabled;
extern bool render_patchy_fog_enabled;
extern bool render_lens_flares_enabled;
extern bool render_decals_enabled;
extern bool render_particles_enabled;
extern bool render_weather_particle_systems_enabled;
extern bool render_old_dof;
extern bool render_disable_screen_effects_not_first_person;
extern bool shader_submit_record_globals_active;
extern bool shader_submit_record_globals_active_verbose;
extern real g_shader_and_mipmap_lod_scale;
extern long g_low_quality_bitmaps;
#ifndef TAG_BUILD
extern byte g_render_profile_next_frame;
#endif

/* chosen by render_set_quality; see render.cpp */
extern unsigned long g_shadow_buffer_resolution;
extern unsigned long g_dynamic_environment_map_resolution;
extern unsigned long g_autoexposure_width;
extern unsigned long g_autoexposure_height;
extern unsigned long g_autoexposure_gamma_lut_width;
extern unsigned long g_autoexposure_gamma_lut_height;
extern real g_sun_glow_scale;
extern unsigned long g_motion_sensor_resolution;
extern unsigned long g_active_camo_divisor;
extern unsigned long g_particle_distortion_divisor;
extern unsigned long g_convolution_target_height;
extern unsigned long g_bloom_target_height;

#endif // __RENDER_H__
