/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "errors/error_report.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/connected_geometry/process/connected_geometry_tangent_space_builder.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\connected_geometry\\process\\connected_geometry_tangent_space_builder.cpp"

enum
{
	_tangent_space_error_triangle_degenerate_normal = 0,
	_tangent_space_error_triangle_degenerate_axes,
	_tangent_space_error_triangle_degenerate_combined_axis,
	_tangent_space_error_vertex_degenerate_axis,
	_tangent_space_error_vertex_zero_sum,
	_tangent_space_error_triangle_zero_length_edge,
	_tangent_space_error_triangle_zero_texture_gradient,
	_tangent_space_error_vertex_not_orthogonal,
	_tangent_space_error_vertex_not_orthogonal_type2,
	_tangent_space_error_triangle_exceeded_skew_tolerance,
	NUMBER_OF_TANGENT_SPACE_ERRORS
};

/* ---------- prototypes */

static inline bool tangent_spaces_must_be_split(connected_triangle_tangent_space const *a, connected_triangle_tangent_space const *b);

/* ---------- globals */

static real const relative_determinant_epsilon = 1e-6f;
static real const determinant_epsilon = 1e-9f;

/* ---------- macros */

#define vector_from_line3d(vector0, vector1, t, result) \
	((real_vector3d *)point_from_line3d((real_point3d const *)(vector0), (vector1), (t), (real_point3d *)(result)))

/* ---------- code */

connected_tangent_space_builder::connected_tangent_space_builder(connected_geometry *geometry, error_report_state *error_state)
{
	match_assert(THIS_FILE, 60, geometry);
	this->geometry = geometry;
	this->error_state = error_state;
	verbose = TEST_FLAG(geometry->parameter_flags, _connected_geometry_parameter_verbose_bit);
}

connected_tangent_space_builder::~connected_tangent_space_builder(void)
{
}

