/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "errors/error_report.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\collision_geometry\\build_collision_geometry.cpp"

/* ---------- types */

/* The open edges between the same materials are reported together. */
struct open_edge_material_set
{
	long edge_count;
	array_template<long> material_indices;
};

/* ---------- code */

bool collision_geometry::build_collision_geometry()
{
	bool success = true;

	match_assert(THIS_FILE, 39, !TEST_BIT(status_flags, _collision_geometry_status_built_collision_geometry_bit));

	long open_edge_count = 0;

	if (TEST_FLAG(parameter_flags, _collision_geometry_verbose_bit))
	{
		wprintf(c_string_resource(3459).c_str()); // "building collision geometry...\n"
	}

	{
		array_template<open_edge_material_set> open_edge_sets;

		used_edge_count = 0;
		error_state->set_category_generation_flags("open edge", FLAG(_error_report_generation_silent_bit));

		progress_new(c_string_resource(5070).c_str()); // "examining edges"
		edge_trackers.resize(geometry->edges.count);
		for (long connected_edge_index = 0; connected_edge_index < geometry->edges.count; connected_edge_index++)
		{
			edge_tracker *tracker = edge_trackers.get_element(connected_edge_index);

			progress_update(connected_edge_index, geometry->edges.count);

			if (!tracker->create_from_edge(geometry, this, connected_edge_index))
			{
				open_edge_count++;

				long report_index = match_report_error(THIS_FILE, 71)(geometry->error_state, "open edge", "open edge (#%d)", connected_edge_index);

				geometry->error_add_edge(report_index, geometry->error_state, connected_edge_index, global_real_argb_red);

				{
					connected_edge const *edge = geometry->edges.get_element(connected_edge_index);
					open_edge_material_set edge_materials;

					for (long triangle_index = 0; triangle_index < edge->adjacent_triangle_designators.count; triangle_index++)
					{
						long connected_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->adjacent_triangle_designators.element(triangle_index));
						connected_triangle const *triangle = geometry->triangles.get_element(connected_triangle_index);

						edge_materials.material_indices.new_element() = triangle->material_index;
					}
					edge_materials.material_indices.sort(material_index_compare_function, NULL);

					long set_index;

					for (set_index = 0; set_index < open_edge_sets.count; set_index++)
					{
						open_edge_material_set const *set = open_edge_sets.get_element(set_index);
						bool same_materials = true;

						if (set->material_indices.count != edge_materials.material_indices.count)
						{
							same_materials = false;
						}
						else
						{
							for (long index = 0; index < edge_materials.material_indices.count; index++)
							{
								if (set->material_indices.element(index) != edge_materials.material_indices.element(index))
								{
									same_materials = false;
									break;
								}
							}
						}

						if (same_materials)
						{
							break;
						}
					}
					if (set_index >= open_edge_sets.count)
					{
						set_index = open_edge_sets.new_element_index();
						open_edge_sets.element(set_index).material_indices.copy_from(&edge_materials.material_indices);
					}
					open_edge_sets.element(set_index).edge_count++;
				}

			}
		}

		edges.resize_fill(used_edge_count, NONE);

		if (open_edge_count > 0)
		{
			char errbuf[256];

			csnzprintf(errbuf, sizeof(errbuf), "there are %d open or degenerate edges", open_edge_count);
			match_report_error(THIS_FILE, 151)(error_state, errbuf, "the bsp will still import but this MUST be fixed!");
			for (long set_index = 0; set_index < open_edge_sets.count; set_index++)
			{
				open_edge_material_set const *set = open_edge_sets.get_element(set_index);
				wchar_t messagebuf[1024];

				csstrnzcpy(messagebuf, L"", NUMBEROF(messagebuf));
				for (long index = 0; index < set->material_indices.count; index++)
				{
					long material_index = set->material_indices.element(index);
					connected_material const *material = geometry->materials.get_element(material_index);

					if (index > 0)
					{
						csstrnzcat(messagebuf, L" / ", NUMBEROF(messagebuf));
					}
					csstrnzcat(messagebuf, material->original_shader_name, NUMBEROF(messagebuf));
					if (wcscmp(material->original_material_name, L"") != 0)
					{
						csstrnzcat(messagebuf, L" (", NUMBEROF(messagebuf));
						csstrnzcat(messagebuf, material->original_material_name, NUMBEROF(messagebuf));
						csstrnzcat(messagebuf, L")", NUMBEROF(messagebuf));
					}
				}
				error(_error_silent, c_string_resource(3460).c_str(), set->edge_count, c_string_converter(messagebuf).get_wide()); // "\t%3d edges: %s"
			}
		}
	}

	if (success)
	{
		surfaces.resize(2 * geometry->triangles.count + (open_edge_count > 0));
		vertices.resize(geometry->points.count);
		used_surface_count = 0;
		used_vertex_count = 0;
		connected_triangle_to_surface_indices.resize_fill(surfaces.count, NONE);
		connected_point_to_vertex_indices.resize_fill(vertices.count, NONE);
		surface_to_connected_triangle_designators.resize(surfaces.count);

		progress_new(c_string_resource(5071).c_str()); // "building collision surfaces"
		for (long connected_triangle_index = 0; connected_triangle_index < geometry->triangles.count; connected_triangle_index++)
		{
			connected_triangle const *triangle = geometry->triangles.get_element(connected_triangle_index);

			progress_update(connected_triangle_index, geometry->triangles.count);

			if (geometry_section_index == NONE || triangle->section_index == geometry_section_index)
			{
				connected_material const *material = geometry->materials.get_element(triangle->material_index);

				if (TEST_FLAG(material->flags, _connected_material_collision_bit))
				{
					add_collision_surface(connected_triangle_index, false);
					if (TEST_FLAG(material->flags, _connected_material_collision_two_sided_bit))
					{
						add_collision_surface(connected_triangle_index, true);
					}
				}
			}
		}
		progress_done();

		/* the program makes this surface twice, and only uses the second one */
		if (open_edge_count > 0)
		{
			long material_index = 0;
			connected_material const *material = geometry->materials.get_element(material_index);

			open_edge_surface_index = surfaces.new_element_index();

			large_collision_surface *surface = surfaces.get_element(open_edge_surface_index);

			surface->flags = FLAG(_collision_surface_invalid_bit);
			surface->material_index = static_cast<short>(material_index);
			surface->breakable_surface_index = static_cast<byte>(material->breakable_surface_index);
			surface->plane_designator = 0;
			surface->first_edge_index = NONE;
		}
		else
		{
			open_edge_surface_index = NONE;
		}

		/* an invalid surface takes the free sides of the open edges */
		if (open_edge_count > 0)
		{
			long first_open_edge_index = NONE;
			long edge_index;
			long material_index = NONE;
			long breakable_surface_index;
			large_collision_surface *surface;

			for (long connected_material_index = 0; connected_material_index < geometry->materials.count; connected_material_index++)
			{
				connected_material const *material = geometry->materials.get_element(connected_material_index);

				if (TEST_FLAG(material->flags, _connected_material_collision_bit))
				{
					material_index = connected_material_index;
					breakable_surface_index = material->breakable_surface_index;
					break;
				}
			}
			match_assert(THIS_FILE, 278, material_index!=NONE);

			open_edge_surface_index = used_surface_count++;
			surface = surfaces.get_element(open_edge_surface_index);
			surface->flags = FLAG(_collision_surface_invalid_bit);
			surface->material_index = static_cast<short>(material_index);
			surface->breakable_surface_index = static_cast<byte>(breakable_surface_index);
			surface->plane_designator = 0;
			surface->first_edge_index = NONE;

			for (edge_index = 0; edge_index < edges.count; edge_index++)
			{
				large_collision_edge *edge = edges.get_element(edge_index);

				match_assert(THIS_FILE, 299, surfaces.is_valid_index(edge->surface_indices[0]) || surfaces.is_valid_index(edge->surface_indices[1]));

				for (long adjacent_edge_index = 0; adjacent_edge_index < 2; adjacent_edge_index++)
				{
					if (edge->surface_indices[adjacent_edge_index] == NONE)
					{
						edge->surface_indices[adjacent_edge_index] = open_edge_surface_index;
						edge->edge_indices[adjacent_edge_index] = edge_index;
						if (first_open_edge_index == NONE)
						{
							first_open_edge_index = edge_index;
						}
					}
					else
					{
						match_assert(THIS_FILE, 316, surfaces.is_valid_index(edge->surface_indices[adjacent_edge_index]));
						match_assert(THIS_FILE, 317, edge->surface_indices[adjacent_edge_index]!=open_edge_surface_index);
					}
				}
			}

			large_collision_surface *open_edge_surface = surfaces.get_element(open_edge_surface_index);

			match_assert(THIS_FILE, 326, first_open_edge_index!=NONE);
			open_edge_surface->first_edge_index = first_open_edge_index;
		}
		else
		{
			open_edge_surface_index = NONE;
		}

		surfaces.resize(used_surface_count);
		vertices.resize(used_vertex_count);
		surface_to_connected_triangle_designators.resize(surfaces.count);

		assert_geometry_valid();
	}

	progress_new(c_string_resource(5072).c_str()); // "cleaning up after building collision geometry"
	edge_trackers.clear();
	connected_triangle_to_surface_indices.clear();
	connected_point_to_vertex_indices.clear();
	progress_done();

	SET_FLAG(status_flags, _collision_geometry_status_built_collision_geometry_bit, true);

	return success;
}

