#ifndef __ERROR_REPORT_H__
#define __ERROR_REPORT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

#include <stdarg.h>
#include <stdio.h>

/* ---------- constants */

enum
{
	MAXIMUM_NODE_INDICES_PER_ERROR_POINT = 4,
	MAXIMUM_ERROR_REPORT_STRING_LENGTH = 8191
};

enum e_error_report_type
{
	_error_report_type_silent = 0,
	_error_report_type_comment,
	_error_report_type_warning,
	_error_report_type_error,
	NUMBER_OF_ERROR_REPORT_TYPES
};

/* error_report.flags, error_report_category.flags */
enum e_error_report_flags
{
	_error_report_rendered_bit = 0,
	_error_report_tangent_space_bit,
	_error_report_non_critical_bit,
	_error_report_lightmap_light_bit,
	_error_report_report_key_is_valid_bit,
	NUMBER_OF_ERROR_REPORT_FLAGS
};

/* error_report_category.generation_flags */
enum e_error_report_generation_flags
{
	_error_report_generation_silent_bit = 0,
	NUMBER_OF_ERROR_REPORT_GENERATION_FLAGS
};

/* ---------- macros */

/* match_report_warning(THIS_FILE, 330)(errors, "overlapping surfaces", "(surfaces %s)", surface_list); */
#define match_report_silent(file, line) error_report_location(_error_report_type_silent, file, line)
#define match_report_comment(file, line) error_report_location(_error_report_type_comment, file, line)
#define match_report_warning(file, line) error_report_location(_error_report_type_warning, file, line)
#define match_report_error(file, line) error_report_location(_error_report_type_error, file, line)

/* ---------- types */

struct error_report_point
{
	real_point3d position;
	byte node_indices[MAXIMUM_NODE_INDICES_PER_ERROR_POINT];
	real node_weights[MAXIMUM_NODE_INDICES_PER_ERROR_POINT];
};

struct error_report_vertex
{
	error_report_point point;
	real_argb_color color;
	real screen_size;
};

struct error_report_vector
{
	error_report_point point;
	real_argb_color color;
	real_vector3d normal;
	real screen_length;
};

struct error_report_line
{
	error_report_point points[2];
	real_argb_color color;
};

struct error_report_triangle
{
	error_report_point points[3];
	real_argb_color color;
};

struct error_report_quad
{
	error_report_point points[4];
	real_argb_color color;
};

struct error_report_comment
{
	tag_data text;
	error_report_point point;
	real_argb_color color;
};

struct error_report
{
	word type;
	word flags;
	tag_data text;
	char source_filename[32];
	long source_line_number;
	tag_block vertices;                              /* error_report_vertex */
	tag_block vectors;                               /* error_report_vector */
	tag_block lines;                                 /* error_report_line */
	tag_block triangles;                             /* error_report_triangle */
	tag_block quads;                                 /* error_report_quad */
	tag_block comments;                              /* error_report_comment */
	long unused1[95];
	long report_key;
	long node_index;
	real_rectangle3d bounds;
	real_argb_color color;
	long unused2[21];
};

struct error_report_category
{
	char name[256];
	word report_type;
	word flags;
	word generation_flags;
	word pad;
	long first_unprinted_report_index;
	long unused[100];
	tag_block reports;                               /* error_report */
};

/* Collects the errors that a tool finds in its input: they go to the console, and into a tag to be drawn over the geometry in the game.
A report index of NONE is the report that was added last. */
class error_report_state
{
public:
	error_report_state(bool verbose);
	~error_report_state();

	long add_report(char const *source_filename, long source_line_number, short type, char const *name, long report_key, char const *text);

	void set_category_generation_flags(char const *name, long flags);
	void set_report_flags(long report_index, long flags);
	void clear_report_category(char const *name);
	void clear();

