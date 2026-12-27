#ifndef __HIERARCHY_VIEW_H__
#define __HIERARCHY_VIEW_H__
#pragma once

/* ---------- headers */

#include "sapien/bit_vector.h"
#include "sapien/editor_view_interface.h"
#include "sapien/hierarchy_view_message.h"
#include <bitset>

/* ---------- constants */

#define HIERARCHY_VIEW_H "e:\\h2v\\main\\source\\h2sapien\\hierarchy_view.h"

#define WM_REFRESH_MANUALLY (WM_USER + 0xFEA)

enum
{
	_hierarchy_tree_view_id = 0xFEED,
	_hierarchy_list_view_id = 0xCACA,
};

enum
{
	k_hierarchy_edit_text_length = 256,

	/* what the list draws while something is dragged: nothing */
	k_no_drop_index = -2,
	k_drag_scroll_timer_period = 20,
	k_minimum_drag_scroll_distance = 10,
};

/* ---------- types */

class new_hierarchy_item;
class tag_block_interface;

/* What the editor asks of the view with the hierarchy. */
class c_hierarchy_view_interface
{
public:
	virtual void navigate_to_block(tag_block_interface *block, long element_index) = 0;
	virtual void navigate_to_folder(long folder_index) = 0;
};

/* The list with the elements of the selected node. */
class CInstanceListView : public CWindowImpl<CInstanceListView, CListViewCtrl>
{
public:
	CInstanceListView();

	virtual BOOL PreTranslateMessage(MSG *pMsg)
	{
		return FALSE;
	}

	BEGIN_MSG_MAP(CInstanceListView)
		if (m_dragging && (GetKeyState(VK_ESCAPE) & 0x8000))
		{
			end_drag(false);
		}

		MESSAGE_HANDLER(WM_PAINT, OnPaint)
		MESSAGE_HANDLER(WM_TIMER, OnTimer)
		MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
		MESSAGE_HANDLER(WM_LBUTTONUP, OnLButtonUp)
	match_end_msg_map(HIERARCHY_VIEW_H, 40)

	LRESULT OnPaint(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		bHandled = FALSE;

		return 0;
	}