bool connected_tangent_space_builder::build_triangle_tangent_space(real skew_tolerance, real *out_textured_triangle_fraction)
{
	match_assert(THIS_FILE, 83, skew_tolerance>=0.0f && skew_tolerance<=90.0f);

	long tangent_space_error = 0;

	while (tangent_space_error < NUMBER_OF_TANGENT_SPACE_ERRORS)
	{
		char const *name = get_tangent_space_error_name(tangent_space_error);

		error_state->set_category_generation_flags(name, FLAG(_error_report_generation_silent_bit));
		tangent_space_error++;
	}

	begin_triangle_tangent_space();

	diagnostics.skew_tolerance = skew_tolerance;

	if (geometry->triangles.count > 0)
	{
		real minimum_angle = 90.0f - skew_tolerance;
		real maximum_skew = minimum_angle > 0.0f ? cosine(minimum_angle * (_pi / 180.0f)) : 1.0f;
		long untextured_triangle_count = 0;

		progress_new("building triangle-tangent space");
		triangle_tangent_spaces.resize_fill(geometry->triangles.count, 0);

		for (long triangle_index = 0; triangle_index < geometry->triangles.count; triangle_index++)
		{
			connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
			connected_triangle_tangent_spaces *triangle_tangent_space = triangle_tangent_spaces.get_element(triangle_index);
			connected_material const *material = geometry->materials.get_element(triangle->material_index);
			connected_vertex const *vertex0 = geometry->vertices.get_element(triangle->vertex_indices[0]);
			connected_vertex const *vertex1 = geometry->vertices.get_element(triangle->vertex_indices[1]);
			connected_vertex const *vertex2 = geometry->vertices.get_element(triangle->vertex_indices[2]);
			connected_point const *point0 = geometry->points.get_element(vertex0->point_index);
			connected_point const *point1 = geometry->points.get_element(vertex1->point_index);
			connected_point const *point2 = geometry->points.get_element(vertex2->point_index);
			long error = NONE;
			real_vector3d u;
			real_vector3d v;

			progress_update(triangle_index, geometry->triangles.count);

			if (csmemcmp(vertex0->texcoords, vertex1->texcoords, sizeof(vertex0->texcoords)) == 0
				&& csmemcmp(vertex0->texcoords, vertex2->texcoords, sizeof(vertex0->texcoords)) == 0)
			{
				untextured_triangle_count++;
			}

			vector_from_points3d(&point0->position, &point1->position, &u);
			vector_from_points3d(&point0->position, &point2->position, &v);

			if (magnitude_squared3d(&u) == 0.0f || magnitude_squared3d(&v) == 0.0f)
			{
				error = _tangent_space_error_triangle_zero_length_edge;
			}

			if (error == NONE)
			{
				real_vector3d unit_edge0 = u;
				real_vector3d unit_edge1 = v;

				normalize3d(&unit_edge0);
				normalize3d(&unit_edge1);
				cross_product3d(&unit_edge0, &unit_edge1, &triangle_tangent_space->normal);
				if (normalize3d(&triangle_tangent_space->normal) == 0.0f)
				{
					error = _tangent_space_error_triangle_degenerate_normal;
				}
			}

			if (error == NONE)
			{
				real skew_cosine = 0.0f;

				for (long tangent_space_index = 0; tangent_space_index < MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY; tangent_space_index++)
				{
					connected_material_tangent_space_info const *info = geometry->material_get_tangent_space(triangle->material_index, tangent_space_index);
					connected_triangle_tangent_space *tangent_space = &triangle_tangent_spaces.get_element(triangle_index)->tangent_spaces[tangent_space_index];

					if (info)
					{
						if (info->type != _connected_tangent_space_type_none)
						{
							long local_error_type = NONE;
							bool flipped = false;
							real skew = 0.0f;
							real_vector3d tangent_space_vector;

							if (build_tangent_space(triangle_index, &triangle_tangent_space->normal, &u, &v, info->type, info->texcoord_index, maximum_skew, &local_error_type, &tangent_space_vector, &flipped, &skew_cosine))
							{
								for (long triangle_vertex = 0; triangle_vertex < k_vertices_per_triangle_count; triangle_vertex++)
								{
									tangent_space->vertex_tangents[triangle_vertex] = tangent_space_vector;
								}
								tangent_space->mirrored = flipped;
								tangent_space->tangent_space_type = (char)info->type;
								tangent_space->texcoord_index = (char)info->texcoord_index;
								skew = 90.0f - (real)acos(PIN(skew_cosine, -1.0f, 1.0f)) * 57.2957795f;
							}
							else if (magnitude3d(&triangle_tangent_space->normal) > 0.0f)
							{
								/* any tangent will do */
								real_vector3d forward;
								real_vector3d fake_binormal;
								real_vector3d fake_tangent;

								set_real_vector3d(&forward, 1.0f, 0.0f, 0.0f);
								cross_product3d(&forward, &triangle_tangent_space->normal, &fake_binormal);
								cross_product3d(&triangle_tangent_space->normal, &fake_binormal, &fake_tangent);
								normalize3d(&fake_binormal);
								normalize3d(&fake_tangent);
								tangent_space_vector.n[0] = fake_tangent.n[0] + fake_binormal.n[0];
								tangent_space_vector.n[1] = fake_tangent.n[1] + fake_binormal.n[1];
								tangent_space_vector.n[2] = fake_tangent.n[2] + fake_binormal.n[2];
								normalize3d(&tangent_space_vector);

								for (long triangle_vertex = 0; triangle_vertex < k_vertices_per_triangle_count; triangle_vertex++)
								{
									tangent_space->vertex_tangents[triangle_vertex] = tangent_space_vector;
								}
								tangent_space->mirrored = false;
								tangent_space->tangent_space_type = (char)info->type;
								tangent_space->texcoord_index = (char)info->texcoord_index;
								skew = 90.0f;
							}
							else
							{
								tangent_space->degenerate = true;
							}

							if (local_error_type != NONE)
							{
								error_add_triangle(triangle_index, local_error_type, skew);
							}

							skew = fabs(skew);
							diagnostics.triangle_skew_sums[tangent_space_index] += skew;
							diagnostics.maximum_triangle_skews[tangent_space_index] = MAX(skew, diagnostics.maximum_triangle_skews[tangent_space_index]);
						}

						if (info->discard_texcoord)
						{
							match_assert(THIS_FILE, 248, !TEST_BIT(geometry->status_flags, _connected_geometry_status_welded_vertices_bit));
							match_assert(THIS_FILE, 249, geometry->vertices.count==geometry->triangles.count*k_vertices_per_triangle_count);
							for (long triangle_vertex = 0; triangle_vertex < k_vertices_per_triangle_count; triangle_vertex++)
							{
								connected_vertex *vertex = geometry->vertices.get_element(triangle->vertex_indices[triangle_vertex]);

								vertex->texcoords[info->texcoord_index] = *global_origin2d;
							}
						}
					}
				}
			}
			else
			{
				error_add_triangle(triangle_index, error, 0.0f);
				for (long tangent_space_index = 0; tangent_space_index < MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY; tangent_space_index++)
				{
					triangle_tangent_spaces.get_element(triangle_index)->tangent_spaces[tangent_space_index].degenerate = true;
				}
			}
		}

		if (out_textured_triangle_fraction)
		{
			long triangle_count = geometry->triangles.count;

			*out_textured_triangle_fraction = (real)(triangle_count - untextured_triangle_count) / (real)triangle_count;
		}

		progress_done();
	}
	else if (out_textured_triangle_fraction)
	{
		*out_textured_triangle_fraction = 0.0f;
	}

	end_triangle_tangent_space();

	return true;
}

