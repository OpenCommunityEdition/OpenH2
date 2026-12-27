/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "cseries/sort.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "physics/bsp3d.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/collision_geometry/real_polygon.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"

#include <algorithm>
#include <float.h>
#include <math.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\collision_geometry\\build_bsp3d.cpp"

#define BSP3D_EPSILON (1.0f / 4096.0f)

enum
{
	k_dimensions_in_3d_count = 3,

	/* with more planes than this, only planes along the axes are tried */
	MAXIMUM_POLYGON_PLANES_TO_TEST = 1024,

	MAXIMUM_LEAF_COLORING_ITERATIONS = 1024
};

static real const k_leaf_color_epsilon = 1.0f / 128.0f;

/* ---------- types */

struct bsp3d_engineer_s;
struct leaf_s;
struct node_s;

struct polygon_s : public real_polygon3d
{
	polygon_s(long plane_designator = NONE, bool is_connection = false)
	{
		this->plane_designator = plane_designator;
		is_hint = false;
		is_two_sided = false;
		this->is_connection = is_connection;
		below = NULL;
		above = NULL;
	}

	void operator=(polygon_s const &other)
	{
		plane_designator = other.plane_designator;
		is_hint = other.is_hint;
		is_two_sided = other.is_two_sided;
		is_connection = other.is_connection;
		below = other.below;
		above = other.above;
		resize(other.count);
		csmemcpy(get_elements(), other.get_elements(), other.count * other.element_size);
	}

	long clip(real_plane3d const &plane, bool clip_above, real epsilon, bool snap_to_plane)
	{
		return real_polygon3d::clip(plane, clip_above, epsilon, snap_to_plane);
	}

	long clip(real_plane3d const &plane, bool clip_above, real epsilon, bool snap_to_plane, polygon_s &result) const
	{
		result.plane_designator = plane_designator;
		result.is_hint = is_hint;
		result.is_two_sided = is_two_sided;
		result.is_connection = is_connection;
		result.below = below;
		result.above = above;

		return real_polygon3d::clip(plane, clip_above, epsilon, snap_to_plane, result);
	}

	void swap(polygon_s &other)
	{
		std::swap(plane_designator, other.plane_designator);
		std::swap(is_hint, other.is_hint);
		std::swap(is_two_sided, other.is_two_sided);
		std::swap(is_connection, other.is_connection);
		std::swap(below, other.below);
		std::swap(above, other.above);
		real_polygon3d::swap(&other);
	}

	long plane_designator;
	bool is_hint;
	bool is_two_sided;
	bool is_connection; // the opening between two leaves, not a polygon of the geometry
	leaf_s *below;
	leaf_s *above;
};

/* the polygons that lie in one plane */
struct polygon_plane_s
{
	polygon_plane_s()
		: plane_index(NONE)
	{
	}

	void swap(polygon_plane_s &other)
	{
		std::swap(plane_index, other.plane_index);
		polygons.swap(&other.polygons);
	}

	long plane_index;
	array_template<polygon_s> polygons;
};

/* where the bounds of a polygon begin or end along an axis */
struct extent_s
{
	real value;
	bool maximum;
};

/* the plane that two leaves touch in */
struct connection_s
{
	connection_s(leaf_s *below, leaf_s *above)
	{
		this->below = below;
		this->above = above;
		area = 0.0f;
		open_area = 0.0f;
		facing_area = 0.0f;
	}

	union
	{
		struct
		{
			leaf_s *below;
			leaf_s *above;
		};
		leaf_s *leaves[2];
	};
	real area;
	real open_area; // without the polygons of the geometry
	real facing_area; // of the polygons of the geometry: positive when they face up
};

struct child_s
{
	enum contents_e
	{
		_contents_mixed = 0,
		_contents_empty,
		_contents_solid
	};

	child_s(node_s const *parent)
	{
		this->parent = parent;
	}

	virtual ~child_s()
	{
	}

	virtual void chop_polygon(bsp3d_engineer_s const &engineer, polygon_s &polygon, array_template<polygon_s> &polygons) = 0;
	virtual contents_e trim(child_s *&child) = 0;
	virtual long build_bsp3d(bsp3d_engineer_s &engineer) = 0;

	node_s const *parent;
};

struct node_s : public child_s
{
	node_s(node_s const *parent)
		: child_s(parent)
	{
		plane_index = NONE;
		below = NULL;
		above = NULL;
	}

