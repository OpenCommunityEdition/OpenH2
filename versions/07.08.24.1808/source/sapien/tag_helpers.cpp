/* ---------- headers */

#include "stdafx.h"
#include "sapien/tag_helpers.h"

#include "architect/h2alang/h2alang.h"
#include "tag_files/tag_groups.h"
#include "tool/tags_interface.h"

#include <algorithm>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\tag_helpers.cpp"

/* ---------- prototypes */

static short build_tag_reference_groups(tag_reference_definition const &definition, short maximum_group_count, tag_group const *groups[]);
static CString path_from_name_and_group(char const *name, tag_group const *group);
static BOOL path_to_name_and_group(char const *path, CString &name, tag_group const **group);

/* ---------- code */

static short build_tag_reference_groups(tag_reference_definition const &definition, short maximum_group_count, tag_group const *groups[])
{
	match_line_base(92);

	short group_count = 0;

	if (definition.group_tag != NONE)
	{
		tag_group const *group = tag_group_get(definition.group_tag);

		if (group)
		{
			match_assert(THIS_FILE, __LINE__Var + 11, group_count<maximum_group_count);

			if (group_count < maximum_group_count)
			{
				groups[group_count++] = group;
			}

			for (short child_index = 0; child_index < group->child_count; child_index++)
			{
				tag_group const *child_group = tag_group_get(group->child_tags[child_index]);

				if (child_group)
				{
					match_assert(THIS_FILE, __LINE__Var + 20, group_count<maximum_group_count);

					if (group_count < maximum_group_count)
					{
						groups[group_count++] = child_group;
					}
				}
			}
		}
	}
	else if (definition.group_tags && definition.group_tags[0] != NONE)
	{
		for (short index = 0; definition.group_tags[index] != NONE; index++)
		{
			tag_group const *group = tag_group_get(definition.group_tags[index]);

			if (group)
			{
				match_assert(THIS_FILE, __LINE__Var + 38, group_count<maximum_group_count);

				if (group_count < maximum_group_count)
				{
					groups[group_count++] = group;
				}

				for (short child_index = 0; child_index < group->child_count; child_index++)
				{
					tag_group const *child_group = tag_group_get(group->child_tags[child_index]);

					if (child_group)
					{
						match_assert(THIS_FILE, __LINE__Var + 47, group_count<maximum_group_count);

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
		tag_group const *group;

		for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
		{
			match_assert(THIS_FILE, __LINE__Var + 60, group_count<maximum_group_count);

			if (group_count < maximum_group_count)
			{
				groups[group_count++] = group;
			}
		}
	}

	return group_count;
}

static CString path_from_name_and_group(char const *name, tag_group const *group)
{
	CString path;

	if (strlen(name))
	{
		GetCurrentDirectory(MAX_PATH, path.GetBuffer(MAX_PATH));
		path.ReleaseBuffer();
		path.MakeLower();
		path += "\\tags\\";
		path += name;

		if (group)
		{
			path += '.';
			path += group->name;
		}
	}

	return path;
}

static BOOL path_to_name_and_group(char const *path, CString &name, tag_group const **group)
{
	CString directory;

	name = path;
	name.MakeLower();
	*group = NULL;
	GetCurrentDirectory(MAX_PATH, directory.GetBuffer(MAX_PATH));
	directory.ReleaseBuffer();
	directory.MakeLower();
	directory += "\\tags\\";

	int index = name.Find(directory);

	if (index == 0)
	{
		name.Delete(0, directory.GetLength());
		index = name.ReverseFind('.');

		if (index != -1)
		{
			*group = tags_interface::find_tag_group(c_string_converter(name.Right(name.GetLength() - index - 1)).get_utf8());
			name = name.Left(index)
;

			return *group != NULL;
		}
	}

	return FALSE;
}

bool browse_for_tag_reference(tag_reference_definition const &definition, tag_reference *reference)
{
	CString filter;
	bool success = false;
	short const maximum_group_count = 64;
	tag_group const *groups[maximum_group_count];
	short group_count = build_tag_reference_groups(definition, maximum_group_count, groups);

	filter += "tags";

	for (short group_index = 0; group_index < group_count; group_index++)
	{
		filter += group_index == 0 ? "|" : ";";
		filter += "*.";
		filter += groups[group_index]->name;
	}

	filter += "||";

	TCHAR *buffer = filter.GetBuffer(filter.GetLength() + 1);
	TCHAR *separator = buffer;

	while ((separator = _tcschr(separator, '|')) != NULL)
	{
		*separator++ = '\0';
	}

	{
		CString path = path_from_name_and_group(reference->name, tag_group_get(reference->group_tag));
		CFileDialog file_box(TRUE, NULL, path, OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY, filter);

		while (!success && file_box.DoModal() == IDOK)
		{
			CString name;
			tag_group const *group;

			if (path_to_name_and_group(c_string_converter(file_box.m_ofn.lpstrFile).get_utf8(), name, &group) &&
				std::find(groups, groups + group_count, group) != groups + group_count)
			{
				tag_reference_set(reference, group->group_tag, c_string_converter(name).get_utf8());
				success = true;
			}
			else
			{
				CString msgbox_text;

				msgbox_text.Format(_T("'%s' is not a valid tag"), file_box.m_ofn.lpstrFile);
				MessageBox(NULL, msgbox_text, c_string_resource(585).c_str(), MB_OK);
			}
		}
	}

	filter.ReleaseBuffer();

	return success;
}
