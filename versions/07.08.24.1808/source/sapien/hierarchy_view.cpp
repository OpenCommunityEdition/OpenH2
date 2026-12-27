/* ---------- headers */

#include "stdafx.h"
#include "sapien/hierarchy_view.h"
#include "sapien/block_filter_container_node.h"
#include "sapien/dynamic_context_menu.h"
#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_view_undo.h"
#include "sapien/hierarchy_item_container.h"
#include "sapien/field_information_extractor.h"
#include "sapien/item_transactions.h"
#include "sapien/new_hierarchy_items.h"
#include "sapien/node_information_facade.h"
#include "sapien/scenario_type_list_dlg.h"

/* These headers give the declaration count needed for the /ZI temporaries in the copy routines. */
#include "main/game_preferences.h"
#include "memory/crc.h"
#include "main/main_game.h"

#include <algorithm>
#include <vector>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\hierarchy_view.cpp"

enum
{
	k_maximum_node_path_length = 256,
};

/* The numbers of the resources. */
enum
{
	_node_open_icon = 201,
	_node_icon = 202,
	_node_closed_icon = 203,
	_item_selected_icon = 248,
	_item_icon = 251,

	/* the hand of Windows, which the headers only have for Windows 2000 */
	_hand_cursor = 32649,

	_hierarchy_add_button = 1012,
	_hierarchy_go_to_selection_button = 1013,
	_hierarchy_delete_button = 1014,
};

/* ---------- structures */

/* The path to the selected node of the tree. */
class hierarchy_view_undo_state : public editor_view_undo_state
{
public:
	virtual void read_from_file(structured_resource_node const &node)
	{
	}

	virtual void write_to_file(structured_resource_node *node) const
	{
	}

	std::vector<dword> node_path;
	int list_view_top_index;
	long unknown_18;
};

/* The menu of the right mouse button. The handlers of the messages of the view provide its lines. */
class c_hierarchy_context_menu : public c_dynamic_context_menu
{
public:
	c_hierarchy_context_menu(HWND parent, CPoint point, hierarchy_menu_items const *menu_items) :
		c_dynamic_context_menu(parent, point),
		m_menu_items(menu_items),
		m_selected_index(NONE)
	{
		long item_index = 0;
		hierarchy_view_message_handler *previous_handler = NULL;

		for (hierarchy_menu_items::const_iterator iter = menu_items->begin(), end = menu_items->end(); iter != end; ++iter, item_index++)
		{
			if (iter->handler != previous_handler && previous_handler)
			{
				add_separator(get_menu());
			}

			previous_handler = iter->handler;

			if (iter->handler)
			{
				add_item(get_menu(), item_index, iter->text);
			}
		}
	}

	s_hierarchy_menu_entry const *get_selected_item()
	{
		return m_selected_index != NONE ? &(*m_menu_items)[m_selected_index] : NULL;
	}

protected:
	virtual void on_open_submenu(CMenuHandle menu, long value, long index)
	{
		return;
	}

	virtual void on_select_item(long value)
	{
		m_selected_index = IN_RANGE(value, 0, (long)m_menu_items->size() - 1) ? value : NONE;
	}

private:
	hierarchy_menu_items const *m_menu_items;
	long m_selected_index;
};

/* ---------- prototypes */

/* The container in the tree that shows the block, or NULL. */
hierarchy_item_container *find_block_hierarchy_container(tag_block_interface *block);

/* Tells the item about the folder, if it is one that shows the folders of a block. */
static void hierarchy_item_navigate_to_folder(new_hierarchy_item *item, long folder_index);

/* ---------- globals */

static CScenarioTypeListDlg scenario_type_list;
static hierarchy_item_base null_node;
type_list_interface *global_type_list = &scenario_type_list;
c_hierarchy_view_interface *global_hierarchy_view;

extern bool main_map_load_thread_is_running;

/* ---------- code */

