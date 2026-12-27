#ifndef __BSP2D_H__
#define __BSP2D_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	MAXIMUM_NODES_PER_BSP2D = 131072
};

/* Child indices with the leaf flag are indices of surfaces. */
enum
{
	k_small_bsp2d_leaf_flag = FLAG(15),
	k_small_bsp2d_child_index_mask = MASK(15),
	k_large_bsp2d_leaf_flag = FLAG(31),
	k_large_bsp2d_child_index_mask = MASK(31)
};

/* ---------- forward declarations */

struct bsp2d;
union real_point2d;

/* ---------- prototypes */

long small_bsp2d_test_point_node_offset(bsp2d const *bsp, real_point2d const *point, long root_index);
long small_bsp2d_test_point(bsp2d const *bsp, real_point2d const *point, long child_index);
long large_bsp2d_test_point(bsp2d const *bsp, real_point2d const *point, long child_index);

#endif // __BSP2D_H__
