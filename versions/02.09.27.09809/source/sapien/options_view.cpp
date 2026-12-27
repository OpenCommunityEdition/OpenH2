/* ---------- headers */

#include "stdafx.h"
#include "sapien/options_view.h"
#include "math/real_math.h"

/* ---------- code */

LRESULT COptionsView::OnEraseBackground(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	CDCHandle dc((HDC)wParam);
	CRect client_rect;

	GetClientRect(&client_rect);
	dc.FillRect(&client_rect, COLOR_ACTIVEBORDER);

	return 0;
}

COptionsView::~COptionsView()
{
}

void COptionsView::SetDialog(int dialog_id, CMessageMap *message_map)
{
	if (m_dialog.m_hWnd)
	{
		m_dialog.DestroyWindow();
		m_dialog.m_message_map = NULL;
	}

	if (dialog_id != NONE)
	{
		CRect dialog_rect;

		m_dialog.Create(m_hWnd, dialog_id, message_map);
		m_dialog.GetWindowRect(&dialog_rect);
		dialog_rect.right -= dialog_rect.left;
		dialog_rect.left = 0;
		dialog_rect.bottom -= dialog_rect.top;
		dialog_rect.top = 0;
		m_dialog.MoveWindow(&dialog_rect);
		m_dialog.ShowWindow(SW_SHOW);
	}
}

LRESULT COptionsView::OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	CMessageLoop *message_loop = _Module.GetMessageLoop();

	message_loop->RemoveMessageFilter(this);

	return 0;
}
