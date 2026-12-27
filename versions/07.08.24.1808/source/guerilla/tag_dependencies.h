#ifndef __TAG_DEPENDENCIES_H__
#define __TAG_DEPENDENCIES_H__
#pragma once

/* ---------- headers */

#include <atlstr.h>
#include <mbstring.h>
#include <set>

/* ---------- types */

/* The name and the group of a tag, which does not have to be loaded or to exist. */
class c_tag_description
{
public:
	c_tag_description(unsigned long group_tag, CAtlStringW name);
	c_tag_description(unsigned long group_tag, CAtlStringA name);

	bool operator<(c_tag_description const& other) const
	{
		bool less = false;

		if (group_tag < other.group_tag)
		{
			less = true;
		}
		else if (group_tag == other.group_tag)
		{
			if (name_checksum < other.name_checksum)
			{
				less = true;
			}
			else if (name_checksum == other.name_checksum)
			{
				less = name.CompareNoCase(other.name) < 0;
			}
		}

		return less;
	}

	CAtlStringW name;
	unsigned long group_tag;
	unsigned long name_checksum;
};

typedef bool (*tag_dependency_filter_proc)(void* context, unsigned long group_tag, char const* name);

/* ---------- prototypes */

bool get_dependent_tag_references(char const* name, unsigned long group_tag, std::set<c_tag_description>* dependencies, std::set<c_tag_description>* missing_dependencies, tag_dependency_filter_proc filter, void* filter_context, long depth);
bool get_immediate_dependent_tag_references(char const* name, unsigned long group_tag, std::set<c_tag_description>* immediate_dependency_list, tag_dependency_filter_proc filter, void* filter_context);

#endif // __TAG_DEPENDENCIES_H__
