#ifndef __FIELDCBUTTON_H__
#define __FIELDCBUTTON_H__
#pragma once

/* ---------- types */

class FieldCButton : public CButton
{
	DECLARE_DYNCREATE(FieldCButton)

public:
	FieldCButton();
	virtual ~FieldCButton();

protected:
	afx_msg void OnSetFocus(CWnd* old_window);

	DECLARE_MESSAGE_MAP()
};

#endif // __FIELDCBUTTON_H__
