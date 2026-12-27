/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "memory/array.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/connected_geometry/process/connected_geometry_edge_builder.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\connected_geometry\\process\\connected_geometry_edge_builder.cpp"

/* ---------- structures */

/* edges that lie on the same line; the names of the two structures and of their members are ours */
struct connected_edge_line
{
	array_template<long> edge_indices;
	real_vector3d direction;
	real distance_from_centroid;
};

struct connected_edge_junction
{
	long point_index;
	real distance;
};

/* ---------- prototypes */

static bool sort_edge_junctions(connected_edge_junction const *a, connected_edge_junction const *b, void const *);
static long compare_edge_lines(connected_edge_line const *a, connected_edge_line const *b);
static bool sort_edge_lines(connected_edge_line const *a, connected_edge_line const *b, void const *);

/* ---------- globals */

static real const edge_line_tolerance = 0.01f;
static real const edge_line_tolerance_squared = edge_line_tolerance * edge_line_tolerance;

/* ---------- code */

connected_edge_builder::connected_edge_builder(connected_geometry *geometry, error_report_state *errors, bool check_edges)
{
	match_assert(THIS_FILE, 35, geometry);
	this->geometry = geometry;
	this->errors = errors;
	verbose = TEST_FLAG(geometry->parameter_flags, _connected_geometry_parameter_verbose_bit);
	this->check_edges = check_edges;
}

connected_edge_builder::~connected_edge_builder(void)
{
}