bool collision_geometry::has_open_edges() const
{
	return open_edge_surface_index != NONE;
}

bool collision_geometry::material_index_compare_function(long const *material_index0, long const *material_index1, void const *compare_data)
{
	return *material_index0 > *material_index1;
}

long collision_geometry::get_bsp_plane(long connected_plane_designator) const
{
	long bsp_plane_designator = connected_to_bsp_plane_indices.element(TRIANGLE_PLANE_DESIGNATOR_INDEX(connected_plane_designator));

	if (bsp_plane_designator != NONE && TRIANGLE_PLANE_DESIGNATOR_REVERSED(connected_plane_designator))
	{
		bsp_plane_designator ^= FLAG(31);
	}

	return bsp_plane_designator;
}

long collision_geometry::add_collision_surface(long connected_triangle_index, bool reversed)
{
	long surface_index;

	if (reversed)
	{
		surface_index = connected_triangle_to_surface_indices.element(2 * connected_triangle_index + 1);
	}
	else
	{
		surface_index = connected_triangle_to_surface_indices.element(2 * connected_triangle_index);
	}

	if (surface_index == NONE)
	{
		connected_triangle const *triangle = geometry->triangles.get_element(connected_triangle_index);
		connected_material const *material = geometry->materials.get_element(triangle->material_index);
		large_collision_surface *surface;
		long connected_vertex_indices[3][2];
		long connected_edge_indices[3];
		long vertex_indices[3][2];
		long edge_indices[3];

		match_assert(THIS_FILE, 385, used_surface_count < surfaces.count);
		surface_index = used_surface_count++;
		surface = surfaces.get_element(surface_index);

		surface->flags = 0;
		SET_FLAG(surface->flags, _collision_surface_climbable_bit, TEST_FLAG(material->flags, _connected_material_collision_ladder_bit));
		SET_FLAG(surface->flags, _collision_surface_two_sided_bit, TEST_FLAG(material->flags, _connected_material_collision_two_sided_bit));
		SET_FLAG(surface->flags, _collision_surface_invisible_bit, TEST_FLAG(material->flags, _connected_material_collision_invisible_bit));
		SET_FLAG(surface->flags, _collision_surface_breakable_bit, TEST_FLAG(material->flags, _connected_material_collision_breakable_bit));
		SET_FLAG(surface->flags, _collision_surface_conveyor_bit, TEST_FLAG(material->flags, _connected_material_collision_conveyor_bit));
		surface->material_index = static_cast<short>(triangle->material_index);
		surface->breakable_surface_index = static_cast<byte>(material->breakable_surface_index);

		match_assert(THIS_FILE, 398, triangle->plane_designator != NONE);
		surface->plane_designator = get_bsp_plane(triangle->plane_designator);
		surface->first_edge_index = NONE;
		if (reversed)
		{
			surface->plane_designator ^= FLAG(31);
		}

		if (reversed)
		{
			connected_triangle_to_surface_indices.element(2 * connected_triangle_index + 1) = surface_index;
		}
		else
		{
			connected_triangle_to_surface_indices.element(2 * connected_triangle_index) = surface_index;
		}

		connected_triangle_designators *surface_designators = surface_to_connected_triangle_designators.get_element(surface_index);
		match_assert(THIS_FILE, 420, surface_designators->triangle_designators.count == 0);
		surface_designators->triangle_designators.new_element() = LARGE_BSP3D_DESIGNATOR(connected_triangle_index, reversed);

		if (reversed)
		{
			connected_vertex_indices[0][0] = triangle->vertex_indices[1];
			connected_vertex_indices[0][1] = triangle->vertex_indices[0];
			connected_vertex_indices[1][0] = triangle->vertex_indices[2];
			connected_vertex_indices[1][1] = triangle->vertex_indices[1];
			connected_vertex_indices[2][0] = triangle->vertex_indices[0];
			connected_vertex_indices[2][1] = triangle->vertex_indices[2];
		}
		else
		{
			connected_vertex_indices[0][0] = triangle->vertex_indices[0];
			connected_vertex_indices[0][1] = triangle->vertex_indices[1];
			connected_vertex_indices[1][0] = triangle->vertex_indices[1];
			connected_vertex_indices[1][1] = triangle->vertex_indices[2];
			connected_vertex_indices[2][0] = triangle->vertex_indices[2];
			connected_vertex_indices[2][1] = triangle->vertex_indices[0];
		}
		connected_edge_indices[0] = TRIANGLE_EDGE_DESIGNATOR_INDEX(triangle->edge_designators[0]);
		connected_edge_indices[1] = TRIANGLE_EDGE_DESIGNATOR_INDEX(triangle->edge_designators[1]);
		connected_edge_indices[2] = TRIANGLE_EDGE_DESIGNATOR_INDEX(triangle->edge_designators[2]);

		for (long index = 0; index < 3; index++)
		{
			for (long side = 0; side < 2; side++)
			{
				connected_vertex const *vertex = geometry->vertices.get_element(connected_vertex_indices[index][side]);

				vertex_indices[index][side] = add_collision_vertex(vertex->point_index);
			}
		}

		for (long index = 0; index < 3; index++)
		{
			edge_indices[index] = add_collision_edge(connected_edge_indices[index], surface_index, reversed, vertex_indices[index][0], vertex_indices[index][1]);
		}

		large_collision_edge *edge0 = edges.get_element(edge_indices[0]);
		large_collision_edge *edge1 = edges.get_element(edge_indices[1]);
		large_collision_edge *edge2 = edges.get_element(edge_indices[2]);
		large_collision_vertex *vertex0 = vertices.get_element(vertex_indices[0][0]);
		large_collision_vertex *vertex1 = vertices.get_element(vertex_indices[1][0]);
		large_collision_vertex *vertex2 = vertices.get_element(vertex_indices[2][0]);
		bool edge0_side = edge0->surface_indices[1] == surface_index;
		bool edge1_side = edge1->surface_indices[1] == surface_index;
		bool edge2_side = edge2->surface_indices[1] == surface_index;

		match_assert(THIS_FILE, 489, edge0->vertex_indices[ edge0_side] == vertex_indices[0][0]);
		match_assert(THIS_FILE, 490, edge0->vertex_indices[!edge0_side] == vertex_indices[0][1]);
		match_assert(THIS_FILE, 491, edge1->vertex_indices[ edge1_side] == vertex_indices[1][0]);
		match_assert(THIS_FILE, 492, edge1->vertex_indices[!edge1_side] == vertex_indices[1][1]);
		match_assert(THIS_FILE, 493, edge2->vertex_indices[ edge2_side] == vertex_indices[2][0]);
		match_assert(THIS_FILE, 494, edge2->vertex_indices[!edge2_side] == vertex_indices[2][1]);
		match_assert(THIS_FILE, 495, edge0->edge_indices[edge0_side] == NONE);
		match_assert(THIS_FILE, 496, edge1->edge_indices[edge1_side] == NONE);
		match_assert(THIS_FILE, 497, edge2->edge_indices[edge2_side] == NONE);

		surface->first_edge_index = MIN(edge_indices[0], MIN(edge_indices[1], edge_indices[2]));

		/* the next edge starts where this one ends */
		if (edge0->vertex_indices[!edge0_side] == edge1->vertex_indices[edge1_side])
		{
			edge0->edge_indices[edge0_side] = edge_indices[1];
		}
		else if (edge0->vertex_indices[!edge0_side] == edge2->vertex_indices[edge2_side])
		{
			edge0->edge_indices[edge0_side] = edge_indices[2];
		}
		else
		{
			match_vassert(THIS_FILE, 511, false, "create edge 0 - vertices do not match");
		}

		if (edge1->vertex_indices[!edge1_side] == edge0->vertex_indices[edge0_side])
		{
			edge1->edge_indices[edge1_side] = edge_indices[0];
		}
		else if (edge1->vertex_indices[!edge1_side] == edge2->vertex_indices[edge2_side])
		{
			edge1->edge_indices[edge1_side] = edge_indices[2];
		}
		else
		{
			match_vassert(THIS_FILE, 523, false, "create edge 1 - vertices do not match");
		}

		if (edge2->vertex_indices[!edge2_side] == edge0->vertex_indices[edge0_side])
		{
			edge2->edge_indices[edge2_side] = edge_indices[0];
		}
		else if (edge2->vertex_indices[!edge2_side] == edge1->vertex_indices[edge1_side])
		{
			edge2->edge_indices[edge2_side] = edge_indices[1];
		}
		else
		{
			match_vassert(THIS_FILE, 535, false, "create edge 0 - vertices do not match");
		}

		if (vertex0->first_edge_index == NONE)
		{
			vertex0->first_edge_index = edge_indices[0];
		}
		if (vertex1->first_edge_index == NONE)
		{
			vertex1->first_edge_index = edge_indices[1];
		}
		if (vertex2->first_edge_index == NONE)
		{
			vertex2->first_edge_index = edge_indices[2];
		}

		for (long index = 0; index < 3; index++)
		{
			long side;
			large_collision_edge const *edge = edges.get_element(edge_indices[index]);

			for (side = 0; side < 2; side++)
			{
				if (edge->edge_indices[side] != NONE)
				{
					large_collision_edge const *adjacent_edge = edges.get_element(edge->edge_indices[side]);

					if (!((adjacent_edge->vertex_indices[0] == edge->vertex_indices[!side] && adjacent_edge->surface_indices[0] == edge->surface_indices[side]) ||
						(adjacent_edge->vertex_indices[1] == edge->vertex_indices[!side] && adjacent_edge->surface_indices[1] == edge->surface_indices[side])))
					{
						match_vassert(THIS_FILE, 561, false, "edge doesn't share a vertex or surface with an adjacent edge");
					}
				}
			}
		}
	}

	return surface_index;
}

