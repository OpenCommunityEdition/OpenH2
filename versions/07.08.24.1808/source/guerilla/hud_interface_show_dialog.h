#ifndef __HUD_INTERFACE_SHOW_DIALOG_H__
#define __HUD_INTERFACE_SHOW_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/field_dialog.h"

/* ---------- types */

class hud_interface_show_dialog : public field_dialog
{
	DECLARE_DYNCREATE(hud_interface_show_dialog)

public:
	virtual BOOL create(CWnd* parent, field_information* field);

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	afx_msg void OnShowHud();

	DECLARE_MESSAGE_MAP()
};

#endif // __HUD_INTERFACE_SHOW_DIALOG_H__
