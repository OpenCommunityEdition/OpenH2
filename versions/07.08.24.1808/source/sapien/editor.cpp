/* ---------- headers */

#include "stdafx.h"

#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/progress.h"
#include "main/main_game.h"
#include "sapien/create_tool_move.h"
#include "sapien/editor.h"
#include "sapien/editor_collision_planes.h"
#include "sapien/editor_facade.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/field_information_extractor.h"
#include "sapien/tag_block_interface.h"
#include "sapien/editor_names.h"
#include "sapien/editor_persist.h"
#include "sapien/editor_renderer.h"
#include "sapien/editor_save.h"
#include "sapien/ide_frame.h"
#include "sapien/structure_cluster_renderer.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "shell/shell_xbox.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

#include <math.h>
#include <shlwapi.h>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\editor.cpp"

/* ---------- prototypes */

static void editor_progress_new(wchar_t const *description, void *user_data);
static void editor_progress_update(wchar_t const *description, wchar_t const *optional_description, real progress, void *user_data);
static void editor_progress_done(wchar_t const *description, void *user_data);

void editor_decorator_brush_initialize(void);

/* The names of these are ours. */
void editor_folders_initialize(void);
void editor_folders_dispose(void);
void editor_folders_initialize_for_new_map(void);
void editor_folders_dispose_from_old_map(void);
void editor_registry_forget_recent_tags(void);

/* in sapien_ui_extensions.cpp; these names are ours, too */
void sapien_progress_set_text(CString text);
void sapien_progress_set_range(int lower, int upper);
void sapien_progress_set_position(int position);
void sapien_progress_hide(void);

bool editor_save_scenario_resources(long scenario_index, bool split, bool save, bool save_as);
bool scenario_save_temporary(long scenario_index);
bool tag_file_checksum(unsigned long group_tag, char const *name, unsigned long *out_checksum);

/* ---------- globals */

wchar_t directory[MAX_PATH] = L"tags\\levels";
wchar_t current_directory[MAX_PATH];

render_projection editor_render_projection;
render_camera editor_render_camera;
editor_data editor_globals;
wchar_t old_map_name[256];

extern tag_block_definition editor_comment_block;

static bool map_is_changing;
static dword active_commands;

bool editor_map_is_loaded;
bool editor_is_switching_structure_bsp;

static unsigned long scenario_checksum = NONE;
static bool structure_bsp_active;
static bool ui_state_saved;

