/* ---------- headers */

#include "stdafx.h"
#include "math/real_math.h"
#include "sapien/output_view.h"

/* ---------- code */

void COutputView::initialize_for_new_map()
{
}

void COutputView::dispose_from_old_map()
{
}

void COutputView::update(bit_vector const &selected_items)
{
}

void COutputView::reset(editor_view_undo_collection const *undo_collection)
{
}

void COutputView::add_undo_state(editor_view_undo_collection *undo_collection, bool redo)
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

void COutputView::on_invalidate_items(invalidate_item_transaction const &transaction)
{
}

void COutputView::on_active_type_changed()
{
}

void COutputView::on_activate_selection(select_item_transaction const &transaction)
{
}