bool connected_tangent_space_builder::build_vertex_tangent_space(real smoothing_tolerance)
{
	match_assert(THIS_FILE, 300, smoothing_tolerance>=0.0f && smoothing_tolerance<180.0f);

	begin_vertex_tangent_space();

	diagnostics.smoothing_tolerance = smoothing_tolerance;
	diagnostics.initial_vertex_count = geometry->vertices.count;

	if (geometry->triangles.count > 0)
	{
		real smoothing_cosine;

		progress_new("building vertex-tangent space");
		smoothing_cosine = cosine(smoothing_tolerance * (_pi / 180.0f));

		for (long tangent_space_index = 0; tangent_space_index < MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY; tangent_space_index++)
		{
			/* splitting adds vertices at the end, which are split and built like the others */
			for (long vertex_index = 0; vertex_index < geometry->vertices.count; vertex_index++)
			{
				connected_vertex *vertex = geometry->vertices.get_element(vertex_index);

				progress_update(vertex_index + tangent_space_index * geometry->vertices.count, MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY * geometry->vertices.count);

				if (vertex_has_tangent_space(vertex_index, tangent_space_index))
				{
					real_vector3d binormal;
					real_vector3d tangent;
					real_vector3d tangent_space_vector_sum;
					connected_triangle_tangent_space const *first_valid_tangent_space;
					bool rendered;
					bool split;

					do
					{
						long extreme_triangle_designators[2];

						split = false;
						binormal = *global_zero_vector3d;
						tangent = *global_zero_vector3d;

						if (vertex->associated_triangle_designators.count != 1
							&& vertex_find_extreme_associated_triangles(vertex_index, tangent_space_index, smoothing_cosine, extreme_triangle_designators))
						{
							long triangle_index0 = VERTEX_TRIANGLE_DESIGNATOR_INDEX(extreme_triangle_designators[0]);
							long triangle_index1 = VERTEX_TRIANGLE_DESIGNATOR_INDEX(extreme_triangle_designators[1]);
							connected_triangle const *triangle0 = geometry->triangles.get_element(triangle_index0);
							connected_triangle const *triangle1 = geometry->triangles.get_element(triangle_index1);
							connected_triangle_tangent_space const *extreme_tangent_spaces[2] =
							{
								&triangle_tangent_spaces.get_element(triangle_index0)->tangent_spaces[tangent_space_index],
								&triangle_tangent_spaces.get_element(triangle_index1)->tangent_spaces[tangent_space_index]
							};
							long new_vertex_index = geometry->vertices.new_element_index();
							connected_vertex *new_vertex = geometry->vertices.get_element(new_vertex_index);

							match_assert(THIS_FILE, 364, extreme_triangle_designators[0]!=NONE);
							match_assert(THIS_FILE, 365, extreme_triangle_designators[1]!=NONE);
							match_assert(THIS_FILE, 366, extreme_triangle_designators[0]!=extreme_triangle_designators[1]);

							/* the array of vertices may have moved */
							vertex = geometry->vertices.get_element(vertex_index);
							geometry->copy_vertex_data(new_vertex, vertex);
							geometry->points.get_element(vertex->point_index)->associated_vertex_indices.new_element() = new_vertex_index;

							for (long i = 0; i < vertex->associated_triangle_designators.count; i++)
							{
								long triangle_designator = vertex->associated_triangle_designators.element(i);
								long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
								long triangle_vertex = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator);
								connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
								connected_triangle_tangent_space const *tangent_space = &triangle_tangent_spaces.get_element(triangle_index)->tangent_spaces[tangent_space_index];

								match_assert(THIS_FILE, 385, triangle_vertex>=0 && triangle_vertex<k_vertices_per_triangle_count);

								if (triangle_designator != extreme_triangle_designators[0]
									&& (triangle_designator == extreme_triangle_designators[1]
										|| tangent_spaces_must_be_split(tangent_space, extreme_tangent_spaces[0])
										|| dot_product3d(&extreme_tangent_spaces[1]->vertex_tangents[triangle_vertex], &tangent_space->vertex_tangents[triangle_vertex])
											> dot_product3d(&tangent_space->vertex_tangents[triangle_vertex], &extreme_tangent_spaces[0]->vertex_tangents[triangle_vertex])))
								{
									match_assert(THIS_FILE, 395, vertex->associated_triangle_designators.count>1);
									geometry->connect_triangle_to_vertex(triangle_designator, vertex_index, new_vertex_index);
									i--;
								}
							}

							match_assert(THIS_FILE, 404, vertex->associated_triangle_designators.count>0);
							match_assert(THIS_FILE, 405, new_vertex->associated_triangle_designators.count>0);

							vertex->section_index = geometry->compute_vertex_section_index(vertex_index);
							vertex->material_index = geometry->compute_vertex_material_index(vertex_index);
							new_vertex->section_index = geometry->compute_vertex_section_index(new_vertex_index);
							new_vertex->material_index = geometry->compute_vertex_material_index(new_vertex_index);
							split = true;
						}
					} while (split);

					first_valid_tangent_space = NULL;
					tangent_space_vector_sum = *global_zero_vector3d;
					rendered = false;

					for (long i = 0; i < vertex->associated_triangle_designators.count; i++)
					{
						long triangle_designator = vertex->associated_triangle_designators.element(i);
						long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
						connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
						connected_material const *material = geometry->materials.get_element(triangle->material_index);
						connected_triangle_tangent_space const *tangent_space = &triangle_tangent_spaces.get_element(triangle_index)->tangent_spaces[tangent_space_index];

						if (!tangent_space->degenerate)
						{
							long triangle_vertex = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator);

							if (!first_valid_tangent_space)
							{
								first_valid_tangent_space = tangent_space;
							}
							else
							{
								match_assert(THIS_FILE, 452, !tangent_spaces_must_be_split(first_valid_tangent_space, tangent_space));
							}

							match_assert(THIS_FILE, 455, triangle_vertex>=0 && triangle_vertex<k_vertices_per_triangle_count);
							add_vectors3d(&tangent_space_vector_sum, &tangent_space->vertex_tangents[triangle_vertex], &tangent_space_vector_sum);
						}

						if (TEST_FLAG(material->flags, _connected_material_render_bit))
						{
							rendered = true;
						}
					}

					if (rendered && first_valid_tangent_space)
					{
						long tangent_space_error = NONE;

						vector_from_line3d(&tangent_space_vector_sum, &vertex->normal, -dot_product3d(&tangent_space_vector_sum, &vertex->normal), &tangent_space_vector_sum);

						if (normalize3d(&tangent_space_vector_sum) == 0.0f)
						{
							tangent_space_error = _tangent_space_error_vertex_zero_sum;
						}
						else if (!valid_real_vector3d_axes2(&tangent_space_vector_sum, &vertex->normal))
						{
							tangent_space_error = _tangent_space_error_vertex_not_orthogonal;
						}
						else
						{
							real_vector3d orthogonal;

							switch (first_valid_tangent_space->tangent_space_type)
							{
								case _connected_tangent_space_type_none:
									break;
								case _connected_tangent_space_type_2d:
									cross_product3d(&vertex->normal, &tangent_space_vector_sum, &orthogonal);
									add_vectors3d(&tangent_space_vector_sum, &orthogonal, &binormal);
									subtract_vectors3d(&tangent_space_vector_sum, &orthogonal, &tangent);
									break;
								case _connected_tangent_space_type_1d:
									tangent = tangent_space_vector_sum;
									cross_product3d(&vertex->normal, &tangent, &binormal);
									break;
								case _connected_tangent_space_type_degenerate_2d:
									match_vassert(THIS_FILE, 508, false, "unsupported tangent space type");
									break;
								case _connected_tangent_space_type_degenerate_1d:
									match_vassert(THIS_FILE, 511, false, "unsupported tangent space type");
									break;
								default:
									match_unreachable(THIS_FILE, 514);
									break;
							}

							if (first_valid_tangent_space->mirrored)
							{
								real_vector3d temp_vector;

								match_assert(THIS_FILE, 520, first_valid_tangent_space->tangent_space_type==_connected_tangent_space_type_2d);
								temp_vector = binormal;
								binormal = tangent;
								tangent = temp_vector;
							}

							if (normalize3d(&binormal) == 0.0f || normalize3d(&tangent) == 0.0f)
							{
								tangent_space_error = _tangent_space_error_vertex_degenerate_axis;
							}
							else if (!valid_real_vector3d_axes3(&vertex->normal, &binormal, &tangent))
							{
								tangent_space_error = _tangent_space_error_vertex_not_orthogonal_type2;
							}
						}

						if (tangent_space_error != NONE)
						{
							error_add_vertex(vertex_index, tangent_space_error);
							binormal = tangent = *global_zero_vector3d;
						}
					}
					else
					{
						binormal = tangent = *global_zero_vector3d;
					}

					vertex->tangent_spaces[tangent_space_index].binormal = binormal;
					vertex->tangent_spaces[tangent_space_index].tangent = tangent;
				}
			}
		}

		progress_done();
	}

	end_vertex_tangent_space();

	for (long tangent_space_error = 0; tangent_space_error < NUMBER_OF_TANGENT_SPACE_ERRORS; tangent_space_error++)
	{
		error_state->print_category_summary(get_tangent_space_error_name(tangent_space_error));
	}

	return true;
}

