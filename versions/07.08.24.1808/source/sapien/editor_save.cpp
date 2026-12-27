/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_save.h"
#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"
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
#include "tag_files/tag_files_sync.h" /* The declaration count sets the order of the /ZI temporaries in editor_save_as_scenario. */
#include "tag_files/tag_groups.h"
#include "toolbox/full_iterator.h"
#include "toolbox/tag_helpers.h"

#include <set>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\editor_save.cpp"

/* ---------- prototypes */

bool editor_save_loaded_tag(long tag_index);
bool editor_save_scenario_resources(long scenario_index, bool split, bool save, bool save_as);
bool editor_save_tag_scenario(bool save_as);
void editor_registry_forget_recent_tags(void);

/* ---------- globals */

static std::set<c_tag_description> modified_tags;

/* ---------- code */

void editor_initialize_save_data(void)
{
}

void editor_dispose_save_data(void)
{
}

static bool editor_save_scenario_tag(void)
{
	match_line_base(18);

	bool success = true;

	success = tag_save(global_scenario_index);

	if (!MultiByteToWideChar(CP_UTF8, 0, tag_get_name(global_scenario_index), -1, old_map_name, 256))
	{
		match_assert(THIS_FILE, __LINE__Var + 6, false);
	}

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

bool editor_save_as_scenario(void)
{
	match_line_base(45);

	c_string_resource file_filter_from_table(2133);
	CString file_filter(file_filter_from_table.c_str());

	file_filter.Replace('|', '\0');

	bool saved = false;
	CFileDialog file_box(FALSE, L"scenario", NULL, OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR, file_filter, window_globals.hWnd);
	bool accepted;
	c_string_converter directory_resolved(directory);

	file_box.m_ofn.lpstrInitialDir = directory_resolved.get_wide();
	accepted = file_box.DoModal(GetActiveWindow()) == IDOK;

	while (accepted && !saved)
	{
		wchar_t path_to[MAX_PATH] = L"";
		wchar_t save_path[MAX_PATH] = L"";

		wcscpy_s(save_path, NUMBEROF(save_path), c_string_converter(file_box.m_ofn.lpstrFile).get_wide());
		architect_set_override_directory(save_path);
		architect_set_root_directory(save_path);

		wchar_t *tags_directory = wcsstr(save_path, L"\\tags\\");

		if (tags_directory)
		{
			wcscpy_s(path_to, NUMBEROF(path_to), tags_directory + 6);
		}
		else
		{
			MessageBox(NULL, c_string_resource(5046).c_str(), c_string_resource(585).c_str(), MB_OK);
		}

		_wcslwr_s(path_to, NUMBEROF(path_to));

		if (wcsstr(c_string_converter(file_box.m_ofn.lpstrFile).get_wide(), L"\\tags\\") &&
			wcsstr(path_to, L".scenario") - path_to == wcslen(path_to) - strlen(".scenario"))
		{
			char path_char[MAX_PATH];

			*wcsstr(path_to, L".scenario") = '\0';

			if (wcscmp(editor_globals.options.scenario_path, path_to))
			{
				csstrnzcpy(editor_globals.options.scenario_path, path_to, NUMBEROF(editor_globals.options.scenario_path));

				if (!WideCharToMultiByte(CP_UTF8, 0, editor_globals.options.scenario_path, -1, path_char, sizeof(path_char), NULL, NULL))
				{
					match_assert(THIS_FILE, __LINE__Var + 56, false);
				}

				tag_rename(global_scenario_index, path_char);
			}

			if (!WideCharToMultiByte(CP_UTF8, 0, editor_globals.options.scenario_path, -1, path_char, sizeof(path_char), NULL, NULL))
			{
				match_assert(THIS_FILE, __LINE__Var + 62, false);
			}

			saved = editor_save_tag_scenario(tag_exists('scnr', path_char));
		}

		if (!saved)
		{
			MessageBox(window_globals.hWnd, c_string_resource(5047).c_str(), c_string_resource(585).c_str(), MB_OK);
			accepted = file_box.DoModal(GetActiveWindow()) == IDOK;
		}
	}

	if (!accepted)
	{
		real_argb_color white = { 1.0f, 1.0f, 1.0f, 1.0f };

		terminal_printf(&white, c_string_resource(4116).c_str());
	}

	long tag_index = editor_get_current_tag_index();

	editor_set_modified(tag_index, editor_is_tag_modified(tag_index) && !saved);

	if (saved)
	{
		csstrnzcpy(directory, c_string_converter(file_box.m_ofn.lpstrFile).get_wide(), MAX_PATH);
	}

	return saved;
}

void editor_registry_forget_recent_tags(void)
{
	modified_tags.clear();
}

void editor_dispose_save_data_for_old_map(void)
{
}

void editor_set_modified(long tag_index, bool modified)
{
	long real_tag_index = tag_index == NONE ? global_property_information->get_active_tag_index() : tag_index;
	c_tag_description tag_desc(tag_get_group_tag(real_tag_index), CAtlStringA(tag_get_name(real_tag_index)));

	if (modified)
	{
		if (modified_tags.find(tag_desc) == modified_tags.end())
		{
			modified_tags.insert(tag_desc);
		}
	}
	else
	{
		modified_tags.erase(tag_desc);
	}
}

bool editor_is_tag_modified(long tag_index)
{
	long real_tag_index = tag_index == NONE ? global_property_information->get_active_tag_index() : tag_index;
	c_tag_description tag_desc(tag_get_group_tag(real_tag_index), CAtlStringA(tag_get_name(real_tag_index)));

	return modified_tags.find(tag_desc) != modified_tags.end();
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

bool editor_save(void)
{
	return editor_save_tag(editor_get_current_tag_index());
}

bool editor_save_as(void)
{
	return editor_save_tag_as(editor_get_current_tag_index());
}

bool editor_save_loaded_tag(long tag_index)
{
	match_line_base(205);

	bool saved = false;

	if (tag_get_group_tag(tag_index) == 'scnr')
	{
		if (!MultiByteToWideChar(CP_UTF8, 0, tag_get_name(global_scenario_index), -1, old_map_name, 256))
		{
			match_assert(THIS_FILE, __LINE__Var + 7, false);
		}

		csstrnzcpy(editor_globals.options.scenario_path, old_map_name, NUMBEROF(editor_globals.options.scenario_path));
		saved = editor_save_tag_scenario(false);
	}
	else
	{
		saved = tag_save(tag_index);
	}

	return saved;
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
	match_line_base(237);

	bool saved = false;
	unsigned long group_tag = tag_get_group_tag(tag_index);

	if (group_tag == 'scnr')
	{
		CFileDialog file_box(FALSE, L"scenario", NULL, OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR, c_string_resource(2133).c_str(), window_globals.hWnd);
		bool accepted;
		c_string_converter directory_resolved(directory);

		file_box.m_ofn.lpstrInitialDir = directory_resolved.get_wide();
		accepted = file_box.DoModal(GetActiveWindow()) == IDOK;

		while (accepted && !saved)
		{
			csstrnzcpy(directory, c_string_converter(file_box.m_ofn.lpstrFile).get_wide(), MAX_PATH);

			wchar_t path[MAX_PATH];
			wchar_t path_to[MAX_PATH];

			GetCurrentDirectory(NUMBEROF(path), path);
			PathRelativePathTo(path_to, path, FILE_ATTRIBUTE_DIRECTORY, c_string_converter(file_box.m_ofn.lpstrFile).get_wide(), 0);
			_wcslwr_s(path_to, NUMBEROF(path_to));

			if (wcsstr(path_to, L".\\tags\\") == path_to && wcsstr(path_to, L".scenario") - path_to == wcslen(path_to) - wcslen(L".scenario"))
			{
				char path_char[MAX_PATH];

				*wcsstr(path_to, L".scenario") = '\0';

				if (!WideCharToMultiByte(CP_UTF8, 0, path_to + wcslen(L".\\tags\\"), -1, path_char, sizeof(path_char), NULL, NULL))
				{
					match_assert(THIS_FILE, __LINE__Var + 35, false);
				}

				tag_rename(tag_index, path_char);
				saved = editor_save_loaded_tag(tag_index);
			}

			if (!saved)
			{
				MessageBox(window_globals.hWnd, c_string_resource(5047).c_str(), c_string_resource(585).c_str(), MB_OK);
				accepted = file_box.DoModal(GetActiveWindow()) == IDOK;
			}
		}

		if (!accepted)
		{
			real_argb_color white = { 1.0f, 1.0f, 1.0f, 1.0f };

			terminal_printf(&white, c_string_resource(4116).c_str());
		}
	}
	else
	{
		MessageBox(window_globals.hWnd, c_string_resource(2137).c_str(), c_string_resource(585).c_str(), MB_OK);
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
		wchar_t buf[256];
		int result = IDCANCEL;

		csnzprintf(buf, NUMBEROF(buf), c_string_resource(5049).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(),
			c_string_converter(tag_group_get(tag_get_group_tag(tag_index))->name).get_wide());
		result = MessageBox(window_globals.hWnd, buf, c_string_resource(1).c_str(), MB_YESNOCANCEL);

		if (result == IDNO || result == IDYES && (editor_save_tag(tag_index) || editor_save_tag_as(tag_index)))
		{
			cancelled = FALSE;
		}
		else
		{
			cancelled = TRUE;
		}
	}

	return cancelled;
}

long editor_check_should_save(void)
{
	long cancelled = FALSE;
	full_const_iterator<std::set<c_tag_description> > iter(modified_tags.begin(), modified_tags.end());

	while (!cancelled && iter)
	{
		long tag_index = tag_loaded(iter->group_tag, c_string_converter(iter->name).get_utf8());

		++iter;

		if (tag_index != NONE)
		{
			cancelled = editor_check_should_save_tag(tag_index);
		}
	}

	return cancelled;
}
