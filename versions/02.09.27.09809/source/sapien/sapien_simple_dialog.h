#ifndef __SAPIEN_SIMPLE_DIALOG_H__
#define __SAPIEN_SIMPLE_DIALOG_H__
#pragma once

/* ---------- headers */

#include "boost/function.hpp"

/* ---------- types */

/* ATL's CSimpleDialog, with the number of the dialog as an argument, and functions that fill in and read its controls. */
template <BOOL t_bCenter = TRUE>
class CSapienSimpleDialog : public CDialogImplBase
{
public:
	typedef boost::function<void, CWindow &> dialog_function;

	int DoModal(WORD dialog_id, dialog_function init_function, dialog_function ok_function, HWND parent = ::GetActiveWindow())
	{
		m_init_function = init_function;
		m_ok_function = ok_function;
		_AtlWinModule.AddCreateWndData(&m_thunk.cd, (CDialogImplBase *)this);

		int result = ::DialogBox(_AtlBaseModule.GetResourceInstance(), MAKEINTRESOURCE(dialog_id), parent, StartDialogProc);

		m_hWnd = NULL;

		return result;
	}

	typedef CSapienSimpleDialog<t_bCenter> thisClass;

	BEGIN_MSG_MAP(thisClass)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		COMMAND_RANGE_HANDLER(IDOK, IDNO, OnCloseCmd)
	END_MSG_MAP()

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		if (m_init_function)
		{
			m_init_function(*this);
		}

		if (t_bCenter)
		{
			CenterWindow(GetParent());
		}

		return TRUE;
	}

	LRESULT OnCloseCmd(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (wID == IDOK && m_ok_function)
		{
			m_ok_function(*this);
		}

		::EndDialog(m_hWnd, wID);

		return 0;
	}

private:
	dialog_function m_init_function;
	dialog_function m_ok_function;
};

#endif // __SAPIEN_SIMPLE_DIALOG_H__
