#ifndef __BITMAP_PALETTES_H__
#define __BITMAP_PALETTES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_entries_in_palette_count = 256
};

/* ---------- forward declarations */

struct bitmap_data;
union real_argb_color;

/* ---------- prototypes */

long bitmap_generate_vector_palette(unsigned long **palette);
bool bitmap_palettize(bitmap_data const *source_bitmap, bool vectors, bool dither, unsigned long const *palette, bitmap_data *destination_bitmap, short mipmap_index);
unsigned char bitmap_palette_find_closest_match(bool vectors, unsigned long const *palette, real_argb_color const *color);
#ifndef _XBOX
long bitmap_generate_octagon_vector_palette(unsigned long *palette, char *description, long description_size, short grid_size, short clip_size, real range, real density);
long bitmap_generate_spiral_vector_palette(unsigned long *palette, char *description, long description_size, long central_grid_radius, real spiral_theta, real initial_growth, real maximum_phi);
#endif

/* ---------- globals */

extern unsigned long global_vector_palette[k_entries_in_palette_count];

#endif // __BITMAP_PALETTES_H__
