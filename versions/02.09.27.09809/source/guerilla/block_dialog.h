#ifndef __BLOCK_DIALOG_H__
#define __BLOCK_DIALOG_H__
#pragma once

/* ---------- headers */

#include "boost/scoped_ptr.hpp"
#include "guerilla/FieldCButton.h"
#include "guerilla/FieldCComboBox.h"
#include "guerilla/block_indent.h"
#include "guerilla/field_dialog.h"
#include "guerilla/resource.h"
#include "guerilla/tag_information.h"
#include "guerilla/transparent_static.h"
#include "memory/array.h"
#include "toolbox/editor_helpers.h"

#include <memory>

/* ---------- types */

class block_dialog : public field_dialog
{
	DECLARE_DYNCREATE(block_dialog)

	friend class field_dialog;
	friend class tag_view;

public:
	block_dialog();

	enum
	{
		IDD = IDD_BLOCK
	};

	virtual BOOL create(CWnd* parent, field_information* field);
	virtual BOOL update(BOOL save);

	static bool g_show_block_sizes;

protected:
	class c_tag_block_filter_proc_wrapper;

	virtual void postprocess();
	virtual BOOL post_create_initialize(tag_view_interface* tag_view);
	virtual BOOL size_recursive(tag_view_interface* tag_view, CPoint* position);
	virtual void set_height(int height);
	virtual void SetModifiedFlag();
	virtual void DoDataExchange(CDataExchange* data_exchange);

	block_information* get_block_information()
	{
		return static_cast<block_information*>(field_info);
	}

	tag_block* get_block()
	{
		return static_cast<tag_block*>(field_info->address);
	}

	long get_element_count()
	{
		tag_block* block = get_block();

		return block ? block->count : 0;
	}

	/* the number of elements in the list: a sorted block may show fewer than it has */
	long get_list_count()
	{
		return m_sorted_elements.get() ? m_sorted_elements->size() : get_element_count();
	}

	long get_element_index_from_list(long list_index);
	void change_element(int delta);
	void update_block_list();
	void refresh_block_list();
	void check_blockname(field_information* field);

	afx_msg void OnBlockDropdown();
	afx_msg void OnBlockSelectionOK();
	afx_msg void OnAdd();
	afx_msg void OnInsert();
	afx_msg void OnDuplicate();
	afx_msg void OnDelete();
	afx_msg void OnDeleteAll();
	afx_msg void OnPrevBlockElement();
	afx_msg void OnNextBlockElement();
	afx_msg void OnDrawItem(int control_id, LPDRAWITEMSTRUCT draw_item);
	afx_msg void OnSelchangeBlock();
	afx_msg void OnMeasureItem(int control_id, LPMEASUREITEMSTRUCT measure_item);
	afx_msg void OnEnable(BOOL enable);
	afx_msg void OnToggleBlock();
	afx_msg void OnToggleWide();
	afx_msg void OnWindowPosChanged(WINDOWPOS* window_position);

	transparent_static m_block_name;
	FieldCComboBox m_block_list;
	FieldCButton m_add_button;
	FieldCButton m_insert_button;
	FieldCButton m_duplicate_button;
	FieldCButton m_delete_button;
	FieldCButton m_delete_all_button;
	FieldCButton m_toggle_button;
	CStatic m_fields_frame;
	block_indent m_top_indent;
	block_indent m_left_indent;
	boost::scoped_ptr<c_sorted_element_map> m_sorted_elements;
	field_dialog* m_last_child;
	bool m_wide; // the list takes the place of the buttons
	bool m_expanded;
	bool m_empty;
	bool m_updating;
	CSize m_expanded_size;
	CSize m_collapsed_size;
	CRect m_block_list_rect;

	DECLARE_MESSAGE_MAP()
};

#endif // __BLOCK_DIALOG_H__