bool connected_edge_builder::build(void)
{
	array_template<bool> discarded_triangle_flags;
	array_template<bool> discarded_edge_flags;
	bool success = true;

	begin();

	/* Switched off: every triangle gets edges of its own, t-junctions are taken out, and equal edges are joined. Nothing of it is
	   left in the function, but it is why the object has rectangle3d_center, grow_fill and append of array_template<long> and
	   bit_vector_resize. It is inferred from the unoptimized tool of Halo 2 Vista (August 2007), whose lines are numbered
	   as here but for one. The names of discarded_triangle_flags, discarded_edge_flags, lines, edge_line_indices, temp_lines, world_centroid,
	   edge_vector_normalized, junctions, point_queue and point_queue_visited_points and those in the assertions are from there,
	   most others and the text about t-junctions are ours. */
	if (false)
	{
		progress_new(c_string_resource(0x13df).c_str());

		for (long triangle_index = 0; triangle_index < geometry->triangles.count; triangle_index++)
		{
			connected_triangle *triangle = geometry->triangles.get_element(triangle_index);

			for (long edge_num = 0; edge_num < k_edges_per_triangle_count; edge_num++)
			{
				long edge_index = geometry->edges.new_element_index();
				connected_edge *edge = geometry->edges.get_element(edge_index);

				for (long edge_endpoint = 0; edge_endpoint < k_vertices_per_line_count; edge_endpoint++)
				{
					long vertex_index = triangle->vertex_indices[(edge_num + edge_endpoint) % k_vertices_per_triangle_count];
					connected_vertex const *vertex = geometry->vertices.get_element(vertex_index);
					connected_point *point = geometry->points.get_element(vertex->point_index);

					edge->point_indices[edge_endpoint] = vertex->point_index;
					point->adjacent_edge_designators.new_element() = POINT_EDGE_DESIGNATOR(edge_index, edge_endpoint);
				}

				edge->section_index = triangle->section_index;
				edge->adjacent_triangle_designators.new_element() = EDGE_TRIANGLE_DESIGNATOR(triangle_index, edge_num, false);
				triangle->edge_designators[edge_num] = TRIANGLE_EDGE_DESIGNATOR(edge_index, false);
			}
		}

		if (check_edges)
		{
			array_template<connected_edge_line> lines;
			array_template<long> edge_line_indices;
			long removed_junction_count = 0;
			long triangle_index;

			{
				array_template<connected_edge_line> temp_lines;
				real_point3d world_centroid;

				rectangle3d_center(&geometry->world_bounds, &world_centroid);

				for (long edge_index = 0; edge_index < geometry->edges.count; edge_index++)
				{
					connected_edge const *edge = geometry->edges.get_element(edge_index);
					connected_point const *point0 = geometry->points.get_element(edge->point_indices[0]);
					connected_point const *point1 = geometry->points.get_element(edge->point_indices[1]);
					real_vector3d v;

					vector_from_points3d(&point0->position, &point1->position, &v);

					if (normalize3d(&v) > edge_line_tolerance)
					{
						long line_index = temp_lines.new_element_index();
						connected_edge_line *line = temp_lines.get_element(line_index);

						line->direction = v;
						vector_from_points3d(&point0->position, &world_centroid, &v);
						point_from_line3d((real_point3d *)&v, &line->direction, -dot_product3d(&v, &line->direction), (real_point3d *)&v);
						line->distance_from_centroid = magnitude3d(&v);
						line->edge_indices.new_element() = edge_index;
					}
				}

				temp_lines.sort(sort_edge_lines, NULL);

				connected_edge_line const *previous_line = NULL;

				for (long temp_line_index = 0; temp_line_index < temp_lines.count; temp_line_index++)
				{
					connected_edge_line const *temp_line = temp_lines.get_element(temp_line_index);

					/* the edges of a line that is equal to the one before are lost */
					if (!previous_line || compare_edge_lines(temp_line, previous_line) != 0)
					{
						connected_edge_line *line = lines.get_new_element();

						line->direction = temp_line->direction;
						line->distance_from_centroid = temp_line->distance_from_centroid;
						line->edge_indices.append(&temp_line->edge_indices);
						previous_line = line;
					}
				}

				temp_lines.clear();
				edge_line_indices.resize_fill(geometry->edges.count, NONE);

				for (long line_index = 0; line_index < lines.count; line_index++)
				{
					connected_edge_line const *line = lines.get_element(line_index);

					for (long line_edge_index = 0; line_edge_index < line->edge_indices.count; line_edge_index++)
					{
						long edge_index = line->edge_indices.element(line_edge_index);

						match_assert(THIS_FILE, 186, edge_line_indices.element(edge_index)==NONE);
						edge_line_indices.element(edge_index) = line_index;
					}
				}
			}

			for (triangle_index = 0; triangle_index < geometry->triangles.count; triangle_index++)
			{
				if (discarded_triangle_flags.count <= triangle_index || !discarded_triangle_flags.element(triangle_index))
				{
					connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);

					for (long edge_num = 0; edge_num < k_edges_per_triangle_count; edge_num++)
					{
						long edge_designator = triangle->edge_designators[edge_num];
						long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator);
						bool edge_reversed = TRIANGLE_EDGE_DESIGNATOR_REVERSED(edge_designator);
						connected_edge const *edge = geometry->edges.get_element(edge_index);
						long point0_index = edge->point_indices[edge_reversed ? 1 : 0];
						long point1_index = edge->point_indices[edge_reversed ? 0 : 1];
						connected_point const *point0 = geometry->points.get_element(point0_index);
						connected_point const *point1 = geometry->points.get_element(point1_index);
						real_vector3d edge_vector_normalized;
						real edge_length = 0.0f;

						match_assert(THIS_FILE, 214, edge->adjacent_triangle_designators.count==1 && !edge_reversed);
						match_assert(THIS_FILE, 215, discarded_edge_flags.count<=edge_index || !discarded_edge_flags.element(edge_index));

						vector_from_points3d(&point0->position, &point1->position, &edge_vector_normalized);
						edge_length = normalize3d(&edge_vector_normalized);

						if (edge_length >= edge_line_tolerance &&
							csmemcmp(point0->node_indices, point1->node_indices, sizeof(point0->node_indices)) == 0 &&
							csmemcmp(point0->node_weights, point1->node_weights, sizeof(point0->node_weights)) == 0)
						{
							array_template<connected_edge_junction> junctions;
							array_template<unsigned long> point_queue_visited_points;
							array_template<long> point_queue;
							long point_queue_index = 0;

							point_queue.new_element() = point0_index;
							point_queue.new_element() = point1_index;

							/* points between the ends of this edge: first those of the edges on the same line ... */
							if (edge_index < edge_line_indices.count)
							{
								long line_index = edge_line_indices.element(edge_index);
								connected_edge_line const *line = lines.get_element(line_index);

								for (long line_edge_index = 0; line_edge_index < line->edge_indices.count; line_edge_index++)
								{
									long line_edge = line->edge_indices.element(line_edge_index);
									connected_edge const *adjacent_edge = geometry->edges.get_element(line_edge);

									for (long edge_endpoint = 0; edge_endpoint < k_vertices_per_line_count; edge_endpoint++)
									{
										long point_index = adjacent_edge->point_indices[edge_endpoint];
										connected_point const *point = geometry->points.get_element(point_index);

										if (csmemcmp(point0->node_indices, point->node_indices, sizeof(point0->node_indices)) == 0 &&
											csmemcmp(point0->node_weights, point->node_weights, sizeof(point0->node_weights)) == 0)
										{
											real_vector3d v;
											real distance;

											vector_from_points3d(&point0->position, &point->position, &v);
											distance = dot_product3d(&v, &edge_vector_normalized);
											point_from_line3d((real_point3d *)&v, &edge_vector_normalized, -distance, (real_point3d *)&v);

											if (distance > edge_line_tolerance &&
												distance < edge_length - edge_line_tolerance &&
												magnitude_squared3d(&v) < edge_line_tolerance_squared)
											{
												if (point_queue_visited_points.count == 0)
												{
													point_queue_visited_points.bit_vector_resize(geometry->points.count);
													point_queue_visited_points.bit_vector_set_flag(point0_index, true);
													point_queue_visited_points.bit_vector_set_flag(point1_index, true);
												}

												if (!point_queue_visited_points.bit_vector_test_flag(point_index))
												{
													connected_edge_junction *junction = junctions.get_new_element();

													junction->point_index = point_index;
													junction->distance = distance;
													point_queue.new_element() = point_index;
													point_queue_visited_points.bit_vector_set_flag(point_index, true);
												}
											}
										}
									}
								}
							}

							/* ... then what is connected to the ends and to the points that were found */
							while (point_queue_index < point_queue.count)
							{
								long point_index = point_queue.element(point_queue_index++);
								connected_point const *point = geometry->points.get_element(point_index);

								for (long adjacent_edge_num = 0; adjacent_edge_num < point->adjacent_edge_designators.count; adjacent_edge_num++)
								{
									long adjacent_edge_designator = point->adjacent_edge_designators.element(adjacent_edge_num);
									long adjacent_edge_index = POINT_EDGE_DESIGNATOR_INDEX(adjacent_edge_designator);
									long adjacent_edge_endpoint = POINT_EDGE_DESIGNATOR_ENDPOINT(adjacent_edge_designator);
									connected_edge const *adjacent_edge = geometry->edges.get_element(adjacent_edge_index);
									long adjacent_point_index = adjacent_edge->point_indices[1 - adjacent_edge_endpoint];
									connected_point const *adjacent_point;

									match_assert(THIS_FILE, 310, adjacent_edge_endpoint<k_vertices_per_line_count);
									match_assert(THIS_FILE, 311, adjacent_edge->point_indices[adjacent_edge_endpoint]==point_index);

									adjacent_point = geometry->points.get_element(adjacent_point_index);

									if (csmemcmp(point0->node_indices, adjacent_point->node_indices, sizeof(point0->node_indices)) == 0 &&
										csmemcmp(point0->node_weights, adjacent_point->node_weights, sizeof(point0->node_weights)) == 0)
									{
										real_vector3d v;
										real distance;

										vector_from_points3d(&point0->position, &adjacent_point->position, &v);
										distance = dot_product3d(&v, &edge_vector_normalized);
										point_from_line3d((real_point3d *)&v, &edge_vector_normalized, -distance, (real_point3d *)&v);

										if (distance > edge_line_tolerance &&
											distance < edge_length - edge_line_tolerance &&
											magnitude_squared3d(&v) < edge_line_tolerance_squared)
										{
											if (point_queue_visited_points.count == 0)
											{
												point_queue_visited_points.bit_vector_resize(geometry->points.count);
												point_queue_visited_points.bit_vector_set_flag(point0_index, true);
												point_queue_visited_points.bit_vector_set_flag(point1_index, true);
											}

											if (!point_queue_visited_points.bit_vector_test_flag(adjacent_point_index))
											{
												connected_edge_junction *junction = junctions.get_new_element();

												junction->point_index = adjacent_point_index;
												junction->distance = distance;
												point_queue.new_element() = adjacent_point_index;
												point_queue_visited_points.bit_vector_set_flag(adjacent_point_index, true);
											}
										}
									}
								}
							}

							if (junctions.count > 0)
							{
								long old_triangle_index = triangle_index;
								long opposite_vertex_index = triangle->vertex_indices[(edge_num + 2) % k_vertices_per_triangle_count];
								connected_vertex const *opposite_vertex = geometry->vertices.get_element(opposite_vertex_index);
								long junction_index;

								/* only the junction in the middle of the edge, or all of them in their order */
								if (true)
								{
									real median_distance = edge_length;
									long median_junction_index = NONE;

									for (junction_index = 0; junction_index < junctions.count; junction_index++)
									{
										real distance = ABS(junctions.get_element(junction_index)->distance - edge_length / 2.0f);

										if (junction_index == 0 || median_distance > distance)
										{
											median_distance = distance;
											median_junction_index = junction_index;
										}
									}

									match_assert(THIS_FILE, 382, median_junction_index!=NONE);

									for (junction_index = junctions.count - 1; junction_index >= 0; junction_index--)
									{
										if (junction_index != median_junction_index)
										{
											junctions.delete_element(junction_index);
										}
									}

									match_assert(THIS_FILE, 392, junctions.count==1);
								}
								else
								{
									junctions.sort(sort_edge_junctions, NULL);
								}

								removed_junction_count += junctions.count;

								/* each junction divides the triangle into two */
								for (junction_index = 0; junction_index < junctions.count; junction_index++)
								{
									long vertex_num = edge_num;
									long vertex0_index = triangle->vertex_indices[vertex_num];
									long vertex1_index = triangle->vertex_indices[(vertex_num + 1) % k_vertices_per_triangle_count];
									long vertex2_index = triangle->vertex_indices[(vertex_num + 2) % k_vertices_per_triangle_count];
									long edge0_index = edge_index;
									long edge1_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(triangle->edge_designators[(edge_num + 1) % k_edges_per_triangle_count]);
									long edge2_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(triangle->edge_designators[(edge_num + 2) % k_edges_per_triangle_count]);
									connected_edge_junction const *junction = junctions.get_element(junction_index);
									connected_point *junction_point = geometry->points.get_element(junction->point_index);
									long new_triangle0_index = geometry->triangles.new_element_index();
									long new_triangle1_index = geometry->triangles.new_element_index();
									long new_edge0_index = geometry->edges.new_element_index();
									long new_edge1_index = geometry->edges.new_element_index();
									long new_edge2_index = geometry->edges.new_element_index();
									long new_edge3_index = geometry->edges.new_element_index();
									long new_vertex_index = geometry->vertices.new_element_index();
									connected_vertex *new_vertex;

									/* the arrays may have moved */
									triangle = geometry->triangles.get_element(triangle_index);
									edge = geometry->edges.get_element(edge_index);
									opposite_vertex = geometry->vertices.get_element(opposite_vertex_index);

									geometry->copy_triangle_data(geometry->triangles.get_element(new_triangle0_index), triangle);
									geometry->copy_triangle_data(geometry->triangles.get_element(new_triangle1_index), triangle);
									create_triangle(new_triangle0_index, new_vertex_index, vertex1_index, vertex2_index, new_edge0_index, edge1_index, new_edge2_index);
									create_triangle(new_triangle1_index, new_vertex_index, vertex2_index, vertex0_index, new_edge3_index, edge2_index, new_edge1_index);
									create_edge(new_edge0_index, junction->point_index, point1_index);
									create_edge(new_edge1_index, point0_index, junction->point_index);
									create_edge(new_edge2_index, opposite_vertex->point_index, junction->point_index);
									create_edge(new_edge3_index, junction->point_index, opposite_vertex->point_index);

									new_vertex = geometry->vertices.get_element(new_vertex_index);
									new_vertex->section_index = triangle->section_index;
									new_vertex->material_index = triangle->material_index;
									new_vertex->precise = false;
									geometry->interpolate_vertex(new_vertex_index, vertex0_index, vertex1_index, junction->distance / edge_length);
									new_vertex->point_index = junction->point_index;
									junction_point->associated_vertex_indices.new_element() = new_vertex_index;

									discard_triangle(triangle_index, &discarded_triangle_flags);
									discard_edge(edge_index, &discarded_edge_flags);

									triangle_index = new_triangle0_index;
									triangle = geometry->triangles.get_element(triangle_index);
									edge_num = 0;
									edge_designator = TRIANGLE_EDGE_DESIGNATOR(new_edge0_index, false);
									edge_index = new_edge0_index;
									edge = geometry->edges.get_element(new_edge0_index);
									point0_index = junction->point_index;
									point0 = geometry->points.get_element(point0_index);
								}

								triangle_index = old_triangle_index;
								break;
							}
						}
					}
				}
			}

			if (removed_junction_count > 0)
			{
				wprintf(c_string_resource(3513).c_str(), removed_junction_count);
			}
		}

		/* edges between the same two points become one */
		for (long point_index = 0; point_index < geometry->points.count; point_index++)
		{
			connected_point *point = geometry->points.get_element(point_index);

			for (long edge_num = 0; edge_num < point->adjacent_edge_designators.count; edge_num++)
			{
				long edge_designator = point->adjacent_edge_designators.element(edge_num);
				long edge_index = POINT_EDGE_DESIGNATOR_INDEX(edge_designator);

				if (discarded_edge_flags.count <= edge_index || !discarded_edge_flags.element(edge_index))
				{
					long edge_endpoint = POINT_EDGE_DESIGNATOR_ENDPOINT(edge_designator);
					connected_edge *edge = geometry->edges.get_element(edge_index);

					match_assert(THIS_FILE, 531, edge_endpoint<k_vertices_per_line_count);
					match_assert(THIS_FILE, 532, edge->point_indices[edge_endpoint]==point_index);

					for (long adjacent_edge_num = edge_num + 1; adjacent_edge_num < point->adjacent_edge_designators.count; adjacent_edge_num++)
					{
						long adjacent_edge_designator = point->adjacent_edge_designators.element(adjacent_edge_num);
						long adjacent_edge_index = POINT_EDGE_DESIGNATOR_INDEX(adjacent_edge_designator);

						if (discarded_edge_flags.count <= adjacent_edge_index || !discarded_edge_flags.element(adjacent_edge_index))
						{
							long adjacent_edge_endpoint = POINT_EDGE_DESIGNATOR_ENDPOINT(adjacent_edge_designator);
							connected_edge *adjacent_edge = geometry->edges.get_element(adjacent_edge_index);

							match_assert(THIS_FILE, 545, adjacent_edge_endpoint<k_vertices_per_line_count);
							match_assert(THIS_FILE, 546, adjacent_edge->point_indices[adjacent_edge_endpoint]==point_index);

							if (adjacent_edge->point_indices[1 - adjacent_edge_endpoint] == edge->point_indices[1 - edge_endpoint])
							{
								bool reversed = adjacent_edge_endpoint != edge_endpoint;

								if (edge->section_index != adjacent_edge->section_index)
								{
									edge->section_index = NONE;
								}

								for (long adjacent_triangle_num = 0; adjacent_triangle_num < adjacent_edge->adjacent_triangle_designators.count; adjacent_triangle_num++)
								{
									long adjacent_triangle_designator = adjacent_edge->adjacent_triangle_designators.element(adjacent_triangle_num);
									long adjacent_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(adjacent_triangle_designator);
									long adjacent_triangle_edge = EDGE_TRIANGLE_DESIGNATOR_EDGE(adjacent_triangle_designator);
									bool adjacent_triangle_reversed = EDGE_TRIANGLE_DESIGNATOR_REVERSED(adjacent_triangle_designator);
									connected_triangle *adjacent_triangle = geometry->triangles.get_element(adjacent_triangle_index);

									match_assert(THIS_FILE, 571, adjacent_triangle_edge<k_edges_per_triangle_count);

									edge->adjacent_triangle_designators.new_element() = EDGE_TRIANGLE_DESIGNATOR(adjacent_triangle_index, adjacent_triangle_edge, adjacent_triangle_reversed != reversed);
									adjacent_triangle->edge_designators[adjacent_triangle_edge] = TRIANGLE_EDGE_DESIGNATOR(edge_index, adjacent_triangle_reversed != reversed);
								}

								discard_edge(adjacent_edge_index, &discarded_edge_flags);
							}
						}
					}
				}
			}
		}

		long index;

		for (index = 0; index < discarded_triangle_flags.count; index++)
		{
			if (discarded_triangle_flags.element(index))
			{
				geometry->mark_triangle_as_discarded(index);
			}
		}

		for (index = 0; index < discarded_edge_flags.count; index++)
		{
			if (discarded_edge_flags.element(index))
			{
				geometry->mark_edge_as_discarded(index);
			}
		}

		progress_done();
	}
	else if (geometry->triangles.count > 0)
	{
		progress_new(c_string_resource(0x13df).c_str());
		for (long triangle_index = 0; triangle_index < geometry->triangles.count; triangle_index++)
		{
			connected_triangle *triangle = geometry->triangles.get_element(triangle_index);

			progress_update(triangle_index, geometry->triangles.count);
			for (long edge_num = 0; edge_num < k_edges_per_triangle_count; edge_num++)
			{
				long vertex0_index = triangle->vertex_indices[edge_num];
				connected_vertex const *vertex0 = geometry->vertices.get_element(vertex0_index);
				connected_point const *point0 = geometry->points.get_element(vertex0->point_index);
				long vertex1_index = triangle->vertex_indices[(edge_num + 1) % k_vertices_per_triangle_count];
				connected_vertex const *vertex1 = geometry->vertices.get_element(vertex1_index);
				long adjacent_edge_index;
				bool edge_found = false;

				match_assert(THIS_FILE, 639, triangle->edge_designators[edge_num]==NONE);

				for (adjacent_edge_index = 0; adjacent_edge_index < point0->adjacent_edge_designators.count; adjacent_edge_index++)
				{
					long edge_designator = point0->adjacent_edge_designators.element(adjacent_edge_index);
					long edge_index = POINT_EDGE_DESIGNATOR_INDEX(edge_designator);
					long edge_endpoint = POINT_EDGE_DESIGNATOR_ENDPOINT(edge_designator);
					connected_edge *edge = geometry->edges.get_element(edge_index);

					match_assert(THIS_FILE, 648, edge_endpoint>=0 && edge_endpoint<k_vertices_per_line_count);

					if (edge->point_indices[1 - edge_endpoint] == vertex1->point_index)
					{
						triangle->edge_designators[edge_num] = edge_designator;
						edge->adjacent_triangle_designators.new_element() = EDGE_TRIANGLE_DESIGNATOR(triangle_index, edge_num, edge_endpoint != 0);

						if (edge->section_index != triangle->section_index)
						{
							edge->section_index = NONE;
						}

						edge_found = true;
						break;
					}
				}

				if (!edge_found)
				{
					long edge_index = geometry->edges.new_element_index();
					connected_edge *edge = geometry->edges.get_element(edge_index);

					triangle->edge_designators[edge_num] = TRIANGLE_EDGE_DESIGNATOR(edge_index, false);
					edge->point_indices[0] = vertex0->point_index;
					edge->point_indices[1] = vertex1->point_index;
					edge->section_index = triangle->section_index;
					edge->adjacent_triangle_designators.new_element() = EDGE_TRIANGLE_DESIGNATOR(triangle_index, edge_num, false);

					for (long edge_endpoint = 0; edge_endpoint < k_vertices_per_line_count; edge_endpoint++)
					{
						connected_point *point = geometry->points.get_element(edge->point_indices[edge_endpoint]);

						point->adjacent_edge_designators.new_element() = POINT_EDGE_DESIGNATOR(edge_index, edge_endpoint);
					}
				}
			}
		}
		progress_done();
	}

	end();

	return success;
}

