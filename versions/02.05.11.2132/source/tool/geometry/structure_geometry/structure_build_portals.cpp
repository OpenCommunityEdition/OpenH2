/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "errors/error_report.h"
#include "math/color_math.h"
#include "math/convex_hulls.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "structures/leaf_map.h"
#include "physics/bsp3d.h"
#include "tool/geometry/collision_geometry/bsp_chopper.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/collision_geometry/real_polygon.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/connected_geometry/utilities/connected_geometry_segment_finder.h"
#include "tool/geometry/structure_geometry/structure_builder.h"

/* ---------- constants */

#define THIS_FILE "geometry\\structure_geometry\\structure_build_portals.cpp"

/* a leaf is only split by a portal that covers this much of the cut through the leaf */
static real const k_minimum_leaf_coverage = 0.25f;

#define BSP3D_EPSILON (1.0f/4096.0f)

/* ---------- macros */

/* a designator of a connected triangle of a portal plane: reversed if the normal of the triangle is against the one of the plane */
#define PORTAL_PLANE_TRIANGLE_DESIGNATOR(triangle_index, reversed) (((triangle_index) & MASK(31)) | ((reversed) ? LONG_MIN : 0))
#define PORTAL_PLANE_TRIANGLE_DESIGNATOR_INDEX(designator) ((designator) & MASK(31))
#define PORTAL_PLANE_TRIANGLE_DESIGNATOR_REVERSED(designator) (((designator) & LONG_MIN) != 0)

/* ---------- types */

struct interval_s
{
	real t0;
	real t1;
};

/* A sorted set of intervals that do not overlap. */
struct intervals_s : public array_template<interval_s>
{
	void union_interval(real t0, real t1)
	{
		long interval0_index;
		long interval1_index;
		interval_s *interval;

		match_assert(THIS_FILE, 55, t0<=t1);

		for (interval0_index = 0; interval0_index<count; interval0_index++)
		{
			interval = get_element(interval0_index);

			if (t0<=interval->t1)
			{
				t0 = MIN(t0, interval->t0);
				break;
			}
		}

		for (interval1_index = count; interval1_index>0; interval1_index--)
		{
			interval = get_element(interval1_index-1);

			if (t1>=interval->t0)
			{
				t1 = MAX(t1, interval->t1);
				break;
			}
		}

		match_assert(THIS_FILE, 81, interval0_index<=interval1_index);

		if (interval0_index+1<interval1_index)
		{
			if (interval1_index<count)
			{
				csmemmove(get_element(interval0_index+1), get_element(interval1_index), element_size*(count-interval1_index));
			}

			resize(count-interval1_index+interval0_index+1);
		}
		else if (interval0_index==interval1_index)
		{
			resize(count+1);

			if (interval0_index+1<count)
			{
				csmemmove(get_element(interval0_index+1), get_element(interval0_index), element_size*(count-interval0_index-1));
			}
		}

		interval = get_element(interval0_index);
		interval->t0 = t0;
		interval->t1 = t1;
	}
};

/* Finds the parts of an edge that are outside of the bsp. */
struct edge_checker_s : public bsp_line_chopper
{
	edge_checker_s(collision_geometry const &collision) :
		bsp_line_chopper(collision.bsp3d_nodes.count, collision.bsp3d_nodes.elements, collision.planes.count, collision.planes.elements, -BSP3D_EPSILON, false)
	{
	}

	bool edge_is_not_buried(real_point3d const &point0, real_point3d const &point1)
	{
		real_vector3d vector;

		vector_from_points3d(&point0, &point1, &vector);
		solid_intervals.resize(0);
		chop(&point0, &vector);

		return solid_intervals.count!=1 || solid_intervals.element(0).t0!=0.0f || solid_intervals.element(0).t1!=1.0f;
	}

	virtual void leaf_handler(long leaf_index, real t0, real t1)
	{
		if (leaf_index==NONE)
		{
			solid_intervals.union_interval(t0, t1);
		}
	}

	intervals_s solid_intervals;
};

/* Chops the connected triangles of a portal plane, and then the whole plane, by the bsp. */
class c_portal_plane_chopper : public bsp_polygon_chopper
{
public:
	c_portal_plane_chopper(structure_builder &builder) :
		bsp_polygon_chopper(builder.collision->bsp3d_nodes.count, builder.collision->bsp3d_nodes.get_elements(), builder.collision->planes.count, builder.collision->planes.get_elements(), -BSP3D_EPSILON, false, false),
		m_builder(&builder)
	{
	}

	void update_array_references()
	{
		set_arrays(m_builder->collision->bsp3d_nodes.count, m_builder->collision->bsp3d_nodes.get_elements(), m_builder->collision->planes.count, m_builder->collision->planes.get_elements());
	}

	long chop_triangles(long portal_plane_index)
	{
		structure_builder_portal_plane const *portal_plane = m_builder->portal_planes.get_element(portal_plane_index);
		long index;

		m_portal_plane_index = portal_plane_index;
		m_triangle_fragment_count = 0;

		for (index = 0; index<portal_plane->connected_triangle_designators.count; index++)
		{
			long triangle_designator = portal_plane->connected_triangle_designators.element(index);
			long triangle_index = PORTAL_PLANE_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
			connected_triangle const *triangle = m_builder->connected->triangles.get_element(triangle_index);
			real_polygon3d polygon;
			long vertex_index;
			long plane_designator;

			polygon.resize(k_vertices_per_triangle_count);
			for (vertex_index = 0; vertex_index<k_vertices_per_triangle_count; vertex_index++)
			{
				connected_vertex const *vertex = m_builder->connected->vertices.get_element(triangle->vertex_indices[vertex_index]);
				connected_point const *point = m_builder->connected->points.get_element(vertex->point_index);

				polygon.element(vertex_index) = point->position;
			}

			plane_designator = PORTAL_PLANE_TRIANGLE_DESIGNATOR_REVERSED(triangle_designator) ? (portal_plane->bsp_plane_designator ^ LONG_MIN) : portal_plane->bsp_plane_designator;

			m_chopping_infinite_plane = false;
			m_triangle_designator = triangle_designator;
			chop(polygon, plane_designator);
		}

		return m_triangle_fragment_count;
	}

