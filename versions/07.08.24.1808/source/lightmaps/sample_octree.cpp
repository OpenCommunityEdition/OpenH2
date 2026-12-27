/* ---------- headers */

#include "lightmaps/sample_octree.h"

#include "cseries/cseries_errors.h"
#include "cseries/track_memory.h"
#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE ".\\lightmaps\\sample_octree.cpp"

#define SAMPLE_CELL_SIZE 10.0f

/* the normal of a sample may differ so much from the one that is looked for */
#define NORMAL_TOLERANCE 0.05f

#define OCTREE_LEAF_FLAG 0x80000000

/* ---------- macros */

#define OCTREE_INDEX(designator) ((designator) & ~OCTREE_LEAF_FLAG)
#define OCTREE_DESIGNATOR_IS_LEAF(designator) ((designator) & OCTREE_LEAF_FLAG)
#define OCTREE_LEAF_DESIGNATOR(leaf_index) (((leaf_index) & ~OCTREE_LEAF_FLAG) | OCTREE_LEAF_FLAG)

/* ---------- prototypes */

static void get_sample_cell_index(real_point3d const *point, s_cell_index *cell_index);
static void get_sample_cell_bounds(s_cell_index const *cell_index, real_rectangle3d *bounds);
static void get_sample_cell_ranges(real_point3d const *point, real distance, long *x_range, long *y_range, long *z_range);
static void get_sub_bounds(s_octree_bounds const *bounds, long child_index, s_octree_bounds *sub_bounds);
static real get_distance_squared(s_octree_point const *point, s_octree_element const *element);
static real octree_coordinate_to_real(long coordinate);
static void set_element_point(s_octree_point const *point, s_octree_element *element);
static void real_point3d_to_octree_point(real_point3d const *point, real_rectangle3d const *bounds, s_octree_point *octree_point);
static long real_to_octree_coordinate(real coordinate);

/* ---------- public code */

c_sample_octree::c_sample_octree(c_sample_grid *grid) :
	m_root_designator(NONE),
	m_grid(grid)
{
}

c_sample_octree::~c_sample_octree()
{
}

long c_sample_octree::new_leaf()
{
	long leaf_index = NONE;

	if (m_grid->m_free_leaves.empty())
	{
		leaf_index = m_grid->m_leaves.push_back(c_sample_octree_leaf());
	}
	else
	{
		leaf_index = m_grid->m_free_leaves.top();
		m_grid->m_free_leaves.pop();
	}

	return leaf_index;
}

c_sample_octree_leaf::c_sample_octree_leaf()
{
	m_element_count = 0;
}

long c_sample_octree::new_node()
{
	long node_index = NONE;

	node_index = m_grid->m_nodes.push_back(c_sample_octree_node());

	return node_index;
}

c_sample_octree_node::c_sample_octree_node()
{
	csmemset(m_children, NONE, sizeof(m_children));
}

void c_sample_octree::free_leaf(long leaf_index)
{
	m_grid->m_free_leaves.push(leaf_index);
}

c_sample_octree_leaf *c_sample_octree::get_leaf(long leaf_index)
{
	return &m_grid->m_leaves[leaf_index];
}

c_sample_octree_node *c_sample_octree::get_node(long node_index)
{
	return &m_grid->m_nodes[node_index];
}

void c_sample_octree::set_bounds(real_rectangle3d const *max_bounds)
{
	match_assert(THIS_FILE, 92, m_root_designator==NONE);
	match_assert(THIS_FILE, 93, max_bounds);

	m_bounds = *max_bounds;

	long leaf_index = new_leaf();

	m_root_designator = OCTREE_LEAF_DESIGNATOR(leaf_index);
}

void c_sample_octree::add(real_point3d const *point, real_vector3d const *normal, real_rgb_radiance const *color)
{
	s_octree_element element;
	s_octree_bounds initial_bounds;
	real_euler_angles2d normal_angles;
	s_octree_point fixed_point;
	long new_root_designator;

	euler_angles2d_from_vector3d(&normal_angles, normal);
	real_point3d_to_octree_point(point, &m_bounds, &fixed_point);
	set_element_point(&fixed_point, &element);
	element.normal.set(&normal_angles);
	element.color.set(color);

	initial_bounds.x0 = initial_bounds.y0 = initial_bounds.z0 = 0;
	initial_bounds.x1 = initial_bounds.y1 = initial_bounds.z1 = UNSIGNED_SHORT_MAX;

	match_assert(THIS_FILE, 127, m_root_designator!=NONE);

	if (OCTREE_DESIGNATOR_IS_LEAF(m_root_designator))
	{
		c_sample_octree_leaf *leaf = get_leaf(OCTREE_INDEX(m_root_designator));

		new_root_designator = leaf->add(&fixed_point, &element, &initial_bounds, this, 0);
	}
	else
	{
		c_sample_octree_node *node = get_node(OCTREE_INDEX(m_root_designator));

		new_root_designator = node->add(&fixed_point, &element, &initial_bounds, this, 0);
	}

	if (new_root_designator != NONE)
	{
		free_leaf(OCTREE_INDEX(m_root_designator));
		m_root_designator = new_root_designator;
	}
}

