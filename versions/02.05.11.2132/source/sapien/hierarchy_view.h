#ifndef __HIERARCHY_VIEW_H__
#define __HIERARCHY_VIEW_H__
#pragma once

/* ---------- headers */

#include "sapien/bit_vector.h"
#include "sapien/editor_view_interface.h"
#include <bitset>

/* ---------- constants */

#define WM_REFRESH_MANUALLY (WM_USER + 0xFEA)

enum
{
	_hierarchy_tree_view_id = 0xFEED,
	_hierarchy_list_view_id = 0xCACA,
};

enum
{
	k_hierarchy_edit_text_length = 256,
};

/* ---------- types */

class new_hierarchy_item;

/* The list with the elements of the selected node. */
class CInstanceListView : public CWindowImpl<CInstanceListView, CListViewCtrl>
{
public:
	virtual BOOL PreTranslateMessage(MSG *pMsg)
	{
		return FALSE;
	}

	BEGIN_MSG_MAP(CInstanceListView)
	END_MSG_MAP()

	void OnSetSelection(select_item_transaction const &transaction);
};

/* The tree with the parts of the scenario on the left, the list on the right. */
class CTreelistviewView : public editor_view_interface, public CSplitterWindow
{
public:
	enum
	{
		_active_type_changed = 0,
		_selection_changed,
		k_number_of_operations,
	};

	virtual void initialize_for_new_map();
	virtual void dispose_from_old_map();
	virtual void update(bit_vector const &selected_items);
	virtual void reset(editor_view_undo_collection const *undo_collection);
	virtual void add_undo_state(editor_view_undo_collection *undo_collection, bool redo);
	virtual void on_new_item(new_item_transaction const &transaction);
	virtual void on_delete_selected_items(delete_item_transaction const &transaction);
	virtual void on_set_selection(select_item_transaction const &transaction);
	virtual void on_invalidate_items(invalidate_item_transaction const &transaction);
	virtual void on_active_type_changed();
	virtual void on_activate_selection(select_item_transaction const &transaction);

	BEGIN_MSG_MAP(CTreelistviewView)
		MESSAGE_HANDLER(WM_REFRESH_MANUALLY, OnRefreshManually)
		MESSAGE_HANDLER(WM_CREATE, OnCreate)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		NOTIFY_HANDLER(_hierarchy_tree_view_id, TVN_SELCHANGED, OnTVSelChanged)
		NOTIFY_HANDLER(_hierarchy_tree_view_id, NM_RCLICK, OnTVRightClick)
		NOTIFY_HANDLER(_hierarchy_tree_view_id, TVN_ENDLABELEDIT, OnTVEndLabelEdit)
		NOTIFY_HANDLER(_hierarchy_tree_view_id, TVN_BEGINLABELEDIT, OnTVBeginLabelEdit)
		NOTIFY_HANDLER(_hierarchy_tree_view_id, TVN_GETDISPINFO, OnTVGetDispInfo)
		NOTIFY_HANDLER(_hierarchy_tree_view_id, NM_RETURN, OnTVItemActivate)
		NOTIFY_HANDLER(_hierarchy_list_view_id, LVN_GETDISPINFO, OnLVGetDispInfo)
		NOTIFY_HANDLER(_hierarchy_list_view_id, LVN_ITEMACTIVATE, OnLVItemActivate)
		NOTIFY_HANDLER(_hierarchy_list_view_id, LVN_ITEMCHANGED, OnLVItemChanged)
		NOTIFY_HANDLER(_hierarchy_list_view_id, LVN_ODSTATECHANGED, OnLVODStateChanged)
		NOTIFY_HANDLER(_hierarchy_list_view_id, LVN_INSERTITEM, OnLVInsertItem)
		NOTIFY_HANDLER(_hierarchy_list_view_id, LVN_DELETEITEM, OnLVDeleteItem)
		NOTIFY_HANDLER(_hierarchy_list_view_id, LVN_DELETEALLITEMS, OnLVDeleteAllItems)
		NOTIFY_CODE_HANDLER(LVN_KEYDOWN, OnLVKeyDown)
		NOTIFY_CODE_HANDLER(TVN_KEYDOWN, OnTVKeyDown)
		COMMAND_ID_HANDLER(0x8005, OnAddItem)
		COMMAND_ID_HANDLER(0x8007, OnDelete)
		CHAIN_MSG_MAP(CSplitterWindow)
	END_MSG_MAP()

	LRESULT OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnRefreshManually(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);

	LRESULT OnAddItem(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnDelete(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnEditCommand(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnEditTypes(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);

	LRESULT OnTVSelChanged(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnTVRightClick(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnTVEndLabelEdit(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnTVBeginLabelEdit(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnTVGetDispInfo(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnTVItemActivate(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnTVKeyDown(int idCtrl, NMHDR *pnmh, BOOL &bHandled);

	LRESULT OnLVGetDispInfo(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnLVItemActivate(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnLVItemChanged(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnLVODStateChanged(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnLVInsertItem(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnLVDeleteItem(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnLVDeleteAllItems(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnLVKeyDown(int idCtrl, NMHDR *pnmh, BOOL &bHandled);

	/* Called once, when the window exists. */
	void initialize_me_first();
	void RefreshButtons();

	new_hierarchy_item &get_node_handler(HTREEITEM tree_item);
	new_hierarchy_item &selected_node_handler();

	CTreeViewCtrlEx m_tree_view;
	CInstanceListView m_list_view;
	CWindow m_dialog_bar;

private:
	void update_queued_selection();

	/* The selection of the list, collected until the message WM_REFRESH_MANUALLY arrives. */
	bit_vector queued_selection;
	long queued_item_count;
	bool selection_queued;
	bool items_deleted;

	new_hierarchy_item *mission;
	new_hierarchy_item *m_selected_item;
	std::bitset<k_number_of_operations> started_operations;

	char m_edit_text[k_hierarchy_edit_text_length];
	bool m_label_edit_enabled;
	long unknown_1C0;
	long unknown_1C4;
};

/* ---------- prototypes */

/* Asserts that the selected items of the list are those of `selection_state`. */
void validate_list_selection_state(CListViewCtrl &ctrl, bit_vector const &selection_state);

#endif // __HIERARCHY_VIEW_H__
