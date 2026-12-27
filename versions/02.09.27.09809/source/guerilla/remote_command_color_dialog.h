#ifndef __REMOTE_COMMAND_COLOR_DIALOG_H__
#define __REMOTE_COMMAND_COLOR_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/remote_command_field_dialog.h"
#include "math/color_math.h"

/* ---------- types */

class c_remote_command_color_dialog : public c_remote_command_field_dialog
{
	DECLARE_DYNCREATE(c_remote_command_color_dialog)

public:
	enum
	{
		IDD = IDD_REMOTE_COMMAND_COLOR
	};

	virtual bool create(tag_remote_command_view* view, c_hs_remote_command_field* field);

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	afx_msg void OnColorButton();
	afx_msg void OnChangeText();
	afx_msg void OnDrawItem(int control_id, LPDRAWITEMSTRUCT draw_item);

	DECLARE_MESSAGE_MAP()

private:
	void on_color_changed(bool save_and_validate);

	pixel32 m_color;
	CEdit m_red_edit;
	CEdit m_green_edit;
	CEdit m_blue_edit;
};

#endif // __REMOTE_COMMAND_COLOR_DIALOG_H__