bool c_sample_octree::find_nearest(real_point3d const *point, real_vector3d const *normal, real maximum_distance, real *nearest_distance_squared, real_rgb_radiance *color)
{
	real best_distance_squared = maximum_distance * maximum_distance;
	bool found;
	s_octree_point fixed_point;
	s_octree_bounds initial_bounds;

	real_point3d_to_octree_point(point, &m_bounds, &fixed_point);

	initial_bounds.x0 = initial_bounds.y0 = initial_bounds.z0 = 0;
	initial_bounds.x1 = initial_bounds.y1 = initial_bounds.z1 = UNSIGNED_SHORT_MAX;

	match_assert(THIS_FILE, 172, m_root_designator!=NONE);

	if (OCTREE_DESIGNATOR_IS_LEAF(m_root_designator))
	{
		c_sample_octree_leaf *leaf = get_leaf(OCTREE_INDEX(m_root_designator));

		found = leaf->find_nearest(&fixed_point, normal, maximum_distance, &best_distance_squared, color, &initial_bounds, this);
	}
	else
	{
		c_sample_octree_node *node = get_node(OCTREE_INDEX(m_root_designator));

		found = node->find_nearest(&fixed_point, normal, maximum_distance, &best_distance_squared, color, &initial_bounds, this);
	}

	*nearest_distance_squared = best_distance_squared;

	return found;
}

long c_sample_octree_node::get_child_index(s_octree_point const *point, s_octree_bounds const *bounds)
{
	long indices[k_octree_node_count];
	long child_count = get_child_indices(point, 0, indices, bounds);

	match_assert(THIS_FILE, 213, child_count==1);

	return indices[0];
}

/* the children within the radius of the point: the original goes to one child on each axis and leaves its neighbor out */
long c_sample_octree_node::get_child_indices(s_octree_point const *point, long radius, long *indices, s_octree_bounds const *bounds)
{
	long child_count = 0;
	s_octree_point midpoint;

	midpoint.x = (bounds->x0 + bounds->x1 + 1) >> 1;
	midpoint.y = (bounds->y0 + bounds->y1 + 1) >> 1;
	midpoint.z = (bounds->z0 + bounds->z1 + 1) >> 1;

	if (midpoint.x >= point->x - radius)
	{
		if (midpoint.y >= point->y - radius)
		{
			if (midpoint.z >= point->z - radius)
			{
				indices[child_count] = 0;
				child_count++;
			}
			else if (midpoint.z < point->z + radius)
			{
				indices[child_count] = 1;
				child_count++;
			}
		}
		else if (midpoint.y < point->y + radius)
		{
			if (midpoint.z >= point->z - radius)
			{
				indices[child_count] = 2;
				child_count++;
			}
			else if (midpoint.z < point->z + radius)
			{
				indices[child_count] = 3;
				child_count++;
			}
		}
	}
	else if (midpoint.x < point->x + radius)
	{
		if (midpoint.y >= point->y - radius)
		{
			if (midpoint.z >= point->z - radius)
			{
				indices[child_count] = 4;
				child_count++;
			}
			else if (midpoint.z < point->z + radius)
			{
				indices[child_count] = 5;
				child_count++;
			}
		}
		else if (midpoint.y < point->y + radius)
		{
			if (midpoint.z >= point->z - radius)
			{
				indices[child_count] = 6;
				child_count++;
			}
			else if (midpoint.z < point->z + radius)
			{
				indices[child_count] = 7;
				child_count++;
			}
		}
	}

	return child_count;
}

