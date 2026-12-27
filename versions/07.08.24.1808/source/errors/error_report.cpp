/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "errors/error_report.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

#include <stdio.h>
#include <string.h>

#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "..\\errors\\error_report.cpp"

enum
{
	k_vertices_per_triangle_count = 3,
	k_faces_per_box_count = 6,
	k_edges_per_box_count = 12
};

/* ---------- macros */

/* a report index holds the index of the category in its upper byte */
#define ERROR_REPORT_INDEX(category_index, report_index) (((report_index) & MASK(24)) | (((category_index) << 24) & 0xFF000000))
#define ERROR_REPORT_INDEX_GET_CATEGORY(index) (((index) & 0xFF000000) >> 24)
#define ERROR_REPORT_INDEX_GET_REPORT(index) ((index) & MASK(24))

/* ---------- code */

error_report_state::error_report_state(bool verbose)
{
	m_verbose = verbose;
	report_categories.offset_from_base_address = NONE;
	report_categories.count = 0;
	report_categories.definition = &global_error_report_categories_block;
	m_last_report_index = NONE;
	m_transform = *global_identity4x3;
}

error_report_state::~error_report_state()
{
	clear();
}

void error_report_state::set_transform(real_orientation const *orientation)
{
	matrix4x3_from_orientation(&m_transform, orientation);
}

long error_report_state::add_report(char const *source_filename, long source_line_number, short type, char const *name, long report_key, char const *text)
{
	long result = NONE;
	long category_index = find_or_add_report_category(name);

	if (category_index != NONE)
	{
		error_report_category *category = TAG_BLOCK_GET_ELEMENT(&report_categories, category_index, error_report_category);
		long report_index = tag_block_add_element(&category->reports);

		if (report_index != NONE)
		{
			error_report *report = TAG_BLOCK_GET_ELEMENT(&category->reports, report_index, error_report);

			match_assert(THIS_FILE, 196, type>=0 && type<NUMBER_OF_ERROR_REPORT_TYPES);
			report->type = type;
			report->report_key = report_key;
			SET_FLAG(report->flags, _error_report_report_key_is_valid_bit, report_key != NONE);

			if (text)
			{
				tag_data_resize(&report->text, strlen(text) + 1);
				csstrnzcpy((char *)tag_data_get_pointer(&report->text, 0, 0), text, strlen(text) + 1);
			}

			if (source_filename)
			{
				char const *last_separator = strrchr(source_filename, '\\');

				if (last_separator)
				{
					source_filename = last_separator + 1;
				}
			}

			match_assert(THIS_FILE, 217, source_filename);
			csstrnzcpy(report->source_filename, source_filename, sizeof(report->source_filename));
			report->source_line_number = source_line_number;

			if (TEST_FLAG(category->generation_flags, _error_report_generation_silent_bit))
			{
			}
			else
			{
				if (name && *name == '*')
				{
					switch (type)
					{
						case _error_report_type_silent:
							break;

						case _error_report_type_comment:
							error(_error_silent, c_string_resource(2804).c_str(), c_string_converter(text).get_wide());
							break;

						case _error_report_type_warning:
							error(_error_silent, c_string_resource(2805).c_str(), c_string_converter(text).get_wide());
							break;

						case _error_report_type_error:
							error(_error_silent, c_string_resource(2806).c_str(), c_string_converter(text).get_wide());
							break;

						default:
							match_unreachable(THIS_FILE, 255);
							break;
					}
				}
				else if (m_verbose && text && name)
				{
					switch (type)
					{
						case _error_report_type_silent:
							break;

						case _error_report_type_comment:
							error(_error_silent, c_string_resource(2807).c_str(), c_string_converter(name).get_wide(), c_string_converter(text).get_wide());
							break;

						case _error_report_type_warning:
							error(_error_silent, c_string_resource(2808).c_str(), c_string_converter(name).get_wide(), c_string_converter(text).get_wide());
							break;

						case _error_report_type_error:
							error(_error_silent, c_string_resource(2809).c_str(), c_string_converter(name).get_wide(), c_string_converter(text).get_wide());
							break;

						default:
							match_unreachable(THIS_FILE, 286);
							break;
					}
				}
				else
				{
					switch (type)
					{
						case _error_report_type_silent:
							break;

						case _error_report_type_comment:
							error(_error_silent, c_string_resource(2804).c_str(), c_string_converter(name).get_wide());
							break;

						case _error_report_type_warning:
							error(_error_silent, c_string_resource(2805).c_str(), c_string_converter(name).get_wide());
							break;

						case _error_report_type_error:
							error(_error_silent, c_string_resource(2806).c_str(), c_string_converter(name).get_wide());
							break;

						default:
							match_unreachable(THIS_FILE, 317);
							break;
					}
				}
			}

			m_last_report_index = ERROR_REPORT_INDEX(category_index, report_index);
			result = m_last_report_index;
		}
	}

	return result;
}

