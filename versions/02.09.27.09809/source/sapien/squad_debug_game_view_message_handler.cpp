/* ---------- headers */

#include "stdafx.h"
#include "ai/ai_debug.h"
#include "ai/ai_script.h"
#include "sapien/bit_vector.h"
#include "sapien/block_element_field_extractor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_windows.h"
#include "sapien/field_information_extractor.h"
#include "sapien/hierarchy_view_message.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE ".\\squad_debug_game_view_message_handler.cpp"

enum
{
	_squad_debug_command_place = 0,
	_squad_debug_command_erase,
};

/* ---------- types */

/* Gives a variable another value until the end of the block. */
class c_temporary_flag
{
public:
	c_temporary_flag(bool &flag, bool value) :
		m_flag(&flag),
		m_old_value(flag)
	{
		flag = value;
	}

	~c_temporary_flag()
	{
		*m_flag = m_old_value;
	}

private:
	bool *m_flag;
	bool m_old_value;
};

/* How the elements of a block are named in scripts. */
struct s_squad_debug_block
{
	tag_block_definition *definition;
	long (*ai_index_from_element_index)(long element_index);
};

/* ---------- prototypes */

static long ai_index_from_squad_group_index(long squad_group_index);
static long ai_index_from_squad_index(long squad_index);

/* ---------- globals */

extern tag_block_definition squad_groups_block;
extern tag_block_definition squads_block;

static s_squad_debug_block squad_debug_blocks[] =
{
	{ &squad_groups_block, ai_index_from_squad_group_index },
	{ &squads_block, ai_index_from_squad_index },
};

/* ---------- classes */

/* Places and erases the squads that are selected in the hierarchy, with its context menu or with control-P and control-shift-P. */
class c_squad_debug_hierarchy_view_message_handler :
	public self_registered_post_handler<s_hierarchy_view_message, s_hierarchy_view_message_descriptor>,
	public CMessageFilter
{
public:
	virtual bool can_handle_type(s_hierarchy_view_message_descriptor const &descriptor)
	{
		tag_field const *fields = descriptor.extractor->get_fields();

		for (long i = 0; i < NUMBEROF(squad_debug_blocks); i++)
		{
			if (squad_debug_blocks[i].definition->current_field_set->field_ptr == fields)
			{
				m_block = &squad_debug_blocks[i];
				_Module.GetMessageLoop()->AddMessageFilter(this);
				break;
			}
		}

		return m_block != NULL;
	}

	virtual void process_post(s_hierarchy_view_message const &message)
	{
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
					c_temporary_flag print_scripting(ai_debug.print_scripting, true);
					c_temporary_flag print_placement(ai_debug.print_placement, true);

					for (long i = selected_items.first_set_flag(); i != NONE; i = selected_items.next_set_flag(i))
					{
						switch (message.selected_menu_item->command)
						{
						case _squad_debug_command_place:
							ai_scripting_place(m_block->ai_index_from_element_index(i));
							break;

						case _squad_debug_command_erase:
							ai_scripting_erase(m_block->ai_index_from_element_index(i));
							break;

						default:
							match_vwarn(THIS_FILE, 205, false, NULL);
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
		m_block = NULL;
		_Module.GetMessageLoop()->RemoveMessageFilter(this);
	}

	virtual BOOL PreTranslateMessage(MSG *message);

private:
	s_squad_debug_block const *m_block;
};

/* ---------- globals */

static c_squad_debug_hierarchy_view_message_handler squad_debug_hierarchy_view_message_handler;

/* ---------- code */

static long ai_index_from_squad_index(long squad_index)
{
	return squad_index & 0xffff;
}

static long ai_index_from_squad_group_index(long squad_group_index)
{
	return (squad_group_index & 0xffff) | 0x40000000;
}

BOOL c_squad_debug_hierarchy_view_message_handler::PreTranslateMessage(MSG *message)
{
	if (message->message == WM_KEYDOWN && editor_is_key_down(VK_CONTROL) && message->wParam == 'P')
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

		c_temporary_flag print_scripting(ai_debug.print_scripting, true);
		c_temporary_flag print_placement(ai_debug.print_placement, true);

		for (long i = selected_items.first_set_flag(); i != NONE; i = selected_items.next_set_flag(i))
		{
			if (editor_is_key_down(VK_SHIFT))
			{
				ai_scripting_erase(m_block->ai_index_from_element_index(i));
			}
			else
			{
				ai_scripting_place(m_block->ai_index_from_element_index(i));
			}
		}

		return TRUE;
	}

	return FALSE;
}
