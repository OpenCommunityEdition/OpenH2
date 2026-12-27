/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/progress.h"
#include "errors/error_report.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/connected_geometry/process/connected_geometry_tangent_space_builder.h"

#include <math.h>
#include <stdio.h>
#include <wchar.h>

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

/* ---------- globals */

static real const relative_determinant_epsilon = 1e-6f;
static real const determinant_epsilon = 1e-9f;
static real const k_radians_per_degree = _pi / 180.0f;
static real const k_degrees_per_radian = 180.0f / _pi;

/* ---------- macros */

#define vector_from_line3d(vector0, vector1, t, result) \
	((real_vector3d *)point_from_line3d((real_point3d const *)(vector0), (vector1), (t), (real_point3d *)(result)))

/* ---------- code */

connected_tangent_space_builder::connected_tangent_space_builder(connected_geometry *geometry, error_report_state *error_state)
{
	match_assert(THIS_FILE, 61, geometry);
	this->geometry = geometry;
	this->error_state = error_state;
	verbose = TEST_FLAG(geometry->parameter_flags, _connected_geometry_parameter_verbose_bit);
}

connected_tangent_space_builder::~connected_tangent_space_builder(void)
{
}

bool connected_tangent_space_builder::build_triangle_tangent_space(real skew_tolerance, real *out_textured_triangle_fraction)
{
	bool success = true;

	match_assert(THIS_FILE, 84, skew_tolerance>=0.0f && skew_tolerance<=90.0f);

	silence_error_reports();
	begin_triangle_tangent_space();

	diagnostics.skew_tolerance = skew_tolerance;

	if (geometry->triangles.count > 0)
	{
		real maximum_skew = 90.0f - skew_tolerance > 0.0f ? cosf((90.0f - skew_tolerance) * k_radians_per_degree) : 1.0f;
		long untextured_triangle_count = 0;

		progress_new(c_string_resource(5117).c_str());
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
			real_vector3d u;
			real_vector3d v;
			long error = NONE;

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
				long tangent_space_error = NONE; // never set, also in the original: build_tangent_space writes to local_error_type
				real skew_cosine = 0.0f;

				for (long tangent_space_index = 0; tangent_space_index < MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY; tangent_space_index++)
				{
					connected_material_tangent_space_info const *info = geometry->material_get_tangent_space(triangle->material_index, tangent_space_index);
					connected_triangle_tangent_space *tangent_space = &triangle_tangent_spaces.get_element(triangle_index)->tangent_spaces[tangent_space_index];

					if (info && info->type != _connected_tangent_space_type_none)
					{
						long local_error_type = NONE;
						real_vector3d tangent_space_vector;
						bool flipped = false;
						real skew = 0.0f;

						if (build_tangent_space(triangle_index, &triangle_tangent_space->normal, &u, &v, info->type, info->texcoord_index, maximum_skew, &local_error_type, &tangent_space_vector, &flipped, &skew_cosine))
						{
							tangent_space->vertex_tangents[0] = tangent_space_vector;
							tangent_space->vertex_tangents[1] = tangent_space_vector;
							tangent_space->vertex_tangents[2] = tangent_space_vector;
							tangent_space->mirrored = flipped;
							tangent_space->tangent_space_type = (char)info->type;
							tangent_space->texcoord_index = (char)info->texcoord_index;
							skew = 90.0f - acosf(PIN(skew_cosine, -1.0f, 1.0f)) * k_degrees_per_radian;
						}
						else if (magnitude3d(&triangle_tangent_space->normal) > 0.0f)
						{
							/* any tangent will do */
							real_vector3d fake_tangent;
							real_vector3d fake_binormal;

							fake_tangent.i = 1.0f;
							fake_tangent.j = 0.0f;
							fake_tangent.k = 0.0f;

							if (dot_product3d(&fake_tangent, &triangle_tangent_space->normal) > 0.9f)
							{
								/* an original bug: this was meant for the tangent, the binormal is computed next */
								fake_binormal.i = 0.0f;
								fake_binormal.j = 1.0f;
							}

							cross_product3d(&fake_tangent, &triangle_tangent_space->normal, &fake_binormal);
							cross_product3d(&triangle_tangent_space->normal, &fake_binormal, &fake_tangent);
							normalize3d(&fake_binormal);
							normalize3d(&fake_tangent);
							add_vectors3d(&fake_binormal, &fake_tangent, &tangent_space_vector);
							normalize3d(&tangent_space_vector);

							tangent_space->vertex_tangents[0] = tangent_space_vector;
							tangent_space->vertex_tangents[1] = tangent_space_vector;
							tangent_space->vertex_tangents[2] = tangent_space_vector;
							tangent_space->mirrored = false;
							tangent_space->tangent_space_type = (char)info->type;
							tangent_space->texcoord_index = (char)info->texcoord_index;
							skew = 90.0f;
						}
						else
						{
							tangent_space->degenerate = true;
						}

						if (tangent_space_error != NONE)
						{
							error_add_triangle(triangle_index, tangent_space_error, skew);
						}

						diagnostics.triangle_skew_sums[tangent_space_index] += fabsf(skew);
						diagnostics.maximum_triangle_skews[tangent_space_index] = MAX(fabsf(skew), diagnostics.maximum_triangle_skews[tangent_space_index]);
					}

					if (info && info->discard_texcoord)
					{
						match_assert(THIS_FILE, 249, !TEST_BIT(geometry->status_flags, _connected_geometry_status_welded_vertices_bit));
						match_assert(THIS_FILE, 250, geometry->vertices.count==geometry->triangles.count*k_vertices_per_triangle_count);
						for (long triangle_vertex = 0; triangle_vertex < k_vertices_per_triangle_count; triangle_vertex++)
						{
							connected_vertex *vertex = geometry->vertices.get_element(triangle->vertex_indices[triangle_vertex]);

							vertex->texcoords[info->texcoord_index] = *global_origin2d;
						}
					}
				}
			}
			else
			{
				error_add_triangle(triangle_index, error, 0.0f);
				for (long tangent_space_index = 0; tangent_space_index < MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY; tangent_space_index++)
				{
					connected_triangle_tangent_space *tangent_space = &triangle_tangent_spaces.get_element(triangle_index)->tangent_spaces[tangent_space_index];

					tangent_space->degenerate = true;
				}
			}
		}

		if (out_textured_triangle_fraction)
		{
			*out_textured_triangle_fraction = (real)(geometry->triangles.count - untextured_triangle_count) / geometry->triangles.count;
		}

		progress_done();
	}
	else if (out_textured_triangle_fraction)
	{
		*out_textured_triangle_fraction = 0.0f;
	}

	end_triangle_tangent_space();

	return success;
}

