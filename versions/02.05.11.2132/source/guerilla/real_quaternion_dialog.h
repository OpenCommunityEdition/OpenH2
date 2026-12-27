#ifndef __REAL_QUATERNION_DIALOG_H__
#define __REAL_QUATERNION_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named.h"
#include "guerilla/resource.h"

/* ---------- types */

class real_quaternion_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(real_quaternion_dialog)

public:
	real_quaternion_dialog();

	virtual int create(CWnd* parent, field_information* field_info);

	enum
	{
		IDD = IDD_REAL_QUATERNION
	};

	FieldCEdit m_i_edit;
	FieldCEdit m_j_edit;
	FieldCEdit m_k_edit;
	FieldCEdit m_w_edit;

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()
};

#endif // __REAL_QUATERNION_DIALOG_H__
