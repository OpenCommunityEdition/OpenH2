/* ---------- headers */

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
	long open_edge_count;
	long connected_triangle_index;

	match_assert(THIS_FILE, 38, !TEST_BIT(status_flags, _collision_geometry_status_built_collision_geometry_bit));

	open_edge_count = 0;
	if (TEST_FLAG(parameter_flags, _collision_geometry_verbose_bit))
	{
		printf("building collision geometry...\n");
	}

	{
		array_template<open_edge_material_set> open_edge_sets;
		long connected_edge_index;

		used_edge_count = 0;
		error_state->set_category_generation_flags("open edge", FLAG(_error_report_generation_silent_bit));

		progress_new("examining edges");
		edge_trackers.resize(geometry->edges.count);
		for (connected_edge_index = 0; connected_edge_index < geometry->edges.count; connected_edge_index++)
		{
			edge_tracker *tracker = edge_trackers.get_element(connected_edge_index);

			progress_update(connected_edge_index, geometry->edges.count);

			if (!tracker->create_from_edge(geometry, this, connected_edge_index))
			{
				long report_index;

				open_edge_count++;
				report_index = match_report_error(THIS_FILE, 70)(geometry->error_state, "open edge", "open edge (#%d)", connected_edge_index);

				geometry->error_add_edge(report_index, geometry->error_state, connected_edge_index, global_real_argb_red);

				{
					connected_edge const *edge = geometry->edges.get_element(connected_edge_index);
					open_edge_material_set edge_materials;
					long triangle_index;
					long set_index;

					for (triangle_index = 0; triangle_index < edge->adjacent_triangle_designators.count; triangle_index++)
					{
						connected_triangle const *triangle = geometry->triangles.get_element(EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->adjacent_triangle_designators.element(triangle_index)));

						edge_materials.material_indices.new_element() = triangle->material_index;
					}
					edge_materials.material_indices.sort(material_index_compare_function, NULL);

					for (set_index = 0; set_index < open_edge_sets.count; set_index++)
					{
						open_edge_material_set const *set = open_edge_sets.get_element(set_index);

						if (set->material_indices.count == edge_materials.material_indices.count)
						{
							bool same_materials = true;
							long index;

							for (index = 0; index < edge_materials.material_indices.count; index++)
							{
								if (set->material_indices.element(index) != edge_materials.material_indices.element(index))
								{
									same_materials = false;
									break;
								}
							}
							if (same_materials)
							{
								break;
							}
						}
					}
					if (set_index >= open_edge_sets.count)
					{
						set_index = open_edge_sets.new_element_index();
						open_edge_sets.get_element(set_index)->material_indices.copy_from(&edge_materials.material_indices);
					}
					open_edge_sets.get_element(set_index)->edge_count++;
				}

			}
		}

		edges.resize_fill(used_edge_count, NONE);

		if (open_edge_count > 0)
		{
			char errbuf[256];
			long set_index;

			csnzprintf(errbuf, sizeof(errbuf), "there are %d open or degenerate edges", open_edge_count);
			match_report_error(THIS_FILE, 150)(error_state, errbuf, "the bsp will still import but this MUST be fixed!");
			for (set_index = 0; set_index < open_edge_sets.count; set_index++)
			{
				open_edge_material_set const *set = open_edge_sets.get_element(set_index);
				char messagebuf[1024];
				long index;

				csstrnzcpy(messagebuf, "", sizeof(messagebuf));
				for (index = 0; index < set->material_indices.count; index++)
				{
					connected_material const *material = geometry->materials.get_element(set->material_indices.element(index));

					if (index > 0)
					{
						csstrnzcat(messagebuf, " / ", sizeof(messagebuf));
					}
					csstrnzcat(messagebuf, material->original_shader_name, sizeof(messagebuf));
					if (strcmp(material->original_material_name, ""))
					{
						csstrnzcat(messagebuf, " (", sizeof(messagebuf));
						csstrnzcat(messagebuf, material->original_material_name, sizeof(messagebuf));
						csstrnzcat(messagebuf, ")", sizeof(messagebuf));
					}
				}
				error(_error_silent, "\t%3d edges: %s", set->edge_count, messagebuf);
			}
		}
	}

	surfaces.resize(2 * geometry->triangles.count + (open_edge_count > 0));
	vertices.resize(geometry->points.count);
	used_surface_count = 0;
	used_vertex_count = 0;
	connected_triangle_to_surface_indices.resize_fill(surfaces.count, NONE);
	connected_point_to_vertex_indices.resize_fill(vertices.count, NONE);
	surface_to_connected_triangle_designators.resize(surfaces.count);

	progress_new("building collision surfaces");
	for (connected_triangle_index = 0; connected_triangle_index < geometry->triangles.count; connected_triangle_index++)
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
		connected_material const *material = geometry->materials.get_element(0);
		large_collision_surface *surface;

		open_edge_surface_index = surfaces.new_element_index();
		surface = surfaces.get_element(open_edge_surface_index);
		surface->flags = FLAG(_collision_surface_invalid_bit);
		surface->material_index = 0;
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
		large_collision_surface *surface;
		long first_open_edge_index = NONE;
		long material_index = NONE;
		long breakable_surface_index;
		long connected_material_index;
		long edge_index;

		for (connected_material_index = 0; connected_material_index < geometry->materials.count; connected_material_index++)
		{
			connected_material const *material = geometry->materials.get_element(connected_material_index);

			if (TEST_FLAG(material->flags, _connected_material_collision_bit))
			{
				material_index = connected_material_index;
				breakable_surface_index = material->breakable_surface_index;
				break;
			}
		}
		match_assert(THIS_FILE, 277, material_index!=NONE);

		open_edge_surface_index = used_surface_count++;
		surface = surfaces.get_element(open_edge_surface_index);
		surface->material_index = static_cast<short>(material_index);
		surface->flags = FLAG(_collision_surface_invalid_bit);
		surface->breakable_surface_index = static_cast<byte>(breakable_surface_index);
		surface->plane_designator = 0;
		surface->first_edge_index = NONE;

		for (edge_index = 0; edge_index < edges.count; edge_index++)
		{
			large_collision_edge *edge = edges.get_element(edge_index);
			long adjacent_edge_index;

			match_assert(THIS_FILE, 298, surfaces.is_valid_index(edge->surface_indices[0]) || surfaces.is_valid_index(edge->surface_indices[1]));

			for (adjacent_edge_index = 0; adjacent_edge_index < 2; adjacent_edge_index++)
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
					match_assert(THIS_FILE, 315, surfaces.is_valid_index(edge->surface_indices[adjacent_edge_index]));
					match_assert(THIS_FILE, 316, edge->surface_indices[adjacent_edge_index]!=open_edge_surface_index);
				}
			}
		}

		surface = surfaces.get_element(open_edge_surface_index);
		match_assert(THIS_FILE, 325, first_open_edge_index!=NONE);
		surface->first_edge_index = first_open_edge_index;
	}
	else
	{
		open_edge_surface_index = NONE;
	}

	surfaces.resize(used_surface_count);
	vertices.resize(used_vertex_count);
	surface_to_connected_triangle_designators.resize(surfaces.count);

	assert_geometry_valid();

	progress_new("cleaning up after building collision geometry");
	edge_trackers.clear();
	connected_triangle_to_surface_indices.clear();
	connected_point_to_vertex_indices.clear();
	progress_done();

	SET_FLAG(status_flags, _collision_geometry_status_built_collision_geometry_bit, true);

	return true;
}

