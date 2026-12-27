/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_save.h"
#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_scenario_palette.h"
#include "sapien/scenario_block_field_extractor.h"
#include "guerilla/tag_dependencies.h"
#include "interface/terminal.h"
#include "objects/object_placement.h"
#include "scenario/scenario.h"
#include "shell/shell_xbox.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "toolbox/full_iterator.h"
#include "toolbox/tag_helpers.h"

#include <set>

/* ---------- prototypes */

bool editor_save_loaded_tag(long tag_index);
bool editor_save_scenario_resources(long scenario_index, bool split, bool save, bool save_as);
bool editor_save_tag_scenario(bool save_as);
void editor_registry_forget_recent_tags(void);

/* ---------- globals */

static std::set<c_tag_description> modified_tags;

/* ---------- code */

static bool editor_save_scenario_tag(void)
{
	bool success = tag_save(global_scenario_index);

	csstrnzcpy(old_map_name, tag_get_name(global_scenario_index), 256);

	return success;
}

bool editor_save_tag_scenario(bool save_as)
{
	bool success = editor_save_scenario_resources(global_scenario_index, false, true, save_as);

	if (!tag_read_only(global_scenario_index) && !tag_file_read_only(tag_get_group_tag(global_scenario_index), tag_get_name(global_scenario_index)))
	{
		success = editor_save_scenario_tag();
	}

	editor_globals.scenario_modified = editor_globals.scenario_modified && !success;

	return success;
}

long editor_get_current_tag_index(void)
{
	long tag_index = global_editor_facade->get_current_tag_index();

	if (tag_index == NONE)
	{
		tag_index = global_scenario_index;
	}

	return tag_index;
}

bool editor_save_loaded_tag(long tag_index)
{
	if (tag_get_group_tag(tag_index) == 'scnr')
	{
		csstrnzcpy(old_map_name, tag_get_name(global_scenario_index), 256);
		csstrnzcpy(editor_globals.options.scenario_path, old_map_name, sizeof(editor_globals.options.scenario_path));

		return editor_save_tag_scenario(false);
	}

	return tag_save(tag_index);
}

bool editor_save_as_scenario(void)
{
	bool saved = false;
	CFileDialog file_box(FALSE, "scenario", NULL, OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR, "scenario tags", window_globals.hWnd);

	file_box.m_ofn.lpstrInitialDir = directory;

	bool accepted = file_box.DoModal(GetActiveWindow()) == IDOK;

	while (accepted && !saved)
	{
		char working_directory[MAX_PATH];
		char path_to[MAX_PATH];

		GetCurrentDirectory(sizeof(working_directory), working_directory);
		PathRelativePathTo(path_to, working_directory, FILE_ATTRIBUTE_DIRECTORY, file_box.m_ofn.lpstrFile, 0);
		csstrnlwr(path_to, sizeof(path_to));

		if (strstr(path_to, ".\\tags\\") == path_to && strstr(path_to, ".scenario") - path_to == strlen(path_to) - strlen(".scenario"))
		{
			*strstr(path_to, ".scenario") = '\0';
			csstrnzcpy(editor_globals.options.scenario_path, path_to + strlen(".\\tags\\"), sizeof(editor_globals.options.scenario_path));
			tag_rename(global_scenario_index, editor_globals.options.scenario_path);
			saved = editor_save_tag_scenario(tag_exists('scnr', editor_globals.options.scenario_path));
		}

		if (saved)
		{
			global_editor_facade->update_undo_resource_state();
		}
		else
		{
			MessageBox(window_globals.hWnd, "The file could not be saved. Save to a different filename", "Oops", MB_OK);
			accepted = file_box.DoModal(GetActiveWindow()) == IDOK;
		}
	}

	if (!accepted)
	{
		real_argb_color white = { 1.0f, 1.0f, 1.0f, 1.0f };

		terminal_printf(&white, "save cancelled");
	}

	editor_globals.scenario_modified = editor_globals.scenario_modified && !saved;

	return saved;
}

void editor_registry_forget_recent_tags(void)
{
	modified_tags.clear();
}

