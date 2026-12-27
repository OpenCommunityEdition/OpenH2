#ifndef __INTERMEDIATE_SKELETON_H__
#define __INTERMEDIATE_SKELETON_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_errors.h"
#include "memory/array.h"

/* ---------- constants */

enum
{
	MAXIMUM_INTERMEDIATE_SKELETON_NODE_NAME_LENGTH = 32
};

/* ---------- types */

class intermediate_skeleton_node
{
public:
	intermediate_skeleton_node();

	/* splits original_name ("bone_pelvis_atr_extra") into prefix, name and postfix */
	void name_unify();

	wchar_t name[MAXIMUM_INTERMEDIATE_SKELETON_NODE_NAME_LENGTH];
	long parent_node_index;
	long first_child_node_index;
	long next_sibling_node_index;
	wchar_t original_name[MAXIMUM_INTERMEDIATE_SKELETON_NODE_NAME_LENGTH];
	wchar_t prefix[MAXIMUM_INTERMEDIATE_SKELETON_NODE_NAME_LENGTH];
	wchar_t postfix[MAXIMUM_INTERMEDIATE_SKELETON_NODE_NAME_LENGTH];
};

/* the hierarchy of the nodes of a geometry, an animation or an animation graph, with unified names and in an order that is the same for all of them */
class intermediate_skeleton
{
public:
	/* the names of these three are ours */
	long get_sorted_index(long original_index);
	long get_original_index(long sorted_index);
	intermediate_skeleton_node *get_node(long node_index);

	intermediate_skeleton();

	long get_root_node_index();
	unsigned long get_checksum();
	bool process_sorted_order();

	template<typename t_node>
	bool create(t_node *source_nodes, long node_count);

	template<typename t_node>
	bool process_match(t_node *source_nodes, long node_count);

	/* moves the elements of an array with one element per node into the order of the skeleton */
	template<typename t_element>
	bool apply_array_reorder(t_element *elements, long element_count);

	/* reorders the source nodes and gives them the names and links of the skeleton */
	template<typename t_node>
	bool apply_node_remap(t_node *source_nodes, long node_count);

private:
	static bool sort_nodes_by_name(long const *node_index0, long const *node_index1, void const *data);

	bool update_parent_index_from_child_sibling_indices();
	bool update_child_sibling_indices_from_parent_index();
	bool remove_duplicate_node_names();
	bool find_root_node(long *out_root_node_index);
	bool fix_clavicle_parenting();
	bool fix_thigh_parenting();
	void assert_validity(bool sorted) const;
	void compute_checksum();

public:
	bool created;
	long root_node_index;
	unsigned long checksum;
	array_template<intermediate_skeleton_node> nodes;
	array_template<long> sorted_to_original_indices;
	array_template<long> original_to_sorted_indices;
};

/* ---------- templates */

template<typename t_node>
bool intermediate_skeleton::create(t_node *source_nodes, long node_count)
{
	bool success = true;
	bool has_parent_indices;
	bool has_child_sibling_indices;
	bool has_child_indices;
	bool has_sibling_indices;

	root_node_index = NONE;

	has_parent_indices = false;
	has_child_sibling_indices = false;
	has_child_indices = false;
	has_sibling_indices = false;
	for (long source_index = 0; source_index < node_count; source_index++)
	{
		t_node *source_node = &source_nodes[source_index];

		has_parent_indices = has_parent_indices || source_node->parent_node_index != NONE;
		has_child_indices = has_child_indices || source_node->first_child_node_index != NONE;
		has_sibling_indices = has_sibling_indices || source_node->next_sibling_node_index != NONE;
	}
	has_child_sibling_indices = has_child_indices || has_sibling_indices;

	if (node_count > 1 && !has_parent_indices && !has_child_sibling_indices)
	{
		error(_error_silent, c_string_resource(3891).c_str());
		success = false;
	}

	if (success)
	{
		nodes.resize(node_count);
		for (short node_index = 0; node_index < node_count; node_index++)
		{
			intermediate_skeleton_node *node = &nodes.elements[node_index];
			t_node *source_node = &source_nodes[node_index];

			csstrnzcpy(node->original_name, source_node->name, NUMBEROF(node->original_name));
			node->name_unify();
			node->parent_node_index = source_node->parent_node_index;
			node->first_child_node_index = source_node->first_child_node_index;
			node->next_sibling_node_index = source_node->next_sibling_node_index;
		}
	}

	if (success)
	{
		if (!has_parent_indices && has_child_sibling_indices)
		{
			update_parent_index_from_child_sibling_indices();
		}
		fix_clavicle_parenting();
		fix_thigh_parenting();
		update_child_sibling_indices_from_parent_index();
	}

	if (success)
	{
		success = remove_duplicate_node_names();
	}

	if (success)
	{
		success = find_root_node(&root_node_index);
	}

	if (success)
	{
		compute_checksum();
		created = true;
	}

	return success;
}

