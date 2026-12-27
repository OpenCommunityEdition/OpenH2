/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "guerilla/GridCtrl.h"
#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_reference_grid_field_editor.h"
#include "guerilla/tag_utilities.h"

#include <afxdlgs.h>

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\tag_reference_grid_field_editor.cpp"

enum
{
	/* the grid sets this bit instead of sending a character when the user presses a button in the cell */
	_edit_cell_as_custom_bit = 31,

	MAXIMUM_FILE_NAME_LENGTH = 255
};

/* ---------- code */

static short build_groups(const tag_reference_definition* definition, short maximum_group_count, const tag_group** const groups)
{
	short group_count = 0;

	match_afx_assert(THIS_FILE, 24, definition);
	if (definition->group_tag != NONE)
	{
		const tag_group* group = tag_group_get(definition->group_tag);

		if (group)
		{
			match_afx_assert(THIS_FILE, 34, group_count < maximum_group_count);
			if (group_count < maximum_group_count)
			{
				groups[group_count++] = group;
			}
			for (short child_index = 0; child_index < group->child_count; child_index++)
			{
				const tag_group* child_group = tag_group_get(group->child_tags[child_index]);

				if (child_group && !child_group->child_count)
				{
					match_afx_assert(THIS_FILE, 44, group_count < maximum_group_count);
					if (group_count < maximum_group_count)
					{
						groups[group_count++] = child_group;
					}
				}
			}
		}
	}
	else if (definition->group_tags && definition->group_tags[0] != NONE)
	{
		for (short index = 0; definition->group_tags[index] != NONE; index++)
		{
			const tag_group* group = tag_group_get(definition->group_tags[index]);

			if (group)
			{
				match_afx_assert(THIS_FILE, 62, group_count < maximum_group_count);
				if (group_count < maximum_group_count)
				{
					groups[group_count++] = group;
				}
				for (short child_index = 0; child_index < group->child_count; child_index++)
				{
					const tag_group* child_group = tag_group_get(group->child_tags[child_index]);

					if (child_group && !child_group->child_count)
					{
						match_afx_assert(THIS_FILE, 72, group_count < maximum_group_count);
						if (group_count < maximum_group_count)
						{
							groups[group_count++] = child_group;
						}
					}
				}
			}
		}
	}
	else
	{
		for (const tag_group* group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
		{
			if (!group->child_count)
			{
				match_afx_assert(THIS_FILE, 87, group_count < maximum_group_count);
				if (group_count < maximum_group_count)
				{
					groups[group_count++] = group;
				}
			}
		}
	}

	return group_count;
}

bool tag_reference_grid_field_editor::can_edit_cell(bool read_only, unsigned int character) const
{
	return !read_only || !TEST_FLAG(character, _edit_cell_as_custom_bit);
}

void tag_reference_grid_field_editor::start_editing(CGridCtrl* grid, const RECT& rectangle, long row, long column, field_information* field, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state, unsigned int first_character)
{
	if (field->address)
	{
		const tag_reference* reference = (const tag_reference*)field->address;

		if (TEST_FLAG(first_character, _edit_cell_as_custom_bit))
		{
			CString filter;

			{
				const short maximum_group_count = 128;
				const tag_group* groups[maximum_group_count];
				short group_count = build_groups((const tag_reference_definition*)field->field->definition, maximum_group_count, groups);

				filter += c_string_resource(25).c_str();
				for (short index = 0; index < group_count; index++)
				{
					filter += index == 0 ? "|" : ";";
					filter += "*.";
					filter += groups[index]->name;
				}
				filter += "||";
			}

			{
				CString path = path_from_name_and_group(reference->name, tag_group_get(reference->group_tag));
				CFileDialog file_box(TRUE, NULL, path, OFN_ENABLESIZING | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST, filter);
				CString default_path = path_get_default_directory(tag_reference_definition_get_group_tag((const tag_reference_definition*)field->field->definition));
				wchar_t* reference_lpstrFile = NULL;

				if (!reference->name_length)
				{
					file_box.GetOFN().lpstrInitialDir = default_path;
					reference_lpstrFile = new wchar_t[MAXIMUM_FILE_NAME_LENGTH + 1];
					match_assert(THIS_FILE, 152, reference_lpstrFile != NULL);
					file_box.GetOFN().lpstrFile = reference_lpstrFile;
					file_box.GetOFN().lpstrFile[0] = 0;
					file_box.GetOFN().nMaxFile = MAXIMUM_FILE_NAME_LENGTH;
				}
				if (file_box.DoModal() == IDOK)
				{
					CString name;
					const tag_group* group;

					if (path_to_name_and_group(c_string_converter(file_box.GetPathName()).get_wide(), name, &group))
					{
						char tag_buffer[5];
						CString relative_path;

						relative_path.Format(_T("%s,%s"), name, c_string_converter(tag_to_string(group->group_tag, tag_buffer)).get_wide());

						grid->SetItemText(row, column, relative_path);
					}
				}

				if (reference_lpstrFile)
				{
					delete reference_lpstrFile;
				}
			}
		}
		else if (reference->name_length)
		{
			AfxGetApp()->OpenDocumentFile(path_from_name_and_group(reference->name, tag_group_get(reference->group_tag)));
		}
	}
}

bool tag_reference_grid_field_editor::active() const
{
	return false;
}

void tag_reference_grid_field_editor::end_editing(bool cancel)
{
}
