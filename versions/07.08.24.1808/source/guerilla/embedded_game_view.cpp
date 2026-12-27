/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/embedded_game_view.h"
#include "editor/editor_render_stubs.h"
#include "math/integer_math.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "tool/tags_interface.h"

/* ---------- constants */

enum
{
	k_game_view_width = 640,
	k_game_view_height = 480
};

/* ---------- prototypes */

/* in rasterizer_dx9_main.cpp */
bool rasterizer_is_initialized(void);

/* ---------- globals */

static c_embedded_game_view* g_embedded_game_view = NULL;

/* ---------- message map */

IMPLEMENT_DYNAMIC(c_embedded_game_view, CWnd)

/* ---------- code */

c_embedded_game_view::c_embedded_game_view() :
	m_view(NULL)
{
	g_embedded_game_view = this;
}

c_embedded_game_view::~c_embedded_game_view()
{
	if (g_embedded_game_view == this)
	{
		g_embedded_game_view = NULL;
	}
}

void c_embedded_game_view::set_view(long tag_index, c_game_view* view)
{
	m_tag_index = tag_index;
	m_view = view;
}

BEGIN_MESSAGE_MAP(c_embedded_game_view, CWnd)
	ON_WM_PAINT()
	ON_WM_ACTIVATE()
	ON_WM_LBUTTONDBLCLK()
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONUP()
	ON_WM_MBUTTONDBLCLK()
	ON_WM_MBUTTONDOWN()
	ON_WM_MBUTTONUP()
	ON_WM_MOUSEMOVE()
	ON_WM_RBUTTONDBLCLK()
	ON_WM_RBUTTONDOWN()
	ON_WM_RBUTTONUP()
END_MESSAGE_MAP()

void c_embedded_game_view::render()
{
	if (m_view)
	{
		m_view->render();
	}
}

void c_embedded_game_view::set_cursor(long cursor)
{
	switch (cursor)
	{
	case 0:
		::SetCursor(::LoadCursor(NULL, IDC_ARROW));
		break;
	case 1:
		::SetCursor(::LoadCursor(NULL, IDC_SIZEALL));
		break;
	case 2:
		::SetCursor(::LoadCursor(NULL, IDC_SIZENS));
		break;
	case 3:
		::SetCursor(::LoadCursor(NULL, IDC_SIZEWE));
		break;
	case 4:
		::SetCursor(::LoadCursor(NULL, IDC_SIZENESW));
		break;
	case 5:
		::SetCursor(::LoadCursor(NULL, IDC_SIZENWSE));
		break;
	}
}

void c_embedded_game_view::invalidate_rect(rectangle2d const* bounds)
{
	InvalidateRect(CRect(bounds->x0, bounds->y0, bounds->x1, bounds->y1), FALSE);
}

void c_embedded_game_view::set_tag_modified()
{
	tags_interface::tag_set_modified(m_tag_index, true);
}

void c_embedded_game_view::OnPaint()
{
	CPaintDC dc(this);

	if (!rasterizer_is_initialized())
	{
		dc.Rectangle(CRect(0, 0, k_game_view_width, k_game_view_height));
		dc.TextOut(40, 40, GetParentFrame() == GetFocus()->GetParentFrame() ? L"active" : L"not active");

		if (m_view)
		{
			m_view->draw(dc);
		}
	}
	else
	{
		CRect rc;

		window_globals.hWndPresentTarget = *this;
		shell_application_pause(dc.GetClipBox(rc) != SIMPLEREGION);
	}
}

void c_embedded_game_view::OnActivate(UINT state, CWnd* other_window, BOOL minimized)
{
	switch (state)
	{
	case WA_ACTIVE:
	case WA_CLICKACTIVE:
		window_globals.hWndPresentTarget = *this;
		shell_application_pause(false);
		break;
	case WA_INACTIVE:
		window_globals.hWndPresentTarget = NULL;
		shell_application_pause(true);
		break;
	}
}

static void handle_mouse_message(c_game_view* view, void (c_game_view::*handler)(point2d const*), CPoint point)
{
	if (view)
	{
		point2d pt;

		pt.x = point.x;
		pt.y = point.y;
		(view->*handler)(&pt);
	}
}

void c_embedded_game_view::OnLButtonDblClk(UINT flags, CPoint point)
{
	handle_mouse_message(m_view, &c_game_view::on_left_button_double_click, point);
}

void c_embedded_game_view::OnLButtonDown(UINT flags, CPoint point)
{
	handle_mouse_message(m_view, &c_game_view::on_left_button_down, point);
}

void c_embedded_game_view::OnLButtonUp(UINT flags, CPoint point)
{
	handle_mouse_message(m_view, &c_game_view::on_left_button_up, point);
}

void c_embedded_game_view::OnMouseMove(UINT flags, CPoint point)
{
	handle_mouse_message(m_view, &c_game_view::on_mouse_move, point);
}

void c_embedded_game_view::OnRButtonDblClk(UINT flags, CPoint point)
{
	handle_mouse_message(m_view, &c_game_view::on_right_button_double_click, point);
}

void c_embedded_game_view::OnRButtonDown(UINT flags, CPoint point)
{
	handle_mouse_message(m_view, &c_game_view::on_right_button_down, point);
}

void c_embedded_game_view::OnRButtonUp(UINT flags, CPoint point)
{
	handle_mouse_message(m_view, &c_game_view::on_right_button_up, point);
}

void editor_render_debug(void)
{
	if (g_embedded_game_view)
	{
		g_embedded_game_view->render();
	}
}

void editor_render_scene(long render_mode)
{
}

void editor_render_ui(e_window_index window, rectangle2d const* bounds)
{
}