long collision_geometry::add_collision_vertex(long connected_point_index)
{
	long vertex_index = *connected_point_to_vertex_indices.get_element(connected_point_index);

	if (vertex_index == NONE)
	{
		connected_point const *point = geometry->points.get_element(connected_point_index);
		large_collision_vertex *vertex;

		match_assert(THIS_FILE, 583, used_vertex_count < vertices.count);
		vertex_index = used_vertex_count++;
		vertex = vertices.get_element(vertex_index);

		vertex->point = point->position;
		vertex->first_edge_index = NONE;

		connected_point_to_vertex_indices.element(connected_point_index) = vertex_index;
	}

	return vertex_index;
}

long collision_geometry::add_collision_edge(long connected_edge_index, long surface_index, bool reversed, long vertex0_index, long vertex1_index)
{
	edge_tracker *tracker = edge_trackers.get_element(connected_edge_index);
	long edge_index = tracker->add_edge_for_surface(surface_index, reversed, vertex0_index, vertex1_index);

	return edge_index;
}

/* does not look at the edge of the connected geometry that it is for */
long collision_geometry::new_edge(long connected_edge_index)
{
	long edge_index = used_edge_count++;

	return edge_index;
}

long collision_geometry::add_surface_to_edge(long edge_index, bool collision_edge_side, long surface_index, long vertex0_index, long vertex1_index)
{
	large_collision_edge *edge = edges.get_element(edge_index);

	match_assert(THIS_FILE, 650, edge->surface_indices[collision_edge_side] == NONE);
	edge->surface_indices[collision_edge_side] = surface_index;

	if (edge->surface_indices[!collision_edge_side] == NONE)
	{
		match_assert(THIS_FILE, 654, edge->vertex_indices[0] == NONE);
		match_assert(THIS_FILE, 655, edge->vertex_indices[1] == NONE);
		edge->vertex_indices[0] = vertex0_index;
		edge->vertex_indices[1] = vertex1_index;
	}
	else
	{
		match_assert(THIS_FILE, 661, edge->vertex_indices[0] == vertex0_index);
		match_assert(THIS_FILE, 662, edge->vertex_indices[1] == vertex1_index);
	}

	return edge_index;
}

