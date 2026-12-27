#ifndef __RASTERIZER_XBOX_TEXT_H__
#define __RASTERIZER_XBOX_TEXT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_argb_color;
union rectangle2d;

/* ---------- prototypes */

void rasterizer_screen_box_begin(void);
void rasterizer_screen_box_draw(rectangle2d const *box, real_argb_color const *color);
void rasterizer_screen_box_end(void);

#endif // __RASTERIZER_XBOX_TEXT_H__
