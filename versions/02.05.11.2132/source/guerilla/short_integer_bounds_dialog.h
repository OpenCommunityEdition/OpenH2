#ifndef __SHORT_INTEGER_BOUNDS_DIALOG_H__
#define __SHORT_INTEGER_BOUNDS_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named_with_units.h"

/* ---------- types */

class short_integer_bounds_dialog : public field_dialog_named_with_units
{
	DECLARE_DYNCREATE(short_integer_bounds_dialog)

public:
	short_integer_bounds_dialog();

	virtual int create(CWnd* parent, field_information* field_info);

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()

private:
	FieldCEdit m_lower;
	FieldCEdit m_upper;
};

#endif // __SHORT_INTEGER_BOUNDS_DIALOG_H__
