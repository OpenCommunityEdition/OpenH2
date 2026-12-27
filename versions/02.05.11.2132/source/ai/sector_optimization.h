#ifndef __SECTOR_OPTIMIZATION_H__
#define __SECTOR_OPTIMIZATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_point3d;

/* ---------- prototypes */

bool sectors_optimize(bool verbose);
bool collapse_link(long link_index, long *degenerate_sector_count, bool fuse);
bool test_curvature_3_points(real_point3d *p0, real_point3d *p1, real_point3d *p2, real_point3d *p3, short projection, bool projection_sign);

#endif // __SECTOR_OPTIMIZATION_H__