static bool sort_edge_junctions(connected_edge_junction const *a, connected_edge_junction const *b, void const *)
{
	return a->distance > b->distance;
}

/* 0: the same line; a difference of either sign gives 1 */
static long compare_edge_lines(connected_edge_line const *a, connected_edge_line const *b)
{
	real distance_tolerance = 0.01f;
	real direction_tolerance = 0.01f;
	real_vector3d v1;

	if (dot_product3d(&a->direction, &b->direction) < 0.0f)
	{
		v1 = b->direction;
	}
	else
	{
		negate_vector3d(&b->direction, &v1);
	}

	if (ABS(a->direction.i - v1.i) > direction_tolerance) return 1;
	if (ABS(a->direction.i - v1.i) < -direction_tolerance) return -1;
	if (ABS(a->direction.j - v1.j) > direction_tolerance) return 1;
	if (ABS(a->direction.j - v1.j) < -direction_tolerance) return -1;
	if (ABS(a->direction.k - v1.k) > direction_tolerance) return 1;
	if (ABS(a->direction.k - v1.k) < -direction_tolerance) return -1;
	if (ABS(a->distance_from_centroid - b->distance_from_centroid) > distance_tolerance) return 1;
	if (ABS(a->distance_from_centroid - b->distance_from_centroid) < -distance_tolerance) return -1;

	return 0;
}

