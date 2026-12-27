/* ---------- headers */

#include "sapien/stdafx.h"
#include "sapien/hierarchy_view.h"
#include "sapien/assert_cast.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_view_undo.h"
#include "sapien/hierarchy_item_container.h"
#include "sapien/item_transactions.h"
#include "sapien/new_hierarchy_items.h"
#include "sapien/scenario_type_list_dlg.h"
#include <vector>

/* ---------- constants */

#define THIS_FILE "hierarchy_view.cpp"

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
};

/* ---------- globals */

static CScenarioTypeListDlg scenario_type_list;
type_list_interface *global_type_list = &scenario_type_list;

/* ---------- code */

new_hierarchy_item &CTreelistviewView::get_node_handler(HTREEITEM tree_item)
{
	static hierarchy_item_base null_node;
	new_hierarchy_item *node = &null_node;

	if (tree_item)
	{
		node = (new_hierarchy_item *)CTreeItem(tree_item, &m_tree_view).GetData();
		match_assert(THIS_FILE, 124, node);
	}

	return *node;
}

new_hierarchy_item &CTreelistviewView::selected_node_handler()
{
	new_hierarchy_item &item = get_node_handler(m_tree_view.GetSelectedItem());

	match_assert(THIS_FILE, 134, &item==m_selected_item);

	return item;
}

void CTreelistviewView::initialize_me_first()
{
	CRect rect;

	match_assert(THIS_FILE, 142, !mission);

	GetClientRect(&rect);
	SetSplitterPos(rect.Width() / 2);
	mission = create_hierarchy(m_tree_view);
}

void CTreelistviewView::initialize_for_new_map()
{
	match_assert(THIS_FILE, 155, mission);

	reset(NULL);
}

void CTreelistviewView::dispose_from_old_map()
{
}

void CTreelistviewView::update(bit_vector const &selected_items)
{
	selected_node_handler().on_update(*this, selected_items);
}

void CTreelistviewView::reset(editor_view_undo_collection const *undo_collection)
{
	HWND window = UnsubclassWindow();

	mission->reset_data(*this);
	m_tree_view.Invalidate(FALSE);
	SubclassWindow(window);

	bool selection_restored = false;
	HTREEITEM selected_item = m_tree_view.GetSelectedItem();

	m_selected_item = NULL;

	if (undo_collection)
	{
		boost::shared_ptr<editor_view_undo_state const> undo_state = undo_collection->get_undo_info(typeid(*this));
		hierarchy_view_undo_state const *view_state = dynamic_cast<hierarchy_view_undo_state const *>(undo_state.get());

		if (view_state)
		{
			new_hierarchy_item *node = mission->find_node(&view_state->node_path.front(), view_state->node_path.size());

			if (node)
			{
				hierarchy_item_container *container = assert_cast<hierarchy_item_container *>(node);

				selection_restored = container->tree_item != selected_item && container->tree_item.Select();
			}
		}
	}

	if (!selection_restored && selected_item)
	{
		new_hierarchy_item &selected_node = get_node_handler(selected_item);

		m_selected_item = &selected_node;
		selected_node.on_node_lose_focus(*this);

		node_information_facade *node_info = assert_cast<hierarchy_item_container *>(&selected_node)->node_info.get();

		selected_node.on_node_set_focus(*this);
		started_operations.set(_active_type_changed);
		global_hierarchy_facade_interface->set_active_node_information(node_info);
		started_operations.reset(_active_type_changed);
	}
}

