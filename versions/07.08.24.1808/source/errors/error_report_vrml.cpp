/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_errors.h"
#include "errors/error_report.h"
#include "tag_files/tag_groups.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define k_vrml_units_per_world_unit 100.0f

/* ---------- macros */

/* the elements of a list are separated by commas */
#define VRML_SEPARATOR(index, count) ((index) < (count) - 1 ? "," : "")

/* ---------- prototypes */

static void write_vrml_file_vertices(FILE *file, error_report_category const *category, error_report const *report);
static void write_vrml_file_vectors(FILE *file, error_report_category const *category, error_report const *report);
static void write_vrml_file_lines(FILE *file, error_report_category const *category, error_report const *report);
static void write_vrml_file_triangles(FILE *file, error_report_category const *category, error_report const *report);
static void write_vrml_file_quads(FILE *file, error_report_category const *category, error_report const *report);

/* ---------- code */

bool error_report_state::write_to_vrml_file(char const *name) const
{
	long pass_index;
	bool success = true;

	if (!name || strlen(name) == 0)
	{
		name = "errors";
	}

	/* the errors, then those that are not critical */
	for (pass_index = 0; pass_index < 2; pass_index++)
	{
		long report_count = 0;

		for (long category_index = 0; category_index < report_categories.count; category_index++)
		{
			error_report_category const *category = TAG_BLOCK_GET_ELEMENT(&report_categories, category_index, error_report_category);

			for (long report_index = 0; report_index < category->reports.count; report_index++)
			{
				error_report const *report = TAG_BLOCK_GET_ELEMENT(&category->reports, report_index, error_report);

				long report_pass_index = TEST_FLAG(report->flags, _error_report_non_critical_bit);

				if (report_pass_index == pass_index && report_has_geometry(category_index, report_index))
				{
					report_count++;
				}
			}
		}

		if (report_count > 0)
		{
			FILE *vrml_file;
			char filename[256];
			char *extension;

			csstrnzcpy(filename, name, sizeof(filename));
			extension = strrchr(filename, '.');
			if (extension)
			{
				*extension = 0;
			}
			if (pass_index == 1)
			{
				csstrnzcat(filename, "_warnings", sizeof(filename));
			}
			csstrnzcat(filename, ".wrl", sizeof(filename));

			if (fopen_s(&vrml_file, filename, "w") == 0)
			{
				fprintf(vrml_file, "#VRML V2.0 utf8\n\n");

				for (long category_index = 0; category_index < report_categories.count; category_index++)
				{
					error_report_category const *category = TAG_BLOCK_GET_ELEMENT(&report_categories, category_index, error_report_category);

					for (long report_index = 0; report_index < category->reports.count; report_index++)
					{
						error_report const *report = TAG_BLOCK_GET_ELEMENT(&category->reports, report_index, error_report);

						long report_pass_index = TEST_FLAG(report->flags, _error_report_non_critical_bit);

						if (report_pass_index == pass_index && report_has_geometry(category_index, report_index))
						{
							if (report->vertices.count > 0)
							{
								write_vrml_file_vertices(vrml_file, category, report);
							}

							if (report->vectors.count > 0)
							{
								write_vrml_file_vectors(vrml_file, category, report);
							}

							if (report->lines.count > 0)
							{
								write_vrml_file_lines(vrml_file, category, report);
							}

							if (report->triangles.count > 0)
							{
								write_vrml_file_triangles(vrml_file, category, report);
							}

							if (report->quads.count > 0)
							{
								write_vrml_file_quads(vrml_file, category, report);
							}
						}
					}
				}

				fclose(vrml_file);
			}
			else
			{
				error(_error_silent, c_string_resource(2823).c_str(), c_string_converter(filename).get_wide());
				success = false;
			}
		}
	}

	return success;
}

/* ---------- private code */

