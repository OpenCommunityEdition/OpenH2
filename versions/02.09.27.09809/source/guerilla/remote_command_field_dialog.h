#ifndef __REMOTE_COMMAND_FIELD_DIALOG_H__
#define __REMOTE_COMMAND_FIELD_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/resource.h"

/* ---------- types */

class c_hs_remote_command_field;
class tag_remote_command_view;

class c_remote_command_field_dialog : public CDialog
{
	DECLARE_DYNAMIC(c_remote_command_field_dialog)

public:
	virtual ~c_remote_command_field_dialog();

	virtual bool create(tag_remote_command_view* view, c_hs_remote_command_field* field) = 0;
	virtual bool size_recursive(tag_remote_command_view* view, CPoint* position);
	virtual void update(bool active, bool* changed);
	virtual void on_change();

	virtual BOOL OnInitDialog();
	virtual BOOL PreTranslateMessage(MSG* message);

protected:
	bool create(tag_remote_command_view* view, UINT template_id, c_hs_remote_command_field* field);
	void remove_control(int control_id);

	virtual void DoDataExchange(CDataExchange* data_exchange);

	virtual void PostNcDestroy()
	{
		delete this;
	}

	CWnd m_name;
	tag_remote_command_view* m_view;
	c_hs_remote_command_field* m_field;
};

#endif // __REMOTE_COMMAND_FIELD_DIALOG_H__
