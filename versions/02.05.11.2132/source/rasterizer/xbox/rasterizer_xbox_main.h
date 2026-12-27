#ifndef __RASTERIZER_XBOX_MAIN_H__
#define __RASTERIZER_XBOX_MAIN_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"

/* ---------- constants */

enum
{
	_rasterizer_z_value_z_buffer = 1,
	_rasterizer_z_value_w_buffer
};

enum e_texture_stage_usage
{
	_texture_stage_usage_wrap = 0,
	_texture_stage_usage_clamp,
	_texture_stage_usage_border,
	_texture_stage_usage_target_point,
	_texture_stage_usage_target_linear,
	_texture_stage_usage_target_trilinear,
	_texture_stage_usage_target_border,
	_texture_stage_usage_point
};

/* The bits of rasterizer_clear's flags. */
enum
{
	_rasterizer_clear_target_bit = 0,
	_rasterizer_clear_z_bit,
	_rasterizer_clear_stencil_bit
};

enum e_rasterizer_stencil_mode
{
	_rasterizer_stencil_mode_none = 0,
	_rasterizer_stencil_mode_write,
	_rasterizer_stencil_mode_reject,
	_rasterizer_stencil_mode_reject_invert,
	_rasterizer_stencil_mode_write_alpha_tested_decal,
	_rasterizer_stencil_mode_reject_alpha_tested_decal
};

/* rasterizer_window_begin_parameters.clear_mode */
enum e_rasterizer_window_clear_mode
{
	_rasterizer_window_clear_none = 0,
	_rasterizer_window_clear_color,
	_rasterizer_window_clear_accumulate
};

enum e_rasterizer_texture_usage
{
	_rasterizer_texture_usage_default = 0,
	_rasterizer_texture_usage_render_target,
	_rasterizer_texture_usage_depth_stencil,
	NUMBER_OF_RASTERIZER_TEXTURE_USAGES
};

/* Named after the number of colors. */
enum e_rasterizer_palette_type
{
	_rasterizer_palette_type_32 = 0,
	_rasterizer_palette_type_64,
	_rasterizer_palette_type_128,
	_rasterizer_palette_type_256,
	NUMBER_OF_RASTERIZER_PALETTE_TYPES
};

/* ---------- forward declarations */

struct bitmap_data;
struct D3DDevice;
struct D3DSurface;
struct pixel_shader;
struct rasterizer_window_begin_parameters;
struct render_fog;
struct render_lighting;
union rectangle2d;

/* ---------- types */

typedef void (__cdecl *rasterizer_vblank_proc)(void const *vblank_data);
typedef void (__cdecl *rasterizer_wait_proc)(unsigned long fence);

struct rasterizer_frame_begin_parameters
{
	long frame_type;
	real time;
	real dt;
};

struct rasterizer_scene_begin_parameters
{
	long scene_index;
	long depth_range;
	real depth;
};

/* ---------- prototypes */

