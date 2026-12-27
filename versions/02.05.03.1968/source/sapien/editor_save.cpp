/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_save.h"

#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_persist.h"
#include "sapien/scenario_save.h"

#include "interface/terminal.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "shell/shell_xbox.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <map>

/* ---------- constants */

#define SCENARIO_EXTENSION ".scenario"
#define TAGS_DIRECTORY ".\\tags\\"

/* ---------- types */

/* visits all elements of a container: while (iter) { ...; ++iter; } */
template<typename t_container>
struct full_iterator
{
	full_iterator(t_container &container) :
		current(container.begin()),
		last(container.end())
	{
	}

	operator void const *() const
	{
		return current == last ? NULL : this;
	}

	full_iterator &operator++()
	{
		++current;

		return *this;
	}

	typename t_container::iterator current;
	typename t_container::iterator last;
};

/* ---------- prototypes */

bool editor_save_tag_scenario(void);
bool editor_save_tag_for_scenario(long tag_index);

/* ---------- globals */

static std::map<long, bool> modified_tags;

/* ---------- code */

bool editor_save_tag_scenario(void)
{
	bool success;

	editor_save_persist_data();
	success = tag_save(global_scenario_index);
	strncpy(old_map_name, tag_get_name(global_scenario_index), 255);

	return success;
}

bool editor_save_scenario(void)
{
	bool success = editor_save_scenario_resources(global_scenario_index, false, true);

	if (!tag_read_only(global_scenario_index) &&
		!tag_file_read_only(tag_get_group_tag(global_scenario_index), tag_get_name(global_scenario_index)))
	{
		success = editor_save_tag_scenario();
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

bool editor_save_tag_for_scenario(long tag_index)
{
	if (tag_get_group_tag(tag_index) == SCENARIO_GROUP_TAG)
	{
		strncpy(old_map_name, tag_get_name(global_scenario_index), 255);
		strcpy(editor_globals.options.map_name, old_map_name);
		editor_save_persist_data();

		return editor_save_scenario();
	}

	return tag_save(tag_index);
}

void editor_initialize_save_data_for_new_map(void)
{
	modified_tags.clear();
}

void editor_dispose_save_data_for_old_map(void)
{
}

bool editor_save_as_scenario(void)
{
	bool success = false;
	CFileDialog file_box(FALSE, "scenario", NULL, OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR, "scenario tags\0*.scenario", window_globals.hWnd);
	bool selected;

	file_box.m_ofn.lpstrInitialDir = directory;
	selected = file_box.DoModal(GetActiveWindow()) == IDOK;
	while (selected && !success)
	{
		char current_directory[MAX_PATH];
		char path_to[MAX_PATH];

		GetCurrentDirectory(MAX_PATH, current_directory);
		PathRelativePathTo(path_to, current_directory, FILE_ATTRIBUTE_DIRECTORY, file_box.m_ofn.lpstrFile, 0);
		if (strstr(path_to, TAGS_DIRECTORY) == path_to)
		{
			if (strstr(path_to, SCENARIO_EXTENSION) - path_to == strlen(path_to) - strlen(SCENARIO_EXTENSION))
			{
				*strstr(path_to, SCENARIO_EXTENSION) = 0;
				strncpy(editor_globals.options.map_name, &path_to[strlen(TAGS_DIRECTORY)], 255);
				tag_rename(global_scenario_index, editor_globals.options.map_name);
				success = editor_save_scenario();
				if (success)
				{
					global_editor_facade->update_undo_resource_state();
				}
				else
				{
					MessageBox(window_globals.hWnd, "The file could not be saved. Save to a different filename", "Oops", MB_OK);
					selected = file_box.DoModal(GetActiveWindow()) == IDOK;
				}
			}
		}
	}

	if (!selected)
	{
		real_argb_color white = { 1.0f, 1.0f, 1.0f, 1.0f };

		terminal_printf(&white, "save cancelled");
	}

	editor_globals.scenario_modified = editor_globals.scenario_modified && !success;

	return success;
}

void editor_set_modified(long tag_index, bool modified)
{
	modified_tags[tag_index == NONE ? global_property_information->get_active_tag_index() : tag_index] = modified;
}

bool editor_is_tag_modified(long tag_index)
{
	return modified_tags.find(tag_index) != modified_tags.end() && modified_tags[tag_index];
}

bool editor_save_tag(long tag_index)
{
	bool success = false;

	if (editor_save_tag_for_scenario(tag_index))
	{
		editor_set_modified(tag_index, false);
		success = true;
	}

	return success;
}

bool editor_save_tag_as(long tag_index)
{
	bool success = false;

	if (tag_get_group_tag(tag_index) == SCENARIO_GROUP_TAG)
	{
		CFileDialog file_box(FALSE, "scenario", NULL, OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR, "scenario tags\0*.scenario", window_globals.hWnd);
		bool selected;

		file_box.m_ofn.lpstrInitialDir = directory;
		selected = file_box.DoModal(GetActiveWindow()) == IDOK;
		while (selected && !success)
		{
			char current_directory[MAX_PATH];
			char path_to[MAX_PATH];

			GetCurrentDirectory(MAX_PATH, current_directory);
			PathRelativePathTo(path_to, current_directory, FILE_ATTRIBUTE_DIRECTORY, file_box.m_ofn.lpstrFile, 0);
			if (strstr(path_to, TAGS_DIRECTORY) == path_to)
			{
				if (strstr(path_to, SCENARIO_EXTENSION) - path_to == strlen(path_to) - strlen(SCENARIO_EXTENSION))
				{
					*strstr(path_to, SCENARIO_EXTENSION) = 0;
					tag_rename(tag_index, &path_to[strlen(TAGS_DIRECTORY)]);
					success = editor_save_tag_for_scenario(tag_index);
					if (!success)
					{
						MessageBox(window_globals.hWnd, "The file could not be saved. This isn't good. Save to a different filename", "Oops", MB_OK);
						selected = file_box.DoModal(GetActiveWindow()) == IDOK;
					}
				}
			}
		}

		if (!selected)
		{
			real_argb_color white = { 1.0f, 1.0f, 1.0f, 1.0f };

			terminal_printf(&white, "save cancelled");
		}
	}
	else
	{
		MessageBox(window_globals.hWnd, "The file is currently read-only and cannot be renamed. Try checking out the file or disable the read-only flag.", "Oops", MB_OK);
	}

	editor_set_modified(tag_index, editor_is_tag_modified(tag_index) && !success);

	return success;
}

long editor_check_should_save_tag(long tag_index)
{
	long result = 0;

	if (tag_index != NONE && editor_is_tag_modified(tag_index))
	{
		char text[256];
		int button;

		sprintf(text, "Save changes to %s.%s?", tag_get_name(tag_index), tag_group_get(tag_get_group_tag(tag_index))->name);
		button = MessageBox(window_globals.hWnd, text, "Sapien", MB_YESNOCANCEL);
		if (button == IDNO || (button == IDYES && (editor_save_tag(tag_index) || editor_save_tag_as(tag_index))))
		{
			result = 0;
		}
		else
		{
			result = 1;
		}
	}

	return result;
}

long editor_check_should_save(void)
{
	long result = 0;

	full_iterator<std::map<long, bool> > tag(modified_tags);

	while (!result && tag)
	{
		result = editor_check_should_save_tag(tag.current->first);
		++tag;
	}

	return result;
}

bool editor_save(void)
{
	return editor_save_tag(editor_get_current_tag_index());
}

bool editor_save_as(void)
{
	return editor_save_tag_as(editor_get_current_tag_index());
}
