/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "errors/error_report.h"
#include "errors/error_report_render.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "models/model_skinning.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "tag_files/tag_groups.h"

#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\errors\\error_report_render.cpp"

enum
{
	k_tag_long_string_length = 256,
	k_maximum_error_report_substrings = 32,
	k_maximum_listed_error_report_categories = 30
};

/* error_geometry_tangent_space, error_geometry_lightmap_lights */
enum
{
	_error_geometry_visibility_hidden = 0,
	_error_geometry_visibility_visible,
	_error_geometry_visibility_show_through,
	_error_geometry_visibility_strings
};

/* ---------- types */

struct s_error_report_list_globals
{
	long frame_index;
	long unrenderable_count;
	long geometry_count;
	long tangent_space_count;
	long lightmap_light_count;
	bool too_many_categories;
	long category_count;
	char const *category_names[k_maximum_listed_error_report_categories];
	long category_unrenderable_counts[k_maximum_listed_error_report_categories];
	long category_geometry_counts[k_maximum_listed_error_report_categories];
	long category_tangent_space_counts[k_maximum_listed_error_report_categories];
	long category_lightmap_light_counts[k_maximum_listed_error_report_categories];
};

struct s_error_report_render_globals
{
	bool hide_all;
	bool show_all;
	char hidden_substrings[k_maximum_error_report_substrings][k_tag_long_string_length];
	char shown_substrings[k_maximum_error_report_substrings][k_tag_long_string_length];
	s_error_report_list_globals list;
};

/* ---------- prototypes */

static bool error_report_visible(error_report_category const *report_category, error_report const *report);
static void error_report_get_render_properties(error_report_category const *report_category, error_report const *report, s_model_skinning const *skinning, bool *out_show_through_geometry, bool *out_strings_visible, bool *out_comments_visible, real_point3d *out_position, real *out_camera_distance);
static bool error_report_hidden(error_report_category const *report_category, error_report const *report);
static bool error_report_shown(error_report_category const *report_category, error_report const *report);
static real_point3d error_report_skin_point(error_report_point const *point, s_model_skinning const *skinning, real_matrix4x3 *out_matrix);

/* ---------- globals */

static s_error_report_render_globals error_report_render_globals = { false, true };

bool error_geometry_draw_names = true;
long error_geometry_tangent_space;
long error_geometry_lightmap_lights;

/* ---------- code */

void error_report_show_substring(char const *substring)
{
	bool found = false;
	long i;

	match_assert(THIS_FILE, 92, substring);
	match_assert(THIS_FILE, 93, strlen(substring)<k_tag_long_string_length);

	for (i = 0; i < k_maximum_error_report_substrings; i++)
	{
		if (csstristr(error_report_render_globals.hidden_substrings[i], substring))
		{
			csstrnzcpy(error_report_render_globals.hidden_substrings[i], "", sizeof(error_report_render_globals.hidden_substrings[i]));
		}
	}

	for (i = 0; i < k_maximum_error_report_substrings; i++)
	{
		if (csstristr(error_report_render_globals.shown_substrings[i], substring))
		{
			csstrnzcpy(error_report_render_globals.shown_substrings[i], substring, sizeof(error_report_render_globals.shown_substrings[i]));
			found = true;
			break;
		}
	}

	if (!found)
	{
		for (i = 0; i < k_maximum_error_report_substrings; i++)
		{
			if (!error_report_render_globals.shown_substrings[i][0])
			{
				csstrnzcpy(error_report_render_globals.shown_substrings[i], substring, sizeof(error_report_render_globals.shown_substrings[i]));
				found = true;
				break;
			}
		}
	}

	if (!found)
	{
		error(_error_silent, "tried to filter error rendering by too many substrings - max is %d", k_maximum_error_report_substrings);
	}
}

