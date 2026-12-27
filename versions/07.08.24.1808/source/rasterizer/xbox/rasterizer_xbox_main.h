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
	_rasterizer_clear_target_red_bit,
	_rasterizer_clear_target_green_bit,
	_rasterizer_clear_target_blue_bit,
	_rasterizer_clear_target_alpha_bit,
	_rasterizer_clear_z_bit,
	_rasterizer_clear_stencil_bit
};

enum e_rasterizer_stencil_mode
{
	_rasterizer_stencil_mode_none = 0,
	_rasterizer_stencil_mode_world,
	_rasterizer_stencil_mode_sky,
	_rasterizer_stencil_mode_reject,
	_rasterizer_stencil_mode_reject_invert,
	_rasterizer_stencil_mode_write_alpha_tested_decal,
	_rasterizer_stencil_mode_reject_alpha_tested_decal,

	/* New in 2007, with made-up names: writes 0xCC; draws where 0xCC is; draws where _rasterizer_stencil_mode_sky wrote. */
	_rasterizer_stencil_mode_write_mark,
	_rasterizer_stencil_mode_only_mark,
	_rasterizer_stencil_mode_only_sky
};

enum e_rasterizer_stipple_mode
{
	_rasterizer_stipple_mode_disabled = 0,
	_rasterizer_stipple_mode_enabled,
	_rasterizer_stipple_mode_multisample
};

/* rasterizer_window_begin_parameters.clear_mode */
enum e_rasterizer_window_clear_mode
{
	_rasterizer_window_clear_none = 0,
	_rasterizer_window_clear_color,
	_rasterizer_window_clear_fog_color
};

enum e_rasterizer_texture_usage
{
	_rasterizer_texture_usage_default = 0,
	_rasterizer_texture_usage_render_target,
	_rasterizer_texture_usage_depth_stencil,

	/* New in 2007 and the same as the first; its name is made up. */
	_rasterizer_texture_usage_default2,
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
struct pixel_shader;
struct rasterizer_window_begin_parameters;
struct render_camera;
struct render_projection;
struct s_model_skinning_matrix;
struct s_pushbuffer_handle;
enum e_bitmap_type;
enum e_bitmap_usage;
union rectangle2d;

/* ---------- types */

typedef void (__cdecl *rasterizer_vblank_proc)(void const *vblank_data);
typedef void (__cdecl *rasterizer_wait_proc)(unsigned long fence);

struct rasterizer_frame_begin_parameters
{
	long frame_type;
	double time;

