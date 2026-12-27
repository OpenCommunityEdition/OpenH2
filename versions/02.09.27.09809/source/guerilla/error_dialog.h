#ifndef __ERROR_DIALOG_H__
#define __ERROR_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/EasySize.h"

/* ---------- types */

/* shows a long text in a dialog that can be resized */
class error_dialog : public CDialog
{
public:
	error_dialog(int id, CRect const& window_rectangle = CRect(0, 0, 0, 0), CWnd* parent = NULL);

	/* where the window was when it was closed */
	CRect get_window_rectangle() const;

	char const* message;

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);
	virtual BOOL OnInitDialog();

	afx_msg void OnSize(UINT type, int width, int height);
	afx_msg void OnSizing(UINT side, RECT* rectangle);
	afx_msg void OnButton(UINT id);

	DECLARE_MESSAGE_MAP()

private:
	CRect m_window_rectangle;

	DECLARE_EASYSIZE
};

#endif // __ERROR_DIALOG_H__