void error_report_hide_substring(char const *substring)
{
	bool found = false;
	long i;

	match_assert(THIS_FILE, 143, substring);
	match_assert(THIS_FILE, 144, strlen(substring)<k_tag_long_string_length);

	for (i = 0; i < k_maximum_error_report_substrings; i++)
	{
		if (csstristr(error_report_render_globals.shown_substrings[i], substring))
		{
			csstrnzcpy(error_report_render_globals.shown_substrings[i], "", sizeof(error_report_render_globals.shown_substrings[i]));
		}
	}

	for (i = 0; i < k_maximum_error_report_substrings; i++)
	{
		if (csstristr(error_report_render_globals.hidden_substrings[i], substring))
		{
			csstrnzcpy(error_report_render_globals.hidden_substrings[i], substring, sizeof(error_report_render_globals.hidden_substrings[i]));
			found = true;
			break;
		}
	}

	if (!found)
	{
		for (i = 0; i < k_maximum_error_report_substrings; i++)
		{
			if (!error_report_render_globals.hidden_substrings[i][0])
			{
				csstrnzcpy(error_report_render_globals.hidden_substrings[i], substring, sizeof(error_report_render_globals.hidden_substrings[i]));
				found = true;
				break;
			}
		}
	}

	if (!found)
	{
		error(_error_silent, "tried to filter error rendering by too many substrings - max is %d", k_maximum_error_report_substrings);
	}
}

void error_report_show_all(void)
{
	error_report_render_globals.show_all = true;
	error_report_render_globals.hide_all = false;

	for (long i = 0; i < k_maximum_error_report_substrings; i++)
	{
		csstrnzcpy(error_report_render_globals.hidden_substrings[i], "", sizeof(error_report_render_globals.hidden_substrings[i]));
	}
}

void error_report_hide_all(void)
{
	error_report_render_globals.hide_all = true;
	error_report_render_globals.show_all = false;

	for (long i = 0; i < k_maximum_error_report_substrings; i++)
	{
		csstrnzcpy(error_report_render_globals.shown_substrings[i], "", sizeof(error_report_render_globals.shown_substrings[i]));
	}
}

void error_report_list(void)
{
	if (error_report_render_globals.list.category_count == 0)
	{
		console_printf("no error reports to list");
	}
	else if (error_report_render_globals.list.geometry_count == 0 && error_report_render_globals.list.unrenderable_count == 0 && error_report_render_globals.list.tangent_space_count == 0 && error_report_render_globals.list.lightmap_light_count == 0)
	{
		console_printf("no errors found");
	}
	else
	{
		bool clear_console = true;
		long i;

		if (error_report_render_globals.list.geometry_count > 0)
		{
			if (clear_console)
			{
				console_clear();
				clear_console = false;
			}

			console_printf("%d error geometry reports%s:", error_report_render_globals.list.geometry_count, error_report_render_globals.list.too_many_categories ? " (TOO MANY TYPES TO LIST)" : "");

			for (i = 0; i < error_report_render_globals.list.category_count; i++)
			{
				char const *name = error_report_render_globals.list.category_names[i];
				long count = error_report_render_globals.list.category_geometry_counts[i];

				if (count > 0)
				{
					console_printf("%4d %s", count, name);
				}
			}
		}

		if (error_report_render_globals.list.unrenderable_count > 0)
		{
			if (clear_console)
			{
				console_clear();
				clear_console = false;
			}

			console_printf("%d unrenderable errors%s:", error_report_render_globals.list.unrenderable_count, error_report_render_globals.list.too_many_categories ? " (TOO MANY TYPES TO LIST)" : "");

			for (i = 0; i < error_report_render_globals.list.category_count; i++)
			{
				char const *name = error_report_render_globals.list.category_names[i];
				long count = error_report_render_globals.list.category_unrenderable_counts[i];

				if (count > 0)
				{
					console_printf("%4d %s", count, name);
				}
			}
		}

		if (error_report_render_globals.list.tangent_space_count > 0)
		{
			if (clear_console)
			{
				console_clear();
				clear_console = false;
			}

			console_printf("%d tangentspace errors%s:", error_report_render_globals.list.tangent_space_count, error_report_render_globals.list.too_many_categories ? " (TOO MANY TYPES TO LIST)" : "");

			for (i = 0; i < error_report_render_globals.list.category_count; i++)
			{
				char const *name = error_report_render_globals.list.category_names[i];
				long count = error_report_render_globals.list.category_tangent_space_counts[i];

				if (count > 0)
				{
					console_printf("%4d %s", count, name);
				}
			}
		}

		if (error_report_render_globals.list.lightmap_light_count > 0)
		{
			if (clear_console)
			{
				console_clear();
				clear_console = false;
			}

			console_printf("%d lightmap light errors%s:", error_report_render_globals.list.lightmap_light_count, error_report_render_globals.list.too_many_categories ? " (TOO MANY TYPES TO LIST)" : "");

			for (i = 0; i < error_report_render_globals.list.category_count; i++)
			{
				char const *name = error_report_render_globals.list.category_names[i];
				long count = error_report_render_globals.list.category_lightmap_light_counts[i];

				if (count > 0)
				{
					console_printf("%4d %s", count, name);
				}
			}
		}
	}
}