	long chop_infinite_plane(long portal_plane_index)
	{
		structure_builder_portal_plane const *portal_plane = m_builder->portal_planes.get_element(portal_plane_index);
		real_polygon3d polygon;
		real_rectangle3d const *world_bounds = &m_builder->collision->world_bounds;
		real_rectangle2d bounds;

		match_assert(THIS_FILE, 284, (portal_plane->plane_projection >= _x) && (portal_plane->plane_projection <= _z));

		bounds.x0 = world_bounds->m[global_projection3d_mappings[portal_plane->plane_projection][portal_plane->plane_projection_sign][0]][0];
		bounds.x1 = world_bounds->m[global_projection3d_mappings[portal_plane->plane_projection][portal_plane->plane_projection_sign][0]][1];
		bounds.y0 = world_bounds->m[global_projection3d_mappings[portal_plane->plane_projection][portal_plane->plane_projection_sign][1]][0];
		bounds.y1 = world_bounds->m[global_projection3d_mappings[portal_plane->plane_projection][portal_plane->plane_projection_sign][1]][1];

		{
			real_point2d points[4];

			set_real_point2d(&points[0], bounds.x0, bounds.y0);
			set_real_point2d(&points[1], bounds.x1, bounds.y0);
			set_real_point2d(&points[2], bounds.x1, bounds.y1);
			set_real_point2d(&points[3], bounds.x0, bounds.y1);

			polygon.resize(4);
			project_polygon2d(4, points, &portal_plane->plane, portal_plane->plane_projection, portal_plane->plane_projection_sign, polygon.get_elements());
		}

		m_portal_plane_index = portal_plane_index;
		m_infinite_plane_fragment_count = 0;
		m_chopping_infinite_plane = true;
		chop(polygon, portal_plane->bsp_plane_designator);

		return m_infinite_plane_fragment_count;
	}

	virtual void leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index)
	{
		if (m_chopping_infinite_plane)
		{
			infinite_plane_leaf_handler(leaf_index, polygon, on_node_index);
		}
		else
		{
			triangle_leaf_handler(leaf_index, m_triangle_designator, polygon, on_node_index);
		}
	}

protected:
	virtual void triangle_leaf_handler(long leaf_index, long triangle_designator, real_polygon3d const &polygon, long on_node_index) = 0;
	virtual void infinite_plane_leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index) = 0;

	structure_builder *m_builder;
	long m_portal_plane_index;
	long m_triangle_fragment_count;
	long m_infinite_plane_fragment_count;
	bool m_chopping_infinite_plane;
	long m_triangle_designator;
};

/* Chops the points of a portal by the bsp. */
class portal_chopper : public bsp_polygon_chopper
{
public:
	portal_chopper(structure_builder &builder) :
		bsp_polygon_chopper(builder.collision->bsp3d_nodes.count, builder.collision->bsp3d_nodes.get_elements(), builder.collision->planes.count, builder.collision->planes.get_elements(), -BSP3D_EPSILON, false, false),
		m_builder(&builder)
	{
	}

	void update_array_references()
	{
		set_arrays(m_builder->collision->bsp3d_nodes.count, m_builder->collision->bsp3d_nodes.get_elements(), m_builder->collision->planes.count, m_builder->collision->planes.get_elements());
	}

	long chop(long portal_index)
	{
		structure_builder_portal const *portal = m_builder->portals.get_element(portal_index);
		real_polygon3d polygon;

		m_portal_index = portal_index;
		m_leaf_count = 0;
		polygon.copy_from(&portal->connected_points);
		bsp_polygon_chopper::chop(polygon, portal->bsp_plane_designator);

		return m_leaf_count;
	}

protected:
	structure_builder *m_builder;
	long m_portal_index;
	long m_leaf_count;
};

/* Collects the points of a portal that are inside of the bsp. */
class portal_clipper : public portal_chopper
{
public:
	portal_clipper(structure_builder &builder) :
		portal_chopper(builder)
	{
	}

private:
	virtual void leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index)
	{
		if (leaf_index!=NONE)
		{
			structure_builder_portal *portal = m_builder->portals.get_element(m_portal_index);

			match_assert(THIS_FILE, 328, polygon.count > 0);

			portal->clipped_points.append(&polygon);
			m_leaf_count++;
		}
	}
};

/* Splits the leaves that a portal goes through on the plane of the portal. */
class portal_leaf_cutter : public portal_chopper
{
public:
	portal_leaf_cutter(structure_builder &builder) :
		portal_chopper(builder)
	{
	}

	long cut_leaves(long portal_index)
	{
		structure_builder_portal const *portal = m_builder->portals.get_element(portal_index);
		real_rectangle3d const *world_bounds = &m_builder->collision->world_bounds;
		real_rectangle2d bounds;

		match_assert(THIS_FILE, 422, (portal->plane_projection >= _x) && (portal->plane_projection <= _z));

		bounds.x0 = world_bounds->m[global_projection3d_mappings[portal->plane_projection][portal->plane_projection_sign][0]][0];
		bounds.x1 = world_bounds->m[global_projection3d_mappings[portal->plane_projection][portal->plane_projection_sign][0]][1];
		bounds.y0 = world_bounds->m[global_projection3d_mappings[portal->plane_projection][portal->plane_projection_sign][1]][0];
		bounds.y1 = world_bounds->m[global_projection3d_mappings[portal->plane_projection][portal->plane_projection_sign][1]][1];

		{
			real_point2d points[4];

			set_real_point2d(&points[0], bounds.x0, bounds.y0);
			set_real_point2d(&points[1], bounds.x1, bounds.y0);
			set_real_point2d(&points[2], bounds.x1, bounds.y1);
			set_real_point2d(&points[3], bounds.x0, bounds.y1);

			m_infinite_polygon.resize(4);
			project_polygon2d(4, points, &portal->plane, portal->plane_projection, portal->plane_projection_sign, m_infinite_polygon.get_elements());
		}

		return chop(portal_index);
	}

private:
	virtual void leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index)
	{
		if (leaf_index!=NONE && on_node_index==NONE)
		{
			structure_builder_portal const *portal = m_builder->portals.get_element(m_portal_index);
			real_polygon3d leaf_polygon;
			long depth;
			real leaf_area;
			real portal_area;

			match_assert(THIS_FILE, 364, current_depth > 0);
			match_assert(THIS_FILE, 365, portal->bsp_plane_designator != NONE);

			/* the whole cut through the leaf */
			leaf_polygon.copy_from(&m_infinite_polygon);
			for (depth = 0; depth<current_depth; depth++)
			{
				long node_designator = node_stack[depth];
				bool above = LARGE_BSP3D_DESIGNATOR_FLAG(node_designator);
				large_bsp3d_node const &node = get_node(LARGE_BSP3D_DESIGNATOR_INDEX(node_designator));
				real_plane3d const &plane = get_plane(node.plane_index);

				leaf_polygon.clip(plane, above, epsilon, snap_to_plane);
			}

			leaf_area = leaf_polygon.area(portal->plane);
			portal_area = polygon.area(portal->plane);
			if (portal_area>=k_minimum_leaf_coverage*leaf_area)
			{
				m_builder->collision->split_leaf(node_stack[current_depth-1], leaf_index, PORTAL_PLANE_DESIGNATOR_INDEX(portal->bsp_plane_designator));
				update_array_references();
				m_leaf_count++;
			}
		}
	}

	real_polygon3d m_infinite_polygon;
};