long error_report_state::find_report_category(char const *name) const
{
	long category_index;

	match_assert(THIS_FILE, 344, name);

	for (category_index = 0; category_index < report_categories.count; category_index++)
	{
		error_report_category const *category = TAG_BLOCK_GET_ELEMENT(&report_categories, category_index, error_report_category);

		if (strncmp(category->name, name, sizeof(category->name)) == 0)
		{
			return category_index;
		}
	}

	return NONE;
}

long error_report_state::find_or_add_report_category(char const *name)
{
	long category_index;

	match_assert(THIS_FILE, 364, name);

	category_index = find_report_category(name);

	if (category_index == NONE)
	{
		category_index = tag_block_add_element(&report_categories);

		if (category_index != NONE)
		{
			error_report_category *category = TAG_BLOCK_GET_ELEMENT(&report_categories, category_index, error_report_category);

			csstrnzcpy(category->name, name, sizeof(category->name));
		}
		else
		{
			match_vassert(THIS_FILE, 381, false, "too many error report categories");
		}
	}

	return category_index;
}

void error_report_state::transform_points(real_matrix4x3 const *transform, error_report_point *points, long point_count) const
{
	match_assert(THIS_FILE, 399, transform && points);

	for (long point_index = 0; point_index < point_count; point_index++)
	{
		error_report_point *point = &points[point_index];

		matrix4x3_transform_point(transform, &point->position, &point->position);
	}
}

/* moves everything that has been added so far; the color and the normals stay */
void error_report_state::transform_reports(real_orientation const *orientation)
{
	long category_index;
	real_matrix4x3 transform;

	match_assert(THIS_FILE, 412, orientation);

	matrix4x3_from_orientation(&transform, orientation);

	for (category_index = 0; category_index < report_categories.count; category_index++)
	{
		error_report_category *category = TAG_BLOCK_GET_ELEMENT(&report_categories, category_index, error_report_category);

		for (long report_index = 0; report_index < category->reports.count; report_index++)
		{
			error_report *report = TAG_BLOCK_GET_ELEMENT(&category->reports, report_index, error_report);

			if (report_has_geometry(category_index, report_index))
			{
				long i;

				for (i = 0; i < report->vertices.count; i++)
				{
					error_report_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&report->vertices, i, error_report_vertex);

					transform_points(&transform, &vertex->point, 1);
				}

				for (i = 0; i < report->vectors.count; i++)
				{
					error_report_vector *vector = TAG_BLOCK_GET_ELEMENT(&report->vectors, i, error_report_vector);

					transform_points(&transform, &vector->point, 1);
				}

				for (i = 0; i < report->lines.count; i++)
				{
					error_report_line *line = TAG_BLOCK_GET_ELEMENT(&report->lines, i, error_report_line);

					transform_points(&transform, line->points, NUMBEROF(line->points));
				}

				for (i = 0; i < report->triangles.count; i++)
				{
					error_report_triangle *triangle = TAG_BLOCK_GET_ELEMENT(&report->triangles, i, error_report_triangle);

					transform_points(&transform, triangle->points, NUMBEROF(triangle->points));
				}

				for (i = 0; i < report->quads.count; i++)
				{
					error_report_quad *quad = TAG_BLOCK_GET_ELEMENT(&report->quads, i, error_report_quad);

					transform_points(&transform, quad->points, NUMBEROF(quad->points));
				}
			}
		}
	}
}

void error_report_state::set_category_generation_flags(char const *name, long flags)
{
	long category_index = find_or_add_report_category(name);

	if (category_index != NONE)
	{
		error_report_category *category = TAG_BLOCK_GET_ELEMENT(&report_categories, category_index, error_report_category);

		category->generation_flags |= flags;
	}
}

void error_report_state::set_report_flags(long report_index, long flags)
{
	if (report_index != NONE)
	{
		long category_index = ERROR_REPORT_INDEX_GET_CATEGORY(report_index);
		long category_report_index = ERROR_REPORT_INDEX_GET_REPORT(report_index);
		error_report *report = TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&report_categories, category_index, error_report_category)->reports, category_report_index, error_report);

		report->flags |= flags;
	}
}

