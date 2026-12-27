#ifndef __OUTPUT_VIEW_H__
#define __OUTPUT_VIEW_H__
#pragma once

/* ---------- headers */

#include "sapien/editor_view_interface.h"

/* ---------- types */

/* The window of the text output. It does not care about the selected node of the hierarchy. */
class COutputView : public editor_view_interface, public CWindowImpl<COutputView, CEdit>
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

	DECLARE_WND_SUPERCLASS(NULL, CEdit::GetWndClassName())

	/* the message map lies in the .cpp file */
	virtual BOOL ProcessWindowMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT &lResult, DWORD dwMsgMapID = 0);
};

#endif // __OUTPUT_VIEW_H__