bool editor_is_tag_modified(long tag_index)
{
	if (tag_index == NONE)
	{
		tag_index = global_property_information->get_active_tag_index();
	}

	c_tag_description tag_desc(tag_get_group_tag(tag_index), tag_get_name(tag_index));

	return modified_tags.find(tag_desc) != modified_tags.end();
}

void editor_set_modified(long tag_index, bool modified)
{
	if (tag_index == NONE)
	{
		tag_index = global_property_information->get_active_tag_index();
	}

	c_tag_description tag_desc(tag_get_group_tag(tag_index), tag_get_name(tag_index));

	if (modified)
	{
		modified_tags.insert(tag_desc);
	}
	else
	{
		modified_tags.erase(tag_desc);
	}
}

bool editor_save_tag(long tag_index)
{
	bool saved = false;

	if (editor_save_loaded_tag(tag_index))
	{
		editor_set_modified(tag_index, false);
		saved = true;
	}

	return saved;
}

bool editor_save_tag_as(long tag_index)
{
	bool saved = false;

	if (tag_get_group_tag(tag_index) == 'scnr')
	{
		CFileDialog file_box(FALSE, "scenario", NULL, OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR, "scenario tags", window_globals.hWnd);

		file_box.m_ofn.lpstrInitialDir = directory;

		bool accepted = file_box.DoModal(GetActiveWindow()) == IDOK;

		while (accepted && !saved)
		{
			char path[MAX_PATH];
			char path_to[MAX_PATH];

			GetCurrentDirectory(sizeof(path), path);
			PathRelativePathTo(path_to, path, FILE_ATTRIBUTE_DIRECTORY, file_box.m_ofn.lpstrFile, 0);
			csstrnlwr(path_to, sizeof(path_to));

			if (strstr(path_to, ".\\tags\\") == path_to && strstr(path_to, ".scenario") - path_to == strlen(path_to) - strlen(".scenario"))
			{
				*strstr(path_to, ".scenario") = '\0';
				tag_rename(tag_index, path_to + strlen(".\\tags\\"));
				saved = editor_save_loaded_tag(tag_index);
			}

			if (!saved)
			{
				MessageBox(window_globals.hWnd, "The file could not be saved. This isn't good. Save to a different filename", "Oops", MB_OK);
				accepted = file_box.DoModal(GetActiveWindow()) == IDOK;
			}
		}

		if (!accepted)
		{
			real_argb_color white = { 1.0f, 1.0f, 1.0f, 1.0f };

			terminal_printf(&white, "save cancelled");
		}
	}
	else
	{
		MessageBox(window_globals.hWnd, "The file is currently read-only and cannot be renamed. Try checking out the file or disable the read-only flag.", "Oops", MB_OK);
	}

	editor_set_modified(tag_index, editor_is_tag_modified(tag_index) && !saved);

	return saved;
}

/* returns TRUE if the user cancelled */
long editor_check_should_save_tag(long tag_index)
{
	long cancelled = FALSE;

	if (tag_index != NONE && editor_is_tag_modified(tag_index))
	{
		char buf[256];
		int result;

		csnzprintf(buf, sizeof(buf), "Save changes to %s.%s?", tag_get_name(tag_index), tag_group_get(tag_get_group_tag(tag_index))->name);
		result = MessageBox(window_globals.hWnd, buf, "Sapien", MB_YESNOCANCEL);

		cancelled = result != IDNO && (result != IDYES || !editor_save_tag(tag_index) && !editor_save_tag_as(tag_index));
	}

	return cancelled;
}

long editor_check_should_save(void)
{
	long cancelled = FALSE;
	full_iterator<std::set<c_tag_description> > iter(modified_tags.begin(), modified_tags.end());

	while (!cancelled && iter)
	{
		long tag_index = tag_loaded(iter->group_tag, iter->name);

		++iter;

		if (tag_index != NONE)
		{
			cancelled = editor_check_should_save_tag(tag_index);
		}
	}

	return cancelled;
}

bool editor_save(void)
{
	return editor_save_tag(editor_get_current_tag_index());
}

bool editor_save_as(void)
{
	return editor_save_tag_as(editor_get_current_tag_index());
}
