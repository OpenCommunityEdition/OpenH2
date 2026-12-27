/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "tag_files/tag_groups.h"
#include "tool/skeletons/intermediate_skeleton.h"

#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE ".\\skeletons\\intermediate_skeleton.cpp"

enum
{
	NUMBER_OF_NODE_NAME_PREFIXES = 4,
	NUMBER_OF_NODE_NAME_POSTFIXES = 1
};

/* ---------- prototypes */

static long advanced_past_underscores(wchar_t const *string, wchar_t **out_string);

/* ---------- globals */

wchar_t const *node_name_prefixes[NUMBER_OF_NODE_NAME_PREFIXES] =
{
	L"frame",
	L"bip01",
	L"bone_",
	L"b_"
};

wchar_t const *node_name_postfixes[NUMBER_OF_NODE_NAME_POSTFIXES] =
{
	L"_atr_"
};

/* ---------- code */

intermediate_skeleton_node::intermediate_skeleton_node()
{
	name[0] = L'\0';
	original_name[0] = L'\0';
	prefix[0] = L'\0';
	postfix[0] = L'\0';
}

void intermediate_skeleton_node::name_unify()
{
	wchar_t *beginning_of_prefix;
	wchar_t *beginning_of_name;
	wchar_t temp_name[MAXIMUM_INTERMEDIATE_SKELETON_NODE_NAME_LENGTH];
	long index;
	bool found;

	csstrnzcpy(temp_name, original_name, MAXIMUM_INTERMEDIATE_SKELETON_NODE_NAME_LENGTH);
	_wcslwr_s(temp_name, MAXIMUM_INTERMEDIATE_SKELETON_NODE_NAME_LENGTH);
	for (index = 0; temp_name[index]; index++)
	{
		if (temp_name[index] == L' ' || temp_name[index] == L'-')
		{
			temp_name[index] = L'_';
		}
	}

	advanced_past_underscores(temp_name, &beginning_of_prefix);
	found = false;

	long prefix_index = 0;
	long prefix_count = NUMBER_OF_NODE_NAME_PREFIXES;

	for (prefix_index = 0; prefix_index < prefix_count; prefix_index++)
	{
		if (!_wcsnicmp(beginning_of_prefix, node_name_prefixes[prefix_index], wcslen(node_name_prefixes[prefix_index])))
		{
			wchar_t *prefix_end = beginning_of_prefix + wcslen(node_name_prefixes[prefix_index]);
			long underscore_count = advanced_past_underscores(prefix_end, &beginning_of_name);

			if (underscore_count == 0)
			{
				prefix_end--;
				if (*prefix_end != L'_')
				{
					error(_error_silent, c_string_resource(3881).c_str(), c_string_converter(original_name).get_wide(), c_string_converter(node_name_prefixes[prefix_index]).get_wide());
				}
			}
			*prefix_end = L'\0';
			found = true;
			break;
		}
	}
	if (!found)
	{
		beginning_of_prefix = NULL;
		advanced_past_underscores(temp_name, &beginning_of_name);
	}

	wchar_t *beginning_of_attributes = NULL;
	long postfix_index = 0;
	long postfix_count = NUMBER_OF_NODE_NAME_POSTFIXES;

	for (postfix_index = 0; postfix_index < postfix_count; postfix_index++)
	{
		wchar_t *postfix_start = wcsstr(name, node_name_postfixes[postfix_index]);

		if (postfix_start)
		{
			*postfix_start = L'\0';
			postfix_start += wcslen(node_name_postfixes[postfix_index]);
			beginning_of_attributes = postfix_start;
			advanced_past_underscores(beginning_of_attributes, &beginning_of_attributes);
			break;
		}
	}

	prefix[0] = L'\0';
	name[0] = L'\0';
	postfix[0] = L'\0';
	if (beginning_of_prefix)
	{
		csstrnzcpy(prefix, beginning_of_prefix, MAXIMUM_INTERMEDIATE_SKELETON_NODE_NAME_LENGTH);
	}
	if (beginning_of_name)
	{
		csstrnzcpy(name, beginning_of_name, MAXIMUM_INTERMEDIATE_SKELETON_NODE_NAME_LENGTH);
	}
	if (beginning_of_attributes)
	{
		csstrnzcpy(postfix, beginning_of_attributes, MAXIMUM_INTERMEDIATE_SKELETON_NODE_NAME_LENGTH);
	}

	original_name[MAXIMUM_INTERMEDIATE_SKELETON_NODE_NAME_LENGTH - 1] = L'\0';
	_wcslwr_s(original_name, MAXIMUM_INTERMEDIATE_SKELETON_NODE_NAME_LENGTH);
}