static progress_callbacks editor_progress_callbacks =
{
	editor_progress_new,
	editor_progress_update,
	editor_progress_done,
	NULL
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

/* empty and without a caller; the program shows only its place, the name is ours */
void editor_empty_function(void)
{
}

wchar_t const *editor_current_directory(void)
{
	return current_directory;
}

bool editor_get_command_active_state(dword command_index)
{
	match_line_base(69);

	match_assert(THIS_FILE, __LINE__Var + 1, command_index<NUMBER_OF_EDITOR_COMMANDS);

	return (active_commands & (1 << command_index)) != 0;
}

void editor_set_active_commands(dword commands)
{
	active_commands = editor_globals.no_render ? NONE : commands;
}

/* Asks for a scenario and gives its name without the folder of the tags and the extension. Nobody calls it; the name is ours. */
bool editor_get_scenario_name(CString &name)
{
	c_string_resource filter_from_table(2133);
	CString filter(filter_from_table.c_str());

	filter.Replace('|', '\0');

	CFileDialog file_box(TRUE, L"scenario", NULL, OFN_HIDEREADONLY | OFN_NOCHANGEDIR, filter, window_globals.hWnd);
	bool result = false;
	int length = MAX_PATH;
	wchar_t t_directory[MAX_PATH];

	if (editor_get_registry_string(L"last directory", t_directory, &length))
	{
		csstrnzcpy(directory, c_string_converter(t_directory).get_wide(), length);
	}
	else
	{
		csstrnzcpy(directory, L"tags\\scenarios", MAX_PATH);
	}

	c_string_converter directory_resolved(directory);

	file_box.m_ofn.lpstrInitialDir = directory_resolved.get_wide();

	if (file_box.DoModal(GetActiveWindow()) == IDOK)
	{
		wchar_t path[MAX_PATH];
		wchar_t path_to[MAX_PATH];

		GetCurrentDirectory(MAX_PATH, path);
		PathRelativePathTo(path_to, path, FILE_ATTRIBUTE_DIRECTORY, c_string_converter(file_box.m_ofn.lpstrFile).get_wide(), 0);
		_wcslwr_s(path_to, MAX_PATH);

		if (wcsstr(path_to, L".\\tags\\") == path_to && wcsstr(path_to, L".scenario") - path_to == wcslen(path_to) - wcslen(L".scenario"))
		{
			*wcsstr(path_to, L".scenario") = '\0';
			name = path_to + wcslen(L".\\tags\\");
			csstrnzcpy(directory, path_to, MAX_PATH);
			*wcsrchr(directory, '\\') = '\0';
			editor_set_registry_string(L"last directory", c_string_converter(directory).get_wide());
			result = true;
		}
		else
		{
			MessageBox(window_globals.hWnd, c_string_resource(2139).c_str(), c_string_resource(585).c_str(), MB_OK);
		}
	}

	return result;
}

bool editor_get_scenario(bool keep_current)
{
	bool result = false;
	c_string_resource filter_from_table(2133);
	CString filter(filter_from_table.c_str());

	filter.Replace('|', '\0');

	CFileDialog file_box(TRUE, L"scenario", NULL, OFN_HIDEREADONLY | OFN_NOCHANGEDIR, filter, window_globals.hWnd);
	int length = MAX_PATH;
	wchar_t t_directory[MAX_PATH];

	if (editor_get_registry_string(L"last directory", t_directory, &length))
	{
		csstrnzcpy(directory, c_string_converter(t_directory).get_wide(), length);
	}
	else
	{
		csstrnzcpy(directory, L"tags\\scenarios", MAX_PATH);
	}

	c_string_converter directory_resolved(directory);

	file_box.m_ofn.lpstrInitialDir = directory_resolved.get_wide();

	if (file_box.DoModal(GetActiveWindow()) == IDOK)
	{
		if (!editor_set_scenario(c_string_converter(file_box.m_ofn.lpstrFile).get_wide()))
		{
			MessageBox(window_globals.hWnd, c_string_resource(2139).c_str(), c_string_resource(585).c_str(), MB_OK);
		}

		result = true;
	}
	else if (!keep_current)
	{
		csstrnzcpy(editor_globals.options.scenario_path, L"", MAX_PATH);
	}

	return result;
}

/* Starts to load a scenario from its path. The scenario can lie below the folder of the tags or in a folder "scenarios". */
bool editor_set_scenario(wchar_t const *file_name)
{
	bool result = false;
	wchar_t path_to[MAX_PATH] = { 0 };
	wchar_t current_dir[MAX_PATH] = { 0 };

	if (file_name)
	{
		wchar_t save_path[MAX_PATH];
		wchar_t *tags_folder;
		wchar_t _scenario_full_path_lower[MAX_PATH];

		architect_set_override_directory(file_name);
		csstrnzcpy(save_path, file_name, MAX_PATH);
		tags_folder = wcsstr(save_path, L"\\tags\\");

		if (tags_folder)
		{
			*tags_folder = '\0';
		}

		architect_set_root_directory(save_path);
		GetCurrentDirectory(MAX_PATH, current_dir);
		csstrnzcpy(_scenario_full_path_lower, file_name, MAX_PATH);
		_wcslwr_s(_scenario_full_path_lower, MAX_PATH);
		_wcslwr_s(current_dir, MAX_PATH);

		if (wcsstr(_scenario_full_path_lower, current_dir))
		{
			PathRelativePathTo(path_to, current_dir, FILE_ATTRIBUTE_DIRECTORY, file_name, 0);
			csnzprintf(path_to, MAX_PATH, L"%s", path_to + 7);
		}
		else
		{
			wchar_t *scenarios_folder = wcsstr(_scenario_full_path_lower, L"scenarios\\");

			if (scenarios_folder)
			{
				csnzprintf(path_to, MAX_PATH, L"%s", scenarios_folder);
			}
			else
			{
				MessageBox(NULL, c_string_resource(2134).c_str(), c_string_resource(585).c_str(), MB_OK);
			}
		}

		if (wcsstr(file_name, L"\\tags\\") && wcsstr(path_to, L".scenario") - path_to == wcslen(path_to) - wcslen(L".scenario"))
		{
			game_options_new(&editor_globals.options);
			editor_globals.options.game_mode = 1;
			*wcsstr(path_to, L".scenario") = '\0';
			csstrnzcpy(editor_globals.options.scenario_path, path_to, MAX_PATH);
			csstrnzcpy(old_map_name, path_to, NUMBEROF(old_map_name));
			game_options_setup_default_players(1, &editor_globals.options);
			main_game_change(&editor_globals.options);
			editor_globals.scenario_modified = false;
			map_is_changing = true;
			csstrnzcpy(directory, path_to, MAX_PATH);

			wchar_t *last_slash = wcsrchr(directory, '\\');

			if (last_slash)
			{
				*last_slash = '\0';
				editor_set_registry_string(L"last directory", c_string_converter(directory).get_wide());
			}
			else
			{
				editor_set_registry_string(L"last directory", L"");
			}

			editor_registry_forget_recent_tags();
			result = true;
		}
	}

	return result;
}

/* The lower four bits are the color, the others say how often its brightness is halved. */
real_rgb_color *editor_get_palette_color(int color_index, real_rgb_color *color)
{
	match_line_base(272);

	match_assert(THIS_FILE, __LINE__Var + 21, color);

	*color = palette_colors[color_index & 0xf];

	if (color_index >> 4)
	{
		real scale = ldexp(1.0f, -color_index >> 4);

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

	editor_initialize_markers();
	editor_initialize_persist_data();
	editor_initialize_save_data();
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
	editor_dispose_save_data();
	editor_dispose_persist_data();
}

bool editor_structure_bsp_is_active(void)
{
	return structure_bsp_active;
}

void editor_initialize_for_new_map(void)
{
	static bool main_frame_initialized = false;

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
		main_frame_initialized = true;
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
	global_hierarchy_facade_interface->set_active_node_information(NULL);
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
	match_line_base(467);
	long structure_bsp_index = global_structure_bsp_index_get();

	return structure_bsp_index != NONE ?
		TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 3, global_scenario_get())->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference)->structure_bsp.index :
		NONE;
}

