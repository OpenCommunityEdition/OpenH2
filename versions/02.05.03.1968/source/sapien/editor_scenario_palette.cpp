/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_scenario_palette.h"

#include "math/real_math.h"
#include "sapien/bit_vector.h"
#include "sapien/editor_save.h"
#include "tag_files/tag_groups.h"

#include <malloc.h>

/* ---------- constants */

#define THIS_FILE "editor_scenario_palette.cpp"

/* ---------- code */

void editor_delete_palette_entry(tag_block *block, long index, long tag_index)
{
	match_assert(THIS_FILE, 15, tag_index!=NONE);
	match_assert(THIS_FILE, 16, index>=0&&index<block->count);
	match_assert(THIS_FILE, 17, block);

	tag_get_group_tag(tag_index);

	long count = block->count;
	long *new_indexes = (long *)_alloca(count * sizeof(long));
	long deleted_count = 0;

	for (long i = 0; i < count; i++)
	{
		if (index != NONE && i != index)
		{
			new_indexes[i] = i - deleted_count;
		}
		else
		{
			deleted_count++;
			new_indexes[i] = NONE;
		}
	}

	tag_block_indexes_adjust(tag_index, block, new_indexes, count);
	tag_block_delete_element(block, index);
	editor_set_modified(tag_index, true);
}

void editor_delete_block_elements(long tag_index, tag_block *block, bit_vector const &deleted_items)
{
	match_assert(THIS_FILE, 55, tag_index!=NONE);
	match_assert(THIS_FILE, 56, deleted_items.size()==block->count);

	long count = block->count;
	long *new_indexes = (long *)_alloca(count * sizeof(long));
	long deleted_count = 0;

	for (long i = 0; i < count; i++)
	{
		if (deleted_items.get_flag(i))
		{
			deleted_count++;
			new_indexes[i] = NONE;
		}
		else
		{
			new_indexes[i] = i - deleted_count;
		}
	}

	tag_block_indexes_adjust(tag_index, block, new_indexes, count);

	for (long index = deleted_items.last_set_flag(); index != NONE; index = deleted_items.prev_set_flag(index))
	{
		tag_block_delete_element(block, index);
	}

	editor_set_modified(tag_index, true);
}
