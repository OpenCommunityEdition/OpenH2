#ifndef __RASTERIZER_WIDGETS_H__
#define __RASTERIZER_WIDGETS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"

/* ---------- constants */

/* The first types are those of the widgets that are attached to objects. */
enum e_rasterizer_widget_type
{
	_rasterizer_widget_type_sprite = 5,
	_rasterizer_widget_type_occlusion_test
};

enum e_rasterizer_widget_flags
{
	_rasterizer_widget_zbuffer_bit = 0,
	_rasterizer_widget_zbuffer_write_bit,
	k_rasterizer_widget_flags_count
};

/* ---------- forward declarations */

union real_point3d;

/* ---------- prototypes */

void rasterizer_widget_begin(short type, unsigned short flags);
bool rasterizer_widget_set_texture(short stage_index, long bitmap_group_index, short sequence_index);
void rasterizer_widget_set_tint_factor(real tint_factor);
void rasterizer_widget_set_zbuffer_enable(bool zbuffer_enable);
void rasterizer_widget_end(void);
long rasterizer_widget_submit_occlusion_test(real_point3d const *point, real radius, long index);
long rasterizer_widget_get_occlusion_test_result(long index);
void rasterizer_widget_submit(long object_index, long widget_index, real_point3d const *centroid, void (*render_proc)(long, long));

#endif // __RASTERIZER_WIDGETS_H__
