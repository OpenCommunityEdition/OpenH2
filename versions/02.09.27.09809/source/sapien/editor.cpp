/* ---------- headers */

#include "stdafx.h"

#include "cseries/file_change_watch.h"
#include "cseries/progress.h"
#include "main/main_game.h"
#include "sapien/create_tool_move.h"
#include "sapien/editor.h"
#include "sapien/editor_collision_planes.h"
#include "sapien/editor_facade.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/field_information_extractor.h"
#include "sapien/tag_block_interface.h"
#include "networking/tools/remote_command.h"
#include "sapien/editor_names.h"
#include "sapien/editor_persist.h"
#include "sapien/editor_renderer.h"
#include "sapien/editor_save.h"
#include "sapien/ide_frame.h"
#include "sapien/ProgressWindow.h"
#include "sapien/structure_cluster_renderer.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "shell/shell_xbox.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

#include <math.h>
#include <shlwapi.h>

/* ---------- prototypes */

static void editor_progress_new(char const *description, void *user_data);
static void editor_progress_update(char const *description, char const *optional_description, long percent_complete, void *user_data);
static void editor_progress_done(char const *description, void *user_data);

void editor_decorator_brush_initialize(void);

/* The names of these are ours. */
void editor_folders_initialize(void);
void editor_folders_dispose(void);
void editor_folders_initialize_for_new_map(void);
void editor_folders_dispose_from_old_map(void);
void editor_registry_forget_recent_tags(void);

bool editor_save_scenario_resources(long scenario_index, bool split, bool save, bool save_as);
bool scenario_save_temporary(long scenario_index);
bool tag_file_checksum(unsigned long group_tag, char const *name, unsigned long *out_checksum);

/* ---------- globals */

char directory[MAX_PATH] = "tags\\levels";
char current_directory[MAX_PATH];

render_projection editor_render_projection;
render_camera editor_render_camera;
editor_data editor_globals;
char old_map_name[256];

extern tag_block_definition editor_comment_block;

static bool map_is_changing;
static dword active_commands;
static CProgressWindow *progress_window;

bool editor_map_is_loaded;
bool editor_is_switching_structure_bsp;

static unsigned long scenario_checksum = NONE;
static bool structure_bsp_active;
static bool ui_state_saved;
static bool exit_requested;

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
	if (editor_globals.no_render)
	{
		active_commands = NONE;
	}
	else
	{
		active_commands = commands;
	}
}

bool editor_switch_structure_bsp(short structure_bsp_index)
{
	bool success;

	editor_is_switching_structure_bsp = true;
	success = scenario_switch_structure_bsp(structure_bsp_index);
	editor_is_switching_structure_bsp = false;

	return success;
}

void editor_prepare_for_tag_reload(bool reloading_scenario)
{
	if (reloading_scenario)
	{
		unsigned long scenario_file_checksum;

		editor_save_scenario_resources(global_scenario_index, false, false, false);

		/* What is in the editor is kept as a temporary scenario, but not when somebody has changed the file. */
		if (!tag_file_checksum(tag_get_group_tag(global_scenario_index), tag_get_name(global_scenario_index), &scenario_file_checksum) || scenario_file_checksum == scenario_checksum)
		{
			scenario_set_name_on_reload(tag_get_name(global_scenario_index));
			scenario_save_temporary(global_scenario_index);
		}
	}
}

void editor_handle_tag_reload(bool reloading_scenario)
{
	if (reloading_scenario)
	{
		main_game_reload_map_by_name(tag_get_name(global_scenario_index), global_structure_bsp_index_get());
	}
}

void editor_flag_new(char const *flag_name, char const *description, real_point3d const *point)
{
	tag_block_interface *comments = find_block_interface(global_scenario_index, &editor_comment_block);

	if (comments)
	{
		global_editor_facade->navigate_to_block(comments, NONE);
		global_editor_facade->perform_navigation();

		if (global_editor_facade->get_field_extractor() && comments == global_editor_facade->get_field_extractor()->get_tag_block())
		{
			long index = global_editor_facade->add_item(true);

			if (index != NONE)
			{
				editor_comment_definition *comment = (editor_comment_definition *)comments->get_element(index);

				csstrnzcpy(comment->name, flag_name, sizeof(comment->name));
				csstrnzcpy(comment->comment, description, sizeof(comment->comment));
				comment->position = *point;
				global_game_view_facade->set_selection(index, true);
				global_editor_facade->activate_selection();
				remote_camera_delay_update();
			}
		}
	}
}

/* The lower four bits are the color, the others say how often its brightness is halved. */
real_rgb_color *editor_get_palette_color(int color_index, real_rgb_color *color)
{
	*color = palette_colors[color_index & 0xf];

	if (color_index & ~0xf)
	{
		real scale = ldexpf(1.0f, -color_index >> 4);

		color->red *= scale;
		color->green *= scale;
		color->blue *= scale;
	}

	return color;
}

bool game_in_editor(void)
{
	return !editor_globals.no_render;
}

void editor_initialize(void)
{
	progress_set_custom_callbacks(&editor_progress_callbacks);

	editor_globals.unknown_180 = false;
	editor_globals.scenario_modified = false;

	if (!editor_globals.no_render)
	{
		editor_initialize_camera();
	}

	file_change_watch_initialize();
	editor_initialize_markers();
	editor_initialize_persist_data();
	editor_collision_planes_initialize();
	editor_decorator_brush_initialize();
	global_editor_facade->initialize();
	editor_folders_initialize();
	ui_state_saved = false;
}