static bool sort_edge_lines(connected_edge_line const *a, connected_edge_line const *b, void const *)
{
	return compare_edge_lines(a, b) > 0;
}

void connected_edge_builder::begin(void)
{
	match_assert(THIS_FILE, 705, geometry);
	match_assert(THIS_FILE, 707, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_geometry_bit));
	match_assert(THIS_FILE, 709, !TEST_BIT(geometry->status_flags, _connected_geometry_status_built_edges_bit));

	geometry->remove_section_status_relation(
		FLAG(_connected_geometry_status_edges_separated_by_section_bit)
		| FLAG(_connected_geometry_status_edges_sorted_by_section_bit));

	/* for the part of build() that is switched off */
	if (false)
	{
		if (check_edges)
		{
			geometry->remove_section_status_relation(
				FLAG(_connected_geometry_status_vertices_separated_by_section_bit)
				| FLAG(_connected_geometry_status_vertices_sorted_by_section_bit)
				| FLAG(_connected_geometry_status_triangles_sorted_by_section_bit));
		}
	}

	csmemset(&diagnostics, 0, sizeof(diagnostics));
}

void connected_edge_builder::end(void)
{
	match_assert(THIS_FILE, 735, geometry);

	/* for the part of build() that is switched off */
	if (false)
	{
		geometry->flush_discarded_geometry();
		geometry->reapply_geometry_classifications();
	}

	SET_FLAG(geometry->status_flags, _connected_geometry_status_built_edges_bit, true);

	if (verbose)
	{
		print_diagnostics();
	}
}

void connected_edge_builder::print_diagnostics(void)
{
	match_assert(THIS_FILE, 756, geometry);
	match_assert(THIS_FILE, 757, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_edges_bit));
}
