#ifndef __OPTIONS_VIEW_H__
#define __OPTIONS_VIEW_H__
#pragma once

/* ---------- constants */

#define OPTIONS_VIEW_H "e:\\h2v\\main\\source\\h2sapien\\options_view.h"

/* ---------- types */

/* An empty dialog that hands its messages to the message map of the tool whose options it shows. */
class COptionsDialog : public CDialogImpl<COptionsDialog>
{
public:
	COptionsDialog() :
		m_message_map(NULL)
	{
	}

	/* CDialogImpl::Create, with the number of the dialog as an argument, and the message map that gets the messages. */
	HWND Create(int dialog_id, CMessageMap *message_map, HWND parent, LPARAM init_parameter = NULL)
	{
		match_atlassert(OPTIONS_VIEW_H, 18, m_hWnd == 0);

		m_message_map = message_map;
		_Module.AddCreateWndData(&m_thunk.cd, (CDialogImplBaseT<CWindow> *)this);

		HWND hWnd = ::CreateDialogParam(_Module.GetResourceInstance(), MAKEINTRESOURCE(dialog_id), parent, StartDialogProc, init_parameter);

		match_atlassert(OPTIONS_VIEW_H, 24, m_hWnd == hWnd);

		return hWnd;
	}

	BOOL DestroyWindow()
	{
		match_atlassert(OPTIONS_VIEW_H, 30, ::IsWindow(m_hWnd));

		BOOL result = ::DestroyWindow(m_hWnd);

		m_message_map = NULL;

		return result;
	}

	BEGIN_MSG_MAP(COptionsDialog)
		if (m_message_map)
		{
			m_message_map->ProcessWindowMessage(hWnd, uMsg, wParam, lParam, lResult, 0);
		}
	match_end_msg_map(OPTIONS_VIEW_H, 12)

	CMessageMap *m_message_map;
};

class COptionsView : public CWindowImpl<COptionsView>, public CMessageFilter
{
public:
	COptionsView()
	{
	}

	~COptionsView();

	virtual BOOL PreTranslateMessage(MSG *pMsg)
	{
		return IsDialogMessage(pMsg);
	}

	void DoPaint(CDCHandle dc);
	void SetDialog(int dialog_id, CMessageMap *message_map);

	BEGIN_MSG_MAP(COptionsView)
		MESSAGE_HANDLER(WM_CREATE, OnCreate)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
	match_end_msg_map(OPTIONS_VIEW_H, 56)

	LRESULT OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		return 0;
	}

	LRESULT OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnEraseBackground(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);

private:
	COptionsDialog m_dialog;
};

#endif // __OPTIONS_VIEW_H__
