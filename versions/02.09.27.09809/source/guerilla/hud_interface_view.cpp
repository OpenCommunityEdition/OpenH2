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

/* ---------- message map */

IMPLEMENT_DYNCREATE(hud_interface_view, CView)

BEGIN_MESSAGE_MAP(hud_interface_view, CView)
	ON_WM_SETFOCUS()
END_MESSAGE_MAP()

/* ---------- code */

hud_interface_view::hud_interface_view()
{
}

hud_interface_view::~hud_interface_view()
{
}

void hud_interface_view::OnInitialUpdate()
{
	CRect client_rect;
	CRect window_rect;

	CView::OnInitialUpdate();
	m_bitmap_dc.CreateCompatibleDC(GetDC());
	GetParent()->GetClientRect(&client_rect);
	GetParent()->GetWindowRect(&window_rect);
	GetParent()->GetParent()->ScreenToClient(&window_rect);
	window_rect.right += HUD_INTERFACE_VIEW_WIDTH - client_rect.Width();
	window_rect.bottom += HUD_INTERFACE_VIEW_HEIGHT - client_rect.Height();
	GetParent()->MoveWindow(&window_rect, FALSE);
}

void hud_interface_view::OnSetFocus(CWnd* old_window)
{
	CView::OnSetFocus(old_window);
	Invalidate(FALSE);
}

void hud_interface_view::OnDraw(CDC* dc)
{
	hud_interface_view_doc* document = static_cast<hud_interface_view_doc*>(GetDocument());
	BITMAP bitmap;
	CPoint position;

	GdiFlush();
	dc->BitBlt(0, 0, HUD_INTERFACE_VIEW_WIDTH, HUD_INTERFACE_VIEW_HEIGHT, NULL, 0, 0, BLACKNESS);

	for (long interface_index = 0; interface_index < NUMBER_OF_HUD_INTERFACES; interface_index++)
	{
		for (long splat_index = 0; splat_index < document->splats[interface_index].GetSize(); splat_index++)
		{
			hud_interface_splat& splat = document->splats[interface_index][splat_index];

			if (splat.bitmap)
			{
				::SelectObject(m_bitmap_dc.m_hDC, splat.bitmap);
			}

			CBitmap::FromHandle(splat.bitmap)->GetBitmap(&bitmap);

			switch (document->absolute_placements[interface_index].corner)
			{
				case _hud_top_left:
					position = CPoint(splat.placement->offset.x, splat.placement->offset.y);
					break;
				case _hud_top_right:
					position = CPoint(HUD_INTERFACE_VIEW_WIDTH - splat.placement->offset.x - bitmap.bmWidth, splat.placement->offset.y);
					break;
				case _hud_bottom_left:
					position = CPoint(splat.placement->offset.x, HUD_INTERFACE_VIEW_HEIGHT - splat.placement->offset.y - bitmap.bmHeight);
					break;
				case _hud_bottom_right:
					position = CPoint(HUD_INTERFACE_VIEW_WIDTH - splat.placement->offset.x - bitmap.bmWidth, HUD_INTERFACE_VIEW_HEIGHT - splat.placement->offset.y - bitmap.bmHeight);
					break;
			}

			if (!splat.number)
			{
				::TransparentBlt(*dc, position.x, position.y, bitmap.bmWidth, bitmap.bmHeight, m_bitmap_dc, 0, 0, bitmap.bmWidth, bitmap.bmHeight, 0);
			}
			else
			{
				hud_number_definition* number_definition = document->number_definition;
				short number = HUD_INTERFACE_VIEW_TEST_NUMBER;

				if (!((byte)document->absolute_placements[interface_index].corner & 1))
				{
					position.x += (splat.number->digits - 1) * number_definition->screen_width;
				}

				for (short digit_index = 0; digit_index < splat.number->digits; digit_index++)
				{
					short digit = number % 10;
					short next_number = number / 10;

					if (!number && !TEST_FLAG(splat.number->number_flags, 0))
					{
						break;
					}

					::TransparentBlt(*dc, (short)position.x, (short)position.y, number_definition->character_width, bitmap.bmHeight, m_bitmap_dc, digit * number_definition->character_width, 0, number_definition->character_width, bitmap.bmHeight, 0);
					position.x -= number_definition->screen_width;
					number = next_number;
				}
			}
		}
	}
}
