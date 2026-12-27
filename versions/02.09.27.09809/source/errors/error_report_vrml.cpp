/* ---------- headers */

#include "cseries/cseries.h"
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
static void write_vrml_file_lines(FILE *file, error_report_category const *category, error_report const *report);
static void write_vrml_file_triangles(FILE *file, error_report_category const *category, error_report const *report);
static void write_vrml_file_quads(FILE *file, error_report_category const *category, error_report const *report);

/* ---------- code */

bool error_report_state::write_to_vrml_file(char const *filename) const
{
	bool success = true;

	if (!filename || strlen(filename) == 0)
	{
		filename = "errors";
	}

	/* the errors, then those that are not critical */
	for (long pass_index = 0; pass_index < 2; pass_index++)
	{
		long report_count = 0;
		long category_index;

		for (category_index = 0; category_index < report_categories.count; category_index++)
		{
			error_report_category const *category = TAG_BLOCK_GET_ELEMENT(&report_categories, category_index, error_report_category);

			for (long report_index = 0; report_index < category->reports.count; report_index++)
			{
				error_report const *report = TAG_BLOCK_GET_ELEMENT(&category->reports, report_index, error_report);

				if (TEST_FLAG(report->flags, _error_report_non_critical_bit) == pass_index && report_has_geometry(category_index, report_index))
				{
					report_count++;
				}
			}
		}

		if (report_count > 0)
		{
			char path[256];
			char *extension;
			FILE *vrml_file;

			csstrnzcpy(path, filename, sizeof(path));
			extension = strrchr(path, '.');
			if (extension)
			{
				*extension = 0;
			}
			if (pass_index == 1)
			{
				csstrnzcat(path, "_warnings", sizeof(path));
			}
			csstrnzcat(path, ".wrl", sizeof(path));

			vrml_file = fopen(path, "w");

			if (vrml_file)
			{
				fprintf(vrml_file, "#VRML V2.0 utf8\n\n");

				for (category_index = 0; category_index < report_categories.count; category_index++)
				{
					error_report_category const *category = TAG_BLOCK_GET_ELEMENT(&report_categories, category_index, error_report_category);

					for (long report_index = 0; report_index < category->reports.count; report_index++)
					{
						error_report const *report = TAG_BLOCK_GET_ELEMENT(&category->reports, report_index, error_report);

						if (TEST_FLAG(report->flags, _error_report_non_critical_bit) == pass_index && report_has_geometry(category_index, report_index))
						{
							if (report->vertices.count > 0)
							{
								write_vrml_file_vertices(vrml_file, category, report);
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
				error(_error_silent, "### WARNING couldn't open the vrml file '%s' (make sure it isn't read-only)", path);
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
		error_report_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&report->vertices, i, error_report_vertex);
		real_argb_color const *color = &vertex->color;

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

static void write_vrml_file_lines(FILE *file, error_report_category const *category, error_report const *report)
{
	long i;

	fprintf(file, "Shape\n{\n\tgeometry DEF \"%s\" IndexedLineSet\n\t{\n\t\tcolorPerVertex FALSE\n\t\tcolor Color\n\t\t{\n\t\t\tcolor\n\t\t\t[\n", category->name);

	for (i = 0; i < report->lines.count; i++)
	{
		error_report_line const *line = TAG_BLOCK_GET_ELEMENT(&report->lines, i, error_report_line);
		real_argb_color const *color = &line->color;

		fprintf(file, "\t\t\t\t%f %f %f%s\n", color->red, color->green, color->blue, VRML_SEPARATOR(i, report->lines.count));
	}

	fprintf(file, "\t\t\t]\n\t\t}\n\t\tcoord Coordinate\n\t\t{\n\t\t\tpoint\n\t\t\t[\n");

	for (i = 0; i < report->lines.count; i++)
	{
		error_report_line const *line = TAG_BLOCK_GET_ELEMENT(&report->lines, i, error_report_line);

		fprintf(file, "\t\t\t\t%f %f %f, %f %f %f%s\n",
			line->points[0].position.x * k_vrml_units_per_world_unit, line->points[0].position.y * k_vrml_units_per_world_unit, line->points[0].position.z * k_vrml_units_per_world_unit,
			line->points[1].position.x * k_vrml_units_per_world_unit, line->points[1].position.y * k_vrml_units_per_world_unit, line->points[1].position.z * k_vrml_units_per_world_unit,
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
		error_report_triangle const *triangle = TAG_BLOCK_GET_ELEMENT(&report->triangles, i, error_report_triangle);
		real_argb_color const *color = &triangle->color;

		fprintf(file, "\t\t\t\t%f %f %f%s\n", color->red, color->green, color->blue, VRML_SEPARATOR(i, report->triangles.count));
	}

	fprintf(file, "\t\t\t]\n\t\t}\n\t\tcoord Coordinate\n\t\t{\n\t\t\tpoint\n\t\t\t[\n");

	for (i = 0; i < report->triangles.count; i++)
	{
		error_report_triangle const *triangle = TAG_BLOCK_GET_ELEMENT(&report->triangles, i, error_report_triangle);

		fprintf(file, "\t\t\t\t%f %f %f, %f %f %f, %f %f %f%s\n",
			triangle->points[0].position.x * k_vrml_units_per_world_unit, triangle->points[0].position.y * k_vrml_units_per_world_unit, triangle->points[0].position.z * k_vrml_units_per_world_unit,
			triangle->points[1].position.x * k_vrml_units_per_world_unit, triangle->points[1].position.y * k_vrml_units_per_world_unit, triangle->points[1].position.z * k_vrml_units_per_world_unit,
			triangle->points[2].position.x * k_vrml_units_per_world_unit, triangle->points[2].position.y * k_vrml_units_per_world_unit, triangle->points[2].position.z * k_vrml_units_per_world_unit,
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
		error_report_quad const *quad = TAG_BLOCK_GET_ELEMENT(&report->quads, i, error_report_quad);
		real_argb_color const *color = &quad->color;

		fprintf(file, "\t\t\t\t%f %f %f%s\n", color->red, color->green, color->blue, VRML_SEPARATOR(i, report->quads.count));
	}

	fprintf(file, "\t\t\t]\n\t\t}\n\t\tcoord Coordinate\n\t\t{\n\t\t\tpoint\n\t\t\t[\n");

	for (i = 0; i < report->quads.count; i++)
	{
		error_report_quad const *quad = TAG_BLOCK_GET_ELEMENT(&report->quads, i, error_report_quad);

		fprintf(file, "\t\t\t\t%f %f %f, %f %f %f, %f %f %f, %f %f %f%s\n",
			quad->points[0].position.x * k_vrml_units_per_world_unit, quad->points[0].position.y * k_vrml_units_per_world_unit, quad->points[0].position.z * k_vrml_units_per_world_unit,
			quad->points[1].position.x * k_vrml_units_per_world_unit, quad->points[1].position.y * k_vrml_units_per_world_unit, quad->points[1].position.z * k_vrml_units_per_world_unit,
			quad->points[2].position.x * k_vrml_units_per_world_unit, quad->points[2].position.y * k_vrml_units_per_world_unit, quad->points[2].position.z * k_vrml_units_per_world_unit,
			quad->points[3].position.x * k_vrml_units_per_world_unit, quad->points[3].position.y * k_vrml_units_per_world_unit, quad->points[3].position.z * k_vrml_units_per_world_unit,
			VRML_SEPARATOR(i, report->quads.count));
	}

	fprintf(file, "\t\t\t]\n\t\t}\n\t\tcoordIndex\n\t\t[\n");

	for (i = 0; i < report->quads.count; i++)
	{
		fprintf(file, "\t\t\t%d, %d, %d, -1%s\n", 4 * i, 4 * i + 1, 4 * i + 2, 4 * i + 3, VRML_SEPARATOR(i, report->quads.count));
	}

	fprintf(file, "\t\t]\n\t}\n}\n");
}
