#ifndef __SAMPLE_OCTREE_H__
#define __SAMPLE_OCTREE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tool/lightmaps/lightmap_memory.h"
#include "tool/lightmaps/photon_map.h"

#include <map>
#include <stack>

/* ---------- constants */

enum
{
	k_octree_node_count = 8,
	k_octree_node_block_bits = 10,
	k_octree_leaf_block_bits = 6,
	k_maximum_octree_leaf_elements = 16,
	k_maximum_octree_depth = 14
};

/* ---------- types */

/* The colors of samples on surfaces, to be found again by place and direction: a sparse grid of cells with an octree in each.
Nothing in the tool uses it. The names of the types and functions are ours, those of most members and locals come from
assertions and from the tables that the compiler left behind. */

class c_sample_grid;

/* a point in a cell, 0 to 65535 on each axis */
struct s_octree_point
{
	long x;
	long y;
	long z;
};

struct s_octree_bounds
{
	long x0;
	long x1;
	long y0;
	long y1;
	long z0;
	long z1;
};

struct s_octree_element
{
	word x;
	word y;
	word z;
	c_compressed_euler_angles2d normal;
	c_real_pixel32 color;
};

struct s_cell_index
{
	long x;
	long y;
	long z;
};

struct s_cell_index_compare_lt
{
	bool operator()(s_cell_index const &a, s_cell_index const &b) const
	{
		bool less;

		if (a.x < b.x)
		{
			less = true;
		}
		else if (a.x > b.x)
		{
			less = false;
		}
		else if (a.y < b.y)
		{
			less = true;
		}
		else if (a.y > b.y)
		{
			less = false;
		}
		else if (a.z < b.z)
		{
			less = true;
		}
		else
		{
			less = false;
		}

		return less;
	}
};

/* ---------- classes */

class c_sample_octree
{
public:
	c_sample_octree(c_sample_grid *grid);
	~c_sample_octree();

	long new_leaf();
	long new_node();
	void free_leaf(long leaf_index);
	class c_sample_octree_leaf *get_leaf(long leaf_index);
	class c_sample_octree_node *get_node(long node_index);
	void set_bounds(real_rectangle3d const *max_bounds);
	void add(real_point3d const *point, real_vector3d const *normal, real_rgb_radiance const *color);
	bool find_nearest(real_point3d const *point, real_vector3d const *normal, real maximum_distance, real *nearest_distance_squared, real_rgb_radiance *color);

private:
	friend class c_sample_octree_leaf;

	/* the index of a leaf has its highest bit set */
	long m_root_designator;
	real_rectangle3d m_bounds;
	c_sample_grid *m_grid;
};

class c_sample_octree_node
{
public:
	c_sample_octree_node();

	long add(s_octree_point const *point, s_octree_element const *element, s_octree_bounds const *bounds, c_sample_octree *octree, long depth);
	bool find_nearest(s_octree_point const *point, real_vector3d const *normal, real maximum_distance, real *nearest_distance_squared, real_rgb_radiance *color, s_octree_bounds const *bounds, c_sample_octree *octree);

	long m_children[k_octree_node_count];

private:
	long get_child_index(s_octree_point const *point, s_octree_bounds const *bounds);
	long get_child_indices(s_octree_point const *point, long radius, long *indices, s_octree_bounds const *bounds);
};

class c_sample_octree_leaf
{
public:
	c_sample_octree_leaf();

	long add(s_octree_point const *point, s_octree_element const *element, s_octree_bounds const *bounds, c_sample_octree *octree, long depth);
	bool find_nearest(s_octree_point const *point, real_vector3d const *normal, real maximum_distance, real *nearest_distance_squared, real_rgb_radiance *color, s_octree_bounds const *bounds, c_sample_octree *octree);

	s_octree_element m_elements[k_maximum_octree_leaf_elements];
	long m_element_count;
};

class c_sample_grid
{
public:
	c_sample_grid(real maximum_distance);
	~c_sample_grid();

	void clear();
	void add(real_point3d const *point, real_vector3d const *normal, real_rgb_radiance const *color);
	bool find_nearest(real_point3d const *point, real_vector3d const *normal, real_rgb_radiance *color);

private:
	friend class c_sample_octree;
	friend class c_sample_octree_leaf;
	typedef std::map<s_cell_index, c_sample_octree *, s_cell_index_compare_lt> t_cells;

	t_cells m_cells;
	real m_maximum_distance;
	c_lightmap_block_array<c_sample_octree_node, k_octree_node_block_bits> m_nodes;
	c_lightmap_block_array<c_sample_octree_leaf, k_octree_leaf_block_bits> m_leaves;
	std::stack<long> m_free_leaves;
	bool m_out_of_memory;
};

#endif // __SAMPLE_OCTREE_H__
