#ifndef __COLOR_DIALOG_H__
#define __COLOR_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named.h"

/* ---------- constants */

enum
{
	MAXIMUM_NUMBER_OF_COLOR_DIALOG_FIELDS = 4,
};

/* ---------- types */

union real_argb_color;

class color_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(color_dialog)

public:
	color_dialog();

	virtual BOOL create(CWnd* parent, field_information* field);

protected:
	virtual void SetModifiedFlag();
	virtual void DoDataExchange(CDataExchange* data_exchange);

	void convert(BOOL from_field, real_argb_color* color);

	afx_msg void OnColor();
	afx_msg void OnDrawItem(int control_id, LPDRAWITEMSTRUCT draw_item);

	DECLARE_MESSAGE_MAP()

	CStatic m_labels[MAXIMUM_NUMBER_OF_COLOR_DIALOG_FIELDS];
	FieldCEdit m_edits[MAXIMUM_NUMBER_OF_COLOR_DIALOG_FIELDS];
	CButton m_color_button;
	short style;
	bool m_is_real;
};

#endif // __COLOR_DIALOG_H__