bool editor_should_resolve_block_references(tag_field const *block_field)
{
	return !wcschr(c_string_resource(block_field->name).c_str(), '@');
}

bool editor_should_resolve_tag_reference(tag_field const *reference_field)
{
	return !wcschr(c_string_resource(reference_field->name).c_str(), '@');
}

static void editor_progress_new(wchar_t const *description, void *user_data)
{
	sapien_progress_set_text(description);
	sapien_progress_set_range(0, 100);
}

static void editor_progress_update(wchar_t const *description, wchar_t const *optional_description, real progress, void *user_data)
{
	if (optional_description)
	{
		sapien_progress_set_text(optional_description);
	}

	sapien_progress_set_position((int)progress);
}

static void editor_progress_done(wchar_t const *description, void *user_data)
{
	sapien_progress_set_range(0, 1);
	sapien_progress_set_position(1);
	sapien_progress_hide();
}

bool editor_switch_structure_bsp(short structure_bsp_index)
{
	bool success = false;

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
	match_line_base(571);

	if (reloading_scenario)
	{
		wchar_t name[MAX_PATH];

		if (!MultiByteToWideChar(CP_UTF8, 0, tag_get_name(global_scenario_index), -1, name, MAX_PATH))
		{
			match_assert(THIS_FILE, __LINE__Var + 6, false);
		}

		main_game_reload_map_by_name(name, global_structure_bsp_index_get());
	}
}

void editor_flag_new(char const *flag_name, char const *description, real_point3d const *point)
{
	match_line_base(591);

	match_assert(THIS_FILE, __LINE__Var + 1, flag_name);
	match_assert(THIS_FILE, __LINE__Var + 2, description);
	match_assert(THIS_FILE, __LINE__Var + 3, point);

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
			}
		}
	}
}
