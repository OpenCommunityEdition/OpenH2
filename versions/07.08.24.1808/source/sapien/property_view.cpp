/* ---------- headers */

#include "stdafx.h"
#include "property_view.h"
#include "editor_facade_interface.h"
#include "editor_windows.h"
#include "item_transactions.h"
#include "math/real_math.h"
#include "resource.h"
#include "architect/h2alang/h2alang.h"

/* ---------- code */

void CDialogScrollView::initialize_for_new_map()
{
	m_updating_field = false;
	m_selected_items.clear();
	reset_tag_field_data(global_property_information->get_active_tag_index(), global_property_information->get_active_fields(),
		global_property_information->get_active_address(), global_property_information->should_enumerate_blocks());
}

void CDialogScrollView::dispose_from_old_map()
{
	reset_tag_field_data(NONE, NULL, NULL, false);
}

void CDialogScrollView::update(bit_vector const &selected_items)
{
	if (!m_updating_field)
	{
		m_selected_items = selected_items;
	}

	reset_addresses();
}

void CDialogScrollView::reset(editor_view_persist_collection const *undo_collection)
{
	reset_addresses();

	if (undo_collection)
	{
		boost::shared_ptr<editor_view_undo_state const> undo_state = undo_collection->get_undo_info(typeid(*this));
		property_view_undo_state const *view_state = dynamic_cast<property_view_undo_state const *>(undo_state.get());

		if (view_state)
		{
			int old_scroll_x = GetScrollPos(SB_HORZ);
			int old_scroll_y = GetScrollPos(SB_VERT);

			ScrollWindow(old_scroll_x - view_state->scroll.x, old_scroll_y - view_state->scroll.y);
			SetScrollOffset(view_state->scroll.x, view_state->scroll.y);
		}
	}
}

void CDialogScrollView::add_undo_state(editor_view_persist_collection *undo_collection, bool redo)
{
	boost::shared_ptr<property_view_undo_state> undo_state(new property_view_undo_state);

	if (!redo)
	{
		undo_state->scroll.x = GetScrollPos(SB_HORZ);
		undo_state->scroll.y = GetScrollPos(SB_VERT);
	}

	undo_collection->add_undo_info(typeid(*this), undo_state);
}

void property_view_undo_state::read_from_file(structured_resource_node const &node)
{
}

void property_view_undo_state::write_to_file(structured_resource_node *node) const
{
}

void CDialogScrollView::on_new_item(new_item_transaction const &transaction)
{
	reset_addresses();
}

void CDialogScrollView::on_delete_selected_items(delete_item_transaction const &transaction)
{
	m_selected_items.clear();
	m_selected_items.resize(FLOOR(m_selected_items.size() - transaction.deleted_items.set_flag_count(), 0));
	reset_addresses();
}

void CDialogScrollView::on_set_selection(select_item_transaction const &transaction)
{
	m_selected_items = transaction.current_selected_items;
	reset_addresses();
}

void CDialogScrollView::on_invalidate_items(invalidate_item_transaction const &transaction)
{
}

void CDialogScrollView::on_active_type_changed()
{
	m_selected_items.clear();
	reset_tag_field_data(global_property_information->get_active_tag_index(), global_property_information->get_active_fields(),
		global_property_information->get_active_address(), global_property_information->should_enumerate_blocks());
}

void CDialogScrollView::on_activate_selection(select_item_transaction const &transaction)
{
	if (editor_is_key_down(VK_RETURN))
	{
		activate();
	}
}

void CDialogScrollView::update_field(tag_field const *field, void const *address, c_selection_updater const *updater)
{
	m_updating_field = true;
	global_editor_facade->update_views(get_master_tag_field(field), address, updater);
	m_updating_field = false;

	if (field && field->id == 'enum')
	{
		UpdateLayout();
	}
}

bool CDialogScrollView::can_display_field(tag_field const *field)
{
	return global_property_information->can_display_field(get_master_tag_field(field));
}

bool CDialogScrollView::can_display_field_data(tag_field const *field, void const *address)
{
	return global_property_information->can_display_field_data(get_master_tag_field(field), address);
}

bool CDialogScrollView::can_edit_field_data(tag_field const *field, void const *address)
{
	return global_property_information->can_edit_field_data(get_master_tag_field(field), address);
}

tag_block_interface *CDialogScrollView::resolve_block_reference(tag_block_definition const *definition)
{
	return global_property_information->resolve_block_reference(definition);
}

tag_block_interface *CDialogScrollView::get_block_interface() const
{
	return global_property_information->get_block_interface();
}

long CDialogScrollView::get_selected_count()
{
	return m_selected_items.set_flag_count();
}

bit_vector const &CDialogScrollView::get_selected_items()
{
	return m_selected_items;
}

long CDialogScrollView::get_single_selected_index()
{
	return m_selected_items.set_flag_count() == 1 ? m_selected_items.first_set_flag() : NONE;
}

LRESULT CDialogScrollView::OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	LRESULT result = CGuerillaView::OnCreate(uMsg, wParam, lParam, bHandled);

	m_selection_icon = (HICON)LoadImage(_Module.GetResourceInstance(), MAKEINTRESOURCE(IDI_SELECTION), IMAGE_ICON, 16, 16, LR_SHARED);
	SetScrollSize(m_size);

	return result;
}

void CDialogScrollView::reset_tag_field_data(long tag_index, tag_field const *fields, void *data, bool include_blocks)
{
	bool fields_changed = get_master_tag_field(get_property_fields()) != fields;

	if (fields_changed)
	{
		SetScrollOffset(0, 0);
	}

	CGuerillaView::reset_tag_field_data(tag_index, fields, data, include_blocks);

	if (fields_changed)
	{
		SetScrollSize(m_size);
	}
}

void CDialogScrollView::reset_addresses()
{
	CGuerillaView::reset_addresses();

	if (m_status_bar)
	{
		wchar_t buf[256];

		m_status_bar.SetIcon(0, m_selected_items.set_flag_count() == 0 ? NULL : m_selection_icon);
		csnzprintf(buf, NUMBEROF(buf), c_string_resource(2144).c_str(), m_selected_items.set_flag_count());
		m_status_bar.SetText(0, buf);
	}

	UpdateLayout();
}
