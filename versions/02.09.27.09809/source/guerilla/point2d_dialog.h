#ifndef __POINT2D_DIALOG_H__
#define __POINT2D_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named.h"
#include "guerilla/resource.h"

/* ---------- types */

class point2d_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(point2d_dialog)

public:
	point2d_dialog();

	enum
	{
		IDD = IDD_POINT2D
	};

	virtual BOOL create(CWnd* parent, field_information* field_info);

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()

	FieldCEdit m_x_edit;
	FieldCEdit m_y_edit;
};

#endif // __POINT2D_DIALOG_H__
