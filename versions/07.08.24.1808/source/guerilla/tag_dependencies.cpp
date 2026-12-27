/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/ansi_string.h"
#include "guerilla/tag_dependencies.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "toolbox/tag_helpers.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\tag_dependencies.cpp"

/* ---------- types */

class tag_dependency_worker
{
public:
	tag_dependency_worker(std::set<c_tag_description>* dependencies, std::set<c_tag_description>* missing_dependencies, tag_dependency_filter_proc filter, void* filter_context) :
		m_dependencies(dependencies),
		m_missing_dependencies(missing_dependencies),
		m_filter(filter),
		m_filter_context(filter_context)
	{
	}

	bool find_dependent_tag_references(CString name, unsigned long group_tag, long depth);

private:
	bool find_dependent_tag_references_recursive(long tag_index, long depth, bool unload);

	std::set<c_tag_description>* m_dependencies;
	std::set<c_tag_description>* m_missing_dependencies;
	tag_dependency_filter_proc m_filter;
	void* m_filter_context;
};

/* ---------- code */

static bool check_tag_descrption_list_for_tag(std::set<c_tag_description>* list, CString name, unsigned long group_tag)
{
	c_tag_description key_tag(group_tag, name);

	return list->find(key_tag) != list->end();
}

static void update_tag_description_list(std::set<c_tag_description>* list, CString name, unsigned long group_tag)
{
	c_tag_description to_insert(group_tag, name);

	list->insert(to_insert);

	return;
}

bool tag_dependency_worker::find_dependent_tag_references_recursive(long tag_index, long depth, bool unload)
{
	bool success = true;
	std::set<c_tag_description> pending_child_tags;

	if (depth > 0 || depth == NONE)
	{
		recursive_field_iterator field_iter(tag_index);

		field_iter.add_scan_type(_field_tag_reference);
		while (field_iter.next())
		{
			tag_reference const* reference = (tag_reference const*)field_iter.get().address;

			if (reference && reference->group_tag != NONE && reference->name_length > 0)
			{
				if (!m_filter || m_filter(m_filter_context, reference->group_tag, reference->name))
				{
					update_tag_description_list(&pending_child_tags, CString(reference->name), reference->group_tag);
				}
			}
		}
	}

	if (unload)
	{
		tag_unload(tag_index);
		tag_index = NONE;
	}

	if (depth > 0 || depth == NONE)
	{
		std::set<c_tag_description>::const_iterator end = pending_child_tags.end();

		for (std::set<c_tag_description>::const_iterator iter = pending_child_tags.begin(); iter != end; ++iter)
		{
			success = find_dependent_tag_references(iter->name, iter->group_tag, depth == NONE ? NONE : depth - 1) && success;
		}
	}

	return success;
}

bool tag_dependency_worker::find_dependent_tag_references(CString name, unsigned long group_tag, long depth)
{
	bool success = true;

	if (!tag_file_exists(group_tag, c_ansi_string(name).c_str()))
	{
		update_tag_description_list(m_missing_dependencies, name, group_tag);
		success = false;
	}
	else if (!check_tag_descrption_list_for_tag(m_dependencies, name, group_tag) && !check_tag_descrption_list_for_tag(m_missing_dependencies, name, group_tag))
	{
		bool unload = tag_loaded(group_tag, c_ansi_string(name).c_str()) == NONE;
		long tag_index = tag_load(group_tag, c_ansi_string(name).c_str(), FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_without_default_bit));

		if (tag_index != NONE)
		{
			update_tag_description_list(m_dependencies, name, group_tag);
			success = find_dependent_tag_references_recursive(tag_index, depth, unload);
			tag_index = NONE;
		}
		else
		{
			update_tag_description_list(m_missing_dependencies, name, group_tag);
			success = false;
		}
	}

	return success;
}

bool get_dependent_tag_references(char const* name, unsigned long group_tag, std::set<c_tag_description>* dependencies, std::set<c_tag_description>* missing_dependencies, tag_dependency_filter_proc filter, void* filter_context, long depth)
{
	return tag_dependency_worker(dependencies, missing_dependencies, filter, filter_context).find_dependent_tag_references(CString(name), group_tag, depth);
}

bool get_immediate_dependent_tag_references(char const* name, unsigned long group_tag, std::set<c_tag_description>* immediate_dependency_list, tag_dependency_filter_proc filter, void* filter_context)
{
	bool success = false;

	match_assert(THIS_FILE, 223, immediate_dependency_list);

	if (tag_file_exists(group_tag, name))
	{
		bool unload = tag_loaded(group_tag, name) == NONE;
		long tag_index = tag_load(group_tag, name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_without_default_bit));

		if (tag_index != NONE)
		{
			{
				recursive_field_iterator field_iter(tag_index);

				field_iter.add_scan_type(_field_tag_reference);
				while (field_iter.next())
				{
					tag_reference const* reference = (tag_reference const*)field_iter.get().address;
					void const* definition = field_iter.get().field->definition;

					if (reference && reference->group_tag != NONE && reference->name_length > 0)
					{
						if (!filter || filter(filter_context, reference->group_tag, reference->name))
						{
							update_tag_description_list(immediate_dependency_list, CString(reference->name), reference->group_tag);
						}
					}
				}
			}

			success = true;
			if (unload)
			{
				tag_unload(tag_index);
			}
		}
	}

	return success;
}