/* Splits the leaves that the triangles of a portal plane go through on the portal plane. */
class c_portal_plane_leaf_cutter : public c_portal_plane_chopper
{
public:
	c_portal_plane_leaf_cutter(structure_builder &builder) :
		c_portal_plane_chopper(builder)
	{
	}

	void cut_leaves(long portal_plane_index)
	{
		m_leaf_triangle_areas.resize(m_builder->collision->leaf_count);
		if (m_leaf_triangle_areas.count>0)
		{
			csmemset(m_leaf_triangle_areas.get_elements(), 0, m_leaf_triangle_areas.element_size*m_leaf_triangle_areas.count);
		}

		chop_triangles(portal_plane_index);
		chop_infinite_plane(portal_plane_index);
	}

private:
	virtual void triangle_leaf_handler(long leaf_index, long triangle_designator, real_polygon3d const &polygon, long on_node_index)
	{
		if (leaf_index!=NONE && on_node_index==NONE)
		{
			real triangle_area = polygon.area(polygon_plane);

			match_assert(THIS_FILE, 466, triangle_area > -_real_epsilon);

			m_leaf_triangle_areas.element(leaf_index) += triangle_area;
			m_triangle_fragment_count++;
		}
	}

	virtual void infinite_plane_leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index)
	{
		if (leaf_index!=NONE && on_node_index==NONE)
		{
			structure_builder_portal_plane const *portal_plane = m_builder->portal_planes.get_element(m_portal_plane_index);
			real leaf_area;
			real triangle_area;

			match_assert(THIS_FILE, 487, current_depth > 0);
			match_assert(THIS_FILE, 488, portal_plane->bsp_plane_designator != NONE);

			leaf_area = polygon.area(portal_plane->plane);
			triangle_area = m_leaf_triangle_areas.element(leaf_index);
			if (triangle_area>=k_minimum_leaf_coverage*leaf_area)
			{
				m_builder->collision->split_leaf(node_stack[current_depth-1], leaf_index, PORTAL_PLANE_DESIGNATOR_INDEX(portal_plane->bsp_plane_designator));
				update_array_references();
				m_infinite_plane_fragment_count++;
			}
		}
	}

	array_template<real> m_leaf_triangle_areas;
};

/* Finds the pairs of leaves that the triangles of a portal plane separate. */
class c_portal_plane_fragment_builder : public bsp_connection_builder
{
public:
	typedef void (*add_fragment_proc)(structure_builder &builder, long portal_plane_index, long leaf0_index, long leaf1_index, long point_count, real_point3d const *points, real fragment_area);

	c_portal_plane_fragment_builder(structure_builder &builder, add_fragment_proc add_fragment) :
		bsp_connection_builder(builder.collision->bsp3d_nodes.count, builder.collision->bsp3d_nodes.get_elements(), builder.collision->planes.count, builder.collision->planes.get_elements(), BSP3D_EPSILON, false, true),
		m_builder(&builder),
		m_add_fragment(add_fragment)
	{
	}

	long build_fragments(long portal_plane_index)
	{
		structure_builder_portal_plane const *portal_plane = m_builder->portal_planes.get_element(portal_plane_index);
		long index;

		m_portal_plane_index = portal_plane_index;

		for (index = 0; index<portal_plane->connected_triangle_designators.count; index++)
		{
			long triangle_designator = portal_plane->connected_triangle_designators.element(index);
			long triangle_index = PORTAL_PLANE_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
			connected_triangle const *triangle = m_builder->connected->triangles.get_element(triangle_index);
			real_polygon3d polygon;
			long vertex_index;
			long plane_designator;

			polygon.resize(k_vertices_per_triangle_count);
			for (vertex_index = 0; vertex_index<k_vertices_per_triangle_count; vertex_index++)
			{
				connected_vertex const *vertex = m_builder->connected->vertices.get_element(triangle->vertex_indices[vertex_index]);
				connected_point const *point = m_builder->connected->points.get_element(vertex->point_index);

				polygon.element(vertex_index) = point->position;
			}

			if (PORTAL_PLANE_TRIANGLE_DESIGNATOR_REVERSED(triangle_designator))
			{
				plane_designator = (portal_plane->bsp_plane_designator ^ LONG_MIN);
			}
			else
			{
				plane_designator = portal_plane->bsp_plane_designator;
			}

			m_triangle_designator = triangle_designator;
			build_connections(polygon, plane_designator);
		}

		return portal_plane->fragments.count;
	}

private:
	virtual void connection_handler(long below_leaf_index, long above_leaf_index, real_polygon3d const &polygon)
	{
		real_point3d const *points = polygon.get_elements();
		long point_count = polygon.count;

		m_add_fragment(*m_builder, m_portal_plane_index, below_leaf_index, above_leaf_index, point_count, points, polygon.area(polygon_plane));
	}

	structure_builder *m_builder;
	long m_portal_plane_index;
	long m_fragment_count;
	long m_triangle_designator;
	add_fragment_proc m_add_fragment;
};

/* ---------- private code */

void structure_builder::update_portal_planes(array_template<long> const *plane_remap_table)
{
	long portal_index;

	match_assert(THIS_FILE, 620, plane_remap_table);
	match_assert(THIS_FILE, 621, plane_remap_table->count == collision->planes.count);

	for (portal_index = 0; portal_index<portals.count; portal_index++)
	{
		structure_builder_portal *portal = portals.get_element(portal_index);

		if (!portal->discarded)
		{
			long bsp_plane_index = plane_remap_table->element(PORTAL_PLANE_DESIGNATOR_INDEX(portal->bsp_plane_designator));

			match_assert(THIS_FILE, 631, collision->planes.is_valid_index(bsp_plane_index));

			portal->bsp_plane_designator = PORTAL_PLANE_DESIGNATOR(bsp_plane_index, PORTAL_PLANE_DESIGNATOR_REVERSED(portal->bsp_plane_designator));
		}
	}
}

bool structure_builder::valid_portal_comparison(structure_builder_portal const *portal0, structure_builder_portal const *portal1, void const *data)
{
	return (portal0->discarded || portal0->unconnected) && !(portal1->discarded || portal1->unconnected);
}