	virtual ~node_s()
	{
		delete below;
		delete above;
	}

	virtual void chop_polygon(bsp3d_engineer_s const &engineer, polygon_s &polygon, array_template<polygon_s> &polygons);
	virtual contents_e trim(child_s *&child);
	virtual long build_bsp3d(bsp3d_engineer_s &engineer);

	long plane_index;
	union
	{
		struct
		{
			child_s *below;
			child_s *above;
		};
		child_s *children[2];
	};
};

struct leaf_s : public child_s
{
	leaf_s(node_s const *parent)
		: child_s(parent), color(0.0f)
	{
	}

	leaf_s(node_s const *parent, contents_e contents)
		: child_s(parent), color(color_from_contents(contents))
	{
	}

	virtual ~leaf_s()
	{
		for (long connection_index = 0; connection_index < connections.count; connection_index++)
		{
			connection_s *connection = connections.element(connection_index);

			if (connection->below == this)
			{
				connection->below = NULL;
			}
			if (connection->above == this)
			{
				connection->above = NULL;
			}
			if (!connection->below && !connection->above)
			{
				delete connection;
			}
		}
	}

	virtual void chop_polygon(bsp3d_engineer_s const &engineer, polygon_s &polygon, array_template<polygon_s> &polygons);
	virtual contents_e trim(child_s *&child);
	virtual long build_bsp3d(bsp3d_engineer_s &engineer);

	real color_from_contents(contents_e contents) const
	{
		return contents != _contents_solid ? (contents != _contents_empty ? 0.0f : 1.0f) : -1.0f;
	}

	contents_e contents_from_color(real color) const
	{
		return color < 0.0f ? _contents_solid : _contents_empty;
	}

	/* the connection to the leaf above this one */
	connection_s *get_connection(leaf_s *leaf)
	{
		for (long connection_index = 0; connection_index < connections.count; connection_index++)
		{
			connection_s *connection = connections.element(connection_index);

			match_assert(THIS_FILE, 215, connection->below==this || connection->above==this);
			if (connection->below == leaf || connection->above == leaf)
			{
				return connection;
			}
		}

		return connections.new_element() = leaf->connections.new_element() = new connection_s(this, leaf);
	}

	real color; // from -1 for a solid leaf to 1 for an empty one
	array_template<connection_s *> connections;
};

struct bsp3d_engineer_s
{
	bsp3d_engineer_s(collision_geometry *geometry)
		: geometry(geometry)
	{
	}

	~bsp3d_engineer_s()
	{
		delete root;
	}

	void build_bsp();
	void color_leaves();
	void trim();
	void build_bsp3d();

	void build_world_bounds();
	void build_bounding_planes();
	void build_connection_points();
	void build_planes();
	void build_polygon_planes(array_template<polygon_plane_s> &polygon_planes);
	void build_children(array_template<polygon_plane_s> &polygon_planes);
	void build_child(node_s const *parent, child_s *&child, array_template<polygon_plane_s> &polygon_planes);
	long choose_splitting_plane(array_template<polygon_plane_s> const &polygon_planes);
	double compute_plane_split_cost(array_template<polygon_plane_s> const &polygon_planes, long plane_index) const;
	double compute_axis_split_cost(array_template<polygon_plane_s> const &polygon_planes, long axis_index, real_plane3d &plane) const;
	void split_polygons(long plane_index, array_template<polygon_plane_s> &polygon_planes, array_template<polygon_plane_s> &below_polygon_planes, array_template<polygon_plane_s> &above_polygon_planes);
	void build_connection_polygon(node_s const &node, array_template<polygon_s> &polygons);
	void chop_polygons(node_s const &node, array_template<polygon_s> &polygons);
	void build_connections(array_template<polygon_s> const &polygons);
	real compute_leaf_color(leaf_s const *leaf);

	static void color_leaves_progress_new(wchar_t const *description, void *user_data);
	static void color_leaves_progress_done(wchar_t const *description, void *user_data);

	collision_geometry *geometry;
	real_plane3d bounding_planes[k_dimensions_in_3d_count][2];
	real_point2d connection_points[k_dimensions_in_3d_count][2][4];
	child_s *root;
	array_template<leaf_s *> leaves;
	long progress;
	long progress_total;
};

/* ---------- code */

