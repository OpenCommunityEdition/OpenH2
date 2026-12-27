#ifndef __TAG_REMOTE_COMMAND_VIEW_H__
#define __TAG_REMOTE_COMMAND_VIEW_H__
#pragma once

/* ---------- types */

class c_hs_remote_commands;
class c_remote_command_field_dialog;

class tag_remote_command_view : public CFormView
{
public:
	void on_change(c_remote_command_field_dialog* dialog);
	bool commands_active();

protected:
	/* the name is a guess */
	BOOL create_field_dialogs(CSize* size, CPoint* position);

private:
	c_hs_remote_commands* m_commands;
	bool m_commands_active;
};

#endif // __TAG_REMOTE_COMMAND_VIEW_H__