bool connected_tangent_space_builder::build_vertex_tangent_space(real smoothing_tolerance)
{
	bool success = true;

	match_assert(THIS_FILE, 301, smoothing_tolerance>=0.0f && smoothing_tolerance<180.0f);

	begin_vertex_tangent_space();

	diagnostics.smoothing_tolerance = smoothing_tolerance;
	diagnostics.initial_vertex_count = geometry->vertices.count;

	if (geometry->triangles.count > 0)
	{
		progress_new(c_string_resource(5118).c_str());

		real smoothing_cosine = cosf(k_radians_per_degree * smoothing_tolerance);

		for (long tangent_space_index = 0; tangent_space_index < MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY; tangent_space_index++)
		{
			/* splitting adds vertices at the end, which are split and built like the others */
			for (long vertex_index = 0; vertex_index < geometry->vertices.count; vertex_index++)
			{
				connected_vertex *vertex = geometry->vertices.get_element(vertex_index);
				bool done = false;

				progress_update(tangent_space_index * geometry->vertices.count + vertex_index, geometry->vertices.count * MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY);

				if (vertex_has_tangent_space(vertex_index, tangent_space_index))
				{
					while (!done)
					{
						real_vector3d binormal;
						real_vector3d tangent;
						long extreme_triangle_designators[2];

						binormal = *global_zero_vector3d;
						tangent = *global_zero_vector3d;

						if (vertex->associated_triangle_designators.count == 1)
						{
							done = true;
						}
						else if (vertex_find_extreme_associated_triangles(vertex_index, tangent_space_index, smoothing_cosine, extreme_triangle_designators))
						{
							long extreme_triangle_indices[2] =
							{
								VERTEX_TRIANGLE_DESIGNATOR_INDEX(extreme_triangle_designators[0]),
								VERTEX_TRIANGLE_DESIGNATOR_INDEX(extreme_triangle_designators[1])
							};
							connected_triangle const *extreme_triangles[2] =
							{
								geometry->triangles.get_element(extreme_triangle_indices[0]),
								geometry->triangles.get_element(extreme_triangle_indices[1])
							};
							connected_triangle_tangent_space const *extreme_tangent_spaces[2] =
							{
								&triangle_tangent_spaces.get_element(extreme_triangle_indices[0])->tangent_spaces[tangent_space_index],
								&triangle_tangent_spaces.get_element(extreme_triangle_indices[1])->tangent_spaces[tangent_space_index]
							};
							long new_vertex_index = geometry->vertices.new_element_index();
							connected_vertex *new_vertex = geometry->vertices.get_element(new_vertex_index);
							connected_point *point = NULL;

							match_assert(THIS_FILE, 365, extreme_triangle_designators[0]!=NONE);
							match_assert(THIS_FILE, 366, extreme_triangle_designators[1]!=NONE);
							match_assert(THIS_FILE, 367, extreme_triangle_designators[0]!=extreme_triangle_designators[1]);

							/* the array of vertices may have moved */
							vertex = geometry->vertices.get_element(vertex_index);
							geometry->copy_vertex_data(new_vertex, vertex);
							point = geometry->points.get_element(vertex->point_index);
							point->associated_vertex_indices.new_element() = new_vertex_index;

							for (long i = 0; i < vertex->associated_triangle_designators.count; i++)
							{
								long triangle_designator = *vertex->associated_triangle_designators.get_element(i);
								long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
								long triangle_vertex = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator);
								connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
								connected_triangle_tangent_space const *tangent_space = &triangle_tangent_spaces.get_element(triangle_index)->tangent_spaces[tangent_space_index];

								match_assert(THIS_FILE, 386, triangle_vertex>=0 && triangle_vertex<k_vertices_per_triangle_count);

								if (triangle_designator != extreme_triangle_designators[0]
									&& (triangle_designator == extreme_triangle_designators[1]
										|| tangent_spaces_must_be_split(tangent_space, extreme_tangent_spaces[0])
										|| dot_product3d(&tangent_space->vertex_tangents[triangle_vertex], &extreme_tangent_spaces[1]->vertex_tangents[triangle_vertex])
											> dot_product3d(&tangent_space->vertex_tangents[triangle_vertex], &extreme_tangent_spaces[0]->vertex_tangents[triangle_vertex])))
								{
									match_assert(THIS_FILE, 396, vertex->associated_triangle_designators.count>1);
									geometry->connect_triangle_to_vertex(triangle_designator, vertex_index, new_vertex_index);
									i--;
								}
							}

							match_assert(THIS_FILE, 405, vertex->associated_triangle_designators.count>0);
							match_assert(THIS_FILE, 406, new_vertex->associated_triangle_designators.count>0);

							vertex->section_index = geometry->compute_vertex_section_index(vertex_index);
							vertex->material_index = geometry->compute_vertex_material_index(vertex_index);
							new_vertex->section_index = geometry->compute_vertex_section_index(new_vertex_index);
							new_vertex->material_index = geometry->compute_vertex_material_index(new_vertex_index);
						}
						else
						{
							done = true;
						}

						if (done)
						{
							connected_triangle_tangent_space const *first_valid_tangent_space = NULL;
							real_vector3d tangent_space_vector_sum = *global_zero_vector3d;
							long tangent_space_error = NONE;
							bool rendered = false;

							for (long i = 0; i < vertex->associated_triangle_designators.count; i++)
							{
								long triangle_designator = *vertex->associated_triangle_designators.get_element(i);
								long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
								connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
								connected_material const *material = geometry->materials.get_element(triangle->material_index);
								connected_triangle_tangent_space const *tangent_space = &triangle_tangent_spaces.get_element(triangle_index)->tangent_spaces[tangent_space_index];

								if (tangent_space->degenerate)
								{
								}
								else
								{
									long triangle_vertex = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator);

									if (!first_valid_tangent_space)
									{
										first_valid_tangent_space = tangent_space;
									}
									else
									{
										match_assert(THIS_FILE, 453, !tangent_spaces_must_be_split(first_valid_tangent_space, tangent_space));
									}

									match_assert(THIS_FILE, 456, triangle_vertex>=0 && triangle_vertex<k_vertices_per_triangle_count);
									add_vectors3d(&tangent_space->vertex_tangents[triangle_vertex], &tangent_space_vector_sum, &tangent_space_vector_sum);
								}

								if (TEST_FLAG(material->flags, _connected_material_render_bit))
								{
									rendered = true;
								}
							}

							if (!rendered || !first_valid_tangent_space)
							{
								binormal = tangent = *global_zero_vector3d;
							}
							else
							{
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
									real_vector3d temp_vector;

									switch (first_valid_tangent_space->tangent_space_type)
									{
										case _connected_tangent_space_type_none:
											break;
										case _connected_tangent_space_type_2d:
											cross_product3d(&vertex->normal, &tangent_space_vector_sum, &temp_vector);
											add_vectors3d(&tangent_space_vector_sum, &temp_vector, &binormal);
											subtract_vectors3d(&tangent_space_vector_sum, &temp_vector, &tangent);
											break;
										case _connected_tangent_space_type_1d:
											tangent = tangent_space_vector_sum;
											cross_product3d(&vertex->normal, &tangent, &binormal);
											break;
										case _connected_tangent_space_type_degenerate_2d:
											match_vassert(THIS_FILE, 509, false, "unsupported tangent space type");
											break;
										case _connected_tangent_space_type_degenerate_1d:
											match_vassert(THIS_FILE, 512, false, "unsupported tangent space type");
											break;
										default:
											match_unreachable(THIS_FILE, 515);
											break;
									}

									if (first_valid_tangent_space->mirrored)
									{
										match_assert(THIS_FILE, 521, first_valid_tangent_space->tangent_space_type==_connected_tangent_space_type_2d);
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

							vertex->tangent_spaces[tangent_space_index].binormal = binormal;
							vertex->tangent_spaces[tangent_space_index].tangent = tangent;
						}
					}
				}
			}
		}

		progress_done();
	}

	end_vertex_tangent_space();
	print_error_report_summaries();

	return success;
}

