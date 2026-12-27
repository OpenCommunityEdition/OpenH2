/* ---------- headers */

#include "cseries/cseries.h"
#include "editor/material_string_editor.h"
#include "game/game_globals.h"
#include "game/materials.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

#include <algorithm>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\editor\\material_string_editor.cpp"

/* an item is the index of a string and this bit, if it has children */
enum
{
	_material_string_item_menu_bit = 31
};

enum
{
	k_maximum_material_types = 256
};

/* ---------- classes */

class c_material_string_compare
{
public:
	c_material_string_compare(array_template<s_material_string> const *_strings) :
		strings(_strings)
	{
	}

	bool operator()(long a, long b) const
	{
		return csstricmp(strings->get_element(a)->name, strings->get_element(b)->name) < 0;
	}

	bool operator()(long a, char const *b) const
	{
		return csstricmp(strings->get_element(a)->name, b) < 0;
	}

	bool operator()(char const *a, long b) const
	{
		return csstricmp(a, strings->get_element(b)->name) < 0;
	}

private:
	array_template<s_material_string> const *strings;
};

/* ---------- globals */

c_material_string_editor g_material_string_editor;

/* ---------- code */

static inline long material_string_item_get_index(long item)
{
	return item == NONE ? 0 : item & ~FLAG(_material_string_item_menu_bit);
}

/* frees the strings before the memory of the program is checked */
static void material_string_editor_dispose_at_exit(void)
{
	g_material_string_editor.clear();
}

void c_material_string_editor::clear(void)
{
	strings.clear();
	sorted_indices.clear();
}

void c_material_string_editor::dispose(void)
{
}

long c_material_string_editor::get_item_type(long item) const
{
	return TEST_FLAG(item, _material_string_item_menu_bit) ? _tag_string_item_group : _tag_string_item_string;
}

long c_material_string_editor::get_child_count(long item) const
{
	bool is_menu = TEST_FLAG(item, _material_string_item_menu_bit);
	long index = material_string_item_get_index(item);
	long self_count = item != NONE ? 1 : 0;

	if (is_menu && IN_RANGE(index, 0, strings.count - 1))
	{
		return strings.get_element(index)->child_count + self_count;
	}

	return 0;
}

long c_material_string_editor::get_child(long item, long child_index) const
{
	bool is_menu = TEST_FLAG(item, _material_string_item_menu_bit);
	long index;
	long self_count;
	long result;
	bool has_children;

	match_assert(THIS_FILE, 268, is_menu);

	index = material_string_item_get_index(item);
	self_count = item != NONE ? 1 : 0;
	if (child_index == 0 && item != NONE)
	{
		result = index;
	}
	else
	{
		result = strings.get_element(index)->first_child_index - self_count + child_index;
	}
	has_children = result != index && strings.get_element(result)->child_count > 0;

	return (result & ~FLAG(_material_string_item_menu_bit)) | (has_children ? FLAG(_material_string_item_menu_bit) : 0);
}

bool c_material_string_editor::get_string(long item, char *string, unsigned long size) const
{
	bool success = false;
	long index = material_string_item_get_index(item);

	if (IN_RANGE(index, 0, strings.count - 1))
	{
		s_material_string const *material_string = strings.get_element(index);

		csstrnzcpy(string, material_string->name, MIN(size, k_maximum_material_string_length));
		success = true;
	}

	return success;
}

bool c_material_string_editor::string_exists(char const *string) const
{
	return std::binary_search(const_cast<array_template<long> &>(sorted_indices).begin(), const_cast<array_template<long> &>(sorted_indices).end(), string, c_material_string_compare(&strings));
}

void c_material_string_editor::initialize(long tag_index)
{
	static bool dispose_registered;
	s_file_last_modification_date current_globals_date;
	long globals_index;

	if (!dispose_registered)
	{
		atexit(material_string_editor_dispose_at_exit);
		dispose_registered = true;
	}

	/* only when the globals changed */
	if (strings.count == 0)
	{
		get_current_file_time(&current_globals_date);
	}
	else
	{
		s_file_reference globals_reference;

		if (!tag_file_get_file_reference(&globals_reference, GAME_GLOBALS_DEFINITION_TAG, "globals\\globals")
			|| !file_get_last_modification_date(&globals_reference, &current_globals_date)
			|| file_compare_last_modification_dates(&modification_date, &current_globals_date) >= 0)
		{
			return;
		}
	}

	globals_index = tag_load(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals", FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_orphan_bit));
	if (globals_index != NONE)
	{
		s_game_globals *game_globals = (s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, globals_index);
		long material_count = game_globals->materials.count;
		long material_parent_indices[k_maximum_material_types];
		long string_parent_indices[k_maximum_material_types];
		s_material_string *root;
		long parent_index_count;
		long string_index;
		long parent_index_index;

		strings.resize_fill(material_count + 1, 0);
		root = strings.get_element(0);
		root->first_child_index = NONE;
		root->child_count = 0;
		csstrnzcpy(root->name, "<root>", sizeof(root->name));
		parent_index_count = 1;
		parent_index_index = 0;
		material_parent_indices[0] = NONE;
		string_parent_indices[0] = 0;
		string_index = 1;

		/* the children of a material follow each other */
		for (; parent_index_index < parent_index_count; parent_index_index++)
		{
			long parent_material_index = material_parent_indices[parent_index_index];
			long current_string_index = string_parent_indices[parent_index_index];

			match_assert(THIS_FILE, 150, current_string_index<=parent_index_index);

			for (long material_index = 0; material_index < material_count; material_index++)
			{
				s_global_material_definition *material = TAG_BLOCK_GET_ELEMENT(&game_globals->materials, material_index, s_global_material_definition);

				if (material->parent_type.get_index() == parent_material_index)
				{
					s_material_string *material_string;

					match_assert(THIS_FILE, 158, parent_index_count<k_maximum_material_types);

					material_parent_indices[parent_index_count] = material_index;
					string_parent_indices[parent_index_count] = string_index;

					material_string = strings.get_element(string_index);
					material_string->first_child_index = NONE;
					material_string->child_count = 0;
					string_id_get_string(material->material_name, material_string->name);

					if (current_string_index != NONE)
					{
						s_material_string *parent_string = strings.get_element(current_string_index);

						if (parent_string->first_child_index == NONE)
						{
							parent_string->first_child_index = string_index;
						}
						parent_string->child_count++;
					}

					parent_index_count++;
					string_index++;
				}
			}
		}

		for (long i = 0, string_count = strings.size(); i < string_count; i++)
		{
			s_material_string *material_string = strings.get_element(i);

			if (material_string->child_count > 0 && material_string->first_child_index != NONE)
			{
				qsort(strings.get_element(material_string->first_child_index), material_string->child_count, sizeof(s_material_string), (int (*)(void const *, void const *))strcmp);
			}
		}

		sorted_indices.resize_fill(material_count, 0);
		for (long i = 0, sorted_count = sorted_indices.size(); i < sorted_count; i++)
		{
			*sorted_indices.get_element(i) = i + 1;
		}
		std::sort(sorted_indices.begin(), sorted_indices.end(), c_material_string_compare(&strings));

		tag_unload(globals_index);
		modification_date = current_globals_date;
	}
}

#endif // TAG_BUILD