/* the result of the two add functions is what takes the place of a full leaf, or NONE */
long c_sample_octree_node::add(s_octree_point const *point, s_octree_element const *element, s_octree_bounds const *bounds, c_sample_octree *octree, long depth)
{
	long child_index = get_child_index(point, bounds);
	long child_designator = m_children[child_index];
	s_octree_bounds sub_bounds;
	long new_child_designator;

	get_sub_bounds(bounds, child_index, &sub_bounds);

	if (OCTREE_DESIGNATOR_IS_LEAF(child_designator))
	{
		c_sample_octree_leaf *leaf = octree->get_leaf(OCTREE_INDEX(child_designator));

		new_child_designator = leaf->add(point, element, &sub_bounds, octree, depth + 1);
	}
	else
	{
		c_sample_octree_node *node = octree->get_node(OCTREE_INDEX(child_designator));

		new_child_designator = node->add(point, element, &sub_bounds, octree, depth + 1);
	}

	if (new_child_designator != NONE)
	{
		octree->free_leaf(OCTREE_INDEX(m_children[child_index]));
		m_children[child_index] = new_child_designator;
	}

	return NONE;
}

long c_sample_octree_leaf::add(s_octree_point const *point, s_octree_element const *element, s_octree_bounds const *bounds, c_sample_octree *octree, long depth)
{
	long new_designator;

	if (m_element_count == k_maximum_octree_leaf_elements)
	{
		if (depth < k_maximum_octree_depth)
		{
			long x;
			long y;
			long z;
			long element_index;
			long node_index = octree->new_node();

			if (node_index != NONE)
			{
				c_sample_octree_node *node = octree->get_node(node_index);

				for (x = 0; x < 2; x++)
				{
					for (y = 0; y < 2; y++)
					{
						for (z = 0; z < 2; z++)
						{
							long child_index = x * 4 + y * 2 + z;
							long leaf_index = octree->new_leaf();

							octree->get_leaf(leaf_index)->m_element_count = 0;
							node->m_children[child_index] = OCTREE_LEAF_DESIGNATOR(leaf_index);
						}
					}
				}

				/* all elements go to the child of the new point */
				for (element_index = 0; element_index < m_element_count; element_index++)
				{
					node->add(point, &m_elements[element_index], bounds, octree, depth);
				}

				node->add(point, element, bounds, octree, depth);
				new_designator = OCTREE_INDEX(node_index);
			}
			else
			{
				error(_error_silent, c_string_resource(3871).c_str());
				octree->m_grid->m_out_of_memory = true;
				new_designator = NONE;
			}
		}
		else
		{
			new_designator = NONE;
		}
	}
	else
	{
		match_vassert(THIS_FILE, 402, m_element_count + 1 >= 0 && m_element_count + 1 < k_maximum_octree_leaf_elements, "m_element_count + 1 >= 0 && m_element_count + 1 < 16");

		m_elements[m_element_count] = *element;
		m_element_count++;
		new_designator = NONE;
	}

	return new_designator;
}

bool c_sample_octree_node::find_nearest(s_octree_point const *point, real_vector3d const *normal, real maximum_distance, real *nearest_distance_squared, real_rgb_radiance *color, s_octree_bounds const *bounds, c_sample_octree *octree)
{
	real normal_tolerance = NORMAL_TOLERANCE;
	real best_distance_squared = maximum_distance * maximum_distance;
	bool found = false;
	long child_indices[k_octree_node_count];
	long child;
	long child_count = get_child_indices(point, (long)best_distance_squared, child_indices, bounds);

	match_assert(THIS_FILE, 433, child_count>0 && child_count<k_octree_node_count);

	for (child = 0; child < child_count; child++)
	{
		real current_distance_squared;
		s_octree_bounds sub_bounds;
		long child_index = child_indices[child];
		long child_designator = m_children[child_index];

		get_sub_bounds(bounds, child_index, &sub_bounds);

		if (OCTREE_DESIGNATOR_IS_LEAF(child_designator))
		{
			c_sample_octree_leaf *leaf = octree->get_leaf(OCTREE_INDEX(child_designator));

			if (leaf->find_nearest(point, normal, maximum_distance, &current_distance_squared, color, &sub_bounds, octree))
			{
				best_distance_squared = current_distance_squared;
				found = true;
			}
		}
		else
		{
			c_sample_octree_node *node = octree->get_node(OCTREE_INDEX(child_designator));

			if (node->find_nearest(point, normal, maximum_distance, &current_distance_squared, color, &sub_bounds, octree))
			{
				best_distance_squared = current_distance_squared;
				found = true;
			}
		}
	}

	*nearest_distance_squared = best_distance_squared;

	return found;
}

