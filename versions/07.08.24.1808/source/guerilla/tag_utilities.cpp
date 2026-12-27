/* ---------- headers */

#include "stdafx.h"
#include <atlstr.h>
#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "guerilla/tag_utilities.h"

#ifndef _AFX
// sapien has no MFC: the string of ATL, not that of WTL
using ATL::CString;
#endif

/* ---------- code */

bool tag_valid_for_tag_reference(tag_reference_definition const *definition, unsigned long group_tag)
{
	bool valid = tag_is_of_tag(group_tag, definition->group_tag);

	// the group tag itself is not compared with the list, only the list's entries with the definition
	if (!valid && definition->group_tags)
	{
		unsigned long const *valid_group_tag = definition->group_tags;

		while (!valid && *valid_group_tag != NONE)
		{
			valid = tag_is_of_tag(*valid_group_tag, definition->group_tag);
			valid_group_tag++;
		}
	}

	return valid;
}

bool tag_field_visible(tag_field const *field)
{
	bool visible = true;

	switch (field->id)
	{
	case 'fnin':
	case 'fnir':
	case 'fnom':
	case 'fnop':
		visible = false;
		break;
	}

	return visible;
}

unsigned long tag_reference_definition_get_group_tag(tag_reference_definition const *definition)
{
	unsigned long group_tag = NONE;

	if (definition->group_tag != NONE)
	{
		group_tag = definition->group_tag;
	}

	return group_tag;
}

::CString tag_group_get_name(unsigned long group_tag)
{
	::CString name;
	tag_group *group = tag_group_get(group_tag);

	if (group)
	{
		name = group->name;
	}
	else
	{
		CStringA nameA(name);

		tag_to_string(group_tag, nameA.GetBuffer(5));
		nameA.ReleaseBuffer();
		name = nameA;
	}

	return name;
}
