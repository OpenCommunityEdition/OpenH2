#ifndef __LONG_INTEGER_DIALOG_H__
#define __LONG_INTEGER_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named_with_units.h"
#include "guerilla/resource.h"

/* ---------- types */

class long_integer_dialog : public field_dialog_named_with_units
{
	DECLARE_DYNCREATE(long_integer_dialog)

public:
	long_integer_dialog();

	enum
	{
		IDD = IDD_LONG_INTEGER
	};

	virtual BOOL create(CWnd* parent, field_information* field_info);

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()

	FieldCEdit m_long_integer;
};

#endif // __LONG_INTEGER_DIALOG_H__