bool structure_builder::collect_valid_portals()
{
	array_template<long> old_portal_indices;
	array_template<long> new_portal_indices;
	bool found_invalid;
	long index;
	long cluster_index;
	long connection_index;
	long designator_index;

	old_portal_indices.resize(portals.count);
	new_portal_indices.resize(portals.count);
	portals.map_sort(valid_portal_comparison, NULL, &old_portal_indices, &new_portal_indices);

	valid_portal_count = 0;
	found_invalid = false;
	for (index = 0; index<portals.count; index++)
	{
		structure_builder_portal const *portal = portals.get_element(index);

		if (!portal->discarded && !portal->unconnected)
		{
			match_assert(THIS_FILE, 669, !found_invalid);
			valid_portal_count++;
		}
		else
		{
			found_invalid = true;
		}
	}

	for (cluster_index = 0; cluster_index<clusters.count; cluster_index++)
	{
		structure_builder_cluster *cluster = clusters.get_element(cluster_index);

		for (designator_index = 0; designator_index<cluster->portal_designators.count; designator_index++)
		{
			long portal_designator = cluster->portal_designators.element(designator_index);
			bool portal_side = PORTAL_DESIGNATOR_REVERSED(portal_designator);
			long portal_index = new_portal_indices.element(PORTAL_DESIGNATOR_INDEX(portal_designator));

			match_assert(THIS_FILE, 691, (portal_index >= 0) && (portal_index < valid_portal_count));

			cluster->portal_designators.element(designator_index) = PORTAL_DESIGNATOR(portal_index, portal_side);
		}
	}

	for (connection_index = 0; connection_index<leaf_portal_connections.count; connection_index++)
	{
		structure_builder_leaf_portal_connection *connection = leaf_portal_connections.get_element(connection_index);

		for (designator_index = 0; designator_index<connection->portal_designators.count; designator_index++)
		{
			long portal_designator = connection->portal_designators.element(designator_index);
			bool portal_side = PORTAL_DESIGNATOR_REVERSED(portal_designator);
			long portal_index = new_portal_indices.element(PORTAL_DESIGNATOR_INDEX(portal_designator));

			match_assert(THIS_FILE, 714, (portal_index >= 0) && (portal_index < portals.count));

			connection->portal_designators.element(designator_index) = PORTAL_DESIGNATOR(portal_index, portal_side);
		}
	}

	assert_portals_valid();
	assert_leaf_portal_connections_valid();
	assert_clusters_valid();

	return true;
}

void structure_builder::portal_found_connected_segment(long segment_index, array_template<long> const *connected_triangle_indices, array_template<long> const *connected_edge_designators, void const *data)
{
	structure_builder *builder = (structure_builder *)data;

	match_assert(THIS_FILE, 747, connected_triangle_indices);
	match_assert(THIS_FILE, 748, connected_triangle_indices->count > 0);
	match_assert(THIS_FILE, 749, connected_edge_designators);

	builder->add_portal(connected_triangle_indices->element(0), connected_triangle_indices, connected_edge_designators);
}

long structure_builder::add_portal(long triangle_index, array_template<long> const *triangle_indices, array_template<long> const *edge_designator_loop)
{
	connected_triangle const *triangle;
	real_plane3d triangle_plane;
	bool convex = true;
	long edge_index;

	match_assert(THIS_FILE, 765, triangle_indices);
	match_assert(THIS_FILE, 766, edge_designator_loop);
	match_assert(THIS_FILE, 767, triangle_indices->count > 0);
	match_assert(THIS_FILE, 768, edge_designator_loop->count >= k_edges_per_triangle_count);

	triangle = connected->triangles.get_element(triangle_index);
	triangle_plane = connected->planes.element(TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator)).plane;
	if (TRIANGLE_PLANE_DESIGNATOR_REVERSED(triangle->plane_designator))
	{
		negate_vector3d(&triangle_plane.n, &triangle_plane.n);
	}

	for (edge_index = 0; edge_index<edge_designator_loop->count; edge_index++)
	{
		long edge_designator = edge_designator_loop->element(edge_index);
		long next_edge_designator = edge_designator_loop->element((edge_index+1)%edge_designator_loop->count);
		bool edge_reversed = TRIANGLE_EDGE_DESIGNATOR_REVERSED(edge_designator);
		bool next_edge_reversed = TRIANGLE_EDGE_DESIGNATOR_REVERSED(next_edge_designator);
		connected_edge const *edge = connected->edges.get_element(TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator));
		connected_edge const *next_edge = connected->edges.get_element(TRIANGLE_EDGE_DESIGNATOR_INDEX(next_edge_designator));
		long point0_index = edge->point_indices[edge_reversed];
		long point1_index = edge->point_indices[!edge_reversed];
		long point2_index = next_edge->point_indices[!next_edge_reversed];
		real_point3d points[3];
		real_vector3d edge_vector;
		real_vector3d next_edge_vector;
		real_vector3d winding_normal;

		points[0] = connected->points.element(point0_index).position;
		points[1] = connected->points.element(point1_index).position;
		points[2] = connected->points.element(point2_index).position;

		vector_from_points3d(&points[0], &points[1], &edge_vector);
		vector_from_points3d(&points[1], &points[2], &next_edge_vector);
		cross_product3d(&edge_vector, &next_edge_vector, &winding_normal);

		if (magnitude_squared3d(&winding_normal)>0.001f)
		{
			real cosine = dot_product3d(&winding_normal, &triangle_plane.n);

			if (cosine<=0.0f)
			{
				convex = false;
				break;
			}
		}
	}

	if (convex)
	{
		long portal_index = portals.new_element_index();
		structure_builder_portal *portal = portals.get_element(portal_index);
		connected_triangle const *triangle;
		connected_material const *material;
		long point_index;

		portal->cluster_indices[0] = portal->cluster_indices[1] = NONE;

		triangle = connected->triangles.get_element(triangle_index);
		material = connected->materials.get_element(triangle->material_index);
		match_assert(THIS_FILE, 837, material->type == _connected_material_type_portal);
		if (TEST_FLAG(material->flags, _connected_material_portal_deafening_bit))
		{
			SET_FLAG(portal->flags, 0, true);
		}

		portal->connected_material_index = triangle->material_index;
		portal->connected_plane_designator = triangle->plane_designator;
		portal->bsp_plane_designator = collision->get_bsp_plane(portal->connected_plane_designator);
		match_assert(THIS_FILE, 846, portal->bsp_plane_designator != NONE);

		if (triangle_indices)
		{
			portal->connected_triangle_indices.copy_from(triangle_indices);
		}
		if (edge_designator_loop)
		{
			portal->edge_designators.copy_from(edge_designator_loop);
		}

		portal->connected_points.resize(portal->edge_designators.count);
		for (point_index = 0; point_index<portal->connected_points.count; point_index++)
		{
			long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(portal->edge_designators.element(point_index));
			bool edge_reversed = TRIANGLE_EDGE_DESIGNATOR_REVERSED(portal->edge_designators.element(point_index));
			connected_edge const *edge = connected->edges.get_element(edge_index);
			connected_point const *point = connected->points.get_element(edge->point_indices[edge_reversed]);

			portal->connected_points.element(point_index) = point->position;
		}

		portal->plane = collision->planes.element(PORTAL_PLANE_DESIGNATOR_INDEX(portal->bsp_plane_designator));
		if (PORTAL_PLANE_DESIGNATOR_REVERSED(portal->bsp_plane_designator))
		{
			plane3d_negate(&portal->plane, &portal->plane);
		}
		portal->plane_projection = projection_from_vector3d(&portal->plane.n);
		portal->plane_projection_sign = projection_sign_from_vector3d(&portal->plane.n, (short)portal->plane_projection)==true;

		portal->projected_points.resize(portal->connected_points.count);
		portal_plane_project_points(portal_index, portal->connected_points.count, portal->connected_points.get_elements(), portal->projected_points.get_elements());

		assert_portal_connected_triangles_are_valid(portal_index);
		assert_portal_connected_edges_are_valid(portal_index);
	}
	else
	{
		connected_triangle const *triangle = connected->triangles.get_element(triangle_index);
		long plane_index = TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator);
		long report_index = match_report_warning(THIS_FILE, 902)(
			connected->error_state,
			"portal non-convex vs plane",
			"portal from triangle #%d on plane #%d (%d triangles, %d edges) didn't have a convex edge loop and was discarded",
			triangle_index,
			plane_index,
			triangle_indices->count,
			edge_designator_loop->count);

		for (edge_index = 0; edge_index<edge_designator_loop->count; edge_index++)
		{
			long connected_edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator_loop->element(edge_index));

			connected->error_add_edge(report_index, connected->error_state, connected_edge_index, global_real_argb_magenta);
		}
	}

	return NONE;
}

