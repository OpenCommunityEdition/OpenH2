#ifndef __TAG_VIEW_H__
#define __TAG_VIEW_H__
#pragma once

/* ---------- headers */

#include "guerilla/resource.h"

#include <boost/shared_ptr.hpp>
#include <deque>

/* ---------- types */

class field_dialog;
class field_information;
class tag_document;
struct tag_block;
struct tag_block_definition;

class tag_view_interface
{
public:
	virtual BOOL create_children_recursive(field_information* first_field, CWnd* parent, CSize* size, CPoint* position, field_dialog** out_first_field_dialog);
	virtual CRect get_field_dialog_rect_recursive(field_dialog* first_field_dialog, CWnd* window);
	virtual void on_child_size_change(field_dialog* child, const CSize& old_size, const CSize& new_size);

	virtual BOOL is_field_dialog_visible(field_dialog* dialog)
	{
		return TRUE;
	}

	virtual void on_block_element_modified(tag_block* block, long element_index) = 0;
	virtual void save_undo_state() = 0;
	virtual CPoint get_scroll_offset() = 0;

protected:
	virtual void resize_self_on_child_size_change(const CSize& old_size, const CSize& new_size) = 0;
};

class tag_view :
	public CFormView,
	public tag_view_interface
{
	DECLARE_DYNCREATE(tag_view)

public:
	enum
	{
		IDD = IDD_TAG_VIEW
	};

	virtual ~tag_view();

	virtual void OnInitialUpdate();
	virtual BOOL OnCmdMsg(UINT id, int code, void* extra, AFX_CMDHANDLERINFO* handler_info);
	virtual BOOL PreTranslateMessage(MSG* message);
	virtual BOOL OnScroll(UINT scroll_code, UINT position, BOOL do_scroll = TRUE);
	virtual BOOL OnScrollBy(CSize scroll_size, BOOL do_scroll = TRUE);

	virtual BOOL is_field_dialog_visible(field_dialog* dialog);
	virtual void on_block_element_modified(tag_block* block, long element_index);
	virtual void save_undo_state();
	virtual CPoint get_scroll_offset();

protected:
	friend class FieldCButton;
	friend class FieldCComboBox;
	friend class FieldCEdit;

	/* where the user was: the elements of all blocks and the focus */
	struct s_navigation_focus
	{
		enum
		{
			MAXIMUM_BLOCK_STATES = 256
		};

		long block_states[MAXIMUM_BLOCK_STATES];
		CWnd* focus_window;
		field_dialog* focus_dialog;
	};

	/* the block that the user has changed, until the timer has run out */
	struct s_modified_block
	{
		s_modified_block() :
			element_index(NONE),
			definition(NULL)
		{
		}

		s_modified_block(tag_block_definition const* block_definition, long index) :
			element_index(index),
			definition(block_definition)
		{
		}

		bool valid() const
		{
			return element_index != NONE && definition;
		}

		bool operator!=(s_modified_block const& other) const
		{
			return element_index != other.element_index || definition != other.definition;
		}

		long element_index;
		tag_block_definition const* definition;
	};

	typedef boost::shared_ptr<s_navigation_focus> navigation_focus_ptr;
	typedef std::deque<navigation_focus_ptr> navigation_focus_stack;

	tag_view();

	navigation_focus_ptr get_navigation_focus();
	void set_navigation_focus(navigation_focus_ptr focus);
	void update_block_index_fields(tag_block_definition const* block_definition, long element_index, field_information* parent, field_information* first_field);
	void update_modified_block();

	virtual void resize_self_on_child_size_change(const CSize& old_size, const CSize& new_size);

	tag_document* GetDocument() { return reinterpret_cast<tag_document*>(m_pDocument); }

	afx_msg void OnPageDown();
	afx_msg void OnPageUp();
	afx_msg void OnEndKey();
	afx_msg void OnHomeKey();
	afx_msg void OnNextTag();
	afx_msg void OnFocusChange(CWnd* window);
	afx_msg void OnSetFocus(CWnd* old_window);
	afx_msg void OnPaint();
	afx_msg void OnUpdateEditImportTag(CCmdUI* command_ui);
	afx_msg void OnEditImportTag();
	afx_msg void OnUpdateEditUndo(CCmdUI* command_ui);
	afx_msg void OnEditUndo();
	afx_msg void OnUpdateEditRedo(CCmdUI* command_ui);
	afx_msg void OnEditRedo();
	afx_msg void OnUpdateShowBlockSizes(CCmdUI* command_ui);
	afx_msg void OnShowBlockSizes();
	afx_msg void OnFileGetTagReport();
	afx_msg void OnHoldTag();
	afx_msg void OnFetchTag();
	afx_msg void OnTimer(UINT timer_id);
	afx_msg void OnNavigateBack();
	afx_msg void OnNavigateForward();

	DECLARE_MESSAGE_MAP()

	field_dialog* m_first_field_dialog;
	CPoint m_scroll_offset;
	BOOL m_scroll_to_focus;
	s_modified_block m_modified_block;
	CSize m_scroll_size;
	bool m_scroll_size_changed;
	navigation_focus_stack m_back_stack;
	navigation_focus_stack m_forward_stack;
};

#endif // __TAG_VIEW_H__