	bool add_vertex(long report_index, real_point3d const *position, real size, real_argb_color const *color);
	bool add_vector(long report_index, real_point3d const *position, real_vector3d const *forward, real length, real_argb_color const *color);
	bool add_line(long report_index, real_point3d const *position0, real_point3d const *position1, real_argb_color const *color);
	bool add_triangle(long report_index, real_point3d const *position0, real_point3d const *position1, real_point3d const *position2, real_argb_color const *color);
	bool add_triangle_outline(long report_index, real_point3d const *position0, real_point3d const *position1, real_point3d const *position2, real_argb_color const *color);
	bool add_polygon(long report_index, real_point3d const *positions, long count, real_argb_color const *color);
	bool add_polygon_outline(long report_index, real_point3d const *positions, long count, real_argb_color const *color);
	bool add_skinned_polygon_outline(long report_index, real_point3d const *positions, long count, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real_argb_color const *color);
	bool add_skinned_bounds(long report_index, real_rectangle3d const *box, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real_argb_color const *color);
	void set_transform(real_orientation const *orientation);
	void transform_reports(real_orientation const *orientation);
#ifdef TAG_BUILD
	bool add_solid_bounds(long report_index, real_rectangle3d const *box, real_argb_color const *color);
	bool add_skinned_solid_bounds(long report_index, real_rectangle3d const *box, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real_argb_color const *color);
	bool add_bounds(long report_index, real_rectangle3d const *box, real_argb_color const *color);
#endif
	bool add_comment(long report_index, char const *text, real_point3d const *position, real_argb_color const *color);

	bool add_skinned_vertex(long report_index, real_point3d const *position, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real size, real_argb_color const *color);
	bool add_skinned_vector(long report_index, real_point3d const *position, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real_vector3d const *forward, real length, real_argb_color const *color);
	bool add_skinned_line(long report_index, real_point3d const *position0, real_point3d const *position1, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real_argb_color const *color);
	bool add_skinned_triangle(long report_index, real_point3d const *position0, real_point3d const *position1, real_point3d const *position2, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real_argb_color const *color);
	bool add_skinned_triangle_outline(long report_index, real_point3d const *position0, real_point3d const *position1, real_point3d const *position2, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real_argb_color const *color);
	bool add_skinned_polygon(long report_index, real_point3d const *positions, long count, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real_argb_color const *color);
	bool add_skinned_comment(long report_index, char const *text, real_point3d const *position, long const *node_index_array, real const *node_weight_array, long nodes_per_point, real_argb_color const *color);

	bool print_category_summary(char const *name);
	bool has_geometry() const;
	bool report_category_has_geometry(long category_index) const;
	bool report_has_geometry(long category_index, long report_index) const;

	bool write_to_tag(bool append, tag_block *out);
	bool write_to_vrml_file(char const *filename) const;

private:
	void transform_points(real_matrix4x3 const *transform, error_report_point *points, long point_count) const;
	long find_report_category(char const *name) const;
	long find_or_add_report_category(char const *name);
	error_report *get_report(long report_index);
	void set_skinned_point(error_report_point *point, long point_index, real_point3d const *position, long const *node_index_array, real const *node_weight_array, long nodes_per_point) const;
	void set_point(error_report_point *point, real_point3d const *position) const;

	void update_report_position_from_point(error_report_point const *point, long *node_index, long *point_count, real_rectangle3d *bounds);
	void update_report_color(real_argb_color const *color, long *color_count, real_argb_color *report_color);
	void compute_report_properties(error_report_category *category, long report_index);
	void update_report_category_properties(long category_index, long first_report_index);

	bool m_verbose;
#ifdef TAG_BUILD
	real_matrix4x3 m_transform;
#endif
	tag_block report_categories;                     /* error_report_category */
	long m_last_report_index;
};

class error_report_location
{
public:
	error_report_location(long type, char const *filename, long line_number) :
		m_type(type),
		m_filename(filename),
		m_line_number(line_number)
	{
	}

	long operator()(error_report_state *errors, char const *name, char const *format, ...)
	{
		char textbuf[MAXIMUM_ERROR_REPORT_STRING_LENGTH + 1];
		long report_index;
		va_list arglist;

		va_start(arglist, format);
		cvsnzprintf(textbuf, sizeof(textbuf), format, arglist);
		va_end(arglist);

		report_index = errors->add_report(m_filename, m_line_number, (short)m_type, name, NONE, textbuf);

		return report_index;
	}

	/* the same with a report key */
	long operator()(error_report_state *errors, char const *name, long report_key, char const *format, ...)
	{
		char textbuf[MAXIMUM_ERROR_REPORT_STRING_LENGTH + 1];
		long report_index;
		va_list arglist;

		va_start(arglist, format);
		cvsnzprintf(textbuf, sizeof(textbuf), format, arglist);
		va_end(arglist);

		report_index = errors->add_report(m_filename, m_line_number, (short)m_type, name, report_key, textbuf);

		return report_index;
	}

private:
	long m_type;
	char const *m_filename;
	long m_line_number;
};

/* ---------- globals */

extern tag_block_definition global_error_report_categories_block;

#endif // __ERROR_REPORT_H__
