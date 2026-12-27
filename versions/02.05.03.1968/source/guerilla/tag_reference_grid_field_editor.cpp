/* ---------- headers */

#include "stdafx.h"
#include "guerilla/GridCtrl.h"
#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_reference_grid_field_editor.h"

#include <afxdlgs.h>
#include <malloc.h>

/* ---------- constants */

enum
{
	/* what the grid sends instead of a character when the user presses the button in the cell */
	k_edit_cell_as_custom_character = 0xF00DD00F,

	MAXIMUM_REFERENCED_GROUPS = 128,
	MAXIMUM_FILE_NAME_LENGTH = 255
};

/* ---------- code */

static short build_groups(const tag_reference_definition* definition, short maximum_group_count, const tag_group** const groups)
{
	short group_count = 0;

	if (definition->group_tag != NONE)
	{
		const tag_group* group = tag_group_get(definition->group_tag);

		if (group)
		{
			if (group_count < maximum_group_count)
			{
				groups[group_count++] = group;
			}
			for (short child_index = 0; child_index < group->child_count; child_index++)
			{
				const tag_group* child_group = tag_group_get(group->child_tags[child_index]);

				if (child_group && group_count < maximum_group_count)
				{
					groups[group_count++] = child_group;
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
				if (group_count < maximum_group_count)
				{
					groups[group_count++] = group;
				}
				for (short child_index = 0; child_index < group->child_count; child_index++)
				{
					const tag_group* child_group = tag_group_get(group->child_tags[child_index]);

					if (child_group && group_count < maximum_group_count)
					{
						groups[group_count++] = child_group;
					}
				}
			}
		}
	}
	else
	{
		const tag_group* group = NULL;

		while ((group = tag_group_get_next(group)) != NULL)
		{
			if (group_count < maximum_group_count)
			{
				groups[group_count++] = group;
			}
		}
	}

	return group_count;
}

bool tag_reference_grid_field_editor::can_edit_cell(bool read_only, unsigned int character) const
{
	return !read_only || character != k_edit_cell_as_custom_character;
}

void tag_reference_grid_field_editor::start_editing(CGridCtrl* grid, const RECT& rectangle, long row, long column, field_information* field, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state, unsigned int first_character)
{
	const tag_reference* reference = (const tag_reference*)field->address;

	if (reference)
	{
		if (first_character == k_edit_cell_as_custom_character)
		{
			CString filter;

			{
				const tag_group* groups[MAXIMUM_REFERENCED_GROUPS];
				short group_count = build_groups((const tag_reference_definition*)field->field->definition, MAXIMUM_REFERENCED_GROUPS, groups);

				filter += "tags";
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
				CFileDialog file_box(TRUE, NULL, path, OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST, filter);

				if (!reference->name_length)
				{
					file_box.GetOFN().lpstrInitialDir = path_get_default_directory();
					file_box.GetOFN().lpstrFile = (char*)_alloca(MAXIMUM_FILE_NAME_LENGTH + 1);
					file_box.GetOFN().lpstrFile[0] = '\0';
					file_box.GetOFN().nMaxFile = MAXIMUM_FILE_NAME_LENGTH;
				}
				if (file_box.DoModal() == IDOK)
				{
					CString name;
					const tag_group* group;

					if (path_to_name_and_group(file_box.GetPathName(), name, &group))
					{
						char tag_buffer[5];

						CString relative_path = name + "," + tag_to_string(group->group_tag, tag_buffer);

						grid->SetItemText(row, column, relative_path);
					}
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
