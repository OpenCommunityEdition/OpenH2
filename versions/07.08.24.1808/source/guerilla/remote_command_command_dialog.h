#ifndef __REMOTE_COMMAND_COMMAND_DIALOG_H__
#define __REMOTE_COMMAND_COMMAND_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/remote_command_field_dialog.h"
#include "guerilla/resource.h"

/* ---------- types */

class c_remote_command_command_dialog : public c_remote_command_field_dialog
{
	DECLARE_DYNCREATE(c_remote_command_command_dialog)

public:
	virtual bool create(tag_remote_command_view* view, c_hs_remote_command_field* field);
	virtual bool size_recursive(tag_remote_command_view* view, CPoint* position);

	enum
	{
		IDD = IDD_REMOTE_COMMAND_COMMAND
	};

protected:
	DECLARE_MESSAGE_MAP()
};

#endif // __REMOTE_COMMAND_COMMAND_DIALOG_H__
