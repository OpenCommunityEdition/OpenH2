/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/remote_command_color_dialog.h"
#include "guerilla/tag_remote_command_view.h"
#include "guerilla/tolerant_data_exchange.h"
#include "hs/hs_remote.h"

#include <afxdlgs.h>

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\remote_command_color_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(16)
IMPLEMENT_DYNCREATE(c_remote_command_color_dialog, c_remote_command_field_dialog)
#undef new

BEGIN_MESSAGE_MAP(c_remote_command_color_dialog, CDialog)
	ON_BN_CLICKED(IDC_COLOR_BUTTON, OnColorButton)
	ON_EN_CHANGE(IDC_COLOR_EDIT_0, OnChangeText)
	ON_EN_CHANGE(IDC_COLOR_EDIT_1, OnChangeText)
	ON_EN_CHANGE(IDC_COLOR_EDIT_2, OnChangeText)
	ON_WM_DRAWITEM()
END_MESSAGE_MAP()

/* ---------- code */

bool c_remote_command_color_dialog::create(tag_remote_command_view* view, c_hs_remote_command_field* field)
{
	m_color = 0;

	return c_remote_command_field_dialog::create(view, IDD, field);
}

void c_remote_command_color_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	real_rgb_color real_color;

	DDX_Control(data_exchange, IDC_COLOR_EDIT_0, m_red_edit);
	DDX_Control(data_exchange, IDC_COLOR_EDIT_1, m_green_edit);
	DDX_Control(data_exchange, IDC_COLOR_EDIT_2, m_blue_edit);
	pixel32_to_real_rgb_color(m_color, &real_color);
	TolerantDDX_Text(data_exchange, IDC_COLOR_EDIT_0, real_color.red);
	TolerantDDX_Text(data_exchange, IDC_COLOR_EDIT_1, real_color.green);
	TolerantDDX_Text(data_exchange, IDC_COLOR_EDIT_2, real_color.blue);
	m_color = real_rgb_color_to_pixel32(&real_color);
}

void c_remote_command_color_dialog::on_color_changed(bool save_and_validate)
{
	UpdateData(save_and_validate);

	CWnd* button = GetDlgItem(IDC_COLOR_BUTTON);

	if (button)
	{
		button->Invalidate(FALSE);
	}

	m_field->set_color(m_view->commands_active(), m_color);
	on_change();
}

void c_remote_command_color_dialog::OnDrawItem(int control_id, LPDRAWITEMSTRUCT draw_item)
{
	if (control_id == IDC_COLOR_BUTTON)
	{
		CDC* dc = CDC::FromHandle(draw_item->hDC);
		CRect bounds(draw_item->rcItem);
		COLORREF outer_top_left;
		COLORREF inner_top_left;
		COLORREF outer_bottom_right;
		COLORREF inner_bottom_right;

		if (draw_item->itemState & ODS_SELECTED)
		{
			outer_top_left = GetSysColor(COLOR_3DDKSHADOW);
			outer_bottom_right = GetSysColor(COLOR_3DHILIGHT);
			inner_top_left = GetSysColor(COLOR_3DSHADOW);
			inner_bottom_right = GetSysColor(COLOR_3DLIGHT);
		}
		else
		{
			outer_top_left = GetSysColor(COLOR_3DHILIGHT);
			outer_bottom_right = GetSysColor(COLOR_3DDKSHADOW);
			inner_top_left = GetSysColor(COLOR_3DLIGHT);
			inner_bottom_right = GetSysColor(COLOR_3DSHADOW);
		}

		dc->FillSolidRect(&bounds, GetSysColor(COLOR_3DFACE));
		dc->Draw3dRect(&bounds, outer_top_left, outer_bottom_right);
		bounds.DeflateRect(1, 1);
		dc->Draw3dRect(&bounds, inner_top_left, inner_bottom_right);
		bounds.DeflateRect(1, 1);
		dc->FillSolidRect(&bounds, RGB((m_color >> 16) & 0xFF, (m_color >> 8) & 0xFF, m_color & 0xFF));
	}
	else
	{
		CWnd::OnDrawItem(control_id, draw_item);
	}
}

void c_remote_command_color_dialog::OnColorButton()
{
	CColorDialog picker;

	picker.m_cc.Flags |= CC_RGBINIT | CC_FULLOPEN;
	picker.m_cc.rgbResult = RGB((m_color >> 16) & 0xFF, (m_color >> 8) & 0xFF, m_color & 0xFF);

	if (picker.DoModal() == IDOK)
	{
		m_color = 0xFF000000 | (GetRValue(picker.m_cc.rgbResult) << 16) | (GetGValue(picker.m_cc.rgbResult) << 8) | GetBValue(picker.m_cc.rgbResult);
		on_color_changed(false);
	}
}

void c_remote_command_color_dialog::OnChangeText()
{
	on_color_changed(true);
}
