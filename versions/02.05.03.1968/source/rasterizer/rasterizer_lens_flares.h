#ifndef __RASTERIZER_LENS_FLARES_H__
#define __RASTERIZER_LENS_FLARES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"

/* ---------- constants */

enum
{
	MAXIMUM_LENS_FLARES_PER_FRAME = 1024,
	MAXIMUM_LENS_FLARES_PER_LIGHT = 8,
	MAXIMUM_LENS_FLARE_WINDOWS = 4
};

/* rasterizer_lens_flare_submit_parameters.light_index */
enum
{
	_lens_flare_parameters_light_index_structure_bit = 15,
	_lens_flare_parameters_light_index_mask = MASK(_lens_flare_parameters_light_index_structure_bit)
};

/* rasterizer_lens_flare_submit_parameters.compressed_window_index */
enum
{
	_lens_flare_window_index_first_person_bit = 7,
	_lens_flare_window_index_mask = ~FLAG(_lens_flare_window_index_first_person_bit)
};

/* ---------- forward declarations */

struct lens_flare_definition;

/* ---------- types */

struct rasterizer_lens_flare_submit_parameters
{
	lens_flare_definition const *definition;
	real_point3d position;
	unsigned long compressed_direction;
	unsigned long compressed_up;
	unsigned long compressed_light_color;
	short light_identifier;
	short light_index;
	short lens_flare_index;
	byte compressed_window_index;
	byte compressed_light_scale;
	long internal__occlusion_pixels;
};

/* ---------- prototypes */

void rasterizer_lens_flare_submit(rasterizer_lens_flare_submit_parameters const *parameters);
void rasterizer_lens_flares_submit_occlusion_tests(void);
void rasterizer_lens_flares_draw(void);
void rasterizer_lens_flares_reset_for_new_map(void);
void rasterizer_lens_flares_begin_for_new_frame(void);

#endif // __RASTERIZER_LENS_FLARES_H__