	LRESULT OnLButtonUp(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnTimer(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnMouseMove(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);

	/* Whether the items can be moved with the mouse. */
	void allow_drag(bool allow);
	void begin_drag(CPoint point);
	void end_drag(bool drop);

	bool m_drag_allowed;
	bool m_dragging;
	CImageList m_drag_image;
	HCURSOR m_drag_cursor;
	HCURSOR m_saved_cursor;
	UINT m_scroll_timer;

	/* The dragged items go behind this one. */
	long m_drop_index;
};

/* The tree with the parts of the scenario on the left, the list on the right. */
class CTreelistviewView : public editor_view_interface, public c_hierarchy_view_interface, public CSplitterWindow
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
	virtual void reset(editor_view_persist_collection const *undo_collection);
	virtual void add_undo_state(editor_view_persist_collection *undo_collection, bool redo);
	virtual void on_new_item(new_item_transaction const &transaction);
	virtual void on_delete_selected_items(delete_item_transaction const &transaction);
	virtual void on_set_selection(select_item_transaction const &transaction);
	virtual void on_invalidate_items(invalidate_item_transaction const &transaction);
	virtual void on_active_type_changed();
	virtual void on_activate_selection(select_item_transaction const &transaction);

	virtual void navigate_to_block(tag_block_interface *block, long element_index);
	virtual void navigate_to_folder(long folder_index);

	BEGIN_MSG_MAP(CTreelistviewView)
		MESSAGE_HANDLER(WM_REFRESH_MANUALLY, OnRefreshManually)
		MESSAGE_HANDLER(WM_CREATE, OnCreate)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		NOTIFY_HANDLER(_hierarchy_tree_view_id, NM_RCLICK, OnTVRightClick)
		NOTIFY_HANDLER(_hierarchy_tree_view_id, TVN_SELCHANGED, OnTVSelChanged)
		NOTIFY_HANDLER(_hierarchy_tree_view_id, TVN_GETDISPINFO, OnTVGetDispInfo)
		NOTIFY_HANDLER(_hierarchy_tree_view_id, NM_RETURN, OnTVItemActivate)
		NOTIFY_HANDLER(_hierarchy_list_view_id, LVN_GETDISPINFO, OnLVGetDispInfo)
		NOTIFY_HANDLER(_hierarchy_list_view_id, LVN_ITEMACTIVATE, OnLVItemActivate)
		NOTIFY_HANDLER(_hierarchy_list_view_id, LVN_BEGINDRAG, OnLVBeginDrag)
		NOTIFY_HANDLER(_hierarchy_list_view_id, NM_CUSTOMDRAW, OnLVCustomDraw)
		NOTIFY_HANDLER(_hierarchy_list_view_id, NM_RCLICK, OnLVRightClick)
		NOTIFY_ID_HANDLER(_hierarchy_list_view_id, OnLVNotify)
		NOTIFY_CODE_HANDLER(LVN_KEYDOWN, OnLVKeyDown)
		COMMAND_ID_HANDLER(0x8005, OnAddItem)
		COMMAND_ID_HANDLER(0x8007, OnDelete)
		CHAIN_MSG_MAP(CSplitterWindow)
	match_end_msg_map(HIERARCHY_VIEW_H, 124)

	BOOL PreTranslateMessage(MSG *pMsg)
	{
		return FALSE;
	}

	LRESULT OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnRefreshManually(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);

	LRESULT OnAddItem(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnDelete(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnEditTypes(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);

	LRESULT OnTVSelChanged(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnTVRightClick(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnTVGetDispInfo(int idCtrl, NMHDR *pnmh, BOOL &bHandled);

	LRESULT OnLVGetDispInfo(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnLVBeginDrag(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnLVCustomDraw(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnLVRightClick(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnLVNotify(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnLVKeyDown(int idCtrl, NMHDR *pnmh, BOOL &bHandled);

	LRESULT OnTVItemActivate(int idCtrl, NMHDR *pnmh, BOOL &bHandled);
	LRESULT OnLVItemActivate(int idCtrl, NMHDR *pnmh, BOOL &bHandled);

	/* Called once, when the window exists. */
	void initialize_me_first();
	void RefreshButtons();

	/* on_refresh_manually of the selected node is called when the messages before have been handled. */
	void request_refresh();

	new_hierarchy_item &get_node_handler(HTREEITEM tree_item);
	new_hierarchy_item &selected_node_handler();

	CTreeViewCtrlEx m_tree_view;
	CInstanceListView m_list_view;
	CWindow m_dialog_bar;

private:
	void enter_tree_item(HTREEITEM tree_item);
	void leave_tree_item(HTREEITEM tree_item);
	void show_context_menu(long from_list_view, HWND window, CPoint point);

	/* Left over: block_list_view_node collects the selection now. */
	bit_vector queued_selection;
	long queued_item_count;
	bool selection_queued;
	bool items_deleted;

	new_hierarchy_item *mission;
	new_hierarchy_item *m_active_tree_item;
	std::bitset<k_number_of_operations> started_operations;

	char m_edit_text[k_hierarchy_edit_text_length];
	bool m_label_edit_enabled;
	long unknown_1DC;
	long unknown_1E0;
	long unknown_1E4;
	self_registered_blackboard<s_hierarchy_view_message, s_hierarchy_view_message_descriptor> m_message_blackboard;
};

/* ---------- prototypes */

/* Goes through the selected items of the list and those of `selection_state`, but compares nothing any more. */
void validate_list_selection_state(CListViewCtrl &ctrl, bit_vector const &selection_state);

/* ---------- globals */

extern c_hierarchy_view_interface *global_hierarchy_view;

#endif // __HIERARCHY_VIEW_H__
