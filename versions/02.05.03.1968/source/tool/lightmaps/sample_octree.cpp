/* ---------- headers */

#include "tool/lightmaps/sample_octree.h"

/* ---------- constants */

#define THIS_FILE "lightmaps\\sample_octree.cpp"

/* The normals of a sample and of a point that uses it may differ this much. */
#define SAMPLE_NORMAL_MINIMUM_DOT_PRODUCT 0.95f

/* ---------- code */

c_sample_octree::c_sample_octree()
{
	m_root = NULL;
}

void c_sample_octree::init(real_rectangle3d const *max_bounds)
{
	match_assert(THIS_FILE, 36, m_root==NULL);
	match_assert(THIS_FILE, 37, max_bounds);

	m_bounds = *max_bounds;
	m_root = new c_sample_octree_node;
	m_root->init(max_bounds);
}

void c_sample_octree::add_sample(real_point3d const *position, real_vector3d const *normal, real_rgb_color const *radiance)
{
	s_sample_octree_element element;

	element.position = *position;
	element.normal = *normal;
	element.radiance = *radiance;

	match_assert(THIS_FILE, 57, m_root);
	m_root->add_element(&element);
}

bool c_sample_octree::query_sample(real_point3d const *position, real_vector3d const *normal, real radius, real_rgb_color *radiance)
{
	real distance_squared;

	match_assert(THIS_FILE, 71, m_root!=NULL);
	return m_root->query_sample(position, normal, radius, &distance_squared, radiance);
}

long c_sample_octree_node::classify_point(real_point3d const *position)
{
	long child_indices[k_octree_node_count];
	long child_count = classify_point_with_radius(position, 0.0f, child_indices);

	match_assert(THIS_FILE, 87, child_count==1);
	return child_indices[0];
}

void c_sample_octree_node::add_element(s_sample_octree_element const *element)
{
	static long recursion_depth;

	recursion_depth++;
	if (recursion_depth < 32)
	{
		if (m_is_leaf)
		{
			if (m_element_count == k_octree_node_maximum_element_count)
			{
				real_point3d center;
				long x;
				long y;
				long z;
				long element_index;

				center.x = (m_bounds.x0 + m_bounds.x1) * 0.5f;
				center.y = (m_bounds.y0 + m_bounds.y1) * 0.5f;
				center.z = (m_bounds.z0 + m_bounds.z1) * 0.5f;

				for (x = 0; x < 2; x++)
				{
					for (y = 0; y < 2; y++)
					{
						for (z = 0; z < 2; z++)
						{
							real_rectangle3d child_bounds = m_bounds;
							long child_index = x * 4 + y * 2 + z;

							child_bounds.m[0][x == 0] = center.x;
							child_bounds.m[1][y == 0] = center.y;
							child_bounds.m[2][z == 0] = center.z;

							m_children[child_index] = new c_sample_octree_node;
							m_children[child_index]->init(&child_bounds);
						}
					}
				}

				m_is_leaf = false;
				for (element_index = 0; element_index < m_element_count; element_index++)
				{
					add_element(&m_elements[element_index]);
				}
				m_element_count = 0;

				add_element(element);
			}
			else
			{
				m_elements[m_element_count] = *element;
				m_element_count++;
			}
		}
		else
		{
			m_children[classify_point(&element->position)]->add_element(element);
		}
	}

	if (recursion_depth == 100)
	{
		debug_break();
	}
	recursion_depth--;
}

long c_sample_octree_node::classify_point_with_radius(real_point3d const *position, real radius, long *child_indices)
{
	long child_count = 0;
	real_point3d center;

	center.x = (m_bounds.x0 + m_bounds.x1) * 0.5f;
	center.y = (m_bounds.y0 + m_bounds.y1) * 0.5f;
	center.z = (m_bounds.z0 + m_bounds.z1) * 0.5f;

	if (center.x >= position->x - radius)
	{
		if (center.y >= position->y - radius)
		{
			if (center.z >= position->z - radius)
			{
				child_indices[child_count++] = 0;
			}
			else if (center.z < position->z + radius)
			{
				child_indices[child_count++] = 1;
			}
		}
		else if (center.y < position->y + radius)
		{
			if (center.z >= position->z - radius)
			{
				child_indices[child_count++] = 2;
			}
			else if (center.z < position->z + radius)
			{
				child_indices[child_count++] = 3;
			}
		}
	}
	else if (center.x < position->x + radius)
	{
		if (center.y >= position->y - radius)
		{
			if (center.z >= position->z - radius)
			{
				child_indices[child_count++] = 4;
			}
			else if (center.z < position->z + radius)
			{
				child_indices[child_count++] = 5;
			}
		}
		else if (center.y < position->y + radius)
		{
			if (center.z >= position->z - radius)
			{
				child_indices[child_count++] = 6;
			}
			else if (center.z < position->z + radius)
			{
				child_indices[child_count++] = 7;
			}
		}
	}

	return child_count;
}

bool c_sample_octree_node::query_sample(real_point3d const *position, real_vector3d const *normal, real radius, real *distance_squared, real_rgb_color *radiance)
{
	real closest_distance_squared = (radius * radius);
	bool found = false;

	if (m_is_leaf)
	{
		for (long element_index = 0; element_index < m_element_count; element_index++)
		{
			s_sample_octree_element const *element = &m_elements[element_index];
			real element_distance_squared = distance_squared3d(position, &element->position);

			if (element_distance_squared < closest_distance_squared && dot_product3d(normal, &element->normal) > SAMPLE_NORMAL_MINIMUM_DOT_PRODUCT)
			{
				closest_distance_squared = element_distance_squared;
				*radiance = element->radiance;
				found = true;
			}
		}
	}
	else
	{
		long child_indices[k_octree_node_count];
		long child_count = classify_point_with_radius(position, closest_distance_squared, child_indices);

		match_assert(THIS_FILE, 334, child_count>0 && child_count<k_octree_node_count);

		for (long child_index = 0; child_index < child_count; child_index++)
		{
			real child_distance_squared;

			if (m_children[child_indices[child_index]]->query_sample(position, normal, radius, &child_distance_squared, radiance))
			{
				closest_distance_squared = child_distance_squared;
				found = true;
			}
		}
	}

	*distance_squared = closest_distance_squared;
	return found;
}
