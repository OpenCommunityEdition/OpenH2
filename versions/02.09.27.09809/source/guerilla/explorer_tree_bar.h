#ifndef __EXPLORER_TREE_BAR_H__
#define __EXPLORER_TREE_BAR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries_windows.h"
#include "guerilla/explorer_bar_node.h"
#include "guerilla/resource.h"
#include "guerilla/tag_filter.h"

#include <boost/bind.hpp>
#include <boost/shared_ptr.hpp>

#include <deque>
#include <map>
#include <queue>
#include <set>
#include <vector>

#include <comdef.h>
#include <shlobj.h>

/* ---------- types */

class structured_resource_node;

class explorer_tree_bar : public CDialog
{
	DECLARE_DYNCREATE(explorer_tree_bar)

	friend struct directory_expanded_state;
	friend struct directory_path_matcher;

public:
	explorer_tree_bar();
	virtual ~explorer_tree_bar();

	enum
	{
		IDD = IDD_EXPLORER_TREE_BAR
	};

	virtual BOOL PreTranslateMessage(MSG* message);
	virtual void save_preferences(structured_resource_node& node);
	virtual void load_preferences(structured_resource_node const& node);
	virtual CSize CalcDynamicLayout(int length, DWORD mode);

	BOOL update_idle();
	void refresh_file_status(char const* path);
	void refresh_entire_tree();

	afx_msg void OnFileRefresh();

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);
	virtual LRESULT WindowProc(UINT message, WPARAM wparam, LPARAM lparam);
	virtual BOOL OnInitDialog();
	virtual void OnOK();
	virtual void OnCancel();

	void initialize_tree_data();
	void remove_file(node_file* file);
	void remove_directory(boost::shared_ptr<node_directory> directory);
	void populate_tree_item(HTREEITEM item);

	void filter_directory(boost::shared_ptr<node_directory>& directory, DWORD parent_state);
	bool file_is_visible(node_file const& file) const;
	void reset_filter_list();
	HTREEITEM insert_folder(HTREEITEM parent, HTREEITEM insert_after, char const* name, boost::shared_ptr<node_directory> directory);
	HTREEITEM insert_file(HTREEITEM parent, HTREEITEM insert_after, char const* name, node_file* file);
	long add_node_name(CAtlString name);

	BOOL item_is_tag(HTREEITEM item);

	BOOL item_is_directory(HTREEITEM item)
	{
		return m_node_names[m_tree.GetItemData(item)][0] == '\\';
	}

	node_file* tag_from_item(HTREEITEM item);
	CAtlString get_item_path(HTREEITEM item);
	HTREEITEM get_item_from_path(char const* path);
	bool get_item_data_object(HTREEITEM item, IDataObject** data_object);

	void open_tag(HTREEITEM item);
	void perform_source_control(bool (*function)(array_template<s_source_control_path> const* paths));
	void copy_or_move_tags(bool copy);
	void refresh_ss_status(HTREEITEM item);
	void make_writeable(HTREEITEM item);

	void clear_selection();
	void select_item(HTREEITEM item, BYTE selected);
	void select_item_range(HTREEITEM first_item, HTREEITEM last_item);
	void update_selection(boost::_bi::bind_t<void, boost::_mfi::mf1<void, explorer_tree_bar, HTREEITEM>, boost::_bi::list2<boost::_bi::value<explorer_tree_bar*>, boost::arg<1> > > const& function);

	afx_msg void OnWindowPosChanged(WINDOWPOS* window_position);
	afx_msg void OnLButtonDblClk(NMHDR* notification, LRESULT* result);
	afx_msg void OnTreeCustomDraw(NMHDR* notification, LRESULT* result);
	afx_msg void OnPaint();
	afx_msg BOOL OnEraseBkgnd(CDC* dc);
	afx_msg int OnCreate(LPCREATESTRUCT create);
	afx_msg void OnItemExpandingTree(NMHDR* notification, LRESULT* result);
	afx_msg void OnSelChangedTree(NMHDR* notification, LRESULT* result);
	afx_msg void OnClickTree(NMHDR* notification, LRESULT* result);
	afx_msg void OnSelChangingTree(NMHDR* notification, LRESULT* result);
	afx_msg void OnItemExpandedTree(NMHDR* notification, LRESULT* result);
	afx_msg void OnDestroy();
	afx_msg void OnSetFocusTree(NMHDR* notification, LRESULT* result);
	afx_msg void OnGetDispInfoTree(NMHDR* notification, LRESULT* result);
	afx_msg void OnApplyFilter();
	afx_msg void OnModifyFilterButton();
	afx_msg void OnBeginDragTree(NMHDR* notification, LRESULT* result);
	afx_msg void OnMouseMove(UINT flags, CPoint point);
	afx_msg void OnLButtonUp(UINT flags, CPoint point);
	afx_msg void OnEditCopy();
	afx_msg void OnRclickTree(NMHDR* notification, LRESULT* result);
	afx_msg void OnReturn(NMHDR* notification, LRESULT* result);
	afx_msg void OnSourceControlGetLatest();
	afx_msg void OnSourceControlCheckout();
	afx_msg void OnSourceControlCheckin();
	afx_msg void OnSourceControlUndocheckout();

	void OnActivateItems(LRESULT* result);

	DECLARE_MESSAGE_MAP()

	CComboBox m_filter_list;
	CTreeCtrl m_tree;
	CSize m_docked_size;
	CSize m_floating_size;
	CImageList m_tree_images;
	CImageList m_drag_images;
	long m_old_item_selected;
	long m_new_item_selected;
	HTREEITEM m_last_selected_item;
	std::set<HTREEITEM> m_selected_items;
	std::vector<CAtlString> m_node_names;
	std::priority_queue<long> m_free_node_names;
	boost::shared_ptr<node_directory> m_root_directory;
	std::map<HTREEITEM, boost::shared_ptr<node_directory> > item_directory_map;
	HANDLE m_completion_port;
	read_directory_changes_function m_read_directory_changes;
	HTREEITEM m_root_item;
	std::deque<tag_filter> m_filters;
	long m_active_filter_index;
	bool unknown_1A4;
	bool m_filters_changed;
	long unknown_1A8;
	IShellFolderPtr m_desktop_folder;
	IMallocPtr m_shell_allocator;
};

#endif // __EXPLORER_TREE_BAR_H__
