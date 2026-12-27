/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_group_template_list.h"
#include "guerilla/edit_grid_tag_interface_factory.h"
#include "guerilla/guerilla_application.h"

/* ---------- code */

CString tag_path_to_edit_grid_path(wchar_t const *path)
{
	CString edit_grid_path;
	CString tag_name;
	tag_group const *group;

	if (path_to_name_and_group(path, tag_name, &group) && tag_template_definition_get(group->group_tag))
	{
		edit_grid_path = path;
	}

	if (edit_grid_path.IsEmpty())
	{
		edit_grid_path = wcsrchr(path, L'.') + 1;
	}

	return edit_grid_path;
}
