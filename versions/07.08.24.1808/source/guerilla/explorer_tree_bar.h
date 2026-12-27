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
	friend int CALLBACK compare_tree_items(LPARAM a, LPARAM b, LPARAM bar);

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
	void refresh_file_status(char const* path); // of 2004, only declared: guerilla_frame.cpp still calls it
	void refresh_entire_tree();
	void add_custom_root(wchar_t const* path);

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
	void populate_new_tree_item(HTREEITEM item);
	void populate_tree_item(HTREEITEM item);

	void filter_directory(boost::shared_ptr<node_directory>& directory, DWORD parent_state);
	bool file_is_visible(node_file const& file) const;
	void apply_filter();
	void reset_filter_list();
	HTREEITEM insert_folder(HTREEITEM parent, HTREEITEM insert_after, wchar_t const* name, boost::shared_ptr<node_directory> directory);
	HTREEITEM insert_file(HTREEITEM parent, HTREEITEM insert_after, wchar_t const* name, node_file* file);
	long add_node_name(CAtlString name);

	BOOL item_is_tag(HTREEITEM item);
	BOOL item_is_directory(HTREEITEM item);

	node_file* tag_from_item(HTREEITEM item);
	CAtlString get_item_path(HTREEITEM item);
	HTREEITEM get_item_from_path(wchar_t const* path);
	HTREEITEM find_nearest_item(wchar_t const* path);
	bool get_item_data_object(HTREEITEM item, IDataObject** data_object);

	void open_tag(HTREEITEM item);

	void clear_selection();
	void select_item(HTREEITEM item, BYTE selected);
	void select_item_range(HTREEITEM first_item, HTREEITEM last_item);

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
	std::map<HTREEITEM, boost::shared_ptr<node_directory> > item_directory_map;
	HANDLE m_completion_port;
	read_directory_changes_function m_read_directory_changes;
	/* the tags folders of the installed tools and of the user, and those of the files that were opened from elsewhere; the names are guesses */
	HTREEITEM m_tools_root_item;
	boost::shared_ptr<node_directory> m_tools_directory;
	HTREEITEM m_personal_root_item;
	boost::shared_ptr<node_directory> m_personal_directory;
	std::vector<HTREEITEM> unknown_1CC;
	std::vector<boost::shared_ptr<node_directory> > m_custom_directories;
	HTREEITEM m_last_custom_root_item;
	boost::shared_ptr<node_directory> unknown_1F8;
	std::vector<CString> m_custom_roots;
	std::deque<tag_filter> m_filters;
	long m_active_filter_index;
	bool unknown_234;
	bool m_filters_changed;
	long unknown_238;
	IShellFolderPtr m_desktop_folder;
	IMallocPtr m_shell_allocator;
};

#endif // __EXPLORER_TREE_BAR_H__