bool structure_builder::find_portals()
{
	match_assert(THIS_FILE, 957, !TEST_FLAG(status_flags, _structure_builder_status_found_portals_bit));

	{
		connected_segment_finder segment_finder;

		segment_finder.setup(connected);
		segment_finder.find_connected_segments(
			FLAG(_connected_segment_finder_separate_planes_bit) |
			FLAG(_connected_segment_finder_convex_bit) |
			FLAG(_connected_segment_finder_separate_materials_bit) |
			FLAG(_connected_segment_finder_separate_at_meeting_edge_bit) |
			FLAG(_connected_segment_finder_build_triangle_list_bit) |
			FLAG(_connected_segment_finder_build_edge_loop_bit),
			NONE,
			NONE,
			_connected_material_type_portal,
			0,
			"portals",
			portal_found_connected_segment,
			this);
		match_assert(THIS_FILE, 983, segment_finder.segment_count == portals.count);
	}

	SET_FLAG(status_flags, _structure_builder_status_found_portals_bit, true);

	return true;
}

void structure_builder::discard_portal(long portal_index)
{
	structure_builder_portal *portal = portals.get_element(portal_index);

	if (!portal->discarded)
	{
		long side;

		for (side = 0; side<2; side++)
		{
			if (portal->cluster_indices[side]!=NONE)
			{
				structure_builder_cluster *cluster = clusters.get_element(portal->cluster_indices[side]);
				long designator_index;

				for (designator_index = 0; designator_index<cluster->portal_designators.count; designator_index++)
				{
					if (PORTAL_DESIGNATOR_INDEX(cluster->portal_designators.element(designator_index))==portal_index)
					{
						cluster->portal_designators.delete_element(designator_index);
						break;
					}
				}
			}
		}

		portal->discarded = true;
	}
}

bool structure_builder::build_portal_planes()
{
	long triangle_index;

	match_assert(THIS_FILE, 1104, !TEST_FLAG(status_flags, _structure_builder_status_found_portal_planes_bit));

	progress_new("building portal planes");
	for (triangle_index = 0; triangle_index<connected->triangles.count; triangle_index++)
	{
		connected_triangle const *triangle = connected->triangles.get_element(triangle_index);
		connected_material const *material = connected->materials.get_element(triangle->material_index);

		if (material->type==_connected_material_type_portal)
		{
			long plane_index = TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator);
			bool plane_reversed = TRIANGLE_PLANE_DESIGNATOR_REVERSED(triangle->plane_designator);
			bool triangle_reversed = false;
			structure_builder_portal_plane *portal_plane;
			long portal_plane_index;

			for (portal_plane_index = 0; portal_plane_index<portal_planes.count; portal_plane_index++)
			{
				portal_plane = portal_planes.get_element(portal_plane_index);

				if (plane_index==TRIANGLE_PLANE_DESIGNATOR_INDEX(portal_plane->connected_plane_designator))
				{
					triangle_reversed = plane_reversed!=TRIANGLE_PLANE_DESIGNATOR_REVERSED(portal_plane->connected_plane_designator);
					break;
				}
			}

			if (!portal_planes.is_valid_index(portal_plane_index))
			{
				connected_plane const *plane = connected->planes.get_element(plane_index);

				portal_plane_index = portal_planes.new_element_index();
				portal_plane = portal_planes.get_element(portal_plane_index);
				portal_plane->connected_plane_designator = triangle->plane_designator;
				portal_plane->bsp_plane_designator = collision->get_bsp_plane(portal_plane->connected_plane_designator);
				match_assert(THIS_FILE, 1148, portal_plane->bsp_plane_designator!=NONE);

				portal_plane->plane = collision->planes.element(PORTAL_PLANE_DESIGNATOR_INDEX(portal_plane->bsp_plane_designator));
				if (PORTAL_PLANE_DESIGNATOR_REVERSED(portal_plane->bsp_plane_designator))
				{
					plane3d_negate(&portal_plane->plane, &portal_plane->plane);
				}
				portal_plane->plane_projection = projection_from_vector3d(&portal_plane->plane.n);
				portal_plane->plane_projection_sign = projection_sign_from_vector3d(&portal_plane->plane.n, (short)portal_plane->plane_projection)==true;
				triangle_reversed = false;
			}

			portal_plane = portal_planes.get_element(portal_plane_index);
			portal_plane->connected_triangle_designators.new_element() = PORTAL_PLANE_TRIANGLE_DESIGNATOR(triangle_index, triangle_reversed);
		}
	}

	SET_FLAG(status_flags, _structure_builder_status_found_portal_planes_bit, true);

	return true;
}

void structure_builder::warn_about_exposed_edges() const
{
	edge_checker_s edge_checker(*collision);
	long portal_index;

	match_assert(THIS_FILE, 1183, TEST_FLAG(status_flags, _structure_builder_status_found_portals_bit));

	progress_new("finding exposed portal edges");
	for (portal_index = 0; portal_index<portals.count; portal_index++)
	{
		structure_builder_portal const *portal = portals.get_element(portal_index);

		progress_update(portal_index, portals.count);

		if (!portal->discarded)
		{
			long report_index = NONE;
			long edge_index;

			for (edge_index = 0; edge_index<portal->edge_designators.count; edge_index++)
			{
				connected_edge const *edge = connected->edges.get_element(TRIANGLE_EDGE_DESIGNATOR_INDEX(portal->edge_designators.element(edge_index)));
				long portal_triangle_count = 0;
				long index;

				for (index = 0; index<edge->adjacent_triangle_designators.count; index++)
				{
					connected_triangle const *triangle = connected->triangles.get_element(EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->adjacent_triangle_designators.element(index)));
					connected_material const *material = connected->materials.get_element(triangle->material_index);

					if (material->type==_connected_material_type_portal)
					{
						portal_triangle_count++;
					}
				}

				if (portal_triangle_count==1)
				{
					connected_point const *point0 = connected->points.get_element(edge->point_indices[0]);
					connected_point const *point1 = connected->points.get_element(edge->point_indices[1]);

					if (edge_checker.edge_is_not_buried(point0->position, point1->position))
					{
						if (report_index==NONE)
						{
							report_index = match_report_warning(THIS_FILE, 1229)(error_state, "exposed portal edge", "portal #%d", portal_index);
						}

						error_state->add_line(report_index, &point0->position, &point1->position, global_real_argb_magenta);
					}
				}
			}
		}
	}
	progress_done();
}

