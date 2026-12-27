#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "errors/error_geometry_old.h"
#include "math/color_math.h"
#include "math/real_math.h"

#include <stdarg.h>
#include <stdio.h>

extern "C" __declspec(dllimport) int remove(char const *path);
extern "C" __declspec(dllimport) int fflush(FILE *file);

extern "C" unsigned __int64 *__local_stdio_printf_options(void);
extern "C" __declspec(dllimport) int __stdio_common_vfprintf(unsigned __int64 options, FILE *file, char const *format, void *locale, va_list arguments);

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\errors\\error_geometry_old.cpp"

#define ERROR_GEOMETRY_FILE_EXTENSION ".wrl"
#define MAXIMUM_ERROR_GEOMETRY_NAME_LENGTH (sizeof(error_geometry_file_name) - sizeof(ERROR_GEOMETRY_FILE_EXTENSION))

/* ---------- prototypes */

static bool error_geometry_file_is_open(void);

/* ---------- globals */

static FILE *error_geometry_file = NULL;

static char error_geometry_file_name[64] = "debug.wrl";

static real_matrix4x3 error_geometry_transform =
{
	1.0f,
	{
		1.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f,
		0.0f, 0.0f, 1.0f,
		0.0f, 0.0f, 0.0f
	}
};

static real error_geometry_scale = 100.0f;

/* ---------- code */

void error_geometry_initialize(void)
{
	match_assert(THIS_FILE, 200, error_geometry_file==NULL);

	remove(error_geometry_file_name);
}

void error_geometry_dispose(void)
{
	if (error_geometry_file)
	{
		fclose(error_geometry_file);
		error_geometry_file = NULL;
	}
}

void error_geometry_set_name(char const *name)
{
	bool file_open = error_geometry_file != NULL;

	match_assert(THIS_FILE, 224, name);

	if (file_open)
	{
		error_geometry_dispose();
	}

	csstrnzcpy(error_geometry_file_name, name, MAXIMUM_ERROR_GEOMETRY_NAME_LENGTH);
	csstrnzcat(error_geometry_file_name, ERROR_GEOMETRY_FILE_EXTENSION, sizeof(error_geometry_file_name));

	if (file_open)
	{
		error_geometry_initialize();
	}
}

void error_geometry_set_transform(real_matrix4x3 const *matrix)
{
	match_assert(THIS_FILE, 239, matrix);
	match_assert_valid_real_matrix4x3(THIS_FILE, 240, matrix);

	error_geometry_transform = *matrix;
}

void error_geometry_set_scale(real scale)
{
	match_assert_valid_real(THIS_FILE, 250, scale);

	error_geometry_scale = scale;
}

void error_geometry_point(real_point3d const *point, real_argb_color const *color)
{
	error_geometry_point_list(1, point, color);
}

void error_geometry_point_list(long point_count, real_point3d const *points, real_argb_color const *colors)
{
	error_geometry_named_point_list(NULL, point_count, points, colors);
}

void error_geometry_named_point_list(char const *name, long point_count, real_point3d const *points, real_argb_color const *colors)
{
	match_assert(THIS_FILE, 283, point_count>0);
	match_assert(THIS_FILE, 284, points);
	match_assert(THIS_FILE, 285, colors);

	if (error_geometry_file_is_open())
	{
		if (name)
		{
			fprintf(error_geometry_file, "Shape\n{\n\tgeometry DEF %s PointSet\n\t{\n\t\tcolor Color\n\t\t{\n\t\t\tcolor\n\t\t\t[\n", name);
		}
		else
		{
			fprintf(error_geometry_file, "Shape\n{\n\tgeometry PointSet\n\t{\n\t\tcolor Color\n\t\t{\n\t\t\tcolor\n\t\t\t[\n");
		}

		for (long color_index = 0; color_index < point_count; color_index++)
		{
			fprintf(error_geometry_file, "\t\t\t\t%f %f %f%s\n",
				colors[color_index].red,
				colors[color_index].green,
				colors[color_index].blue,
				color_index < point_count - 1 ? "," : "");
		}

		fprintf(error_geometry_file, "\t\t\t]\n\t\t}\n\t\tcoord Coordinate\n\t\t{\n\t\t\tpoint\n\t\t\t[\n");

		for (long point_index = 0; point_index < point_count; point_index++)
		{
			real_point3d p;

			matrix4x3_transform_point(&error_geometry_transform, &points[point_index], &p);
			fprintf(error_geometry_file, "\t\t\t\t%f %f %f%s\n",
				p.x * error_geometry_scale,
				p.y * error_geometry_scale,
				p.z * error_geometry_scale,
				point_index < point_count - 1 ? "," : "");
		}

		fprintf(error_geometry_file, "\t\t\t]\n\t\t}\n\t}\n}\n");
		fflush(error_geometry_file);
	}
}

