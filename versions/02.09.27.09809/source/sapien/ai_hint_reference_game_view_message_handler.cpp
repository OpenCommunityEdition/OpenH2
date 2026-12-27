/* ---------- headers */

#include "stdafx.h"
#include "sapien/bit_vector.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/generic_blackboard.h"
#include "sapien/tag_block_interface.h"
#include "tag_files/tag_groups.h"
#include "toolbox/tag_helpers.h"

/* ---------- constants */

#define THIS_FILE ".\\ai_hint_reference_game_view_message_handler.cpp"

/* ---------- prototypes */

bool tag_field_matches_block_definition(tag_field const *field, tag_block_definition const *block_definition);

static void delete_orphaned_hints(tag_block_interface *hint_block);

/* ---------- classes */

/* Deletes the elements of a block of hints when the last hint that refers to them is gone. */
template<tag_block_definition &hint_block_definition>
class ai_hint_field_edit_message_handler : public self_registered_post_handler<field_editing_message, field_editing_descriptor>
{
private:
	virtual bool can_handle_type(field_editing_descriptor const &descriptor)
	{
		bool found = false;
		tag_field const *fields = descriptor.block ? descriptor.block->get_fields() : NULL;

		if (fields)
		{
			c_tag_field_scanner scanner(fields, NULL);

			scanner.add_scan_type(_field_short_block_index);
			scanner.add_scan_type(_field_short_block_index_custom_search);
			scanner.add_scan_type(_field_long_block_index);
			scanner.add_scan_type(_field_long_block_index_custom_search);

			while (scanner.next())
			{
				if (tag_field_matches_block_definition(scanner.field(), &hint_block_definition))
				{
					found = true;
					break;
				}
			}
		}

		return found;
	}

	virtual void process_post(field_editing_message const &message)
	{
		switch (message.type)
		{
		case _field_editing_message_items_deleted:
			delete_orphaned_hints(message.block->resolve_block_reference(&hint_block_definition));
			break;
		}
	}

	virtual void cleanup_handler()
	{
	}
};

/* ---------- globals */

extern tag_block_definition user_hint_line_segment_block;
extern tag_block_definition user_hint_parallelogram_block;

static ai_hint_field_edit_message_handler<user_hint_parallelogram_block> global_parallelogram_hint_handler;
static ai_hint_field_edit_message_handler<user_hint_line_segment_block> global_line_segment_hint_handler;

/* ---------- code */

static void delete_orphaned_hints(tag_block_interface *hint_block)
{
	if (hint_block)
	{
		long hint_count = hint_block->count();
		dynamic_array_wrapper<long> hint_references;

		hint_block->get_block_element_references(&hint_references);

		bit_vector orphaned_hints;

		orphaned_hints.resize(hint_block->count());

		match_assert(THIS_FILE, 23, orphaned_hints.size()==hint_references.size());

		for (long index = 0; index < hint_count; ++index)
		{
			if (hint_references[index] <= 0)
			{
				orphaned_hints.set_flag(index, true);
			}
		}

		if (orphaned_hints.first_set_flag() != NONE)
		{
			hint_block->delete_elements(orphaned_hints);
		}
	}
}