bool error_report_render_active(void)
{
	bool active = false;

	if (!error_report_render_globals.hide_all)
	{
		active = true;
	}
	else
	{
		for (long i = 0; i < k_maximum_error_report_substrings; i++)
		{
			if (error_report_render_globals.shown_substrings[i][0])
			{
				active = true;
				break;
			}
		}
	}

	return active;
}

void error_report_render(tag_block const *report_categories, s_model_skinning const *skinning)
{
	long category_index;
	long nearest_category_index = NONE;
	long nearest_report_index = NONE;
	real nearest_distance = REAL_MAX;

	if (error_report_render_globals.list.frame_index != render_globals.frame_index)
	{
		error_report_render_globals.list.frame_index = render_globals.frame_index;
		error_report_render_globals.list.category_count = 0;
		error_report_render_globals.list.geometry_count = 0;
		error_report_render_globals.list.unrenderable_count = 0;
		error_report_render_globals.list.tangent_space_count = 0;
		error_report_render_globals.list.lightmap_light_count = 0;
		error_report_render_globals.list.too_many_categories = false;
	}

	match_assert(THIS_FILE, 352, report_categories);

	for (category_index = 0; category_index < report_categories->count; category_index++)
	{
		error_report_category const *report_category = TAG_BLOCK_GET_ELEMENT(report_categories, category_index, error_report_category);
		long report_index;
		long list_index = NONE;
		long search_index;

		for (search_index = 0; search_index < error_report_render_globals.list.category_count; search_index++)
		{
			if (strncmp(error_report_render_globals.list.category_names[search_index], report_category->name, strlen(error_report_render_globals.list.category_names[search_index])) == 0)
			{
				list_index = search_index;
				break;
			}
		}

		if (list_index == NONE)
		{
			if (error_report_render_globals.list.category_count < k_maximum_listed_error_report_categories)
			{
				list_index = error_report_render_globals.list.category_count++;
				error_report_render_globals.list.category_names[list_index] = report_category->name;
				error_report_render_globals.list.category_geometry_counts[list_index] = 0;
				error_report_render_globals.list.category_unrenderable_counts[list_index] = 0;
				error_report_render_globals.list.category_tangent_space_counts[list_index] = 0;
			}
			else
			{
				error_report_render_globals.list.too_many_categories = true;
			}
		}

		for (report_index = 0; report_index < report_category->reports.count; report_index++)
		{
			error_report const *report = TAG_BLOCK_GET_ELEMENT(&report_category->reports, report_index, error_report);

			if (TEST_FLAG(report->flags, _error_report_tangent_space_bit))
			{
				error_report_render_globals.list.tangent_space_count++;

				if (list_index != NONE)
				{
					error_report_render_globals.list.category_tangent_space_counts[list_index]++;
				}
			}
			else if (TEST_FLAG(report->flags, _error_report_lightmap_light_bit))
			{
				error_report_render_globals.list.lightmap_light_count++;

				if (list_index != NONE)
				{
					error_report_render_globals.list.category_lightmap_light_counts[list_index]++;
				}
			}
			else if (TEST_FLAG(report->flags, _error_report_rendered_bit))
			{
				error_report_render_globals.list.geometry_count++;

				if (list_index != NONE)
				{
					error_report_render_globals.list.category_geometry_counts[list_index]++;
				}
			}
			else
			{
				error_report_render_globals.list.unrenderable_count++;

				if (list_index != NONE)
				{
					error_report_render_globals.list.category_unrenderable_counts[list_index]++;
				}
			}

			if (TEST_FLAG(report->flags, _error_report_rendered_bit) && error_report_visible(report_category, report))
			{
				bool show_through_geometry;
				bool strings_visible;
				bool comments_visible;
				real_point3d midpoint;
				real camera_distance;
				real_matrix4x3 matrix;
				long index;

				error_report_get_render_properties(report_category, report, skinning, &show_through_geometry, &strings_visible, &comments_visible, &midpoint, &camera_distance);

				if (camera_distance < nearest_distance)
				{
					nearest_category_index = category_index;
					nearest_report_index = report_index;
					nearest_distance = camera_distance;
				}

				if (report_category->reports.count < 1000 || camera_distance < 100.0f)
				{
					for (index = 0; index < report->lines.count; index++)
					{
						error_report_line const *line = TAG_BLOCK_GET_ELEMENT(&report->lines, index, error_report_line);
						real_point3d position0 = error_report_skin_point(&line->points[0], skinning, NULL);
						real_point3d position1 = error_report_skin_point(&line->points[1], skinning, NULL);

						render_debug_line(true, &position0, &position1, &line->color);
					}

					for (index = 0; index < report->triangles.count; index++)
					{
						error_report_triangle const *triangle = TAG_BLOCK_GET_ELEMENT(&report->triangles, index, error_report_triangle);
						real_point3d position0 = error_report_skin_point(&triangle->points[0], skinning, NULL);
						real_point3d position1 = error_report_skin_point(&triangle->points[1], skinning, NULL);
						real_point3d position2 = error_report_skin_point(&triangle->points[2], skinning, NULL);

						render_debug_triangle(true, &position0, &position1, &position2, &triangle->color);
					}

					if (strings_visible && error_geometry_draw_names)
					{
						bool printed = false;

						if (comments_visible)
						{
							for (index = 0; index < report->comments.count; index++)
							{
								error_report_comment const *comment = TAG_BLOCK_GET_ELEMENT(&report->comments, index, error_report_comment);
								real_point3d position = error_report_skin_point(&comment->point, skinning, &matrix);

								render_debug_string_at_point(&position, (char const *)tag_data_get_pointer(&comment->text, 0, comment->text.size), &comment->color);
								printed = true;
							}
						}

						if (!printed)
						{
							if (TEST_FLAG(report->flags, _error_report_report_key_is_valid_bit) && report->report_key != NONE)
							{
								char textbuf[256];

								render_debug_string_at_point(&midpoint, csnzprintf(textbuf, sizeof(textbuf), "%s %d", report_category->name, report->report_key), &report->color);
							}
							else
							{
								render_debug_string_at_point(&midpoint, report_category->name, &report->color);
							}
						}
					}
				}
			}
		}
	}

	if (nearest_category_index != NONE && nearest_report_index != NONE && nearest_distance < 2.0f)
	{
		error_report_category const *report_category = TAG_BLOCK_GET_ELEMENT(report_categories, nearest_category_index, error_report_category);
		error_report const *report = TAG_BLOCK_GET_ELEMENT(&report_category->reports, nearest_report_index, error_report);

		if (report->text.size > 1)
		{
			status_printf("%s", report->text.address);
		}
	}
}