/* The message of 2004 gives this name. */
static long advanced_past_underscores(wchar_t const *string, wchar_t **out_string)
{
	long underscore_count = 0;

	if (!string)
	{
		error(_error_silent, c_string_resource(3880).c_str());
	}
	else
	{
		while (string[underscore_count] && string[underscore_count] == L'_')
		{
			underscore_count++;
		}

		if (out_string)
		{
			*out_string = (wchar_t *)&string[underscore_count];
		}
	}

	return underscore_count;
}

long intermediate_skeleton::get_sorted_index(long original_index)
{
	return original_to_sorted_indices.element(original_index);
}

long intermediate_skeleton::get_original_index(long sorted_index)
{
	return sorted_to_original_indices.element(sorted_index);
}

intermediate_skeleton_node *intermediate_skeleton::get_node(long node_index)
{
	return &nodes.elements[node_index];
}

intermediate_skeleton::intermediate_skeleton()
{
	checksum = 0;
	created = false;
	root_node_index = NONE;
}

long intermediate_skeleton::get_root_node_index()
{
	return root_node_index;
}

unsigned long intermediate_skeleton::get_checksum()
{
	return checksum;
}

bool intermediate_skeleton::sort_nodes_by_name(long const *node_index0, long const *node_index1, void const *data)
{
	array_template<intermediate_skeleton_node> const *nodes = (array_template<intermediate_skeleton_node> const *)data;
	intermediate_skeleton_node const *node0 = &nodes->elements[*node_index0];
	intermediate_skeleton_node const *node1 = &nodes->elements[*node_index1];

	return _wcsicmp(node0->name, node1->name) > 0;
}

bool intermediate_skeleton::update_child_sibling_indices_from_parent_index()
{
	array_template<long> last_child;

	last_child.resize(nodes.size());

	unsigned long node_index;

	for (node_index = 0; node_index < nodes.size(); node_index++)
	{
		last_child.elements[node_index] = NONE;

		intermediate_skeleton_node *node = &nodes.elements[node_index];

		node->first_child_node_index = NONE;
		node->next_sibling_node_index = NONE;
	}

	for (unsigned long node_index = 0; node_index < nodes.size(); node_index++)
	{
		intermediate_skeleton_node *node = &nodes.elements[node_index];

		if (node->parent_node_index != NONE)
		{
			long last_child_node_index = last_child.elements[node->parent_node_index];

			if (last_child_node_index == NONE)
			{
				intermediate_skeleton_node *parent_node = &nodes.elements[node->parent_node_index];

				parent_node->first_child_node_index = node_index;
			}
			else
			{
				intermediate_skeleton_node *last_child_node = &nodes.elements[last_child_node_index];

				last_child_node->next_sibling_node_index = node_index;
			}
			last_child.elements[node->parent_node_index] = node_index;
		}
	}

	return true;
}

bool intermediate_skeleton::update_parent_index_from_child_sibling_indices()
{
	bool valid = true;
	short node_index;

	for (node_index = 0; node_index < nodes.size() && valid; node_index++)
	{
		intermediate_skeleton_node *node = &nodes.elements[node_index];

		node->parent_node_index = NONE;
	}

	for (node_index = 0; node_index < nodes.size() && valid; node_index++)
	{
		intermediate_skeleton_node *node = &nodes.elements[node_index];

		if (node->first_child_node_index != NONE)
		{
			short child_node_index = (short)node->first_child_node_index;

			if (child_node_index >= 0 && nodes.size() > child_node_index)
			{
				do
				{
					intermediate_skeleton_node *child_node = &nodes.elements[child_node_index];

					if (child_node_index < 0 && nodes.size() <= child_node_index)
					{
						error(_error_silent, c_string_resource(3882).c_str(), c_string_converter(child_node->name).get_wide(), child_node_index, nodes.size());
						valid = false;
					}
					child_node->parent_node_index = node_index;
					child_node_index = (short)child_node->next_sibling_node_index;
				}
				while (child_node_index != NONE && valid);
			}
			else
			{
				error(_error_silent, c_string_resource(3883).c_str(), c_string_converter(node->name).get_wide(), child_node_index, nodes.size());
				valid = false;
			}
		}
	}

	return valid;
}