bool c_sample_octree_leaf::find_nearest(s_octree_point const *point, real_vector3d const *normal, real maximum_distance, real *nearest_distance_squared, real_rgb_radiance *color, s_octree_bounds const *bounds, c_sample_octree *octree)
{
	real normal_tolerance = NORMAL_TOLERANCE;
	real best_distance_squared = maximum_distance * maximum_distance;
	bool found = false;

	for (long element_index = 0; element_index < m_element_count; element_index++)
	{
		s_octree_element *element = &m_elements[element_index];
		real distance_squared = get_distance_squared(point, element);

		if (distance_squared >= 0.0f && distance_squared < best_distance_squared)
		{
			real_vector3d element_normal;

			element->normal.get_vector(&element_normal);

			if (dot_product3d(normal, &element_normal) > 1.0f - normal_tolerance)
			{
				best_distance_squared = distance_squared;
				element->color.get(color);
				found = true;
			}
		}
	}

	*nearest_distance_squared = best_distance_squared;

	return found;
}

c_sample_grid::c_sample_grid(real maximum_distance) :
	m_maximum_distance(maximum_distance)
{
}

c_sample_grid::~c_sample_grid()
{
	clear();
}

void c_sample_grid::clear()
{
	t_cells::iterator iter;

	for (iter = m_cells.begin(); iter != m_cells.end(); ++iter)
	{
		if ((*iter).second)
		{
			match_delete(THIS_FILE, 537, (*iter).second);
		}
	}

	m_cells.clear();
	m_nodes.clear();
	m_leaves.clear();
}

void c_sample_grid::add(real_point3d const *point, real_vector3d const *normal, real_rgb_radiance const *color)
{
	s_cell_index sample_cell_index;

	get_sample_cell_index(point, &sample_cell_index);
	m_out_of_memory = false;

	if (!m_cells[sample_cell_index])
	{
		real_rectangle3d current_cell_bounds;

		m_cells[sample_cell_index] = match_new(THIS_FILE, 619, c_sample_octree)(this);
		get_sample_cell_bounds(&sample_cell_index, &current_cell_bounds);
		m_cells[sample_cell_index]->set_bounds(&current_cell_bounds);
	}

	m_cells[sample_cell_index]->add(point, normal, color);

	if (m_out_of_memory)
	{
		error(_error_silent, c_string_resource(3872).c_str());
		clear();
	}
}

static void get_sample_cell_index(real_point3d const *point, s_cell_index *cell_index)
{
	cell_index->x = (long)ceil(point->x / SAMPLE_CELL_SIZE);
	cell_index->y = (long)ceil(point->y / SAMPLE_CELL_SIZE);
	cell_index->z = (long)ceil(point->z / SAMPLE_CELL_SIZE);
}

static void get_sample_cell_bounds(s_cell_index const *cell_index, real_rectangle3d *bounds)
{
	bounds->x0 = (cell_index->x - 1) * SAMPLE_CELL_SIZE;
	bounds->x1 = cell_index->x * SAMPLE_CELL_SIZE;
	bounds->y0 = (cell_index->y - 1) * SAMPLE_CELL_SIZE;
	bounds->y1 = cell_index->y * SAMPLE_CELL_SIZE;
	bounds->z0 = (cell_index->z - 1) * SAMPLE_CELL_SIZE;
	bounds->z1 = cell_index->z * SAMPLE_CELL_SIZE;
}

bool c_sample_grid::find_nearest(real_point3d const *point, real_vector3d const *normal, real_rgb_radiance *color)
{
	long x_range[3];
	long y_range[3];
	long z_range[3];
	long x;
	long y;
	long z;
	real best_distance = m_maximum_distance;
	bool found = false;

	get_sample_cell_ranges(point, m_maximum_distance, x_range, y_range, z_range);

	for (x = 0; x < 3 && x_range[x] != NONE; x++)
	{
		for (y = 0; y < 3 && y_range[y] != NONE; y++)
		{
			for (z = 0; z < 3 && z_range[z] != NONE; z++)
			{
				s_cell_index current_index;

				current_index.x = x_range[x];
				current_index.y = y_range[y];
				current_index.z = z_range[z];

				if (m_cells[current_index])
				{
					real new_best_distance;

					if (m_cells[current_index]->find_nearest(point, normal, best_distance, &new_best_distance, color))
					{
						best_distance = new_best_distance;
						found = true;
					}
				}
			}
		}
	}

	return found;
}

