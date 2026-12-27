/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_facade.h"

#include <algorithm>
#include <deque>
#include <map>

#include <boost/bind.hpp>
#include <boost/shared_ptr.hpp>

#include "main/main_game.h"
#include "math/real_math.h"
#include "networking/tools/remote_command.h"
#include "sapien/bit_vector.h"
#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_save.h"
#include "sapien/editor_view_interface.h"
#include "sapien/editor_view_undo.h"
#include "sapien/editor_windows.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/field_information_extractor.h"
#include "sapien/generic_blackboard.h"
#include "sapien/item_transactions.h"
#include "sapien/node_information_facade.h"
#include "sapien/object_editing_message_board.h"
#include "scenario/scenario.h"
#include "scenario/scenario_resource_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tool_files_windows.h"

/* ---------- constants */

#define THIS_FILE "editor_facade.cpp"

enum
{
	MAXIMUM_NUMBER_OF_UNDO_STATES = 100
};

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

	virtual void update_data(tag_field const *field, void const *address, void *data, bit_vector const &items)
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
	public hierarchy_view_facade_interface
{
public:
	editor_facade() :
		multi_selection_in_progress(false)
	{
		root_info = &null_node;
		current_node_info = &null_node;
	}

	virtual void initialize()
	{
		scenario_initialize_resource_state(&resource_state);
	}

	virtual void dispose()
	{
		file_reference temp_scenario_directory_reference;

		directory_create_or_delete_contents(temporary_scenario_directory);
		file_reference_create_from_path(&temp_scenario_directory_reference, temporary_scenario_directory, true);
		file_delete(&temp_scenario_directory_reference);
		scenario_destroy_resource_state(&resource_state);
	}

	virtual void update_undo_resource_state()
	{
		scenario_save_resource_state(global_scenario_index, &resource_state);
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
		root_info = new_node_info;
	}

	virtual void *get_active_address()
	{
		field_information_extractor *extractor = current_node_info->get_field_extractor();

		if (can_display && extractor)
		{
			return extractor->get_address();
		}

		return NULL;
	}

	virtual tag_field const *get_active_fields()
	{
		field_information_extractor *extractor = current_node_info->get_field_extractor();

		if (can_display && extractor)
		{
			return extractor->get_fields();
		}

		return NULL;
	}

	virtual long get_active_tag_index()
	{
		field_information_extractor *extractor = current_node_info->get_field_extractor();

		if (can_display && extractor)
		{
			return extractor->get_tag_index();
		}

		return NONE;
	}

	virtual long get_current_tag_index()
	{
		field_information_extractor *extractor = current_node_info->get_field_extractor();

		if (!extractor)
		{
			extractor = root_info->get_field_extractor();
		}

		if (extractor)
		{
			return extractor->get_tag_index();
		}

		return NONE;
	}

	virtual unsigned long get_current_node_tag()
	{
		if (current_node_info)
		{
			return current_node_info->get_node_tag();
		}

		return NONE;
	}

	virtual bool can_display_field_data(tag_field const *field, void const *address)
	{
		field_information_extractor *extractor = current_node_info->get_field_extractor();

		return can_edit && extractor ? extractor->can_display_field_data(field, address, current_selection) : 0;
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

	virtual field_information_extractor *get_field_extractor()
	{
		if (current_node_info)
		{
			return current_node_info->get_field_extractor();
		}

		return NULL;
	}

	virtual tag_block_interface *resolve_block_reference(tag_block_definition const *definition)
	{
		field_information_extractor *extractor = current_node_info->get_field_extractor();

		if (extractor)
		{
			return extractor->resolve_block_reference(definition);
		}

		return NULL;
	}

	virtual tag_block_interface *get_block_interface() const
	{
		field_information_extractor *extractor = current_node_info->get_field_extractor();

		if (extractor)
		{
			return extractor->get_tag_block();
		}

		return NULL;
	}

	virtual selection_user_interface *get_user_interface()
	{
		if (current_node_info)
		{
			return current_node_info->get_user_interface();
		}

		return NULL;
	}

	virtual visual_node_info *get_visual_info()
	{
		if (current_node_info)
		{
			return current_node_info->get_visual_info();
		}

		return NULL;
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

		std::for_each(views.begin(), views.end(), boost::mem_fn(&editor_view_interface::dispose_from_old_map));
	}

	virtual void synchronize_xbox_state()
	{
		if (remote_command_connected())
		{
			CString local_file_name = tag_files_get_root_directory_path() + CString("\\") + current_state->scenario_name + ".scenario";
			CString remote_file_name = tag_files_get_root_directory_path() + CString("\\") + "temp_scenario\\remote_synch.scenario";

			if (xbox_copy_file_to(local_file_name, remote_file_name, false))
			{
				remote_scenario_update();
			}
		}
	}

	virtual void reload_to_current_state(bool reload_from_disk)
	{
		if (reload_from_disk || !reload_current_undo_state())
		{
			main_game_reload_map();
		}
	}

	bool reload_current_undo_state()
	{
		bool success = false;

		if (tag_file_exists(SCENARIO_GROUP_TAG, current_state->scenario_name))
		{
			editor_set_modified(global_scenario_index, false);
			main_game_reload_map_by_name(current_state->scenario_name);
			reloading_undo_state = true;
			success = true;
		}

		return success;
	}

	virtual void remove_view(editor_view_interface *view)
	{
		editor_view_interface **new_end = std::remove(views.begin(), views.end(), view);

		views.resize(new_end - views.begin());
	}

	virtual void update_data_only(tag_field const *field, void const *address, void *data)
	{
		global_field_editing_blackboard->post_message(field_editing_message(_field_editing_message_data_changed, current_node_info->get_field_extractor(), field, data, current_selection, focus_index));
		current_node_info->update_data(field, address, data, current_selection);
		editor_set_modified(get_active_tag_index(), true);
	}

	virtual void set_active_node_information(node_information_facade *information)
	{
		finish_field_update();

		if (current_node_info)
		{
			current_node_info->deactivate();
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
			field_editing_descriptor descriptor = { current_node_info->get_field_extractor() };

			global_field_editing_blackboard->set_descriptor(descriptor);
		}

		{
			object_edit_message_descriptor descriptor = { current_node_info->get_field_extractor() };

			global_object_editing_blackboard->set_descriptor(descriptor);
		}

		std::for_each(views.begin(), views.end(), boost::mem_fn(&editor_view_interface::on_active_type_changed));
	}

	virtual void add_view(editor_view_interface *view)
	{
		views.push_back(view);
	}

	virtual void update_views(tag_field const *field, void const *address, void *data)
	{
		update_data_only(field, address, data);
		std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::update, _1, current_selection));
		global_field_editing_blackboard->post_message(field_editing_message(_field_editing_message_views_updated, current_node_info->get_field_extractor(), field, data, current_selection, focus_index));

		if (!field || last_updated_field != field)
		{
			capture_undo_state();
			last_updated_field = field;
		}
	}

	virtual void delete_selected_items()
	{
		if (current_node_info->can_edit())
		{
			delete_item_transaction transaction;

			transaction.deleted_items = current_selection;
			current_node_info->delete_selected_items(transaction);
			current_selection.clear();
			current_selection.resize(current_node_info->get_count());
			std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::on_delete_selected_items, _1, transaction));
			global_field_editing_blackboard->post_message(field_editing_message(_field_editing_message_items_deleted, current_node_info->get_field_extractor(), NULL, NULL, transaction.deleted_items, NONE));
			capture_undo_state();
			last_updated_field = NULL;
		}
	}

	virtual long add_item(bool capture_undo)
	{
		long new_index = current_node_info->add_item();

		if (new_index != NONE)
		{
			new_item_transaction transaction;

			current_selection.resize(new_index + 1);
			transaction.new_index = new_index;
			std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::on_new_item, _1, transaction));

			field_editing_message message(_field_editing_message_item_added, current_node_info->get_field_extractor(), NULL, NULL, 0, new_index);

			global_field_editing_blackboard->post_message(message);

			if (capture_undo)
			{
				capture_undo_state();
				last_updated_field = NULL;
			}
		}

		return new_index;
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

	virtual void set_selection_direct(long focus_index, bit_vector const &items)
	{
		this->focus_index = focus_index;
		current_selection = items;
		multi_selection_in_progress = false;

		select_item_transaction transaction;

		transaction.focus_index = focus_index;
		transaction.current_selected_items = current_selection;
		current_node_info->set_selection(transaction);
		std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::on_set_selection, _1, transaction));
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

	virtual void set_selection(long index, bool ignore_modifier_keys)
	{
		set_selection_internal(index, ignore_modifier_keys ? 0 : editor_get_modifier_keys());
	}

	virtual void set_multi_selection(bit_vector const &items, bool finished, bool ignore_modifier_keys)
	{
		set_multi_selection_internal(items, finished, ignore_modifier_keys ? 0 : editor_get_modifier_keys());
	}

	virtual void initialize_for_new_map()
	{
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

	void initialize_undo_state()
	{
		directory_create_or_delete_contents(temporary_scenario_directory);
		undo_states.clear();
		redo_states.clear();
		free_file_indices.resize(MAXIMUM_NUMBER_OF_UNDO_STATES);
		free_file_indices.set();
		unknown_64 = 0;
		last_updated_field = NULL;
		current_state.reset();
		capture_undo_state();
		update_undo_resource_state();
	}

	void apply_current_undo_state()
	{
		if (current_state.get())
		{
			reset_views_internal(&current_state->undo_collection, current_state->current_selection, current_state->focus_index);
			editor_set_modified(global_scenario_index, true);
			tag_rename(global_scenario_index, editor_globals.options.map_name);
			scenario_restore_resource_state(global_scenario_index, &resource_state);
			synchronize_xbox_state();
		}
		else
		{
			match_vwarn(THIS_FILE, 315, false, NULL);
		}
	}

	virtual void revert_to_undo_state()
	{
		if (undo_states.size())
		{
			redo_states.push_back(current_state);
			current_state = undo_states.back();
			undo_states.pop_back();
			reload_current_undo_state();
		}
	}

	virtual void redo_last_undo_action()
	{
		if (redo_states.size())
		{
			undo_states.push_back(current_state);
			current_state = redo_states.back();
			redo_states.pop_back();
			reload_current_undo_state();
		}
	}

	virtual void save_ui_state(void **out_state)
	{
		facade_undo_state *ui_state = new facade_undo_state;

		ui_state->current_selection = current_selection;
		ui_state->focus_index = focus_index;
		std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::add_undo_state, _1, &ui_state->undo_collection, false));
		*out_state = ui_state;
	}

	virtual void restore_ui_state(void **in_out_state)
	{
		if (*in_out_state)
		{
			current_node_info = root_info;

			facade_undo_state *ui_state = (facade_undo_state *)*in_out_state;

			reset_views_internal(&ui_state->undo_collection, ui_state->current_selection, ui_state->focus_index);
			delete ui_state;
			*in_out_state = NULL;
		}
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

			while (redo_states.size())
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
			current_state->scenario_name.Format("temp_scenario\\sapien_temp_scenario_%d", current_state->file_index);
			update_undo_resource_state();
			tag_rename(global_scenario_index, current_state->scenario_name);
			scenario_unsplit_resources(global_scenario_index);
			tag_save(global_scenario_index);
			scenario_restore_resource_state(global_scenario_index, &resource_state);
			tag_rename(global_scenario_index, editor_globals.options.map_name);
		}
	}

