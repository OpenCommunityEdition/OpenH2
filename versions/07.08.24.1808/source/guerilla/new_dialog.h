#ifndef __NEW_DIALOG_H__
#define __NEW_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/resource.h"

/* ---------- types */

class new_dialog : public CDialog
{
public:
	new_dialog(CWnd* parent = NULL);

	enum
	{
		IDD = IDD_NEW
	};

	long m_group_tag;

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);
	virtual BOOL OnInitDialog();

	DECLARE_MESSAGE_MAP()

	CComboBox m_group_combo_box;
};

#endif // __NEW_DIALOG_H__
