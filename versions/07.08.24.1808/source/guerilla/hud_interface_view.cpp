/* ---------- headers */

#include "stdafx.h"
#include "guerilla/hud_interface_view.h"

/* ---------- constants */

enum
{
	HUD_INTERFACE_VIEW_WIDTH = 640,
	HUD_INTERFACE_VIEW_HEIGHT = 480,

	HUD_INTERFACE_VIEW_TEST_NUMBER = 981
};

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\hud_interface_view.cpp";

/* ---------- message map */

#define new match_debug_new(24)
IMPLEMENT_DYNCREATE(hud_interface_view, CView)
#undef new

hud_interface_view::hud_interface_view()
{
}

hud_interface_view::~hud_interface_view()
{
}

BEGIN_MESSAGE_MAP(hud_interface_view, CView)
	ON_WM_SETFOCUS()
END_MESSAGE_MAP()

/* ---------- code */

void hud_interface_view::AssertValid() const
{
	CView::AssertValid();
}

void hud_interface_view::Dump(CDumpContext& dump_context) const
{
	CView::Dump(dump_context);
}

void hud_interface_view::OnDraw(CDC* dc)
{
	hud_interface_view_doc* document = GetDocument();

	GdiFlush();
	dc->BitBlt(0, 0, HUD_INTERFACE_VIEW_WIDTH, HUD_INTERFACE_VIEW_HEIGHT, NULL, 0, 0, BLACKNESS);

	for (long interface_index = 0; interface_index < NUMBER_OF_HUD_INTERFACES; interface_index++)
	{
		for (long splat_index = 0; splat_index < document->splats[interface_index].GetSize(); splat_index++)
		{
			hud_interface_splat& splat = document->splats[interface_index][splat_index];

			BITMAP bm;

			m_bitmap_dc.SelectObject(splat.bitmap);

			CBitmap* bitmap = CBitmap::FromHandle(splat.bitmap);

			bitmap->GetBitmap(&bm);

			CPoint corner;

			switch (document->absolute_placements[interface_index].corner)
			{
				case _hud_top_left:
					corner = CPoint(splat.placement->offset.x, splat.placement->offset.y);
					break;
				case _hud_top_right:
					corner = CPoint(HUD_INTERFACE_VIEW_WIDTH - splat.placement->offset.x - bm.bmWidth, splat.placement->offset.y);
					break;
				case _hud_bottom_left:
					corner = CPoint(splat.placement->offset.x, HUD_INTERFACE_VIEW_HEIGHT - splat.placement->offset.y - bm.bmHeight);
					break;
				case _hud_bottom_right:
					corner = CPoint(HUD_INTERFACE_VIEW_WIDTH - splat.placement->offset.x - bm.bmWidth, HUD_INTERFACE_VIEW_HEIGHT - splat.placement->offset.y - bm.bmHeight);
					break;
			}

			if (!splat.number)
			{
				::TransparentBlt(dc->GetSafeHdc(), corner.x, corner.y, bm.bmWidth, bm.bmHeight, m_bitmap_dc.GetSafeHdc(), 0, 0, bm.bmWidth, bm.bmHeight, 0);
			}
			else
			{
				hud_number_definition* number_definition = document->number_definition;
				short number = HUD_INTERFACE_VIEW_TEST_NUMBER;

				if (!(document->absolute_placements[interface_index].corner & 1))
				{
					corner.x += (splat.number->digits - 1) * number_definition->screen_width;
				}

				for (short digit_index = 0; digit_index < splat.number->digits; digit_index++)
				{
					short digit = number % 10;

					if (number || TEST_FLAG(splat.number->number_flags, 0))
					{
						point2d point;

						point.x = (short)corner.x;
						point.y = (short)corner.y;
						::TransparentBlt(dc->GetSafeHdc(), point.x, point.y, number_definition->character_width, bm.bmHeight, m_bitmap_dc.GetSafeHdc(), digit * number_definition->character_width, 0, number_definition->character_width, bm.bmHeight, 0);
					}
					else
					{
						break;
					}

					corner.x -= number_definition->screen_width;
					number /= 10;
				}
			}
		}
	}
}

void hud_interface_view::OnInitialUpdate()
{
	CView::OnInitialUpdate();
	m_bitmap_dc.CreateCompatibleDC(GetDC());

	CRect client_rect;
	CRect win_rect;

	GetParent()->GetClientRect(&client_rect);
	GetParent()->GetWindowRect(&win_rect);
	GetParent()->GetParent()->ScreenToClient(&win_rect);
	win_rect.right = win_rect.left + (win_rect.Width() - client_rect.Width()) + HUD_INTERFACE_VIEW_WIDTH;
	win_rect.bottom = win_rect.top + (win_rect.Height() - client_rect.Height()) + HUD_INTERFACE_VIEW_HEIGHT;
	GetParent()->MoveWindow(&win_rect, FALSE);
}

void hud_interface_view::OnSetFocus(CWnd* old_window)
{
	CView::OnSetFocus(old_window);
	Invalidate(FALSE);
}
