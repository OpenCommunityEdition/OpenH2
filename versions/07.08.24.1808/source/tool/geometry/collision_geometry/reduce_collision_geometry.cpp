/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\collision_geometry\\reduce_collision_geometry.cpp"

#define MINIMUM_COLLISION_EDGE_LENGTH 0.001f
#define MINIMUM_CONVEX_ANGLE_SINE 0.0871557444f /* 5 degrees */

/* ---------- prototypes */

static bool compare_edge_references(edge_reference const *a, edge_reference const *b, void const *compare_data);

/* ---------- code */

bool collision_geometry::reduce_collision_geometry()
{
	bool success = true;

	match_assert(THIS_FILE, 39, !TEST_BIT(status_flags, _collision_geometry_status_reduced_collision_geometry_bit));

	if (TEST_FLAG(parameter_flags, _collision_geometry_verbose_bit))
	{
		wprintf(c_string_resource(3463).c_str());
	}

	if (edges.count > 0 && surfaces.count > 0)
	{
		array_template<edge_reference> edge_references;
		long reference_index;

		vertex_remap_table.resize(vertices.count);
		edge_remap_table.resize(edges.count);
		surface_remap_table.resize(surfaces.count);
		edge_references.resize(edges.count);
		build_edge_references(&edge_references);

		progress_new(c_string_resource(5073).c_str());
		for (reference_index = 0; reference_index < edge_references.count; reference_index++)
		{
			edge_reference const *reference = edge_references.get_element(reference_index);
			large_collision_edge const *edge = edges.get_element(reference->edge_index);
			long merge_surface_index = MIN(edge->surface_indices[0], edge->surface_indices[1]);
			long extra_surface_index = MAX(edge->surface_indices[0], edge->surface_indices[1]);

			progress_update(reference_index, edge_references.count);

			if (merge_surface_index != NONE && extra_surface_index != NONE)
			{
				try_and_merge_surfaces(reference->edge_index, merge_surface_index, extra_surface_index);
			}
		}
		progress_done();

		/* the shortest edges are the last ones */
		progress_new(c_string_resource(5074).c_str());
		for (reference_index = edges.count - 1; reference_index >= 0; reference_index--)
		{
			edge_reference const *reference = edge_references.get_element(reference_index);

			progress_update(edges.count - reference_index, edges.count);

			if (reference->length_squared >= MINIMUM_COLLISION_EDGE_LENGTH * MINIMUM_COLLISION_EDGE_LENGTH)
			{
				break;
			}
			else if (edge_remap_table.element(reference->edge_index) == NONE)
			{
				/* the edge is gone already */
			}
			else
			{
				collapse_edge(reference->edge_index);
			}
		}
		progress_done();

		remap_elements();
		fix_element_indices();

		vertex_remap_table.clear();
		edge_remap_table.clear();
		surface_remap_table.clear();

		assert_geometry_valid();
		success = success && check_geometry();

		if (TEST_FLAG(parameter_flags, _collision_geometry_verbose_bit))
		{
			wprintf(c_string_resource(3464).c_str(), vertices.count, edges.count, surfaces.count);
		}
	}

	SET_FLAG(status_flags, _collision_geometry_status_reduced_collision_geometry_bit, true);

	return success;
}

void collision_geometry::build_edge_references(array_template<edge_reference> *edge_references) const
{
	progress_new(c_string_resource(5075).c_str());
	for (long edge_index = 0; edge_index < edges.count; edge_index++)
	{
		edge_reference *reference = edge_references->get_element(edge_index);
		large_collision_edge const *edge = edges.get_element(edge_index);
		large_collision_vertex const *vertex0 = vertices.get_element(edge->vertex_indices[0]);
		large_collision_vertex const *vertex1 = vertices.get_element(edge->vertex_indices[1]);

		progress_update(edge_index, edges.count);

		reference->edge_index = edge_index;
		reference->length_squared = distance_squared3d(&vertex0->point, &vertex1->point);
	}
	edge_references->sort(compare_edge_references, NULL);
	progress_done();
}

