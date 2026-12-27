#ifndef __WEATHER_SYSTEM_DEFINITIONS_H__
#define __WEATHER_SYSTEM_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "render/weather_physics.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_background_plate_count = 3,
	k_background_plate_maximum_windows = 4
};

enum
{
	_background_plate_forward_motion_bit = 0,
	_background_plate_auto_position_planes_bit,
	_background_plate_auto_scale_planes_bit,
	_background_plate_auto_update_speed_bit,
	k_number_of_background_plate_flags
};

/* The code only tells rain from the others, which are point sprites: rain is drawn as lines. */
enum e_weather_particle_type
{
	_weather_particle_type_generic = 0,
	_weather_particle_type_snow,
	_weather_particle_type_rain,
	_weather_particle_type_rain_splash,
	_weather_particle_type_bugs,
	_weather_particle_type_sand_storm,
	_weather_particle_type_debris,
	_weather_particle_type_bubbles,
	k_number_of_weather_particle_types
};

/* ---------- macros */

#define weather_system_definition_get(index) ((c_weather_system *)tag_get(WEATHER_SYSTEM_DEFINITION_TAG, index))

/* ---------- types */

class c_weather_system;
#ifdef TAG_BUILD
class c_tag_file_cache_writer;
#endif

/* What the video card needs of a particle. */
struct c_particle_lite_render
{
	real_point3d position;
	real size;
	pixel32 color;
};

/* What only the simulation needs of a particle. */
struct c_particle_lite_data
{
	real_vector3d velocity;
	real_vector3d wander;
	real mass;

	/* negative when the particle has left the view box and waits to be born again */
	real creation_time;
};

struct particle_system_data
{
	tag_block particles;
	tag_block particle_states;
	byte unknown10[0x20]; /* 0x10 */
};

/* Particles in a box around the camera, which is divided among the players. */
class c_particle_system_lite
{
public:
	bool initialize();
	bool destroy();
	bool update(c_weather_system *weather_system, real distance);
	bool render();
#ifdef TAG_BUILD
	static bool postprocess(long tag_index, c_particle_system_lite *particle_system, bool for_editing);
	long get_maximum_particle_count();
#endif

#ifdef TAG_BUILD
	/* for the cache file builder */
	tag_block &get_cache_data_block()
	{
		return m_particle_system_data;
	}

#endif
	geometry_block_info &get_geometry_block_info()
	{
		return m_block_info;
	}

private:
	tag_reference m_sprites_bitmap;
	real m_view_box_width;
	real m_view_box_height;
	real m_view_box_depth;
	real m_exclusion_radius;
	real m_maximum_velocity;
	real m_minimum_mass;
	real m_maximum_mass;
	real m_minimum_size;
	real m_maximum_size;
	long m_maximum_particle_count;
	real_vector3d m_initial_velocity;
	real m_bitmap_size;
	geometry_block_info m_block_info;
	tag_block m_particle_system_data;
	short m_type;
	byte m_unknown6E[0x2]; /* 0x6E */
	real m_minimum_opacity;
	real m_maximum_opacity;
	real m_rain_streak_scale;
	real m_rain_line_width;
	real m_time;
	byte m_unknown84[0x2]; /* 0x84 */
	bool m_initialized;
	byte m_unknown87; /* 0x87 */
	real m_intensity;
};

/* Up to three textures across the whole screen, which move with the camera and the wind. */
class c_animated_background_plate
{
public:
	void reset();
	bool destroy();
	bool update(real elapsed_time, c_weather_system *weather_system);
	bool render();

private:
	real quantized_depth(real depth, real *high, real *low);
	void caculate_depth_mappping(real depth0, real depth1, real *bias_high, real *scale_high, real *bias_low, real *scale_low);

	/* for rasterizer_fullscreen_quad_draw; their names are guesses */
	static bool begin_render(void *data);
	static bool end_render(void *data);
	static bool get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);

	struct s_window_state
	{
		real_point3d plate_centers[k_background_plate_count];
		real opacities[k_background_plate_count];
		byte unknown30[0xC]; /* 0x30 */
		real plate_positions[k_background_plate_count];
		real_point3d camera_position;
		real_vector2d texture_offsets[k_background_plate_count];
		real texture_scales[k_background_plate_count];
		real forward_position;
		byte unknown7C[0x4]; /* 0x7C */
		real opacity_scale;
		real intensity;
		real_vector3d wanders[k_background_plate_count];
		real maximum_speeds[k_background_plate_count];
	};

	tag_reference m_textures[k_background_plate_count];
	real m_plate_positions[k_background_plate_count];
	real_vector3d m_move_speeds[k_background_plate_count];
	real m_texture_scales[k_background_plate_count];
	real_vector3d m_jitters[k_background_plate_count];
	real m_plate_z_near;
	real m_plate_z_far;
	real m_depth_blend_z_near;
	real m_depth_blend_z_far;
	real m_opacities[k_background_plate_count];
	unsigned long m_flags;
	real_rgb_color m_tint_colors[k_background_plate_count];
	real m_masses[k_background_plate_count];
	s_window_state m_window_states[k_background_plate_maximum_windows];
};

/* The whole tag. */
class c_weather_system
{
public:
	c_wind_model *get_wind_model()
	{
		return &m_wind_model;
	}

	real get_fade_radius()
	{
		return m_fade_radius;
	}

	void reset();
	bool update(real elapsed_time, bool update_particles, bool update_background_plates, real distance);
	bool render(bool render_particles, bool render_background_plates);
	bool destroy();
#ifdef TAG_BUILD
	static bool postprocess_for_sync(long tag_index, c_tag_file_cache_writer *cache_interface);
#endif

	tag_block *get_particle_system_block()
	{
		return &m_particle_systems;
	}

private:
	tag_block m_particle_systems;
	tag_block m_background_plates;
	c_wind_model m_wind_model;
	real m_fade_radius;
};

#endif // __WEATHER_SYSTEM_DEFINITIONS_H__