CInstanceListView::CInstanceListView() :
	m_dragging(false),
	m_drag_cursor(NULL),
	m_saved_cursor(NULL)
{
}

LRESULT CInstanceListView::OnTimer(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	if (wParam == m_scroll_timer && m_dragging)
	{
		LVHITTESTINFO lvhti;

		lvhti.pt = CPoint(GetMessagePos());

		CRect rc;

		GetClientRect(&rc);
		ScreenToClient(&lvhti.pt);
		HitTest(&lvhti);

		CSize scroll(0, 0);

		if (lvhti.flags & LVHT_ABOVE)
		{
			scroll.cy -= FLOOR(-lvhti.pt.y, k_minimum_drag_scroll_distance);
		}

		if (lvhti.flags & LVHT_BELOW)
		{
			scroll.cy += FLOOR(lvhti.pt.y - rc.Height(), k_minimum_drag_scroll_distance);
		}

		Scroll(scroll);
		bHandled = TRUE;
	}
	else
	{
		bHandled = FALSE;
	}

	return TRUE;
}

LRESULT CInstanceListView::OnMouseMove(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	bHandled = FALSE;

	if (m_dragging)
	{
		CPoint screen_point(lParam);

		ClientToScreen(&screen_point);
		CImageList::DragShowNolock(FALSE);

		long drop_index = m_drop_index;

		if (::WindowFromPoint(screen_point) != *this)
		{
			LVHITTESTINFO lvhti;

			lvhti.pt = CPoint(lParam);
			HitTest(&lvhti);

			if ((lvhti.flags & (LVHT_ABOVE | LVHT_BELOW)) && !m_scroll_timer)
			{
				m_scroll_timer = SetTimer(1, k_drag_scroll_timer_period);
			}

			drop_index = k_no_drop_index;
		}
		else
		{
			if (m_scroll_timer)
			{
				KillTimer(m_scroll_timer);
				m_scroll_timer = 0;
			}

			CPoint pt(lParam);

			m_drag_cursor = m_saved_cursor;

			CRect top_item_rect;
			int top_index = GetTopIndex();

			GetItemRect(top_index, &top_item_rect, LVIR_BOUNDS);

			int offset = pt.y - top_item_rect.top - top_item_rect.Height() / 2;

			drop_index = offset >= 0 ? offset / top_item_rect.Height() : NONE;
			drop_index = PIN(drop_index, NONE, GetItemCount() - 1);
			drop_index += top_index;
		}

		if (m_drop_index != drop_index)
		{
			RedrawItems(m_drop_index, m_drop_index + 1);
			RedrawItems(drop_index, drop_index + 1);
			m_drop_index = drop_index;
			UpdateWindow();
		}

		CImageList::DragShowNolock(TRUE);
		CImageList::DragMove(screen_point);
	}

	return 0;
}

LRESULT CInstanceListView::OnLButtonUp(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	bHandled = FALSE;

	if (m_dragging)
	{
		bHandled = TRUE;
		end_drag(true);
	}

	return 0;
}

void CInstanceListView::begin_drag(CPoint point)
{
	if (m_drag_allowed)
	{
		m_drop_index = k_no_drop_index;
		m_scroll_timer = 0;

		int focus_index = GetNextItem(NONE, LVNI_FOCUSED);
		CPoint item_point;
		int selected_index = GetNextItem(focus_index, LVNI_SELECTED);

		m_drag_image = CreateDragImage(focus_index, &item_point);

		if (selected_index != NONE)
		{
			CPoint other_pt;
			CImageList selected_image_list = CreateDragImage(selected_index, &other_pt);
			CImageList old_drag_image(m_drag_image.Detach());

			m_drag_image.Merge(old_drag_image, 0, selected_image_list, 0, other_pt.x - item_point.x, other_pt.y - item_point.y);
			old_drag_image.Destroy();
			selected_image_list.Destroy();
		}

		m_dragging = true;
		SetCapture();
		m_drag_cursor = LoadCursor(NULL, MAKEINTRESOURCE(_hand_cursor));
		m_saved_cursor = GetCursor();
		m_drag_image.BeginDrag(0, CPoint(point - item_point));
		CImageList::DragEnter(::GetDesktopWindow(), point);
	}
}

