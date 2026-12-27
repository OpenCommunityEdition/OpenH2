#ifndef __RASTERIZER_PROFILE_H__
#define __RASTERIZER_PROFILE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"

/* ---------- constants */

enum
{
#ifdef TAG_BUILD
	k_rasterizer_profile_stall_count = 25
#else
	k_rasterizer_profile_stall_count = 26
#endif
};

enum e_rasterizer_profile_mode
{
	_rasterizer_profile_mode_none = 0,
	_rasterizer_profile_mode_overview,
	_rasterizer_profile_mode_gpu_time,
	_rasterizer_profile_mode_pushbuffer,
	_rasterizer_profile_mode_d3d_stalls,
	k_rasterizer_profile_mode_count
};

/* The order of rasterizer_profile_descriptions. */
enum e_rasterizer_profile
{
	_rasterizer_profile_all = 0,
	_rasterizer_profile_bump_accumulate,
	_rasterizer_profile_texture_accumulate,
	_rasterizer_profile_lightmap,
	_rasterizer_profile_sh_prt,
	_rasterizer_profile_water_alpha,
	_rasterizer_profile_selfillumination,
	_rasterizer_profile_environment_map,
	_rasterizer_profile_stencil,
	_rasterizer_profile_shadow_buffer_generate,
	_rasterizer_profile_shadow_buffer,
	_rasterizer_profile_lightaccum_diffuse,
	_rasterizer_profile_lightaccum_specular,
	_rasterizer_profile_lightaccum_albedo,
	_rasterizer_profile_overlay,
	_rasterizer_profile_transparent,
	_rasterizer_profile_fog,
	_rasterizer_profile_sky,
	_rasterizer_profile_bloomination,
	_rasterizer_profile_lens_flare_submit,
	_rasterizer_profile_lens_flare_query,
	_rasterizer_profile_lens_flare,
	_rasterizer_profile_interface,
	_rasterizer_profile_screen_effect,
	_rasterizer_profile_error,
	_rasterizer_profile_debug,
	_rasterizer_profile_interface_overlay,
	_rasterizer_profile_occlusion_tests,
	_rasterizer_profile_patchy_fog,
	_rasterizer_profile_water,
	_rasterizer_profile_water_refraction,
	_rasterizer_profile_weather,
	_rasterizer_profile_weather_particles,
	_rasterizer_profile_atmospheric_fog,
	k_rasterizer_profile_count
};

/* What rasterizer_profile_lock_begin is given. The order of rasterizer_profile_stall_descriptions. */
enum e_rasterizer_lock
{
	_rasterizer_lock_unknown = 0,
	_rasterizer_lock_texture,
	_rasterizer_lock_vertex_buffer,
	_rasterizer_lock_detail_object,
	_rasterizer_lock_decal_update,
	_rasterizer_lock_decal_vertices,
#ifndef TAG_BUILD
	_rasterizer_lock_bink,
#endif
	_rasterizer_lock_ui,
	_rasterizer_lock_cinema,
	_rasterizer_lock_koth,
	_rasterizer_lock_hud,
	_rasterizer_lock_flag,
	_rasterizer_lock_lightning,
	_rasterizer_lock_debug,
	_rasterizer_lock_text,
	_rasterizer_lock_contrail,
	_rasterizer_lock_sprite,
	_rasterizer_lock_bsp,
	k_rasterizer_lock_count
};

/* ---------- forward declarations */

struct rasterizer_vertex_buffer;

/* ---------- prototypes */

void rasterizer_profile_set_mode(long mode);
#ifdef TAG_BUILD
void rasterizer_profile_set_shader_dirty_flag(void);
#endif
char const *rasterizer_profile_get_description(long profile);
char const *rasterizer_profile_get_stall_description(long stall_type);
real rasterizer_profile_query_gpu_time(long profile, long *occurrence);
long rasterizer_profile_query_pushbuffer(long profile);
bool rasterizer_profile_query_stall_exists(long stall_type);
real rasterizer_profile_query_stall_total(long stall_type, long *occurrence);
void rasterizer_profile_lock_begin(long lock_type);
void rasterizer_profile_lock_end(void);
void rasterizer_profile_begin(long profile);
void rasterizer_profile_end(long profile);
void rasterizer_profile_insert_section_begin(char const *name, real_argb_color const *color);
void rasterizer_profile_insert_section_end(void);
void rasterizer_profile_wait_begin(unsigned long flags);
void rasterizer_profile_wait_end(void);
void rasterizer_profile_begin_shader(long shader_index);
void rasterizer_profile_end_shader(long shader_index);
void rasterizer_profile_artist_mode_display(void);
void rasterizer_profile_increment_shader_changes(void);
void rasterizer_profile_insert_marker(char const *name, real_argb_color const *color);
void rasterizer_profile_shaders_include(char const *name);
void rasterizer_profile_shaders_include_all(void);
void rasterizer_profile_shaders_include_all_except(char const *name);
void rasterizer_profile_shaders_exclude(char const *name);
void rasterizer_profile_shaders_exclude_all(void);
void rasterizer_profile_shaders_exclude_all_except(char const *name);
void rasterizer_profile_overdraw_z(void);
void rasterizer_profile_overdraw(void);
void rasterizer_profile_layers_overdraw_z(void);
void rasterizer_profile_layers_overdraw(void);
void rasterizer_profile_initialize_for_new_map(void);
void rasterizer_profile_enable(bool enable);
bool rasterizer_profile_initialize(void);
void rasterizer_profile_dispose(void);
void rasterizer_profile_frame_begin(void);
void rasterizer_profile_frame_end(void);
void rasterizer_profile_reset_state(void);
void rasterizer_profile_vertex_buffer_lock_begin(rasterizer_vertex_buffer const *vertex_buffer, long offset, long size);
void rasterizer_profile_vertex_buffer_locked_hardware_address(rasterizer_vertex_buffer const *vertex_buffer, void const *hardware_address);
void rasterizer_profile_vertex_buffer_lock_end(rasterizer_vertex_buffer const *vertex_buffer);

/* ---------- globals */

extern long g_rasterizer_profiling_set_index;

#endif // __RASTERIZER_PROFILE_H__
