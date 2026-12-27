#ifndef __REAL_FRACTION_BOUNDS_DIALOG_H__
#define __REAL_FRACTION_BOUNDS_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named_with_units.h"
#include "guerilla/resource.h"

/* ---------- types */

class real_fraction_bounds_dialog : public field_dialog_named_with_units
{
	DECLARE_DYNCREATE(real_fraction_bounds_dialog)

public:
	real_fraction_bounds_dialog();

	virtual BOOL create(CWnd* parent, field_information* field_info);

	enum
	{
		IDD = IDD_REAL_FRACTION_BOUNDS
	};

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()

	FieldCEdit m_lower_bound;
	FieldCEdit m_upper_bound;
};

#endif // __REAL_FRACTION_BOUNDS_DIALOG_H__
