#ifndef __RASTERIZER_OCCLUSION_H__
#define __RASTERIZER_OCCLUSION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_rasterizer_occlusion_attachment_type
{
	_rasterizer_occlusion_attachment_type_object = 0,
	_rasterizer_occlusion_attachment_type_effect,
	_rasterizer_occlusion_attachment_type_light,
	_rasterizer_occlusion_attachment_type_sky,
	_rasterizer_occlusion_attachment_type_lens_flare_inner,
	_rasterizer_occlusion_attachment_type_water,
	k_rasterizer_occlusion_attachment_type_count
};

/* ---------- types */

struct s_rasterizer_occlusion_attachment_info
{
	bool first_person;
	long player_window_index;
	long type;
	long index;
	long subindex;
};

struct s_rasterizer_occlusion_result
{
	long total_pixel_count;
	real persistent_occlusion_fraction;
	bool stale;
};

/* ---------- prototypes */

void rasterizer_occlusion_initialize(void);
void rasterizer_occlusion_dispose(void);
void rasterizer_occlusion_initialize_for_new_map(void);
void rasterizer_occlusion_dispose_from_old_map(void);
void rasterizer_occlusion_frame_begin(void);
void rasterizer_occlusion_player_window_begin(long player_window_index);
void rasterizer_occlusion_player_window_end(void);
void rasterizer_occlusion_update_visibility_test_results(void);
long rasterizer_occlusion_submit(s_rasterizer_occlusion_attachment_info const *attachment, void *user_data, long user_data_size);
void rasterizer_occlusion_link(long parent_occlusion_index, long child_occlusion_index);
void rasterizer_occlusion_iterate(long player_window_index, unsigned long attachment_type_mask, long *occlusion_indices, long occlusion_index_count, bool submit_visibility_tests, long (*callback_func)(void const *occlusion_data, void *user_data));
real rasterizer_occlusion_get_persistent_occlusion_fraction(void const *occlusion_data, bool ignore_child_occlusion);
long rasterizer_occlusion_get_attachment_type(void const *occlusion_data);
bool rasterizer_occlusion_query(long occlusion_index, s_rasterizer_occlusion_attachment_info *attachment, void *user_data, long *user_data_size, s_rasterizer_occlusion_result *result);
void rasterizer_occlusion_clear(long player_window_index, long attachment_type_mask, long attachment_index);
bool rasterizer_occlusion_set_sphere(union real_point3d const *center, real radius, void *occlusion_data);
long rasterizer_occlusion_get_count(void);

#endif // __RASTERIZER_OCCLUSION_H__