error_report *error_report_state::get_report(long report_index)
{
	error_report *report = NULL;

	if (report_index == NONE)
	{
		report_index = m_last_report_index;
	}
	else
	{
		m_last_report_index = report_index;
	}

	if (report_index != NONE)
	{
		long category_index = ERROR_REPORT_INDEX_GET_CATEGORY(report_index);
		long category_report_index = ERROR_REPORT_INDEX_GET_REPORT(report_index);

		report = TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&report_categories, category_index, error_report_category)->reports, category_report_index, error_report);
	}

	return report;
}

bool error_report_state::add_vertex(long report_index, real_point3d const *position, real size, real_argb_color const *color)
{
	return add_skinned_vertex(report_index, position, NULL, NULL, NONE, size, color);
}

bool error_report_state::add_skinned_vertex(long report_index, real_point3d const *position, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real size, real_argb_color const *color)
{
	bool success = true;
	error_report *report = get_report(report_index);

	match_assert(THIS_FILE, 578, position);
	match_assert(THIS_FILE, 579, size>0.0f);

	if (report)
	{
		long first_line_index = report->lines.count;

		if (tag_block_resize(&report->lines, report->lines.count + 3))
		{
			long axis;

			if (!color)
			{
				color = global_real_argb_white;
			}

			for (axis = _x; axis <= _z; axis++)
			{
				error_report_line *line = TAG_BLOCK_GET_ELEMENT(&report->lines, first_line_index + axis, error_report_line);
				real_point3d p0 = *position;
				real_point3d p1;

				p0.n[axis] -= size;
				p1 = *position;
				p1.n[axis] += size;

				set_skinned_point(&line->points[0], 0, &p0, node_index_array, node_weight_array, nodes_per_point);
				set_skinned_point(&line->points[1], 0, &p1, node_index_array, node_weight_array, nodes_per_point);
				line->color = *color;
			}
		}
		else
		{
			error(_error_silent, c_string_resource(2810).c_str());
			success = false;
		}
	}

	return success;
}

bool error_report_state::add_vector(long report_index, real_point3d const *position, real_vector3d const *forward, real length, real_argb_color const *color)
{
	return add_skinned_vector(report_index, position, NULL, NULL, NONE, forward, length, color);
}

bool error_report_state::add_skinned_vector(long report_index, real_point3d const *position, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real_vector3d const *forward, real length, real_argb_color const *color)
{
	bool success = true;
	error_report *report = get_report(report_index);

	match_assert(THIS_FILE, 632, position);
	match_assert(THIS_FILE, 633, forward);
	match_assert(THIS_FILE, 634, length>0.0f);

	if (report)
	{
		long line_index = tag_block_add_element(&report->lines);

		if (line_index != NONE)
		{
			error_report_line *line = TAG_BLOCK_GET_ELEMENT(&report->lines, line_index, error_report_line);
			real_point3d p;

			point_from_line3d(position, forward, length, &p);
			set_skinned_point(&line->points[0], 0, position, node_index_array, node_weight_array, nodes_per_point);
			set_skinned_point(&line->points[1], 0, &p, node_index_array, node_weight_array, nodes_per_point);
			line->color = *color;
		}
		else
		{
			error(_error_silent, c_string_resource(2811).c_str());
			success = false;
		}
	}

	return success;
}

bool error_report_state::add_triangle(long report_index, real_point3d const *position0, real_point3d const *position1, real_point3d const *position2, real_argb_color const *color)
{
	return add_skinned_triangle(report_index, position0, position1, position2, NULL, NULL, NONE, color);
}

bool error_report_state::add_triangle_outline(long report_index, real_point3d const *position0, real_point3d const *position1, real_point3d const *position2, real_argb_color const *color)
{
	return add_skinned_triangle_outline(report_index, position0, position1, position2, NULL, NULL, NONE, color);
}

bool error_report_state::add_line(long report_index, real_point3d const *position0, real_point3d const *position1, real_argb_color const *color)
{
	return add_skinned_line(report_index, position0, position1, NULL, NULL, NONE, color);
}

