#ifndef __BITMAP_DRAWING_H__
#define __BITMAP_DRAWING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_bitmap_copy_blend_bit = 0,
	_bitmap_copy_modulate_bit,
	NUMBER_OF_BITMAP_COPY_FLAGS
};

/* ---------- forward declarations */

struct bitmap_data;
union point2d;
union real_point2d;
union real_rectangle2d;
union rectangle2d;

/* ---------- prototypes */

void bitmap_draw_line(bitmap_data *destination, unsigned long color, rectangle2d const *clip_rectangle, real_point2d const *p0, real_point2d const *p1);
void bitmap_fill_rectangle(bitmap_data *destination, unsigned long color, rectangle2d const *rectangle, rectangle2d const *clip_rectangle);
void bitmap_copy(bitmap_data *destination, point2d const *destination_point, rectangle2d const *destination_clip_rectangle, bitmap_data const *source, rectangle2d const *source_rectangle, unsigned long color, short flags);
void bitmap_tile_and_bevel_rectangle(bitmap_data *destination, long bitmap_group_index, short sequence_index, rectangle2d const *rectangle, rectangle2d const *clip_rectangle, unsigned long color, long flags);
void bitmap_frame_rectangle(bitmap_data *destination, unsigned long color, real_rectangle2d const *bounds, rectangle2d const *clip_rectangle);

#endif // __BITMAP_DRAWING_H__