bool collision_geometry::has_open_edges() const
{
	return open_edge_surface_index != NONE;
}

bool collision_geometry::material_index_compare_function(long const *material_index0, long const *material_index1, void const *compare_data)
{
	return *material_index0 > *material_index1;
}

long collision_geometry::get_bsp_plane(long connected_plane_designator)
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
	long surface_index = connected_triangle_to_surface_indices.element(2 * connected_triangle_index + reversed);

	if (surface_index == NONE)
	{
		connected_triangle const *triangle = geometry->triangles.get_element(connected_triangle_index);
		connected_material const *material = geometry->materials.get_element(triangle->material_index);
		large_collision_surface *surface;
		connected_triangle_designators *surface_designators;
		long connected_vertex_indices[3][2];
		long connected_edge_indices[3];
		long vertex_indices[3][2];
		long edge_indices[3];
		large_collision_edge *edge0;
		large_collision_edge *edge1;
		large_collision_edge *edge2;
		large_collision_vertex *vertex0;
		large_collision_vertex *vertex1;
		large_collision_vertex *vertex2;
		bool edge0_side;
		bool edge1_side;
		bool edge2_side;
		long index;
		long side;

		match_assert(THIS_FILE, 375, used_surface_count < surfaces.count);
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

		match_assert(THIS_FILE, 388, triangle->plane_designator != NONE);
		surface->plane_designator = get_bsp_plane(triangle->plane_designator);
		surface->first_edge_index = NONE;
		if (reversed)
		{
			surface->plane_designator ^= FLAG(31);
		}

		connected_triangle_to_surface_indices.element(2 * connected_triangle_index + reversed) = surface_index;

		surface_designators = surface_to_connected_triangle_designators.get_element(surface_index);
		match_assert(THIS_FILE, 403, surface_designators->triangle_designators.count == 0);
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

		for (index = 0; index < 3; index++)
		{
			for (side = 0; side < 2; side++)
			{
				connected_vertex const *vertex = geometry->vertices.get_element(connected_vertex_indices[index][side]);

				vertex_indices[index][side] = add_collision_vertex(vertex->point_index);
			}
		}

		for (index = 0; index < 3; index++)
		{
			edge_indices[index] = edge_trackers.get_element(connected_edge_indices[index])->add_edge_for_surface(surface_index, reversed, vertex_indices[index][0], vertex_indices[index][1]);
		}

		edge0 = edges.get_element(edge_indices[0]);
		edge1 = edges.get_element(edge_indices[1]);
		edge2 = edges.get_element(edge_indices[2]);
		vertex0 = vertices.get_element(vertex_indices[0][0]);
		vertex1 = vertices.get_element(vertex_indices[1][0]);
		vertex2 = vertices.get_element(vertex_indices[2][0]);
		edge0_side = edge0->surface_indices[1] == surface_index;
		edge1_side = edge1->surface_indices[1] == surface_index;
		edge2_side = edge2->surface_indices[1] == surface_index;

		match_assert(THIS_FILE, 472, edge0->vertex_indices[ edge0_side] == vertex_indices[0][0]);
		match_assert(THIS_FILE, 473, edge0->vertex_indices[!edge0_side] == vertex_indices[0][1]);
		match_assert(THIS_FILE, 474, edge1->vertex_indices[ edge1_side] == vertex_indices[1][0]);
		match_assert(THIS_FILE, 475, edge1->vertex_indices[!edge1_side] == vertex_indices[1][1]);
		match_assert(THIS_FILE, 476, edge2->vertex_indices[ edge2_side] == vertex_indices[2][0]);
		match_assert(THIS_FILE, 477, edge2->vertex_indices[!edge2_side] == vertex_indices[2][1]);
		match_assert(THIS_FILE, 478, edge0->edge_indices[edge0_side] == NONE);
		match_assert(THIS_FILE, 479, edge1->edge_indices[edge1_side] == NONE);
		match_assert(THIS_FILE, 480, edge2->edge_indices[edge2_side] == NONE);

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
			match_vassert(THIS_FILE, 494, false, "create edge 0 - vertices do not match");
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
			match_vassert(THIS_FILE, 506, false, "create edge 1 - vertices do not match");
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
			match_vassert(THIS_FILE, 518, false, "create edge 0 - vertices do not match");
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

		for (index = 0; index < 3; index++)
		{
			large_collision_edge const *edge = edges.get_element(edge_indices[index]);

			for (side = 0; side < 2; side++)
			{
				if (edge->edge_indices[side] != NONE)
				{
					large_collision_edge const *adjacent_edge = edges.get_element(edge->edge_indices[side]);

					match_vassert(THIS_FILE, 544, (adjacent_edge->vertex_indices[0] == edge->vertex_indices[!side] && adjacent_edge->surface_indices[0] == edge->surface_indices[side]) ||
						(adjacent_edge->vertex_indices[1] == edge->vertex_indices[!side] && adjacent_edge->surface_indices[1] == edge->surface_indices[side]), "edge doesn't share a vertex or surface with an adjacent edge");
				}
			}
		}
	}

	return surface_index;
}