bool error_report_state::add_skinned_line(long report_index, real_point3d const *position0, real_point3d const *position1, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real_argb_color const *color)
{
	bool success = true;
	error_report *report = get_report(report_index);

	match_assert(THIS_FILE, 679, position0);
	match_assert(THIS_FILE, 680, position1);

	if (report)
	{
		long line_index = tag_block_add_element(&report->lines);

		if (line_index != NONE)
		{
			error_report_line *line = TAG_BLOCK_GET_ELEMENT(&report->lines, line_index, error_report_line);

			set_skinned_point(&line->points[0], 0, position0, node_index_array, node_weight_array, nodes_per_point);
			set_skinned_point(&line->points[1], 1, position1, node_index_array, node_weight_array, nodes_per_point);
			line->color = *(color ? color : global_real_argb_white);
		}
		else
		{
			error(_error_silent, c_string_resource(2812).c_str());
			success = false;
		}
	}

	return success;
}

bool error_report_state::add_skinned_triangle(long report_index, real_point3d const *position0, real_point3d const *position1, real_point3d const *position2, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real_argb_color const *color)
{
	bool success = true;
	error_report *report = get_report(report_index);

	match_assert(THIS_FILE, 722, position0);
	match_assert(THIS_FILE, 723, position1);
	match_assert(THIS_FILE, 724, position2);

	if (report)
	{
		long triangle_index = tag_block_add_element(&report->triangles);

		if (triangle_index != NONE)
		{
			error_report_triangle *triangle = TAG_BLOCK_GET_ELEMENT(&report->triangles, triangle_index, error_report_triangle);

			set_skinned_point(&triangle->points[0], 0, position0, node_index_array, node_weight_array, nodes_per_point);
			set_skinned_point(&triangle->points[1], 1, position1, node_index_array, node_weight_array, nodes_per_point);
			set_skinned_point(&triangle->points[2], 2, position2, node_index_array, node_weight_array, nodes_per_point);
			triangle->color = *(color ? color : global_real_argb_white);
		}
		else
		{
			error(_error_silent, c_string_resource(2813).c_str());
			success = false;
		}
	}

	return success;
}

bool error_report_state::add_skinned_triangle_outline(long report_index, real_point3d const *position0, real_point3d const *position1, real_point3d const *position2, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real_argb_color const *color)
{
	bool success = true;
	error_report *report = get_report(report_index);

	match_assert(THIS_FILE, 767, position0);
	match_assert(THIS_FILE, 768, position1);
	match_assert(THIS_FILE, 769, position2);

	if (report)
	{
		long line0_index = tag_block_add_element(&report->lines);
		long line1_index = tag_block_add_element(&report->lines);
		long line2_index = tag_block_add_element(&report->lines);

		if (line0_index != NONE && line1_index != NONE && line2_index != NONE)
		{
			error_report_line *line0 = TAG_BLOCK_GET_ELEMENT(&report->lines, line0_index, error_report_line);
			error_report_line *line1 = TAG_BLOCK_GET_ELEMENT(&report->lines, line1_index, error_report_line);
			error_report_line *line2 = TAG_BLOCK_GET_ELEMENT(&report->lines, line2_index, error_report_line);

			set_skinned_point(&line0->points[0], 0, position0, node_index_array, node_weight_array, nodes_per_point);
			set_skinned_point(&line0->points[1], 1, position1, node_index_array, node_weight_array, nodes_per_point);
			set_skinned_point(&line1->points[0], 1, position1, node_index_array, node_weight_array, nodes_per_point);
			set_skinned_point(&line1->points[1], 2, position2, node_index_array, node_weight_array, nodes_per_point);
			set_skinned_point(&line2->points[0], 2, position2, node_index_array, node_weight_array, nodes_per_point);
			set_skinned_point(&line2->points[1], 0, position0, node_index_array, node_weight_array, nodes_per_point);
			line0->color = *(color ? color : global_real_argb_white);
			line1->color = *(color ? color : global_real_argb_white);
			line2->color = *(color ? color : global_real_argb_white);
		}
		else
		{
			if (line2_index != NONE)
			{
				tag_block_delete_element(&report->lines, line2_index);
			}

			if (line1_index != NONE)
			{
				tag_block_delete_element(&report->lines, line1_index);
			}

			if (line0_index != NONE)
			{
				tag_block_delete_element(&report->lines, line0_index);
			}

			error(_error_silent, c_string_resource(2814).c_str());
			success = false;
		}
	}

	return success;
}

bool error_report_state::add_polygon(long report_index, real_point3d const *positions, long count, real_argb_color const *color)
{
	return add_skinned_polygon(report_index, positions, count, NULL, NULL, NONE, color);
}