/* the cells within the distance, on each axis one or two, and NONE behind them */
static void get_sample_cell_ranges(real_point3d const *point, real distance, long *x_range, long *y_range, long *z_range)
{
	long dimension;
	long *dim_ranges[3] = { x_range, y_range, z_range };

	for (dimension = 0; dimension < 3; dimension++)
	{
		long lower_index = (long)ceil((point->n[dimension] - distance) / SAMPLE_CELL_SIZE);
		long center_index = (long)ceil(point->n[dimension] / SAMPLE_CELL_SIZE);
		long upper_index = (long)ceil((point->n[dimension] + distance) / SAMPLE_CELL_SIZE);

		if (lower_index != center_index)
		{
			match_assert(THIS_FILE, 564, center_index==upper_index);

			dim_ranges[dimension][0] = lower_index;
			dim_ranges[dimension][1] = center_index;
			dim_ranges[dimension][2] = NONE;
		}
		else if (upper_index != center_index)
		{
			match_assert(THIS_FILE, 572, center_index==lower_index);

			dim_ranges[dimension][0] = center_index;
			dim_ranges[dimension][1] = upper_index;
			dim_ranges[dimension][2] = NONE;
		}
		else
		{
			dim_ranges[dimension][0] = center_index;
			dim_ranges[dimension][1] = NONE;
		}
	}
}

static void get_sub_bounds(s_octree_bounds const *bounds, long child_index, s_octree_bounds *sub_bounds)
{
	s_octree_point midpoint;

	midpoint.x = (bounds->x0 + bounds->x1 + 1) >> 1;
	midpoint.y = (bounds->y0 + bounds->y1 + 1) >> 1;
	midpoint.z = (bounds->z0 + bounds->z1 + 1) >> 1;

	*sub_bounds = *bounds;

	switch (child_index)
	{
	case 0:
	case 1:
	case 2:
	case 3:
		sub_bounds->x1 = midpoint.x - 1;
		break;
	case 4:
	case 5:
	case 6:
	case 7:
		sub_bounds->x0 = midpoint.x;
		break;
	}

	switch (child_index)
	{
	case 0:
	case 1:
	case 4:
	case 5:
		sub_bounds->y1 = midpoint.y - 1;
		break;
	case 2:
	case 3:
	case 6:
	case 7:
		sub_bounds->y0 = midpoint.y;
		break;
	}

	switch (child_index)
	{
	case 0:
	case 2:
	case 4:
	case 6:
		sub_bounds->z1 = midpoint.z - 1;
		break;
	case 1:
	case 3:
	case 5:
	case 7:
		sub_bounds->z0 = midpoint.z;
		break;
	}
}

static real get_distance_squared(s_octree_point const *point, s_octree_element const *element)
{
	s_octree_point delta_point;

	delta_point.x = point->x - element->x;
	delta_point.y = point->y - element->y;
	delta_point.z = point->z - element->z;

	return
		octree_coordinate_to_real(delta_point.x) * octree_coordinate_to_real(delta_point.x) +
		octree_coordinate_to_real(delta_point.y) * octree_coordinate_to_real(delta_point.y) +
		octree_coordinate_to_real(delta_point.z) * octree_coordinate_to_real(delta_point.z);
}

static real octree_coordinate_to_real(long coordinate)
{
	return coordinate * SAMPLE_CELL_SIZE / UNSIGNED_SHORT_MAX;
}

static void set_element_point(s_octree_point const *point, s_octree_element *element)
{
	match_assert(THIS_FILE, 858, point->x>=0 && point->x<=UNSIGNED_SHORT_MAX);
	match_assert(THIS_FILE, 859, point->y>=0 && point->y<=UNSIGNED_SHORT_MAX);
	match_assert(THIS_FILE, 860, point->z>=0 && point->z<=UNSIGNED_SHORT_MAX);

	element->x = (word)point->x;
	element->y = (word)point->y;
	element->z = (word)point->z;
}

static void real_point3d_to_octree_point(real_point3d const *point, real_rectangle3d const *bounds, s_octree_point *octree_point)
{
	real_point3d offset_point;

	set_real_point3d(&offset_point, point->x - bounds->x0, point->y - bounds->y0, point->z - bounds->z0);

	octree_point->x = real_to_octree_coordinate(offset_point.x);
	octree_point->y = real_to_octree_coordinate(offset_point.y);
	octree_point->z = real_to_octree_coordinate(offset_point.z);
}

static long real_to_octree_coordinate(real coordinate)
{
	return (long)(coordinate * UNSIGNED_SHORT_MAX / SAMPLE_CELL_SIZE);
}