void CInstanceListView::end_drag(bool drop)
{
	CImageList::DragLeave(GetDesktopWindow());
	CImageList::EndDrag();
	m_drag_image.Destroy();
	SetCursor(m_saved_cursor);
	m_dragging = false;
	RedrawItems(m_drop_index, m_drop_index + 1);
	UpdateWindow();
	ReleaseCapture();

	if (m_scroll_timer)
	{
		KillTimer(m_scroll_timer);
		m_scroll_timer = 0;
	}

	if (drop && m_drop_index >= NONE)
	{
		global_hierarchy_facade_interface->move_selected_items(m_drop_index);
	}

	m_drop_index = k_no_drop_index;
}

void CInstanceListView::allow_drag(bool allow)
{
	if (m_dragging)
	{
		end_drag(false);
	}

	m_drag_allowed = allow;
}

LRESULT CTreelistviewView::OnLVBeginDrag(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	m_list_view.begin_drag(((NMLISTVIEW *)pnmh)->ptAction);

	return 0;
}

LRESULT CTreelistviewView::OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	global_hierarchy_view = this;
	mission = NULL;
	m_label_edit_enabled = false;
	unknown_1DC = 0;
	started_operations.reset();
	selection_queued = false;
	items_deleted = false;
	queued_item_count = 0;
	m_active_tree_item = NULL;

	SetSplitterExtendedStyle(0);
	CSplitterWindow::OnCreate(uMsg, wParam, lParam, bHandled);

	m_tree_view.Create(m_hWnd, rcDefault, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | TVS_HASBUTTONS | TVS_HASLINES | TVS_LINESATROOT | TVS_SHOWSELALWAYS, WS_EX_CLIENTEDGE);
	m_tree_view.SetWindowLong(GWL_ID, _hierarchy_tree_view_id);

	m_list_view.Create(m_hWnd, rcDefault, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | LVS_REPORT | LVS_SHOWSELALWAYS, WS_EX_CLIENTEDGE, _hierarchy_list_view_id);
	m_list_view.SetExtendedListViewStyle(LVS_EX_FULLROWSELECT, LVS_EX_FULLROWSELECT);
	m_list_view.InsertColumn(0, _T("Element"), LVCFMT_LEFT, 150, NONE);

	{
		CImageList image_list;
		int icon_index;

		image_list.Create(16, 16, ILC_MASK, 3, 6);
		icon_index = image_list.AddIcon(LoadIcon(_Module.GetResourceInstance(), MAKEINTRESOURCE(_node_closed_icon)));
		icon_index = image_list.AddIcon(LoadIcon(_Module.GetResourceInstance(), MAKEINTRESOURCE(_node_open_icon)));
		icon_index = image_list.AddIcon(LoadIcon(_Module.GetResourceInstance(), MAKEINTRESOURCE(_node_icon)));
		m_tree_view.SetImageList(image_list, TVSIL_NORMAL);
	}

	{
		CImageList image_list;

		image_list.Create(16, 16, ILC_MASK, 1, 6);
		image_list.AddIcon(LoadIcon(_Module.GetResourceInstance(), MAKEINTRESOURCE(_item_icon)));
		image_list.AddIcon(LoadIcon(_Module.GetResourceInstance(), MAKEINTRESOURCE(_item_selected_icon)));
		m_list_view.SetImageList(image_list, LVSIL_SMALL);
	}

	SetSplitterPanes(m_tree_view, m_list_view);

	return 0;
}

