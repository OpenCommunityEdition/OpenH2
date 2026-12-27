/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_facade.h"

#include <algorithm>
#include <deque>
#include <map>

#include <boost/bind.hpp>
#include <boost/scoped_ptr.hpp>
#include <boost/shared_ptr.hpp>

#include "architect/h2alang/h2alang.h"
#include "main/main_game.h"
#include "math/real_math.h"
#include "sapien/bit_vector.h"
#include "sapien/counting_iterator.h"
#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_persist.h"
#include "sapien/editor_save.h"
#include "sapien/editor_view_interface.h"
#include "sapien/editor_view_undo.h"
#include "sapien/editor_windows.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/field_information_extractor.h"
#include "sapien/generic_blackboard.h"
#include "sapien/hierarchy_view.h"
#include "sapien/item_transactions.h"
#include "sapien/node_information_facade.h"
#include "sapien/object_editing_message_board.h"
#include "sapien/selection_updater.h"
#include "sapien/tag_block_interface.h"
#include "sapien/undo_redo_deletion.h"
#include "sapien/utility_wrappers.h"
#include "scenario/scenario.h"
#include "scenario/scenario_resource_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tool_files_windows.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\editor_facade.cpp"

enum
{
	MAXIMUM_NUMBER_OF_UNDO_STATES = 100,
	MAXIMUM_NUMBER_OF_NAVIGATION_STATES = 10
};

/* ---------- code */

unsigned long editor_get_modifier_keys(void)
{
	unsigned long modifier_keys = 0;

	SET_FLAG(modifier_keys, _editor_modifier_key_control_bit, editor_is_key_down(VK_CONTROL));
	SET_FLAG(modifier_keys, _editor_modifier_key_shift_bit, editor_is_key_down(VK_SHIFT));
	SET_FLAG(modifier_keys, _editor_modifier_key_alt_bit, editor_is_key_down(VK_MENU));

	return modifier_keys;
}

/* ---------- types */

/* What is active while no node is selected. */
class null_node_info : public node_information_facade
{
public:
	virtual void reset()
	{
	}

	virtual void activate()
	{
	}

	virtual void deactivate()
	{
	}

	virtual field_information_extractor *get_field_extractor()
	{
		return NULL;
	}

	virtual selection_user_interface *get_user_interface()
	{
		return NULL;
	}

	virtual visual_node_info *get_visual_info()
	{
		return NULL;
	}

	virtual char const *get_node_name()
	{
		return NULL;
	}

	virtual long get_node_visual_type()
	{
		return NONE;
	}

	virtual unsigned long get_node_tag()
	{
		return NONE;
	}

	virtual void initialize_for_new_map()
	{
	}

	virtual void dispose_from_old_map()
	{
	}

	virtual void update_data(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &items)
	{
	}

	virtual long add_item()
	{
		return NONE;
	}

	virtual void set_selection(select_item_transaction const &transaction)
	{
	}

	virtual void delete_selected_items(delete_item_transaction const &transaction)
	{
	}

	virtual long get_count()
	{
		return 0;
	}

	virtual bool can_edit()
	{
		return false;
	}

	virtual bool can_display()
	{
		return false;
	}

	virtual bool should_enumerate_blocks()
	{
		return false;
	}

	virtual bool is_block()
	{
		return false;
	}
};

/* ---------- private globals */

static char const *temporary_scenario_directory = "tags\\temp_scenario";

static null_node_info null_node;

/* ---------- editor_facade */

