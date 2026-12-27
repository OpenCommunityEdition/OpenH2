/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "editor/editor_flags.h"
#include "editor/editor_stubs.h"
#include "errors/error_geometry_old.h"
#include "game/players.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "networking/tools/remote_command.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "toolbox/game_helpers.h"
#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "..\\editor\\editor_flags.cpp"

enum
{
	k_number_of_cache_file_editor_flags = 8
};

/* ---------- types */

struct editor_comment_definition
{
	real_point3d position;
	long type;
	char name[32];
	char comment[256];
};

/* ---------- prototypes */

static long find_next_flag_with_substring(long index, char const *substring);
static void editor_flag_new_internal(char const *name, char const *description, real_point3d const *point);
static editor_comment_definition *editor_flag_create(void);
static editor_comment_definition const *editor_flags_get(long *flag_count);
static void editor_render_flag_internal(char const *name, char const *description, real_point3d const *point, real_argb_color const *name_color, real_argb_color const *text_color);

/* ---------- globals */

bool enable_controller_flag_drop;
bool render_comment_flags;
bool render_comment_flags_text;
bool render_comment_flags_look_at;
editor_comment_definition g_cache_file_flags[k_number_of_cache_file_editor_flags];
long g_cache_file_flags_count;

/* ---------- private variables */

static c_static_string<32> g_default_flag_name;
static c_static_string<256> g_default_flag_description;
static c_static_string<32> g_valid_flag_substring;

/* ---------- code */

void editor_set_default_flag_name(char const *new_name)
{
	g_default_flag_name.set(new_name);
}

void editor_set_default_flag_description(char const *new_description)
{
	g_default_flag_description.set(new_description);
}

void editor_set_flag_filter_string(char const *new_filter_string)
{
	g_valid_flag_substring.set(new_filter_string);
}

void editor_flags_clear(void)
{
	if (!game_in_editor())
	{
#ifdef TAG_BUILD
		scenario *scenario = global_scenario_try_and_get();

		if (scenario)
		{
			tag_block_delete_all_elements(&scenario->comments);
		}
#else
		g_cache_file_flags_count = 0;
#endif
	}
}

void editor_flag_new_at_camera(void)
{
	if (enable_controller_flag_drop)
	{
		editor_scripted_flag_new_at_camera(g_default_flag_name.get_string(), g_default_flag_description.get_string());
	}
}

long editor_flag_find_next_camera_flag(long index, real_point3d *point)
{
	long comment_count;
	editor_comment_definition const *all_comment_flags = editor_flags_get(&comment_count);
	long comment_index = find_next_flag_with_substring(index, "camera");

	*point = *global_origin3d;

	if (comment_index == NONE)
	{
		comment_index = find_next_flag_with_substring(index, NULL);
	}

	if (comment_index != NONE)
	{
		editor_comment_definition const *comment_flag = &all_comment_flags[comment_index];

		*point = comment_flag->position;
	}

	return comment_index;
}

static long find_next_flag_with_substring(long index, char const *substring)
{
	long start_index = index;
	long result = NONE;
	long comment_count;
	editor_comment_definition const *all_comment_flags = editor_flags_get(&comment_count);

	if (start_index > comment_count || start_index < 0)
	{
		start_index = 0;
	}

	if (comment_count > 0)
	{
		for (long comment_index = (start_index + 1) % comment_count; result == NONE; comment_index = (comment_index + 1) % comment_count)
		{
			editor_comment_definition const *comment_flag = &all_comment_flags[comment_index];

			if (!substring || strstr(comment_flag->name, substring))
			{
				result = comment_index;
			}

			if (comment_index == start_index)
			{
				break;
			}
		}
	}

	return result;
}

void editor_flag_new_at_look_at_point(void)
{
	if (enable_controller_flag_drop)
	{
		editor_scripted_flag_new_at_look_at_point(g_default_flag_name.get_string(), g_default_flag_description.get_string());
	}
}

void editor_scripted_flag_new_at_camera(char const *name, char const *description)
{
	long user_index = players_first_active_user();

	if (user_index != NONE)
	{
		s_observer_result const *camera = observer_get_camera(user_index);

		editor_flag_new_internal(name, description, &camera->position);
	}
}

void editor_scripted_flag_new_at_look_at_point(char const *name, char const *description)
{
	real_point3d look_at_point;

	if (user_get_look_at_point(players_first_active_user(), &look_at_point))
	{
		editor_flag_new_internal(name, description, &look_at_point);
	}
}

static void editor_flag_new_internal(char const *name, char const *description, real_point3d const *point)
{
	if (!game_in_editor())
	{
		editor_comment_definition *new_comment_flag = editor_flag_create();

		if (new_comment_flag)
		{
			csstrnzcpy(new_comment_flag->name, name, NUMBEROF(new_comment_flag->name));
			csstrnzcpy(new_comment_flag->comment, description, NUMBEROF(new_comment_flag->comment));
			new_comment_flag->position = *point;
		}
#ifndef TAG_BUILD

		remote_flag_new(name, description, point);
#endif
	}
}

#ifdef TAG_BUILD

