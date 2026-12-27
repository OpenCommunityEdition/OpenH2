/* ---------- headers */

#include "stdafx.h"
#include "editor/editor_scenario_definitions.h"
#include "sapien/assert_cast.h"
#include "sapien/bit_vector.h"
#include "sapien/cinema_save_dialog.h"
#include "sapien/editor_facade.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_save.h"
#include "sapien/filtered_block_field_extractor.h"
#include "sapien/hierarchy_view_message.h"
#include "sapien/tag_block_interface.h"
#include "shell/shell_xbox.h"

#include <limits.h>

/* ---------- constants */

enum
{
	/* the filter of the hierarchy for the folders of the scenario */
	SCENARIO_FOLDER_FILTER_TAG = 'ugly'
};

/* s_hierarchy_menu_item::command. The names are ours: only the values are known. */
enum
{
	_scenario_folder_command_new_folder = 0,
	_scenario_folder_command_delete_folder,
	_scenario_folder_command_move_to_folder,

	NUMBER_OF_SCENARIO_FOLDER_COMMANDS
};

/* ---------- prototypes/EDITOR_FOLDERS.CPP */

bool editor_folders_exist(long tag_offset);
long editor_folders_get_count(long tag_offset);
long editor_folders_get_folder(long tag_offset, long index);
void editor_folders_add_folder(long tag_offset, long folder_index);
void editor_folders_remove_folder(long folder_index);
void editor_folders_set_folder(tag_block_interface *block, bit_vector const &elements, long folder_index);

/* ---------- inline code */

inline bool extractor_is_scenario_folder(field_information_extractor *extractor)
{
	c_filtered_block_field_extractor *folder_extractor = dynamic_cast<c_filtered_block_field_extractor *>(extractor);

	return folder_extractor && folder_extractor->get_filter_tag() == SCENARIO_FOLDER_FILTER_TAG;
}

/* ---------- classes */

/* The lines of the context menu of the hierarchy that make and delete folders and move elements to them. */
class c_scenario_folder_hierarchy_view_message_handler : public self_registered_post_handler<s_hierarchy_view_message, s_hierarchy_view_message_descriptor>
{
private:
	virtual bool can_handle_type(s_hierarchy_view_message_descriptor const &descriptor)
	{
		if (!descriptor.extractor)
		{
			return false;
		}

		return editor_folders_exist((long)descriptor.extractor->get_tag_offset()) || extractor_is_scenario_folder(descriptor.extractor);
	}

	virtual void process_post(s_hierarchy_view_message const &message)
	{
		switch (message.type)
		{
		case _hierarchy_view_message_build_menu:
			if (message.extractor->can_edit())
			{
				switch (message.from_list_view)
				{
				case true:
					{
						long tag_offset = (long)message.extractor->get_tag_offset();

						if (editor_folders_exist(tag_offset))
						{
							if (extractor_is_scenario_folder(message.extractor))
							{
								message.menu_items->push_back(s_hierarchy_menu_item(this, LONG_MAX, _scenario_folder_command_move_to_folder, "Move to <root folder>", NONE));
							}
							else
							{
								message.menu_items->push_back(s_hierarchy_menu_item(this, LONG_MAX, _scenario_folder_command_new_folder, "Move to <new folder>", NONE));
							}

							long folder_count = editor_folders_get_count(tag_offset);

							if (folder_count > 0)
							{
								message.menu_items->push_back(s_hierarchy_menu_item(NULL, LONG_MAX, 0, "", NONE));

								tag_block_interface *block = message.extractor->get_tag_block();
								tag_block_interface *folder_block = block->resolve_block_reference(&g_scenario_editor_folder_block);

								for (long index = 0; index < folder_count; index++)
								{
									long folder_index = editor_folders_get_folder(tag_offset, index);
									s_scenario_editor_folder *folder = (s_scenario_editor_folder *)folder_block->get_element(folder_index);
									message.menu_items->push_back(s_hierarchy_menu_item(this, LONG_MAX, _scenario_folder_command_move_to_folder, CString("Move to ") + folder->name.get_string(), folder_index));
								}
							}
						}
					}
					break;

				case false:
					if (extractor_is_scenario_folder(message.extractor))
					{
						message.menu_items->push_back(s_hierarchy_menu_item(this, LONG_MAX, _scenario_folder_command_delete_folder, "Delete folder", NONE));
					}
					else if (editor_folders_exist((long)message.extractor->get_tag_offset()))
					{
						message.menu_items->push_back(s_hierarchy_menu_item(this, LONG_MAX, _scenario_folder_command_new_folder, "Add folder", NONE));
					}
					break;
				}
			}
			break;

		case _hierarchy_view_message_menu_item_selected:
			if (message.selected_menu_item)
			{
				switch (message.selected_menu_item->command)
				{
				case _scenario_folder_command_move_to_folder:
					{
						tag_block_interface *block = message.extractor->get_tag_block();

						if (block && message.from_list_view == true)
						{
							editor_facade_push_ui_state();
							editor_folders_set_folder(block, message.selected_items, message.selected_menu_item->data);
							editor_facade_pop_ui_state();
						}
					}
					break;

				case _scenario_folder_command_new_folder:
					{
						tag_block_interface *block = message.extractor->get_tag_block();

						if (block)
						{
							tag_block_interface *folder_block = block->resolve_block_reference(&g_scenario_editor_folder_block);

							if (folder_block && block->can_edit() && !folder_block->full())
							{
								CCinemaSaveDlg folder_name_dialog;

								folder_name_dialog.m_type = "folder name";

								if (folder_name_dialog.DoModal(GetActiveWindow()) == IDOK)
								{
									long folder_index = folder_block->add_element();

									if (folder_index != NONE)
									{
										((s_scenario_editor_folder *)folder_block->get_element(folder_index))->name.print("%s", folder_name_dialog.m_name);
										editor_folders_add_folder((long)message.extractor->get_tag_offset(), folder_index);

										if (message.from_list_view == true)
										{
											editor_folders_set_folder(block, message.selected_items, folder_index);
										}

										global_editor_facade->navigate_to_new_folder(folder_index);
									}
								}
							}
						}
					}
					break;

				case _scenario_folder_command_delete_folder:
					if (extractor_is_scenario_folder(message.extractor))
					{
						c_filtered_block_field_extractor *folder_extractor = assert_cast<c_filtered_block_field_extractor *>(message.extractor);
						bit_vector filtered_elements(folder_extractor->get_count());

						for (long index = 0, count = folder_extractor->get_count(); index < count; index++)
						{
							filtered_elements.set_flag(index, folder_extractor->can_display_element(index));
						}

						e_shell_user_choice choice = filtered_elements.first_set_flag() != NONE ?
							shell_ask_user("Would you like to delete all the items in this folder?", "", _shell_query_yes_no_cancel) :
							_shell_user_yes;

						if (choice != _shell_user_cancel)
						{
							editor_set_modified(folder_extractor->get_tag_index(), true);
							editor_facade_push_ui_state();

							if (choice == _shell_user_yes)
							{
								folder_extractor->get_tag_block()->delete_elements(filtered_elements);
							}

							editor_folders_remove_folder(folder_extractor->get_filter_value());
							editor_facade_pop_ui_state();
						}
					}
					break;
				}
			}
			break;
		}
	}

	virtual void cleanup_handler()
	{
	}
};

/* ---------- globals */

static c_scenario_folder_hierarchy_view_message_handler global_scenario_folder_hierarchy_view_message_handler;
