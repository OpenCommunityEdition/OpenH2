/* ---------- headers */

#include "stdafx.h"

#include "cseries/file_change_watch.h"
#include "cseries/progress.h"
#include "main/main_game.h"
#include "sapien/create_tool_move.h"
#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_names.h"
#include "sapien/editor_persist.h"
#include "sapien/editor_render_marker_info.h"
#include "sapien/editor_renderer.h"
#include "sapien/editor_save.h"
#include "sapien/ide_frame.h"
#include "sapien/ProgressWindow.h"
#include "sapien/structure_cluster_renderer.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "shell/shell_xbox.h"
#include "tag_files/tag_groups.h"

#include <math.h>
#include <shlwapi.h>

/* ---------- prototypes */

static void editor_progress_new(char const *description, void *user_data);
static void editor_progress_update(char const *description, char const *optional_description, long percent_complete, void *user_data);
static void editor_progress_done(char const *description, void *user_data);

/* ---------- globals */

char directory[MAX_PATH] = "tags\\levels";
char current_directory[MAX_PATH];

render_projection editor_render_projection;
render_camera editor_render_camera;
editor_data editor_globals;
char old_map_name[256];

static bool map_is_changing;
static dword active_commands;
static CProgressWindow *progress_window;

bool game_is_running;

static progress_callbacks editor_progress_callbacks =
{
	editor_progress_new,
	editor_progress_update,
	editor_progress_done,
	&progress_window
};

static real_rgb_color palette_colors[16] =
{
	{1.0f, 0.0f, 0.0f},
	{0.0f, 1.0f, 0.0f},
	{0.0f, 0.0f, 1.0f},
	{1.0f, 1.0f, 0.0f},
	{1.0f, 0.0f, 1.0f},
	{0.0f, 1.0f, 1.0f},
	{1.0f, 0.5f, 0.0f},
	{0.0f, 1.0f, 0.5f},
	{0.5f, 0.0f, 1.0f},
	{1.0f, 1.0f, 0.5f},
	{1.0f, 0.5f, 1.0f},
	{0.5f, 1.0f, 1.0f},
	{1.0f, 0.25f, 0.5f},
	{0.5f, 1.0f, 0.25f},
	{0.25f, 0.5f, 1.0f},
	{1.0f, 0.25f, 0.75f}
};

/* ---------- code */

char const *editor_current_directory(void)
{
	return current_directory;
}

bool editor_get_command_active_state(dword command_index)
{
	return (active_commands & (1 << command_index)) != 0;
}

void editor_set_active_commands(dword commands)
{
	active_commands = commands;
}

/* The lower four bits are the color, the others say how often its brightness is halved. */
real_rgb_color *editor_get_palette_color(int color_index, real_rgb_color *color)
{
	*color = palette_colors[color_index & 0xf];

	if (color_index & ~0xf)
	{
		real scale = ldexp(1.0, -color_index >> 4);

		color->red *= scale;
		color->green *= scale;
		color->blue *= scale;
	}

	return color;
}

bool game_in_editor(void)
{
	return true;
}

void editor_initialize(void)
{
	file_change_watch_initialize();
	progress_set_custom_callbacks(&editor_progress_callbacks);

	editor_globals.unknown_180 = false;
	editor_globals.scenario_modified = false;

	if (!editor_globals.no_render)
	{
		editor_initialize_camera();
	}

	editor_initialize_markers();
	editor_initialize_persist_data();
	editor_initialize_marker_info();
	global_editor_facade->initialize();
}

void editor_dispose(void)
{
	global_editor_facade->dispose();
	editor_dispose_marker_info();
	editor_dispose_persist_data();
	file_change_watch_dispose();
}

void editor_initialize_for_new_map(void)
{
	static BOOL main_frame_initialized = FALSE;

	game_is_running = true;

	if (map_is_changing)
	{
		map_is_changing = false;
		editor_globals.input_deactivate_countdown = 1;
		editor_initialize_save_data_for_new_map();
	}

	if (!main_frame_initialized)
	{
		main_frame->m_hierarchy_frame.m_view.initialize_me_first();
		main_frame_initialized = TRUE;
	}

	global_editor_facade->initialize_for_new_map();
	editor_initialize_persist_data_for_new_map();
	editor_initialize_objects_for_new_map();
	editor_names_initialize_for_new_map();
}