bool error_report_state::add_skinned_polygon(long report_index, real_point3d const *positions, long count, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real_argb_color const *color)
{
	bool success = true;
	error_report *report = get_report(report_index);

	match_assert(THIS_FILE, 827, positions);
	match_assert(THIS_FILE, 828, count>=k_vertices_per_triangle_count);

	if (report)
	{
		long triangle_count = count - 2;
		long first_triangle_index = report->triangles.count;

		if (tag_block_resize(&report->triangles, report->triangles.count + triangle_count))
		{
			long i;

			if (!color)
			{
				color = global_real_argb_white;
			}

			for (i = 0; i < triangle_count; i++)
			{
				error_report_triangle *triangle = TAG_BLOCK_GET_ELEMENT(&report->triangles, first_triangle_index + i, error_report_triangle);

				set_skinned_point(&triangle->points[0], 0, &positions[0], node_index_array, node_weight_array, nodes_per_point);
				set_skinned_point(&triangle->points[1], i + 1, &positions[i + 1], node_index_array, node_weight_array, nodes_per_point);
				set_skinned_point(&triangle->points[2], i + 2, &positions[i + 2], node_index_array, node_weight_array, nodes_per_point);
				triangle->color = *color;
			}
		}
	}

	return success;
}

bool error_report_state::add_polygon_outline(long report_index, real_point3d const *positions, long count, real_argb_color const *color)
{
	return add_skinned_polygon_outline(report_index, positions, count, NULL, NULL, NONE, color);
}

bool error_report_state::add_skinned_polygon_outline(long report_index, real_point3d const *positions, long count, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real_argb_color const *color)
{
	bool success = true;
	error_report *report = get_report(report_index);

	if (report)
	{
		if (!color)
		{
			color = global_real_argb_white;
		}

		for (long i = 0; i < count; i++)
		{
			long line_index = tag_block_add_element(&report->lines);

			if (line_index != NONE)
			{
				error_report_line *line = TAG_BLOCK_GET_ELEMENT(&report->lines, line_index, error_report_line);

				set_skinned_point(&line->points[0], i, &positions[i], node_index_array, node_weight_array, nodes_per_point);
				set_skinned_point(&line->points[1], i, &positions[(i + 1) % count], node_index_array, node_weight_array, nodes_per_point);
				line->color = *color;
			}
			else
			{
				error(_error_silent, c_string_resource(2815).c_str());
				success = false;
				break;
			}
		}
	}

	return success;
}

/* the six sides of a box, two triangles each */
bool error_report_state::add_solid_bounds(long report_index, real_rectangle3d const *box, real_argb_color const *color)
{
	return add_skinned_solid_bounds(report_index, box, NULL, NULL, NONE, color);
}

bool error_report_state::add_skinned_solid_bounds(long report_index, real_rectangle3d const *box, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real_argb_color const *color)
{
	bool success = true;
	error_report *report = get_report(report_index);

	match_assert(THIS_FILE, 915, box);

	if (report)
	{
		real_point3d faces[k_faces_per_box_count][4];

		rectangle3d_build_faces(box, k_faces_per_box_count, faces);

		for (long face_index = 0; face_index < k_faces_per_box_count; face_index++)
		{
			long triangle0_index = tag_block_add_element(&report->triangles);
			long triangle1_index = tag_block_add_element(&report->triangles);

			if (triangle0_index != NONE && triangle1_index != NONE)
			{
				error_report_triangle *triangle0 = TAG_BLOCK_GET_ELEMENT(&report->triangles, triangle0_index, error_report_triangle);
				error_report_triangle *triangle1 = TAG_BLOCK_GET_ELEMENT(&report->triangles, triangle1_index, error_report_triangle);

				set_skinned_point(&triangle0->points[0], 0, &faces[face_index][0], node_index_array, node_weight_array, nodes_per_point);
				set_skinned_point(&triangle0->points[1], 0, &faces[face_index][1], node_index_array, node_weight_array, nodes_per_point);
				set_skinned_point(&triangle0->points[2], 0, &faces[face_index][2], node_index_array, node_weight_array, nodes_per_point);
				set_skinned_point(&triangle1->points[0], 0, &faces[face_index][0], node_index_array, node_weight_array, nodes_per_point);
				set_skinned_point(&triangle1->points[1], 0, &faces[face_index][2], node_index_array, node_weight_array, nodes_per_point);
				set_skinned_point(&triangle1->points[2], 0, &faces[face_index][3], node_index_array, node_weight_array, nodes_per_point);
				triangle0->color = *(color ? color : global_real_argb_white);
				triangle1->color = *(color ? color : global_real_argb_white);
			}
			else
			{
				error(_error_silent, c_string_resource(2816).c_str());
				success = false;
				break;
			}
		}
	}

	return success;
}

