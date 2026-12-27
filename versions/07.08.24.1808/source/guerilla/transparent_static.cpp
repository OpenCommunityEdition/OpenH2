/* ---------- headers */

#include "stdafx.h"
#include "guerilla/transparent_static.h"

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\transparent_static.cpp";

/* ---------- prototypes */

LRESULT CALLBACK transparent_static_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

/* ---------- globals */

BOOL transparent_static::m_bRegistered = transparent_static::Register();

/* ---------- code */

#define new match_debug_new(42)
IMPLEMENT_DYNCREATE(transparent_static, CStatic)
#undef new

transparent_static::transparent_static() :
	m_single_line(FALSE)
{
}

transparent_static::~transparent_static()
{
}

BEGIN_MESSAGE_MAP(transparent_static, CWnd)
	ON_WM_ERASEBKGND()
	ON_WM_PAINT()
	ON_WM_ENABLE()
END_MESSAGE_MAP()

BOOL transparent_static::Register()
{
	WNDCLASS wc;

	wc.style = CS_GLOBALCLASS | CS_VREDRAW | CS_HREDRAW;
	wc.lpfnWndProc = transparent_static_proc;
	wc.cbClsExtra = 0;
	wc.cbWndExtra = 0;
	wc.hInstance = NULL;
	wc.hIcon = NULL;
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);
	wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	wc.lpszMenuName = NULL;
	wc.lpszClassName = _T("transparent_static");
	if (!RegisterClass(&wc))
	{
		match_afx_assert(THIS_FILE, 35, FALSE);

		return FALSE;
	}

	return TRUE;
}

WNDPROC* transparent_static::GetSuperWndProcAddr()
{
	static WNDPROC super_window_proc;

	return &super_window_proc;
}

// not in the message map, so nothing calls it
void transparent_static::OnNcDestroy()
{
	CWnd::OnNcDestroy();
	match_afx_assert(THIS_FILE, 76, m_hWnd == NULL);
	delete this;
}

BOOL transparent_static::OnEraseBkgnd(CDC* dc)
{
	return TRUE;
}

void transparent_static::OnEnable(BOOL enable)
{
	Invalidate();
}

void transparent_static::OnPaint()
{
	CPaintDC dc(this);
	CRect bounds;
	CString text;
	UINT format;

	GetWindowText(text);
	m_font = GetFont();
	GetClientRect(bounds);
	dc.SetBkMode(TRANSPARENT);

	COLORREF old_color = dc.SetTextColor(GetSysColor((GetStyle() & WS_DISABLED) ? COLOR_GRAYTEXT : COLOR_WINDOWTEXT));
	CFont* old_font = dc.SelectObject(m_font);

	format = m_single_line ? DT_WORDBREAK | DT_VCENTER | DT_SINGLELINE : DT_WORDBREAK | DT_VCENTER;
	::DrawTextEx(dc.m_hDC, text.GetBuffer(), -1, bounds, format, NULL);
	text.ReleaseBuffer();
	dc.SelectObject(old_font);
	dc.SetTextColor(old_color);
}

void transparent_static::set_single_line(BOOL single_line)
{
	m_single_line = single_line;
}

int transparent_static::get_preferred_height()
{
	CPaintDC dc(this);
	CRect bounds;
	int height;
	CString text;
	UINT format;

	GetWindowText(text);
	m_font = GetFont();
	GetClientRect(bounds);
	dc.SetBkMode(TRANSPARENT);

	COLORREF old_color = dc.SetTextColor(GetSysColor(COLOR_WINDOWTEXT));
	CFont* old_font = dc.SelectObject(m_font);

	format = m_single_line ? DT_WORDBREAK | DT_VCENTER | DT_SINGLELINE | DT_CALCRECT : DT_WORDBREAK | DT_VCENTER | DT_CALCRECT;
	height = ::DrawTextEx(dc.m_hDC, text.GetBuffer(), -1, bounds, format, NULL);
	text.ReleaseBuffer();
	dc.SelectObject(old_font);
	dc.SetTextColor(old_color);
	return height;
}

LRESULT CALLBACK transparent_static_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	switch (message)
	{
	case WM_NCCREATE:
	{
		transparent_static* control = match_debug_new(160) transparent_static;
		match_afx_assert(THIS_FILE, 161, control);

		BOOL result = control->SubclassWindow(window);
		match_afx_assert(THIS_FILE, 165, result);

		return result;
		break;
	}
	default:
		return DefWindowProc(window, message, wparam, lparam);
	}
}
