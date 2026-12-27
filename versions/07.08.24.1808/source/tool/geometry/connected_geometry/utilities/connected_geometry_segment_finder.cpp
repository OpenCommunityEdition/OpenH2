/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/connected_geometry/utilities/connected_geometry_segment_finder.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\connected_geometry\\utilities\\connected_geometry_segment_finder.cpp"

/* ---------- code */

connected_segment_finder::connected_segment_finder()
{
	geometry = NULL;
	segment_count = 0;
}

connected_segment_finder::~connected_segment_finder()
{
}

void connected_segment_finder::setup(connected_geometry const *geometry)
{
	match_assert(THIS_FILE, 31, geometry && !this->geometry);

	this->geometry = geometry;
}

void connected_segment_finder::find_connected_segments(unsigned long find_flags, long section_index, long material_index, long material_type, unsigned long material_flags, char const *description, connected_segment_proc segment_proc, void const *data)
{
	bool success = true;

	match_assert(THIS_FILE, 52, geometry);

	triangle_segment_indices.clear();
	triangle_segment_indices.resize_fill(geometry->triangles.count, NONE);
	segment_count = 0;

	match_assert(THIS_FILE, 60, VALID_BITS(find_flags, NUMBER_OF_CONNECTED_SEGMENT_FINDER_FLAGS));
	match_assert(THIS_FILE, 61, section_index==NONE || geometry->sections.is_valid_index(section_index));
	match_assert(THIS_FILE, 62, material_index==NONE || geometry->materials.is_valid_index(material_index));
	match_assert(THIS_FILE, 63, material_type==NONE || (material_type>=0 && material_type<NUMBER_OF_CONNECTED_MATERIAL_TYPES));
	match_assert(THIS_FILE, 64, VALID_BITS(material_flags, NUMBER_OF_CONNECTED_MATERIAL_FLAGS));

	match_assert(THIS_FILE, 67, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_edges_bit));

	if (TEST_FLAG(find_flags, _connected_segment_finder_separate_planes_bit) || TEST_FLAG(find_flags, _connected_segment_finder_separate_plane_sides_bit))
	{
		match_assert(THIS_FILE, 72, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_planes_bit));
	}

	if (TEST_FLAG(find_flags, _connected_segment_finder_convex_bit))
	{
		SET_FLAG(find_flags, _connected_segment_finder_build_edge_loop_bit, true);
	}

	if (TEST_FLAG(find_flags, _connected_segment_finder_build_edge_loop_bit))
	{
		match_assert(THIS_FILE, 84, TEST_BIT(find_flags, _connected_segment_finder_separate_at_meeting_edge_bit));
	}

	this->find_flags = find_flags;
	this->section_index = section_index;
	this->material_index = material_index;
	this->material_type = material_type;
	this->material_flags = material_flags;

	if (material_type != NONE)
	{
		bool found = false;

		match_assert(THIS_FILE, 100, material_type>=0 && material_type<NUMBER_OF_CONNECTED_MATERIAL_TYPES);

		for (long i = 0; i < geometry->materials.count; i++)
		{
			connected_material const *material = geometry->materials.get_element(i);

			if (material->type == material_type)
			{
				found = true;
				break;
			}
		}

		if (!found)
		{
			success = false;
		}
	}

	if (success)
	{
		array_template<long> segment_triangle_indices_array;
		array_template<long> segment_edge_indices_array;
		array_template<long> *segment_triangle_indices = TEST_FLAG(find_flags, _connected_segment_finder_build_triangle_list_bit) ? &segment_triangle_indices_array : NULL;
		array_template<long> *segment_edge_indices = TEST_FLAG(find_flags, _connected_segment_finder_build_edge_loop_bit) ? &segment_edge_indices_array : NULL;
		long triangle_index;

		if (description)
		{
			wchar_t description_buffer[256];

			csnzprintf(description_buffer, NUMBEROF(description_buffer), c_string_resource(5128).c_str(), c_string_converter(description).get_wide());
			progress_new(description_buffer);
		}

		for (triangle_index = 0; triangle_index < geometry->triangles.count; triangle_index++)
		{
			if (description)
			{
				progress_update(triangle_index, geometry->triangles.count);
			}

			if (triangle_segment_indices.element(triangle_index) == NONE && triangle_is_in_segment(triangle_index))
			{
				connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
				long segment_material_index = material_index;
				long segment_plane_designator = NONE;
				long segment_index;

				if (TEST_FLAG(find_flags, _connected_segment_finder_separate_materials_bit))
				{
					segment_material_index = triangle->material_index;
				}

				if (TEST_FLAG(find_flags, _connected_segment_finder_separate_planes_bit))
				{
					segment_plane_designator = triangle->plane_designator;
				}

				segment_index = segment_count++;

				if (segment_triangle_indices)
				{
					segment_triangle_indices->clear();
				}

				if (segment_edge_indices)
				{
					segment_edge_indices->copy_from(triangle->edge_designators, k_edges_per_triangle_count);
				}

				add_geometry_to_segment_recursive(segment_material_index, triangle_index, segment_index, segment_plane_designator, segment_triangle_indices, segment_edge_indices);

				if (segment_edge_indices)
				{
					if (!TEST_FLAG(find_flags, _connected_segment_finder_convex_bit))
					{
						match_vassert(THIS_FILE, 182, false, "edge loop finding is only supported with convex segments for now");
					}
				}

				if (segment_proc)
				{
					segment_proc(segment_index, segment_triangle_indices, segment_edge_indices, data);
				}
			}
		}

		if (description)
		{
			progress_done();
		}
	}
}