static editor_comment_definition *editor_flag_create(void)
{
	editor_comment_definition *new_flag = NULL;
	scenario *scenario = global_scenario_try_and_get();

	if (scenario)
	{
		long index = tag_block_add_element(&scenario->comments);

		if (index != NONE)
		{
			new_flag = TAG_BLOCK_GET_ELEMENT(&scenario->comments, index, editor_comment_definition);
		}
	}

	return new_flag;
}

static editor_comment_definition const *editor_flags_get(long *flag_count)
{
	match_assert(THIS_FILE, 280, flag_count);

	editor_comment_definition const *flag_array = NULL;
	scenario *scenario = global_scenario_try_and_get();

	if (scenario)
	{
		*flag_count = scenario->comments.count;
		if (scenario->comments.count > 0)
		{
			flag_array = TAG_BLOCK_GET_RANGE(&scenario->comments, 0, scenario->comments.count, editor_comment_definition);
		}
	}
	else
	{
		*flag_count = 0;
	}

	return flag_array;
}

#else

static editor_comment_definition *editor_flag_create(void)
{
	editor_comment_definition *new_flag = NULL;

	match_assert(THIS_FILE, 254, g_cache_file_flags_count<=k_number_of_cache_file_editor_flags);

	if (g_cache_file_flags_count >= NUMBEROF(g_cache_file_flags))
	{
		console_printf("erasing comment flag '%.31s'", g_cache_file_flags[0].name);
		memmove_guarded(g_cache_file_flags, &g_cache_file_flags[1], sizeof(g_cache_file_flags) - sizeof(g_cache_file_flags[0]), g_cache_file_flags, sizeof(g_cache_file_flags) - sizeof(g_cache_file_flags[0]));
		g_cache_file_flags_count = NUMBEROF(g_cache_file_flags) - 1;
	}

	match_assert(THIS_FILE, 264, g_cache_file_flags_count<k_number_of_cache_file_editor_flags);

	if (g_cache_file_flags_count < k_number_of_cache_file_editor_flags)
	{
		new_flag = &g_cache_file_flags[g_cache_file_flags_count++];
	}

	return new_flag;
}

static editor_comment_definition const *editor_flags_get(long *flag_count)
{
	match_assert(THIS_FILE, 280, flag_count);

	editor_comment_definition const *flag_array = NULL;

	*flag_count = g_cache_file_flags_count;
	flag_array = g_cache_file_flags;

	return flag_array;
}

#endif

void editor_flag_render(char const *name, char const *description, real_point3d const *point, real_argb_color const *name_color, real_argb_color const *text_color)
{
	if (strstr(name, g_valid_flag_substring.get_string()))
	{
		editor_render_flag_internal(name, description, point, name_color, text_color);
	}
}

static void editor_render_flag_internal(char const *name, char const *description, real_point3d const *point, real_argb_color const *name_color, real_argb_color const *text_color)
{
	real_rectangle3d bounds;

	bounds.x0 = point->x - 0.1f;
	bounds.x1 = point->x + 0.1f;
	bounds.y0 = point->y - 0.1f;
	bounds.y1 = point->y + 0.1f;
	bounds.z0 = point->z - 0.1f;
	bounds.z1 = point->z + 0.1f;
	render_debug_box_outline(true, &bounds, name_color);
	render_debug_string_at_point(point, name, name_color);

	if (description && description[0])
	{
		c_static_string<259> text;

		render_debug_string_at_point(point, text.print("|n%s", description), text_color);
	}
}

void editor_flag_render_look_at_point(void)
{
	real_point3d look_at_point;

	if (user_get_look_at_point(players_first_active_user(), &look_at_point))
	{
		editor_render_flag_internal(g_default_flag_name.get_string(), g_default_flag_description.get_string(), &look_at_point, global_real_argb_blue, global_real_argb_cyan);
	}
}

void editor_flags_dump(char const *name)
{
	editor_flags_dump_named_filtered(name, name);
}

void editor_flags_dump_default(void)
{
	editor_flags_dump_named_filtered("", "");
}

void editor_flags_dump_named(char const *name)
{
	editor_flags_dump_named_filtered("", name);
}