void connected_tangent_space_builder::clear_error_reports(void)
{
	for (long tangent_space_error = 0; tangent_space_error < NUMBER_OF_TANGENT_SPACE_ERRORS; tangent_space_error++)
	{
		char const *name = get_tangent_space_error_name(tangent_space_error);

		error_state->clear_report_category(name);
	}
}

void connected_tangent_space_builder::silence_error_reports(void)
{
	for (long tangent_space_error = 0; tangent_space_error < NUMBER_OF_TANGENT_SPACE_ERRORS; tangent_space_error++)
	{
		char const *name = get_tangent_space_error_name(tangent_space_error);

		error_state->set_category_generation_flags(name, FLAG(_error_report_generation_silent_bit));
	}
}

void connected_tangent_space_builder::print_error_report_summaries(void)
{
	for (long tangent_space_error = 0; tangent_space_error < NUMBER_OF_TANGENT_SPACE_ERRORS; tangent_space_error++)
	{
		char const *name = get_tangent_space_error_name(tangent_space_error);

		error_state->print_category_summary(name);
	}
}

void connected_tangent_space_builder::begin_triangle_tangent_space(void)
{
	match_assert(THIS_FILE, 618, geometry);
	match_assert(THIS_FILE, 620, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_geometry_bit));
	match_assert(THIS_FILE, 622, !TEST_BIT(geometry->status_flags, _connected_geometry_status_welded_vertices_bit));
	match_assert(THIS_FILE, 624, !TEST_BIT(geometry->status_flags, _connected_geometry_status_built_vertex_tangent_space_bit));
	match_assert(THIS_FILE, 626, !TEST_BIT(geometry->status_flags, _connected_geometry_status_built_triangle_tangent_space_bit));

	csmemset(&diagnostics, 0, sizeof(diagnostics));
}