static bool compare_edge_references(edge_reference const *a, edge_reference const *b, void const *compare_data)
{
	return b->length_squared > a->length_squared;
}

long collision_geometry::count_edges(long surface_index) const
{
	long edge_count = 0;
	long first_edge_index = surfaces.get_element(surface_index)->first_edge_index;
	long edge_index = first_edge_index;

	do
	{
		large_collision_edge const *edge = edges.get_element(edge_index);
		bool edge_reversed = edge->surface_indices[1] == surface_index;

		edge_count++;
		edge_index = edge->edge_indices[edge_reversed];
	}
	while (edge_index != first_edge_index);

	return edge_count;
}

bool collision_geometry::surfaces_can_be_merged(long surface0_index, long surface1_index) const
{
	bool can_be_merged = true;
	long edge_count0 = count_edges(surface0_index);
	long edge_count1 = count_edges(surface1_index);

	/* the edge between the surfaces goes away on both of them */
	if (edge_count0 + edge_count1 - 2 > MAXIMUM_EDGES_PER_COLLISION_SURFACE)
	{
		can_be_merged = false;
	}

	long cluster0_index = surface_get_cluster_index(surface0_index);
	long cluster1_index = surface_get_cluster_index(surface1_index);

	if (cluster0_index != cluster1_index)
	{
		can_be_merged = false;
	}

	return can_be_merged;
}

long collision_geometry::surface_get_cluster_index(long surface_index) const
{
	long surface_cluster_index = NONE;
	connected_triangle_designators const *surface_designators = surface_to_connected_triangle_designators.get_element(surface_index);

	for (long designator_index = 0; designator_index < surface_designators->triangle_designators.count; designator_index++)
	{
		long connected_triangle_index = LARGE_BSP3D_DESIGNATOR_INDEX(surface_designators->triangle_designators.element(designator_index));
		long triangle_cluster_index = geometry->triangles.get_element(connected_triangle_index)->section_index;

		if (surface_cluster_index == NONE)
		{
			surface_cluster_index = triangle_cluster_index;
			break;
		}
		else
		{
			match_assert(THIS_FILE, 240, surface_cluster_index==triangle_cluster_index);
		}
	}

	return surface_cluster_index;
}

bool collision_geometry::edge_removal_test_convex(long edge_index, long edge_side, short projection, bool projection_sign) const
{
	bool convex = true;
	large_collision_edge const *edge = edges.get_element(edge_index);
	large_collision_edge const *next_edge = edges.get_element(edge->edge_indices[edge_side]);
	bool next_edge_side = next_edge->surface_indices[1] == edge->surface_indices[edge_side];
	large_collision_edge const *previous_edge;
	bool previous_edge_side;
	long previous_edge_index = edge->edge_indices[!edge_side];

	/* find the edge before this one on the other surface */
	do
	{
		previous_edge = edges.get_element(previous_edge_index);
		previous_edge_side = previous_edge->surface_indices[1] == edge->surface_indices[!edge_side];
		previous_edge_index = previous_edge->edge_indices[previous_edge_side];
	}
	while (previous_edge_index != edge_index);

	real const minimum_angle_sine = MINIMUM_CONVEX_ANGLE_SINE;
	real_point2d p0;
	real_point2d p1;
	real_point2d p2;
	real_vector2d v0;
	real_vector2d v1;

	project_point3d(&vertices.get_element(previous_edge->vertex_indices[previous_edge_side])->point, projection, projection_sign, &p0);
	project_point3d(&vertices.get_element(next_edge->vertex_indices[next_edge_side])->point, projection, projection_sign, &p1);
	project_point3d(&vertices.get_element(next_edge->vertex_indices[!next_edge_side])->point, projection, projection_sign, &p2);

	vector_from_points2d(&p0, &p1, &v0);
	vector_from_points2d(&p1, &p2, &v1);

	if (cross_product2d(&v0, &v1) <= (real)(magnitude2d(&v0) * minimum_angle_sine * magnitude2d(&v1)))
	{
		convex = false;
	}

	return convex;
}

