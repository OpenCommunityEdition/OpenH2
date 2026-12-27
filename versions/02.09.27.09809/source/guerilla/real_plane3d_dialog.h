#ifndef __REAL_PLANE3D_DIALOG_H__
#define __REAL_PLANE3D_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named.h"
#include "guerilla/resource.h"

/* ---------- types */

class real_plane3d_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(real_plane3d_dialog)

public:
	real_plane3d_dialog();

	enum
	{
		IDD = IDD_REAL_PLANE3D
	};

	virtual int create(CWnd* parent, field_information* field_info);
	virtual void postprocess();

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()

	FieldCEdit m_i_edit;
	FieldCEdit m_j_edit;
	FieldCEdit m_k_edit;
	FieldCEdit m_d_edit;
};

#endif // __REAL_PLANE3D_DIALOG_H__
