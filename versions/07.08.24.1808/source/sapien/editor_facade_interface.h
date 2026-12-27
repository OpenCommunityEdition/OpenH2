#ifndef __EDITOR_FACADE_INTERFACE_H__
#define __EDITOR_FACADE_INTERFACE_H__
#pragma once

/* ---------- types */

class bit_vector;
class c_selection_updater;
class editor_view_interface;
class field_information_extractor;
class node_information_facade;
class selection_user_interface;
class tag_block_interface;
class visual_node_info;

struct tag_block_definition;
struct tag_field;

/* The editor as its frame and its views see it. */
class __declspec(novtable) editor_facade_interface
{
public:
	virtual void initialize() = 0;
	virtual void dispose() = 0;
	virtual void initialize_for_new_map() = 0;
	virtual void dispose_from_old_map() = 0;
	virtual tag_block_interface *get_root_block_interface() = 0;
	virtual field_information_extractor *get_field_extractor() = 0;
	virtual long get_active_tag_index() = 0;
	virtual long get_current_tag_index() = 0;
	virtual void save_ui_state(void **out_state) = 0;
	virtual void restore_ui_state(void **in_out_state) = 0;
	virtual void delete_ui_state(void **in_out_state) = 0;
	virtual void reset_views(bool capture_undo) = 0;
	virtual void update_data_only(tag_field const *field, void const *address, c_selection_updater const *updater) = 0;
	virtual void update_views(tag_field const *field, void const *address, c_selection_updater const *updater) = 0;
	virtual void delete_selected_items() = 0;
	virtual long add_item(bool capture_undo) = 0;
	virtual long duplicate_item(bool capture_undo) = 0;
	virtual void invalidate_items(bit_vector const &items) = 0;
	virtual void activate_selection() = 0;
	virtual void navigate_to_block(tag_block_interface *block, long element_index) = 0;
	virtual void navigate_to_new_folder(long folder_index) = 0;
	virtual void capture_undo_state() = 0;
	virtual void reload_to_current_state(bool reload_from_disk) = 0;
	virtual void revert_to_undo_state() = 0;
	virtual void redo_last_undo_action() = 0;
	virtual void update_undo_resource_state() = 0;
	virtual bit_vector const &get_current_selection() const = 0;
	virtual long get_current_focus_index() const = 0;
	virtual void add_view(editor_view_interface *view) = 0;
	virtual void remove_view(editor_view_interface *view) = 0;
	virtual void synchronize_xbox_state() = 0;
	virtual unsigned long get_current_node_tag() = 0;
	virtual void perform_navigation() = 0;
	virtual void navigate_back() = 0;
	virtual void navigate_forward() = 0;
	virtual void restore_and_delete_ui_state(void **in_out_state) = 0;
};

/* What the property view shows. */
class __declspec(novtable) property_information_interface
{
public:
	virtual void *get_active_address() = 0;
	virtual long get_active_tag_index() = 0;
	virtual tag_field const *get_active_fields() = 0;
	virtual bool can_display_field(tag_field const *field) = 0;
	virtual bool can_display_field_data(tag_field const *field, void const *address) = 0;
	virtual bool can_edit_field_data(tag_field const *field, void const *address) = 0;
	virtual bool should_enumerate_blocks() = 0;
	virtual tag_block_interface *resolve_block_reference(tag_block_definition const *definition) = 0;
	virtual tag_block_interface *get_block_interface() const = 0;
};

/* What the game view needs to select and draw items. */
class __declspec(novtable) game_view_facade_interface
{
public:
	virtual void set_selection(long index, bool ignore_modifier_keys) = 0;
	virtual void set_multi_selection(bit_vector const &items, bool finished, bool ignore_modifier_keys) = 0;
	virtual selection_user_interface *get_user_interface() = 0;
	virtual visual_node_info *get_visual_info() = 0;
};

/* What the hierarchy view tells the editor. */
class __declspec(novtable) hierarchy_view_facade_interface
{
public:
	virtual void set_root_node_information(node_information_facade *new_node_info) = 0;
	virtual void set_selection_direct(long focus_index, bit_vector const &items) = 0;
	virtual void on_leave_active_node() = 0;
	virtual void set_active_node_information(node_information_facade *information) = 0;
	virtual void move_selected_items(long insert_after_index) = 0;
};

/* ---------- globals */

extern editor_facade_interface *global_editor_facade;
extern property_information_interface *global_property_information;
extern game_view_facade_interface *global_game_view_facade;
extern hierarchy_view_facade_interface *global_hierarchy_facade_interface;

#endif // __EDITOR_FACADE_INTERFACE_H__
