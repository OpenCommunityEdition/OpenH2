#ifndef __EDITOR_VIEW_INTERFACE_H__
#define __EDITOR_VIEW_INTERFACE_H__
#pragma once

/* ---------- types */

class bit_vector;
class editor_view_persist_collection;

struct new_item_transaction;
struct delete_item_transaction;
struct select_item_transaction;
struct invalidate_item_transaction;

/* A view of the editor: the facade tells all of them what has changed. */
class __declspec(novtable) editor_view_interface
{
public:
	virtual void initialize_for_new_map() = 0;
	virtual void dispose_from_old_map() = 0;
	virtual void update(bit_vector const &selected_items) = 0;
	virtual void reset(editor_view_persist_collection const *undo_collection) = 0;
	virtual void add_undo_state(editor_view_persist_collection *undo_collection, bool redo) = 0;
	virtual void on_new_item(new_item_transaction const &transaction) = 0;
	virtual void on_delete_selected_items(delete_item_transaction const &transaction) = 0;
	virtual void on_set_selection(select_item_transaction const &transaction) = 0;
	virtual void on_invalidate_items(invalidate_item_transaction const &transaction) = 0;
	virtual void on_active_type_changed() = 0;
	virtual void on_activate_selection(select_item_transaction const &transaction) = 0;
};

#endif // __EDITOR_VIEW_INTERFACE_H__
