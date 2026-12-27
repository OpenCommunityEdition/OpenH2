#ifndef __STRING_DIALOG_H__
#define __STRING_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named.h"
#include "guerilla/resource.h"

/* ---------- types */

class string_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(string_dialog)

public:
	string_dialog();

	virtual int create(CWnd* parent, field_information* field_info);

	enum
	{
		IDD = IDD_STRING
	};

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	virtual void OnRButtonDown(UINT flags, CPoint position);
	afx_msg HBRUSH OnCtlColor(CDC* dc, CWnd* window, UINT control_type);

	DECLARE_MESSAGE_MAP()

	CStatic m_units;
	FieldCEdit m_edit;
};

#endif // __STRING_DIALOG_H__
