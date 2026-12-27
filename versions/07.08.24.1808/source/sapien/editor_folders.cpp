/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_folders.h"
#include "sapien/bit_vector.h"
#include "sapien/block_field_extractor.h"
#include "sapien/tag_block_interface.h"
#include "tag_files/tag_groups.h"
#include "toolbox/tag_helpers.h"

/* the order of the temporaries in editor_folders_update depends on the number of declarations in front: these two headers were chosen because their number fits, nothing else shows them */
#include "sapien/editor_save.h"
#include "sapien/scenario_object_collection.h"

#include <algorithm>
#include <deque>
#include <map>
#include <set>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\editor_folders.cpp"

/* ---------- types */

/* The field of a block that holds the index of the folder of an element. The names of the members are guesses. */
struct s_folder_offset
{
	tag_field const *field;
	long offset;
};

typedef std::map<tag_block_definition const *, s_folder_offset> folder_offset_map;
typedef std::map<__int64, std::deque<long> > editor_folder_map;


/* ---------- globals */

extern tag_block_definition g_scenario_editor_folder_block;

static folder_offset_map g_editor_folder_fields;

/* the folders that the elements of a block use */
static editor_folder_map g_editor_folders;

/* ---------- code */

void editor_folders_initialize()
{
}

void editor_folders_initialize_for_new_map()
{
}

void editor_folders_dispose_from_old_map()
{
	g_editor_folders.clear();
}

void editor_folders_dispose()
{
	g_editor_folder_fields.clear();
}

void editor_folders_update(long tag_offset, tag_block_interface *block)
{
	match_line_base(62);

	bool found = false;
	tag_block_definition const *block_definition = block->get_definition();
	folder_offset_map::const_iterator offset_iter = g_editor_folder_fields.find(block_definition);

	if (offset_iter == g_editor_folder_fields.end())
	{
		c_tag_field_scanner folder_index_scanner(block->get_definition()->current_field_set->field_ptr, NULL);

		folder_index_scanner.add_scan_type(_field_char_block_index);
		folder_index_scanner.add_scan_type(_field_short_block_index);
		folder_index_scanner.add_scan_type(_field_long_block_index);

		while (folder_index_scanner.next())
		{
			if (folder_index_scanner.definition() == &g_scenario_editor_folder_block)
			{
				s_folder_offset offset;

				offset.field = folder_index_scanner.field();
				offset.offset = folder_index_scanner.offset();
				offset_iter = g_editor_folder_fields.insert(std::make_pair(block_definition, offset)).first;
				found = true;
				break;
			}
		}
	}
	else
	{
		found = true;
	}

	if (found && g_editor_folders.find(tag_offset) == g_editor_folders.end())
	{
		tag_block_interface *folder_interface = block->resolve_block_reference(&g_scenario_editor_folder_block);

		match_assert(THIS_FILE, __LINE__Var + 33, folder_interface);

		long folder_count = folder_interface->count();
		s_folder_offset offset = offset_iter->second;
		std::set<long> folder_indices;

		for (long i = 0, count = block->count(); i < count; i++)
		{
			void *element = block->get_element(i);
			long folder_index = tag_field_get_block_index(offset.field, offset_pointer(element, offset.offset));

			if (IN_RANGE(folder_index, 0, folder_count - 1))
			{
				folder_indices.insert(folder_index);
			}
		}

		g_editor_folders[tag_offset].assign(folder_indices.begin(), folder_indices.end());
	}
}

void editor_folders_set_folder(tag_block_interface *block, bit_vector const &elements, long folder_index)
{
	folder_offset_map::const_iterator iter = g_editor_folder_fields.find(block->get_definition());

	if (iter != g_editor_folder_fields.end())
	{
		s_folder_offset const &offset = iter->second;

		for (long index = elements.first_set_flag(); index != NONE; index = elements.next_set_flag(index))
		{
			void *element = block->get_element(index);
			void *address = offset_pointer(element, offset.offset);

			tag_field_set_block_index(offset.field, address, folder_index);
		}
	}
}

bool editor_folders_exist(long tag_offset)
{
	return g_editor_folders.find(tag_offset) != g_editor_folders.end();
}

long editor_folders_get_folder(long tag_offset, long index)
{
	long folder_index = NONE;
	editor_folder_map::const_iterator folder_iter = g_editor_folders.find(tag_offset);

	if (folder_iter != g_editor_folders.end() && IN_RANGE(index, 0, (long)folder_iter->second.size() - 1))
	{
		folder_index = folder_iter->second[index];
	}

	return folder_index;
}

long editor_folders_get_count(long tag_offset)
{
	long count = NONE;
	editor_folder_map::const_iterator folder_iter = g_editor_folders.find(tag_offset);

	if (folder_iter != g_editor_folders.end())
	{
		count = folder_iter->second.size();
	}

	return count;
}

void editor_folders_add_folder(long tag_offset, long folder_index)
{
	editor_folder_map::iterator folder_iter = g_editor_folders.find(tag_offset);

	if (folder_iter != g_editor_folders.end())
	{
		folder_iter->second.push_back(folder_index);
	}
}

void editor_folders_remove_folder(long folder_index)
{
	editor_folder_map::iterator folder_iter = g_editor_folders.begin();
	editor_folder_map::iterator const end = g_editor_folders.end();

	for (; folder_iter != end; ++folder_iter)
	{
		folder_iter->second.erase(std::remove(folder_iter->second.begin(), folder_iter->second.end(), folder_index), folder_iter->second.end());
	}
}