LRESULT CTreelistviewView::OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	HWND window = UnsubclassWindow();

	destroy_hierarchy(mission);
	mission = NULL;
	SubclassWindow(window);
	m_tree_view.DeleteAllItems();
	m_list_view.DeleteAllItems();

	return 0;
}

void CTreelistviewView::navigate_to_block(tag_block_interface *block, long element_index)
{
	hierarchy_item_container *container = find_block_hierarchy_container(block);

	if (container && container->tree_item.Select())
	{
		global_game_view_facade->set_selection(element_index, true);
	}
}

void CTreelistviewView::navigate_to_folder(long folder_index)
{
	new_hierarchy_item &selected_node = selected_node_handler();

	selected_node.reset_data();

	hierarchy_item_container *container = dynamic_cast<hierarchy_item_container *>(&selected_node);

	if (container)
	{
		container->for_each_item(hierarchy_item_navigate_to_folder, folder_index);
	}
}

static void hierarchy_item_navigate_to_folder(new_hierarchy_item *item, long folder_index)
{
	c_block_filter_container_node *filter_node = dynamic_cast<c_block_filter_container_node *>(item);

	if (filter_node)
	{
		filter_node->navigate_to_folder(folder_index);
	}
}

new_hierarchy_item &CTreelistviewView::get_node_handler(HTREEITEM item)
{
	match_line_base(377);

	new_hierarchy_item *node = &null_node;

	if (item)
	{
		CTreeItem tree_item(item, &m_tree_view);

		node = (new_hierarchy_item *)tree_item.GetData();

		match_assert(THIS_FILE, __LINE__Var + 8, node);
	}

	return *node;
}

new_hierarchy_item &CTreelistviewView::selected_node_handler()
{
	match_line_base(393);

	new_hierarchy_item &item = get_node_handler(m_tree_view.GetSelectedItem());

	match_assert(THIS_FILE, __LINE__Var + 2, &item==m_active_tree_item || (m_active_tree_item == NULL));

	return item;
}

void CTreelistviewView::initialize_me_first()
{
	match_line_base(402);

	match_assert(THIS_FILE, __LINE__Var + 1, !mission);

	CRect rect;

	GetClientRect(&rect);
	SetSplitterPos(rect.Width() / 2);
	mission = create_hierarchy(m_tree_view);
}

void CTreelistviewView::initialize_for_new_map()
{
	match_line_base(414);

	match_assert(THIS_FILE, __LINE__Var + 1, mission);

	reset(NULL);
}

void CTreelistviewView::dispose_from_old_map()
{
	if (m_active_tree_item)
	{
		m_active_tree_item->on_node_lose_focus(*this);
		m_active_tree_item = NULL;
	}

	m_message_blackboard.clear_descriptor();

	HWND window = UnsubclassWindow();

	if (mission)
	{
		mission->dispose_data(*this);
	}

	SubclassWindow(window);
}

void CTreelistviewView::update(bit_vector const &selected_items)
{
	selected_node_handler().on_update(*this, selected_items);
}

void CTreelistviewView::reset(editor_view_persist_collection const *undo_collection)
{
	HWND window = UnsubclassWindow();

	mission->reset_data();
	m_tree_view.Invalidate(FALSE);
	SubclassWindow(window);

	bool selection_restored = false;
	HTREEITEM selected_item = m_tree_view.GetSelectedItem();
	int top_index = m_list_view.GetTopIndex();

	m_tree_view.SendMessage(WM_SETREDRAW, FALSE);

	if (!selection_restored)
	{
		if (m_active_tree_item)
		{
			m_active_tree_item->on_node_lose_focus(*this);
			m_active_tree_item = NULL;
		}

		enter_tree_item(selected_item);
	}

	m_list_view.EnsureVisible(top_index, FALSE);

	int bottom_index = top_index + MAX(m_list_view.GetCountPerPage(), 1) - 1;

	m_list_view.EnsureVisible(bottom_index, FALSE);
	m_tree_view.SendMessage(WM_SETREDRAW, TRUE);
	m_tree_view.InvalidateRect(NULL, FALSE);
}

