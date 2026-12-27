#ifndef __FIELDCEDIT_H__
#define __FIELDCEDIT_H__
#pragma once

/* ---------- types */

class FieldCEdit : public CEdit
{
	DECLARE_DYNCREATE(FieldCEdit)

public:
	FieldCEdit();
	virtual ~FieldCEdit();

protected:
	afx_msg void OnSetFocus(CWnd* old_window);

	DECLARE_MESSAGE_MAP()
};

#endif // __FIELDCEDIT_H__
