#ifndef __BSP3D_H__
#define __BSP3D_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
#ifdef TAG_BUILD
	MAXIMUM_NODES_PER_BSP3D = 131072,
	MAXIMUM_PLANES_PER_BSP3D = 65536,
	MAXIMUM_LEAVES_PER_BSP3D = 65536,
#endif
	MAXIMUM_BSP3D_DEPTH = 128
};

/* Child indices with the leaf flag are indices of leaves. */
enum
{
	k_bsp3d_leaf_flag = FLAG(23),
	k_bsp3d_child_index_mask = MASK(23),
	k_large_bsp3d_leaf_flag = FLAG(31),
#ifdef OPENH2_NATIVE
	/* port: keep the low 31 bits without overflowing a signed constant. */
	k_large_bsp3d_child_index_mask = ~k_large_bsp3d_leaf_flag
#else
	k_large_bsp3d_child_index_mask = MASK(31)
#endif
};

/* A plane designator is the index of a plane and this flag for its back side. */
enum
{
	k_bsp3d_plane_designator_back_flag = FLAG(15),
	k_bsp3d_plane_designator_index_mask = MASK(15)
};

/* bsp3d_plane_test_point */
enum
{
	_bsp3d_plane_test_back = 0,
	_bsp3d_plane_test_front,
	_bsp3d_plane_test_on
};

#ifdef TAG_BUILD
/* how thick the planes of a bsp are, for the tools that build it */
#define _bsp3d_epsilon (1.0f / 4096.0f)
#endif

/* ---------- macros */

#ifdef TAG_BUILD
#define LARGE_BSP3D_CHILD_INDEX_IS_LEAF(child_index) TEST_MASK(child_index, k_large_bsp3d_leaf_flag)
#define LARGE_BSP3D_CHILD_INDEX_FROM_LEAF_INDEX(leaf_index) ((leaf_index) | k_large_bsp3d_leaf_flag)
#define LARGE_BSP3D_LEAF_INDEX_FROM_CHILD_INDEX(child_index) ((child_index) != NONE ? ((child_index) & k_large_bsp3d_child_index_mask) : NONE)

/* The designators of a large bsp3d: the highest bit is the back side of a plane, or the front child of a node. */
#define LARGE_BSP3D_DESIGNATOR(index, flag) (((index) & MASK(31)) | ((flag) ? FLAG(31) : 0))
#define LARGE_BSP3D_DESIGNATOR_INDEX(designator) ((designator) & MASK(31))
#define LARGE_BSP3D_DESIGNATOR_FLAG(designator) TEST_FLAG(designator, 31)
#endif

/* ---------- forward declarations */

struct bsp3d;
struct real_plane3d;
union real_point3d;

/* ---------- prototypes */

long bsp3d_test_point(bsp3d const *bsp, long node_index, real_point3d const *point);
real_plane3d *bsp3d_get_plane_from_designator(bsp3d const *bsp, long plane_designator, real_plane3d *result);
long bsp3d_clip_line_to_leaves(bsp3d const *bsp, long node_index, real_point3d const *p0, real_point3d const *p1, void (*handler)(real_point3d const *, real_point3d const *, long, void *), void *user_data);
long bsp3d_clip_polygon_to_leaves(bsp3d const *bsp, long root_node_index, real_point3d const *vertices, short vertex_count, real epsilon, void (*handler)(real_point3d const *, short, long, long, void *), void *user_data);
byte bsp3d_plane_test_point(real_plane3d const *plane, real_point3d const *point, real *d_reference);

#endif // __BSP3D_H__
