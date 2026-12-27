#ifndef __REAL_DIALOG_H__
#define __REAL_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named_with_units.h"
#include "guerilla/resource.h"

/* ---------- types */

class real_dialog : public field_dialog_named_with_units
{
	DECLARE_DYNCREATE(real_dialog)

public:
	real_dialog();

	virtual int create(CWnd* parent, field_information* field_info);

	enum
	{
		IDD = IDD_REAL
	};

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()

	FieldCEdit m_edit;
};

#endif // __REAL_DIALOG_H__