void connected_tangent_space_builder::end_triangle_tangent_space(void)
{
	match_assert(THIS_FILE, 636, geometry);

	SET_FLAG(geometry->status_flags, _connected_geometry_status_built_triangle_tangent_space_bit, true);
}

void connected_tangent_space_builder::begin_vertex_tangent_space(void)
{
	match_assert(THIS_FILE, 645, geometry);
	match_assert(THIS_FILE, 647, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_geometry_bit));
	match_assert(THIS_FILE, 649, TEST_BIT(geometry->status_flags, _connected_geometry_status_welded_vertices_bit));
	match_assert(THIS_FILE, 651, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_triangle_tangent_space_bit));
	match_assert(THIS_FILE, 653, !TEST_BIT(geometry->status_flags, _connected_geometry_status_built_vertex_tangent_space_bit));

	geometry->remove_section_status_relation(FLAG(_connected_geometry_status_vertices_sorted_by_section_bit));
}

void connected_tangent_space_builder::end_vertex_tangent_space(void)
{
	match_assert(THIS_FILE, 663, geometry);

	SET_FLAG(geometry->status_flags, _connected_geometry_status_built_vertex_tangent_space_bit, true);

	if (verbose)
	{
		print_diagnostics();
	}
}

void connected_tangent_space_builder::print_diagnostics(void)
{
	bool success = true; // never read, also in the original; the name is a guess

	match_assert(THIS_FILE, 680, geometry);
	match_assert(THIS_FILE, 681, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_triangle_tangent_space_bit));
	match_assert(THIS_FILE, 682, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_vertex_tangent_space_bit));

	wprintf(c_string_resource(3635).c_str(),
		diagnostics.skew_tolerance,
		diagnostics.smoothing_tolerance,
		diagnostics.initial_vertex_count,
		geometry->vertices.count - diagnostics.initial_vertex_count);
	for (long tangent_space_index = 0; tangent_space_index < MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY; tangent_space_index++)
	{
		wprintf(c_string_resource(3640).c_str(),
			tangent_space_index,
			diagnostics.triangle_skew_sums[tangent_space_index] / geometry->triangles.count,
			tangent_space_index,
			diagnostics.maximum_triangle_skews[tangent_space_index]);
	}
}