/* ---------- private code */

static bool error_report_visible(error_report_category const *report_category, error_report const *report)
{
	if (TEST_FLAG(report->flags, _error_report_tangent_space_bit))
	{
		return error_geometry_tangent_space > _error_geometry_visibility_hidden;
	}

	if (TEST_FLAG(report->flags, _error_report_lightmap_light_bit))
	{
		return error_geometry_lightmap_lights > _error_geometry_visibility_hidden;
	}

	if (error_report_shown(report_category, report))
	{
		return true;
	}

	if (error_report_render_globals.hide_all)
	{
		match_assert(THIS_FILE, 583, !error_report_render_globals.show_all);

		return false;
	}

	if (error_report_hidden(report_category, report))
	{
		return false;
	}

	return true;
}

static void error_report_get_render_properties(error_report_category const *report_category, error_report const *report, s_model_skinning const *skinning, bool *out_show_through_geometry, bool *out_strings_visible, bool *out_comments_visible, real_point3d *out_position, real *out_camera_distance)
{
	s_observer_result const *camera = observer_try_and_get_camera(0);
	bool show_through_geometry = false;
	bool strings_visible = false;
	bool camera_nearby = false;
	real camera_distance = 0.0f;
	real_point3d midpoint;

	match_assert(THIS_FILE, 613, report_category && report);

	midpoint.x = (report->bounds.x0 + report->bounds.x1) * 0.5f;
	midpoint.y = (report->bounds.y0 + report->bounds.y1) * 0.5f;
	midpoint.z = (report->bounds.z0 + report->bounds.z1) * 0.5f;

	if (skinning && report->node_index >= 0 && report->node_index < skinning->base_node_matrix_count)
	{
		model_skinning_transform_point(skinning, report->node_index, &midpoint, &midpoint);
	}

	if (camera)
	{
		camera_distance = distance3d(&midpoint, &camera->position);

		if (report->bounds.x0 - 4.0f < camera->position.x && report->bounds.x1 + 4.0f > camera->position.x &&
			report->bounds.y0 - 4.0f < camera->position.y && report->bounds.y1 + 4.0f > camera->position.y &&
			report->bounds.z0 - 4.0f < camera->position.z && report->bounds.z1 + 4.0f > camera->position.z)
		{
			camera_nearby = true;
		}
	}

	if ((TEST_FLAG(report->flags, _error_report_tangent_space_bit) && error_geometry_tangent_space >= _error_geometry_visibility_show_through) ||
		(TEST_FLAG(report->flags, _error_report_lightmap_light_bit) && error_geometry_lightmap_lights >= _error_geometry_visibility_show_through))
	{
		show_through_geometry = true;
	}

	if ((TEST_FLAG(report->flags, _error_report_tangent_space_bit) && error_geometry_tangent_space < _error_geometry_visibility_strings) ||
		(TEST_FLAG(report->flags, _error_report_lightmap_light_bit) && error_geometry_lightmap_lights < _error_geometry_visibility_strings))
	{
		/* only the vectors: the names would cover them */
	}
	else if (error_report_shown(report_category, report) || error_report_render_globals.show_all)
	{
		strings_visible = true;
	}

	match_assert(THIS_FILE, 657, (out_show_through_geometry != NULL) && (out_strings_visible != NULL) && (out_comments_visible != NULL));

	*out_show_through_geometry = show_through_geometry;
	*out_strings_visible = strings_visible;
	*out_comments_visible = camera_nearby && strings_visible;
	*out_position = midpoint;
	*out_camera_distance = camera_distance;
}