bool edge_tracker::create_from_edge(connected_geometry *connected_geom, collision_geometry *collision_geom, long connected_edge_index)
{
	connected_edge const *edge = connected_geom->edges.get_element(connected_edge_index);
	bool all_triangles_joined = true;

	this->connected_geom = connected_geom;
	this->collision_geom = collision_geom;
	this->connected_edge_index = connected_edge_index;
	used_triangle_count = 0;

	/* a two-sided triangle has an entry for each side */
	triangles.resize(2 * edge->adjacent_triangle_designators.count);
	for (long index = 0; index < edge->adjacent_triangle_designators.count; index++)
	{
		long triangle_designator = edge->adjacent_triangle_designators.element(index);
		long triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
		long triangle_type = NONE;
		connected_triangle const *triangle = connected_geom->triangles.get_element(triangle_index);
		connected_material const *material = connected_geom->materials.get_element(triangle->material_index);

		if (collision_geom->geometry_section_index == NONE || triangle->section_index == collision_geom->geometry_section_index)
		{
			if (TEST_FLAG(material->flags, _connected_material_collision_bit))
			{
				if (TEST_FLAG(material->flags, _connected_material_collision_two_sided_bit))
				{
					if (TEST_FLAG(material->flags, _connected_material_collision_separate_sides_bit))
					{
						triangle_type = _triangle_two_sided_separate;
						two_sided_separate_triangle_count++;
					}
					else
					{
						triangle_type = _triangle_two_sided;
						two_sided_triangle_count++;
					}
				}
				else
				{
					triangle_type = _triangle_one_sided;
					one_sided_triangle_count++;
				}
			}
		}

		if (triangle_type != NONE)
		{
			create_triangle_entry(triangle_index, triangle_type, false, EDGE_TRIANGLE_DESIGNATOR_REVERSED(triangle_designator));
			if (triangle_type == _triangle_two_sided || triangle_type == _triangle_two_sided_separate)
			{
				create_triangle_entry(triangle_index, triangle_type, true, !EDGE_TRIANGLE_DESIGNATOR_REVERSED(triangle_designator));
			}
		}
	}
	match_assert(THIS_FILE, 753, used_triangle_count <= triangles.count);
	triangles.resize(used_triangle_count);

	if (triangles.count > 0)
	{
		long const one_sided_flags = FLAG(_triangle_one_sided);
		long const two_sided_flags = FLAG(_triangle_two_sided);
		long const any_two_sided_flags = FLAG(_triangle_two_sided) | FLAG(_triangle_two_sided_separate);

		join_triangles(one_sided_flags, two_sided_flags, false, _edge_closed_one_sided_to_two_sided);
		join_triangles(one_sided_flags, one_sided_flags, false, _edge_closed_one_sided);
		join_triangles(any_two_sided_flags, any_two_sided_flags, false, _edge_closed_two_sided);
		join_triangles(any_two_sided_flags, any_two_sided_flags, true, _edge_closed_two_sided_to_itself);

		/* what is left has nothing on the other side */
		for (long index = 0; index < triangles.count; index++)
		{
			edge_tracker_triangle_entry const *triangle = triangles.get_element(index);

			if (triangle->edge_type == _edge_unassigned)
			{
				long edge_type;

				switch (triangle->triangle_type)
				{
				case _triangle_one_sided:
					edge_type = _edge_open_one_sided;
					break;
				case _triangle_two_sided:
				case _triangle_two_sided_separate:
					edge_type = _edge_open_two_sided;
					break;
				default:
					match_unreachable(THIS_FILE, 800);
					break;
				}

				create_open_triangle_entry(index, edge_type);
				all_triangles_joined = false;
			}
		}
	}

	long triangle_index;
	long edge_index;

	for (triangle_index = 0; triangle_index < triangles.count; triangle_index++)
	{
		edge_tracker_triangle_entry const *triangle = triangles.get_element(triangle_index);

		match_assert(THIS_FILE, 820, (triangle->triangle_type >= 0) && (triangle->triangle_type < NUMBER_OF_EDGE_TRACKER_TRIANGLE_TYPES));
		match_assert(THIS_FILE, 821, (triangle->edge_type >= 0) && (triangle->edge_type < NUMBER_OF_EDGE_TRACKER_ENTRY_TYPES));
		match_assert(THIS_FILE, 822, edges.is_valid_index(triangle->edge_entry_index));
		match_assert(THIS_FILE, 823, connected_geom->triangles.is_valid_index(triangle->connected_triangle_index));
		match_assert(THIS_FILE, 824, (triangle->expected_collision_edge_index >= 0) && (triangle->expected_collision_edge_index < collision_geom->used_edge_count));

		if (triangle->collision_surface_reversed)
		{
			match_assert(THIS_FILE, 828, (triangle->triangle_type == _triangle_two_sided) || (triangle->triangle_type == _triangle_two_sided_separate));
		}
	}

	for (edge_index = 0; edge_index < edges.count; edge_index++)
	{
		edge_tracker_entry const *local_edge = edges.get_element(edge_index);
		edge_tracker_triangle_entry const *triangle0 = triangles.get_element(local_edge->triangle_entry_indices[0]);

		match_assert(THIS_FILE, 837, (local_edge->edge_type >= 0) && (local_edge->edge_type < NUMBER_OF_EDGE_TRACKER_ENTRY_TYPES));
		match_assert(THIS_FILE, 838, (local_edge->collision_edge_index >= 0) && (local_edge->collision_edge_index < collision_geom->used_edge_count));

		match_assert(THIS_FILE, 840, triangle0->edge_entry_index == edge_index);
		match_assert(THIS_FILE, 841, triangle0->edge_type == local_edge->edge_type);
		match_assert(THIS_FILE, 842, triangle0->expected_collision_edge_index == local_edge->collision_edge_index);

		if (local_edge->triangle_entry_indices[1] != NONE)
		{
			edge_tracker_triangle_entry const *triangle1 = triangles.get_element(local_edge->triangle_entry_indices[1]);

			match_assert(THIS_FILE, 848, triangle1->edge_entry_index == edge_index);
			match_assert(THIS_FILE, 849, triangle1->edge_type == local_edge->edge_type);
			match_assert(THIS_FILE, 850, triangle1->expected_collision_edge_index == local_edge->collision_edge_index);

			match_assert(THIS_FILE, 852, triangle0->connected_triangle_reversed != triangle1->connected_triangle_reversed);

			match_assert(THIS_FILE, 854, (local_edge->edge_type >= _edge_closed_one_sided) && (local_edge->edge_type <= _edge_closed_one_sided_to_two_sided));
		}
		else
		{
			match_assert(THIS_FILE, 858, !all_triangles_joined);
			match_assert(THIS_FILE, 859, (local_edge->edge_type == _edge_open_one_sided) || (local_edge->edge_type == _edge_open_two_sided));
		}
	}

	return all_triangles_joined;
}