void rasterizer_reset_state(void);
real rasterizer_distance_to_z_value(real distance, long z_value_type);
void rasterizer_set_target(short rasterizer_target, short mipmap_index, bool use_z);
void rasterizer_set_target_as_texture(short stage, short rasterizer_target, short max_mipmap);
bool rasterizer_set_texture_direct(short stage, long bitmap_group_index, short bitmap_index, real lod_bias);
void rasterizer_set_model_skinning(long region_index);
unsigned long rasterizer_sample_hack_palette(long palette_index, long entry);
void rasterizer_set_vblank_callback(void (__cdecl *callback)(void const *));
void rasterizer_set_wait_callback(void (__cdecl *wait_proc)(unsigned long));
bool rasterizer_wait_complete(void);
long rasterizer_vblank_callback(void const *data);
void rasterizer_set_pixel_shader(struct pixel_shader const *pixel_shader);
bool rasterizer_set_texture_direct_non_blocking(short stage, long bitmap_group_index, short bitmap_index);
void rasterizer_clear(long clear_flags, unsigned long color_clear, real depth_clear, byte stencil_clear);
void rasterizer_present(bitmap_data *screenshot_bitmap);
void rasterizer_frame_begin(rasterizer_frame_begin_parameters const *parameters);
void rasterizer_frame_end(void);
bool rasterizer_window_begin(rasterizer_window_begin_parameters const *parameters);
void rasterizer_window_end(void);
bool rasterizer_scene_begin(rasterizer_scene_begin_parameters const *parameters);
void rasterizer_scene_end(void);
void rasterizer_render_scene(void);
void rasterizer_postprocess_scene(long user_index, bool draw_lens_flares, bool draw_bloom);
void rasterizer_postprocess_frame(void);
void rasterizer_set_stencil_mode(short stencil_mode);
void rasterizer_unset_hack_palette(long stage_index);
void rasterizer_set_texture(short stage, short type, short usage, long bitmap_group_index, short bitmap_index, real lod_bias);
void rasterizer_initialize(void);
void rasterizer_dispose(void);
void rasterizer_hud_begin(void);
void rasterizer_hud_end(void);
void rasterizer_set_vertex_shader(short vertex_shader_index);
void rasterizer_set_z_clipping(bool enable, real z_near, real z_far);
void rasterizer_flush_palettes_for_new_bsp(void);
bool rasterizer_recreate_device(void);
bool rasterizer_preinitialize(void);
bool rasterizer_allocate_vertex_buffer(long vertex_count, long vertex_size, long extra_size, long usage, void **out_hardware_format);
bool rasterizer_allocate_texture(long width, long height, long mipmap_count, long usage, short format, bool linear, void **out_hardware_format);
bool rasterizer_allocate_volume_texture(long width, long height, long depth, long mipmap_count, long usage, short format, void **out_hardware_format);
bool rasterizer_allocate_cube_texture(long width, long mipmap_count, long usage, short format, void **out_hardware_format);
void rasterizer_deallocate_texture(void *hardware_format);
bool rasterizer_allocate_palette(long palette_type, void **out_hardware_format);
void rasterizer_deallocate_palette(void *hardware_format);
long rasterizer_palette_type_get_data_size(long palette_type);
void rasterizer_set_framebuffer_blend_function(short framebuffer_blend_function);
bool rasterizer_set_texture_bitmap_data(short stage, bitmap_data const *bitmap, real lod_bias);
void rasterizer_set_texture_stage_usage(long stage, long usage);
bool rasterizer_allocate_index_buffer(long index_count, long usage, void **out_hardware_format);
void rasterizer_set_hack_palette(long stage_index, long palette_index);
bool rasterizer_set_texture_non_blocking(short stage, short type, short usage, long bitmap_group_index, short bitmap_index);
void rasterizer_progress_bar_initialize(void);
void rasterizer_window_get_fog(render_fog *fog);
void rasterizer_window_set_fog(render_fog const *fog);
void rasterizer_progress_bar_dispose(void);
void rasterizer_ui_begin(void);
void rasterizer_ui_end(void);
void *rasterizer_get_target(short rasterizer_target, short mipmap_index);
void rasterizer_secondary_render_target_debug(rectangle2d const *bounds);
void rasterizer_set_model_lighting(render_lighting const *lighting);
void rasterizer_set_frustum_z(real z_near, real z_far);
short rasterizer_get_stencil_mode(void);
void SetupSmartStates(void);
void rasterizer_dump_target_to_file(short rasterizer_target, char *file_name, rectangle2d *bounds);
void rasterizer_dump_surface_to_file(void const *surface, char *file_name, rectangle2d *bounds);
void rasterizer_deallocate_index_buffer(void *hardware_format);
void rasterizer_deallocate_vertex_buffer(void *hardware_format);
unsigned long rasterizer_insert_fence(void);
void rasterizer_block_on_fence(unsigned long fence);
void rasterizer_begin_visibility_test(void);
void rasterizer_end_visibility_test(long visibility_test_index);
long rasterizer_get_visibility_test_result(long visibility_test_index, bool wait, unsigned __int64 *out_timestamp);
void rasterizer_flush_palettes_for_bsp_load(void);
long rasterizer_build_hack_palette(unsigned long *palette_data);
void rasterizer_global_bloom_initialize_for_new_map(void);
void rasterizer_global_bloom_enter_cinematics(bool enter);

/* ---------- globals */

#ifdef _XBOX
extern D3DDevice *global_d3d_device;
extern D3DSurface *global_d3d_surface_b;
extern long _cull_front;
extern long _cull_back;
#endif

#endif // __RASTERIZER_XBOX_MAIN_H__