bool structure_builder::cut_leaves_by_portals()
{
	portal_leaf_cutter leaf_cutter(*this);
	long portal_index;

	match_assert(THIS_FILE, 1251, !TEST_FLAG(status_flags, _structure_builder_status_cut_leaves_by_portals_bit));

	progress_new("cutting leaves by portals");
	for (portal_index = 0; portal_index<portals.count; portal_index++)
	{
		structure_builder_portal const *portal = portals.get_element(portal_index);

		progress_update(portal_index, portals.count);

		if (!portal->discarded)
		{
			leaf_cutter.cut_leaves(portal_index);
		}
	}
	progress_done();

	SET_FLAG(status_flags, _structure_builder_status_cut_leaves_by_portals_bit, true);

	return true;
}

bool structure_builder::cut_leaves_by_portal_planes()
{
	c_portal_plane_leaf_cutter leaf_cutter(*this);
	long portal_plane_index;

	match_assert(THIS_FILE, 1280, !TEST_FLAG(status_flags, _structure_builder_status_cut_leaves_by_portal_planes_bit));

	progress_new("cutting leaves by portal planes");
	for (portal_plane_index = 0; portal_plane_index<portal_planes.count; portal_plane_index++)
	{
		progress_update(portal_plane_index, portal_planes.count);
		leaf_cutter.cut_leaves(portal_plane_index);
	}
	progress_done();

	SET_FLAG(status_flags, _structure_builder_status_cut_leaves_by_portal_planes_bit, true);

	return true;
}

bool structure_builder::clip_portals_to_bsp()
{
	portal_clipper clipper(*this);
	long portal_index;

	match_assert(THIS_FILE, 1306, TEST_FLAG(status_flags, _structure_builder_status_found_portals_bit));
	match_assert(THIS_FILE, 1307, !TEST_FLAG(status_flags, _structure_builder_status_clipped_portals_bit));

	progress_new("clipping portals");
	for (portal_index = 0; portal_index<portals.count; portal_index++)
	{
		structure_builder_portal const *portal = portals.get_element(portal_index);

		progress_update(portal_index, portals.count);

		if (!portal->discarded)
		{
			if (!clipper.chop(portal_index))
			{
				long report_index = match_report_warning(THIS_FILE, 1320)(error_state, "portal outside world", "portal #%d is completely outside the bsp", portal_index);

				error_state->add_polygon(report_index, portal->connected_points.get_elements(), portal->connected_points.count, global_real_argb_magenta);
				discard_portal(portal_index);
			}
		}
	}
	progress_done();

	SET_FLAG(status_flags, _structure_builder_status_clipped_portals_bit, true);
	assert_portals_valid();

	return true;
}

bool structure_builder::build_portal_fragments()
{
	c_portal_plane_fragment_builder fragment_builder(*this, add_portal_fragment);
	long portal_plane_index;

	match_assert(THIS_FILE, 1345, !TEST_FLAG(status_flags, _structure_builder_status_built_portal_fragments_bit));

	progress_new("building portal fragments");
	for (portal_plane_index = 0; portal_plane_index<portal_planes.count; portal_plane_index++)
	{
		progress_update(portal_plane_index, portal_planes.count);
		fragment_builder.build_fragments(portal_plane_index);
	}
	progress_done();

	SET_FLAG(status_flags, _structure_builder_status_built_portal_fragments_bit, true);

	return true;
}

void structure_builder::add_portal_fragment(structure_builder &builder, long portal_plane_index, long leaf0_index, long leaf1_index, long point_count, real_point3d const *points, real fragment_area)
{
	structure_builder_portal_plane *portal_plane = builder.portal_planes.get_element(portal_plane_index);
	long fragment_index = portal_plane->fragments.new_element_index();
	structure_builder_portal_fragment *fragment = portal_plane->fragments.get_element(fragment_index);

	match_assert(THIS_FILE, 1376, leaf0_index!=NONE);
	match_assert(THIS_FILE, 1377, leaf1_index!=NONE);
	match_assert(THIS_FILE, 1378, fragment_area > -_real_epsilon);

	if (PORTAL_PLANE_DESIGNATOR_REVERSED(portal_plane->bsp_plane_designator))
	{
		fragment->leaf_indices[0] = leaf1_index;
		fragment->leaf_indices[1] = leaf0_index;
	}
	else
	{
		fragment->leaf_indices[0] = leaf0_index;
		fragment->leaf_indices[1] = leaf1_index;
	}

	fragment->area = fragment_area;
	fragment->sliver = leaf_map_detect_sliver_connection(&builder.leaf_map, fragment_area, point_count, points);

	match_assert(THIS_FILE, 1400, point_count>0);
	match_assert(THIS_FILE, 1401, points);

	fragment->point_count = point_count;
	fragment->first_point_index = portal_plane->fragment_points.count;
	portal_plane->fragment_points.append(points, point_count);

	fragment->color_indices[0] = NONE;
	fragment->color_indices[1] = NONE;
	fragment->portal_index = NONE;
}

