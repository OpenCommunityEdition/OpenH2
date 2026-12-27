#ifndef __BSP_CHOPPER_H__
#define __BSP_CHOPPER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"

/* ---------- forward declarations */

struct real_polygon3d;

/* ---------- types */

/* Walks down a bsp3d. The stack holds the designators of the nodes above the current one: the highest bit is set below the front child. */
class bsp_chopper
{
protected:
	bsp_chopper(long node_count, large_bsp3d_node const *const nodes, long plane_count, real_plane3d const *const planes, real epsilon, bool snap_to_plane);
	virtual ~bsp_chopper();

	void set_arrays(long node_count, large_bsp3d_node const *nodes, long plane_count, real_plane3d const *planes)
	{
		match_assert("e:\\h2v\\main\\source\\h2tool\\geometry\\collision_geometry\\bsp_chopper.h", 44, node_count>=0);
		match_assert("e:\\h2v\\main\\source\\h2tool\\geometry\\collision_geometry\\bsp_chopper.h", 45, (node_count>0)==(nodes!=NULL));
		match_assert("e:\\h2v\\main\\source\\h2tool\\geometry\\collision_geometry\\bsp_chopper.h", 46, plane_count>=0);
		match_assert("e:\\h2v\\main\\source\\h2tool\\geometry\\collision_geometry\\bsp_chopper.h", 47, (plane_count>0)==(planes!=NULL));

		this->node_count = node_count;
		this->nodes = nodes;
		this->plane_count = plane_count;
		this->planes = planes;
	}

	void set_epsilon(real epsilon, bool snap_to_plane)
	{
		this->epsilon = epsilon;
		this->snap_to_plane = snap_to_plane;
	}

	void push_node(long node_index, bool child_index)
	{
		match_assert("e:\\h2v\\main\\source\\h2tool\\geometry\\collision_geometry\\bsp_chopper.h", 63, current_depth < MAXIMUM_BSP3D_DEPTH);
		node_stack[current_depth] = LARGE_BSP3D_DESIGNATOR(node_index, child_index);
		current_depth++;
	}

	void pop_node()
	{
		match_assert("e:\\h2v\\main\\source\\h2tool\\geometry\\collision_geometry\\bsp_chopper.h", 69, current_depth > 0);
		current_depth--;
		node_stack[current_depth] = NONE;
	}

	large_bsp3d_node const &get_node(long node_index) const;
	real_plane3d const &get_plane(long plane_index) const;

	long node_count;
	large_bsp3d_node const *nodes;
	long plane_count;
	real_plane3d const *planes;
	real epsilon;
	bool snap_to_plane; // the epsilon only decides on which side something lies, the cut is on the plane
	long current_depth;
	long node_stack[MAXIMUM_BSP3D_DEPTH];
};

class bsp_line_chopper : public bsp_chopper
{
public:
	bsp_line_chopper(long node_count, large_bsp3d_node const *const nodes, long plane_count, real_plane3d const *const planes, real epsilon, bool snap_to_plane);

	void chop(real_point3d const *point, real_vector3d const *vector);

protected:
	virtual void leaf_handler(long leaf_index, real t0, real t1)
	{
	}

private:
	void chop_recursive(long child_index, real t0, real t1);

	real_point3d const *point;
	real_vector3d const *vector;
};

class bsp_polygon_chopper : public bsp_chopper
{
public:
	bsp_polygon_chopper(long node_count, large_bsp3d_node const *const nodes, long plane_count, real_plane3d const *const planes, real epsilon, bool snap_to_plane, bool scale_epsilon);

	void chop(real_polygon3d const &polygon, long polygon_plane_designator);

protected:
	virtual bool chop_polygon(long plane_index, real_polygon3d const &polygon, real_polygon3d &below_polygon, real_polygon3d &above_polygon);
	virtual bool node_handler(long node_index, real_polygon3d const &polygon);
	virtual void leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index)
	{
	}

	bool scale_epsilon; // by the sine of the angle between the plane of the polygon and the plane of the node
	long polygon_plane_designator;
	real_plane3d polygon_plane;

private:
	void chop_recursive(long child_index, real_polygon3d const &polygon, long on_node_index);
};

/* Chops a polygon on the plane of a node down both sides, and finds the pairs of leaves that touch in it. */
class bsp_connection_builder : public bsp_polygon_chopper
{
public:
	bsp_connection_builder(long node_count, large_bsp3d_node const *const nodes, long plane_count, real_plane3d const *const planes, real epsilon, bool snap_to_plane, bool scale_epsilon);

	void build_connections(real_polygon3d const &polygon, long polygon_plane_designator);

protected:
	virtual bool node_handler(long node_index, real_polygon3d const &polygon);
	virtual void leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index)
	{
	}
	virtual void connection_handler(long below_leaf_index, long above_leaf_index, real_polygon3d const &polygon)
	{
	}

private:
	void build_connections_recursive(long child_index, real_polygon3d const &polygon, long below_leaf_index, long above_child_index);
};

#endif // __BSP_CHOPPER_H__