bool collision_geometry::try_and_merge_surfaces(long edge_index, long merge_surface_index, long extra_surface_index)
{
	bool success = false;
	large_collision_surface *merge_surface = surfaces.get_element(merge_surface_index);
	large_collision_surface *extra_surface = surfaces.get_element(extra_surface_index);

	if (merge_surface->material_index == extra_surface->material_index)
	{
		connected_material const *material = geometry->materials.get_element(merge_surface->material_index);

		if (merge_surface->plane_designator == extra_surface->plane_designator && surfaces_can_be_merged(merge_surface_index, extra_surface_index))
		{
			real_plane3d const *plane = planes.get_element(LARGE_BSP3D_DESIGNATOR_INDEX(merge_surface->plane_designator));
			short projection = projection_from_vector3d(&plane->n);
			bool projection_sign = projection_sign_from_vector3d(&plane->n, projection) != LARGE_BSP3D_DESIGNATOR_FLAG(merge_surface->plane_designator);

			if (edge_removal_test_convex(edge_index, 0, projection, projection_sign) && edge_removal_test_convex(edge_index, 1, projection, projection_sign))
			{
				large_collision_edge *edge = edges.get_element(edge_index);

				for (long side = 0; side < 2; side++)
				{
					large_collision_edge *current_edge;
					bool current_edge_side;
					long current_edge_index = edge->edge_indices[!side];

					do
					{
						current_edge = edges.get_element(current_edge_index);
						current_edge_side = current_edge->surface_indices[1] == edge->surface_indices[!side];
						current_edge->surface_indices[current_edge_side] = merge_surface_index;
						current_edge_index = current_edge->edge_indices[current_edge_side];
					}
					while (current_edge_index != edge_index);

					current_edge->edge_indices[current_edge_side] = edge->edge_indices[side];
				}

				large_collision_vertex *vertex0 = vertices.get_element(edge->vertex_indices[0]);
				large_collision_vertex *vertex1 = vertices.get_element(edge->vertex_indices[1]);
				if (vertex0->first_edge_index == edge_index)
				{
					vertex0->first_edge_index = edge->edge_indices[1];
				}
				if (vertex1->first_edge_index == edge_index)
				{
					vertex1->first_edge_index = edge->edge_indices[0];
				}
				if (merge_surface->first_edge_index == edge_index)
				{
					merge_surface->first_edge_index = MIN(edge->edge_indices[0], edge->edge_indices[1]);
				}

				connected_triangle_designators *merge_surface_designators = surface_to_connected_triangle_designators.get_element(merge_surface_index);
				connected_triangle_designators *extra_surface_designators = surface_to_connected_triangle_designators.get_element(extra_surface_index);
				match_assert(THIS_FILE, 369, merge_surface_designators->triangle_designators.count > 0);
				match_assert(THIS_FILE, 370, extra_surface_designators->triangle_designators.count > 0);
				merge_surface_designators->triangle_designators.append(&extra_surface_designators->triangle_designators);
				extra_surface_designators->triangle_designators.clear();

				extra_surface->plane_designator = NONE;
				extra_surface->first_edge_index = NONE;
				extra_surface->flags = 0;
				extra_surface->breakable_surface_index = 0;
				extra_surface->material_index = NONE;
				surface_remap_table.element(extra_surface_index) = NONE;

				edge->vertex_indices[0] = NONE;
				edge->vertex_indices[1] = NONE;
				edge->edge_indices[0] = NONE;
				edge->edge_indices[1] = NONE;
				edge->surface_indices[0] = NONE;
				edge->surface_indices[1] = NONE;
				edge_remap_table.element(edge_index) = NONE;

				success = true;
			}
		}
	}

	return success;
}

