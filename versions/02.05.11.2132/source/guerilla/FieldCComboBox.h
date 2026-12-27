#ifndef __FIELDCCOMBOBOX_H__
#define __FIELDCCOMBOBOX_H__
#pragma once

/* ---------- types */

class FieldCComboBox : public CComboBox
{
	DECLARE_DYNCREATE(FieldCComboBox)

public:
	FieldCComboBox();
	virtual ~FieldCComboBox();

protected:
	afx_msg void OnSetFocus(CWnd* old_window);

	DECLARE_MESSAGE_MAP()
};

#endif // __FIELDCCOMBOBOX_H__