class editor_facade :
	public editor_facade_interface,
	public property_information_interface,
	public game_view_facade_interface,
	public hierarchy_view_facade_interface,
	public editor_scenario_data
{
public:
	editor_facade() :
		multi_selection_in_progress(false),
		navigating(false)
	{
		root_info = &null_node;
		current_node_info = &null_node;
		editor_register_scenario_data(this, _persist_data_type_configuration);
	}

	~editor_facade()
	{
		editor_deregister_scenario_data(this, _persist_data_type_configuration);
	}

	virtual wchar_t const *get_id()
	{
		return L"map_editor_ui_state";
	}

	virtual void archive(structured_resource_node &node)
	{
		c_editor_facade_persist_collection undo_collection;

		std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::add_undo_state, _1, &undo_collection, false));
	}

	virtual void extract(structured_resource_node const &node)
	{
	}

	virtual void initialize()
	{
		scenario_initialize_resource_state(&resource_state);
	}

	virtual void dispose()
	{
		s_file_reference temp_scenario_directory_reference;

		directory_create_or_delete_contents(temporary_scenario_directory);
		file_reference_create_from_path(&temp_scenario_directory_reference, temporary_scenario_directory, true);
		file_delete(&temp_scenario_directory_reference);
		scenario_destroy_resource_state(&resource_state);
	}

	virtual void initialize_for_new_map()
	{
		if (current_node_info)
		{
			current_node_info->deactivate();
		}

		if (root_info)
		{
			root_info->initialize_for_new_map();
			current_node_info = root_info;
		}

		std::for_each(views.begin(), views.end(), boost::mem_fn(&editor_view_interface::initialize_for_new_map));

		if (reloading_undo_state)
		{
			apply_current_undo_state();
			reloading_undo_state = false;
		}
		else
		{
			initialize_undo_state();
		}
	}

	virtual void dispose_from_old_map()
	{
		if (current_node_info)
		{
			current_node_info->deactivate();
		}

		if (root_info)
		{
			root_info->dispose_from_old_map();
		}

		current_node_info = &null_node;
		std::for_each(views.begin(), views.end(), boost::mem_fn(&editor_view_interface::dispose_from_old_map));

		if (global_field_editing_blackboard)
		{
			global_field_editing_blackboard->clear_descriptor();
		}

		if (global_object_editing_blackboard)
		{
			global_object_editing_blackboard->clear_descriptor();
		}
	}

	void initialize_undo_state()
	{
		directory_create_or_delete_contents(temporary_scenario_directory);
		undo_states.clear();
		redo_states.clear();
		free_file_indices.resize(MAXIMUM_NUMBER_OF_UNDO_STATES);
		free_file_indices.set();
		unknown_152 = 0;
		last_updated_field = NULL;
		current_state.reset();
		capture_undo_state();
		update_undo_resource_state();
	}

	virtual void capture_undo_state()
	{
		if (!reloading_undo_state)
		{
			while (free_file_indices.first_set_flag() == NONE)
			{
				boost::shared_ptr<facade_undo_state> undo_state = undo_states.front();

				free_file_indices.set_flag(undo_state->file_index, true);
				undo_states.pop_front();
			}

			if (current_state.get())
			{
				undo_states.push_back(current_state);
			}

			while (!redo_states.empty())
			{
				boost::shared_ptr<facade_undo_state> redo_state = redo_states.back();

				free_file_indices.set_flag(redo_state->file_index, true);
				redo_states.pop_back();
			}

			current_state.reset(new facade_undo_state);
			current_state->current_selection = current_selection;
			current_state->focus_index = focus_index;
			std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::add_undo_state, _1, &current_state->undo_collection, false));
			current_state->file_index = free_file_indices.first_set_flag();
			free_file_indices.set_flag(current_state->file_index, false);
			current_state->scenario_name.Format(L"temp_scenario\\sapien_temp_scenario_%d", current_state->file_index);
			update_undo_resource_state();
			tag_rename(global_scenario_index, c_string_converter(current_state->scenario_name).get_utf8());
			scenario_unsplit_resources(global_scenario_index);
			tag_save(global_scenario_index);
			scenario_restore_resource_state(global_scenario_index, &resource_state);

			char path_char[MAX_PATH];

			if (!WideCharToMultiByte(CP_UTF8, 0, editor_globals.options.scenario_path, -1, path_char, NUMBEROF(path_char), NULL, NULL))
			{
				match_assert(THIS_FILE, 321, false);
			}

			tag_rename(global_scenario_index, path_char);
		}
	}

	virtual void save_ui_state(void **out_state)
	{
		match_assert(THIS_FILE, 330, out_state);

		facade_undo_state *ui_state = new facade_undo_state;

		ui_state->current_selection = current_selection;
		ui_state->focus_index = focus_index;
		std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::add_undo_state, _1, &ui_state->undo_collection, false));
		*out_state = ui_state;
	}

	virtual void restore_ui_state(void **in_out_state)
	{
		match_assert(THIS_FILE, 350, in_out_state);

		if (*in_out_state)
		{
			facade_undo_state *ui_state = (facade_undo_state *)*in_out_state;

			reset_views_internal(&ui_state->undo_collection, ui_state->current_selection, ui_state->focus_index);
		}

		delete_ui_state(in_out_state);
	}

	virtual void delete_ui_state(void **in_out_state)
	{
		match_assert(THIS_FILE, 366, in_out_state);

		if (*in_out_state)
		{
			facade_undo_state *ui_state = (facade_undo_state *)*in_out_state;

			delete ui_state;
			*in_out_state = NULL;
		}
	}

	void apply_current_undo_state()
	{
		if (current_state.get())
		{
			char path_char[MAX_PATH];

			reset_views_internal(&current_state->undo_collection, current_state->current_selection, current_state->focus_index);
			editor_set_modified(global_scenario_index, true);

			if (!WideCharToMultiByte(CP_UTF8, 0, editor_globals.options.scenario_path, -1, path_char, NUMBEROF(path_char), NULL, NULL))
			{
				match_assert(THIS_FILE, 387, false);
			}

			tag_rename(global_scenario_index, path_char);
			scenario_restore_resource_state(global_scenario_index, &resource_state);
			synchronize_xbox_state();
		}
		else
		{
			match_vwarn(THIS_FILE, 396, false, NULL);
		}
	}

	/* The Xbox gets the changes of the scenario one by one: see remote_command.cpp. */
	virtual void synchronize_xbox_state()
	{
	}

	virtual void reload_to_current_state(bool reload_from_disk)
	{
		main_game_reload_map(global_structure_bsp_index_get());
	}

	virtual void revert_to_undo_state()
	{
		{
			field_editing_message message(_field_editing_message_undone, get_block_interface(), NULL, NULL, NULL, current_selection, focus_index);

			global_field_editing_blackboard->post_message(message);
		}
	}

	virtual void redo_last_undo_action()
	{
		{
			field_editing_message message(_field_editing_message_redone, get_block_interface(), NULL, NULL, NULL, current_selection, focus_index);

			global_field_editing_blackboard->post_message(message);
		}
	}

	virtual void update_undo_resource_state()
	{
		scenario_save_resource_state(global_scenario_index, &resource_state);
	}

	virtual void add_view(editor_view_interface *view)
	{
		views.push_back(view);
	}

	virtual void remove_view(editor_view_interface *view)
	{
		editor_view_interface **new_end = std::remove(views.begin(), views.end(), view);

		views.resize(new_end - views.begin());
	}

	virtual void reset_views(bool capture_undo)
	{
		reset_views_internal(NULL, current_selection, focus_index);

		if (capture_undo)
		{
			capture_undo_state();
			synchronize_xbox_state();
		}
	}

	virtual void update_data_only(tag_field const *field, void const *address, c_selection_updater const *updater)
	{
		match_assert(THIS_FILE, 525, current_node_info);

		{
			field_editing_message message(_field_editing_message_data_changed, get_block_interface(), field, address, updater, current_selection, focus_index);

			global_field_editing_blackboard->post_message(message);
		}
		current_node_info->update_data(field, address, *updater, current_selection);
		editor_set_modified(get_active_tag_index(), true);
	}

	virtual void update_views(tag_field const *field, void const *address, c_selection_updater const *updater)
	{
		update_data_only(field, address, updater);
		{
			field_editing_message message(_field_editing_message_views_updated, get_block_interface(), field, address, updater, current_selection, focus_index);

			global_field_editing_blackboard->post_message(message);
		}
		current_node_info->update_data(NULL, NULL, *(c_selection_updater const *)NULL, current_selection);
		std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::update, _1, current_selection));
	}

	virtual void delete_selected_items()
	{
		match_assert(THIS_FILE, 575, current_node_info);

		if (current_node_info->can_edit() && current_node_info->is_block())
		{
			delete_item_transaction transaction;

			transaction.deleted_items = current_selection;

			{
				boost::shared_ptr<c_undo_redo_deletion> undo(new c_undo_redo_deletion(this, get_block_interface(), current_selection));

				undo_redo_push(undo);
			}

			current_node_info->delete_selected_items(transaction);
			current_selection.clear();
			current_selection.resize(current_node_info->get_count());
			{
				field_editing_message message(_field_editing_message_items_deleted, get_block_interface(), NULL, NULL, NULL, transaction.deleted_items, NONE);

				global_field_editing_blackboard->post_message(message);
			}
			std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::on_delete_selected_items, _1, transaction));
			finish_field_update(NULL, true);
		}
	}

	virtual long add_item(bool capture_undo)
	{
		match_assert(THIS_FILE, 620, current_node_info);

		new_item_transaction transaction;

		transaction.new_index = current_node_info->add_item();

		if (transaction.new_index != NONE)
		{
			current_selection.insert(transaction.new_index, false);

			field_editing_message message(_field_editing_message_item_added, get_block_interface(), NULL, NULL, NULL, current_selection, transaction.new_index);

			global_field_editing_blackboard->post_message(message);
			std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::on_new_item, _1, transaction));

			if (capture_undo)
			{
				finish_field_update(NULL, true);
			}
		}

		return transaction.new_index;
	}

	virtual long duplicate_item(bool capture_undo)
	{
		bit_vector original_selection(current_selection);
		long new_index = add_item(capture_undo);

		if (new_index != NONE)
		{
			{
				field_editing_message message(_field_editing_message_item_duplicated, get_block_interface(), NULL, NULL, NULL, original_selection, new_index);

				global_field_editing_blackboard->post_message(message);
			}
		}

		return new_index;
	}

	virtual void set_selection(long index, bool ignore_modifier_keys)
	{
		set_selection_internal(index, ignore_modifier_keys ? 0 : editor_get_modifier_keys());
	}

	virtual void set_multi_selection(bit_vector const &items, bool finished, bool ignore_modifier_keys)
	{
		set_multi_selection_internal(items, finished, ignore_modifier_keys ? 0 : editor_get_modifier_keys());
	}

	virtual void invalidate_items(bit_vector const &items)
	{
		invalidate_item_transaction transaction;

		transaction.items = items;
		std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::on_invalidate_items, _1, transaction));
	}

	virtual void activate_selection()
	{
		select_item_transaction transaction;

		transaction.focus_index = focus_index;
		transaction.current_selected_items = current_selection;
		std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::on_activate_selection, _1, transaction));
	}

	virtual bit_vector const &get_current_selection() const
	{
		return current_selection;
	}

	virtual long get_current_focus_index() const
	{
		return focus_index;
	}

	virtual void set_root_node_information(node_information_facade *new_node_info)
	{
		match_assert(THIS_FILE, 729, new_node_info);
		match_assert(THIS_FILE, 730, root_info==&null_node);

		root_info = new_node_info;
	}

	virtual void set_selection_direct(long focus_index, bit_vector const &items)
	{
		this->focus_index = focus_index;
		current_selection = items;
		multi_selection_in_progress = false;

		match_assert(THIS_FILE, 742, current_node_info);
		match_assert(THIS_FILE, 743, current_node_info->get_count()==current_selection.size());

		select_item_transaction transaction;

		transaction.focus_index = focus_index;
		transaction.current_selected_items = current_selection;
		current_node_info->set_selection(transaction);
		std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::on_set_selection, _1, transaction));
	}

	virtual void on_leave_active_node()
	{
		push_navigation_state();
	}

	virtual void set_active_node_information(node_information_facade *information)
	{
		finish_field_update(NULL, false);

		if (current_node_info)
		{
			current_node_info->deactivate();
		}

		if (!information)
		{
			information = root_info;
		}

		information->activate();
		current_node_info = information;
		can_edit = current_node_info->can_edit();
		can_display = current_node_info->can_display();
		focus_index = NONE;
		current_selection.resize(get_current_count());
		current_selection.clear();

		if (!current_node_info->is_block())
		{
			current_selection.set_flag(0, true);
		}

		select_item_transaction transaction;

		transaction.focus_index = focus_index;
		transaction.current_selected_items = current_selection;
		current_node_info->set_selection(transaction);

		{
			field_editing_descriptor descriptor(get_block_interface(), true);

			global_field_editing_blackboard->set_descriptor(descriptor);
		}

		{
			object_edit_message_descriptor descriptor(current_node_info->get_field_extractor());

			global_object_editing_blackboard->set_descriptor(descriptor);
		}

		std::for_each(views.begin(), views.end(), boost::mem_fn(&editor_view_interface::on_active_type_changed));
	}

	virtual void move_selected_items(long focus_after_index)
	{
		tag_block_interface *block = get_block_interface();

		if (block && block->can_edit() && current_selection.first_set_flag() != NONE)
		{
			long insert_after_index = focus_after_index + 1;
			long selection_count = current_selection.set_flag_count();
			array_template<long> old_to_new_index_map;

			old_to_new_index_map.resize(block->count());
			std::copy(make_counting_iterator(0L), make_counting_iterator(block->count()), old_to_new_index_map.begin());

			/* the selected elements before the place leave it */
			for (long selected_index = current_selection.last_set_flag(), remaining_count = selection_count - 1; selected_index != NONE; selected_index = current_selection.prev_set_flag(selected_index), remaining_count--)
			{
				if (insert_after_index > selected_index)
				{
					insert_after_index--;
				}
			}

			long first_index = MIN(insert_after_index, current_selection.first_set_flag());
			long last_index = MIN(current_selection.size() - 1, MAX(insert_after_index + selection_count - 1, current_selection.last_set_flag()));
			long moved_selection_count = 0;
			long next_insert_index = insert_after_index;

			for (long element_index = first_index; element_index <= last_index; element_index++)
			{
				if (current_selection.get_flag(element_index))
				{
					old_to_new_index_map.element(element_index) = next_insert_index;
					moved_selection_count++;
					next_insert_index++;
					match_assert(THIS_FILE, 861, IN_RANGE(next_insert_index, insert_after_index, insert_after_index+selection_count));
				}
				else if (element_index >= next_insert_index)
				{
					old_to_new_index_map.element(element_index) += selection_count - moved_selection_count;
				}
				else
				{
					match_assert(THIS_FILE, 869, moved_selection_count>0);
					match_assert(THIS_FILE, 870, element_index<next_insert_index);
					old_to_new_index_map.element(element_index) -= moved_selection_count;
				}
			}

			if (block->reorder_elements(old_to_new_index_map.get_elements(), old_to_new_index_map.size()))
			{
				long old_focus_index = focus_index == NONE ? current_selection.first_set_flag() : focus_index;
				bit_vector new_selection;

				new_selection.resize(current_selection.size());
				new_selection.clear();
				new_selection.set_range(insert_after_index, insert_after_index + selection_count - 1, true);

				{
					field_editing_message message(_field_editing_message_items_moved, get_block_interface(), NULL, NULL, NULL, new_selection, NONE);

					global_field_editing_blackboard->post_message(message);
				}

				global_editor_facade->reset_views(true);
				set_selection_direct(old_to_new_index_map.element(old_focus_index), new_selection);
			}
		}
	}

	virtual void *get_active_address()
	{
		field_information_extractor *extractor = current_node_info->get_field_extractor();

		return can_display && extractor ? extractor->get_address() : NULL;
	}

	virtual tag_field const *get_active_fields()
	{
		field_information_extractor *extractor = current_node_info->get_field_extractor();

		return can_display && extractor ? extractor->get_fields() : NULL;
	}

	virtual long get_active_tag_index()
	{
		field_information_extractor *extractor = current_node_info->get_field_extractor();

		return can_display && extractor ? extractor->get_tag_index() : NONE;
	}

	virtual long get_current_tag_index()
	{
		field_information_extractor *extractor = current_node_info->get_field_extractor();

		if (!extractor)
		{
			extractor = root_info->get_field_extractor();
		}

		return extractor ? extractor->get_tag_index() : NONE;
	}

	virtual unsigned long get_current_node_tag()
	{
		return current_node_info ? current_node_info->get_node_tag() : NONE;
	}

	virtual bool can_display_field(tag_field const *field)
	{
		field_information_extractor *extractor = current_node_info->get_field_extractor();

		return extractor ? extractor->can_display_field(field) : 0;
	}

	virtual bool can_display_field_data(tag_field const *field, void const *address)
	{
		field_information_extractor *extractor = current_node_info->get_field_extractor();

		return extractor ? extractor->can_display_field_data(field, address, current_selection) : 0;
	}

	virtual bool can_edit_field_data(tag_field const *field, void const *address)
	{
		field_information_extractor *extractor = current_node_info->get_field_extractor();

		return can_edit && extractor ? extractor->can_edit_field_data(field, address, current_selection) : 0;
	}

	virtual bool should_enumerate_blocks()
	{
		return current_node_info->should_enumerate_blocks();
	}

	virtual tag_block_interface *get_root_block_interface()
	{
		return root_info->get_field_extractor()->get_tag_block();
	}

	virtual field_information_extractor *get_field_extractor()
	{
		return current_node_info ? current_node_info->get_field_extractor() : NULL;
	}

	virtual tag_block_interface *resolve_block_reference(tag_block_definition const *definition)
	{
		field_information_extractor *extractor = current_node_info->get_field_extractor();

		return extractor ? extractor->resolve_block_reference(definition) : NULL;
	}

	virtual tag_block_interface *get_block_interface() const
	{
		field_information_extractor *extractor = current_node_info->get_field_extractor();

		return extractor ? extractor->get_tag_block() : NULL;
	}

	virtual selection_user_interface *get_user_interface()
	{
		return current_node_info ? current_node_info->get_user_interface() : NULL;
	}

	virtual visual_node_info *get_visual_info()
	{
		return current_node_info ? current_node_info->get_visual_info() : NULL;
	}