void CTreelistviewView::add_undo_state(editor_view_persist_collection *undo_collection, bool redo)
{
	match_line_base(524);

	boost::shared_ptr<hierarchy_view_undo_state> undo_state(new hierarchy_view_undo_state);

	if (!redo)
	{
		dword tag_array[k_maximum_node_path_length];
		long tag_array_length = NUMBEROF(tag_array);

		if (m_active_tree_item)
		{
			new_hierarchy_item &selected_node = *m_active_tree_item;
			dword *end = selected_node.save_node_path(tag_array, tag_array_length);

			match_warn(THIS_FILE, __LINE__Var + 13, mission->find_node(tag_array, end-tag_array)==&selected_node);

			undo_state->node_path.clear();
			undo_state->node_path.insert(undo_state->node_path.begin(), tag_array, end);
			undo_state->list_view_top_index = m_list_view.GetTopIndex();
		}
	}

	undo_collection->add_undo_info(typeid(*this), undo_state);
}

void CTreelistviewView::on_new_item(new_item_transaction const &transaction)
{
	selected_node_handler().on_new_item(*this, transaction);
}

void CTreelistviewView::on_delete_selected_items(delete_item_transaction const &transaction)
{
	selected_node_handler().on_delete_item(*this, transaction);
}

void CTreelistviewView::on_active_type_changed()
{
	match_line_base(564);

	if (m_active_tree_item)
	{
		match_assert(THIS_FILE, __LINE__Var + 2, started_operations.at(_active_type_changed));
	}
}

void CTreelistviewView::on_activate_selection(select_item_transaction const &transaction)
{
}

void CTreelistviewView::on_invalidate_items(invalidate_item_transaction const &transaction)
{
	selected_node_handler().on_invalidate_items(*this, transaction);
}

void CTreelistviewView::RefreshButtons()
{
	::EnableWindow(m_dialog_bar.GetDlgItem(_hierarchy_add_button), editor_get_command_active_state(0));
	::EnableWindow(m_dialog_bar.GetDlgItem(_hierarchy_delete_button), editor_get_command_active_state(1));
	::EnableWindow(m_dialog_bar.GetDlgItem(_hierarchy_go_to_selection_button), editor_get_command_active_state(2));
}

LRESULT CTreelistviewView::OnTVGetDispInfo(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	NMTVDISPINFO *display_info = (NMTVDISPINFO *)pnmh;
	CTreeItem item(display_info->item.hItem, &m_tree_view);

	get_node_handler(display_info->item.hItem).on_node_get_disp_info(display_info->item, item);

	return 0;
}

void CTreelistviewView::leave_tree_item(HTREEITEM tree_item)
{
	match_line_base(610);

	global_hierarchy_facade_interface->on_leave_active_node();

	if (tree_item)
	{
		new_hierarchy_item &selected_node = get_node_handler(tree_item);

		match_warn(THIS_FILE, __LINE__Var + 8, m_active_tree_item == NULL || m_active_tree_item==&selected_node);

		selected_node.on_node_lose_focus(*this);
	}

	m_active_tree_item = NULL;
}

void CTreelistviewView::enter_tree_item(HTREEITEM tree_item)
{
	match_line_base(629);

	if (main_map_load_thread_is_running)
	{
		return;
	}

	node_information_facade *node_info = NULL;
	new_hierarchy_item &selected_node = get_node_handler(tree_item);

	if (tree_item)
	{
		if (!CTreeItem(tree_item, &m_tree_view).GetData())
		{
			return;
		}

		match_assert(THIS_FILE, __LINE__Var + 15, dynamic_cast<hierarchy_item_container *>(&selected_node));

		node_info = static_cast<hierarchy_item_container &>(selected_node).node_info.get();
		m_active_tree_item = &selected_node;

		s_hierarchy_view_message_descriptor desc(node_info->get_field_extractor());

		m_message_blackboard.set_descriptor(desc);
	}
	else
	{
		m_active_tree_item = NULL;
		m_message_blackboard.set_descriptor(NULL);
	}

	started_operations.set(_active_type_changed, true);
	global_hierarchy_facade_interface->set_active_node_information(node_info);
	started_operations.set(_active_type_changed, false);
	selected_node.on_node_set_focus(*this);
}

