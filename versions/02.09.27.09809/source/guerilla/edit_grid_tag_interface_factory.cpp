/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_group_template_list.h"
#include "guerilla/edit_grid_tag_interface_factory.h"
#include "guerilla/guerilla_application.h"

/* ---------- code */

CString tag_path_to_edit_grid_path(char const *path)
{
	tag_group const *group;
	CString result;
	CString name;

	if (path_to_name_and_group(path, name, &group) && tag_template_definition_get(group->group_tag))
	{
		result = path;
	}

	if (result.IsEmpty())
	{
		result = strrchr(path, '.') + 1;
	}

	return result;
}