long edge_tracker::join_triangles(long triangle_type_flags0, long triangle_type_flags1, bool allow_same_triangle, long edge_type)
{
	long result = 0;

	for (long triangle0_index = 0; triangle0_index < triangles.count; triangle0_index++)
	{
		edge_tracker_triangle_entry const *triangle0 = triangles.get_element(triangle0_index);

		if (TEST_FLAG(triangle_type_flags0, triangle0->triangle_type) && triangle0->edge_type == _edge_unassigned)
		{
			long triangle1_index = 0;

			/* do not look at each pair twice */
			if (triangle_type_flags0 == triangle_type_flags1)
			{
				triangle1_index = triangle0_index + 1;
			}

			for (; triangle1_index < triangles.count; triangle1_index++)
			{
				edge_tracker_triangle_entry const *triangle1 = triangles.get_element(triangle1_index);

				if (TEST_FLAG(triangle_type_flags1, triangle1->triangle_type) && triangle1->edge_type == _edge_unassigned &&
					(allow_same_triangle || triangle0->connected_triangle_index != triangle1->connected_triangle_index) &&
					triangle0->connected_triangle_reversed != triangle1->connected_triangle_reversed)
				{
					join_triangle_entries(triangle0_index, triangle1_index, edge_type);
					break;
				}
			}
		}
	}

	return result;
}