long collision_geometry::add_collision_vertex(long connected_point_index)
{
	long vertex_index = connected_point_to_vertex_indices.element(connected_point_index);

	if (vertex_index == NONE)
	{
		connected_point const *point = geometry->points.get_element(connected_point_index);
		large_collision_vertex *vertex;

		match_assert(THIS_FILE, 566, used_vertex_count < vertices.count);
		vertex_index = used_vertex_count++;
		vertex = vertices.get_element(vertex_index);

		vertex->point = point->position;
		vertex->first_edge_index = NONE;

		connected_point_to_vertex_indices.element(connected_point_index) = vertex_index;
	}

	return vertex_index;
}

long collision_geometry::add_surface_to_edge(long edge_index, bool collision_edge_side, long surface_index, long vertex0_index, long vertex1_index)
{
	large_collision_edge *edge = edges.get_element(edge_index);

	match_assert(THIS_FILE, 633, edge->surface_indices[collision_edge_side] == NONE);
	edge->surface_indices[collision_edge_side] = surface_index;

	if (edge->surface_indices[!collision_edge_side] == NONE)
	{
		match_assert(THIS_FILE, 637, edge->vertex_indices[0] == NONE);
		match_assert(THIS_FILE, 638, edge->vertex_indices[1] == NONE);
		edge->vertex_indices[0] = vertex0_index;
		edge->vertex_indices[1] = vertex1_index;
	}
	else
	{
		match_assert(THIS_FILE, 644, edge->vertex_indices[0] == vertex0_index);
		match_assert(THIS_FILE, 645, edge->vertex_indices[1] == vertex1_index);
	}

	return edge_index;
}

