#ifndef __STRING_ID_DIALOG_H__
#define __STRING_ID_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named.h"
#include "guerilla/resource.h"

/* ---------- types */

class string_id_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(string_id_dialog)

public:
	string_id_dialog();

	virtual int create(CWnd* parent, field_information* field_info);

	enum
	{
		IDD = IDD_STRING
	};

	CStatic m_string_static;
	FieldCEdit m_string_edit;

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()
};

#endif // __STRING_ID_DIALOG_H__
