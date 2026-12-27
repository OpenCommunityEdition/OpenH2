#ifndef __SAMPLE_OCTREE_H__
#define __SAMPLE_OCTREE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"

/* ---------- constants */

enum
{
	k_octree_node_count = 8,
	k_octree_node_maximum_element_count = 16,
};

/* ---------- classes */

struct s_sample_octree_element
{
	real_point3d position;
	real_vector3d normal;
	real_rgb_color radiance;
};

/* A leaf holds samples, a node its eight children. */
class c_sample_octree_node
{
public:
	c_sample_octree_node()
	{
		m_element_count = 0;
		for (long child_index = 0; child_index < k_octree_node_count; child_index++)
		{
			m_children[child_index] = NULL;
		}
	}

	void init(real_rectangle3d const *bounds)
	{
		m_bounds = *bounds;
		m_is_leaf = true;
	}

	void add_element(s_sample_octree_element const *element);
	bool query_sample(real_point3d const *position, real_vector3d const *normal, real radius, real *distance_squared, real_rgb_color *radiance);

private:
	long classify_point(real_point3d const *position);
	long classify_point_with_radius(real_point3d const *position, real radius, long *child_indices);

	bool m_is_leaf;
	c_sample_octree_node *m_children[k_octree_node_count];
	s_sample_octree_element m_elements[k_octree_node_maximum_element_count];
	long m_element_count;
	real_rectangle3d m_bounds;
};

/* The indirect radiance at points that were computed already. */
class c_sample_octree
{
public:
	c_sample_octree();

	void init(real_rectangle3d const *max_bounds);
	void add_sample(real_point3d const *position, real_vector3d const *normal, real_rgb_color const *radiance);
	bool query_sample(real_point3d const *position, real_vector3d const *normal, real radius, real_rgb_color *radiance);

private:
	c_sample_octree_node *m_root;
	real_rectangle3d m_bounds;
};

#endif // __SAMPLE_OCTREE_H__