void connected_tangent_space_builder::clear_error_reports(void)
{
	for (long tangent_space_error = 0; tangent_space_error < NUMBER_OF_TANGENT_SPACE_ERRORS; tangent_space_error++)
	{
		error_state->clear_report_category(get_tangent_space_error_name(tangent_space_error));
	}
}

void connected_tangent_space_builder::begin_triangle_tangent_space(void)
{
	match_assert(THIS_FILE, 617, geometry);
	match_assert(THIS_FILE, 619, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_geometry_bit));
	match_assert(THIS_FILE, 621, !TEST_BIT(geometry->status_flags, _connected_geometry_status_welded_vertices_bit));
	match_assert(THIS_FILE, 623, !TEST_BIT(geometry->status_flags, _connected_geometry_status_built_vertex_tangent_space_bit));
	match_assert(THIS_FILE, 625, !TEST_BIT(geometry->status_flags, _connected_geometry_status_built_triangle_tangent_space_bit));

	csmemset(&diagnostics, 0, sizeof(diagnostics));
}

void connected_tangent_space_builder::end_triangle_tangent_space(void)
{
	match_assert(THIS_FILE, 635, geometry);

	SET_FLAG(geometry->status_flags, _connected_geometry_status_built_triangle_tangent_space_bit, true);
}

