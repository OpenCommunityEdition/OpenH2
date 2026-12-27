/* ---------- headers */

#include "architect/h2alang/h2alang.h"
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
#include "tool/geometry/structure_geometry/structure_builder.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\structure_geometry\\structure_build_portals.cpp"

/* a leaf is only split by a portal plane whose triangles cover this much of the cut through the leaf */
static real const k_minimum_leaf_coverage = 0.25f;

/* two portals are joined if their common convex hull is not larger than both of them by more than this */
static real const k_maximum_joined_portal_area_ratio = 1.25f;

#define BSP3D_EPSILON (1.0f/4096.0f)

/* ---------- macros */

/* a designator of a connected triangle of a portal plane: reversed if the normal of the triangle is against the one of the plane */
#define PORTAL_PLANE_TRIANGLE_DESIGNATOR(triangle_index, reversed) (((triangle_index) & MASK(31)) | ((reversed) ? LONG_MIN : 0))
#define PORTAL_PLANE_TRIANGLE_DESIGNATOR_INDEX(designator) ((designator) & MASK(31))
#define PORTAL_PLANE_TRIANGLE_DESIGNATOR_REVERSED(designator) (((designator) & LONG_MIN) != 0)

/* ---------- types */

/* Chops the connected triangles of a portal plane, and then the whole plane, by the bsp. */
class c_portal_plane_chopper : public bsp_polygon_chopper
{
public:
	c_portal_plane_chopper(structure_builder &builder, real epsilon, bool snap_to_plane, bool scale_epsilon) :
		bsp_polygon_chopper(builder.collision->bsp3d_nodes.count, builder.collision->bsp3d_nodes.get_elements(), builder.collision->planes.count, builder.collision->planes.get_elements(), epsilon, snap_to_plane, scale_epsilon),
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
			long plane_designator;
			real_polygon3d polygon;
			long vertex_index;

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

