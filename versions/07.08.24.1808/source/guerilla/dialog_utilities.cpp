/* ---------- headers */

#include "stdafx.h"
#include "guerilla/dialog_utilities.h"

/* ---------- code */

void c_dialog_control_list::enable(CWnd* dialog) const
{
	for (long i = 0; i < m_control_count; i++)
	{
		CWnd* control = dialog->GetDlgItem(m_control_ids[i]);

		if (control)
		{
			control->EnableWindow(TRUE);
		}
	}
}

void c_dialog_control_list::disable(CWnd* dialog) const
{
	for (long i = 0; i < m_control_count; i++)
	{
		CWnd* control = dialog->GetDlgItem(m_control_ids[i]);

		if (control)
		{
			control->EnableWindow(FALSE);
		}
	}
}

void c_dialog_control_list::show(CWnd* dialog) const
{
	for (long i = 0; i < m_control_count; i++)
	{
		CWnd* control = dialog->GetDlgItem(m_control_ids[i]);

		if (control)
		{
			control->ShowWindow(SW_SHOW);
		}
	}
}

void c_dialog_control_list::hide(CWnd* dialog) const
{
	for (long i = 0; i < m_control_count; i++)
	{
		CWnd* control = dialog->GetDlgItem(m_control_ids[i]);

		if (control)
		{
			control->ShowWindow(SW_HIDE);
		}
	}
}

void draw_combo_box_item(DRAWITEMSTRUCT* draw_item, const wchar_t* text)
{
	CDC dc;

	dc.Attach(draw_item->hDC);

	COLORREF old_text_color = dc.GetTextColor();
	COLORREF old_background_color = dc.GetBkColor();

	if (draw_item->itemState & ODS_SELECTED)
	{
		dc.SetTextColor(GetSysColor(COLOR_HIGHLIGHTTEXT));
		dc.SetBkColor(GetSysColor(COLOR_HIGHLIGHT));
	}
	else if (draw_item->itemState & ODS_DISABLED)
	{
		dc.SetTextColor(GetSysColor(COLOR_GRAYTEXT));
	}

	{
		CBrush brush(dc.GetBkColor());
		CPen pen(PS_SOLID, 1, dc.GetBkColor());
		CBrush* old_brush = dc.SelectObject(&brush);
		CPen* old_pen = dc.SelectObject(&pen);

		dc.Rectangle(&draw_item->rcItem);
		dc.SelectObject(old_brush);
		dc.SelectObject(old_pen);
	}

	dc.DrawText(text, -1, &draw_item->rcItem, DT_SINGLELINE);

	if (draw_item->itemState & ODS_FOCUS)
	{
		dc.DrawFocusRect(&draw_item->rcItem);
	}

	dc.SetTextColor(old_text_color);
	dc.SetBkColor(old_background_color);
	dc.Detach();
}
