#ifndef __PROPERTY_VIEW_H__
#define __PROPERTY_VIEW_H__
#pragma once

/* ---------- headers */

#include "sapien/bit_vector.h"
#include "sapien/editor_view_interface.h"
#include "sapien/editor_view_undo.h"
#include "sapien/guerilla_view.h"

/* ---------- constants */

#define PROPERTY_VIEW_H "e:\\h2v\\main\\source\\h2sapien\\property_view.h"

/* ---------- types */

/* How far the property view is scrolled. */
class property_view_undo_state : public editor_view_undo_state
{
public:
	virtual void read_from_file(structured_resource_node const &node);
	virtual void write_to_file(structured_resource_node *node) const;

	CPoint scroll;
};

/* The view that shows the fields of the selected items. */
class CDialogScrollView : public CGuerillaView, public editor_view_interface
{
public:
	virtual void initialize_for_new_map();
	virtual void dispose_from_old_map();
	virtual void update(bit_vector const &selected_items);
	virtual void reset(editor_view_persist_collection const *undo_collection);
	virtual void add_undo_state(editor_view_persist_collection *undo_collection, bool redo);
	virtual void on_new_item(new_item_transaction const &transaction);
	virtual void on_delete_selected_items(delete_item_transaction const &transaction);
	virtual void on_set_selection(select_item_transaction const &transaction);
	virtual void on_invalidate_items(invalidate_item_transaction const &transaction);
	virtual void on_active_type_changed();
	virtual void on_activate_selection(select_item_transaction const &transaction);

	virtual void update_field(tag_field const *field, void const *address, c_selection_updater const *updater);
	virtual bool can_display_field(tag_field const *field);
	virtual bool can_display_field_data(tag_field const *field, void const *address);
	virtual bool can_edit_field_data(tag_field const *field, void const *address);
	virtual tag_block_interface *resolve_block_reference(tag_block_definition const *definition);
	virtual tag_block_interface *get_block_interface() const;
	virtual long get_selected_count();
	virtual bit_vector const &get_selected_items();
	virtual long get_single_selected_index();
	virtual void reset_tag_field_data(long tag_index, tag_field const *fields, void *data, bool include_blocks);

	BEGIN_MSG_MAP(CDialogScrollView)
		MESSAGE_HANDLER(WM_CREATE, OnCreate)
		CHAIN_MSG_MAP(CGuerillaView)
	match_end_msg_map(PROPERTY_VIEW_H, 188)

	LRESULT OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);

	/* The status bar of the window around the view: says how many items are selected. */
	CStatusBarCtrl m_status_bar;

private:
	virtual void reset_addresses();

	bit_vector m_selected_items;
	bool m_updating_field;
	HICON m_selection_icon;
};

#endif // __PROPERTY_VIEW_H__