template<typename t_node>
bool intermediate_skeleton::process_match(t_node *source_nodes, long node_count)
{
	intermediate_skeleton source_skeleton;
	unsigned long node_index;
	unsigned long source_index;

	source_skeleton.create(source_nodes, node_count);

	sorted_to_original_indices.resize_fill(source_skeleton.nodes.size(), 0);
	for (source_index = 0; source_index < source_skeleton.nodes.size(); source_index++)
	{
		sorted_to_original_indices.element(source_index) = NONE;
	}

	original_to_sorted_indices.resize_fill(nodes.size(), 0);
	for (node_index = 0; node_index < nodes.size(); node_index++)
	{
		original_to_sorted_indices.element(node_index) = NONE;
	}

	for (node_index = 0; node_index < nodes.size(); node_index++)
	{
		intermediate_skeleton_node *node = &nodes.element(node_index);

		for (source_index = 0; source_index < source_skeleton.nodes.size(); source_index++)
		{
			if (!wcscmp(node->name, source_skeleton.nodes.element(source_index).name))
			{
				original_to_sorted_indices[node_index] = source_index;
				sorted_to_original_indices[source_index] = node_index;
			}
		}
	}

	nodes.resize_fill(source_skeleton.nodes.size(), 0);
	apply_array_reorder(nodes.elements, nodes.size());

	return true;
}

template<typename t_element>
bool intermediate_skeleton::apply_array_reorder(t_element *elements, long element_count)
{
	if (sorted_to_original_indices.size() > 0)
	{
		array_template<t_element> new_nodes;

		new_nodes.resize(element_count);
		for (unsigned long index = 0; index < nodes.size(); index++)
		{
			t_element *new_node = &new_nodes.elements[index];

			if (sorted_to_original_indices.elements[index] != NONE)
			{
				t_element const *element = &elements[sorted_to_original_indices.elements[index]];

				csmemcpy(new_node, element, sizeof(t_element));
			}
		}
		for (unsigned long index = 0; index < nodes.size(); index++)
		{
			t_element *element = &elements[index];
			t_element const *new_node = &new_nodes.elements[index];

			csmemcpy(element, new_node, sizeof(t_element));
		}

		return true;
	}
	else
	{
		return false;
	}
}

template<typename t_node>
bool intermediate_skeleton::apply_node_remap(t_node *source_nodes, long node_count)
{
	unsigned long node_index;

	apply_array_reorder(source_nodes, node_count);
	for (node_index = 0; node_index < nodes.size(); node_index++)
	{
		intermediate_skeleton_node *node = &nodes.elements[node_index];
		t_node *source_node = &source_nodes[node_index];

		csstrnzcpy(source_node->name, node->name, NUMBEROF(source_node->name));
		source_node->parent_node_index = node->parent_node_index;
		source_node->next_sibling_node_index = node->next_sibling_node_index;
		source_node->first_child_node_index = node->first_child_node_index;
	}

	return true;
}

#endif // __INTERMEDIATE_SKELETON_H__