void connected_tangent_space_builder::begin_vertex_tangent_space(void)
{
	match_assert(THIS_FILE, 644, geometry);
	match_assert(THIS_FILE, 646, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_geometry_bit));
	match_assert(THIS_FILE, 648, TEST_BIT(geometry->status_flags, _connected_geometry_status_welded_vertices_bit));
	match_assert(THIS_FILE, 650, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_triangle_tangent_space_bit));
	match_assert(THIS_FILE, 652, !TEST_BIT(geometry->status_flags, _connected_geometry_status_built_vertex_tangent_space_bit));

	geometry->remove_section_status_relation(FLAG(_connected_geometry_status_vertices_sorted_by_section_bit));
}

void connected_tangent_space_builder::end_vertex_tangent_space(void)
{
	match_assert(THIS_FILE, 662, geometry);

	SET_FLAG(geometry->status_flags, _connected_geometry_status_built_vertex_tangent_space_bit, true);

	if (verbose)
	{
		print_diagnostics();
	}
}

void connected_tangent_space_builder::print_diagnostics(void)
{
	match_assert(THIS_FILE, 679, geometry);
	match_assert(THIS_FILE, 680, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_triangle_tangent_space_bit));
	match_assert(THIS_FILE, 681, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_vertex_tangent_space_bit));

	printf("tangent space builder diagnostics:\r\n"
		"\tskew tolerance..........................%f (degrees)\r\n"
		"\tsmoothing tolerance.....................%f (degrees)\r\n"
		"\tinitial vertex count....................%d\r\n"
		"\tvertex split count......................%d\r\n",
		diagnostics.skew_tolerance,
		diagnostics.smoothing_tolerance,
		diagnostics.initial_vertex_count,
		geometry->vertices.count - diagnostics.initial_vertex_count);
	for (long tangent_space_index = 0; tangent_space_index < MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY; tangent_space_index++)
	{
		printf("\ttriangle tangent space#%d skew (avg).....%f (degrees)\r\n"
			"\ttriangle tangent space#%d skew (max).....%f (degrees)\r\n",
			tangent_space_index,
			diagnostics.triangle_skew_sums[tangent_space_index] / geometry->triangles.count,
			tangent_space_index,
			diagnostics.maximum_triangle_skews[tangent_space_index]);
	}
}

