/* ---------- headers */

#include "stdafx.h"
#include "guerilla/block_indent.h"

#undef THIS_FILE
#define THIS_FILE ".\\block_indent.cpp"

/* ---------- prototypes */

LRESULT CALLBACK block_indent_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

/* ---------- globals */

BOOL block_indent::m_bRegistered = block_indent::Register();

/* ---------- code */

BOOL block_indent::Register()
{
	WNDCLASS wc;

	wc.style = CS_GLOBALCLASS | CS_VREDRAW | CS_HREDRAW;
	wc.lpfnWndProc = block_indent_proc;
	wc.cbClsExtra = 0;
	wc.cbWndExtra = 0;
	wc.hInstance = NULL;
	wc.hIcon = NULL;
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);
	wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	wc.lpszMenuName = NULL;
	wc.lpszClassName = _T("block_indent");

	if (!RegisterClass(&wc))
	{
		match_afx_assert(THIS_FILE, 31, FALSE);

		return FALSE;
	}

	return TRUE;
}

/* ---------- message map */

IMPLEMENT_DYNCREATE(block_indent, CStatic)

block_indent::block_indent()
{
	m_draw_top_line = TRUE;
	m_fill_color = GetSysColor(COLOR_BTNSHADOW);
	m_top_left_color = GetSysColor(COLOR_3DDKSHADOW);
	m_bottom_right_color = GetSysColor(COLOR_3DLIGHT);
}

block_indent::~block_indent()
{
}

BEGIN_MESSAGE_MAP(block_indent, CWnd)
	ON_WM_ERASEBKGND()
	ON_WM_PAINT()
	ON_WM_ENABLE()
END_MESSAGE_MAP()

WNDPROC* block_indent::GetSuperWndProcAddr()
{
	static WNDPROC super_window_proc;

	return &super_window_proc;
}

// not in the message map, so nothing calls it
void block_indent::OnNcDestroy()
{
	CStatic::OnNcDestroy();
	match_afx_assert(THIS_FILE, 75, m_hWnd == NULL);
	delete this;
}

BOOL block_indent::OnEraseBkgnd(CDC* dc)
{
	return TRUE;
}

void block_indent::OnEnable(BOOL enable)
{
	Invalidate();
}

void block_indent::OnPaint()
{
	CPaintDC dc(this);
	CRect bounds;
	CRect bounds_inset;

	GetClientRect(&bounds);
	bounds_inset = bounds;

	if (m_draw_top_line)
	{
		bounds_inset.top++;
	}

	bounds_inset.bottom--;
	bounds_inset.left++;
	bounds_inset.right--;

	CBrush br_shade;

	br_shade.CreateSolidBrush(m_fill_color);
	dc.Draw3dRect(bounds, m_top_left_color, m_bottom_right_color);
	dc.FillRect(bounds_inset, &br_shade);
}

void block_indent::set_draw_top_line(BOOL draw_top_line)
{
	m_draw_top_line = draw_top_line;
}

void block_indent::set_colors(COLORREF fill_color, COLORREF top_left_color, COLORREF bottom_right_color)
{
	m_fill_color = fill_color;
	m_top_left_color = top_left_color;
	m_bottom_right_color = bottom_right_color;
}

LRESULT CALLBACK block_indent_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	switch (message)
	{
	case WM_NCCREATE:
		{
			block_indent* control = new block_indent;

			match_afx_assert(THIS_FILE, 142, control != NULL);

			BOOL subclassed = control->SubclassWindow(window);

			match_afx_assert(THIS_FILE, 146, subclassed);

			return subclassed;
		}
		break;
	default:
		return DefWindowProc(window, message, wparam, lparam);
	}
}