LRESULT CTreelistviewView::OnTVSelChanged(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	if (main_map_load_thread_is_running)
	{
		return 0;
	}

	NMTREEVIEW *notification = (NMTREEVIEW *)pnmh;

	if (notification->itemNew.hItem != notification->itemOld.hItem)
	{
		leave_tree_item(notification->itemOld.hItem);
		enter_tree_item(notification->itemNew.hItem);
	}

	RefreshButtons();

	return 0;
}

void CTreelistviewView::on_set_selection(select_item_transaction const &transaction)
{
	selected_node_handler().on_select_item(*this, transaction);
}

LRESULT CTreelistviewView::OnLVGetDispInfo(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	NMLVDISPINFO *display_info = (NMLVDISPINFO *)pnmh;

	display_info->item.lParam = m_list_view.GetItemData(display_info->item.iItem);
	selected_node_handler().on_item_get_disp_info(*this, display_info->item);

	return 0;
}

LRESULT CTreelistviewView::OnTVItemActivate(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	global_editor_facade->activate_selection();

	return 0;
}

LRESULT CTreelistviewView::OnLVItemActivate(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	global_editor_facade->activate_selection();

	return 0;
}

LRESULT CTreelistviewView::OnLVKeyDown(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	NMLVKEYDOWN *key_down = (NMLVKEYDOWN *)pnmh;

	switch (key_down->wVKey)
	{
	case VK_DELETE:
		if (editor_get_command_active_state(1))
		{
			global_editor_facade->delete_selected_items();
		}
		break;
	default:
		bHandled = FALSE;
		break;
	}

	return bHandled;
}

void CTreelistviewView::request_refresh()
{
	PostMessage(WM_REFRESH_MANUALLY);
}

LRESULT CTreelistviewView::OnRefreshManually(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	selected_node_handler().on_refresh_manually(*this);

	return 0;
}

void validate_list_selection_state(CListViewCtrl &ctrl, bit_vector const &selection_state)
{
	match_line_base(762);

	match_assert(THIS_FILE, __LINE__Var + 1, selection_state.size()==ctrl.GetItemCount());

	int next_list_view_item = NONE;
	long next_transaction_item = NONE;

	do
	{
		int list_view_item = next_list_view_item;
		long transaction_item = next_transaction_item;

		next_list_view_item = ctrl.GetNextItem(list_view_item, LVNI_SELECTED);
		next_transaction_item = selection_state.next_set_flag(transaction_item);

		match_assert(THIS_FILE, __LINE__Var + 12, next_list_view_item==next_transaction_item);
	} while (next_list_view_item != NONE);
}

LRESULT CTreelistviewView::OnAddItem(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (editor_get_command_active_state(0))
	{
		long item_index = global_editor_facade->add_item(true);

		if (item_index != NONE)
		{
			global_game_view_facade->set_selection(item_index, false);
		}
	}

	return 0;
}

LRESULT CTreelistviewView::OnDelete(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (editor_get_command_active_state(1))
	{
		global_editor_facade->delete_selected_items();
	}

	return 0;
}

LRESULT CTreelistviewView::OnEditTypes(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (!scenario_type_list && main_game_globals.game_loaded_status == _game_loaded_status_map_loaded)
	{
		scenario_type_list.Create(*this);
		scenario_type_list.ShowWindow(SW_SHOW);
	}

	return 0;
}