private:
	class editor_facade_undo_collection : public editor_view_undo_collection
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
		editor_facade_undo_collection undo_collection;
		bit_vector current_selection;
		long focus_index;
		long file_index;
	};

	void finish_field_update()
	{
		if (last_updated_field)
		{
			capture_undo_state();
			last_updated_field = NULL;
		}
	}

	long get_current_count()
	{
		if (current_node_info->is_block())
		{
			return current_node_info->get_count();
		}

		return 1;
	}

	void reset_views_internal(editor_view_undo_collection const *undo_collection, bit_vector const &items, long index)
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

	void set_selection_internal(long index, unsigned long modifier_keys)
	{
		focus_index = index;
		modifier_keys &= ~FLAG(_editor_modifier_key_alt_bit);
		multi_selection_in_progress = false;

		if (index != NONE)
		{
			switch (modifier_keys)
			{
				case 0:
					if (!current_selection[index])
					{
						current_selection.clear();
						current_selection.set_flag(focus_index, true);
					}
					break;

				case FLAG(_editor_modifier_key_control_bit):
				case FLAG(_editor_modifier_key_control_bit) | FLAG(_editor_modifier_key_shift_bit):
					current_selection.toggle_flag(index);
					break;

				case FLAG(_editor_modifier_key_shift_bit):
					current_selection.set_flag(index, true);
					break;
			}
		}
		else if (!modifier_keys)
		{
			current_selection.clear();
		}

		select_item_transaction transaction;

		transaction.focus_index = index;
		transaction.current_selected_items = current_selection;
		current_node_info->set_selection(transaction);
		std::for_each(views.begin(), views.end(), boost::bind(&editor_view_interface::on_set_selection, _1, transaction));
	}

	void set_multi_selection_internal(bit_vector const &items, bool finished, unsigned long modifier_keys)
	{
		unsigned long keys = modifier_keys & ~FLAG(_editor_modifier_key_alt_bit);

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

	bit_vector free_file_indices;
	std::deque<boost::shared_ptr<facade_undo_state> > undo_states;
	std::deque<boost::shared_ptr<facade_undo_state> > redo_states;
	boost::shared_ptr<facade_undo_state> current_state;
	s_scenario_split_resource_state resource_state;
	bool reloading_undo_state;
	tag_field const *last_updated_field;
	long unknown_64;
	bit_vector current_selection;
	bit_vector multi_selection_base;
	long focus_index;
	bool multi_selection_in_progress;
	bool can_edit;
	bool can_display;
	node_information_facade *root_info;
	node_information_facade *current_node_info;
	dynamic_array_wrapper<editor_view_interface *> views;
};

/* ---------- globals */

editor_facade facade;

editor_facade_interface *global_editor_facade = &facade;
property_information_interface *global_property_information = &facade;
game_view_facade_interface *global_game_view_facade = &facade;
hierarchy_view_facade_interface *global_hierarchy_facade_interface = &facade;

/* ---------- code */

unsigned long editor_get_modifier_keys(void)
{
	unsigned long modifier_keys = 0;

	SET_FLAG(modifier_keys, _editor_modifier_key_control_bit, editor_is_key_down(VK_CONTROL));
	SET_FLAG(modifier_keys, _editor_modifier_key_shift_bit, editor_is_key_down(VK_SHIFT));
	SET_FLAG(modifier_keys, _editor_modifier_key_alt_bit, editor_is_key_down(VK_MENU));

	return modifier_keys;
}