static bool error_geometry_file_is_open(void)
{
	if (!error_geometry_file)
	{
		fopen_s(&error_geometry_file, error_geometry_file_name, "w");

		if (error_geometry_file)
		{
			fprintf(error_geometry_file, "#VRML V2.0 utf8\n\n");
			fflush(error_geometry_file);
		}
	}

	return error_geometry_file != NULL;
}

void error_geometry_line(real_point3d const *p0, real_point3d const *p1, real_argb_color const *color)
{
	real_point3d points[2];

	match_assert(THIS_FILE, 370, p0);
	match_assert(THIS_FILE, 371, p1);

	points[0] = *p0;
	points[1] = *p1;

	error_geometry_line_list(1, points, color);
}

void error_geometry_line_list(long line_count, real_point3d const *points, real_argb_color const *colors)
{
	match_assert(THIS_FILE, 389, line_count>0);
	match_assert(THIS_FILE, 390, points);
	match_assert(THIS_FILE, 391, colors);

	if (error_geometry_file_is_open())
	{
		fprintf(error_geometry_file, "Shape\n{\n\tgeometry IndexedLineSet\n\t{\n\t\tcolorPerVertex FALSE\n\t\tcolor Color\n\t\t{\n\t\t\tcolor\n\t\t\t[\n");

		for (long color_index = 0; color_index < line_count; color_index++)
		{
			fprintf(error_geometry_file, "\t\t\t\t%f %f %f%s\n",
				colors[color_index].red,
				colors[color_index].green,
				colors[color_index].blue,
				color_index < line_count - 1 ? "," : "");
		}

		fprintf(error_geometry_file, "\t\t\t]\n\t\t}\n\t\tcoord Coordinate\n\t\t{\n\t\t\tpoint\n\t\t\t[\n");

		for (long line_index = 0; line_index < line_count; line_index++)
		{
			real_point3d p0;
			real_point3d p1;

			matrix4x3_transform_point(&error_geometry_transform, &points[2 * line_index], &p0);
			matrix4x3_transform_point(&error_geometry_transform, &points[2 * line_index + 1], &p1);
			fprintf(error_geometry_file, "\t\t\t\t%f %f %f, %f %f %f%s\n",
				p0.x * error_geometry_scale,
				p0.y * error_geometry_scale,
				p0.z * error_geometry_scale,
				p1.x * error_geometry_scale,
				p1.y * error_geometry_scale,
				p1.z * error_geometry_scale,
				line_index < line_count - 1 ? "," : "");
		}

		fprintf(error_geometry_file, "\t\t\t]\n\t\t}\n\t\tcoordIndex\n\t\t[\n");

		for (long line_index = 0; line_index < line_count; line_index++)
		{
			fprintf(error_geometry_file, "\t\t\t%d %d -1%s\n",
				2 * line_index,
				2 * line_index + 1,
				line_index < line_count - 1 ? "," : "");
		}

		fprintf(error_geometry_file, "\t\t]\n\t}\n}\n");
		fflush(error_geometry_file);
	}
}

void error_geometry_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_argb_color const *color)
{
	real_point3d points[3];

	match_assert(THIS_FILE, 482, p0);
	match_assert(THIS_FILE, 483, p1);
	match_assert(THIS_FILE, 484, p2);

	points[0] = *p0;
	points[1] = *p1;
	points[2] = *p2;

	error_geometry_polygon(3, points, color);
}

void error_geometry_polygon(long point_count, real_point3d const *points, real_argb_color const *color)
{
	error_geometry_named_polygon(NULL, point_count, points, color);
}

