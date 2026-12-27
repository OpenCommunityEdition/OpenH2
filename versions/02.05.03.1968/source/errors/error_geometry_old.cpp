/* ---------- headers */

#include "cseries/cseries.h"
#include "errors/error_geometry_old.h"
#include "math/color_math.h"
#include "math/real_math.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\errors\\error_geometry_old.cpp"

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

	strncpy(error_geometry_file_name, name, MAXIMUM_ERROR_GEOMETRY_NAME_LENGTH);
	error_geometry_file_name[MAXIMUM_ERROR_GEOMETRY_NAME_LENGTH] = '\0';
	strcat(error_geometry_file_name, ERROR_GEOMETRY_FILE_EXTENSION);

	if (file_open)
	{
		error_geometry_initialize();
	}
}

/* tool never calls the functions below: the variables and VRML texts they use are in its executable, but the names
	and the rest of the code are inferred */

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

void error_geometry_named_point_list(char const *name, long point_count, real_point3d const *points, real_argb_color const *colors)
{
	match_assert(THIS_FILE, 283, point_count>0);
	match_assert(THIS_FILE, 284, points);
	match_assert(THIS_FILE, 285, colors);

	if (error_geometry_file_is_open())
	{
		long color_index;
		long point_index;

		if (name)
		{
			fprintf(error_geometry_file, "Shape\n{\n\tgeometry DEF %s PointSet\n\t{\n\t\tcolor Color\n\t\t{\n\t\t\tcolor\n\t\t\t[\n", name);
		}
		else
		{
			fprintf(error_geometry_file, "Shape\n{\n\tgeometry PointSet\n\t{\n\t\tcolor Color\n\t\t{\n\t\t\tcolor\n\t\t\t[\n");
		}

		for (color_index = 0; color_index < point_count; color_index++)
		{
			fprintf(error_geometry_file, "\t\t\t\t%f %f %f%s\n",
				colors[color_index].red,
				colors[color_index].green,
				colors[color_index].blue,
				color_index < point_count - 1 ? "," : "");
		}

		fprintf(error_geometry_file, "\t\t\t]\n\t\t}\n\t\tcoord Coordinate\n\t\t{\n\t\t\tpoint\n\t\t\t[\n");

		for (point_index = 0; point_index < point_count; point_index++)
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
		error_geometry_file = fopen(error_geometry_file_name, "w");

		if (error_geometry_file)
		{
			fprintf(error_geometry_file, "#VRML V2.0 utf8\n\n");
			fflush(error_geometry_file);
		}
	}

	return error_geometry_file != NULL;
}

void error_geometry_line_list(long line_count, real_point3d const *points, real_argb_color const *colors)
{
	match_assert(THIS_FILE, 389, line_count>0);
	match_assert(THIS_FILE, 390, points);
	match_assert(THIS_FILE, 391, colors);

	if (error_geometry_file_is_open())
	{
		long color_index;
		long line_index;

		fprintf(error_geometry_file, "Shape\n{\n\tgeometry IndexedLineSet\n\t{\n\t\tcolorPerVertex FALSE\n\t\tcolor Color\n\t\t{\n\t\t\tcolor\n\t\t\t[\n");

		for (color_index = 0; color_index < line_count; color_index++)
		{
			fprintf(error_geometry_file, "\t\t\t\t%f %f %f%s\n",
				colors[color_index].red,
				colors[color_index].green,
				colors[color_index].blue,
				color_index < line_count - 1 ? "," : "");
		}

		fprintf(error_geometry_file, "\t\t\t]\n\t\t}\n\t\tcoord Coordinate\n\t\t{\n\t\t\tpoint\n\t\t\t[\n");

		for (line_index = 0; line_index < line_count; line_index++)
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

		for (line_index = 0; line_index < line_count; line_index++)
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