/* Edge 1 follows edge 0 on a surface that has only these two edges left: remove the surface and edge 1. */
void collision_geometry::weld_edges(long edge0_index, long edge1_index, long remove_surface_index)
{
	long other_edge_index;
	large_collision_edge *edge0 = edges.get_element(edge0_index);
	large_collision_edge *edge1 = edges.get_element(edge1_index);
	large_collision_edge const *other_edge;
	bool edge0_side = edge0->surface_indices[1] == remove_surface_index;
	bool edge1_side = edge1->surface_indices[1] == remove_surface_index;
	bool other_edge_side;

	match_assert(THIS_FILE, 461, edge_remap_table.element(edge0_index) != NONE);
	match_assert(THIS_FILE, 462, edge_remap_table.element(edge1_index) != NONE);
	match_assert(THIS_FILE, 463, surface_remap_table.element(remove_surface_index) != NONE);

	match_assert(THIS_FILE, 465, edge0->surface_indices[edge0_side] == remove_surface_index);
	match_assert(THIS_FILE, 466, edge1->surface_indices[edge1_side] == remove_surface_index);
	match_assert(THIS_FILE, 467, edge0->edge_indices[edge0_side] == edge1_index);

	other_edge_index = edge1->edge_indices[edge1_side];
	other_edge = edges.get_element(other_edge_index);
	other_edge_side = other_edge->surface_indices[1] == remove_surface_index;
	match_assert(THIS_FILE, 473, other_edge->surface_indices[other_edge_side] == remove_surface_index);
	match_assert(THIS_FILE, 474, other_edge->edge_indices[other_edge_side] == edge0_index);

	/* edge 0 takes the place of edge 1 on the surface behind it */
	long surface1_index = edge1->surface_indices[!edge1_side];

	if (surface1_index != NONE)
	{
		long current_edge_index = edge1->edge_indices[!edge1_side];
		large_collision_edge *current_edge;
		bool current_edge_side;
		long edge_count = 0;

		while (true)
		{
			current_edge = edges.get_element(current_edge_index);
			current_edge_side = current_edge->surface_indices[1] == surface1_index;
			match_assert(THIS_FILE, 489, current_edge->surface_indices[current_edge_side] == surface1_index);

			if (current_edge->edge_indices[current_edge_side] == edge1_index)
			{
				break;
			}
			else
			{
				current_edge_index = current_edge->edge_indices[current_edge_side];
				match_vassert(THIS_FILE, 501, edge_count < edges.count, "infinite edge loop");
			}
		}

		large_collision_surface *surface1 = surfaces.get_element(surface1_index);
		current_edge->edge_indices[current_edge_side] = edge0_index;
		if (surface1->first_edge_index == edge1_index)
		{
			surface1->first_edge_index = edge0_index;
		}
	}
	edge0->surface_indices[edge0_side] = surface1_index;
	edge0->edge_indices[edge0_side] = edge1->edge_indices[!edge1_side];

	{
		large_collision_vertex *vertex = vertices.get_element(edge1->vertex_indices[edge1_side]);

		match_assert(THIS_FILE, 527, edge0->vertex_indices[!edge0_side] == edge1->vertex_indices[edge1_side]);
		if (vertex->first_edge_index == edge1_index)
		{
			vertex->first_edge_index = edge0_index;
		}
	}

	{
		large_collision_vertex *vertex = vertices.get_element(edge1->vertex_indices[!edge1_side]);

		if (vertex->first_edge_index == edge1_index)
		{
			long adjacent_edge_index = edge1->edge_indices[edge1_side];
			large_collision_edge const *adjacent_edge = edges.get_element(adjacent_edge_index);

			match_assert(THIS_FILE, 543, edge_remap_table.element(adjacent_edge_index) != NONE);
			match_assert(THIS_FILE, 545, (adjacent_edge->vertex_indices[0] == edge1->vertex_indices[!edge1_side]) || (adjacent_edge->vertex_indices[1] == edge1->vertex_indices[!edge1_side]));
			vertex->first_edge_index = adjacent_edge_index;
		}
	}

	edge1->edge_indices[0] = NONE;
	edge1->edge_indices[1] = NONE;
	edge1->surface_indices[0] = NONE;
	edge1->surface_indices[1] = NONE;
	edge1->vertex_indices[0] = NONE;
	edge1->vertex_indices[1] = NONE;
	edge_remap_table.element(edge1_index) = NONE;

	surface_to_connected_triangle_designators.element(remove_surface_index).triangle_designators.clear();

	{
		large_collision_surface *surface = surfaces.get_element(remove_surface_index);

		surface->plane_designator = NONE;
		surface->first_edge_index = NONE;
		surface->flags = 0;
		surface->breakable_surface_index = 0;
		surface->material_index = NONE;
	}
	surface_remap_table.element(remove_surface_index) = NONE;
}

