#ifndef __REMOTE_COMMAND_STRING_DIALOG_H__
#define __REMOTE_COMMAND_STRING_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/remote_command_field_dialog.h"
#include "guerilla/resource.h"

/* ---------- types */

class c_remote_command_string_dialog : public c_remote_command_field_dialog
{
	DECLARE_DYNCREATE(c_remote_command_string_dialog)

public:
	virtual bool create(tag_remote_command_view* view, c_hs_remote_command_field* field);

	enum
	{
		IDD = IDD_REMOTE_COMMAND_STRING
	};

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()

	CStringA m_value;
};

#endif // __REMOTE_COMMAND_STRING_DIALOG_H__