void editor_dispose_from_old_map(void)
{
	editor_names_dispose_from_old_map();
	editor_dispose_objects_from_old_map();
	editor_dispose_persist_data_for_new_map();

	if (map_is_changing)
	{
		editor_dispose_save_data_for_old_map();
	}

	global_editor_facade->dispose_from_old_map();
	game_is_running = false;
}

void editor_initialize_for_new_structure_bsp(void)
{
	reset_cluster_render_data();
	initialize_structure_markers();
}

void editor_dispose_from_old_structure_bsp(void)
{
}

long editor_get_structure_bsp_index(void)
{
	long structure_bsp_index = global_structure_bsp_index_get();

	if (structure_bsp_index != NONE)
	{
		return TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference)->structure_bsp.index;
	}

	return NONE;
}

bool editor_should_resolve_block_references(tag_field const *block_field)
{
	return !strchr(block_field->name, '@');
}

bool editor_should_resolve_tag_reference(tag_field const *reference_field)
{
	return !strchr(reference_field->name, '@');
}

static void editor_progress_new(char const *description, void *user_data)
{
	CProgressWindow **window = (CProgressWindow **)user_data;

	*window = new CProgressWindow(*(CWindow *)main_frame, description, TRUE);
	(*window)->EnableCancelButton(FALSE);
	(*window)->SetRange(0, 100, 1);
}

static void editor_progress_update(char const *description, char const *optional_description, long percent_complete, void *user_data)
{
	CProgressWindow **window = (CProgressWindow **)user_data;

	(*window)->SetText(optional_description ? optional_description : "");
	(*window)->SetPos(percent_complete);
}

static void editor_progress_done(char const *description, void *user_data)
{
	CProgressWindow **window = (CProgressWindow **)user_data;

	delete *window;
	*window = NULL;
}

void editor_get_scenario(bool keep_current)
{
	CFileDialog file_box(TRUE, "scenario", NULL, OFN_HIDEREADONLY | OFN_NOCHANGEDIR, "scenario tags\0*.scenario", window_globals.hWnd);
	int length = sizeof(directory);

	if (!editor_get_registry_string("last directory", directory, &length))
	{
		strncpy(directory, "tags\\levels", sizeof(directory));
	}

	file_box.m_ofn.lpstrInitialDir = directory;

	if (file_box.DoModal(GetActiveWindow()) == IDOK)
	{
		char working_directory[MAX_PATH];
		char path[MAX_PATH];

		GetCurrentDirectory(sizeof(working_directory), working_directory);
		PathRelativePathTo(path, working_directory, FILE_ATTRIBUTE_DIRECTORY, file_box.m_ofn.lpstrFile, 0);
		_strlwr(path);

		if (strstr(path, ".\\tags\\") == path && strstr(path, ".scenario") - path == (long)(strlen(path) - strlen(".scenario")))
		{
			game_options_new(&editor_globals.options);
			editor_globals.options.game_mode = 4;
			*strstr(path, ".scenario") = '\0';
			strncpy(editor_globals.options.map_name, path + strlen(".\\tags\\"), sizeof(editor_globals.options.map_name) - 1);
			strncpy(old_map_name, editor_globals.options.map_name, sizeof(old_map_name));
			main_game_change(1, &editor_globals.options);
			editor_globals.scenario_modified = false;
			map_is_changing = true;

			strncpy(directory, path, sizeof(directory));
			*strrchr(directory, '\\') = '\0';
			editor_set_registry_string("last directory", directory);
		}
		else
		{
			MessageBox(window_globals.hWnd, "You tried to open a non-scenario tag. Bad!", "Oops...", MB_OK);
		}
	}
	else if (!keep_current)
	{
		strncpy(editor_globals.options.map_name, "", sizeof(editor_globals.options.map_name));
	}
}