inline real_rectangle3d *real_rectangle3d_scale_about_center(real_rectangle3d const *bounds, real scale, real_rectangle3d *result)
{
	real half_growth = (scale - 1.0f) * 0.5f;
	real dx = (bounds->x1 - bounds->x0) * half_growth;
	real dy = (bounds->y1 - bounds->y0) * half_growth;
	real dz = (bounds->z1 - bounds->z0) * half_growth;

	result->x0 = bounds->x0 - dx;
	result->x1 = bounds->x1 + dx;
	result->y0 = bounds->y0 - dy;
	result->y1 = bounds->y1 + dy;
	result->z0 = bounds->z0 - dz;
	result->z1 = bounds->z1 + dz;
	return result;
}

bool collision_geometry::build_bsp3d()
{
	bool success = false;

	match_assert(THIS_FILE, 287, !TEST_BIT(status_flags, _collision_geometry_status_built_bsp3d_bit));

	{
		bsp3d_engineer_s engineer(this);

		engineer.build_bsp();
		engineer.color_leaves();
		engineer.trim();
		engineer.build_bsp3d();

		assert_bsp_valid();
		assert_plane_mappings_valid();
		success = check_bsp();

		if (TEST_FLAG(parameter_flags, _collision_geometry_verbose_bit))
		{
			wprintf(c_string_resource(3457).c_str(), bsp3d_nodes.count, leaf_count); // "built bsp - %d nodes %d leaves\n"
		}
	}

	SET_FLAG(status_flags, _collision_geometry_status_built_bsp3d_bit, true);

	return success;
}

void bsp3d_engineer_s::build_bsp()
{
	array_template<polygon_plane_s> polygon_planes;

	build_world_bounds();
	build_bounding_planes();
	build_connection_points();
	build_planes();
	build_polygon_planes(polygon_planes);
	build_children(polygon_planes);
}

void bsp3d_engineer_s::build_world_bounds()
{
	real_rectangle3d_scale_about_center(&geometry->geometry->world_bounds, 2.0f, &geometry->world_bounds);
}

/* The planes around the world face in. */
void bsp3d_engineer_s::build_bounding_planes()
{
	csmemset(bounding_planes, 0, sizeof(bounding_planes));

	for (long axis_index = _x; axis_index <= _z; axis_index++)
	{
		for (bool sign = false; ; sign = true)
		{
			real_plane3d *plane = &bounding_planes[axis_index][sign];

			plane->n.n[axis_index] = sign ? 1.0f : -1.0f;
			plane->d = sign ? geometry->world_bounds.m[axis_index][0] : -geometry->world_bounds.m[axis_index][1];

			if (sign)
			{
				break;
			}
		}
	}
}

/* The rectangles of the world, projected along each axis: a polygon in any plane begins as one of them. */
void bsp3d_engineer_s::build_connection_points()
{
	for (long axis_index = _x; axis_index <= _z; axis_index++)
	{
		for (bool sign = false; ; sign = true)
		{
			real_point2d *points = connection_points[axis_index][sign];
			real a0 = geometry->world_bounds.m[global_projection3d_mappings[axis_index][sign][0]][0];
			real a1 = geometry->world_bounds.m[global_projection3d_mappings[axis_index][sign][0]][1];
			real b0 = geometry->world_bounds.m[global_projection3d_mappings[axis_index][sign][1]][0];
			real b1 = geometry->world_bounds.m[global_projection3d_mappings[axis_index][sign][1]][1];

			set_real_point2d(&points[0], a0, b0);
			set_real_point2d(&points[1], a1, b0);
			set_real_point2d(&points[2], a1, b1);
			set_real_point2d(&points[3], a0, b1);

			if (sign)
			{
				break;
			}
		}
	}
}

void bsp3d_engineer_s::build_planes()
{
	long plane_count = 0;

	geometry->planes.resize(geometry->geometry->planes.count);
	geometry->connected_to_bsp_plane_indices.resize_fill(geometry->geometry->planes.count, NONE);
	geometry->bsp_to_connected_plane_indices.resize(geometry->geometry->planes.count);

	for (long triangle_index = 0; triangle_index < geometry->geometry->triangles.count; triangle_index++)
	{
		connected_triangle const &triangle = geometry->geometry->triangles.element(triangle_index);

		if (geometry->geometry_section_index == NONE || triangle.section_index == geometry->geometry_section_index)
		{
			long connected_plane_index = LARGE_BSP3D_DESIGNATOR_INDEX(triangle.plane_designator);

			if (geometry->connected_to_bsp_plane_indices.element(connected_plane_index) == NONE)
			{
				connected_material const &material = geometry->geometry->materials.element(triangle.material_index);

				if (TEST_FLAG(material.flags, _connected_material_collision_bsp_bit))
				{
					long plane_index = plane_count++;

					geometry->planes.element(plane_index) = geometry->geometry->planes.element(connected_plane_index).plane;
					geometry->connected_to_bsp_plane_indices.element(connected_plane_index) = plane_index;
					geometry->bsp_to_connected_plane_indices.element(plane_index) = connected_plane_index;
				}
			}
		}
	}

	geometry->planes.resize(plane_count);
	geometry->bsp_to_connected_plane_indices.resize(plane_count);
}