private:
	struct facade_undo_state;

	void finish_field_update(tag_field const *field, bool force)
	{
		if (force || last_updated_field != field)
		{
			capture_undo_state();
			last_updated_field = field;
		}
	}

	long get_current_count()
	{
		return current_node_info->is_block() ? current_node_info->get_count() : 1;
	}

	void set_selection_internal(long index, unsigned long modifier_keys)
	{
		match_assert(THIS_FILE, 1008, current_node_info);
		match_assert(THIS_FILE, 1009, current_node_info->get_count()==current_selection.size());

		focus_index = index;
		multi_selection_in_progress = false;
		SET_FLAG(modifier_keys, _editor_modifier_key_alt_bit, false);

		if (!current_node_info->is_block())
		{
			focus_index = 0;
			current_selection.set();
		}
		else
		{
			if (focus_index != NONE)
			{
				switch (modifier_keys)
				{
					case 0:
						if (!current_selection[focus_index])
						{
							current_selection.clear();
							current_selection.set_flag(focus_index, true);
						}
						break;

					case FLAG(_editor_modifier_key_control_bit):
					case FLAG(_editor_modifier_key_control_bit) | FLAG(_editor_modifier_key_shift_bit):
						current_selection.toggle_flag(focus_index);
						break;

					case FLAG(_editor_modifier_key_shift_bit):
						current_selection.set_flag(focus_index, true);
						break;
				}
			}
			else
			{
				switch (modifier_keys)
				{
					case 0:
						current_selection.clear();
						break;
				}
			}
		}

		select_item_transaction transaction;

		transaction.focus_index = index;
		transaction.current_selected_items = current_selection;
		current_node_info->set_selection(transaction);
		std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::on_set_selection, _1, transaction));
	}

	void set_multi_selection_internal(bit_vector const &items, bool finished, unsigned long modifier_keys)
	{
		if (!current_node_info->is_block())
		{
			focus_index = 0;
			current_selection.set();
		}
		else
		{
			unsigned long keys = modifier_keys & ~FLAG(_editor_modifier_key_alt_bit);

			match_assert(THIS_FILE, 1093, current_node_info->get_count()==current_selection.size());

			if (!multi_selection_in_progress)
			{
				if (keys)
				{
					multi_selection_base = current_selection;
				}
				else
				{
					multi_selection_base.resize(current_selection.size());
					multi_selection_base.clear();
				}

				multi_selection_in_progress = true;
			}

			switch (keys)
			{
				case 0:
					current_selection = items;
					break;

				case FLAG(_editor_modifier_key_control_bit):
				case FLAG(_editor_modifier_key_control_bit) | FLAG(_editor_modifier_key_shift_bit):
					current_selection = multi_selection_base;
					current_selection ^= items;
					break;

				case FLAG(_editor_modifier_key_shift_bit):
					current_selection = multi_selection_base;
					current_selection |= items;
					break;
			}
		}

		select_item_transaction transaction;

		transaction.focus_index = focus_index;
		transaction.current_selected_items = current_selection;
		current_node_info->set_selection(transaction);

		if (finished)
		{
			std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::on_set_selection, _1, transaction));
			multi_selection_in_progress = false;
		}
	}

	void reset_views_internal(editor_view_persist_collection const *undo_collection, bit_vector const &items, long index)
	{
		root_info->reset();

		bit_vector temp_selection(items);
		long new_index = index;

		std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::reset, _1, undo_collection));

		if (current_node_info && current_node_info->is_block())
		{
			long count = current_node_info->get_count();

			temp_selection.resize(count);
			new_index = PIN(new_index, NONE, count - 1);
			set_selection_direct(new_index, temp_selection);
		}
	}

