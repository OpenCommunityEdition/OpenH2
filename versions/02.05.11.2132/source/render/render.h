#ifndef __RENDER_H__
#define __RENDER_H__
#pragma once

/* ---------- headers */

#include "render/render_cameras.h"
#include "math/real_math.h"
#include "render/render_screen_flash.h"
#include "scenario/scenario_fog.h"

/* ---------- constants */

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
	_render_window_type_console,
	_render_window_type_game_engine
};

enum
{
	_render_scene_type_untextured = 0,
	_render_scene_type_normal,
	_render_scene_type_dynamic_environment_map,
	NUMBER_OF_RENDER_SCENE_TYPES,
	_render_scene_type_bumpaccum = NUMBER_OF_RENDER_SCENE_TYPES,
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
	MAXIMUM_PLAYER_WINDOWS = 4
};

/* ---------- forward declarations */

struct bitmap_data;
union real_rgb_color;
union real_vector3d;

/* ---------- types */

struct render_parameters
{
	render_camera camera;
	render_projection projection;
	long player_window_index;
	long user_index;
	char window_index;
	long leaf_index;
	long camera_cluster_index;
	bool lost_camera;
	bool visible_sky_model;
	long visible_sky_index;
	render_fog fog;
	real_rgb_color ambient_color;
};

struct render_radiosity
{
	real_vector3d incident_radiosity_vector;
	real_vector3d normal;
	pixel32 diffuse_color;
	pixel32 lightmap_color;
	pixel32 ambient_color;
};

struct render_window
{
	long window_type;
	long player_window_index;
	long user_index;
	char window_index;
	::render_camera render_camera;
	::render_camera rasterizer_camera;
};

struct render_distant_light
{
	real_rgb_color color;
	real_vector3d direction;
};

struct render_animation
{
	real_rgb_color const *colors;
	real const *values;
};

/* What an object is lit with. */
struct render_lighting
{
	real_rgb_color ambient_color;
	long distant_light_count;
	unsigned long unused_pad[2];
	render_distant_light distant_lights[2];
	real_vector3d shadow_vector;
	real_rgb_color shadow_color;
};

struct render_globals
{
	long frame_type;
	long frame_index;
	long view_index;
	long scene_index;
	long player_window_count;
	real time_delta_since_tick_sec;

	/* where the camera of each window was last inside of the structure */
	long camera_cluster_indices[MAXIMUM_PLAYER_WINDOWS];
	long camera_leaf_indices[MAXIMUM_PLAYER_WINDOWS];
};

/* ---------- prototypes */

void render_initialize(void);
void render_initialize_for_new_map(void);
void render_dispose_from_old_map(void);
void render_dispose(void);
bool render_structure_find_camera(render_camera const *camera, long *out_cluster_index, long *out_leaf_index);
void render_scene(long scene_type, bool draw_transparent_geometry, bool draw_lens_flares, bool draw_bloom, long geometry_depth_range, long depth_range, real depth);
void render_effects(bool enable);
void render_frame_present(bitmap_data *screenshot_bitmap);
void render_scene_geometry(long scene_type, long render_layer);
void render_frame(long frame_type, long window_count, long player_window_count, render_window const *windows, real time_delta_since_tick_sec);
void render_frame_pregame(render_window const *window);
void render_blank_frame(char const *text, real_rgb_color const *background_color, real_rgb_color const *text_color, real_rgb_color const *shadow_color, long first_line, long line_count);

/* ---------- globals */

extern render_parameters render;
extern bool render_old_rasterizer;
extern long global_profile_lights_total;
extern long global_profile_lights_active;
extern long global_profile_objects_lit;
extern long global_profile_objects_shadow_casting;
extern bool render_environment_enabled;
extern bool render_objects_enabled;
extern struct render_globals render_globals;
extern bool render_particle_systems_enabled;
extern bool render_contrails_enabled;
extern bool render_sky_enabled;
extern bool render_fog_enabled;
extern bool render_lens_flares_enabled;
extern bool render_decals_enabled;
extern bool render_lights_enabled;
extern bool render_particles_enabled;
extern bool render_weather_particle_systems_enabled;

#endif // __RENDER_H__
