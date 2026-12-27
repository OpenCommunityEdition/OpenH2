#ifndef __ANGLE_DIALOG_H__
#define __ANGLE_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named_with_units.h"
#include "guerilla/resource.h"

/* ---------- types */

class angle_dialog : public field_dialog_named_with_units
{
	DECLARE_DYNCREATE(angle_dialog)

public:
	angle_dialog();

	virtual BOOL create(CWnd* parent, field_information* field);

	enum
	{
		IDD = IDD_ANGLE
	};

	FieldCEdit m_angle_edit;

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()
};

#endif // __ANGLE_DIALOG_H__
