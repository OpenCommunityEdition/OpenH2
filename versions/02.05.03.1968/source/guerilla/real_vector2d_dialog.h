#ifndef __REAL_VECTOR2D_DIALOG_H__
#define __REAL_VECTOR2D_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named_with_units.h"
#include "guerilla/resource.h"

/* ---------- types */

class real_vector2d_dialog : public field_dialog_named_with_units
{
	DECLARE_DYNCREATE(real_vector2d_dialog)

public:
	real_vector2d_dialog();

	virtual BOOL create(CWnd* parent, field_information* new_field_info);

	enum
	{
		IDD = IDD_REAL_VECTOR2D
	};

	FieldCEdit m_i_edit;
	FieldCEdit m_j_edit;

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()
};

#endif // __REAL_VECTOR2D_DIALOG_H__
