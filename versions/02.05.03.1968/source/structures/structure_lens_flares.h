#ifndef __STRUCTURE_LENS_FLARES_H__
#define __STRUCTURE_LENS_FLARES_H__
#pragma once

/* ---------- types */

union real_point3d;
struct structure_bsp;

/* ---------- prototypes */

long cluster_index_from_point(structure_bsp const *structure_bsp, real_point3d const *point);
void structure_lens_flares_place(void);
bool build_structure_lens_flares(structure_bsp *structure_bsp);

#endif // __STRUCTURE_LENS_FLARES_H__
