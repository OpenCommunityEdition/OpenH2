#ifndef __RASTERIZER_XBOX_PORN_BLOOM_H__
#define __RASTERIZER_XBOX_PORN_BLOOM_H__
#pragma once

/* ---------- forward declarations */

union real_point2d;
union real_rectangle2d;
union real_vector4d;

/* ---------- prototypes */

void rasterizer_bloom(void);
bool scale_up_setup(void *data);
bool scale_down_setup(void *data);
bool bloom_composite_setup(void *data);
bool bloom_generic_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);

#endif // __RASTERIZER_XBOX_PORN_BLOOM_H__
