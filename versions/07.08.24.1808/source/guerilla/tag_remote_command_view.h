#ifndef __TAG_REMOTE_COMMAND_VIEW_H__
#define __TAG_REMOTE_COMMAND_VIEW_H__
#pragma once

/* ---------- headers */

#include "guerilla/resource.h"
#include "hs/remote/hs_remote_glue.h"
#include "memory/array.h"

/* ---------- types */

class c_remote_command_field_dialog;
class tag_document;

/* The remote commands for a tag, or those that a c_hs_remote_command_document has opened, with a dialog for each of their fields. */
class tag_remote_command_view : public CFormView
{
	DECLARE_DYNCREATE(tag_remote_command_view)

public:
	enum
	{
		IDD = IDD_TAG_VIEW
	};

	virtual void OnInitialUpdate();
	virtual BOOL OnCmdMsg(UINT id, int code, void* extra, AFX_CMDHANDLERINFO* handler_info);

	void on_change(c_remote_command_field_dialog* dialog);
	bool commands_active();

protected:
	tag_remote_command_view();
	virtual ~tag_remote_command_view();

	/* The real name is not known. */
	virtual BOOL create_field_dialogs(CSize* size, CPoint* position);

	/* The name is ours. */
	tag_document* get_tag_document();

	DECLARE_MESSAGE_MAP()

private:
	array_template<c_hs_remote_tag_commands*> m_boards;
	bool m_commands_active;
};

#endif // __TAG_REMOTE_COMMAND_VIEW_H__
