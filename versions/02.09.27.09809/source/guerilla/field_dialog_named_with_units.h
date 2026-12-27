#ifndef __FIELD_DIALOG_NAMED_WITH_UNITS_H__
#define __FIELD_DIALOG_NAMED_WITH_UNITS_H__
#pragma once

/* ---------- headers */

#include "guerilla/field_dialog_named.h"

/* ---------- types */

class field_dialog_named_with_units : public field_dialog_named
{
	DECLARE_DYNAMIC(field_dialog_named_with_units)

public:
	field_dialog_named_with_units();

protected:
	virtual int create(CWnd* parent, UINT template_id, field_information* field_info, short field_type);
	virtual void DoDataExchange(CDataExchange* data_exchange);

	CStatic m_units;
};

#endif // __FIELD_DIALOG_NAMED_WITH_UNITS_H__