	/* Nothing reads this. It has to be an array of bytes, for the security cookies of the functions that have one of these on the stack. */
	byte unknown10[0x8];
};

struct rasterizer_scene_begin_parameters
{
	long scene_index;
	long depth_range;
	real depth;
};

/* ---------- prototypes */

void rasterizer_reset_state(void);
bool rasterizer_dump_target_to_bmp_file_safe(short rasterizer_target, char const *file_name);
void rasterizer_global_bloom_enter_cinematics(bool enter);
real rasterizer_distance_to_z_value(real distance, long z_value_type);
void rasterizer_set_target(short rasterizer_target, short mipmap_index, bool use_z);
void rasterizer_set_target_as_texture(short stage, short rasterizer_target, short max_mipmap);
void rasterizer_setup_windows_vertex_shader_constants(bool is_texture_camera, render_camera const &camera, render_projection const &projection, long rasterizer_target);
bool rasterizer_set_texture_direct(short stage, long bitmap_group_index, short bitmap_index, real lod_bias);
void rasterizer_set_rigid_node_matrix(s_model_skinning_matrix const *matrix);
void rasterizer_set_model_skinning(long region_index);
void rasterizer_solid_color_conspiracy(void);
unsigned long rasterizer_sample_hack_palette(long palette_index, long color_index);
long rasterizer_xbox_get_default_shader_implementation_index(long shader_index, long level_of_detail, long pass_index, long render_layer, bool skinned, bool first_person);
void rasterizer_set_vblank_callback(rasterizer_vblank_proc vblank_proc);
void rasterizer_set_wait_callback(rasterizer_wait_proc wait_proc);
bool rasterizer_wait_complete(void);
long rasterizer_vblank_callback(void const *data);
void rasterizer_crash_gpu(void);
void rasterizer_set_pixel_shader(struct pixel_shader const *pixel_shader);
bool rasterizer_set_texture_direct_non_blocking(short stage, long bitmap_group_index, short bitmap_index);
void rasterizer_clear(long clear_flags, unsigned long color_clear, real depth_clear, byte stencil_clear);
void rasterizer_setup_viewproj_xform(bool first_person_scale, bool reset_depth_range, render_projection const *projection, real *result);
void rasterizer_present(bitmap_data *screenshot_bitmap, bool depth_buffer);
void rasterizer_frame_begin(rasterizer_frame_begin_parameters const *parameters);
void rasterizer_frame_end(void);
bool rasterizer_window_begin(rasterizer_window_begin_parameters const *parameters);
void rasterizer_window_end(void);
bool rasterizer_scene_begin(rasterizer_scene_begin_parameters const *parameters);
bool rasterizer_scene_end(void);
void rasterizer_render_scene(bool lightmaps_only);
void rasterizer_interface_draw(void);
void rasterizer_postprocess_scene(long user_index, bool draw_lens_flares, bool draw_bloom);
void rasterizer_postprocess_frame(void);
void rasterizer_set_stencil_mode(short stencil_mode);
void rasterizer_set_stipple_mode(short stipple_mode);
void rasterizer_unset_hack_palette(long stage_index);
bool rasterizer_shader_submit_and_render_to_target(long shader_index, long layer_index, long layer_pass_index, long implementation_index, long rasterizer_target, bool draw_default_mesh_on_all_mipmaps);
void rasterizer_set_texture(short stage, e_bitmap_type type, e_bitmap_usage usage, long bitmap_group_index, short bitmap_index, real lod_bias);
bool rasterizer_initialize(void);
void rasterizer_initialize_subsystem(void);
void rasterizer_dispose(void);
void rasterizer_set_dirty_message(rectangle2d const *bounds, byte const *message, long pixel_intensity_scale);
void rasterizer_hud_begin(void);
void rasterizer_hud_end(void);
void rasterizer_set_vertex_shader(short vertex_shader_index);
void rasterizer_set_z_clipping(bool enable, real z_near, real z_far);
void rasterizer_global_bloom_initialize_for_new_map(void);
void rasterizer_flush_palettes_for_new_bsp(void);
bool rasterizer_recreate_device(bool unused);
bool rasterizer_frame_is_software(void);
bool rasterizer_is_initialized(void);
bool rasterizer_preinitialize(void);
bool rasterizer_allocate_vertex_buffer(long vertex_count, long vertex_size, long extra_size, long usage, void **out_hardware_format);
bool rasterizer_allocate_texture(long width, long height, long mipmap_count, long usage, short format, bool linear, void **out_hardware_format);
bool rasterizer_allocate_volume_texture(long width, long height, long depth, long mipmap_count, long usage, short format, void **out_hardware_format);
bool rasterizer_allocate_cube_texture(long width, long mipmap_count, long usage, short format, void **out_hardware_format);
void rasterizer_deallocate_texture(void *hardware_format);
bool rasterizer_allocate_palette(void **out_hardware_format);
void rasterizer_deallocate_palette(void *hardware_format);
long rasterizer_palette_type_get_data_size(long palette_type);
void rasterizer_set_framebuffer_blend_function(short framebuffer_blend_function);
bool rasterizer_set_texture_bitmap_data(short stage, bitmap_data const *bitmap, real lod_bias);
void rasterizer_get_texture_resolution(long stage_index, long *resolution_x, long *resolution_y);
void rasterizer_set_texture_stage_usage(long stage, long usage);
bool rasterizer_surface_lock(void const *surface, long *width, long *height, long *pitch, void **data);
bool rasterizer_acquire_pushbuffer_handle(s_pushbuffer_handle *handle, long size_request_in_dwords);
void rasterizer_release_pushbuffer_handle(s_pushbuffer_handle *handle);
bool rasterizer_allocate_index_buffer(long index_count, long usage, void **out_hardware_format);
void rasterizer_set_hack_palette(long stage_index, long palette_index);
void rasterizer_set_model_skinning_new(long model_skinning_memory_index, long region_index);
bool rasterizer_set_texture_non_blocking(short stage, e_bitmap_type type, e_bitmap_usage usage, long bitmap_group_index, short bitmap_index);

/* ---------- globals */

#ifdef _XBOX
extern D3DDevice *global_d3d_device;
#endif
extern long _cull_front;

#endif // __RASTERIZER_XBOX_MAIN_H__