/* u and v are two edges of a triangle, s and t the same edges in the texture */
long connected_tangent_space_builder::build_tangent_space_axes(real_vector3d const *u, real_vector3d const *v, real_vector2d const *s, real_vector2d const *t, long *out_error, real_vector3d *out_binormal, real_vector3d *out_tangent, bool *out_mirrored) const
{
	real_vector3d binormal;
	real_vector3d tangent;
	real determinant;
	bool degenerate = false;
	bool mirrored = false;
	bool success = true;
	real u_scale;
	real v_scale;
	real_vector3d triangle_n;
	real_vector3d tangentspace_n;

	match_assert(THIS_FILE, 721, u && v && s && t);

	determinant = s->i * t->j - s->j * t->i;
	if (fabs(determinant) < determinant_epsilon || fabs(determinant) < relative_determinant_epsilon * MAX(magnitude2d(s), magnitude2d(t)))
	{
		degenerate = true;
	}
	else
	{
		u_scale = t->j / determinant;
		v_scale = -s->j / determinant;
		scale_vector3d(u, u_scale, &binormal);
		vector_from_line3d(&binormal, v, v_scale, &binormal);

		u_scale = -t->i / determinant;
		v_scale = s->i / determinant;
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
	real_vector2d s;
	real_vector2d t;
	real_vector3d tangent_space_vector;
	bool flipped;
	real skew = 0.0f;
	bool success = false;

	match_assert(THIS_FILE, 860, texcoord_index>=0 && texcoord_index<MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX);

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
			match_assert(THIS_FILE, 885, valid_real_normal3d(&binormal));
			match_assert(THIS_FILE, 886, valid_real_normal3d(&tangent));

			skew = PIN(dot_product3d(&binormal, &tangent), -1.0f, 1.0f);
			if (fabs(skew) > maximum_skew && tangent_space_type == _connected_tangent_space_type_2d)
			{
				*out_error = _tangent_space_error_triangle_exceeded_skew_tolerance;
			}

			switch (tangent_space_type)
			{
				case _connected_tangent_space_type_none:
					match_assert(THIS_FILE, 901, 0);
					break;
				case _connected_tangent_space_type_2d:
					add_vectors3d(&binormal, &tangent, &tangent_space_vector);
					break;
				case _connected_tangent_space_type_1d:
					tangent_space_vector = tangent;
					flipped = false;
					break;
				case _connected_tangent_space_type_degenerate_2d:
					match_vassert(THIS_FILE, 912, false, "unsupported tangent space type");
					break;
				case _connected_tangent_space_type_degenerate_1d:
					match_vassert(THIS_FILE, 915, false, "unsupported tangent space type");
					break;
				default:
					match_unreachable(THIS_FILE, 918);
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
	connected_vertex const *vertex = geometry->vertices.get_element(vertex_index);
	bool result = false;

	match_assert(THIS_FILE, 955, tangent_space_index>=0 && tangent_space_index<MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY);

	for (long i = 0; i < vertex->associated_triangle_designators.count; i++)
	{
		long triangle_designator = *vertex->associated_triangle_designators.get_element(i);
		long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
		long triangle_vertex = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator);
		connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
		connected_triangle_tangent_space const *tangent_space = &triangle_tangent_spaces.get_element(triangle_index)->tangent_spaces[tangent_space_index];

		match_assert(THIS_FILE, 965, triangle_vertex>=0 && triangle_vertex<k_vertices_per_triangle_count);
		match_assert(THIS_FILE, 966, tangent_space->tangent_space_type>=0 && tangent_space->tangent_space_type<NUMBER_OF_CONNECTED_TANGENT_SPACE_TYPES);

		if (tangent_space->tangent_space_type != _connected_tangent_space_type_none
			&& csmemcmp(&tangent_space->vertex_tangents[triangle_vertex], global_zero_vector3d, sizeof(*global_zero_vector3d)) != 0)
		{
			result = true;
			break;
		}
	}

	return result;
}

bool connected_tangent_space_builder::tangent_spaces_must_be_split(connected_triangle_tangent_space const *a, connected_triangle_tangent_space const *b) const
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

/* The two triangles whose tangents differ most, but first of all two that cannot share a vertex. True if the vertex has to be split between them. */
bool connected_tangent_space_builder::vertex_find_extreme_associated_triangles(long vertex_index, long tangent_space_index, real smoothing_cosine, long *const results) const
{
	connected_vertex const *vertex = geometry->vertices.get_element(vertex_index);
	long extreme_triangle_designator1 = NONE;
	long extreme_triangle_designator2 = NONE;
	real minimum_cosine = 1.0f;
	bool must_be_split = false;
	bool first = true;

	match_assert(THIS_FILE, 1014, vertex->associated_triangle_designators.count>1);
	match_assert(THIS_FILE, 1015, tangent_space_index>=0 && tangent_space_index<MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY);
	match_assert(THIS_FILE, 1016, results);

	for (long i = 0; i < vertex->associated_triangle_designators.count; i++)
	{
		long j;
		long triangle_designator1 = *vertex->associated_triangle_designators.get_element(i);
		long triangle_index1 = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator1);
		long triangle_vertex1 = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator1);
		connected_triangle const *triangle1 = geometry->triangles.get_element(triangle_index1);
		connected_triangle_tangent_space const *tangent_space1 = &triangle_tangent_spaces.get_element(triangle_index1)->tangent_spaces[tangent_space_index];

		match_assert(THIS_FILE, 1026, triangle_vertex1>=0 && triangle_vertex1<k_vertices_per_triangle_count);

		for (j = i + 1; j < vertex->associated_triangle_designators.count; j++)
		{
			long triangle_designator2 = *vertex->associated_triangle_designators.get_element(j);
			long triangle_index2 = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator2);
			long triangle_vertex2 = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator2);
			connected_triangle const *triangle2 = geometry->triangles.get_element(triangle_index2);
			connected_triangle_tangent_space const *tangent_space2 = &triangle_tangent_spaces.get_element(triangle_index2)->tangent_spaces[tangent_space_index];
			real cosine;
			bool split;

			match_assert(THIS_FILE, 1038, triangle_vertex2>=0 && triangle_vertex2<k_vertices_per_triangle_count);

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
				extreme_triangle_designator1 = triangle_designator1;
				extreme_triangle_designator2 = triangle_designator2;
				minimum_cosine = cosine;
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
	char const *name = get_tangent_space_error_name(tangent_space_error);
	char error_string[8192];
	long report_index;

	error_string[0] = '\0';
	if (tangent_space_error == _tangent_space_error_triangle_exceeded_skew_tolerance)
	{
		csnzprintf(error_string, sizeof(error_string), "triangle #%d exceeded skew tolerance by %.2f degrees", triangle_index, skew);
	}

	report_index = match_report_warning(THIS_FILE, 1095)(geometry->error_state, name, error_string);
	geometry->error_state->set_report_flags(report_index, FLAG(_error_report_tangent_space_bit) | FLAG(_error_report_non_critical_bit));
	geometry->error_add_triangle(report_index, geometry->error_state, triangle_index, global_real_argb_orange, true);
}

