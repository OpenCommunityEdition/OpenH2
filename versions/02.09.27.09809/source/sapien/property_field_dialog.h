#ifndef __PROPERTY_FIELD_DIALOG_H__
#define __PROPERTY_FIELD_DIALOG_H__
#pragma once

/* ---------- types */

class field_information;
class field_info_dialog_handler;
class property_view_interface;

/* CDialogImpl, with the number of the dialog as an argument of Create. */
template<class T, class TBase = CWindow>
class ATL_NO_VTABLE CDynamicIDDialogImpl : public CDialogImplBaseT<TBase>
{
public:
	HWND Create(int dialog_id, HWND hWndParent, LPARAM dwInitParam = NULL)
	{
		_AtlWinModule.AddCreateWndData(&m_thunk.cd, (CDialogImplBaseT<TBase> *)this);

		return ::CreateDialogParam(_AtlBaseModule.GetResourceInstance(), MAKEINTRESOURCE(dialog_id), hWndParent, T::StartDialogProc, dwInitParam);
	}

	BOOL DestroyWindow()
	{
		return ::DestroyWindow(m_hWnd);
	}
};

/* The edit control of a tag path or a string: it takes no slashes. */
class CTagStringEdit : public CWindowImpl<CTagStringEdit, CEdit>
{
public:
	virtual BOOL PreTranslateMessage(MSG *pMsg);

	BEGIN_MSG_MAP(CTagStringEdit)
		MESSAGE_HANDLER(WM_CHAR, OnChar)
	END_MSG_MAP()

	LRESULT OnChar(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		bHandled = wParam == '/';

		return 0;
	}
};

/* The dialog of one field in the property view. The type of the field decides which dialog it is, and who handles its messages. */
class CFieldDialog : public CDynamicIDDialogImpl<CFieldDialog>, public CMessageFilter
{
public:
	CFieldDialog();
	~CFieldDialog();

	virtual BOOL PreTranslateMessage(MSG *pMsg);
	virtual BOOL ProcessWindowMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT &lResult, DWORD dwMsgMapID = 0);

	HWND Create(field_information *field, HWND parent, property_view_interface *property_view);
	void Dispose();
	void reset_address(void *address);
	void reset_field_name();
	bool handle_activate();

	CTagStringEdit string_edit;
	short field_type;
	property_view_interface *view;
	field_information *field_info;
	field_info_dialog_handler *handler;
};

#endif // __PROPERTY_FIELD_DIALOG_H__