bool edge_tracker::create_from_edge(connected_geometry *connected_geom, collision_geometry *collision_geom, long connected_edge_index)
{
	connected_edge const *edge = connected_geom->edges.get_element(connected_edge_index);
	bool all_triangles_joined = true;
	long index;

	this->connected_geom = connected_geom;
	this->collision_geom = collision_geom;
	this->connected_edge_index = connected_edge_index;
	used_triangle_count = 0;

	/* a two-sided triangle has an entry for each side */
	triangles.resize(2 * edge->adjacent_triangle_designators.count);
	for (index = 0; index < edge->adjacent_triangle_designators.count; index++)
	{
		long triangle_designator = edge->adjacent_triangle_designators.element(index);
		long triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
		connected_triangle const *triangle = connected_geom->triangles.get_element(triangle_index);
		connected_material const *material = connected_geom->materials.get_element(triangle->material_index);

		if (collision_geom->geometry_section_index == NONE || triangle->section_index == collision_geom->geometry_section_index)
		{
			if (TEST_FLAG(material->flags, _connected_material_collision_bit))
			{
				long triangle_type;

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

				create_triangle_entry(triangle_index, triangle_type, false, EDGE_TRIANGLE_DESIGNATOR_REVERSED(triangle_designator));
				if (triangle_type == _triangle_two_sided || triangle_type == _triangle_two_sided_separate)
				{
					create_triangle_entry(triangle_index, triangle_type, true, !EDGE_TRIANGLE_DESIGNATOR_REVERSED(triangle_designator));
				}
			}
		}
	}
	match_assert(THIS_FILE, 736, used_triangle_count <= triangles.count);
	triangles.resize(used_triangle_count);

	if (triangles.count > 0)
	{
		join_triangles(FLAG(_triangle_one_sided), FLAG(_triangle_two_sided), false, _edge_closed_one_sided_to_two_sided);
		join_triangles(FLAG(_triangle_one_sided), FLAG(_triangle_one_sided), false, _edge_closed_one_sided);
		join_triangles(FLAG(_triangle_two_sided) | FLAG(_triangle_two_sided_separate), FLAG(_triangle_two_sided) | FLAG(_triangle_two_sided_separate), false, _edge_closed_two_sided);
		join_triangles(FLAG(_triangle_two_sided) | FLAG(_triangle_two_sided_separate), FLAG(_triangle_two_sided) | FLAG(_triangle_two_sided_separate), true, _edge_closed_two_sided_to_itself);

		/* what is left has nothing on the other side */
		for (index = 0; index < triangles.count; index++)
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
					match_unreachable(THIS_FILE, 783);
					break;
				}

				create_open_triangle_entry(index, edge_type);
				all_triangles_joined = false;
			}
		}
	}

	for (index = 0; index < triangles.count; index++)
	{
		edge_tracker_triangle_entry const *triangle = triangles.get_element(index);

		match_assert(THIS_FILE, 803, (triangle->triangle_type >= 0) && (triangle->triangle_type < NUMBER_OF_EDGE_TRACKER_TRIANGLE_TYPES));
		match_assert(THIS_FILE, 804, (triangle->edge_type >= 0) && (triangle->edge_type < NUMBER_OF_EDGE_TRACKER_ENTRY_TYPES));
		match_assert(THIS_FILE, 805, edges.is_valid_index(triangle->edge_entry_index));
		match_assert(THIS_FILE, 806, connected_geom->triangles.is_valid_index(triangle->connected_triangle_index));
		match_assert(THIS_FILE, 807, (triangle->expected_collision_edge_index >= 0) && (triangle->expected_collision_edge_index < collision_geom->used_edge_count));

		if (triangle->collision_surface_reversed)
		{
			match_assert(THIS_FILE, 811, (triangle->triangle_type == _triangle_two_sided) || (triangle->triangle_type == _triangle_two_sided_separate));
		}
	}

	{
		long edge_index;

		for (edge_index = 0; edge_index < edges.count; edge_index++)
		{
			edge_tracker_entry const *edge = edges.get_element(edge_index);
			edge_tracker_triangle_entry const *triangle0 = triangles.get_element(edge->triangle_entry_indices[0]);

			match_assert(THIS_FILE, 820, (edge->edge_type >= 0) && (edge->edge_type < NUMBER_OF_EDGE_TRACKER_ENTRY_TYPES));
			match_assert(THIS_FILE, 821, (edge->collision_edge_index >= 0) && (edge->collision_edge_index < collision_geom->used_edge_count));

			match_assert(THIS_FILE, 823, triangle0->edge_entry_index == edge_index);
			match_assert(THIS_FILE, 824, triangle0->edge_type == edge->edge_type);
			match_assert(THIS_FILE, 825, triangle0->expected_collision_edge_index == edge->collision_edge_index);

			if (edge->triangle_entry_indices[1] != NONE)
			{
				edge_tracker_triangle_entry const *triangle1 = triangles.get_element(edge->triangle_entry_indices[1]);

				match_assert(THIS_FILE, 831, triangle1->edge_entry_index == edge_index);
				match_assert(THIS_FILE, 832, triangle1->edge_type == edge->edge_type);
				match_assert(THIS_FILE, 833, triangle1->expected_collision_edge_index == edge->collision_edge_index);

				match_assert(THIS_FILE, 835, triangle0->connected_triangle_reversed != triangle1->connected_triangle_reversed);

				match_assert(THIS_FILE, 837, (edge->edge_type >= _edge_closed_one_sided) && (edge->edge_type <= _edge_closed_one_sided_to_two_sided));
			}
			else
			{
				match_assert(THIS_FILE, 841, !all_triangles_joined);
				match_assert(THIS_FILE, 842, (edge->edge_type == _edge_open_one_sided) || (edge->edge_type == _edge_open_two_sided));
			}
		}
	}

	return all_triangles_joined;
}