void error_geometry_named_polygon(char const *name, long point_count, real_point3d const *points, real_argb_color const *color)
{
	match_assert(THIS_FILE, 514, point_count>=3);
	match_assert(THIS_FILE, 515, points);
	match_assert(THIS_FILE, 516, color);

	if (error_geometry_file_is_open())
	{
		if (name)
		{
			fprintf(error_geometry_file, "Shape\n{\n\tgeometry DEF %s IndexedFaceSet\n\t{\n\t\tcolorPerVertex FALSE\n\t\tcolor Color\n\t\t{\n\t\t\tcolor\n\t\t\t[\n", name);
		}
		else
		{
			fprintf(error_geometry_file, "Shape\n{\n\tgeometry IndexedFaceSet\n\t{\n\t\tcolorPerVertex FALSE\n\t\tcolor Color\n\t\t{\n\t\t\tcolor\n\t\t\t[\n");
		}

		fprintf(error_geometry_file, "\t\t\t\t%f %f %f\n", color->red, color->green, color->blue);
		fprintf(error_geometry_file, "\t\t\t]\n\t\t}\n\t\tcoord Coordinate\n\t\t{\n\t\t\tpoint\n\t\t\t[\n\t\t\t\t");

		for (long point_index = 0; point_index < point_count; point_index++)
		{
			real_point3d p;

			matrix4x3_transform_point(&error_geometry_transform, &points[point_index], &p);
			fprintf(error_geometry_file, "%f %f %f%s",
				p.x * error_geometry_scale,
				p.y * error_geometry_scale,
				p.z * error_geometry_scale,
				point_index < point_count - 1 ? ", " : "");
		}

		fprintf(error_geometry_file, "\n\t\t\t]\n\t\t}\n\t\tcoordIndex\n\t\t[\n\t\t\t");

		for (long point_index = 0; point_index < point_count; point_index++)
		{
			fprintf(error_geometry_file, "%d, ", point_index);
		}

		fprintf(error_geometry_file, "-1\n\t\t]\n\t}\n}\n");
		fflush(error_geometry_file);
	}
}

void error_geometry_polygon_list(long polygon_count, long const *point_counts, real_point3d const *points, real_argb_color const *colors)
{
	match_assert(THIS_FILE, 619, polygon_count>0);
	match_assert(THIS_FILE, 620, point_counts);
	match_assert(THIS_FILE, 621, points);
	match_assert(THIS_FILE, 622, colors);

	if (error_geometry_file_is_open())
	{
		fprintf(error_geometry_file, "Shape\n{\n\tgeometry IndexedFaceSet\n\t{\n\t\tcolorPerVertex FALSE\n\t\tcolor Color\n\t\t{\n\t\t\tcolor\n\t\t\t[\n");

		for (long color_index = 0; color_index < polygon_count; color_index++)
		{
			fprintf(error_geometry_file, "\t\t\t\t%f %f %f%s\n",
				colors[color_index].red,
				colors[color_index].green,
				colors[color_index].blue,
				color_index < polygon_count - 1 ? "," : "");
		}

		fprintf(error_geometry_file, "\t\t\t]\n\t\t}\n\t\tcoord Coordinate\n\t\t{\n\t\t\tpoint\n\t\t\t[\n");

		/* BUG: the index goes up first, so this adds the size of the next polygon and reads past the last one. */
		for (long polygon_index = 0, base_point_index = 0;
			polygon_index < polygon_count;
			polygon_index++, base_point_index += point_counts[polygon_index])
		{
			match_assert(THIS_FILE, 666, point_counts[polygon_index]>=3);

			fprintf(error_geometry_file, "\t\t\t\t");

			for (long point_index = 0; point_index < point_counts[polygon_index]; point_index++)
			{
				real_point3d p;

				matrix4x3_transform_point(&error_geometry_transform, &points[base_point_index + point_index], &p);
				fprintf(error_geometry_file, "%f %f %f%s",
					p.x * error_geometry_scale,
					p.y * error_geometry_scale,
					p.z * error_geometry_scale,
					point_index < point_counts[polygon_index] - 1 ? ", " : "");
			}

			fprintf(error_geometry_file, "%s\n", polygon_index < polygon_count - 1 ? "," : "");
		}

		fprintf(error_geometry_file, "\t\t\t]\n\t\t}\n\t\tcoordIndex\n\t\t[\n");

		for (long polygon_index = 0, base_point_index = 0;
			polygon_index < polygon_count;
			polygon_index++, base_point_index += point_counts[polygon_index])
		{
			match_assert(THIS_FILE, 703, point_counts[polygon_index]>=3);

			fprintf(error_geometry_file, "\t\t\t");

			for (long point_index = 0; point_index < point_counts[polygon_index]; point_index++)
			{
				fprintf(error_geometry_file, "%d, ", base_point_index + point_index);
			}

			fprintf(error_geometry_file, "-1%s\n", polygon_index < polygon_count - 1 ? "," : "");
		}

		fprintf(error_geometry_file, "\t\t]\n\t}\n}\n");
		fflush(error_geometry_file);
	}
}

void error_geometry_comment(char const *format, ...)
{
	match_assert(THIS_FILE, 793, format);

	if (error_geometry_file_is_open())
	{
		va_list arguments;

		fprintf(error_geometry_file, "#");
		va_start(arguments, format);
		unsigned __int64 options = *__local_stdio_printf_options();
		__stdio_common_vfprintf(options, error_geometry_file, format, NULL, arguments);
		va_end(arguments);
		fprintf(error_geometry_file, "\n");
		fflush(error_geometry_file);
	}
}
