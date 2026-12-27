#ifndef __REAL_EULER_ANGLES3D_DIALOG_H__
#define __REAL_EULER_ANGLES3D_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named.h"
#include "guerilla/resource.h"

/* ---------- types */

class real_euler_angles3d_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(real_euler_angles3d_dialog)

public:
	real_euler_angles3d_dialog();

	virtual int create(CWnd* parent, field_information* field_info);

	enum
	{
		IDD = IDD_REAL_EULER_ANGLES3D
	};

	FieldCEdit m_yaw_edit;
	FieldCEdit m_pitch_edit;
	FieldCEdit m_roll_edit;

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()
};

#endif // __REAL_EULER_ANGLES3D_DIALOG_H__