void bsp3d_engineer_s::build_polygon_planes(array_template<polygon_plane_s> &polygon_planes)
{
	polygon_planes.resize(geometry->planes.count);

	for (long polygon_plane_index = 0; polygon_plane_index < polygon_planes.count; polygon_plane_index++)
	{
		polygon_planes.element(polygon_plane_index).plane_index = polygon_plane_index;
	}

	progress_new(c_string_resource(5065).c_str()); // "building bsp3d polygons..."

	for (long triangle_index = 0; triangle_index < geometry->geometry->triangles.count; triangle_index++)
	{
		connected_triangle const &triangle = geometry->geometry->triangles.element(triangle_index);

		progress_update(triangle_index, geometry->geometry->triangles.count);

		if (geometry->geometry_section_index == NONE || triangle.section_index == geometry->geometry_section_index)
		{
			connected_material const &material = geometry->geometry->materials.element(triangle.material_index);

			if (TEST_FLAG(material.flags, _connected_material_collision_bsp_bit))
			{
				long plane_index = geometry->connected_to_bsp_plane_indices.element(LARGE_BSP3D_DESIGNATOR_INDEX(triangle.plane_designator));
				polygon_plane_s &polygon_plane = polygon_planes.element(plane_index);
				polygon_s &polygon = polygon_plane.polygons.new_element();

				polygon.plane_designator = LARGE_BSP3D_DESIGNATOR(plane_index, LARGE_BSP3D_DESIGNATOR_FLAG(triangle.plane_designator));
				polygon.is_hint = !TEST_FLAG(material.flags, _connected_material_collision_bit);
				polygon.is_two_sided = TEST_FLAG(material.flags, _connected_material_collision_two_sided_bit);
				match_assert(THIS_FILE, 464, polygon.is_connection==false);
				match_assert(THIS_FILE, 465, polygon.below==NULL);
				match_assert(THIS_FILE, 466, polygon.above==NULL);

				polygon.resize(k_vertices_per_triangle_count);
				for (long point_index = 0; point_index < polygon.count; point_index++)
				{
					connected_vertex const &vertex = geometry->geometry->vertices.element(triangle.vertex_indices[point_index]);
					connected_point const &point = geometry->geometry->points.element(vertex.point_index);

					polygon.element(point_index) = point.position;
				}
			}
		}
	}

	progress_done();
}

void bsp3d_engineer_s::build_children(array_template<polygon_plane_s> &polygon_planes)
{
	progress_new(c_string_resource(5066).c_str()); // "building bsp3d children..."
	progress = 0;
	progress_total = polygon_planes.count;
	progress_update(progress, progress_total);
	build_child(NULL, root, polygon_planes);
	progress_done();
}

void bsp3d_engineer_s::build_child(node_s const *parent, child_s *&child, array_template<polygon_plane_s> &polygon_planes)
{
	if (polygon_planes.count > 0)
	{
		node_s *node = new node_s(parent);

		child = node;
		node->plane_index = choose_splitting_plane(polygon_planes);

		{
			array_template<polygon_plane_s> below_polygon_planes;
			array_template<polygon_plane_s> above_polygon_planes;

			progress += polygon_planes.count;
			split_polygons(node->plane_index, polygon_planes, below_polygon_planes, above_polygon_planes);
			progress_total += below_polygon_planes.count + above_polygon_planes.count;
			progress_update(progress, progress_total);

			build_child(node, node->below, below_polygon_planes);
			build_child(node, node->above, above_polygon_planes);
		}

		{
			array_template<polygon_s> &polygons = polygon_planes.element(0).polygons;

			build_connection_polygon(*node, polygons);
			chop_polygons(*node, polygons);
			build_connections(polygons);
		}
	}
	else
	{
		leaf_s *leaf = new leaf_s(parent);

		child = leaf;
		leaves.new_element() = leaf;
	}
}

