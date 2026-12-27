/* ---------- headers */

#include "stdafx.h"

#include "sapien/bit_vector.h"
#include "sapien/editor_save.h"
#include "sapien/editor_windows.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/field_information_extractor.h"
#include "sapien/game_view_interface.h"
#include "sapien/game_view_message.h"
#include "sapien/generic_blackboard.h"
#include "sapien/tag_block_interface.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\firing_point_game_view_message_handler.cpp"

/* ---------- classes */

/* In 2004 it set the areas of firing positions with the wheel and with control + N, and told the ai when points were moved or deleted. All that belongs
to the AI is gone, what is left does next to nothing. */
class ai_point_game_view_message_handler :
	public self_registered_game_view_message_handler,
	public self_registered_post_handler<field_editing_message, field_editing_descriptor>
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor)
	{
		return false;
	}

	virtual void process_post(game_view_message const &message)
	{
		if (message.field_extractor->can_edit())
		{
			tag_block_interface *block = message.field_extractor->get_tag_block();

			if (message.type == _game_view_message_mouse_wheel)
			{
				long index;

				for (index = message.selection.first_set_flag(); index != NONE; index = message.selection.next_set_flag(index))
				{
				}

				if (message.focus_index != NONE)
				{
					editor_set_modified(NONE, true);
				}

				message.view->update(true);
			}
			else if (message.type == _game_view_message_key_down)
			{
				if (block->count() && message.key == 'N' && editor_is_key_down(VK_CONTROL))
				{
				}
			}
		}
	}

	virtual void post_handler<game_view_message, game_view_message_descriptor>::cleanup_handler()
	{
	}

	virtual bool can_handle_type(field_editing_descriptor const &descriptor)
	{
		return get_tag_edit_type(descriptor.block) != NONE;
	}

	virtual void process_post(field_editing_message const &message)
	{
		long active_tag_edit_type = get_tag_edit_type(message.block);

		switch (message.type)
		{
			/* what is left of another case */
			break;

		case _field_editing_message_items_deleted:
			match_assert(THIS_FILE, 272, active_tag_edit_type!=NONE);
			break;
		}
	}

	virtual void post_handler<field_editing_message, field_editing_descriptor>::cleanup_handler()
	{
	}

	long get_tag_edit_type(tag_block_interface *block) const
	{
		long tag_edit_type = 0;

		return tag_edit_type;
	}
};

/* ---------- globals */

static ai_point_game_view_message_handler firing_point_handler;