void connected_tangent_space_builder::error_add_vertex(long vertex_index, long tangent_space_error) const
{
	char const *name = get_tangent_space_error_name(tangent_space_error);
	long report_index = match_report_warning(THIS_FILE, 1114)(geometry->error_state, name, "");

	geometry->error_state->set_report_flags(report_index, FLAG(_error_report_tangent_space_bit) | FLAG(_error_report_non_critical_bit));
	geometry->error_add_vertex(report_index, geometry->error_state, vertex_index, 1.0f / 32.0f, global_real_argb_orange);
}

char const *connected_tangent_space_builder::get_tangent_space_error_name(long tangent_space_error) const
{
	switch (tangent_space_error)
	{
		case _tangent_space_error_triangle_degenerate_normal:
			return "triangle is collinear and has degenerate normal";
		case _tangent_space_error_triangle_degenerate_axes:
			return "triangle has degenerate tangent space axes";
		case _tangent_space_error_triangle_degenerate_combined_axis:
			return "triangle could not build combined tangent axis";
		case _tangent_space_error_vertex_degenerate_axis:
			return "vertex has degenerate tangent axis";
		case _tangent_space_error_vertex_zero_sum:
			return "vertex has zero tangent space sum";
		case _tangent_space_error_triangle_zero_length_edge:
			return "triangle has zero-length edge";
		case _tangent_space_error_triangle_zero_texture_gradient:
			return "triangle has zero texture gradient along edge";
		case _tangent_space_error_vertex_not_orthogonal:
			return "vertex could not build orthogonal tangent axis";
		case _tangent_space_error_vertex_not_orthogonal_type2:
			return "vertex could not build orthogonal tangent axis (type-2)";
		case _tangent_space_error_triangle_exceeded_skew_tolerance:
			return "triangle's tangent basis exceeded skew tolerance";
		default:
			match_unreachable(THIS_FILE, 1151);
			break;
	}

	return NULL;
}