long bsp3d_engineer_s::choose_splitting_plane(array_template<polygon_plane_s> const &polygon_planes)
{
	long best_plane_index = NONE;

	if (polygon_planes.count > MAXIMUM_POLYGON_PLANES_TO_TEST)
	{
		real_plane3d best_axis_plane;
		double best_cost = DBL_MAX;

		for (long axis_index = 0; axis_index < k_dimensions_in_3d_count; axis_index++)
		{
			real_plane3d axis_plane;
			double cost = compute_axis_split_cost(polygon_planes, axis_index, axis_plane);

			if (best_cost > cost)
			{
				best_cost = cost;
				best_axis_plane = axis_plane;
			}
		}

		real_plane3d negative_axis_plane;
		long plane_index;

		plane3d_negate(&best_axis_plane, &negative_axis_plane);

		for (plane_index = 0; plane_index < geometry->planes.count; plane_index++)
		{
			real_plane3d const &plane = geometry->planes.element(plane_index);

			if ((fabs(plane.n.i - best_axis_plane.n.i) < 0.001f &&
				fabs(plane.n.j - best_axis_plane.n.j) < 0.001f &&
				fabs(plane.n.k - best_axis_plane.n.k) < 0.001f &&
				fabs(plane.d - best_axis_plane.d) < 0.001f) ||
				(fabs(plane.n.i - negative_axis_plane.n.i) < 0.001f &&
				fabs(plane.n.j - negative_axis_plane.n.j) < 0.001f &&
				fabs(plane.n.k - negative_axis_plane.n.k) < 0.001f &&
				fabs(plane.d - negative_axis_plane.d) < 0.001f))
			{
				best_plane_index = plane_index;
				break;
			}
		}

		if (plane_index >= geometry->planes.count)
		{
			best_plane_index = geometry->planes.new_element_index();
			geometry->planes.element(best_plane_index) = best_axis_plane;
			geometry->bsp_to_connected_plane_indices.new_element() = NONE;
		}
	}
	else
	{
		double best_cost = DBL_MAX;

		for (long polygon_plane_index = 0; polygon_plane_index < polygon_planes.count; polygon_plane_index++)
		{
			long plane_index = polygon_planes.element(polygon_plane_index).plane_index;
			double cost = compute_plane_split_cost(polygon_planes, plane_index);

			if (best_cost > cost)
			{
				best_cost = cost;
				best_plane_index = plane_index;
			}
		}
	}

	return best_plane_index;
}

double bsp3d_engineer_s::compute_plane_split_cost(array_template<polygon_plane_s> const &polygon_planes, long plane_index) const
{
	real_plane3d const &plane = geometry->planes.element(plane_index);
	long below_count = 0;
	long above_count = 0;

	for (long polygon_plane_index = 0; polygon_plane_index < polygon_planes.count; polygon_plane_index++)
	{
		polygon_plane_s const &polygon_plane = polygon_planes.element(polygon_plane_index);

		if (polygon_plane.plane_index != plane_index)
		{
			for (long polygon_index = 0; polygon_index < polygon_plane.polygons.count; polygon_index++)
			{
				real min;
				real max;

				polygon_plane.polygons.element(polygon_index).distance(plane, min, max);
				if (min < -BSP3D_EPSILON)
				{
					below_count++;
				}
				if (max > BSP3D_EPSILON)
				{
					above_count++;
				}
			}
		}
	}

	return bsp_plane_split_cost(below_count, above_count);
}

static bool compare_extents(extent_s const *a, extent_s const *b, void const *user_data)
{
	if (a->value < b->value)
	{
		return false;
	}
	if (a->value > b->value)
	{
		return true;
	}
	if (a->maximum < b->maximum)
	{
		return false;
	}
	if (a->maximum > b->maximum)
	{
		return true;
	}

	return false;
}