static void write_vrml_file_vertices(FILE *file, error_report_category const *category, error_report const *report)
{
	long i;

	fprintf(file, "Shape\n{\n\tgeometry DEF \"%s\" PointSet\n\t{\n\t\tcolor Color\n\t\t{\n\t\t\tcolor\n\t\t\t[\n", category->name);

	for (i = 0; i < report->vertices.count; i++)
	{
		real_argb_color const *color = &TAG_BLOCK_GET_ELEMENT(&report->vertices, i, error_report_vertex)->color;

		fprintf(file, "\t\t\t\t%f %f %f%s\n", color->red, color->green, color->blue, VRML_SEPARATOR(i, report->vertices.count));
	}

	fprintf(file, "\t\t\t]\n\t\t}\n\t\tcoord Coordinate\n\t\t{\n\t\t\tpoint\n\t\t\t[\n");

	for (i = 0; i < report->vertices.count; i++)
	{
		error_report_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&report->vertices, i, error_report_vertex);

		fprintf(file, "\t\t\t\t%f %f %f%s\n",
			vertex->point.position.x * k_vrml_units_per_world_unit, vertex->point.position.y * k_vrml_units_per_world_unit, vertex->point.position.z * k_vrml_units_per_world_unit,
			VRML_SEPARATOR(i, report->vertices.count));
	}

	fprintf(file, "\t\t\t]\n\t\t}\n\t}\n}\n");
}

static void write_vrml_file_vectors(FILE *file, error_report_category const *category, error_report const *report)
{
	/* vectors are not written */
}

static void write_vrml_file_lines(FILE *file, error_report_category const *category, error_report const *report)
{
	long i;

	fprintf(file, "Shape\n{\n\tgeometry DEF \"%s\" IndexedLineSet\n\t{\n\t\tcolorPerVertex FALSE\n\t\tcolor Color\n\t\t{\n\t\t\tcolor\n\t\t\t[\n", category->name);

	for (i = 0; i < report->lines.count; i++)
	{
		real_argb_color const *color = &TAG_BLOCK_GET_ELEMENT(&report->lines, i, error_report_line)->color;

		fprintf(file, "\t\t\t\t%f %f %f%s\n", color->red, color->green, color->blue, VRML_SEPARATOR(i, report->lines.count));
	}

	fprintf(file, "\t\t\t]\n\t\t}\n\t\tcoord Coordinate\n\t\t{\n\t\t\tpoint\n\t\t\t[\n");

	for (i = 0; i < report->lines.count; i++)
	{
		error_report_line const *line = TAG_BLOCK_GET_ELEMENT(&report->lines, i, error_report_line);
		real_point3d const *point0 = &line->points[0].position;
		real_point3d const *point1 = &line->points[1].position;

		fprintf(file, "\t\t\t\t%f %f %f, %f %f %f%s\n",
			point0->x * k_vrml_units_per_world_unit, point0->y * k_vrml_units_per_world_unit, point0->z * k_vrml_units_per_world_unit,
			point1->x * k_vrml_units_per_world_unit, point1->y * k_vrml_units_per_world_unit, point1->z * k_vrml_units_per_world_unit,
			VRML_SEPARATOR(i, report->lines.count));
	}

	fprintf(file, "\t\t\t]\n\t\t}\n\t\tcoordIndex\n\t\t[\n");

	for (i = 0; i < report->lines.count; i++)
	{
		fprintf(file, "\t\t\t%d %d -1%s\n", 2 * i, 2 * i + 1, VRML_SEPARATOR(i, report->lines.count));
	}

	fprintf(file, "\t\t]\n\t}\n}\n");
}