bool connected_segment_finder::triangle_is_in_segment(long triangle_index) const
{
	connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
	connected_material const *material = geometry->materials.get_element(triangle->material_index);
	bool result = true;

	if (result && section_index != NONE && triangle->section_index != section_index)
	{
		result = false;
	}

	if (result && material_index != NONE && triangle->material_index != material_index)
	{
		result = false;
	}

	if (result && material_type != NONE && material->type != material_type)
	{
		result = false;
	}

	if (result && (material->flags & material_flags) != material_flags)
	{
		result = false;
	}

	return result;
}

long connected_segment_finder::add_geometry_to_segment_recursive(long segment_material_index, long triangle_index, long segment_index, long segment_plane_designator, array_template<long> *segment_triangle_indices, array_template<long> *segment_edge_indices)
{
	connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
	connected_material const *material = geometry->materials.get_element(triangle->material_index);
	long triangle_count = 1;
	long edge_num;

	triangle_segment_indices.element(triangle_index) = segment_index;

	if (segment_triangle_indices)
	{
		segment_triangle_indices->new_element() = triangle_index;
	}

	for (edge_num = 0; edge_num < k_edges_per_triangle_count; edge_num++)
	{
		long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(triangle->edge_designators[edge_num]);
		bool edge_reversed = TRIANGLE_EDGE_DESIGNATOR_REVERSED(triangle->edge_designators[edge_num]);
		connected_edge const *edge = geometry->edges.get_element(edge_index);
		array_template<unsigned long> adjacent_triangles_in_segment;
		array_template<unsigned long> adjacent_triangles_can_propagate;
		long total_adjacent_in_segment = 0;
		long total_adjacent_to_add = 0;
		long first_adjacent_triangle_index = NONE;
		long first_adjacent_triangle_side;
		bool first_adjacent_triangle_reversed;
		bool add_triangles = true;
		long i;

		adjacent_triangles_in_segment.resize(BIT_VECTOR_SIZE_IN_LONGS(edge->adjacent_triangle_designators.count));
		adjacent_triangles_can_propagate.resize(BIT_VECTOR_SIZE_IN_LONGS(edge->adjacent_triangle_designators.count));

		for (i = 0; i < edge->adjacent_triangle_designators.count; i++)
		{
			long adjacent_triangle_designator = edge->adjacent_triangle_designators.element(i);
			long adjacent_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(adjacent_triangle_designator);
			bool adjacent_triangle_reversed = EDGE_TRIANGLE_DESIGNATOR_REVERSED(adjacent_triangle_designator);

			if (adjacent_triangle_index != triangle_index)
			{
				bool adjacent_triangle_in_segment = triangle_is_in_segment(adjacent_triangle_index);

				if (adjacent_triangle_in_segment)
				{
					connected_triangle const *adjacent_triangle = geometry->triangles.get_element(adjacent_triangle_index);
					bool add_triangle = true;

					adjacent_triangles_in_segment.bit_vector_set_flag(i, true);
					total_adjacent_in_segment++;

					if (triangle_segment_indices.element(adjacent_triangle_index) != NONE)
					{
						add_triangle = false;
					}

					if (add_triangle && TEST_FLAG(find_flags, _connected_segment_finder_separate_materials_bit))
					{
						match_assert(THIS_FILE, 311, segment_material_index!=NONE);

						add_triangle = adjacent_triangle->material_index == segment_material_index;
					}

					if (add_triangle && TEST_FLAG(find_flags, _connected_segment_finder_separate_planes_bit))
					{
						match_assert(THIS_FILE, 323, segment_plane_designator!=NONE);

						if (TEST_FLAG(find_flags, _connected_segment_finder_separate_plane_sides_bit))
						{
							add_triangle = adjacent_triangle->plane_designator == segment_plane_designator;
						}
						else
						{
							add_triangle = TRIANGLE_PLANE_DESIGNATOR_INDEX(adjacent_triangle->plane_designator) == TRIANGLE_PLANE_DESIGNATOR_INDEX(segment_plane_designator);
						}
					}

					if (segment_edge_indices && adjacent_triangle_reversed == edge_reversed)
					{
						add_triangle = false;
					}

					if (add_triangle)
					{
						adjacent_triangles_can_propagate.bit_vector_set_flag(i, true);
						total_adjacent_to_add++;
						first_adjacent_triangle_index = adjacent_triangle_index;
						first_adjacent_triangle_reversed = adjacent_triangle_reversed;
						first_adjacent_triangle_side = EDGE_TRIANGLE_DESIGNATOR_EDGE(adjacent_triangle_designator);
					}
				}
			}
		}

		if (total_adjacent_to_add > 0)
		{
			long new_edge_designators[2];
			long bordering_edge_designators[2];
			long edge_loop_index = NONE;

			if (TEST_FLAG(find_flags, _connected_segment_finder_separate_at_meeting_edge_bit) && total_adjacent_in_segment > 1)
			{
				add_triangles = false;
			}

			if (add_triangles && TEST_FLAG(find_flags, _connected_segment_finder_build_edge_loop_bit))
			{
				connected_triangle const *adjacent_triangle = geometry->triangles.get_element(first_adjacent_triangle_index);

				match_assert(THIS_FILE, 391, segment_edge_indices);
				match_assert(THIS_FILE, 392, total_adjacent_in_segment==1);
				match_assert(THIS_FILE, 393, first_adjacent_triangle_reversed!=edge_reversed);
				match_assert(THIS_FILE, 394, triangle_segment_indices.element(first_adjacent_triangle_index)==NONE);

				for (edge_loop_index = 0; edge_loop_index < segment_edge_indices->count; edge_loop_index++)
				{
					if (segment_edge_indices->element(edge_loop_index) == triangle->edge_designators[edge_num])
					{
						break;
					}
				}

				match_assert(THIS_FILE, 405, segment_edge_indices->is_valid_index(edge_loop_index));

				match_assert(THIS_FILE, 408, segment_edge_indices->count>=3);
				bordering_edge_designators[0] = segment_edge_indices->element((edge_loop_index + segment_edge_indices->count - 1) % segment_edge_indices->count);
				bordering_edge_designators[1] = segment_edge_indices->element((edge_loop_index + 1) % segment_edge_indices->count);

				match_assert(THIS_FILE, 414, first_adjacent_triangle_side>=0 && first_adjacent_triangle_side<k_edges_per_triangle_count);
				match_assert(THIS_FILE, 415, TRIANGLE_EDGE_DESIGNATOR_INDEX(adjacent_triangle->edge_designators[first_adjacent_triangle_side])==edge_index);
				match_assert(THIS_FILE, 416, TRIANGLE_EDGE_DESIGNATOR_REVERSED(adjacent_triangle->edge_designators[first_adjacent_triangle_side])!=edge_reversed);
				new_edge_designators[0] = adjacent_triangle->edge_designators[(first_adjacent_triangle_side + 1) % k_edges_per_triangle_count];
				new_edge_designators[1] = adjacent_triangle->edge_designators[(first_adjacent_triangle_side + 2) % k_edges_per_triangle_count];
			}

			if (add_triangles && TEST_FLAG(find_flags, _connected_segment_finder_convex_bit))
			{
				match_assert(THIS_FILE, 424, segment_plane_designator!=NONE);
				match_assert(THIS_FILE, 425, TEST_BIT(find_flags, _connected_segment_finder_build_edge_loop_bit));

				if (edges_are_convex_at_point(segment_plane_designator, bordering_edge_designators[0], new_edge_designators[0]) &&
					edges_are_convex_at_point(segment_plane_designator, new_edge_designators[0], new_edge_designators[1]) &&
					edges_are_convex_at_point(segment_plane_designator, new_edge_designators[1], bordering_edge_designators[1]))
				{
				}
				else
				{
					add_triangles = false;
				}
			}

			if (add_triangles)
			{
				for (i = 0; i < edge->adjacent_triangle_designators.count; i++)
				{
					if (adjacent_triangles_can_propagate.bit_vector_test_flag(i))
					{
						long adjacent_triangle_designator = edge->adjacent_triangle_designators.element(i);
						long adjacent_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(adjacent_triangle_designator);
						connected_triangle const *adjacent_triangle = geometry->triangles.get_element(first_adjacent_triangle_index);

						if (segment_edge_indices)
						{
							long loop_edge_designators[4];
							long desired_point_indices[3];
							long new_vertex_index;

							match_assert(THIS_FILE, 455, adjacent_triangle_index==first_adjacent_triangle_index);

							segment_edge_indices->element(edge_loop_index) = new_edge_designators[0];
							segment_edge_indices->insert_element(edge_loop_index + 1) = new_edge_designators[1];

							desired_point_indices[0] = edge->point_indices[edge_reversed];
							desired_point_indices[2] = edge->point_indices[!edge_reversed];
							new_vertex_index = adjacent_triangle->vertex_indices[(first_adjacent_triangle_side + 2) % k_vertices_per_triangle_count];
							desired_point_indices[1] = geometry->vertices.get_element(new_vertex_index)->point_index;

							match_assert(THIS_FILE, 475, segment_edge_indices->count>=4);
							loop_edge_designators[0] = segment_edge_indices->element((edge_loop_index + segment_edge_indices->count - 1) % segment_edge_indices->count);
							loop_edge_designators[1] = segment_edge_indices->element(edge_loop_index % segment_edge_indices->count);
							loop_edge_designators[2] = segment_edge_indices->element((edge_loop_index + 1) % segment_edge_indices->count);
							loop_edge_designators[3] = segment_edge_indices->element((edge_loop_index + 2) % segment_edge_indices->count);
							match_assert(THIS_FILE, 480, loop_edge_designators[1]==new_edge_designators[0]);
							match_assert(THIS_FILE, 481, loop_edge_designators[2]==new_edge_designators[1]);

							for (long check_point_index = 0; check_point_index < 3; check_point_index++)
							{
								connected_edge const *prev_edge = geometry->edges.get_element(TRIANGLE_EDGE_DESIGNATOR_INDEX(loop_edge_designators[check_point_index]));
								connected_edge const *next_edge = geometry->edges.get_element(TRIANGLE_EDGE_DESIGNATOR_INDEX(loop_edge_designators[check_point_index + 1]));

								match_assert(THIS_FILE, 489, prev_edge->point_indices[!TRIANGLE_EDGE_DESIGNATOR_REVERSED(loop_edge_designators[check_point_index])] == desired_point_indices[check_point_index]);
								match_assert(THIS_FILE, 490, next_edge->point_indices[ TRIANGLE_EDGE_DESIGNATOR_REVERSED(loop_edge_designators[check_point_index + 1])] == desired_point_indices[check_point_index]);

								if (TEST_FLAG(find_flags, _connected_segment_finder_convex_bit))
								{
									match_assert(THIS_FILE, 495, edges_are_convex_at_point(triangle->plane_designator, loop_edge_designators[check_point_index], loop_edge_designators[check_point_index + 1]));
								}
							}
						}

						triangle_count += add_geometry_to_segment_recursive(triangle->material_index, adjacent_triangle_index, segment_index, segment_plane_designator, segment_triangle_indices, segment_edge_indices);
					}
				}
			}
		}
	}

	return triangle_count;
}