void edge_tracker::create_triangle_entry(long connected_triangle_index, long triangle_type, bool collision_surface_reversed, bool connected_triangle_reversed)
{
	edge_tracker_triangle_entry *entry;

	match_assert(THIS_FILE, 959, used_triangle_count < triangles.count);
	entry = triangles.get_element(used_triangle_count++);

	entry->connected_triangle_index = connected_triangle_index;
	entry->collision_surface_reversed = collision_surface_reversed;
	entry->connected_triangle_reversed = connected_triangle_reversed;
	entry->triangle_type = triangle_type;
	entry->edge_type = _edge_unassigned;
	entry->edge_entry_index = NONE;
	entry->expected_collision_edge_index = NONE;
}

void edge_tracker::join_triangle_entries(long entry0_index, long entry1_index, long edge_type)
{
	edge_tracker_triangle_entry *entry0 = triangles.get_element(entry0_index);
	edge_tracker_triangle_entry *entry1 = triangles.get_element(entry1_index);
	long edge_entry_index = edges.new_element_index();
	edge_tracker_entry *edge = edges.get_element(edge_entry_index);

	match_assert(THIS_FILE, 988, entry0->connected_triangle_reversed != entry1->connected_triangle_reversed);
	match_assert(THIS_FILE, 989, entry0->edge_entry_index == NONE);
	match_assert(THIS_FILE, 990, entry1->edge_entry_index == NONE);

	long collision_edge_index = collision_geom->new_edge(connected_edge_index);

	edge->edge_type = edge_type;
	edge->collision_edge_index = collision_edge_index;
	edge->triangle_entry_indices[0] = entry0_index;
	edge->triangle_entry_indices[1] = entry1_index;

	entry0->edge_type = edge_type;
	entry0->edge_entry_index = edge_entry_index;
	entry0->expected_collision_edge_index = edge->collision_edge_index;

	entry1->edge_type = edge_type;
	entry1->edge_entry_index = edge_entry_index;
	entry1->expected_collision_edge_index = edge->collision_edge_index;
}