static bool error_report_hidden(error_report_category const *report_category, error_report const *report)
{
	bool hidden = false;

	if (TEST_FLAG(report->flags, _error_report_tangent_space_bit))
	{
		hidden = error_geometry_tangent_space <= _error_geometry_visibility_hidden;
	}
	else if (TEST_FLAG(report->flags, _error_report_lightmap_light_bit))
	{
		hidden = error_geometry_lightmap_lights <= _error_geometry_visibility_hidden;
	}
	else
	{
		for (long i = 0; i < k_maximum_error_report_substrings; i++)
		{
			if (error_report_render_globals.hidden_substrings[i][0] && csstristr(report_category->name, error_report_render_globals.hidden_substrings[i]))
			{
				hidden = true;
				break;
			}
		}
	}

	return hidden;
}

static bool error_report_shown(error_report_category const *report_category, error_report const *report)
{
	bool shown = false;

	if (TEST_FLAG(report->flags, _error_report_tangent_space_bit))
	{
		shown = error_geometry_tangent_space >= _error_geometry_visibility_show_through;
	}
	else if (TEST_FLAG(report->flags, _error_report_lightmap_light_bit))
	{
		shown = error_geometry_lightmap_lights >= _error_geometry_visibility_show_through;
	}
	else
	{
		for (long i = 0; i < k_maximum_error_report_substrings; i++)
		{
			if (error_report_render_globals.shown_substrings[i][0] && csstristr(report_category->name, error_report_render_globals.shown_substrings[i]))
			{
				shown = true;
				break;
			}
		}
	}

	return shown;
}

static real_point3d error_report_skin_point(error_report_point const *point, s_model_skinning const *skinning, real_matrix4x3 *out_matrix)
{
	real_point3d result;

	match_assert(THIS_FILE, 748, point);

	if (skinning)
	{
		real_matrix4x3 temp_matrix;

		model_skinning_build_blended_matrix(skinning, point->node_indices, point->node_weights, NUMBEROF(point->node_indices), &temp_matrix);
		matrix4x3_transform_point(&temp_matrix, &point->position, &result);

		if (out_matrix)
		{
			*out_matrix = temp_matrix;
		}
	}
	else
	{
		result = point->position;
	}

	return result;
}
