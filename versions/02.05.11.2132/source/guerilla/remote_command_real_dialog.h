#ifndef __REMOTE_COMMAND_REAL_DIALOG_H__
#define __REMOTE_COMMAND_REAL_DIALOG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "guerilla/remote_command_field_dialog.h"
#include "guerilla/resource.h"

/* ---------- types */

struct s_hs_remote_real_bounds;

class c_remote_command_real_dialog : public c_remote_command_field_dialog
{
	DECLARE_DYNCREATE(c_remote_command_real_dialog)

public:
	virtual bool create(tag_remote_command_view* view, c_hs_remote_command_field* field);
	virtual bool size_recursive(tag_remote_command_view* view, CPoint* position);

	afx_msg void OnHScroll(UINT code, UINT position, CScrollBar* scroll_bar);

	enum
	{
		IDD = IDD_REMOTE_COMMAND_REAL
	};

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()

	real m_value;
	s_hs_remote_real_bounds const* m_bounds;
};

#endif // __REMOTE_COMMAND_REAL_DIALOG_H__
