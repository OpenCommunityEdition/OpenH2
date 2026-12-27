#ifndef __XBOX_CONNECT_DIALOG_H__
#define __XBOX_CONNECT_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/resource.h"

/* ---------- types */

class c_xbox_connect_dialog : public CDialog
{
	DECLARE_DYNAMIC(c_xbox_connect_dialog)

public:
	c_xbox_connect_dialog(CWnd* parent = NULL);
	virtual ~c_xbox_connect_dialog();

	enum
	{
		IDD = IDD_XBOX_CONNECT
	};

	CString m_xbox_name;

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);
	virtual void OnOK();

	DECLARE_MESSAGE_MAP()
};

#endif // __XBOX_CONNECT_DIALOG_H__