/* Sweeps a plane along an axis over the bounds of all polygons. */
double bsp3d_engineer_s::compute_axis_split_cost(array_template<polygon_plane_s> const &polygon_planes, long axis_index, real_plane3d &plane) const
{
	double best_cost = DBL_MAX;
	long polygon_count = 0;
	array_template<extent_s> extents;

	match_assert(THIS_FILE, 667, axis_index>=0 && axis_index<k_dimensions_in_3d_count);

	for (long polygon_plane_index = 0; polygon_plane_index < polygon_planes.count; polygon_plane_index++)
	{
		polygon_count += polygon_planes.element(polygon_plane_index).polygons.count;
	}

	extents.resize(2 * polygon_count);

	long extent_index = 0;

	for (long polygon_plane_index = 0; polygon_plane_index < polygon_planes.count; polygon_plane_index++)
	{
		polygon_plane_s const &polygon_plane = polygon_planes.element(polygon_plane_index);

		for (long polygon_index = 0; polygon_index < polygon_plane.polygons.count; polygon_index++)
		{
			polygon_s const &polygon = polygon_plane.polygons.element(polygon_index);
			real_point3d const *points = polygon.get_elements();
			extent_s &minimum = extents.element(extent_index++);
			extent_s &maximum = extents.element(extent_index++);

			minimum.value = REAL_MAX;
			minimum.maximum = false;
			maximum.value = REAL_MIN;
			maximum.maximum = true;

			for (long point_index = 0; point_index < polygon.count; point_index++)
			{
				real value = points[point_index].n[axis_index];

				if (minimum.value > value)
				{
					minimum.value = value;
				}
				if (maximum.value < value)
				{
					maximum.value = value;
				}
			}
		}
	}

	match_assert(THIS_FILE, 718, extent_index==2*polygon_count);

	extents.sort(compare_extents, NULL);

	long below_count = 0;
	long above_count = polygon_count;

	set_real_vector3d(&plane.n, 0.0f, 0.0f, 0.0f);
	plane.n.n[axis_index] = 1.0f;
	plane.d = 0.0f;

	for (long split_index = 0; split_index + 1 < extents.count; split_index++)
	{
		extent_s const &extent = extents.element(split_index);

		if (extent.maximum)
		{
			above_count--;
			match_assert(THIS_FILE, 744, above_count>=0);
		}
		else
		{
			below_count++;
			match_assert(THIS_FILE, 749, below_count<=polygon_count);
		}

		double cost = bsp_plane_split_cost(below_count, above_count);

		if (best_cost > cost)
		{
			best_cost = cost;
			plane.d = (extent.value + extents.element(split_index + 1).value) * 0.5f;
		}
	}

	return best_cost;
}

/* Moves the polygons to both sides of a plane. What remains are the polygons on it, as the first and only element. */
void bsp3d_engineer_s::split_polygons(long plane_index, array_template<polygon_plane_s> &polygon_planes, array_template<polygon_plane_s> &below_polygon_planes, array_template<polygon_plane_s> &above_polygon_planes)
{
	real_plane3d const &plane = geometry->planes.element(plane_index);

	for (long polygon_plane_index = 0; polygon_plane_index < polygon_planes.count; polygon_plane_index++)
	{
		polygon_plane_s &polygon_plane = polygon_planes.element(polygon_plane_index);

		if (polygon_plane.plane_index != plane_index)
		{
			polygon_plane_s *clipped_polygon_plane[2] = { NULL, NULL };

			for (long polygon_index = 0; polygon_index < polygon_plane.polygons.count; polygon_index++)
			{
				polygon_s const &polygon = polygon_plane.polygons.element(polygon_index);
				real min;
				real max;
				bool below;
				bool above;

				polygon.distance(plane, min, max);
				below = min < -BSP3D_EPSILON;
				above = max > BSP3D_EPSILON;

				if (below && above)
				{
					for (long child_index = 0; child_index < 2; child_index++)
					{
						polygon_s temporary_polygon;

						if (polygon.clip(plane, child_index != 0, 0.0f, false, temporary_polygon) > 0)
						{
							if (!clipped_polygon_plane[child_index])
							{
								clipped_polygon_plane[child_index] = child_index == 0 ? &below_polygon_planes.new_element() : &above_polygon_planes.new_element();
								clipped_polygon_plane[child_index]->plane_index = polygon_plane.plane_index;
							}
							clipped_polygon_plane[child_index]->polygons.new_element().swap(temporary_polygon);
						}
					}
				}
				else
				{
					for (long child_index = 0; child_index < 2; child_index++)
					{
						if ((child_index == 0 && !above) || (child_index == 1 && !below))
						{
							if (!clipped_polygon_plane[child_index])
							{
								clipped_polygon_plane[child_index] = child_index == 0 ? &below_polygon_planes.new_element() : &above_polygon_planes.new_element();
								clipped_polygon_plane[child_index]->plane_index = polygon_plane.plane_index;
							}
							clipped_polygon_plane[child_index]->polygons.new_element() = polygon;
						}
					}
				}
			}
		}
		else
		{
			for (long polygon_index = 0; polygon_index < polygon_plane.polygons.count; polygon_index++)
			{
				polygon_s const &polygon = polygon_plane.polygons.element(polygon_index);

				if (polygon.is_hint || polygon.is_two_sided)
				{
					polygon_plane.polygons.delete_element(polygon_index--);
				}
			}
			polygon_plane.swap(polygon_planes.element(0));
		}
	}

	polygon_planes.resize(1);

	{
		polygon_plane_s &polygon_plane = polygon_planes.element(0);

		if (polygon_plane.plane_index != plane_index)
		{
			polygon_plane.plane_index = plane_index;
			polygon_plane.polygons.resize(0);
		}
	}
}