			m_chopping_infinite_plane = false;
			m_triangle_designator = triangle_designator;
			chop(polygon, plane_designator);
		}

		return m_triangle_fragment_count;
	}

	long chop_infinite_plane(long portal_plane_index)
	{
		structure_builder_portal_plane const *portal_plane = m_builder->portal_planes.get_element(portal_plane_index);
		real_polygon3d infinite_plane_polygon;
		real_rectangle2d infinite_2d_bounds;
		real_rectangle3d const *world_bounds = &m_builder->collision->world_bounds;
		real_point2d points[4];

		match_assert(THIS_FILE, 150, (portal_plane->plane_projection >= _x) && (portal_plane->plane_projection <= _z));

		infinite_2d_bounds.x0 = world_bounds->m[global_projection3d_mappings[portal_plane->plane_projection][portal_plane->plane_projection_sign][0]][0];
		infinite_2d_bounds.x1 = world_bounds->m[global_projection3d_mappings[portal_plane->plane_projection][portal_plane->plane_projection_sign][0]][1];
		infinite_2d_bounds.y0 = world_bounds->m[global_projection3d_mappings[portal_plane->plane_projection][portal_plane->plane_projection_sign][1]][0];
		infinite_2d_bounds.y1 = world_bounds->m[global_projection3d_mappings[portal_plane->plane_projection][portal_plane->plane_projection_sign][1]][1];

		set_real_point2d(&points[0], infinite_2d_bounds.x0, infinite_2d_bounds.y0);
		set_real_point2d(&points[1], infinite_2d_bounds.x1, infinite_2d_bounds.y0);
		set_real_point2d(&points[2], infinite_2d_bounds.x1, infinite_2d_bounds.y1);
		set_real_point2d(&points[3], infinite_2d_bounds.x0, infinite_2d_bounds.y1);

		infinite_plane_polygon.resize(4);
		project_polygon2d(4, points, &portal_plane->plane, portal_plane->plane_projection, portal_plane->plane_projection_sign, infinite_plane_polygon.get_elements());

		m_portal_plane_index = portal_plane_index;
		m_infinite_plane_fragment_count = 0;
		m_chopping_infinite_plane = true;
		chop(infinite_plane_polygon, portal_plane->bsp_plane_designator);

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

/* Splits the leaves that the triangles of a portal plane go through on the portal plane. */
class c_portal_plane_leaf_cutter : public c_portal_plane_chopper
{
public:
	c_portal_plane_leaf_cutter(structure_builder &builder) :
		c_portal_plane_chopper(builder, -BSP3D_EPSILON, false, false)
	{
	}

	void cut_leaves(long portal_plane_index)
	{
		m_leaf_triangle_areas.resize(m_builder->collision->leaf_count);
		m_leaf_triangle_areas.fill(0);
		chop_triangles(portal_plane_index);
		chop_infinite_plane(portal_plane_index);
	}

private:
	virtual void triangle_leaf_handler(long leaf_index, long triangle_designator, real_polygon3d const &polygon, long on_node_index)
	{
		if (leaf_index!=NONE && on_node_index==NONE)
		{
			real triangle_area = polygon.area(polygon_plane);

			match_assert(THIS_FILE, 199, triangle_area > -_real_epsilon);

			m_leaf_triangle_areas.element(leaf_index) += triangle_area;
			m_triangle_fragment_count++;
		}
	}

	virtual void infinite_plane_leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index)
	{
		if (leaf_index!=NONE && on_node_index==NONE)
		{
			structure_builder_portal_plane const *portal_plane = m_builder->portal_planes.get_element(m_portal_plane_index);
			bool split_leaf = false;
			real leaf_area;
			real triangle_area;
			real minimum_triangle_area;

			match_assert(THIS_FILE, 220, current_depth > 0);
			match_assert(THIS_FILE, 221, portal_plane->bsp_plane_designator != NONE);

			leaf_area = polygon.area(portal_plane->plane);
			triangle_area = m_leaf_triangle_areas.element(leaf_index);
			minimum_triangle_area = k_minimum_leaf_coverage*leaf_area;
			split_leaf = minimum_triangle_area<=triangle_area;

			if (split_leaf)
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
	typedef void (*add_fragment_proc)(structure_builder &builder, long portal_plane_index, long leaf0_index, long leaf1_index, long point_count, real_point3d const *points, bool closes_connection, real fragment_area);

	c_portal_plane_fragment_builder(structure_builder &builder, add_fragment_proc add_fragment) :
		bsp_connection_builder(builder.collision->bsp3d_nodes.count, builder.collision->bsp3d_nodes.get_elements(), builder.collision->planes.count, builder.collision->planes.get_elements(), BSP3D_EPSILON, false, true),
		m_builder(&builder),
		m_add_fragment(add_fragment)
	{
	}

	long build_fragments(long portal_plane_index)
	{
		structure_builder_portal_plane *portal_plane = m_builder->portal_planes.get_element(portal_plane_index);
		long index;

		m_portal_plane_index = portal_plane_index;

		for (index = 0; index<portal_plane->connected_triangle_designators.count; index++)
		{
			long triangle_designator = portal_plane->connected_triangle_designators.element(index);
			long triangle_index = PORTAL_PLANE_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
			connected_triangle const *triangle = m_builder->connected->triangles.get_element(triangle_index);
			long plane_designator;
			real_polygon3d polygon;
			long vertex_index;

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

			/* the triangle a little too small finds the connections, a little too large what closes them */
			m_closes_connection = false;
			set_epsilon(BSP3D_EPSILON, false);
			build_connections(polygon, plane_designator);

			m_closes_connection = true;
			set_epsilon(-BSP3D_EPSILON, false);
			build_connections(polygon, plane_designator);
		}

		return portal_plane->fragments.count;
	}

private:
	virtual void connection_handler(long below_leaf_index, long above_leaf_index, real_polygon3d const &polygon)
	{
		m_add_fragment(*m_builder, m_portal_plane_index, below_leaf_index, above_leaf_index, polygon.size(), polygon.get_elements(), m_closes_connection, polygon.area(polygon_plane));
	}

	structure_builder *m_builder;
	long m_portal_plane_index;
	long m_fragment_count;
	long m_triangle_designator;
	bool m_closes_connection;
	add_fragment_proc m_add_fragment;
};

/* ---------- private code */

void structure_builder::update_portal_planes(array_template<long> const *plane_remap_table)
{
	long portal_index;

	match_assert(THIS_FILE, 362, plane_remap_table);
	match_assert(THIS_FILE, 363, plane_remap_table->count == collision->planes.count);

	for (portal_index = 0; portal_index<portals.count; portal_index++)
	{
		structure_builder_portal *portal = portals.get_element(portal_index);

		if (!portal->discarded)
		{
			long bsp_plane_index = plane_remap_table->element(PORTAL_PLANE_DESIGNATOR_INDEX(portal->bsp_plane_designator));

			match_assert(THIS_FILE, 373, collision->planes.is_valid_index(bsp_plane_index));

			portal->bsp_plane_designator = PORTAL_PLANE_DESIGNATOR(bsp_plane_index, PORTAL_PLANE_DESIGNATOR_REVERSED(portal->bsp_plane_designator));
		}
	}
}

bool structure_builder::valid_portal_comparison(structure_builder_portal const *portal0, structure_builder_portal const *portal1, void const *data)
{
	return portal0->discarded && !portal1->discarded;
}

bool structure_builder::collect_valid_portals()
{
	bool success = true;
	array_template<long> old_portal_indices;
	array_template<long> new_portal_indices;

	old_portal_indices.resize(portals.count);
	new_portal_indices.resize(portals.count);
	portals.map_sort(valid_portal_comparison, NULL, &old_portal_indices, &new_portal_indices);

	long index;
	bool found_invalid = false;

	valid_portal_count = 0;
	for (index = 0; index<portals.count; index++)
	{
		structure_builder_portal const *portal = portals.get_element(index);

		if (portal->discarded)
		{
			found_invalid = true;
		}
		else
		{
			match_assert(THIS_FILE, 411, !found_invalid);
			valid_portal_count++;
		}
	}

	long cluster_index;

	for (cluster_index = 0; cluster_index<clusters.count; cluster_index++)
	{
		structure_builder_cluster *cluster = clusters.get_element(cluster_index);
		long designator_index;

		for (designator_index = 0; designator_index<cluster->portal_designators.count; designator_index++)
		{
			long portal_designator = cluster->portal_designators.element(designator_index);
			long portal_index = PORTAL_DESIGNATOR_INDEX(portal_designator);
			bool portal_side = PORTAL_DESIGNATOR_REVERSED(portal_designator);

			portal_index = new_portal_indices.element(portal_index);
			match_assert(THIS_FILE, 433, (portal_index >= 0) && (portal_index < valid_portal_count));

			cluster->portal_designators.element(designator_index) = PORTAL_DESIGNATOR(portal_index, portal_side);
		}
	}

	assert_portals_valid();
	assert_clusters_valid();

	return success;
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
	bool success = true;
	long triangle_index;

	match_assert(THIS_FILE, 497, !TEST_BIT(status_flags, _structure_builder_status_found_portal_planes_bit));

	progress_new(c_string_resource(0x135f).c_str());
	for (triangle_index = 0; triangle_index<connected->triangles.count; triangle_index++)
	{
		connected_triangle const *triangle = connected->triangles.get_element(triangle_index);
		connected_material const *material = connected->materials.get_element(triangle->material_index);

		if (material->type==_connected_material_type_portal)
		{
			bool one_way = TEST_FLAG(material->flags, _connected_material_portal_one_way_bit);
			long plane_index = TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator);
			bool plane_reversed = TRIANGLE_PLANE_DESIGNATOR_REVERSED(triangle->plane_designator);
			long portal_plane_index;
			bool triangle_reversed = false;

			for (portal_plane_index = 0; portal_plane_index<portal_planes.count; portal_plane_index++)
			{
				structure_builder_portal_plane const *portal_plane = portal_planes.get_element(portal_plane_index);

				/* the triangles of a one-way portal must face the same way */
				if ((one_way ?
						triangle->plane_designator==portal_plane->connected_plane_designator :
						plane_index==TRIANGLE_PLANE_DESIGNATOR_INDEX(portal_plane->connected_plane_designator)) &&
					triangle->material_index==portal_plane->connected_material_index)
				{
					triangle_reversed = plane_reversed!=TRIANGLE_PLANE_DESIGNATOR_REVERSED(portal_plane->connected_plane_designator);
					break;
				}
			}

			if (!portal_planes.is_valid_index(portal_plane_index))
			{
				connected_plane const *plane = connected->planes.get_element(plane_index);
				structure_builder_portal_plane *portal_plane;

				portal_plane_index = portal_planes.new_element_index();
				portal_plane = portal_planes.get_element(portal_plane_index);
				portal_plane->connected_material_index = triangle->material_index;
				portal_plane->connected_plane_designator = triangle->plane_designator;
				portal_plane->bsp_plane_designator = collision->get_bsp_plane(portal_plane->connected_plane_designator);
				match_assert(THIS_FILE, 544, portal_plane->bsp_plane_designator!=NONE);

				portal_plane->plane = collision->planes.element(PORTAL_PLANE_DESIGNATOR_INDEX(portal_plane->bsp_plane_designator));
				if (PORTAL_PLANE_DESIGNATOR_REVERSED(portal_plane->bsp_plane_designator))
				{
					plane3d_negate(&portal_plane->plane, &portal_plane->plane);
				}
				portal_plane->plane_projection = projection_from_vector3d(&portal_plane->plane.n);
				portal_plane->plane_projection_sign = projection_sign_from_vector3d(&portal_plane->plane.n, (short)portal_plane->plane_projection)==true;
				triangle_reversed = false;
			}

			portal_planes.element(portal_plane_index).connected_triangle_designators.new_element() = PORTAL_PLANE_TRIANGLE_DESIGNATOR(triangle_index, triangle_reversed);
		}
	}

	SET_FLAG(status_flags, _structure_builder_status_found_portal_planes_bit, true);

	return success;
}

bool structure_builder::cut_leaves_by_portal_planes()
{
	bool success = true;
	c_portal_plane_leaf_cutter leaf_cutter(*this);
	long portal_plane_index;

	match_assert(THIS_FILE, 580, !TEST_BIT(status_flags, _structure_builder_status_cut_leaves_by_portal_planes_bit));

	progress_new(c_string_resource(0x1360).c_str());
	for (portal_plane_index = 0; portal_plane_index<portal_planes.count; portal_plane_index++)
	{
		progress_update(portal_plane_index, portal_planes.count);
		leaf_cutter.cut_leaves(portal_plane_index);
	}
	progress_done();

	SET_FLAG(status_flags, _structure_builder_status_cut_leaves_by_portal_planes_bit, true);

	return success;
}

bool structure_builder::build_portal_fragments()
{
	bool success = true;
	c_portal_plane_fragment_builder fragment_builder(*this, add_portal_fragment);
	long portal_plane_index;

	match_assert(THIS_FILE, 606, !TEST_BIT(status_flags, _structure_builder_status_built_portal_fragments_bit));

	progress_new(c_string_resource(0x1361).c_str());
	for (portal_plane_index = 0; portal_plane_index<portal_planes.count; portal_plane_index++)
	{
		progress_update(portal_plane_index, portal_planes.count);
		fragment_builder.build_fragments(portal_plane_index);
	}
	progress_done();

	SET_FLAG(status_flags, _structure_builder_status_built_portal_fragments_bit, true);

	return success;
}

void structure_builder::add_portal_fragment(structure_builder &builder, long portal_plane_index, long leaf0_index, long leaf1_index, long point_count, real_point3d const *points, bool closes_connection, real fragment_area)
{
	structure_builder_portal_plane *portal_plane = builder.portal_planes.get_element(portal_plane_index);
	long fragment_index = portal_plane->fragments.new_element_index();
	structure_builder_portal_fragment *fragment = &portal_plane->fragments.element(fragment_index);

	match_assert(THIS_FILE, 638, leaf0_index!=NONE);
	match_assert(THIS_FILE, 639, leaf1_index!=NONE);
	match_assert(THIS_FILE, 640, fragment_area > -_real_epsilon);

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
	fragment->closes_connection = closes_connection;
	fragment->sliver = leaf_map_detect_sliver_connection(&builder.leaf_map, fragment_area, point_count, points);

	match_assert(THIS_FILE, 665, point_count>0);
	match_assert(THIS_FILE, 666, points);

	fragment->point_count = point_count;
	fragment->first_point_index = portal_plane->fragment_points.size();
	portal_plane->fragment_points.append(points, point_count);

	fragment->color_indices[0] = NONE;
	fragment->color_indices[1] = NONE;
	fragment->portal_index = NONE;
}

bool structure_builder::collect_portal_fragments()
{
	bool success = true;
	long portal_plane_index;

	match_assert(THIS_FILE, 716, TEST_BIT(status_flags, _structure_builder_status_colored_fragments_bit));
	match_assert(THIS_FILE, 717, !TEST_BIT(status_flags, _structure_builder_status_collected_fragments_bit));

	leak_portal_plane_index = NONE;
	leak_fragment_index = NONE;

	progress_new(c_string_resource(0x1362).c_str());
	for (portal_plane_index = 0; portal_plane_index<portal_planes.count; portal_plane_index++)
	{
		structure_builder_portal_plane *portal_plane = portal_planes.get_element(portal_plane_index);
		long report_index = NONE;
		long fragment_index;

		progress_update(portal_plane_index, portal_planes.count);

		for (fragment_index = 0; fragment_index<portal_plane->fragments.count; fragment_index++)
		{
			structure_builder_portal_fragment *fragment = &portal_plane->fragments.element(fragment_index);

			if (!fragment->closes_connection && !fragment->sliver)
			{
				long fragment_clusters[2];

				fragment_clusters[0] = portal_plane->colors.element(fragment->color_indices[0]).cluster_index;
				fragment_clusters[1] = portal_plane->colors.element(fragment->color_indices[1]).cluster_index;

				if (fragment_clusters[0]!=fragment_clusters[1])
				{
					long portal_index;

					for (portal_index = 0; portal_index<portals.count; portal_index++)
					{
						structure_builder_portal const *portal = portals.get_element(portal_index);

						if (portal->portal_plane_index==portal_plane_index &&
							portal->adjacent_colors[0]==fragment->color_indices[0] &&
							portal->adjacent_colors[1]==fragment->color_indices[1])
						{
							break;
						}
					}

					if (!portals.is_valid_index(portal_index))
					{
						structure_builder_portal *portal;
						connected_material const *material = connected->materials.get_element(portal_plane->connected_material_index);

						portal_index = portals.new_element_index();
						portal = portals.get_element(portal_index);
						portal->plane = portal_plane->plane;
						portal->plane_projection = portal_plane->plane_projection;
						portal->plane_projection_sign = portal_plane->plane_projection_sign;
						portal->bsp_plane_designator = portal_plane->bsp_plane_designator;

						portal->flags =
							(TEST_FLAG(material->flags, _connected_material_portal_door_bit) ? FLAG(_cluster_portal_door_bit) : 0) |
							(TEST_FLAG(material->flags, _connected_material_portal_one_way_bit) && !PORTAL_PLANE_DESIGNATOR_REVERSED(portal->bsp_plane_designator) ? FLAG(_cluster_portal_one_way_bit) : 0) |
							(TEST_FLAG(material->flags, _connected_material_portal_no_way_bit) ? FLAG(_cluster_portal_no_way_bit) : 0) |
							(TEST_FLAG(material->flags, _connected_material_portal_deafening_bit) ? FLAG(_cluster_portal_ai_deafening_bit) : 0) |
							(TEST_FLAG(material->flags, _connected_material_portal_one_way_bit) && PORTAL_PLANE_DESIGNATOR_REVERSED(portal->bsp_plane_designator) ? FLAG(_cluster_portal_one_way_reversed_bit) : 0) |
							(TEST_FLAG(material->flags, _connected_material_portal_one_way_reversed_bit) ? FLAG(_cluster_portal_blocks_sound_bit) : 0);
						portal->portal_plane_index = portal_plane_index;
						portal->adjacent_colors[0] = fragment->color_indices[0];
						portal->adjacent_colors[1] = fragment->color_indices[1];
						portal->cluster_indices[0] = (short)fragment_clusters[0];
						portal->cluster_indices[1] = (short)fragment_clusters[1];
						match_assert(THIS_FILE, 792, portal->cluster_indices[0]!=portal->cluster_indices[1]);

						clusters.element(portal->cluster_indices[0]).portal_designators.new_element() = PORTAL_DESIGNATOR(portal_index, false);
						clusters.element(portal->cluster_indices[1]).portal_designators.new_element() = PORTAL_DESIGNATOR(portal_index, true);
					}

					structure_builder_portal *portal = portals.get_element(portal_index);

					fragment->portal_index = portal_index;
					portal->fragment_indices.new_element() = fragment_index;
					portal->points.append(portal_plane->fragment_points.get_element(fragment->first_point_index), fragment->point_count);
				}
				else
				{
					if (report_index==NONE)
					{
						report_index = match_report_warning(THIS_FILE, 813)(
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

	return success;
}

bool structure_builder::find_portal_leak(long portal_plane_index, long fragment_index, long leaf0_index, long leaf1_index)
{
	array_template<long> leaf_indices;
	array_template<long> connection_indices;
	array_template<real_point3d> leaf_points;
	array_template<real_point3d> connection_points;
	array_template<visited_leaf_storage> path_storage;
	long path_length;
	bool found_leak = false;
	structure_builder_leaf const *leaf0;
	structure_builder_leaf const *leaf1;

	match_assert(THIS_FILE, 900, TEST_BIT(status_flags, _structure_builder_status_built_leaf_map_bit));
	match_assert(THIS_FILE, 901, TEST_BIT(status_flags, _structure_builder_status_built_clusters_bit));

	leaf0 = leaves.get_element(leaf0_index);
	leaf1 = leaves.get_element(leaf1_index);
	match_assert(THIS_FILE, 907, leaf0->cluster_index==leaf1->cluster_index);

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

		if (leak_portal_plane_index==portal_plane_index && leak_path_length<=path_length)
		{
			found_leak = false;
		}
	}

	if (found_leak)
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

	return found_leak;
}

void structure_builder::generate_portal_leak_geometry(long portal_plane_index)
{
	if (leak_portal_plane_index==portal_plane_index)
	{
		long report_index = match_report_warning(THIS_FILE, 959)(
			error_state,
			"portal leak path",
			"portal plane #%d fragment #%d leaves %d/%d leak path-length %d",
			leak_portal_plane_index,
			leak_fragment_index,
			leak_leaf_indices[0],
			leak_leaf_indices[1],
			leak_path_length);
		long path_index;

		error_state->add_comment(report_index, "leak start", &leak_path_leaf_points.element(0), global_real_argb_green);
		error_state->add_comment(report_index, "leak end", &leak_path_leaf_points.element(leak_path_length-1), global_real_argb_green);

		for (path_index = 0; path_index<leak_path_length; path_index++)
		{
			error_state->add_vertex(report_index, &leak_path_leaf_points.element(path_index), 0.125f, global_real_argb_green);

			if (path_index>0)
			{
				error_state->add_line(report_index, &leak_path_connection_points.element(path_index), &leak_path_leaf_points.element(path_index), global_real_argb_green);
			}

			if (path_index<leak_path_length-1)
			{
				error_state->add_line(report_index, &leak_path_connection_points.element(path_index+1), &leak_path_leaf_points.element(path_index), global_real_argb_green);
			}

			if (path_index>0)
			{
				error_state->add_vertex(report_index, &leak_path_connection_points.element(path_index), 0.125f, global_real_argb_green);
			}
		}
	}
}

bool structure_builder::join_portals()
{
	bool success = true;
	long portal_index;

	match_assert(THIS_FILE, 997, TEST_BIT(status_flags, _structure_builder_status_collected_fragments_bit));
	match_assert(THIS_FILE, 998, !TEST_BIT(status_flags, _structure_builder_status_joined_portals_bit));

	progress_new(c_string_resource(0x1363).c_str());
	for (portal_index = 0; portal_index<portals.count; portal_index++)
	{
		structure_builder_portal *portal = portals.get_element(portal_index);

		progress_update(portal_index, portals.count);

		if (!portal->discarded)
		{
			array_template<real_point3d> current_vertices;
			array_template<real_point2d> current_vertices2d;
			array_template<real_point3d> current_hull_vertices;
			array_template<real_point2d> current_hull_vertices2d;
			real current_area;

			current_vertices.copy_from(&portal->points);

			if (build_portal_convex_hull(portal_index, &current_vertices, &current_vertices2d, &current_hull_vertices, &current_hull_vertices2d))
			{
				current_area = (real)fabs(polygon2d_area(current_hull_vertices2d.count, current_hull_vertices2d.get_elements()));
			}
			else
			{
				long report_index = match_report_error(THIS_FILE, 1025)(
					error_state,
					"portal couldn't find boundary",
					"portal %d produced an invalid convex hull (%d points from %d points)",
					portal_index,
					current_vertices2d.count,
					current_vertices.count);
				long point_index;

				for (point_index = 0; point_index<current_vertices.count; point_index++)
				{
					error_state->add_vertex(report_index, current_vertices.get_element(point_index), 0.1f, global_real_argb_yellow);
				}

				discard_portal(portal_index);
			}

			if (!portal->discarded)
			{
				long test_portal_index;

				for (test_portal_index = portal_index+1; test_portal_index<portals.count; test_portal_index++)
				{
					structure_builder_portal *test_portal = portals.get_element(test_portal_index);

					if (!test_portal->discarded &&
						test_portal->portal_plane_index==portal->portal_plane_index &&
						test_portal->cluster_indices[0]==portal->cluster_indices[0] &&
						test_portal->cluster_indices[1]==portal->cluster_indices[1])
					{
						array_template<real_point2d> test_vertices2d;
						array_template<real_point3d> test_hull_vertices;
						array_template<real_point2d> test_hull_vertices2d;

						match_assert(THIS_FILE, 1058, test_portal->adjacent_colors[0]!=portal->adjacent_colors[0] || test_portal->adjacent_colors[1]!=portal->adjacent_colors[1]);

						if (build_portal_convex_hull(test_portal_index, &test_portal->points, &test_vertices2d, &test_hull_vertices, &test_hull_vertices2d))
						{
							array_template<real_point3d> joined_vertices;
							array_template<real_point2d> joined_vertices2d;
							array_template<real_point3d> joined_hull_vertices;
							array_template<real_point2d> joined_hull_vertices2d;

							joined_vertices.append(&current_vertices);
							joined_vertices.append(&test_portal->points);

							if (build_portal_convex_hull(portal_index, &joined_vertices, &joined_vertices2d, &joined_hull_vertices, &joined_hull_vertices2d))
							{
								real test_area = (real)fabs(polygon2d_area(test_hull_vertices2d.count, test_hull_vertices2d.get_elements()));
								real joined_area = (real)fabs(polygon2d_area(joined_hull_vertices2d.count, joined_hull_vertices2d.get_elements()));

								if (joined_area<(real)((current_area+test_area)*k_maximum_joined_portal_area_ratio))
								{
									current_vertices.swap(&joined_vertices);
									current_vertices2d.swap(&joined_vertices2d);
									current_hull_vertices.swap(&joined_hull_vertices);
									current_hull_vertices2d.swap(&joined_hull_vertices2d);
									current_area = joined_area;
									discard_portal(test_portal_index);
								}
							}
						}
					}
				}

				portal->points.swap(&current_vertices);
				portal->vertices.swap(&current_hull_vertices);
				compute_portal_bounds(portal_index, &portal->points, &current_vertices2d);
			}
		}
	}
	progress_done();

	SET_FLAG(status_flags, _structure_builder_status_joined_portals_bit, true);
	assert_portals_valid();

	return success;
}

bool structure_builder::build_portal_convex_hull(long portal_index, array_template<real_point3d> const *portal_vertices, array_template<real_point2d> *vertices2d, array_template<real_point3d> *hull_vertices, array_template<real_point2d> *hull_vertices2d)
{
	array_template<short> convex_hull_indices;
	long convex_hull_count;
	bool result = false;

	match_assert(THIS_FILE, 1128, portal_vertices);
	match_assert(THIS_FILE, 1129, vertices2d);
	match_assert(THIS_FILE, 1130, hull_vertices);
	match_assert(THIS_FILE, 1131, hull_vertices2d);
	match_assert(THIS_FILE, 1132, !portals.element(portal_index).discarded);

	vertices2d->resize(portal_vertices->count);
	portal_plane_project_points(portal_index, portal_vertices->count, portal_vertices->get_elements(), vertices2d->get_elements());

	convex_hull_indices.resize(vertices2d->count);
	convex_hull_count = convex_hull2d((short)vertices2d->count, vertices2d->get_elements(), convex_hull_indices.get_elements());

	if (convex_hull_count>=3)
	{
		long vertex_index;

		for (vertex_index = 0; vertex_index<convex_hull_count; vertex_index++)
		{
			long other_vertex_index;

			for (other_vertex_index = vertex_index+1; other_vertex_index<convex_hull_count; other_vertex_index++)
			{
				match_assert(THIS_FILE, 1152, convex_hull_indices.element(vertex_index) != convex_hull_indices.element(other_vertex_index));
			}
		}

		hull_vertices->resize(convex_hull_count);
		hull_vertices2d->resize(convex_hull_count);
		for (vertex_index = 0; vertex_index<convex_hull_count; vertex_index++)
		{
			hull_vertices->element(vertex_index) = portal_vertices->element(convex_hull_indices.element(vertex_index));
			hull_vertices2d->element(vertex_index) = vertices2d->element(convex_hull_indices.element(vertex_index));
		}

		result = true;
	}

	return result;
}

void structure_builder::compute_portal_bounds(long portal_index, array_template<real_point3d> const *points, array_template<real_point2d> const *projected_points)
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
