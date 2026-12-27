/* ---------- headers */

#include "stdafx.h"
#include "guerilla/transparent_static.h"

/* ---------- prototypes */

LRESULT CALLBACK transparent_static_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

/* ---------- globals */

BOOL transparent_static::m_bRegistered = transparent_static::Register();

/* ---------- code */

IMPLEMENT_DYNCREATE(transparent_static, CStatic)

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

LRESULT CALLBACK transparent_static_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	switch (message)
	{
	case WM_NCCREATE:
		return (new transparent_static)->SubclassWindow(window);
	default:
		return DefWindowProc(window, message, wparam, lparam);
	}
}

BOOL transparent_static::Register()
{
	WNDCLASS window_class;

	window_class.style = CS_GLOBALCLASS | CS_VREDRAW | CS_HREDRAW;
	window_class.lpfnWndProc = transparent_static_proc;
	window_class.cbClsExtra = 0;
	window_class.cbWndExtra = 0;
	window_class.hInstance = NULL;
	window_class.hIcon = NULL;
	window_class.hCursor = LoadCursor(NULL, IDC_ARROW);
	window_class.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	window_class.lpszMenuName = NULL;
	window_class.lpszClassName = "transparent_static";
	return RegisterClass(&window_class) != 0;
}

WNDPROC* transparent_static::GetSuperWndProcAddr()
{
	static WNDPROC super_window_proc;

	return &super_window_proc;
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
	CString text;
	CRect bounds;

	GetWindowText(text);
	m_font = GetFont();
	GetClientRect(&bounds);
	dc.SetBkMode(TRANSPARENT);

	COLORREF old_color = dc.SetTextColor(GetSysColor((GetStyle() & WS_DISABLED) ? COLOR_GRAYTEXT : COLOR_WINDOWTEXT));
	CFont* old_font = dc.SelectObject(m_font);

	dc.DrawTextEx((LPTSTR)(LPCTSTR)text, -1, &bounds, m_single_line ? DT_WORDBREAK | DT_VCENTER | DT_SINGLELINE : DT_WORDBREAK | DT_VCENTER, NULL);
	dc.SelectObject(old_font);
	dc.SetTextColor(old_color);
}

void transparent_static::set_single_line(BOOL single_line)
{
	m_single_line = single_line;
}

short transparent_static::get_preferred_height()
{
	CPaintDC dc(this);
	CString text;
	CRect bounds;

	GetWindowText(text);
	m_font = GetFont();
	GetClientRect(&bounds);
	dc.SetBkMode(TRANSPARENT);

	COLORREF old_color = dc.SetTextColor(GetSysColor(COLOR_WINDOWTEXT));
	CFont* old_font = dc.SelectObject(m_font);
	short height = dc.DrawTextEx((LPTSTR)(LPCTSTR)text, -1, &bounds, m_single_line ? DT_WORDBREAK | DT_VCENTER | DT_SINGLELINE | DT_CALCRECT : DT_WORDBREAK | DT_VCENTER | DT_CALCRECT, NULL);

	dc.SelectObject(old_font);
	dc.SetTextColor(old_color);
	return height;
}