bool intermediate_skeleton::remove_duplicate_node_names()
{
	long node_index;
	wchar_t const *duplicate_substring = L"_dup";

	for (node_index = 0; node_index < nodes.count; node_index++)
	{
		intermediate_skeleton_node const *node = &nodes.element(node_index);
		wchar_t const *duplicate_string = wcsstr(node->name, duplicate_substring);

		if (duplicate_string)
		{
			duplicate_string += wcslen(duplicate_substring);
			if (_wtoi(duplicate_string))
			{
				error(_error_silent, c_string_resource(3884).c_str(), c_string_converter(node->name).get_wide());
				return false;
			}
		}
	}

	for (node_index = 0; node_index < nodes.count; node_index++)
	{
		intermediate_skeleton_node *node = &nodes.elements[node_index];
		long duplicate_count = 1;

		for (long other_node_index = node_index + 1; other_node_index < nodes.count; other_node_index++)
		{
			intermediate_skeleton_node *other_node = &nodes.element(other_node_index);

			if (!wcscmp(node->name, other_node->name))
			{
				error(_error_silent, c_string_resource(3885).c_str(), duplicate_count, c_string_converter(node->name).get_wide());

				wchar_t new_extension[MAXIMUM_INTERMEDIATE_SKELETON_NODE_NAME_LENGTH];

				csnzprintf(new_extension, MAXIMUM_INTERMEDIATE_SKELETON_NODE_NAME_LENGTH, L"_dup%d", duplicate_count++);
				csstrnzcat(other_node->name, new_extension, MAXIMUM_INTERMEDIATE_SKELETON_NODE_NAME_LENGTH);
			}
		}
	}

	return true;
}

bool intermediate_skeleton::find_root_node(long *out_root_node_index)
{
	bool valid = true;
	unsigned long node_index;
	long root_index = NONE;

	if (!out_root_node_index)
	{
		error(_error_silent, c_string_resource(3886).c_str());
		return false;
	}

	for (node_index = 0; node_index < nodes.size(); node_index++)
	{
		intermediate_skeleton_node *node = &nodes.elements[node_index];

		if (node->parent_node_index == NONE)
		{
			if (root_index == NONE)
			{
				root_index = node_index;
				if (node->next_sibling_node_index != NONE)
				{
					intermediate_skeleton_node *sibling_node = &nodes.elements[node->next_sibling_node_index];

					error(_error_silent, c_string_resource(3887).c_str(), c_string_converter(node->name).get_wide(), c_string_converter(sibling_node->name).get_wide());
					valid = false;
					break;
				}
			}
			else
			{
				intermediate_skeleton_node *root_node = &nodes.elements[root_index];

				error(_error_silent, c_string_resource(3888).c_str(), c_string_converter(node->name).get_wide(), c_string_converter(root_node->name).get_wide());
				valid = false;
				break;
			}
		}
	}

	if (root_index == NONE)
	{
		error(_error_silent, c_string_resource(3889).c_str());
		valid = false;
	}
	*out_root_node_index = root_index;

	return valid;
}

void intermediate_skeleton::assert_validity(bool sorted) const
{
	long node_index;

	for (node_index = 0; node_index < nodes.size(); node_index++)
	{
		intermediate_skeleton_node const *node = nodes.get_element(node_index);

		if (node->parent_node_index != NONE)
		{
			long child_node_index = nodes.element(node->parent_node_index).first_child_node_index;
			bool found = false;

			if (sorted)
			{
				match_assert(THIS_FILE, 429, node->parent_node_index < node_index);
			}
			while (child_node_index != NONE)
			{
				if (child_node_index == node_index)
				{
					found = true;
				}
				child_node_index = nodes.element(child_node_index).next_sibling_node_index;
			}
			match_assert(THIS_FILE, 443, found);
		}

		if (node->first_child_node_index != NONE)
		{
			match_assert(THIS_FILE, 449, nodes.element(node->first_child_node_index).parent_node_index == node_index);
			if (sorted)
			{
				match_assert(THIS_FILE, 454, node->first_child_node_index > node_index);
			}
		}

		if (node->next_sibling_node_index != NONE)
		{
			match_assert(THIS_FILE, 461, nodes.element(node->next_sibling_node_index).parent_node_index == node->parent_node_index);
			if (sorted)
			{
				match_assert(THIS_FILE, 467, _wcsicmp(node->name, nodes.elements[node->next_sibling_node_index].name) <= 0);
				match_assert(THIS_FILE, 470, node->next_sibling_node_index > node_index);
			}
		}
	}
}