void editor_dispose(void)
{
	editor_folders_dispose();
	editor_facade_delete_ui_states();
	global_editor_facade->dispose();
	editor_collision_planes_dispose();
	editor_dispose_persist_data();
	file_change_watch_dispose();
}

bool editor_structure_bsp_is_active(void)
{
	return structure_bsp_active;
}

void editor_initialize_for_new_map(void)
{
	static BOOL main_frame_initialized = FALSE;

	editor_map_is_loaded = true;
	structure_bsp_active = false;

	if (!tag_file_checksum(tag_get_group_tag(global_scenario_index), tag_get_name(global_scenario_index), &scenario_checksum))
	{
		scenario_checksum = NONE;
	}

	if (map_is_changing)
	{
		map_is_changing = false;
		editor_globals.input_deactivate_countdown = 1;
	}

	if (!main_frame_initialized)
	{
		main_frame->m_hierarchy_frame.m_view.initialize_me_first();
		main_frame_initialized = TRUE;
	}

	if (!ui_state_saved)
	{
		global_editor_facade->initialize_for_new_map();
	}

	editor_initialize_persist_data_for_new_map();
	editor_initialize_objects_for_new_map();
	editor_collision_planes_initialize_for_new_map();
	editor_folders_initialize_for_new_map();
}

void editor_dispose_from_old_map(void)
{
	scenario_checksum = NONE;
	editor_map_is_loaded = false;
	structure_bsp_active = false;
	editor_folders_dispose_from_old_map();
	editor_collision_planes_dispose_from_old_map();
	editor_names_dispose_from_old_map();
	editor_dispose_objects_from_old_map();
	editor_dispose_persist_data_for_new_map();

	if (map_is_changing)
	{
		editor_dispose_save_data_for_old_map();
	}

	if (!ui_state_saved)
	{
		global_editor_facade->dispose_from_old_map();
	}
}

void editor_initialize_for_new_structure_bsp(void)
{
	editor_reregister_objects();
	structure_bsp_active = true;
	editor_names_initialize_for_new_map();
	reset_cluster_render_data();
	initialize_structure_markers();

	if (ui_state_saved)
	{
		editor_facade_pop_ui_state();
		ui_state_saved = false;
	}
	else
	{
		global_editor_facade->reset_views(true);
	}
}

/* The views get back what they showed when the new structure is there. */
void editor_dispose_from_old_structure_bsp(void)
{
	ui_state_saved = true;
	editor_facade_push_ui_state();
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
	return true;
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

/* Starts to load a scenario from its path. Only a scenario below the folder of the tags can be opened. */
bool editor_set_scenario(char const *file_name)
{
	bool result = false;
	char path_to[MAX_PATH] = "";
	char current_dir[MAX_PATH] = "";

	if (file_name)
	{
		GetCurrentDirectory(sizeof(current_dir), current_dir);
		PathRelativePathTo(path_to, current_dir, FILE_ATTRIBUTE_DIRECTORY, file_name, 0);
		csstrnlwr(path_to, sizeof(path_to));

		if (strstr(path_to, ".\\tags\\") == path_to && strstr(path_to, ".scenario") - path_to == (long)(strlen(path_to) - strlen(".scenario")))
		{
			game_options_new(&editor_globals.options);
			result = true;
			editor_globals.options.game_mode = 1;
			*strstr(path_to, ".scenario") = '\0';
			csstrnzcpy(editor_globals.options.scenario_path, path_to + strlen(".\\tags\\"), sizeof(editor_globals.options.scenario_path));
			csstrnzcpy(old_map_name, editor_globals.options.scenario_path, sizeof(old_map_name));
			game_options_setup_default_players(1, &editor_globals.options);
			main_game_change(&editor_globals.options);
			editor_globals.scenario_modified = false;
			map_is_changing = true;

			csstrnzcpy(directory, path_to, sizeof(directory));
			*strrchr(directory, '\\') = '\0';
			editor_set_registry_string("last directory", directory);
			editor_registry_forget_recent_tags();
		}
	}

	return result;
}

void editor_get_scenario(bool keep_current)
{
	CFileDialog file_box(TRUE, "scenario", NULL, OFN_HIDEREADONLY | OFN_NOCHANGEDIR, "scenario tags\0*.scenario", window_globals.hWnd);
	int length = sizeof(directory);

	if (!editor_get_registry_string("last directory", directory, &length))
	{
		csstrnzcpy(directory, "tags\\scenarios", sizeof(directory));
	}

	file_box.m_ofn.lpstrInitialDir = directory;

	if (file_box.DoModal(GetActiveWindow()) == IDOK)
	{
		if (!editor_set_scenario(file_box.m_ofn.lpstrFile))
		{
			MessageBox(window_globals.hWnd, "You tried to open a non-scenario tag. Bad! (or set your working directory fool!)", "Oops...", MB_OK);
		}
	}
	else if (!keep_current)
	{
		csstrnzcpy(editor_globals.options.scenario_path, "", sizeof(editor_globals.options.scenario_path));
	}
}

bool editor_exit_requested(void)
{
	return exit_requested;
}

void editor_set_exit_requested(bool requested)
{
	exit_requested = requested;
}
