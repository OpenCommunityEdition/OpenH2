/* ---------- headers */

#include "stdafx.h"
#include "sapien/options_view.h"
#include "math/real_math.h"

/* ---------- code */

LRESULT COptionsView::OnEraseBackground(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	RECT rect;
	CDCHandle dc((HDC)wParam);

	GetClientRect(&rect);
	dc.FillRect(&rect, (HBRUSH)(COLOR_ACTIVEBORDER + 1));

	return 0;
}

/* nothing calls it: the name is a guess after WTL's scrolling windows */
void COptionsView::DoPaint(CDCHandle dc)
{
	RECT rect;

	GetClientRect(&rect);
	dc.FillRect(&rect, (HBRUSH)(COLOR_ACTIVEBORDER + 1));

	return;
}

COptionsView::~COptionsView()
{
	if (m_hWnd)
	{
		DestroyWindow();
	}

	m_hWnd = NULL;
}

void COptionsView::SetDialog(int dialog_id, CMessageMap *message_map)
{
	if (m_dialog.m_hWnd)
	{
		m_dialog.DestroyWindow();
	}

	if (dialog_id != NONE)
	{
		m_dialog.Create(dialog_id, message_map, *this);

		CRect rect;

		m_dialog.GetWindowRect(&rect);
		rect.MoveToXY(0, 0);
		m_dialog.MoveWindow(&rect);
		m_dialog.ShowWindow(SW_SHOW);
	}
}

LRESULT COptionsView::OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	CMessageLoop *message_loop = _Module.GetMessageLoop();

	if (message_loop)
	{
		message_loop->RemoveMessageFilter(this);
	}

	return 0;
}