/* u and v are two edges of a triangle, s and t the same edges in the texture */
long connected_tangent_space_builder::build_tangent_space_axes(real_vector3d const *u, real_vector3d const *v, real_vector2d const *s, real_vector2d const *t, long *out_error, real_vector3d *out_binormal, real_vector3d *out_tangent, bool *out_mirrored) const
{
	bool degenerate = false;
	bool success = true;
	bool mirrored;
	real_vector3d binormal;
	real_vector3d tangent;
	real_vector3d triangle_n;
	real_vector3d tangentspace_n;
	real determinant;

	match_assert(THIS_FILE, 725, u && v && s && t);

	determinant = cross_product2d(s, t);
	if (fabs(determinant) < determinant_epsilon || fabs(determinant) < relative_determinant_epsilon * MAX(magnitude2d(s), magnitude2d(t)))
	{
		degenerate = true;
	}
	else
	{
		real scale = 1.0f / determinant;
		real u_scale = scale * t->j;
		real v_scale = -scale * s->j;
		scale_vector3d(u, u_scale, &binormal);
		vector_from_line3d(&binormal, v, v_scale, &binormal);

		u_scale = -scale * t->i;
		v_scale = scale * s->i;
		scale_vector3d(u, u_scale, &tangent);
		vector_from_line3d(&tangent, v, v_scale, &tangent);
	}

	cross_product3d(u, v, &triangle_n);
	cross_product3d(&binormal, &tangent, &tangentspace_n);
	mirrored = dot_product3d(&triangle_n, &tangentspace_n) < 0.0f;

	if (degenerate || normalize3d(&binormal) == 0.0f || normalize3d(&tangent) == 0.0f)
	{
		*out_error = _tangent_space_error_triangle_degenerate_axes;
		binormal = *global_zero_vector3d;
		tangent = *global_zero_vector3d;
		mirrored = false;
		success = false;
	}

	if (out_binormal)
	{
		*out_binormal = binormal;
	}
	if (out_tangent)
	{
		*out_tangent = tangent;
	}
	if (out_mirrored)
	{
		*out_mirrored = mirrored;
	}

	return success;
}

long connected_tangent_space_builder::build_tangent_space(long triangle_index, real_vector3d const *normal, real_vector3d const *u, real_vector3d const *v, long tangent_space_type, long texcoord_index, real maximum_skew, long *out_error, real_vector3d *out_tangent, bool *out_mirrored, real *out_skew) const
{
	connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
	connected_vertex const *vertex0 = geometry->vertices.get_element(triangle->vertex_indices[0]);
	connected_vertex const *vertex1 = geometry->vertices.get_element(triangle->vertex_indices[1]);
	connected_vertex const *vertex2 = geometry->vertices.get_element(triangle->vertex_indices[2]);
	real skew = 0.0f;
	bool success = false;
	bool flipped;
	real_vector3d tangent_space_vector;
	real_vector2d s;
	real_vector2d t;

	match_assert(THIS_FILE, 864, texcoord_index>=0 && texcoord_index<MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX);

	vector_from_points2d(&vertex0->texcoords[texcoord_index], &vertex1->texcoords[texcoord_index], &s);
	vector_from_points2d(&vertex0->texcoords[texcoord_index], &vertex2->texcoords[texcoord_index], &t);

	if (magnitude_squared2d(&s) == 0.0f || magnitude_squared2d(&t) == 0.0f)
	{
		*out_error = _tangent_space_error_triangle_zero_texture_gradient;
	}
	else
	{
		real_vector3d binormal;
		real_vector3d tangent;

		if (build_tangent_space_axes(u, v, &s, &t, out_error, &binormal, &tangent, &flipped))
		{
			match_assert(THIS_FILE, 889, valid_real_normal3d(&binormal));
			match_assert(THIS_FILE, 890, valid_real_normal3d(&tangent));

			skew = PIN(dot_product3d(&binormal, &tangent), -1.0f, 1.0f);
			if (fabs(skew) > maximum_skew && tangent_space_type == _connected_tangent_space_type_2d)
			{
				*out_error = _tangent_space_error_triangle_exceeded_skew_tolerance;
			}

			switch (tangent_space_type)
			{
				case _connected_tangent_space_type_none:
					match_assert(THIS_FILE, 905, 0);
					break;
				case _connected_tangent_space_type_2d:
					add_vectors3d(&binormal, &tangent, &tangent_space_vector);
					break;
				case _connected_tangent_space_type_1d:
					tangent_space_vector = tangent;
					flipped = false;
					break;
				case _connected_tangent_space_type_degenerate_2d:
					match_vassert(THIS_FILE, 916, false, "unsupported tangent space type");
					break;
				case _connected_tangent_space_type_degenerate_1d:
					match_vassert(THIS_FILE, 919, false, "unsupported tangent space type");
					break;
				default:
					match_unreachable(THIS_FILE, 922);
					break;
			}

			if (normalize3d(&tangent_space_vector) > 0.0f)
			{
				success = true;
			}
			else
			{
				*out_error = _tangent_space_error_triangle_degenerate_combined_axis;
			}
		}
	}

	if (!success)
	{
		tangent_space_vector = *global_zero_vector3d;
		flipped = false;
	}

	if (out_tangent)
	{
		*out_tangent = tangent_space_vector;
	}
	if (out_mirrored)
	{
		*out_mirrored = flipped;
	}
	if (out_skew)
	{
		*out_skew = skew;
	}

	return success;
}