void editor_flags_dump_named_filtered(char const *filter, char const *name)
{
	scenario *global_scenario = global_scenario_try_and_get();

	if (global_scenario)
	{
		c_static_string<256> output_name;

#ifdef _XBOX
		output_name.set("d:\\");
#elif !defined(TAG_BUILD)
		output_name.set("");
#else
		output_name.set(architect_personal_directory());
#endif
		output_name.append(scenario_get_name());
		if (name && name[0])
		{
			output_name.append("_");
			output_name.append(name);
		}

		error_geometry_initialize();
		error_geometry_set_name(output_name.get_string());
		error_geometry_set_transform(global_identity4x3);
		error_geometry_set_scale(100.0f);

		long comment_count;
		editor_comment_definition const *all_comment_flags = editor_flags_get(&comment_count);

		for (long comment_index = 0; comment_index < comment_count; comment_index++)
		{
			editor_comment_definition const *comment_flag = &all_comment_flags[comment_index];

			if (!filter || strstr(comment_flag->name, filter))
			{
				real_point3d comment_quad[4];

				comment_quad[0].x = comment_flag->position.x - 0.05f;
				comment_quad[0].y = comment_flag->position.y - 0.05f;
				comment_quad[0].z = comment_flag->position.z;
				comment_quad[1].x = comment_flag->position.x - 0.05f;
				comment_quad[1].y = comment_flag->position.y + 0.05f;
				comment_quad[1].z = comment_flag->position.z;
				comment_quad[2].x = comment_flag->position.x + 0.05f;
				comment_quad[2].y = comment_flag->position.y + 0.05f;
				comment_quad[2].z = comment_flag->position.z;
				comment_quad[3].x = comment_flag->position.x + 0.05f;
				comment_quad[3].y = comment_flag->position.y - 0.05f;
				comment_quad[3].z = comment_flag->position.z;

				error_geometry_named_polygon(comment_flag->name, NUMBEROF(comment_quad), comment_quad, global_real_argb_red);
			}
		}

		console_printf("exported '%s.wrl'", output_name.get_string());
		error_geometry_dispose();
	}
}

void editor_flags_export(char const *name)
{
	editor_flags_export_named_filtered(name, name);
}

void editor_flags_export_default(void)
{
	editor_flags_export_named_filtered("", "");
}

void editor_flags_export_named(char const *name)
{
	editor_flags_export_named_filtered("", name);
}

void editor_flags_export_named_filtered(char const *filter, char const *name)
{
	scenario *global_scenario = global_scenario_try_and_get();

	if (global_scenario)
	{
		c_static_string<256> output_name;

#ifdef _XBOX
		output_name.set("d:\\");
#elif !defined(TAG_BUILD)
		output_name.set("");
#else
		output_name.set(architect_personal_directory());
#endif
		output_name.append(scenario_get_name());
		if (name && name[0])
		{
			output_name.append("_");
			output_name.append(name);
		}
		output_name.append("_comments.txt");

		FILE *output_file;

		if (!fopen_s(&output_file, output_name.get_string(), "w"))
		{
			long comment_count;
			editor_comment_definition const *all_comment_flags = editor_flags_get(&comment_count);

			for (long comment_index = 0; comment_index < comment_count; comment_index++)
			{
				editor_comment_definition const *comment_flag = &all_comment_flags[comment_index];

				if (!filter || strstr(comment_flag->name, filter))
				{
					fprintf(output_file, "%f %f %f\n%s\n%s\n", comment_flag->position.x, comment_flag->position.y, comment_flag->position.z,
						comment_flag->name, comment_flag->comment);
				}
			}

			fclose(output_file);
			console_printf("exported '%s'", output_name.get_string());
		}
	}
}

void editor_flags_import(char const *comment_file_path)
{
#ifdef TAG_BUILD
	scenario *scenario = global_scenario_try_and_get();

	if (scenario)
	{
		c_static_string<256> comment_file_name;
		FILE *comment_file;

		comment_file_name.print("%s", comment_file_path);
		if (!fopen_s(&comment_file, comment_file_name.get_string(), "r"))
		{
			long comment_count = 0;

			while (!feof(comment_file))
			{
				long comment_index = tag_block_add_element(&scenario->comments);

				if (comment_index != NONE)
				{
					editor_comment_definition *comment = TAG_BLOCK_GET_ELEMENT(&scenario->comments, comment_index, editor_comment_definition);

					if (fscanf(comment_file, "%f %f %f\n", &comment->position.x, &comment->position.y, &comment->position.z) == 3
						&& fgets(comment->name, sizeof(comment->name), comment_file)
						&& (strchr(comment->name, '\n') || !fscanf(comment_file, "%*s\n"))
						&& fgets(comment->comment, sizeof(comment->comment), comment_file)
						&& (strchr(comment->comment, '\n') || !fscanf(comment_file, "%*s\n")))
					{
						char *line_end = strchr(comment->name, '\n');

						if (line_end)
						{
							*line_end = '\0';
						}
						line_end = strchr(comment->comment, '\n');
						if (line_end)
						{
							*line_end = '\0';
						}
					}
					else
					{
						error(_error_silent, c_string_resource(2635).c_str(), comment_count);
						tag_block_delete_element(&scenario->comments, comment_index);
						break;
					}
				}
				else
				{
					error(_error_silent, c_string_resource(2636).c_str(), comment_count);
					break;
				}

				comment_count++;
			}

			fclose(comment_file);
		}
	}
#endif
}

void render_debug_scenario_comments(void)
{
	if (render_comment_flags)
	{
		long comment_count;
		editor_comment_definition const *all_comment_flags = editor_flags_get(&comment_count);

		for (long comment_index = 0; comment_index < comment_count; comment_index++)
		{
			editor_comment_definition const *comment_flag = &all_comment_flags[comment_index];

			editor_flag_render(comment_flag->name, render_comment_flags_text ? comment_flag->comment : NULL, &comment_flag->position,
				global_real_argb_red, global_real_argb_salmon);
		}
	}

	if (enable_controller_flag_drop || render_comment_flags_look_at)
	{
		editor_flag_render_look_at_point();
	}
}