bool intermediate_skeleton::process_sorted_order()
{
	if (!created)
	{
		error(_error_silent, c_string_resource(3890).c_str());
		return false;
	}

	assert_validity(false);
	sorted_to_original_indices.resize(nodes.size());
	original_to_sorted_indices.resize(nodes.size());

	/* breadth first, the children of a node by name */
	array_template<long> node_queue;
	unsigned long node_index = 0;

	node_queue.new_element() = root_node_index;
	for (; node_index < nodes.size(); node_index++)
	{
		if (node_queue.size() <= node_index)
		{
			match_vassert(THIS_FILE, 504, false, "INVALID NODE STRUCTURE");
		}

		long original_node_index = *node_queue.get_element(node_index);
		intermediate_skeleton_node *node = &nodes.elements[original_node_index];

		sorted_to_original_indices.element(node_index) = original_node_index;
		original_to_sorted_indices.element(original_node_index) = node_index;
		if (node->first_child_node_index != NONE)
		{
			array_template<long> node_name_sorter;

			node_name_sorter.new_element() = node->first_child_node_index;
			node = &nodes.elements[node->first_child_node_index];
			while (node->next_sibling_node_index != NONE)
			{
				node_name_sorter.new_element() = node->next_sibling_node_index;
				node = &nodes.elements[node->next_sibling_node_index];
			}
			node_name_sorter.sort(sort_nodes_by_name, &nodes);
			node_queue.append(&node_name_sorter);
		}
	}

	array_template<intermediate_skeleton_node> new_nodes;

	new_nodes.resize(nodes.size());
	for (unsigned long node_index = 0; node_index < nodes.size(); node_index++)
	{
		intermediate_skeleton_node const *original_node = &nodes.element(sorted_to_original_indices.elements[node_index]);
		intermediate_skeleton_node *sorted_node = &new_nodes.element(node_index);

		*sorted_node = *original_node;
		sorted_node->parent_node_index = sorted_node->parent_node_index == NONE ? NONE : original_to_sorted_indices.element(sorted_node->parent_node_index);
		sorted_node->first_child_node_index = sorted_node->first_child_node_index == NONE ? NONE : original_to_sorted_indices.element(sorted_node->first_child_node_index);
		sorted_node->next_sibling_node_index = sorted_node->next_sibling_node_index == NONE ? NONE : original_to_sorted_indices.element(sorted_node->next_sibling_node_index);
	}
	csmemcpy(nodes.elements, new_nodes.elements, nodes.element_size * nodes.size());

	update_child_sibling_indices_from_parent_index();
	assert_validity(true);
	compute_checksum();

	return true;
}

bool intermediate_skeleton::fix_clavicle_parenting()
{
	long spine_node_index = NONE;
	intermediate_skeleton_node *first_clavicle_node = NULL;
	intermediate_skeleton_node *second_clavicle_node = NULL;
	unsigned long node_index;

	for (node_index = 0; node_index < nodes.size(); node_index++)
	{
		intermediate_skeleton_node *node = &nodes.elements[node_index];

		if (wcsstr(node->name, L"spine1"))
		{
			spine_node_index = node_index;
			break;
		}
	}

	for (node_index = 0; node_index < nodes.size(); node_index++)
	{
		intermediate_skeleton_node *node = &nodes.elements[node_index];

		if (wcsstr(node->name, L"clavicle"))
		{
			first_clavicle_node = node;
			break;
		}
	}
	for (node_index++; node_index < nodes.size(); node_index++)
	{
		intermediate_skeleton_node *node = &nodes.elements[node_index];

		if (wcsstr(node->name, L"clavicle"))
		{
			second_clavicle_node = node;
			break;
		}
	}

	bool fix_parents = spine_node_index != NONE && first_clavicle_node && second_clavicle_node;
	if (fix_parents)
	{
		fix_parents = first_clavicle_node->parent_node_index != spine_node_index || second_clavicle_node->parent_node_index != spine_node_index;
		if (fix_parents)
		{
			first_clavicle_node->parent_node_index = spine_node_index;
			second_clavicle_node->parent_node_index = spine_node_index;
		}
	}

	return fix_parents;
}

bool intermediate_skeleton::fix_thigh_parenting()
{
	long pelvis_node_index = NONE;
	intermediate_skeleton_node *first_thigh_node = NULL;
	intermediate_skeleton_node *second_thigh_node = NULL;
	unsigned long node_index;

	for (node_index = 0; node_index < nodes.size(); node_index++)
	{
		intermediate_skeleton_node *node = &nodes.elements[node_index];

		if (wcsstr(node->name, L"pelvis"))
		{
			pelvis_node_index = node_index;
			break;
		}
	}

	for (node_index = 0; node_index < nodes.size(); node_index++)
	{
		intermediate_skeleton_node *node = &nodes.elements[node_index];

		if (wcsstr(node->name, L"thigh"))
		{
			first_thigh_node = node;
			break;
		}
	}
	for (node_index++; node_index < nodes.size(); node_index++)
	{
		intermediate_skeleton_node *node = &nodes.elements[node_index];

		if (wcsstr(node->name, L"thigh"))
		{
			second_thigh_node = node;
			break;
		}
	}

	bool fix_parents = pelvis_node_index != NONE && first_thigh_node && second_thigh_node;
	if (fix_parents)
	{
		fix_parents = first_thigh_node->parent_node_index != pelvis_node_index || second_thigh_node->parent_node_index != pelvis_node_index;
		if (fix_parents)
		{
			first_thigh_node->parent_node_index = pelvis_node_index;
			second_thigh_node->parent_node_index = pelvis_node_index;
		}
	}

	return fix_parents;
}
