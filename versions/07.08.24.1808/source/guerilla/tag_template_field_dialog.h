#ifndef __TAG_TEMPLATE_FIELD_DIALOG_H__
#define __TAG_TEMPLATE_FIELD_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/field_dialog.h"
#include "guerilla/resource.h"
#include "guerilla/block_indent.h"
#include "guerilla/tag_edit_grid.h"
#include "guerilla/transparent_static.h"

/* ---------- types */

/* A field that shows its tag through a template, in a grid of its own. */
class c_tag_template_field_dialog :
	public field_dialog,
	public tag_grid_frame_facade
{
	DECLARE_DYNCREATE(c_tag_template_field_dialog)

public:
	c_tag_template_field_dialog();

	enum
	{
		IDD = IDD_TAG_TEMPLATE_FIELD
	};

	virtual int create(CWnd* parent, field_information* new_field_info);
	virtual bool reset_field_info(field_information* new_field_info);

	virtual void initialize_everything();
	virtual void open_block(boost::shared_ptr<tag_block_path> path, bool new_window);
	virtual void refresh();
	virtual void set_document_name(const wchar_t* name);
	virtual bool on_x_button_down(long button);
	virtual void close();

protected:
	virtual int post_create_initialize(tag_view_interface* view);
	virtual int size_recursive(tag_view_interface* view, CPoint* position);
	virtual void set_modified(bool modified);

	virtual void DoDataExchange(CDataExchange* data_exchange);
	virtual BOOL OnInitDialog();
	virtual BOOL PreTranslateMessage(MSG* message);

	afx_msg void OnCollapse();

	DECLARE_MESSAGE_MAP()

private:
	transparent_static m_title;
	CStatic m_template_view;
	block_indent m_top_indent;
	block_indent m_left_indent;
	boost::shared_ptr<tag_edit_grid> m_tag_grid;
	edit_grid* m_grid;
	CSize m_expanded_size;
	CSize m_collapsed_size;
	long m_grid_height;
	bool m_expanded;
};

#endif // __TAG_TEMPLATE_FIELD_DIALOG_H__