bool error_report_state::add_bounds(long report_index, real_rectangle3d const *box, real_argb_color const *color)
{
	return add_skinned_bounds(report_index, box, NULL, NULL, NONE, color);
}

bool error_report_state::add_skinned_bounds(long report_index, real_rectangle3d const *box, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real_argb_color const *color)
{
	bool success = true;
	error_report *report = get_report(report_index);

	match_assert(THIS_FILE, 973, box);

	if (report)
	{
		real_point3d edges[k_edges_per_box_count][2];

		rectangle3d_build_edges(box, k_edges_per_box_count, edges);

		for (long edge_index = 0; edge_index < k_edges_per_box_count; edge_index++)
		{
			long line_index = tag_block_add_element(&report->lines);

			if (line_index != NONE)
			{
				error_report_line *line = TAG_BLOCK_GET_ELEMENT(&report->lines, line_index, error_report_line);

				set_skinned_point(&line->points[0], 0, &edges[edge_index][0], node_index_array, node_weight_array, nodes_per_point);
				set_skinned_point(&line->points[1], 0, &edges[edge_index][1], node_index_array, node_weight_array, nodes_per_point);
				line->color = *(color ? color : global_real_argb_white);
			}
			else
			{
				error(_error_silent, c_string_resource(2817).c_str());
				success = false;
				break;
			}
		}
	}

	return success;
}

bool error_report_state::add_comment(long report_index, char const *text, real_point3d const *position, real_argb_color const *color)
{
	return add_skinned_comment(report_index, text, position, NULL, NULL, NONE, color);
}

bool error_report_state::add_skinned_comment(long report_index, char const *text, real_point3d const *position, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real_argb_color const *color)
{
	bool success = true;
	error_report *report = get_report(report_index);

	match_assert(THIS_FILE, 1024, text);
	match_assert(THIS_FILE, 1025, position);

	if (report)
	{
		long comment_index = tag_block_add_element(&report->comments);

		if (comment_index != NONE)
		{
			error_report_comment *comment = TAG_BLOCK_GET_ELEMENT(&report->comments, comment_index, error_report_comment);

			if (tag_data_resize(&comment->text, strlen(text) + 1))
			{
				csstrnzcpy((char *)tag_data_get_pointer(&comment->text, 0, 0), text, strlen(text) + 1);
				set_skinned_point(&comment->point, 0, position, node_index_array, node_weight_array, nodes_per_point);
				comment->color = *(color ? color : global_real_argb_white);
			}
			else
			{
				error(_error_silent, c_string_resource(2818).c_str());
				tag_block_delete_element(&report->comments, comment_index);
				success = false;
			}
		}
		else
		{
			error(_error_silent, c_string_resource(2819).c_str());
			success = false;
		}
	}

	return success;
}

void error_report_state::clear_report_category(char const *name)
{
	long category_index = find_report_category(name);

	if (category_index != NONE)
	{
		error_report_category *category = TAG_BLOCK_GET_ELEMENT(&report_categories, category_index, error_report_category);

		tag_block_resize(&category->reports, 0);
	}
}