/* Moves the second vertex of an edge onto the first one. */
void collision_geometry::collapse_edge(long collapse_edge_index)
{
	long edge_index;
	long vertex0_index;
	long vertex1_index;
	large_collision_edge const *collapse_edge = edges.get_element(collapse_edge_index);

	vertex0_index = collapse_edge->vertex_indices[0];
	vertex1_index = collapse_edge->vertex_indices[1];

	/* several edges can connect the two vertices */
	for (edge_index = 0; edge_index < edges.count; edge_index++)
	{
		large_collision_edge *edge = edges.get_element(edge_index);
		bool edge_side = edge->vertex_indices[1] == vertex0_index;

		if (edge_remap_table.element(edge_index) != NONE && edge->vertex_indices[edge_side] == vertex0_index && edge->vertex_indices[!edge_side] == vertex1_index)
		{
			for (long side = 0; side < 2; side++)
			{
				long surface_index = edge->surface_indices[side];

				if (surface_index != NONE)
				{
					large_collision_surface *surface = surfaces.get_element(surface_index);
					long next_edge_index = edge->edge_indices[side];
					long previous_edge_index = next_edge_index;
					long remaining_edge_count = 1;

					match_assert(THIS_FILE, 625, next_edge_index != edge_index);
					while (true)
					{
						large_collision_edge const *current_edge = edges.get_element(previous_edge_index);
						bool edge_surface_side = current_edge->surface_indices[1] == surface_index;

						match_assert(THIS_FILE, 633, current_edge->surface_indices[edge_surface_side] == surface_index);

						if (current_edge->edge_indices[edge_surface_side] == edge_index)
						{
							break;
						}
						else
						{
							previous_edge_index = current_edge->edge_indices[edge_surface_side];
							remaining_edge_count++;
							match_vassert(THIS_FILE, 646, remaining_edge_count < edges.count, "infinite edge loop");
						}
					}

					if (remaining_edge_count < 3)
					{
						match_assert(THIS_FILE, 653, remaining_edge_count == 2);
						match_assert(THIS_FILE, 654, next_edge_index != previous_edge_index);
						weld_edges(next_edge_index, previous_edge_index, surface_index);
					}
					else
					{
						large_collision_edge *previous_edge = edges.get_element(previous_edge_index);
						bool previous_edge_side = previous_edge->surface_indices[1] == surface_index;

						match_assert(THIS_FILE, 665, previous_edge->surface_indices[previous_edge_side] == surface_index);
						match_assert(THIS_FILE, 666, previous_edge->edge_indices[previous_edge_side] == edge_index);
						previous_edge->edge_indices[previous_edge_side] = next_edge_index;
						if (surface->first_edge_index == edge_index)
						{
							surface->first_edge_index = previous_edge_index;
						}
					}
				}
			}

			large_collision_vertex *vertex0 = vertices.get_element(vertex0_index);
			long adjacent_edge_index = edge->edge_indices[1];
			if (vertex0->first_edge_index == edge_index)
			{
				large_collision_edge const *adjacent_edge = edges.get_element(adjacent_edge_index);

				match_assert(THIS_FILE, 686, (adjacent_edge->vertex_indices[0] == vertex0_index) || (adjacent_edge->vertex_indices[1] == vertex0_index));
				vertex0->first_edge_index = adjacent_edge_index;
			}

			edge->edge_indices[0] = NONE;
			edge->edge_indices[1] = NONE;
			edge->surface_indices[0] = NONE;
			edge->surface_indices[1] = NONE;
			edge->vertex_indices[0] = NONE;
			edge->vertex_indices[1] = NONE;
			edge_remap_table.element(edge_index) = NONE;
		}
	}

	for (edge_index = 0; edge_index < edges.count; edge_index++)
	{
		if (edge_remap_table.element(edge_index) != NONE)
		{
			large_collision_edge *edge = edges.get_element(edge_index);

			if (edge->vertex_indices[0] == vertex1_index)
			{
				match_assert(THIS_FILE, 717, edge->vertex_indices[1] != vertex0_index);
				edge->vertex_indices[0] = vertex0_index;
			}
			else if (edge->vertex_indices[1] == vertex1_index)
			{
				match_assert(THIS_FILE, 722, edge->vertex_indices[0] != vertex0_index);
				edge->vertex_indices[1] = vertex0_index;
			}
		}
	}

	large_collision_vertex *vertex1 = vertices.get_element(vertex1_index);

	vertex1->first_edge_index = NONE;
	vertex_remap_table.element(vertex1_index) = NONE;
}