bool connected_tangent_space_builder::vertex_has_tangent_space(long vertex_index, long tangent_space_index) const
{
	bool result = false;
	connected_vertex const *vertex = geometry->vertices.get_element(vertex_index);

	match_assert(THIS_FILE, 959, tangent_space_index>=0 && tangent_space_index<MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY);

	for (long i = 0; i < vertex->associated_triangle_designators.count; i++)
	{
		long triangle_designator = vertex->associated_triangle_designators.element(i);
		long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
		long triangle_vertex = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator);
		connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
		connected_triangle_tangent_space const *tangent_space = &triangle_tangent_spaces.get_element(triangle_index)->tangent_spaces[tangent_space_index];

		match_assert(THIS_FILE, 969, triangle_vertex>=0 && triangle_vertex<k_vertices_per_triangle_count);
		match_assert(THIS_FILE, 970, tangent_space->tangent_space_type>=0 && tangent_space->tangent_space_type<NUMBER_OF_CONNECTED_TANGENT_SPACE_TYPES);

		if (tangent_space->tangent_space_type != _connected_tangent_space_type_none
			&& csmemcmp(&tangent_space->vertex_tangents[triangle_vertex], global_zero_vector3d, sizeof(*global_zero_vector3d)) != 0)
		{
			result = true;
			break;
		}
	}

	return result;
}

/* The two triangles whose tangents differ most, but first of all two that cannot share a vertex. True if the vertex has to be split between them. */
bool connected_tangent_space_builder::vertex_find_extreme_associated_triangles(long vertex_index, long tangent_space_index, real smoothing_cosine, long *const results) const
{
	connected_vertex const *vertex = geometry->vertices.get_element(vertex_index);
	long extreme_triangle_designator1 = NONE;
	long extreme_triangle_designator2 = NONE;
	real minimum_cosine = 1.0f;
	bool must_be_split = false;
	bool first = true;

	match_assert(THIS_FILE, 1018, vertex->associated_triangle_designators.count>1);
	match_assert(THIS_FILE, 1019, tangent_space_index>=0 && tangent_space_index<MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY);
	match_assert(THIS_FILE, 1020, results);

	for (long i = 0; i < vertex->associated_triangle_designators.count; i++)
	{
		long triangle_designator1 = vertex->associated_triangle_designators.element(i);
		long triangle_index1 = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator1);
		long triangle_vertex1 = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator1);
		connected_triangle const *triangle1 = geometry->triangles.get_element(triangle_index1);
		connected_triangle_tangent_space const *tangent_space1 = &triangle_tangent_spaces.get_element(triangle_index1)->tangent_spaces[tangent_space_index];

		match_assert(THIS_FILE, 1030, triangle_vertex1>=0 && triangle_vertex1<k_vertices_per_triangle_count);

		for (long j = i + 1; j < vertex->associated_triangle_designators.count; j++)
		{
			long triangle_designator2 = vertex->associated_triangle_designators.element(j);
			long triangle_index2 = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator2);
			long triangle_vertex2 = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator2);
			connected_triangle const *triangle2 = geometry->triangles.get_element(triangle_index2);
			connected_triangle_tangent_space const *tangent_space2 = &triangle_tangent_spaces.get_element(triangle_index2)->tangent_spaces[tangent_space_index];
			real cosine;
			bool split;

			match_assert(THIS_FILE, 1042, triangle_vertex2>=0 && triangle_vertex2<k_vertices_per_triangle_count);

			if (tangent_space1->degenerate || tangent_space2->degenerate)
			{
				cosine = 1.0f;
				split = false;
			}
			else
			{
				cosine = dot_product3d(&tangent_space1->vertex_tangents[triangle_vertex2], &tangent_space2->vertex_tangents[triangle_vertex2]);
				split = tangent_spaces_must_be_split(tangent_space1, tangent_space2);
			}

			if (first || (minimum_cosine >= cosine && must_be_split == split) || (split && !must_be_split))
			{
				minimum_cosine = cosine;
				extreme_triangle_designator1 = triangle_designator1;
				extreme_triangle_designator2 = triangle_designator2;
				if (split)
				{
					must_be_split = true;
				}
				first = false;
			}
		}
	}

	results[0] = extreme_triangle_designator1;
	results[1] = extreme_triangle_designator2;

	return must_be_split || minimum_cosine <= smoothing_cosine;
}

