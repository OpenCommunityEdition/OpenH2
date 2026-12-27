#ifndef __RECTANGLE2D_DIALOG_H__
#define __RECTANGLE2D_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named.h"
#include "guerilla/resource.h"

/* ---------- types */

class rectangle2d_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(rectangle2d_dialog)

public:
	rectangle2d_dialog();

	virtual BOOL create(CWnd* parent, field_information* field);

	enum
	{
		IDD = IDD_RECTANGLE2D
	};

	FieldCEdit m_y0_edit;
	FieldCEdit m_x0_edit;
	FieldCEdit m_y1_edit;
	FieldCEdit m_x1_edit;

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()
};

#endif // __RECTANGLE2D_DIALOG_H__
