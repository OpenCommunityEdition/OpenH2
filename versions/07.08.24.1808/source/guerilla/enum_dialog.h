#ifndef __ENUM_DIALOG_H__
#define __ENUM_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCComboBox.h"
#include "guerilla/enum_items.h"
#include "guerilla/field_dialog_named.h"
#include "guerilla/resource.h"

/* ---------- types */

class enum_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(enum_dialog)

public:
	enum_dialog();

	virtual int create(CWnd* parent, field_information* field_info);

	enum
	{
		IDD = IDD_ENUM
	};

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	afx_msg void OnEnumSelectionOK();

	DECLARE_MESSAGE_MAP()

	FieldCComboBox m_enum;
	c_enum_items m_items;
};

#endif // __ENUM_DIALOG_H__