/* Closes the gaps of the removed elements. An element of a remap table that is not NONE becomes the new index. */
void collision_geometry::remap_elements()
{
	long new_vertex_count = 0;

	for (long vertex_index = 0; vertex_index < vertices.count; vertex_index++)
	{
		if (vertex_remap_table.element(vertex_index) != NONE)
		{
			long new_vertex_index = new_vertex_count++;

			match_assert(THIS_FILE, 754, new_vertex_index <= vertex_index);
			vertex_remap_table.element(vertex_index) = new_vertex_index;
			vertices.element(new_vertex_index) = vertices.element(vertex_index);
		}
	}
	vertices.resize(new_vertex_count);

	long new_edge_count = 0;

	for (long edge_index = 0; edge_index < edges.count; edge_index++)
	{
		if (edge_remap_table.element(edge_index) != NONE)
		{
			long new_edge_index = new_edge_count++;

			match_assert(THIS_FILE, 775, new_edge_index <= edge_index);
			edge_remap_table.element(edge_index) = new_edge_index;
			edges.element(new_edge_index) = edges.element(edge_index);
		}
	}
	edges.resize(new_edge_count);

	long new_surface_count = 0;
	long surface_index;

	for (surface_index = 0; surface_index < surfaces.count; surface_index++)
	{
		if (surface_remap_table.element(surface_index) != NONE)
		{
			long new_surface_index = new_surface_count++;

			match_assert(THIS_FILE, 796, new_surface_index <= surface_index);
			surface_remap_table.element(surface_index) = new_surface_index;
			surfaces.element(new_surface_index) = surfaces.element(surface_index);

			connected_triangle_designators *new_designators = surface_to_connected_triangle_designators.get_element(new_surface_index);
			connected_triangle_designators *designators = surface_to_connected_triangle_designators.get_element(surface_index);

			new_designators->triangle_designators.swap(&designators->triangle_designators);
		}
	}
	for (surface_index = new_surface_count; surface_index < surfaces.count; surface_index++)
	{
		match_assert(THIS_FILE, 815, surface_to_connected_triangle_designators.element(surface_index).triangle_designators.count == 0);
	}
	surfaces.resize(new_surface_count);
	surface_to_connected_triangle_designators.resize(new_surface_count);
}