/* While items are dragged, a line shows where they go. */
LRESULT CTreelistviewView::OnLVCustomDraw(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	LRESULT result = CDRF_DODEFAULT;
	NMLVCUSTOMDRAW *custom_draw = (NMLVCUSTOMDRAW *)pnmh;

	bHandled = m_list_view.m_dragging;

	if (m_list_view.m_dragging)
	{
		if (custom_draw->nmcd.dwDrawStage == CDDS_PREPAINT)
		{
			result = CDRF_NOTIFYITEMDRAW;
		}
		else if (custom_draw->nmcd.dwDrawStage == CDDS_ITEMPREPAINT)
		{
			result = CDRF_NOTIFYPOSTPAINT;
		}
		else if (custom_draw->nmcd.dwDrawStage == CDDS_ITEMPOSTPAINT)
		{
			CDCHandle dc(custom_draw->nmcd.hdc);
			CRect marker_rect;
			long item_index = custom_draw->nmcd.dwItemSpec;

			m_list_view.GetItemRect(item_index, &marker_rect, LVIR_BOUNDS);

			if (item_index == m_list_view.m_drop_index)
			{
				marker_rect.top = marker_rect.bottom - (m_list_view.m_drop_index == m_list_view.GetItemCount() - 1 ? 2 : 1);
				dc.Rectangle(&marker_rect);
			}
			else if (item_index == m_list_view.m_drop_index + 1)
			{
				marker_rect.bottom = marker_rect.top + (m_list_view.m_drop_index == NONE ? 2 : 1);
				dc.Rectangle(&marker_rect);
			}
		}
	}

	return result;
}

void CTreelistviewView::show_context_menu(long from_list_view, HWND window, CPoint point)
{
	hierarchy_menu_items menu_entries;
	s_hierarchy_view_message msg;

	msg.type = _hierarchy_view_message_build_menu;
	msg.from_list_view = from_list_view;
	msg.node_tag = global_editor_facade->get_current_node_tag();
	msg.extractor = global_editor_facade->get_field_extractor();
	msg.point = point;
	msg.focus_index = global_editor_facade->get_current_focus_index();
	msg.selected_items = global_editor_facade->get_current_selection();
	msg.window = window;
	msg.menu_items = &menu_entries;
	msg.selected_menu_item = NULL;
	m_message_blackboard.post_message(msg);

	if (!menu_entries.empty())
	{
		std::stable_sort(menu_entries.begin(), menu_entries.end());

		c_hierarchy_context_menu menu(window, point, &menu_entries);

		menu.run();

		s_hierarchy_menu_entry const *selected_item = menu.get_selected_item();

		if (selected_item && selected_item->handler)
		{
			msg.type = _hierarchy_view_message_menu_item_selected;
			msg.menu_items = NULL;
			msg.selected_menu_item = selected_item;
			selected_item->handler->process_post(msg);
		}
	}
}

LRESULT CTreelistviewView::OnLVRightClick(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	show_context_menu(true, m_list_view, ((NMITEMACTIVATE *)pnmh)->ptAction);

	return 0;
}

LRESULT CTreelistviewView::OnTVRightClick(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	CPoint pt(GetMessagePos());

	m_tree_view.ScreenToClient(&pt);

	TVHITTESTINFO ht;

	ht.pt = pt;

	CTreeItem item = m_tree_view.HitTest(&ht);

	if (item)
	{
		item.Select();
		show_context_menu(false, m_tree_view, pt);
	}

	return TRUE;
}

LRESULT CTreelistviewView::OnLVNotify(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	bHandled = FALSE;

	LRESULT result = 0;

	if (PIN(pnmh->code, LVN_LAST, LVN_FIRST) == pnmh->code)
	{
		new_hierarchy_item *selected_node = &get_node_handler(m_tree_view.GetSelectedItem());

		if (selected_node == m_active_tree_item)
		{
			selected_node_handler().on_list_view_notify(*this, pnmh, result, bHandled);
		}
	}

	return result;
}