void edge_tracker::create_open_triangle_entry(long entry_index, long edge_type)
{
	edge_tracker_triangle_entry *entry = triangles.get_element(entry_index);
	long edge_entry_index = edges.new_element_index();
	edge_tracker_entry *edge = edges.get_element(edge_entry_index);

	match_assert(THIS_FILE, 1022, entry->edge_entry_index == NONE);

	long collision_edge_index = collision_geom->new_edge(connected_edge_index);

	edge->edge_type = edge_type;
	edge->collision_edge_index = collision_edge_index;
	edge->triangle_entry_indices[0] = entry_index;
	edge->triangle_entry_indices[1] = NONE;

	entry->edge_type = edge_type;
	entry->edge_entry_index = edge_entry_index;
	entry->expected_collision_edge_index = edge->collision_edge_index;
}

long edge_tracker::add_edge_for_surface(long surface_index, bool reversed, long vertex0_index, long vertex1_index)
{
	connected_triangle_designators const *triangle_designators = collision_geom->surface_to_connected_triangle_designators.get_element(surface_index);
	edge_tracker_triangle_entry const *triangle_entry;
	long index;
	long connected_triangle_index;
	long collision_edge_index;
	bool collision_edge_side;

	match_assert(THIS_FILE, 1056, triangle_designators->triangle_designators.count == 1);
	connected_triangle_index = LARGE_BSP3D_DESIGNATOR_INDEX(triangle_designators->triangle_designators.element(0));

	triangle_entry = NULL;
	for (index = 0; index < triangles.count; index++)
	{
		edge_tracker_triangle_entry const *entry = triangles.get_element(index);

		if (entry->connected_triangle_index == connected_triangle_index && entry->collision_surface_reversed == reversed)
		{
			triangle_entry = entry;
			break;
		}
	}
	match_assert(THIS_FILE, 1072, triangle_entry != NULL);

	long edge_vertex0_index;
	long edge_vertex1_index;

	collision_edge_index = triangle_entry->expected_collision_edge_index;
	if (triangle_entry->connected_triangle_reversed)
	{
		collision_edge_side = true;
		edge_vertex0_index = vertex1_index;
		edge_vertex1_index = vertex0_index;
	}
	else
	{
		collision_edge_side = false;
		edge_vertex0_index = vertex0_index;
		edge_vertex1_index = vertex1_index;
	}

	collision_geom->add_surface_to_edge(collision_edge_index, collision_edge_side, surface_index, edge_vertex0_index, edge_vertex1_index);

	return collision_edge_index;
}