void CTreelistviewView::add_undo_state(editor_view_undo_collection *undo_collection, bool redo)
{
	boost::shared_ptr<hierarchy_view_undo_state> undo_state(new hierarchy_view_undo_state);

	if (!redo)
	{
		HTREEITEM selected_item = m_tree_view.GetSelectedItem();

		if (selected_item)
		{
			new_hierarchy_item &selected_node = get_node_handler(selected_item);
			dword tag_array[k_maximum_node_path_length];
			dword *end = selected_node.save_node_path(tag_array, NUMBEROF(tag_array));

			match_warn(THIS_FILE, 260, mission->find_node(tag_array, end-tag_array)==&selected_node);

			undo_state->node_path.clear();
			undo_state->node_path.insert(undo_state->node_path.begin(), tag_array, end);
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

void CTreelistviewView::on_set_selection(select_item_transaction const &transaction)
{
	if (!started_operations.at(_selection_changed))
	{
		started_operations.set(_selection_changed);
		queued_selection = transaction.current_selected_items;
		selection_queued = false;
		m_list_view.OnSetSelection(transaction);
		selected_node_handler().on_select_item(*this, transaction);
		started_operations.reset(_selection_changed);
	}

	validate_list_selection_state(m_list_view, transaction.current_selected_items);
}

void CTreelistviewView::on_invalidate_items(invalidate_item_transaction const &transaction)
{
	selected_node_handler().on_invalidate_items(*this, transaction);
}

void CTreelistviewView::on_active_type_changed()
{
	match_assert(THIS_FILE, 305, started_operations.at(_active_type_changed));
}

void CTreelistviewView::on_activate_selection(select_item_transaction const &transaction)
{
}

LRESULT CTreelistviewView::OnTVSelChanged(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	NMTREEVIEW *notification = (NMTREEVIEW *)pnmh;

	if (notification->itemNew.hItem != notification->itemOld.hItem)
	{
		if (notification->itemOld.hItem)
		{
			get_node_handler(notification->itemOld.hItem).on_node_lose_focus(*this);
		}

		m_selected_item = NULL;

		node_information_facade *node_info = NULL;

		if (notification->itemNew.hItem)
		{
			new_hierarchy_item &selected_node = get_node_handler(notification->itemNew.hItem);

			match_assert(THIS_FILE, 363, dynamic_cast<hierarchy_item_container *>(&selected_node));

			node_info = static_cast<hierarchy_item_container &>(selected_node).node_info.get();
			m_selected_item = &selected_node;
			selected_node.on_node_set_focus(*this);
		}

		started_operations.set(_active_type_changed);
		global_hierarchy_facade_interface->set_active_node_information(node_info);
		started_operations.reset(_active_type_changed);
	}

	RefreshButtons();

	return 0;
}

LRESULT CTreelistviewView::OnTVRightClick(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	return 0;
}

LRESULT CTreelistviewView::OnTVEndLabelEdit(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	return 0;
}

LRESULT CTreelistviewView::OnTVBeginLabelEdit(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	return !m_label_edit_enabled;
}

LRESULT CTreelistviewView::OnTVKeyDown(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	return bHandled;
}

LRESULT CTreelistviewView::OnTVGetDispInfo(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	NMTVDISPINFO *display_info = (NMTVDISPINFO *)pnmh;
	CTreeItem item(display_info->item.hItem, &m_tree_view);

	get_node_handler(item).on_node_get_disp_info(display_info->item, item);

	return 0;
}

void validate_list_selection_state(CListViewCtrl &ctrl, bit_vector const &selection_state)
{
	match_assert(THIS_FILE, 445, selection_state.size()==ctrl.GetItemCount());

	int next_list_view_item = NONE;
	long next_transaction_item = NONE;

	do
	{
		next_list_view_item = ctrl.GetNextItem(next_list_view_item, LVNI_SELECTED);
		next_transaction_item = selection_state.next_set_flag(next_transaction_item);
		match_assert(THIS_FILE, 454, next_list_view_item==next_transaction_item);
	} while (next_list_view_item != NONE);
}

void CTreelistviewView::update_queued_selection()
{
	queued_selection.resize(queued_item_count);

	if (items_deleted)
	{
		queued_selection.clear();
		items_deleted = false;
	}
}

LRESULT CTreelistviewView::OnRefreshManually(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	if (!started_operations.at(_selection_changed) && selection_queued)
	{
		int focus_index = m_list_view.GetNextItem(NONE, LVNI_FOCUSED);

		update_queued_selection();
		validate_list_selection_state(m_list_view, queued_selection);
		started_operations.set(_selection_changed);
		global_hierarchy_facade_interface->set_selection_direct(focus_index, queued_selection);
		started_operations.reset(_selection_changed);
		selection_queued = false;
	}

	return 0;
}

LRESULT CTreelistviewView::OnLVItemChanged(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	NMLISTVIEW *notification = (NMLISTVIEW *)pnmh;

	if (!started_operations.at(_selection_changed) && (notification->uChanged & LVIF_STATE) != 0 && ((notification->uNewState ^ notification->uOldState) & LVIS_SELECTED) != 0)
	{
		update_queued_selection();

		if (!selection_queued)
		{
			PostMessage(WM_REFRESH_MANUALLY);
		}

		selection_queued = true;

		if (notification->iItem != NONE)
		{
			queued_selection.set_flag(notification->iItem, (notification->uNewState & LVIS_SELECTED) != 0);
		}
		else if ((notification->uNewState & LVIS_SELECTED) != 0)
		{
			queued_selection.set();
		}
		else
		{
			queued_selection.clear();
		}
	}

	return 0;
}

LRESULT CTreelistviewView::OnLVODStateChanged(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	return 0;
}

LRESULT CTreelistviewView::OnLVGetDispInfo(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	NMLVDISPINFO *display_info = (NMLVDISPINFO *)pnmh;

	display_info->item.lParam = m_list_view.GetItemData(display_info->item.iItem);
	selected_node_handler().on_item_get_disp_info(display_info->item);

	return 0;
}

LRESULT CTreelistviewView::OnLVItemActivate(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	global_editor_facade->activate_selection();

	return 0;
}

LRESULT CTreelistviewView::OnTVItemActivate(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	global_editor_facade->activate_selection();

	return 0;
}

LRESULT CTreelistviewView::OnLVInsertItem(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	queued_item_count++;

	return 0;
}

LRESULT CTreelistviewView::OnLVDeleteItem(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	match_assert(THIS_FILE, 573, queued_item_count>0);

	queued_item_count--;
	items_deleted = true;

	return 0;
}

LRESULT CTreelistviewView::OnLVDeleteAllItems(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	queued_item_count = 0;
	queued_selection.resize(0);

	return TRUE;
}

LRESULT CTreelistviewView::OnLVKeyDown(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
{
	NMLVKEYDOWN *key_down = (NMLVKEYDOWN *)pnmh;

	if (key_down->wVKey != VK_DELETE)
	{
		bHandled = FALSE;
	}
	else if (editor_get_command_active_state(1))
	{
		global_editor_facade->delete_selected_items();
	}

	return bHandled;
}

LRESULT CTreelistviewView::OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	mission = NULL;
	m_label_edit_enabled = false;
	unknown_1C0 = 0;
	started_operations.reset();
	selection_queued = false;
	items_deleted = false;
	queued_item_count = 0;
	m_selected_item = NULL;

	SetSplitterExtendedStyle(0);
	CSplitterWindow::OnCreate(uMsg, wParam, lParam, bHandled);

	m_tree_view.Create(m_hWnd, rcDefault, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | TVS_HASBUTTONS | TVS_HASLINES | TVS_LINESATROOT | TVS_EDITLABELS | TVS_SHOWSELALWAYS, WS_EX_CLIENTEDGE);
	m_tree_view.SetDlgCtrlID(_hierarchy_tree_view_id);

	m_list_view.Create(m_hWnd, rcDefault, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | LVS_REPORT | LVS_SHOWSELALWAYS, WS_EX_CLIENTEDGE);
	m_list_view.SetDlgCtrlID(_hierarchy_list_view_id);
	m_list_view.InsertColumn(0, "Name", LVCFMT_LEFT, 200, 0);

	CImageList image_list;

	image_list.Create(16, 16, ILC_MASK, 3, 6);
	image_list.AddIcon(LoadIcon(_Module.GetResourceInstance(), MAKEINTRESOURCE(_node_closed_icon)));
	image_list.AddIcon(LoadIcon(_Module.GetResourceInstance(), MAKEINTRESOURCE(_node_open_icon)));
	image_list.AddIcon(LoadIcon(_Module.GetResourceInstance(), MAKEINTRESOURCE(_node_icon)));
	m_tree_view.SetImageList(image_list, TVSIL_NORMAL);

	image_list.Create(16, 16, ILC_MASK, 1, 6);
	image_list.AddIcon(LoadIcon(_Module.GetResourceInstance(), MAKEINTRESOURCE(_item_icon)));
	image_list.AddIcon(LoadIcon(_Module.GetResourceInstance(), MAKEINTRESOURCE(_item_selected_icon)));
	m_list_view.SetImageList(image_list, LVSIL_SMALL);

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

LRESULT CTreelistviewView::OnEditCommand(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	return 0;
}

LRESULT CTreelistviewView::OnEditTypes(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (!scenario_type_list.m_hWnd)
	{
		scenario_type_list.Create(*this);
		scenario_type_list.ShowWindow(SW_SHOW);
	}

	return 0;
}

void CTreelistviewView::RefreshButtons()
{
	::EnableWindow(m_dialog_bar.GetDlgItem(_hierarchy_add_button), editor_get_command_active_state(0));
	::EnableWindow(m_dialog_bar.GetDlgItem(_hierarchy_delete_button), editor_get_command_active_state(1));
	::EnableWindow(m_dialog_bar.GetDlgItem(_hierarchy_go_to_selection_button), editor_get_command_active_state(2));
}

void CInstanceListView::OnSetSelection(select_item_transaction const &transaction)
{
	if (GetNextItem(NONE, LVNI_FOCUSED) != NONE)
	{
		SetItemState(transaction.focus_index, 0, LVIS_FOCUSED);
	}

	SetItemState(transaction.focus_index, LVIS_FOCUSED, LVIS_FOCUSED);

	bit_vector new_items(transaction.current_selected_items);

	for (int list_index = GetNextItem(NONE, LVNI_SELECTED); list_index != NONE; list_index = GetNextItem(NONE, LVNI_SELECTED))
	{
		if (!new_items.get_flag(list_index))
		{
			SetItemState(list_index, 0, LVIS_SELECTED);
		}
		else
		{
			new_items.set_flag(list_index, false);
		}
	}

	for (long item_index = transaction.current_selected_items.first_set_flag(); item_index != NONE; item_index = transaction.current_selected_items.next_set_flag(item_index))
	{
		SetItemState(item_index, LVIS_SELECTED, LVIS_SELECTED);
	}
}
