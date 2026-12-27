#ifndef __SHORT_INTEGER_DIALOG_H__
#define __SHORT_INTEGER_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named_with_units.h"
#include "guerilla/resource.h"

/* ---------- types */

class short_integer_dialog : public field_dialog_named_with_units
{
	DECLARE_DYNCREATE(short_integer_dialog)

public:
	short_integer_dialog();

	virtual int create(CWnd* parent, field_information* field_info);

	enum
	{
		IDD = IDD_SHORT_INTEGER
	};

	FieldCEdit m_value_edit;

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()
};

#endif // __SHORT_INTEGER_DIALOG_H__
