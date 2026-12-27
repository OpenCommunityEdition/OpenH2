#ifndef __LONG_STRING_DIALOG_H__
#define __LONG_STRING_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named.h"
#include "guerilla/resource.h"

/* ---------- types */

class long_string_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(long_string_dialog)

public:
	long_string_dialog();

	enum
	{
		IDD = IDD_STRING
	};

	virtual int create(CWnd* parent, field_information* field_info);

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()

	CStatic m_static;
	FieldCEdit m_edit;
};

#endif // __LONG_STRING_DIALOG_H__