bool connected_segment_finder::edges_are_convex_at_point(long plane_designator, long edge0_designator, long edge1_designator) const
{
	long plane_index = TRIANGLE_PLANE_DESIGNATOR_INDEX(plane_designator);
	long edge0_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge0_designator);
	long edge1_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge1_designator);
	bool edge0_reversed = TRIANGLE_EDGE_DESIGNATOR_REVERSED(edge0_designator);
	bool edge1_reversed = TRIANGLE_EDGE_DESIGNATOR_REVERSED(edge1_designator);
	connected_edge const *edge0 = geometry->edges.get_element(edge0_index);
	connected_edge const *edge1 = geometry->edges.get_element(edge1_index);
	connected_plane const *plane = geometry->planes.get_element(plane_index);
	long point_indices[3];
	real_vector3d edge_vectors[2];
	real_vector3d polygon_normal;
	real dot_product;

	point_indices[0] = edge0->point_indices[edge0_reversed];
	point_indices[1] = edge0->point_indices[!edge0_reversed];
	point_indices[2] = edge1->point_indices[!edge1_reversed];
	match_assert(THIS_FILE, 541, edge1->point_indices[edge1_reversed]==point_indices[1]);

	vector_from_points3d(&geometry->points.get_element(point_indices[0])->position, &geometry->points.get_element(point_indices[1])->position, &edge_vectors[0]);
	vector_from_points3d(&geometry->points.get_element(point_indices[1])->position, &geometry->points.get_element(point_indices[2])->position, &edge_vectors[1]);
	cross_product3d(&edge_vectors[0], &edge_vectors[1], &polygon_normal);
	dot_product = dot_product3d(&polygon_normal, &plane->plane.n);

	if (TRIANGLE_PLANE_DESIGNATOR_REVERSED(plane_designator))
	{
		dot_product = -dot_product;
	}

	return dot_product > 0.0f;
}