public:
	virtual void navigate_to_block(tag_block_interface *block, long element_index)
	{
		navigation_info.reset(new c_navigate_to_block_info(block, element_index));
	}

	virtual void navigate_to_new_folder(long folder_index)
	{
		navigation_info.reset(new c_on_new_folder_info(folder_index));
	}

	/* The navigation waits until the message that asked for it has been handled. */
	virtual void perform_navigation()
	{
		if (navigation_info.get())
		{
			push_navigation_state();

			c_reentrancy_guard suppress_double_save(&navigating);

			navigation_info->navigate();
			navigation_info.reset();
			capture_navigation_state();
		}
	}

	virtual void restore_and_delete_ui_state(void **in_out_state)
	{
		match_assert(THIS_FILE, 1207, in_out_state);

		if (*in_out_state)
		{
			current_node_info = root_info;

			facade_undo_state *ui_state = (facade_undo_state *)*in_out_state;

			reset_views_internal(&ui_state->undo_collection, ui_state->current_selection, ui_state->focus_index);
			delete ui_state;
			*in_out_state = NULL;
		}
	}

	virtual void navigate_back()
	{
		if (back_states.size())
		{
			capture_navigation_state();
			forward_states.push_back(navigation_state);
			navigation_state = back_states.back();
			back_states.pop_back();
			apply_navigation_state(navigation_state);
		}
	}

	virtual void navigate_forward()
	{
		if (forward_states.size())
		{
			capture_navigation_state();
			back_states.push_back(navigation_state);
			navigation_state = forward_states.back();
			forward_states.pop_back();
			apply_navigation_state(navigation_state);
		}
	}