static void write_vrml_file_triangles(FILE *file, error_report_category const *category, error_report const *report)
{
	long i;

	fprintf(file, "Shape\n{\n\tgeometry DEF \"%s\" IndexedFaceSet\n\t{\n\t\tcolorPerVertex FALSE\n\t\tcolor Color\n\t\t{\n\t\t\tcolor\n\t\t\t[\n", category->name);

	for (i = 0; i < report->triangles.count; i++)
	{
		real_argb_color const *color = &TAG_BLOCK_GET_ELEMENT(&report->triangles, i, error_report_triangle)->color;

		fprintf(file, "\t\t\t\t%f %f %f%s\n", color->red, color->green, color->blue, VRML_SEPARATOR(i, report->triangles.count));
	}

	fprintf(file, "\t\t\t]\n\t\t}\n\t\tcoord Coordinate\n\t\t{\n\t\t\tpoint\n\t\t\t[\n");

	for (i = 0; i < report->triangles.count; i++)
	{
		error_report_triangle const *triangle = TAG_BLOCK_GET_ELEMENT(&report->triangles, i, error_report_triangle);
		real_point3d const *point0 = &triangle->points[0].position;
		real_point3d const *point1 = &triangle->points[1].position;
		real_point3d const *point2 = &triangle->points[2].position;

		fprintf(file, "\t\t\t\t%f %f %f, %f %f %f, %f %f %f%s\n",
			point0->x * k_vrml_units_per_world_unit, point0->y * k_vrml_units_per_world_unit, point0->z * k_vrml_units_per_world_unit,
			point1->x * k_vrml_units_per_world_unit, point1->y * k_vrml_units_per_world_unit, point1->z * k_vrml_units_per_world_unit,
			point2->x * k_vrml_units_per_world_unit, point2->y * k_vrml_units_per_world_unit, point2->z * k_vrml_units_per_world_unit,
			VRML_SEPARATOR(i, report->triangles.count));
	}

	fprintf(file, "\t\t\t]\n\t\t}\n\t\tcoordIndex\n\t\t[\n");

	for (i = 0; i < report->triangles.count; i++)
	{
		fprintf(file, "\t\t\t%d, %d, %d, -1%s\n", 3 * i, 3 * i + 1, 3 * i + 2, VRML_SEPARATOR(i, report->triangles.count));
	}

	fprintf(file, "\t\t]\n\t}\n}\n");
}

static void write_vrml_file_quads(FILE *file, error_report_category const *category, error_report const *report)
{
	long i;

	fprintf(file, "Shape\n{\n\tgeometry DEF \"%s\" IndexedFaceSet\n\t{\n\t\tcolorPerVertex FALSE\n\t\tcolor Color\n\t\t{\n\t\t\tcolor\n\t\t\t[\n", category->name);

	for (i = 0; i < report->quads.count; i++)
	{
		real_argb_color const *color = &TAG_BLOCK_GET_ELEMENT(&report->quads, i, error_report_quad)->color;

		fprintf(file, "\t\t\t\t%f %f %f%s\n", color->red, color->green, color->blue, VRML_SEPARATOR(i, report->quads.count));
	}

	fprintf(file, "\t\t\t]\n\t\t}\n\t\tcoord Coordinate\n\t\t{\n\t\t\tpoint\n\t\t\t[\n");

	for (i = 0; i < report->quads.count; i++)
	{
		error_report_quad const *quad = TAG_BLOCK_GET_ELEMENT(&report->quads, i, error_report_quad);
		real_point3d const *point0 = &quad->points[0].position;
		real_point3d const *point1 = &quad->points[1].position;
		real_point3d const *point2 = &quad->points[2].position;
		real_point3d const *point3 = &quad->points[3].position;

		fprintf(file, "\t\t\t\t%f %f %f, %f %f %f, %f %f %f, %f %f %f%s\n",
			point0->x * k_vrml_units_per_world_unit, point0->y * k_vrml_units_per_world_unit, point0->z * k_vrml_units_per_world_unit,
			point1->x * k_vrml_units_per_world_unit, point1->y * k_vrml_units_per_world_unit, point1->z * k_vrml_units_per_world_unit,
			point2->x * k_vrml_units_per_world_unit, point2->y * k_vrml_units_per_world_unit, point2->z * k_vrml_units_per_world_unit,
			point3->x * k_vrml_units_per_world_unit, point3->y * k_vrml_units_per_world_unit, point3->z * k_vrml_units_per_world_unit,
			VRML_SEPARATOR(i, report->quads.count));
	}

	fprintf(file, "\t\t\t]\n\t\t}\n\t\tcoordIndex\n\t\t[\n");

	for (i = 0; i < report->quads.count; i++)
	{
		fprintf(file, "\t\t\t%d, %d, %d, %d, -1%s\n", 4 * i, 4 * i + 1, 4 * i + 2, 4 * i + 3, VRML_SEPARATOR(i, report->quads.count));
	}

	fprintf(file, "\t\t]\n\t}\n}\n");
}