bool error_report_state::print_category_summary(char const *name)
{
	long category_index = find_report_category(name);
	bool result = false;

	if (category_index != NONE)
	{
		error_report_category *category = TAG_BLOCK_GET_ELEMENT(&report_categories, category_index, error_report_category);

		update_report_category_properties(category_index, category->first_unprinted_report_index);

		if (category->reports.count > 0)
		{
			char const *type_name;
			bool print = true;
			long report_counts_by_type[NUMBER_OF_ERROR_REPORT_TYPES];
			long report_index;

			if (TEST_FLAG(category->flags, _error_report_non_critical_bit))
			{
				print = m_verbose;
			}

			csmemset(report_counts_by_type, 0, sizeof(report_counts_by_type));

			for (report_index = category->first_unprinted_report_index; report_index < category->reports.count; report_index++)
			{
				error_report *report = TAG_BLOCK_GET_ELEMENT(&category->reports, report_index, error_report);

				match_assert(THIS_FILE, 1132, (report->type >= 0) && (report->type < NUMBER_OF_ERROR_REPORT_TYPES));
				report_counts_by_type[report->type]++;
			}

			if (report_counts_by_type[_error_report_type_error] > 0)
			{
				type_name = "ERROR ";
			}
			else if (report_counts_by_type[_error_report_type_warning] > 0)
			{
				type_name = "WARNING ";
			}
			else if (report_counts_by_type[_error_report_type_comment] > 0)
			{
				type_name = "";
			}
			else
			{
				print = false;
			}

			if (print)
			{
				char textbuf[1024];
				bool need_separator = false;

				csnzprintf(textbuf, sizeof(textbuf), "### %s%s: reported ", type_name, category->name);

				if (report_counts_by_type[_error_report_type_error] > 0)
				{
					csnzappendf(textbuf, sizeof(textbuf), "%s%d error%s", need_separator ? ", " : "", report_counts_by_type[_error_report_type_error], report_counts_by_type[_error_report_type_error] > 1 ? "s" : "");
					need_separator = true;
				}

				if (report_counts_by_type[_error_report_type_warning] > 0)
				{
					csnzappendf(textbuf, sizeof(textbuf), "%s%d warning%s", need_separator ? ", " : "", report_counts_by_type[_error_report_type_warning], report_counts_by_type[_error_report_type_warning] > 1 ? "s" : "");
					need_separator = true;
				}

				if (report_counts_by_type[_error_report_type_comment] > 0)
				{
					csnzappendf(textbuf, sizeof(textbuf), "%s%d comment%s", need_separator ? ", " : "", report_counts_by_type[_error_report_type_comment], report_counts_by_type[_error_report_type_comment] > 1 ? "s" : "");
					need_separator = true;
				}

				error(_error_silent, textbuf);
				result = true;
			}
		}

		category->first_unprinted_report_index = category->reports.count;
	}

	return result;
}

void error_report_state::update_report_position_from_point(error_report_point const *point, long *node_index, long *point_count, real_rectangle3d *bounds)
{
	if (*node_index == NONE && point->node_indices[0] != NONE)
	{
		*node_index = point->node_indices[0];
	}

	bounds->x0 = MIN(bounds->x0, point->position.x);
	bounds->x1 = MAX(bounds->x1, point->position.x);
	bounds->y0 = MIN(bounds->y0, point->position.y);
	bounds->y1 = MAX(bounds->y1, point->position.y);
	bounds->z0 = MIN(bounds->z0, point->position.z);
	bounds->z1 = MAX(bounds->z1, point->position.z);
	(*point_count)++;
}

void error_report_state::update_report_color(real_argb_color const *color, long *color_count, real_argb_color *report_color)
{
	if (*color_count == 0)
	{
		report_color->rgb = color->rgb;
		report_color->alpha = 1.0f;
	}
	else if (report_color->red != color->red || report_color->green != color->green || report_color->blue != color->blue)
	{
		report_color->rgb = *global_real_rgb_white;
	}

	(*color_count)++;
}

void error_report_state::compute_report_properties(error_report_category *category, long report_index)
{
	error_report *report = TAG_BLOCK_GET_ELEMENT(&category->reports, report_index, error_report);
	long color_contributors = 0;
	long position_contributors = 0;
	long i;

	report->node_index = NONE;
	report->bounds = *global_null_rectangle3d;
	report->color = *global_real_argb_white;

	for (i = 0; i < report->lines.count; i++)
	{
		error_report_line const *line = TAG_BLOCK_GET_ELEMENT(&report->lines, i, error_report_line);

		update_report_position_from_point(&line->points[0], &report->node_index, &position_contributors, &report->bounds);
		update_report_position_from_point(&line->points[1], &report->node_index, &position_contributors, &report->bounds);
		update_report_color(&line->color, &color_contributors, &report->color);
	}

	for (i = 0; i < report->triangles.count; i++)
	{
		error_report_triangle const *triangle = TAG_BLOCK_GET_ELEMENT(&report->triangles, i, error_report_triangle);

		update_report_position_from_point(&triangle->points[0], &report->node_index, &position_contributors, &report->bounds);
		update_report_position_from_point(&triangle->points[1], &report->node_index, &position_contributors, &report->bounds);
		update_report_position_from_point(&triangle->points[2], &report->node_index, &position_contributors, &report->bounds);
		update_report_color(&triangle->color, &color_contributors, &report->color);
	}

	for (i = 0; i < report->comments.count; i++)
	{
		error_report_comment const *comment = TAG_BLOCK_GET_ELEMENT(&report->comments, i, error_report_comment);

		update_report_position_from_point(&comment->point, &report->node_index, &position_contributors, &report->bounds);
		update_report_color(&comment->color, &color_contributors, &report->color);
	}

	if (position_contributors > 0)
	{
		SET_FLAG(report->flags, _error_report_rendered_bit, true);
	}
}

