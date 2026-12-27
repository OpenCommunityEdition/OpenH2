#ifndef __MULTI_TAG_FRAME_H__
#define __MULTI_TAG_FRAME_H__
#pragma once

/* ---------- headers */

#include "guerilla/base_guerilla_child_frame.h"
#include "guerilla/tag_edit_grid.h"

#include <boost/shared_ptr.hpp>
#include <stack>

/* ---------- types */

// contains the grid that is shown, and passes everything on to it
class CIHATEMFCGridView : public CView
{
	DECLARE_DYNCREATE(CIHATEMFCGridView)

public:
	CIHATEMFCGridView() :
		active_grid(NULL)
	{
	}

	virtual BOOL Create(LPCTSTR class_name, LPCTSTR window_name, DWORD style, const RECT& rect, CWnd* parent, UINT id, CCreateContext* context)
	{
		frame = dynamic_cast<tag_grid_frame_facade*>(parent);

		return CView::Create(class_name, window_name, style | WS_CLIPCHILDREN, rect, parent, id, context);
	}

	virtual void OnInitialUpdate()
	{
		frame->initialize_everything();
	}

	virtual BOOL OnCmdMsg(UINT id, int code, void* extra, AFX_CMDHANDLERINFO* handler_info)
	{
		return (active_grid && active_grid->on_command_message(id, code, extra, handler_info)) || CView::OnCmdMsg(id, code, extra, handler_info);
	}

	virtual void OnDraw(CDC* dc);

	virtual void set_active_grid(edit_grid* grid)
	{
		if (active_grid)
		{
			active_grid->show_window(SW_HIDE);
		}

		active_grid = grid;

		if (active_grid)
		{
			CRect client_rect;

			GetClientRect(client_rect);
			active_grid->show_window(SW_SHOW);
			active_grid->set_size(client_rect.Width(), client_rect.Height());
		}
	}

	afx_msg void OnSetFocus(CWnd* old_window)
	{
		if (active_grid)
		{
			active_grid->set_focus();
		}
	}

	afx_msg void OnSize(UINT type, int width, int height)
	{
		if (active_grid)
		{
			active_grid->set_size(width, height);
		}
	}

	afx_msg int OnCreate(LPCREATESTRUCT create_struct)
	{
		int result = CView::OnCreate(create_struct);

		return result;
	}

	DECLARE_MESSAGE_MAP()

private:
	tag_grid_frame_facade* frame;
	edit_grid* active_grid;
};

class multi_tag_frame : public base_guerilla_child_frame, public tag_grid_frame_facade
{
	DECLARE_DYNCREATE(multi_tag_frame)

public:
	multi_tag_frame();
	virtual ~multi_tag_frame();

	void open_tag(const wchar_t* name);
	void save_modified_tags();
	bool try_to_close();

	virtual void save_preferences(structured_resource_node& node);
	virtual void load_preferences(const structured_resource_node& node);

	virtual void initialize_everything();
	virtual void open_block(boost::shared_ptr<tag_block_path> path, bool new_window);
	virtual void refresh();
	virtual void set_document_name(const wchar_t* name);
	virtual bool on_x_button_down(long button);
	virtual void close();

	virtual BOOL OnCreateClient(LPCREATESTRUCT create_struct, CCreateContext* context);

protected:
	afx_msg BOOL OnEraseBkgnd(CDC* dc);
	afx_msg void OnEditPaste();
	afx_msg void OnEditCopy();
	DECLARE_MESSAGE_MAP()

private:
	boost::shared_ptr<tag_edit_grid> tag_grid;
	edit_grid* active_grid;
	std::stack<boost::shared_ptr<edit_grid> > block_grids;
};

#endif // __MULTI_TAG_FRAME_H__
