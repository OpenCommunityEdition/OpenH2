/* ---------- headers */

#include "stdafx.h"
#include "sapien/bit_vector.h"
#include "sapien/block_element_field_extractor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_windows.h"
#include "sapien/field_information_extractor.h"
#include "sapien/hierarchy_view_message.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\squad_debug_game_view_message_handler.cpp"

enum
{
	_squad_debug_command_place = 0,
	_squad_debug_command_erase,
};

/* ---------- types */

struct s_squad_debug_block;

/* ---------- prototypes */

long squad_debug_squad_group_stub(void);
long squad_debug_squad_stub(void);

/* ---------- classes */

/* Placed and erased the squads that are selected in the hierarchy, with its context menu or with control-P and control-shift-P. The tools of 2007 have no AI any more: the
	frame is left, and nothing sets m_squad_debugger. */
class c_squad_debug_hierarchy_view_message_handler :
	public self_registered_post_handler<s_hierarchy_view_message, s_hierarchy_view_message_descriptor>,
	public CMessageFilter
{
public:
	virtual bool can_handle_type(s_hierarchy_view_message_descriptor const &descriptor)
	{
		if (!descriptor.extractor)
		{
			return false;
		}

		tag_field const *fields = descriptor.extractor->get_fields();

		return m_squad_debugger != NULL;
	}

	virtual void process_post(s_hierarchy_view_message const &message)
	{
		match_assert(THIS_FILE, 177, m_squad_debugger);

		switch (message.type)
		{
		case _hierarchy_view_message_build_menu:
			if (message.menu_items)
			{
				message.menu_items->push_back(s_hierarchy_menu_item(this, 0, _squad_debug_command_place, "Place squads", NONE));
				message.menu_items->push_back(s_hierarchy_menu_item(this, 0, _squad_debug_command_erase, "Erase squads", NONE));
			}
			break;

		case _hierarchy_view_message_menu_item_selected:
			if (message.selected_menu_item)
			{
				bit_vector selected_items;
				block_element_field_extractor *extractor = dynamic_cast<block_element_field_extractor *>(global_editor_facade->get_field_extractor());

				if (extractor)
				{
					selected_items.resize(extractor->get_index() + 1);
					selected_items.clear();
					selected_items.set_flag(extractor->get_index(), true);
				}
				else
				{
					selected_items = global_editor_facade->get_current_selection();
				}

				if (selected_items.set_flag_count())
				{
					for (long i = selected_items.first_set_flag(); i != NONE; i = selected_items.next_set_flag(i))
					{
						switch (message.selected_menu_item->command)
						{
						case _squad_debug_command_place:
							continue;

						case _squad_debug_command_erase:
							continue;

						default:
							match_vwarn(THIS_FILE, 236, false, NULL);
							break;
						}
					}
				}
			}
			break;
		}
	}

	virtual void cleanup_handler()
	{
		m_squad_debugger = NULL;
		_Module.GetMessageLoop()->RemoveMessageFilter(this);
	}

	virtual BOOL PreTranslateMessage(MSG *message);

private:
	s_squad_debug_block const *m_squad_debugger;
};

/* ---------- globals */

static c_squad_debug_hierarchy_view_message_handler squad_debug_hierarchy_view_message_handler;

/* ---------- code */

/* Nothing calls these two: they stand where 2004 has ai_index_from_squad_index and ai_index_from_squad_group_index. Names and arguments are unknown. */
long squad_debug_squad_stub(void)
{
	return 1;
}

long squad_debug_squad_group_stub(void)
{
	return 1;
}

BOOL c_squad_debug_hierarchy_view_message_handler::PreTranslateMessage(MSG *message)
{
	switch (message->message)
	{
	case WM_KEYDOWN:
		if (editor_is_key_down(VK_CONTROL))
		{
			switch (message->wParam)
			{
			case 'P':
				{
					bit_vector selected_items;
					block_element_field_extractor *extractor = dynamic_cast<block_element_field_extractor *>(global_editor_facade->get_field_extractor());

					if (extractor)
					{
						selected_items.resize(extractor->get_index() + 1);
						selected_items.clear();
						selected_items.set_flag(extractor->get_index(), true);
					}
					else
					{
						selected_items = global_editor_facade->get_current_selection();
					}

					for (long i = selected_items.first_set_flag(); i != NONE; i = selected_items.next_set_flag(i))
					{
						editor_is_key_down(VK_SHIFT);
					}

					return TRUE;
				}
			}
		}
		break;
	}

	return FALSE;
}