void error_report_state::update_report_category_properties(long category_index, long first_report_index)
{
	error_report_category *category = TAG_BLOCK_GET_ELEMENT(&report_categories, category_index, error_report_category);
	long report_index;

	category->report_type = _error_report_type_silent;
	category->flags = 0;

	for (report_index = first_report_index; report_index < category->reports.count; report_index++)
	{
		error_report *report = TAG_BLOCK_GET_ELEMENT(&category->reports, report_index, error_report);

		compute_report_properties(category, report_index);
		category->report_type = MAX(category->report_type, report->type);
		category->flags |= report->flags;
	}
}

bool error_report_state::has_geometry() const
{
	for (long category_index = 0; category_index < report_categories.count; category_index++)
	{
		if (report_category_has_geometry(category_index))
		{
			return true;
		}
	}

	return false;
}

bool error_report_state::report_category_has_geometry(long category_index) const
{
	error_report_category const *category = TAG_BLOCK_GET_ELEMENT(&report_categories, category_index, error_report_category);

	for (long report_index = 0; report_index < category->reports.count; report_index++)
	{
		if (report_has_geometry(category_index, report_index))
		{
			return true;
		}
	}

	return false;
}

bool error_report_state::report_has_geometry(long category_index, long report_index) const
{
	error_report_category const *category = TAG_BLOCK_GET_ELEMENT(&report_categories, category_index, error_report_category);
	error_report const *report = TAG_BLOCK_GET_ELEMENT(&category->reports, report_index, error_report);

	bool has_geometry = false;

	if (report->vertices.count > 0 || report->vectors.count > 0 || report->lines.count > 0 || report->triangles.count > 0 || report->quads.count > 0)
	{
		has_geometry = true;
	}

	return has_geometry;
}

void error_report_state::clear()
{
	tag_block_resize(&report_categories, 0);
}

bool error_report_state::write_to_tag(bool append, tag_block *out)
{
	bool success = true;

	match_assert(THIS_FILE, 1372, out);
	match_assert(THIS_FILE, 1373, out->definition==report_categories.definition);

	if (!append)
	{
		tag_block_resize(out, 0);
	}

	if (report_categories.count > 0)
	{
		long out_report_category_count = out->count;

		if (tag_block_resize(out, out->count + report_categories.count))
		{
			long category_index;

			for (category_index = 0; category_index < report_categories.count; category_index++)
			{
				error_report_category *category = TAG_BLOCK_GET_ELEMENT(&report_categories, category_index, error_report_category);

				update_report_category_properties(category_index, 0);

				if (category->reports.count > 0)
				{
					duplicate_recursive_tag_block(&report_categories, category_index, out, out_report_category_count++);
				}
			}

			match_assert(THIS_FILE, 1400, out_report_category_count<=out->count);
			tag_block_resize(out, out_report_category_count);
		}
		else
		{
			error(_error_silent, c_string_resource(2820).c_str());
			success = false;
		}
	}

	return success;
}

/* ---------- private code */

void error_report_state::set_skinned_point(error_report_point *point, long point_index, real_point3d const *position, long const *node_index_array, real const *node_weight_array, long nodes_per_point) const
{
	long const *node_indices;
	real const *node_weights;
	long i;

	match_assert(THIS_FILE, 1481, point_index>=0);

	if (node_index_array && node_weight_array && nodes_per_point > 0)
	{
		match_assert(THIS_FILE, 1485, nodes_per_point<=MAXIMUM_NODE_INDICES_PER_ERROR_POINT);

		node_indices = &node_index_array[point_index * nodes_per_point];
		node_weights = &node_weight_array[point_index * nodes_per_point];
	}
	else
	{
		match_assert(THIS_FILE, 1492, !node_index_array && !node_weight_array);
		match_assert(THIS_FILE, 1493, nodes_per_point==0 || nodes_per_point==NONE);

		node_indices = NULL;
		node_weights = NULL;
	}

	matrix4x3_transform_point(&m_transform, position, &point->position);
	csmemset(point->node_indices, 0, sizeof(point->node_indices));
	csmemset(point->node_weights, 0, sizeof(point->node_weights));

	for (i = 0; i < nodes_per_point; i++)
	{
		point->node_indices[i] = (byte)node_indices[i];
		point->node_weights[i] = node_weights[i];
	}
}

/* nobody calls it; the name is a guess */
void error_report_state::set_point(error_report_point *point, real_point3d const *position) const
{
	set_skinned_point(point, 0, position, NULL, NULL, 0);
}
