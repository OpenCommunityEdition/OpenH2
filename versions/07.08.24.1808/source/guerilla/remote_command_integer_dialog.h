#ifndef __REMOTE_COMMAND_INTEGER_DIALOG_H__
#define __REMOTE_COMMAND_INTEGER_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/remote_command_field_dialog.h"
#include "guerilla/resource.h"

/* ---------- types */

struct s_hs_remote_long_bounds;

class c_remote_command_integer_dialog : public c_remote_command_field_dialog
{
	DECLARE_DYNCREATE(c_remote_command_integer_dialog)

public:
	enum
	{
		IDD = IDD_REMOTE_COMMAND_INTEGER
	};

	virtual bool create(tag_remote_command_view* view, c_hs_remote_command_field* field);
	virtual bool size_recursive(tag_remote_command_view* view, CPoint* position);

	afx_msg void OnHScroll(UINT code, UINT position, CScrollBar* scroll_bar);
	afx_msg void OnChangeText();

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	void value_changed(int control_id);

	DECLARE_MESSAGE_MAP()

	long m_value;
	CEdit m_edit;
	CSliderCtrl m_slider;
	s_hs_remote_long_bounds const* m_bounds;
};

#endif // __REMOTE_COMMAND_INTEGER_DIALOG_H__