bool structure_builder::collect_portal_fragments()
{
	long portal_plane_index;

	match_assert(THIS_FILE, 1450, TEST_FLAG(status_flags, _structure_builder_status_colored_fragments_bit));
	match_assert(THIS_FILE, 1451, !TEST_FLAG(status_flags, _structure_builder_status_collected_fragments_bit));
	match_assert(THIS_FILE, 1452, !TEST_FLAG(status_flags, _structure_builder_status_found_portals_bit));

	leak_portal_plane_index = NONE;
	leak_fragment_index = NONE;

	progress_new("collecting portal fragments");
	for (portal_plane_index = 0; portal_plane_index<portal_planes.count; portal_plane_index++)
	{
		structure_builder_portal_plane *portal_plane = portal_planes.get_element(portal_plane_index);
		long report_index = NONE;
		long fragment_index;

		progress_update(portal_plane_index, portal_planes.count);

		for (fragment_index = 0; fragment_index<portal_plane->fragments.count; fragment_index++)
		{
			structure_builder_portal_fragment *fragment = portal_plane->fragments.get_element(fragment_index);

			if (!fragment->sliver)
			{
				long fragment_clusters[2];

				fragment_clusters[0] = portal_plane->colors.element(fragment->color_indices[0]).cluster_index;
				fragment_clusters[1] = portal_plane->colors.element(fragment->color_indices[1]).cluster_index;

				if (fragment_clusters[0]!=fragment_clusters[1])
				{
					structure_builder_portal *portal;
					long portal_index;

					for (portal_index = 0; portal_index<portals.count; portal_index++)
					{
						portal = portals.get_element(portal_index);

						if (portal->portal_plane_index==portal_plane_index &&
							portal->color_indices[0]==fragment->color_indices[0] &&
							portal->color_indices[1]==fragment->color_indices[1])
						{
							break;
						}
					}

					if (!portals.is_valid_index(portal_index))
					{
						portal_index = portals.new_element_index();
						portal = portals.get_element(portal_index);
						portal->plane = portal_plane->plane;
						portal->plane_projection = portal_plane->plane_projection;
						portal->plane_projection_sign = portal_plane->plane_projection_sign;
						portal->bsp_plane_designator = portal_plane->bsp_plane_designator;
						portal->portal_plane_index = portal_plane_index;
						portal->color_indices[0] = fragment->color_indices[0];
						portal->color_indices[1] = fragment->color_indices[1];
						portal->cluster_indices[0] = (short)fragment_clusters[0];
						portal->cluster_indices[1] = (short)fragment_clusters[1];
						match_assert(THIS_FILE, 1515, portal->cluster_indices[0]!=portal->cluster_indices[1]);

						clusters.element(portal->cluster_indices[0]).portal_designators.new_element() = PORTAL_DESIGNATOR(portal_index, false);
						clusters.element(portal->cluster_indices[1]).portal_designators.new_element() = PORTAL_DESIGNATOR(portal_index, true);
					}

					portal = portals.get_element(portal_index);
					fragment->portal_index = portal_index;
					portal->fragment_indices.new_element() = fragment_index;
					portal->clipped_points.append(portal_plane->fragment_points.get_element(fragment->first_point_index), fragment->point_count);
				}
				else
				{
					if (report_index==NONE)
					{
						report_index = match_report_warning(THIS_FILE, 1536)(
							error_state,
							"portal leakage",
							"portal plane #%d fragment #%d leaves %d/%d colors %d/%d are both cluster %d",
							portal_plane_index,
							fragment_index,
							fragment->leaf_indices[0],
							fragment->leaf_indices[1],
							fragment->color_indices[0],
							fragment->color_indices[1],
							fragment_clusters[0]);
					}

					find_portal_leak(portal_plane_index, fragment_index, fragment->leaf_indices[0], fragment->leaf_indices[1]);
					error_state->add_polygon(report_index, portal_plane->fragment_points.get_element(fragment->first_point_index), fragment->point_count, global_real_argb_yellow);
				}
			}
		}

		generate_portal_leak_geometry(portal_plane_index);
	}
	progress_done();

	SET_FLAG(status_flags, _structure_builder_status_collected_fragments_bit, true);

	return true;
}

bool structure_builder::find_portal_leak(long portal_plane_index, long fragment_index, long leaf0_index, long leaf1_index)
{
	array_template<long> leaf_indices;
	array_template<long> connection_indices;
	array_template<real_point3d> leaf_points;
	array_template<real_point3d> connection_points;
	array_template<visited_leaf_storage> path_storage;
	structure_builder_leaf const *leaf0;
	structure_builder_leaf const *leaf1;
	bool found_leak = false;
	long path_length;

	match_assert(THIS_FILE, 1623, TEST_FLAG(status_flags, _structure_builder_status_built_leaf_map_bit));
	match_assert(THIS_FILE, 1624, TEST_FLAG(status_flags, _structure_builder_status_built_clusters_bit));

	leaf0 = leaves.get_element(leaf0_index);
	leaf1 = leaves.get_element(leaf1_index);
	match_assert(THIS_FILE, 1630, leaf0->cluster_index==leaf1->cluster_index);

	leaf_indices.resize(leaves.count);
	connection_indices.resize(leaves.count);
	leaf_points.resize(leaves.count);
	connection_points.resize(leaves.count);
	path_storage.resize(leaves.count);

	path_length = leaf_map_find_path(
		&leaf_map,
		leaf0_index,
		leaf1_index,
		path_storage.count,
		path_storage.get_elements(),
		leaves.count,
		leaf_indices.get_elements(),
		connection_indices.get_elements(),
		leaf_points.get_elements(),
		connection_points.get_elements());

	if (path_length>0)
	{
		found_leak = true;

		if (leak_portal_plane_index!=portal_plane_index || leak_path_length>path_length)
		{
			leak_portal_plane_index = portal_plane_index;
			leak_fragment_index = fragment_index;
			leak_path_length = path_length;
			leak_leaf_indices[0] = leaf0_index;
			leak_leaf_indices[1] = leaf1_index;
			leak_path_leaf_indices.swap(&leaf_indices);
			leak_path_connection_indices.swap(&connection_indices);
			leak_path_leaf_points.swap(&leaf_points);
			leak_path_connection_points.swap(&connection_points);
		}
		else
		{
			found_leak = false;
		}
	}

	return found_leak;
}

void structure_builder::generate_portal_leak_geometry(long portal_plane_index)
{
	if (leak_portal_plane_index==portal_plane_index)
	{
		long report_index = match_report_warning(THIS_FILE, 1682)(
			error_state,
			"portal leak path",
			"portal plane #%d fragment #%d leaves %d/%d leak path-length %d",
			leak_portal_plane_index,
			leak_fragment_index,
			leak_leaf_indices[0],
			leak_leaf_indices[1],
			leak_path_length);
		long path_index;

		error_state->add_comment(report_index, "leak start", leak_path_leaf_points.get_element(0), global_real_argb_green);
		error_state->add_comment(report_index, "leak end", leak_path_leaf_points.get_element(leak_path_length-1), global_real_argb_green);

		for (path_index = 0; path_index<leak_path_length; path_index++)
		{
			error_state->add_vertex(report_index, leak_path_leaf_points.get_element(path_index), 0.125f, global_real_argb_green);

			if (path_index>0)
			{
				error_state->add_line(report_index, leak_path_connection_points.get_element(path_index), leak_path_leaf_points.get_element(path_index), global_real_argb_green);
			}

			if (path_index<leak_path_length-1)
			{
				error_state->add_line(report_index, leak_path_connection_points.get_element(path_index+1), leak_path_leaf_points.get_element(path_index), global_real_argb_green);
			}

			if (path_index>0)
			{
				error_state->add_vertex(report_index, leak_path_connection_points.get_element(path_index), 0.125f, global_real_argb_green);
			}
		}
	}
}

