#ifndef __OLD_STRING_ID_DIALOG_H__
#define __OLD_STRING_ID_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named.h"
#include "guerilla/resource.h"

/* ---------- types */

class old_string_id_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(old_string_id_dialog)

public:
	old_string_id_dialog();

	virtual int create(CWnd* parent, field_information* field_info);

	enum
	{
		IDD = IDD_STRING
	};

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()

	CStatic m_static;
	FieldCEdit m_edit;
};

#endif // __OLD_STRING_ID_DIALOG_H__
