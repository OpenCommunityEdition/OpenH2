#ifndef __EDITOR_TAG_COMMAND_DIALOG_H__
#define __EDITOR_TAG_COMMAND_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/field_dialog.h"
#include "guerilla/resource.h"

/* ---------- types */

/* A button that calls a function of the tag's definition. */
class c_editor_tag_command_dialog : public field_dialog
{
	DECLARE_DYNCREATE(c_editor_tag_command_dialog)

public:
	enum
	{
		IDD = IDD_EDITOR_TAG_COMMAND
	};

	virtual int create(CWnd* parent, field_information* new_field_info);

protected:
	afx_msg void OnExecute();

	DECLARE_MESSAGE_MAP()
};

#endif // __EDITOR_TAG_COMMAND_DIALOG_H__