void collision_geometry::fix_element_indices()
{
	for (long vertex_index = 0; vertex_index < vertices.count; vertex_index++)
	{
		large_collision_vertex *vertex = vertices.get_element(vertex_index);

		match_assert(THIS_FILE, 836, vertex->first_edge_index==NONE || edge_remap_table.is_valid_index(vertex->first_edge_index));
		if (vertex->first_edge_index != NONE)
		{
			long first_edge_index = edge_remap_table.element(vertex->first_edge_index);

			match_assert(THIS_FILE, 843, edges.is_valid_index(first_edge_index));
			vertex->first_edge_index = first_edge_index;
		}
	}

	for (long edge_index = 0; edge_index < edges.count; edge_index++)
	{
		large_collision_edge *edge = edges.get_element(edge_index);

		match_assert(THIS_FILE, 857, vertex_remap_table.is_valid_index(edge->vertex_indices[0]));
		long vertex0_index = vertex_remap_table.element(edge->vertex_indices[0]);
		match_assert(THIS_FILE, 861, vertices.is_valid_index(vertex0_index));
		edge->vertex_indices[0] = vertex0_index;

		match_assert(THIS_FILE, 865, vertex_remap_table.is_valid_index(edge->vertex_indices[1]));
		long vertex1_index = vertex_remap_table.element(edge->vertex_indices[1]);
		match_assert(THIS_FILE, 869, vertices.is_valid_index(vertex1_index));
		edge->vertex_indices[1] = vertex1_index;

		match_assert(THIS_FILE, 873, edge->edge_indices[0]==NONE || edge_remap_table.is_valid_index(edge->edge_indices[0]));
		if (edge->edge_indices[0] != NONE)
		{
			long edge0_index = edge_remap_table.element(edge->edge_indices[0]);

			match_assert(THIS_FILE, 878, edges.is_valid_index(edge0_index));
			edge->edge_indices[0] = edge0_index;
		}

		match_assert(THIS_FILE, 882, edge->edge_indices[1]==NONE || edge_remap_table.is_valid_index(edge->edge_indices[1]));
		if (edge->edge_indices[1] != NONE)
		{
			long edge1_index = edge_remap_table.element(edge->edge_indices[1]);

			match_assert(THIS_FILE, 887, edges.is_valid_index(edge1_index));
			edge->edge_indices[1] = edge1_index;
		}

		match_assert(THIS_FILE, 891, edge->surface_indices[0]==NONE || surface_remap_table.is_valid_index(edge->surface_indices[0]));
		if (edge->surface_indices[0] != NONE)
		{
			long surface0_index = surface_remap_table.element(edge->surface_indices[0]);

			match_assert(THIS_FILE, 896, surfaces.is_valid_index(surface0_index));
			edge->surface_indices[0] = surface0_index;
		}

		match_assert(THIS_FILE, 900, edge->surface_indices[1]==NONE || surface_remap_table.is_valid_index(edge->surface_indices[1]));
		if (edge->surface_indices[1] != NONE)
		{
			long surface1_index = surface_remap_table.element(edge->surface_indices[1]);

			match_assert(THIS_FILE, 905, surfaces.is_valid_index(surface1_index));
			edge->surface_indices[1] = surface1_index;
		}
	}

	for (long surface_index = 0; surface_index < surfaces.count; surface_index++)
	{
		large_collision_surface *surface = surfaces.get_element(surface_index);

		match_assert(THIS_FILE, 919, surface->first_edge_index==NONE || edge_remap_table.is_valid_index(surface->first_edge_index));
		if (surface->first_edge_index != NONE)
		{
			long first_edge_index = edge_remap_table.element(surface->first_edge_index);

			match_assert(THIS_FILE, 924, edges.is_valid_index(first_edge_index));
			surface->first_edge_index = first_edge_index;
		}
	}

	if (open_edge_surface_index != NONE)
	{
		open_edge_surface_index = surface_remap_table.element(open_edge_surface_index);
	}
}
