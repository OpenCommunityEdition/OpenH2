#ifndef __REAL_PLANE2D_DIALOG_H__
#define __REAL_PLANE2D_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named.h"
#include "guerilla/resource.h"

/* ---------- types */

class real_plane2d_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(real_plane2d_dialog)

public:
	real_plane2d_dialog();

	virtual BOOL create(CWnd* parent, field_information* field);
	virtual void postprocess();

	enum
	{
		IDD = IDD_REAL_PLANE2D
	};

	FieldCEdit m_i_edit;
	FieldCEdit m_j_edit;
	FieldCEdit m_d_edit;

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()
};

#endif // __REAL_PLANE2D_DIALOG_H__