/* Adds the polygon of the whole plane of a node, cut by the world and by the planes of the nodes above it. */
void bsp3d_engineer_s::build_connection_polygon(node_s const &node, array_template<polygon_s> &polygons)
{
	polygon_s connection_polygon(LARGE_BSP3D_DESIGNATOR(node.plane_index, false), true);
	real_plane3d const &plane = geometry->planes.element(node.plane_index);
	long projection_axis = projection_from_vector3d(&plane.n);
	bool projection_sign = projection_sign_from_vector3d(&plane.n, (short)projection_axis) ? 1 : 0;

	connection_polygon.resize(4);
	project_polygon2d(4, connection_points[projection_axis][projection_sign], &plane, projection_axis, projection_sign, connection_polygon.get_elements());

	match_assert(THIS_FILE, 932, projection_axis>=0 && projection_axis<3);
	connection_polygon.clip(bounding_planes[projection_axis][0], true, 0.0f, false);
	connection_polygon.clip(bounding_planes[projection_axis][1], true, 0.0f, false);

	for (child_s const *child = &node; child->parent; child = child->parent)
	{
		match_assert(THIS_FILE, 943, (child->parent->below==child)!=(child->parent->above==child));

		connection_polygon.clip(geometry->planes.element(child->parent->plane_index), child->parent->above == child, BSP3D_EPSILON, false);
	}

	polygons.new_element().swap(connection_polygon);
}

/* Pushes the polygons on the plane of a node down its children, until each lies between two leaves. */
void bsp3d_engineer_s::chop_polygons(node_s const &node, array_template<polygon_s> &polygons)
{
	array_template<polygon_s> temporary_polygons;

	for (long polygon_index = 0; polygon_index < polygons.count; polygon_index++)
	{
		node.below->chop_polygon(*this, polygons.element(polygon_index), temporary_polygons);
	}

	polygons.resize(0);

	for (long below_polygon_index = 0; below_polygon_index < temporary_polygons.count; below_polygon_index++)
	{
		node.above->chop_polygon(*this, temporary_polygons.element(below_polygon_index), polygons);
	}
}

void node_s::chop_polygon(bsp3d_engineer_s const &engineer, polygon_s &polygon, array_template<polygon_s> &polygons)
{
	real_plane3d const &plane = engineer.geometry->planes.element(plane_index);

	for (long child_index = 0; child_index < 2; child_index++)
	{
		polygon_s clipped_polygon;

		if (polygon.clip(plane, child_index != 0, BSP3D_EPSILON, false, clipped_polygon) > 0)
		{
			children[child_index]->chop_polygon(engineer, clipped_polygon, polygons);
		}
	}
}

void leaf_s::chop_polygon(bsp3d_engineer_s const &engineer, polygon_s &polygon, array_template<polygon_s> &polygons)
{
	match_assert(THIS_FILE, 1008, polygon.above==NULL);

	if (!polygon.below)
	{
		polygon.below = this;
	}
	else
	{
		polygon.above = this;
	}

	polygons.new_element().swap(polygon);
}

void bsp3d_engineer_s::build_connections(array_template<polygon_s> const &polygons)
{
	for (long polygon_index = 0; polygon_index < polygons.count; polygon_index++)
	{
		polygon_s const &polygon = polygons.element(polygon_index);
		real_plane3d const &plane = geometry->planes.element(LARGE_BSP3D_DESIGNATOR_INDEX(polygon.plane_designator));
		bool negated = LARGE_BSP3D_DESIGNATOR_FLAG(polygon.plane_designator);
		real signed_area = polygon.area(plane);
		real area = negated ? -signed_area : signed_area;
		connection_s *connection = polygon.below->get_connection(polygon.above);

		match_assert(THIS_FILE, 1039, !polygon.is_hint && !polygon.is_two_sided);

		if (polygon.is_connection)
		{
			connection->area = area;
			connection->open_area += area;
		}
		else
		{
			connection->open_area -= area;
			connection->facing_area += signed_area;
		}
	}
}

