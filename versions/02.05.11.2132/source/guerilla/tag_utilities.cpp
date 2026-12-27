/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "guerilla/tag_utilities.h"

/* ---------- code */

bool tag_is_of_tag(unsigned long group_tag, unsigned long desired_group_tag)
{
	while (group_tag != NONE && group_tag != desired_group_tag)
	{
		tag_group *group = tag_group_get(group_tag);

		group_tag = group ? group->parent_tag : NONE;
	}

	return group_tag == desired_group_tag;
}

bool tag_valid_for_tag_reference(tag_reference_definition const *definition, unsigned long group_tag)
{
	bool valid = tag_is_of_tag(group_tag, definition->group_tag);

	// the group tag itself is not compared with the list, only the list's entries with the definition
	if (!valid && definition->group_tags)
	{
		unsigned long const *valid_group_tag;

		for (valid_group_tag = definition->group_tags; !valid && *valid_group_tag != NONE; valid_group_tag++)
		{
			valid = tag_is_of_tag(*valid_group_tag, definition->group_tag);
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
