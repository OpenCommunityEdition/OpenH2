/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/remote_command_integer_dialog.h"
#include "guerilla/tag_remote_command_view.h"
#include "guerilla/tolerant_data_exchange.h"
#include "hs/hs_remote.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(c_remote_command_integer_dialog, c_remote_command_field_dialog)

BEGIN_MESSAGE_MAP(c_remote_command_integer_dialog, CDialog)
	ON_EN_CHANGE(IDC_REMOTE_COMMAND_INTEGER, OnChangeText)
	ON_WM_HSCROLL()
END_MESSAGE_MAP()

/* ---------- code */

void c_remote_command_integer_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	c_remote_command_field_dialog::DoDataExchange(data_exchange);

	int temp_value = m_value;

	if (m_bounds)
	{
		DDX_Control(data_exchange, IDC_REMOTE_COMMAND_SLIDER, m_slider);
		DDX_Slider(data_exchange, IDC_REMOTE_COMMAND_SLIDER, temp_value);
	}

	TolerantDDX_Text(data_exchange, IDC_REMOTE_COMMAND_INTEGER, temp_value);
}

bool c_remote_command_integer_dialog::create(tag_remote_command_view* view, c_hs_remote_command_field* field)
{
	m_value = 0;
	m_bounds = NULL;

	return c_remote_command_field_dialog::create(view, IDD, field);
}

bool c_remote_command_integer_dialog::size_recursive(tag_remote_command_view* view, CPoint* position)
{
	m_bounds = static_cast<s_hs_remote_long_bounds const*>(m_field->get_data(_hs_remote_type_long));
	m_field->get_long(&m_value);

	if (m_bounds)
	{
		CSliderCtrl slider_ctrl;
		HWND slider_hwnd;

		GetDlgItem(IDC_REMOTE_COMMAND_SLIDER, &slider_hwnd);

		if (slider_ctrl.Attach(slider_hwnd))
		{
			slider_ctrl.SetRange(m_bounds->lower, m_bounds->upper, TRUE);

			if (m_bounds->page_size != NONE)
			{
				slider_ctrl.SetPageSize(m_bounds->page_size);
			}

			slider_ctrl.Detach();
		}

		UpdateData(FALSE);
	}
	else
	{
		remove_control(IDC_REMOTE_COMMAND_SLIDER);
	}

	return c_remote_command_field_dialog::size_recursive(view, position);
}

void c_remote_command_integer_dialog::OnHScroll(UINT code, UINT position, CScrollBar* scroll_bar)
{
	if (scroll_bar && scroll_bar->GetDlgCtrlID() == IDC_REMOTE_COMMAND_SLIDER)
	{
		m_value = m_slider.GetPos();
		SetDlgItemInt(IDC_REMOTE_COMMAND_INTEGER, m_value);

		long value = m_value;
		bool active = m_view->commands_active();

		m_field->set_value(active, _hs_remote_type_long, &value);
		on_change();
	}
	else
	{
		CDialog::OnHScroll(code, position, scroll_bar);
	}
}

void c_remote_command_integer_dialog::OnChangeText()
{
	m_value = GetDlgItemInt(IDC_REMOTE_COMMAND_INTEGER);

	if (m_bounds)
	{
		m_slider.SetPos(m_value);
	}

	long value = m_value;
	bool active = m_view->commands_active();

	m_field->set_value(active, _hs_remote_type_long, &value);
	on_change();
}
