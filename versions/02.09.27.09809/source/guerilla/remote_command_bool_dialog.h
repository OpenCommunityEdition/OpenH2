#ifndef __REMOTE_COMMAND_BOOL_DIALOG_H__
#define __REMOTE_COMMAND_BOOL_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/remote_command_field_dialog.h"

/* ---------- types */

class c_remote_command_bool_dialog : public c_remote_command_field_dialog
{
	DECLARE_DYNCREATE(c_remote_command_bool_dialog)

public:
	enum
	{
		IDD = IDD_REMOTE_COMMAND_BOOL
	};

	virtual bool create(tag_remote_command_view* view, c_hs_remote_command_field* field);
	virtual bool size_recursive(tag_remote_command_view* view, CPoint* position);

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()

private:
	bool m_value;
};

#endif // __REMOTE_COMMAND_BOOL_DIALOG_H__
