#ifndef __RASTERIZER_PROFILE_H__
#define __RASTERIZER_PROFILE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"

/* ---------- constants */

enum e_rasterizer_profile_mode
{
	_rasterizer_profile_mode_none = 0,
	_rasterizer_profile_mode_overview,
	_rasterizer_profile_mode_gpu_time,
	_rasterizer_profile_mode_gpu_shader_time,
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
	_rasterizer_profile_selfillumination,
	_rasterizer_profile_environment_map,
	_rasterizer_profile_stencil,
	_rasterizer_profile_light_utility,
	_rasterizer_profile_light_accumulate,
	_rasterizer_profile_lightaccum_diffuse,
	_rasterizer_profile_lightaccum_specular,
	_rasterizer_profile_transparent,
	_rasterizer_profile_fog,
	_rasterizer_profile_sky,
	_rasterizer_profile_lens_flare_submit,
	_rasterizer_profile_lens_flare_query,
	_rasterizer_profile_lens_flare,
	_rasterizer_profile_interface,
	_rasterizer_profile_screen_effect,
	_rasterizer_profile_error,
	_rasterizer_profile_debug,
	_rasterizer_profile_interface_overlay,
	k_rasterizer_profile_count,

	/* the layers of the old rasterizer */
	_rasterizer_profile_old_clear = k_rasterizer_profile_count,
	_rasterizer_profile_old_model_sky,
	_rasterizer_profile_old_models,
	_rasterizer_profile_old_environment_lightmaps,
	_rasterizer_profile_old_environment_shadows,
	_rasterizer_profile_old_environment_lights,
	_rasterizer_profile_old_environment_decals_light,
	_rasterizer_profile_old_environment_decals_alpha_tested,
	_rasterizer_profile_old_environment_textures,
	_rasterizer_profile_old_environment_decals_primary,
	_rasterizer_profile_old_environment_decals_secondary,
	_rasterizer_profile_old_environment_lights_specular,
	_rasterizer_profile_old_environment_lightmaps_specular,
	_rasterizer_profile_old_environment_lightmaps_reflection_mask,
	_rasterizer_profile_old_environment_reflection_mirrors,
	_rasterizer_profile_old_environment_reflections,
	_rasterizer_profile_old_environment_transparent,
	_rasterizer_profile_old_environment_fog,
	_rasterizer_profile_old_environment_fog_screen,
	_rasterizer_profile_old_water,
	_rasterizer_profile_old_environment_decals_water,
	_rasterizer_profile_old_detail_objects,
	_rasterizer_profile_old_queued_transparents,
	_rasterizer_profile_old_screen_effect,
	_rasterizer_profile_old_hud,
	_rasterizer_profile_old_screen_flash,
	_rasterizer_profile_old_ui,
	k_rasterizer_profile_count_old
};

/* The order of rasterizer_profile_stall_descriptions. An object lock stalls as its e_rasterizer_lock plus one. */
enum e_rasterizer_profile_stall
{
	_rasterizer_profile_stall_unknown = 0,
	_rasterizer_profile_stall_object_unknown,
	_rasterizer_profile_stall_texture,
	_rasterizer_profile_stall_vertex_buffer,
	_rasterizer_profile_stall_detail_object,
	_rasterizer_profile_stall_decal_update,
	_rasterizer_profile_stall_decal_vertices,
	_rasterizer_profile_stall_bink,
	_rasterizer_profile_stall_ui,
	_rasterizer_profile_stall_cinema,
	_rasterizer_profile_stall_koth,
	_rasterizer_profile_stall_hud,
	_rasterizer_profile_stall_flag,
	_rasterizer_profile_stall_lightning,
	_rasterizer_profile_stall_debug,
	_rasterizer_profile_stall_text,
	_rasterizer_profile_stall_contrail,
	_rasterizer_profile_stall_sprite,
	_rasterizer_profile_stall_bsp,
	_rasterizer_profile_stall_pushbuffer,
	_rasterizer_profile_stall_present,
	_rasterizer_profile_stall_block_until_idle,
	_rasterizer_profile_stall_block_until_vertical_blank,
	_rasterizer_profile_stall_block_on_fence,
	_rasterizer_profile_stall_cpu,
	_rasterizer_profile_stall_occlusion_test,
	k_rasterizer_profile_stall_count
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
	_rasterizer_lock_bink,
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
char const *rasterizer_profile_get_description(long profile);
char const *rasterizer_profile_get_stall_description(long stall_type);
real rasterizer_profile_query_gpu_time(long profile, long *occurrence);
long rasterizer_profile_query_pushbuffer(long profile);
bool rasterizer_profile_query_stall_exists(long stall_type);
real rasterizer_profile_query_stall_total(long stall_type, long *occurrence);
real rasterizer_profile_query_stall_max(long stall_type, long *occurrence);
real_rgb_color const *rasterizer_profile_get_stall_color(long stall_type);
void rasterizer_profile_stall_spin_begin(long stall_type);
void rasterizer_profile_stall_spin_end(void);
void rasterizer_profile_lock_begin(long lock_type);
void rasterizer_profile_lock_end(void);
void rasterizer_profile_begin(long profile);
void rasterizer_profile_end(long profile);
void rasterizer_profile_insert_section_begin(char const *name, real_argb_color const *color);
void rasterizer_profile_insert_section_end(void);
void rasterizer_profile_insert_marker(char const *name, real_argb_color const *color);
void rasterizer_profile_pushbuffer_check(void);
void rasterizer_profile_wait_begin(unsigned long flags);
void rasterizer_profile_wait_end(void);
void rasterizer_profile_begin_shader(long shader_tag_index);
void rasterizer_profile_end_shader(long shader_tag_index);
real rasterizer_profile_query_gpu_shader_time(long shader_tag_index);
long rasterizer_profile_query_gpu_shader_times(long max_count, long *shader_tag_indices, real *shader_gpu_times, long *occurrences, bool sort);
void rasterizer_profile_set_shader_dirty_flag(void);
void rasterizer_profile_shaders_include(char const *name);
void rasterizer_profile_shaders_include_all(void);
void rasterizer_profile_shaders_include_all_except(char const *name);
void rasterizer_profile_shaders_exclude(char const *name);
void rasterizer_profile_shaders_exclude_all(void);
void rasterizer_profile_shaders_exclude_all_except(char const *name);
void rasterizer_profile_enable(bool enable);
bool rasterizer_profile_initialize(void);
void rasterizer_profile_dispose(void);
void rasterizer_profile_frame_begin(void);
void rasterizer_profile_frame_end(void);
void rasterizer_profile_sort_shaders(void);
void rasterizer_profile_process_time_markers(void);
void rasterizer_profile_submit_time_marker(long profile, bool begin, long marker_type);
void rasterizer_profile_vertex_buffer_lock_begin(rasterizer_vertex_buffer const *vertex_buffer, long offset, long size);
void rasterizer_profile_vertex_buffer_locked_hardware_address(rasterizer_vertex_buffer const *vertex_buffer, void const *hardware_address);
void rasterizer_profile_vertex_buffer_lock_end(rasterizer_vertex_buffer const *vertex_buffer);

#endif // __RASTERIZER_PROFILE_H__
