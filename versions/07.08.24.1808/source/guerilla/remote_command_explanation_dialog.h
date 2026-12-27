#ifndef __REMOTE_COMMAND_EXPLANATION_DIALOG_H__
#define __REMOTE_COMMAND_EXPLANATION_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/block_indent.h"
#include "guerilla/remote_command_field_dialog.h"
#include "guerilla/transparent_static.h"

/* ---------- types */

class c_remote_command_explanation_dialog : public c_remote_command_field_dialog
{
	DECLARE_DYNCREATE(c_remote_command_explanation_dialog)

public:
	enum
	{
		IDD = IDD_REMOTE_COMMAND_EXPLANATION
	};

	virtual bool create(tag_remote_command_view* view, c_hs_remote_command_field* field);

protected:
	afx_msg void OnCopyText();
	afx_msg void OnAppendText();
	afx_msg void OnExecute();

	DECLARE_MESSAGE_MAP()

private:
	transparent_static m_title;
	transparent_static m_explanation;
	block_indent m_indent;
};

#endif // __REMOTE_COMMAND_EXPLANATION_DIALOG_H__