private:
	void capture_navigation_state()
	{
		navigation_state.reset(new facade_undo_state);
		navigation_state->current_selection = current_selection;
		navigation_state->focus_index = focus_index;
		std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::add_undo_state, _1, &navigation_state->undo_collection, false));
	}

	void push_navigation_state()
	{
		if (!navigating)
		{
			while (back_states.size() >= MAXIMUM_NUMBER_OF_NAVIGATION_STATES)
			{
				back_states.pop_front();
			}

			forward_states.clear();
			capture_navigation_state();
			back_states.push_back(navigation_state);
		}
	}

	void apply_navigation_state(boost::shared_ptr<facade_undo_state> state)
	{
		c_reentrancy_guard navigation_lock(&navigating);

		reset_views_internal(&state->undo_collection, state->current_selection, state->focus_index);

		return;
	}

	class c_editor_facade_persist_collection : public editor_view_persist_collection
	{
	public:
		virtual void add_undo_info(type_info const &view_type, boost::shared_ptr<editor_view_undo_state> undo_state)
		{
			undo_states[&view_type] = undo_state;
		}

		virtual boost::shared_ptr<editor_view_undo_state const> get_undo_info(type_info const &view_type) const
		{
			return undo_states[&view_type];
		}

	private:
		class type_info_compare
		{
		public:
			bool operator()(type_info const *a, type_info const *b) const
			{
				return a->before(*b) != 0;
			}
		};

		mutable std::map<type_info const *, boost::shared_ptr<editor_view_undo_state>, type_info_compare> undo_states;
	};

	/* A copy of the scenario on disk, and what the views showed. */
	struct facade_undo_state
	{
		CString scenario_name;
		c_editor_facade_persist_collection undo_collection;
		bit_vector current_selection;
		long focus_index;
		long file_index;
	};

	/* A request to show another block or folder. */
	class c_navigation_info
	{
	public:
		virtual void navigate() = 0;

		virtual ~c_navigation_info()
		{
		}
	};

	class c_navigate_to_block_info : public c_navigation_info
	{
	public:
		c_navigate_to_block_info(tag_block_interface *new_block, long new_element_index) :
			block(new_block),
			element_index(new_element_index)
		{
		}

		virtual void navigate()
		{
			global_hierarchy_view->navigate_to_block(block, element_index);
		}

	private:
		tag_block_interface *block;
		long element_index;
	};

	class c_on_new_folder_info : public c_navigation_info
	{
	public:
		c_on_new_folder_info(long new_folder_index) :
			folder_index(new_folder_index)
		{
		}

		virtual void navigate()
		{
			global_hierarchy_view->navigate_to_folder(folder_index);
		}

	private:
		long folder_index;
	};

	bit_vector free_file_indices;
	std::deque<boost::shared_ptr<facade_undo_state> > undo_states;
	std::deque<boost::shared_ptr<facade_undo_state> > redo_states;
	boost::shared_ptr<facade_undo_state> current_state;
	s_scenario_split_resource_state resource_state;
	bool reloading_undo_state;
	tag_field const *last_updated_field;
	std::deque<boost::shared_ptr<facade_undo_state> > back_states;
	std::deque<boost::shared_ptr<facade_undo_state> > forward_states;
	boost::shared_ptr<facade_undo_state> navigation_state;
	long unknown_152;
	bit_vector current_selection;
	bit_vector multi_selection_base;
	long focus_index;
	bool multi_selection_in_progress;
	bool can_edit;
	bool can_display;
	bool navigating;
	node_information_facade *root_info;
	node_information_facade *current_node_info;
	boost::scoped_ptr<c_navigation_info> navigation_info;
	dynamic_array_wrapper<editor_view_interface *> views;
};

/* ---------- globals */

editor_facade facade;

editor_facade_interface *global_editor_facade = &facade;
property_information_interface *global_property_information = &facade;
game_view_facade_interface *global_game_view_facade = &facade;
hierarchy_view_facade_interface *global_hierarchy_facade_interface = &facade;
