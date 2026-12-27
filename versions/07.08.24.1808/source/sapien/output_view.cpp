/* ---------- headers */

#include "stdafx.h"
#include "sapien/output_view.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\output_view.cpp"

/* ---------- code */

/* a message map without an entry */
BOOL COutputView::ProcessWindowMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT &lResult, DWORD dwMsgMapID)
{
	match_line_base(96);

	BOOL bHandled = TRUE;

	switch (dwMsgMapID)
	{
	case 0:
	match_end_msg_map(THIS_FILE, __LINE__Var + 1)

void COutputView::initialize_for_new_map()
{
}

void COutputView::dispose_from_old_map()
{
}

void COutputView::update(bit_vector const &selected_items)
{
}

void COutputView::reset(editor_view_persist_collection const *undo_collection)
{
}

void COutputView::add_undo_state(editor_view_persist_collection *undo_collection, bool redo)
{
}

void COutputView::on_new_item(new_item_transaction const &transaction)
{
}

void COutputView::on_delete_selected_items(delete_item_transaction const &transaction)
{
}

void COutputView::on_set_selection(select_item_transaction const &transaction)
{
}

void COutputView::on_active_type_changed()
{
}

void COutputView::on_invalidate_items(invalidate_item_transaction const &transaction)
{
}

void COutputView::on_activate_selection(select_item_transaction const &transaction)
{
}
