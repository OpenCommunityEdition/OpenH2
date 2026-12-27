#ifndef __PROPERTY_FIELD_DIALOG_H__
#define __PROPERTY_FIELD_DIALOG_H__
#pragma once

/* ---------- constants */

/* the lines of the checks in the two classes at the top are those of this file */
#define PROPERTY_VIEW_H "e:\\h2v\\main\\source\\h2sapien\\property_view.h"

/* ---------- types */

class field_information;
class field_info_dialog_handler;
class property_view_interface;

/* CDialogImpl, with the number of the dialog as an argument of Create. */
template<class T, class TBase = CWindow>
class ATL_NO_VTABLE CDynamicIDDialogImpl : public CDialogImplBaseT<TBase>
{
public:
	CDynamicIDDialogImpl() :
		m_bModal(false)
	{
	}

	HWND Create(int dialog_id, HWND hWndParent, LPARAM dwInitParam = NULL)
	{
		match_atlassert(PROPERTY_VIEW_H, 51, m_hWnd == 0);
		_Module.AddCreateWndData(&m_thunk.cd, (CDialogImplBaseT<TBase> *)this);
		m_bModal = false;
		HWND hWnd = ::CreateDialogParam(_Module.GetResourceInstance(), MAKEINTRESOURCE(dialog_id), hWndParent, T::StartDialogProc, dwInitParam);
		match_atlassert(PROPERTY_VIEW_H, 58, m_hWnd == hWnd);

		return hWnd;
	}

	BOOL DestroyWindow()
	{
		match_atlassert(PROPERTY_VIEW_H, 68, ::IsWindow(m_hWnd));
		match_atlassert(PROPERTY_VIEW_H, 69, !m_bModal);

		return ::DestroyWindow(m_hWnd);
	}

	bool m_bModal;
};

/* The edit control of a tag path or a string: it takes no slashes. */
class CTagStringEdit : public CWindowImpl<CTagStringEdit, CEdit>
{
public:
	virtual BOOL PreTranslateMessage(MSG *pMsg)
	{
		return FALSE;
	}

	BEGIN_MSG_MAP(CTagStringEdit)
		MESSAGE_HANDLER(WM_CHAR, OnChar)
	match_end_msg_map(PROPERTY_VIEW_H, 84)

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