long edge_tracker::join_triangles(long triangle_type_flags0, long triangle_type_flags1, bool allow_same_triangle, long edge_type)
{
	long triangle0_index;

	for (triangle0_index = 0; triangle0_index < triangles.count; triangle0_index++)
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

	return 0;
}

void edge_tracker::create_triangle_entry(long connected_triangle_index, long triangle_type, bool collision_surface_reversed, bool connected_triangle_reversed)
{
	edge_tracker_triangle_entry *entry;

	match_assert(THIS_FILE, 942, used_triangle_count < triangles.count);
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
	long collision_edge_index;

	match_assert(THIS_FILE, 971, entry0->connected_triangle_reversed != entry1->connected_triangle_reversed);
	match_assert(THIS_FILE, 972, entry0->edge_entry_index == NONE);
	match_assert(THIS_FILE, 973, entry1->edge_entry_index == NONE);

	collision_edge_index = collision_geom->used_edge_count++;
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
	long collision_edge_index;

	match_assert(THIS_FILE, 1005, entry->edge_entry_index == NONE);

	collision_edge_index = collision_geom->used_edge_count++;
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
	long connected_triangle_index;
	long collision_edge_index;
	bool collision_edge_side;
	long edge_vertex0_index;
	long edge_vertex1_index;
	long index;

	match_assert(THIS_FILE, 1039, triangle_designators->triangle_designators.count == 1);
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
	match_assert(THIS_FILE, 1055, triangle_entry != NULL);

	collision_edge_index = triangle_entry->expected_collision_edge_index;
	if (triangle_entry->connected_triangle_reversed)
	{
		edge_vertex0_index = vertex1_index;
		edge_vertex1_index = vertex0_index;
		collision_edge_side = true;
	}
	else
	{
		edge_vertex0_index = vertex0_index;
		edge_vertex1_index = vertex1_index;
		collision_edge_side = false;
	}

	collision_geom->add_surface_to_edge(collision_edge_index, collision_edge_side, surface_index, edge_vertex0_index, edge_vertex1_index);

	return collision_edge_index;
}