bool structure_builder::convex_portals()
{
	long portal_index;

	match_assert(THIS_FILE, 1720, TEST_FLAG(status_flags, _structure_builder_status_clipped_portals_bit));
	match_assert(THIS_FILE, 1721, !TEST_FLAG(status_flags, _structure_builder_status_convex_portals_bit));

	progress_new("making convex portals");
	for (portal_index = 0; portal_index<portals.count; portal_index++)
	{
		structure_builder_portal *portal = portals.get_element(portal_index);

		progress_update(portal_index, portals.count);

		if (!portal->discarded)
		{
			array_template<real_point2d> projected_points;
			array_template<short> convex_hull_indices;
			long convex_hull_count;
			long vertex_index;

			projected_points.resize(portal->clipped_points.count);
			portal_plane_project_points(portal_index, portal->clipped_points.count, portal->clipped_points.get_elements(), projected_points.get_elements());

			convex_hull_indices.resize(projected_points.count);
			convex_hull_count = convex_hull2d((short)projected_points.count, projected_points.get_elements(), convex_hull_indices.get_elements());

			if (convex_hull_count>=3)
			{
				for (vertex_index = 0; vertex_index<convex_hull_count; vertex_index++)
				{
					long other_vertex_index;

					for (other_vertex_index = vertex_index+1; other_vertex_index<convex_hull_count; other_vertex_index++)
					{
						match_assert(THIS_FILE, 1754, convex_hull_indices.element(vertex_index) != convex_hull_indices.element(other_vertex_index));
					}
				}

				portal->vertices.resize(convex_hull_count);
				for (vertex_index = 0; vertex_index<convex_hull_count; vertex_index++)
				{
					long point_index = convex_hull_indices.element(vertex_index);

					portal->vertices.element(vertex_index) = portal->clipped_points.element(point_index);
				}

				compute_portal_bounds(portal_index, &projected_points, &portal->clipped_points);
			}
			else
			{
				long report_index = match_report_error(THIS_FILE, 1770)(
					error_state,
					"portal couldn't find boundary",
					"portal %d produced an invalid convex hull (%d points from %d points)",
					portal_index,
					convex_hull_count,
					portal->clipped_points.count);
				long point_index;

				for (point_index = 0; point_index<portal->clipped_points.count; point_index++)
				{
					error_state->add_vertex(report_index, portal->clipped_points.get_element(point_index), 0.1f, global_real_argb_yellow);
				}

				discard_portal(portal_index);
			}
		}
	}
	progress_done();

	SET_FLAG(status_flags, _structure_builder_status_convex_portals_bit, true);
	assert_portals_valid();

	return true;
}

void structure_builder::compute_portal_bounds(long portal_index, array_template<real_point2d> const *projected_points, array_template<real_point3d> const *points)
{
	structure_builder_portal *portal = portals.get_element(portal_index);
	real_rectangle2d bounds = *global_null_rectangle2d;
	real_point2d bounds_center2d;
	short point_index;

	for (point_index = 0; point_index<projected_points->count; point_index++)
	{
		bounds.x0 = MIN(bounds.x0, projected_points->element(point_index).x);
		bounds.x1 = MAX(bounds.x1, projected_points->element(point_index).x);
		bounds.y0 = MIN(bounds.y0, projected_points->element(point_index).y);
		bounds.y1 = MAX(bounds.y1, projected_points->element(point_index).y);
	}

	bounds_center2d.x = (bounds.x0+bounds.x1)*0.5f;
	bounds_center2d.y = (bounds.y0+bounds.y1)*0.5f;
	project_point2d(&bounds_center2d, &portal->plane, (short)portal->plane_projection, portal->plane_projection_sign, &portal->centroid);

	portal->bounding_radius = 0.0f;
	for (point_index = 0; point_index<points->count; point_index++)
	{
		real distance = distance3d(points->get_element(point_index), &portal->centroid);

		portal->bounding_radius = MAX(distance, portal->bounding_radius);
	}
}

void structure_builder::assert_portal_connected_triangles_are_valid(long portal_index) const
{
	if (TEST_FLAG(status_flags, _structure_builder_status_found_portals_bit))
	{
		structure_builder_portal const *portal = portals.get_element(portal_index);
		long index;

		match_assert(THIS_FILE, 1842, portal->connected_triangle_indices.count > 0);

		for (index = 0; index<portal->connected_triangle_indices.count; index++)
		{
			long triangle_index = portal->connected_triangle_indices.element(index);
			connected_triangle const *triangle = connected->triangles.get_element(triangle_index);

			match_assert(THIS_FILE, 1849, triangle->material_index == portal->connected_material_index);
			match_vassert(THIS_FILE, 1850, TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator) == TRIANGLE_PLANE_DESIGNATOR_INDEX(portal->connected_plane_designator), "TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator) == TRIANGLE_PLANE_DESIGNATOR_INDEX(portal->connected_plane_designator)");
		}
	}
}

void structure_builder::assert_portal_connected_edges_are_valid(long portal_index) const
{
	if (TEST_FLAG(status_flags, _structure_builder_status_found_portals_bit))
	{
		structure_builder_portal const *portal = portals.get_element(portal_index);
		long edge_index;

		match_assert(THIS_FILE, 1866, portal->edge_designators.count >= k_edges_per_triangle_count);

		for (edge_index = 0; edge_index<portal->edge_designators.count; edge_index++)
		{
			long edge_designator = portal->edge_designators.element(edge_index);
			long next_edge_designator = portal->edge_designators.element((edge_index+1)%portal->edge_designators.count);
			bool edge_reversed = TRIANGLE_EDGE_DESIGNATOR_REVERSED(edge_designator);
			bool next_edge_reversed = TRIANGLE_EDGE_DESIGNATOR_REVERSED(next_edge_designator);
			connected_edge const *edge = connected->edges.get_element(TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator));
			connected_edge const *next_edge = connected->edges.get_element(TRIANGLE_EDGE_DESIGNATOR_INDEX(next_edge_designator));

			match_assert(THIS_FILE, 1877, edge->point_indices[!edge_reversed] == next_edge->point_indices[next_edge_reversed]);

			{
				long point0_index = edge->point_indices[edge_reversed];
				long point1_index = edge->point_indices[!edge_reversed];
				long point2_index = next_edge->point_indices[!next_edge_reversed];
				real_point3d points[3];
				real_vector3d edge_vector;
				real_vector3d next_edge_vector;
				real_vector3d winding_normal;

				points[0] = connected->points.element(point0_index).position;
				points[1] = connected->points.element(point1_index).position;
				points[2] = connected->points.element(point2_index).position;

				vector_from_points3d(&points[0], &points[1], &edge_vector);
				vector_from_points3d(&points[1], &points[2], &next_edge_vector);
				cross_product3d(&edge_vector, &next_edge_vector, &winding_normal);

				if (magnitude_squared3d(&winding_normal)>0.001f)
				{
					match_assert(THIS_FILE, 1900, dot_product3d(&winding_normal, &portal->plane.n) > 0.0f);
				}
			}
		}
	}
}
