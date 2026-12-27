#ifndef __GAME_VIEW_DIALOG_H__
#define __GAME_VIEW_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/block_indent.h"
#include "guerilla/embedded_game_view.h"
#include "guerilla/field_dialog.h"
#include "guerilla/resource.h"
#include "guerilla/transparent_static.h"

/* ---------- types */

/* A field with a view of the tag as the game shows it, above the fields that belong to the view. The names of the members are guesses. */
class c_game_view_dialog : public field_dialog
{
	DECLARE_DYNCREATE(c_game_view_dialog)

public:
	c_game_view_dialog();
	virtual ~c_game_view_dialog();

	enum
	{
		IDD = IDD_GAME_VIEW
	};

	virtual int create(CWnd* parent, field_information* new_field_info);
	virtual bool child_modified(field_information* child_field_info);

protected:
	virtual int post_create_initialize(tag_view_interface* view);
	virtual int size_recursive(tag_view_interface* view, CPoint* position);

	virtual void DoDataExchange(CDataExchange* data_exchange);
	virtual BOOL OnInitDialog();

	afx_msg void OnToggle();

	DECLARE_MESSAGE_MAP()

private:
	transparent_static m_name;
	CStatic m_fields_frame;
	block_indent m_top_indent;
	block_indent m_left_indent;
	field_information* m_first_field_info;
	field_dialog* m_first_field_dialog;
	c_game_view* m_view;
	s_game_view_definition* m_view_definition;
	c_embedded_game_view m_game_view;
	CSize m_expanded_size;
	CSize m_collapsed_size;
	bool m_expanded;
};

#endif // __GAME_VIEW_DIALOG_H__
