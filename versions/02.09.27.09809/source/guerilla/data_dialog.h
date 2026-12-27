#ifndef __DATA_DIALOG_H__
#define __DATA_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named.h"
#include "guerilla/resource.h"

/* ---------- types */

class data_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(data_dialog)

public:
	data_dialog();
	virtual ~data_dialog();

	virtual int create(CWnd* parent, field_information* field);

	enum
	{
		IDD = IDD_DATA
	};

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);
	virtual BOOL OnInitDialog();

	afx_msg void OnOpenAsText();

	DECLARE_MESSAGE_MAP()

	FieldCEdit m_size_edit;
	FieldCEdit m_text_edit;
	CButton m_open_button;
	bool m_is_text;
	char* m_text;
};

#endif // __DATA_DIALOG_H__