/* Solid and empty space spreads from the polygons through the openings between the leaves. */
void bsp3d_engineer_s::color_leaves()
{
	long iteration;
	real previous_delta = 1.0f;
	progress_callbacks callbacks;

	progress_new(c_string_resource(5067).c_str()); // "coloring leaves"

	csmemset(&callbacks, 0, sizeof(callbacks));
	callbacks.new_proc = color_leaves_progress_new;
	callbacks.done_proc = color_leaves_progress_done;
	progress_set_custom_callbacks(&callbacks);

	for (iteration = 0; iteration < MAXIMUM_LEAF_COLORING_ITERATIONS; iteration++)
	{
		real delta = 0.0f;
		long leaf_index;
		wchar_t progress_description[256];

		csnzprintf(progress_description, NUMBEROF(progress_description), c_string_resource(5127).c_str(), iteration, previous_delta); // "coloring leaves (iteration %4d delta %.2f)"
		progress_new(progress_description);

		for (leaf_index = 0; leaf_index < leaves.count; leaf_index++)
		{
			leaf_s *leaf = leaves.element(leaf_index);
			real old_color = leaf->color;

			progress_update(leaf_index, leaves.count);
			leaf->color = compute_leaf_color(leaf);
			if (delta < fabs(leaf->color - old_color))
			{
				delta = fabs(leaf->color - old_color);
			}
		}

		previous_delta = delta;
		if (delta < k_leaf_color_epsilon)
		{
			break;
		}
	}

	progress_set_custom_callbacks(NULL);
	progress_done();
}

void bsp3d_engineer_s::color_leaves_progress_new(wchar_t const *description, void *user_data)
{
}

void bsp3d_engineer_s::color_leaves_progress_done(wchar_t const *description, void *user_data)
{
}

real bsp3d_engineer_s::compute_leaf_color(leaf_s const *leaf)
{
	real total_area = 0.0f;
	real total_color = 0.0f;

	for (long connection_index = 0; connection_index < leaf->connections.count; connection_index++)
	{
		connection_s const *connection = leaf->connections.element(connection_index);
		leaf_s const *other_leaf = connection->leaves[connection->below == leaf];
		real other_color = other_leaf->color;

		match_assert(THIS_FILE, 1147, (connection->below==leaf)!=(connection->above==leaf));

		total_area += connection->area;
		total_color += connection->open_area * other_color + (connection->below == leaf ? -connection->facing_area : connection->facing_area);
	}

	return total_area != 0.0f ? PIN(total_color / total_area, -1.0f, 1.0f) : 0.0f;
}

void bsp3d_engineer_s::trim()
{
	if (root)
	{
		root->trim(root);
	}
}

child_s::contents_e node_s::trim(child_s *&child)
{
	contents_e contents = below->trim(below);

	if (contents != above->trim(above))
	{
		contents = _contents_mixed;
	}
	else if (contents == _contents_solid)
	{
		child = new leaf_s(parent, contents);
		delete this;
	}

	return contents;
}

child_s::contents_e leaf_s::trim(child_s *&child)
{
	return contents_from_color(color);
}

void bsp3d_engineer_s::build_bsp3d()
{
	geometry->bsp3d_nodes.resize(0);
	geometry->leaf_count = 0;

	if (root)
	{
		root->build_bsp3d(*this);
	}
}

long node_s::build_bsp3d(bsp3d_engineer_s &engineer)
{
	long node_index = engineer.geometry->bsp3d_nodes.new_element_index();
	long below_child_index = below->build_bsp3d(engineer);
	long above_child_index = above->build_bsp3d(engineer);
	large_bsp3d_node &node = engineer.geometry->bsp3d_nodes.element(node_index);

	node.plane_index = plane_index;
	node.child_indices[0] = below_child_index;
	node.child_indices[1] = above_child_index;

	return node_index;
}

long leaf_s::build_bsp3d(bsp3d_engineer_s &engineer)
{
	long leaf_index = color < 0.0f ? NONE : engineer.geometry->leaf_count++;

	return LARGE_BSP3D_CHILD_INDEX_FROM_LEAF_INDEX(leaf_index);
}
