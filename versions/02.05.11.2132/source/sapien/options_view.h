#ifndef __OPTIONS_VIEW_H__
#define __OPTIONS_VIEW_H__
#pragma once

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
	HWND Create(HWND parent, int dialog_id, CMessageMap *message_map)
	{
		m_message_map = message_map;
		_AtlWinModule.AddCreateWndData(&m_thunk.cd, (CDialogImplBaseT<CWindow> *)this);

		return ::CreateDialogParam(_AtlBaseModule.GetResourceInstance(), MAKEINTRESOURCE(dialog_id), parent, StartDialogProc, NULL);
	}

	virtual BOOL ProcessWindowMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT &lResult, DWORD dwMsgMapID = 0)
	{
		if (dwMsgMapID == 0 && m_message_map)
		{
			m_message_map->ProcessWindowMessage(hWnd, uMsg, wParam, lParam, lResult, 0);
		}

		return FALSE;
	}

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

	void SetDialog(int dialog_id, CMessageMap *message_map);

	BEGIN_MSG_MAP(COptionsView)
		MESSAGE_HANDLER(WM_CREATE, OnCreate)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
	END_MSG_MAP()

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