void connected_tangent_space_builder::error_add_triangle(long triangle_index, long tangent_space_error, real skew) const
{
	char error_string[8192];
	char const *name = get_tangent_space_error_name(tangent_space_error);
	long report_index;

	error_string[0] = '\0';
	if (tangent_space_error == _tangent_space_error_triangle_exceeded_skew_tolerance)
	{
		csnzprintf(error_string, sizeof(error_string), "triangle #%d exceeded skew tolerance by %.2f degrees", triangle_index, skew);
	}

	report_index = match_report_warning(THIS_FILE, 1099)(geometry->error_state, name, error_string);
	geometry->error_state->set_report_flags(report_index, FLAG(_error_report_tangent_space_bit) | FLAG(_error_report_non_critical_bit));
	geometry->error_add_triangle(report_index, geometry->error_state, triangle_index, global_real_argb_orange, true);
}

void connected_tangent_space_builder::error_add_vertex(long vertex_index, long tangent_space_error) const
{
	char const *name = get_tangent_space_error_name(tangent_space_error);
	long report_index = match_report_warning(THIS_FILE, 1118)(geometry->error_state, name, "");

	geometry->error_state->set_report_flags(report_index, FLAG(_error_report_tangent_space_bit) | FLAG(_error_report_non_critical_bit));
	geometry->error_add_vertex(report_index, geometry->error_state, vertex_index, 1.0f / 32.0f, global_real_argb_orange);
}

char const *connected_tangent_space_builder::get_tangent_space_error_name(long tangent_space_error) const
{
	char const *name;

	switch (tangent_space_error)
	{
		case _tangent_space_error_triangle_degenerate_normal:
			name = "triangle is collinear and has degenerate normal";
			break;
		case _tangent_space_error_triangle_degenerate_axes:
			name = "triangle has degenerate tangent space axes";
			break;
		case _tangent_space_error_triangle_degenerate_combined_axis:
			name = "triangle could not build combined tangent axis";
			break;
		case _tangent_space_error_vertex_degenerate_axis:
			name = "vertex has degenerate tangent axis";
			break;
		case _tangent_space_error_vertex_zero_sum:
			name = "vertex has zero tangent space sum";
			break;
		case _tangent_space_error_triangle_zero_length_edge:
			name = "triangle has zero-length edge";
			break;
		case _tangent_space_error_triangle_zero_texture_gradient:
			name = "triangle has zero texture gradient along edge";
			break;
		case _tangent_space_error_vertex_not_orthogonal:
			name = "vertex could not build orthogonal tangent axis";
			break;
		case _tangent_space_error_vertex_not_orthogonal_type2:
			name = "vertex could not build orthogonal tangent axis (type-2)";
			break;
		case _tangent_space_error_triangle_exceeded_skew_tolerance:
			name = "triangle's tangent basis exceeded skew tolerance";
			break;
		default:
			match_unreachable(THIS_FILE, 1155);
			name = NULL;
			break;
	}

	return name;
}

static inline bool tangent_spaces_must_be_split(connected_triangle_tangent_space const *a, connected_triangle_tangent_space const *b)
{
	bool result = false;

	if (!a->degenerate && !b->degenerate)
	{
		result = a->tangent_space_type != b->tangent_space_type
			|| a->texcoord_index != b->texcoord_index
			|| a->mirrored != b->mirrored;
	}

	return result;
}
