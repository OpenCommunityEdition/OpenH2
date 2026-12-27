/* ---------- headers */

#include "stdafx.h"
#include "sapien/tag_helpers.h"

#include "tag_files/tag_groups.h"
#include "tool/tags_interface.h"

#include <algorithm>

/* ---------- constants */

#define THIS_FILE ".\\tag_helpers.cpp"

enum
{
	MAXIMUM_TAG_REFERENCE_GROUPS = 64
};

/* ---------- prototypes */

static short build_tag_reference_groups(tag_reference_definition const &definition, short maximum_group_count, tag_group const *groups[]);
static CString path_from_name_and_group(char const *name, tag_group const *group);
static BOOL path_to_name_and_group(char const *path, CString &name, tag_group const **group);

/* ---------- code */

static short build_tag_reference_groups(tag_reference_definition const &definition, short maximum_group_count, tag_group const *groups[])
{
	short group_count = 0;
	short child_index;

	if (definition.group_tag != NONE)
	{
		tag_group const *group = tag_group_get(definition.group_tag);

		if (group)
		{
			match_assert(THIS_FILE, 100, group_count<maximum_group_count);

			if (group_count < maximum_group_count)
			{
				groups[group_count++] = group;
			}

			for (child_index = 0; child_index < group->child_count; child_index++)
			{
				tag_group const *child_group = tag_group_get(group->child_tags[child_index]);

				if (child_group)
				{
					match_assert(THIS_FILE, 109, group_count<maximum_group_count);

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
		short index;

		for (index = 0; definition.group_tags[index] != NONE; index++)
		{
			tag_group const *group = tag_group_get(definition.group_tags[index]);

			if (group)
			{
				match_assert(THIS_FILE, 127, group_count<maximum_group_count);

				if (group_count < maximum_group_count)
				{
					groups[group_count++] = group;
				}

				for (child_index = 0; child_index < group->child_count; child_index++)
				{
					tag_group const *child_group = tag_group_get(group->child_tags[child_index]);

					if (child_group)
					{
						match_assert(THIS_FILE, 136, group_count<maximum_group_count);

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
			match_assert(THIS_FILE, 149, group_count<maximum_group_count);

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

	if (name.Find(directory) == 0)
	{
		int extension_index;

		name.Delete(0, directory.GetLength());
		extension_index = name.ReverseFind('.');

		if (extension_index != -1)
		{
			*group = tags_interface::find_tag_group(name.Right(name.GetLength() - extension_index - 1));
			name = name.Left(extension_index);

			return *group != NULL;
		}
	}

	return FALSE;
}

bool browse_for_tag_reference(tag_reference_definition const &definition, tag_reference *reference)
{
	CString filter;
	bool success = false;
	tag_group const *groups[MAXIMUM_TAG_REFERENCE_GROUPS];
	short group_count = build_tag_reference_groups(definition, MAXIMUM_TAG_REFERENCE_GROUPS, groups);
	short group_index;
	char *separator;

	filter += "tags";

	for (group_index = 0; group_index < group_count; group_index++)
	{
		filter += group_index == 0 ? "|" : ";";
		filter += "*.";
		filter += groups[group_index]->name;
	}

	filter += "||";

	separator = filter.GetBuffer(filter.GetLength() + 1);

	for (separator = strchr(separator, '|'); separator; separator = strchr(separator + 1, '|'))
	{
		*separator = '\0';
	}

	{
		CString path = path_from_name_and_group(reference->name, tag_group_get(reference->group_tag));
		CFileDialog file_box(TRUE, NULL, path, OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY, filter);

		do
		{
			if (file_box.DoModal() == IDOK)
			{
				CString name;
				tag_group const *group;

				if (path_to_name_and_group(file_box.m_ofn.lpstrFile, name, &group) &&
					std::find(groups, groups + group_count, group) != groups + group_count)
				{
					tag_reference_set(reference, group->group_tag, name);
					success = true;
				}
				else
				{
					CString msgbox_text;

					msgbox_text.Format("'%s' is not a valid tag", file_box.m_ofn.lpstrFile);
					MessageBox(NULL, msgbox_text, "Ooops", MB_OK);
				}
			}
			else
			{
				break;
			}
		}
		while (!success);
	}

	filter.ReleaseBuffer();

	return success;
}
