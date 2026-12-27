#ifndef __ANGLE_BOUNDS_DIALOG_H__
#define __ANGLE_BOUNDS_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named_with_units.h"
#include "guerilla/resource.h"

/* ---------- types */

class angle_bounds_dialog : public field_dialog_named_with_units
{
	DECLARE_DYNCREATE(angle_bounds_dialog)

public:
	angle_bounds_dialog();

	enum
	{
		IDD = IDD_ANGLE_BOUNDS
	};

	virtual BOOL create(CWnd* parent, field_information* field_info);

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()

	FieldCEdit m_lower_bound;
	FieldCEdit m_upper_bound;
};

#endif // __ANGLE_BOUNDS_DIALOG_H__
