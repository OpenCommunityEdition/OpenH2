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
	ON_EN_CHANGE(IDC_REMOTE_COMMAND_INTEGER, on_change)
	ON_WM_HSCROLL()
END_MESSAGE_MAP()

/* ---------- code */

void c_remote_command_integer_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	c_remote_command_field_dialog::DoDataExchange(data_exchange);

	if (m_bounds)
	{
		int position = m_value;

		DDX_Slider(data_exchange, IDC_REMOTE_COMMAND_SLIDER, position);

		if (data_exchange->m_bSaveAndValidate)
		{
			long temp_value = position;
			bool active = m_view->commands_active();

			if (m_field->set_value(active, _hs_remote_type_long, &temp_value))
			{
				m_value = position;
			}
			else
			{
				BOOL save_and_validate = data_exchange->m_bSaveAndValidate;

				data_exchange->m_bSaveAndValidate = FALSE;
				position = m_value;
				DDX_Slider(data_exchange, IDC_REMOTE_COMMAND_SLIDER, position);
				data_exchange->m_bSaveAndValidate = save_and_validate;
			}
		}

		// the text only shows the slider's position
		BOOL save_and_validate = data_exchange->m_bSaveAndValidate;

		data_exchange->m_bSaveAndValidate = FALSE;
		DDX_Text(data_exchange, IDC_REMOTE_COMMAND_INTEGER, position);
		data_exchange->m_bSaveAndValidate = save_and_validate;
	}
	else
	{
		long new_value = m_value;

		TolerantDDX_Text(data_exchange, IDC_REMOTE_COMMAND_INTEGER, new_value);

		if (data_exchange->m_bSaveAndValidate)
		{
			long temp_value = new_value;
			bool active = m_view->commands_active();

			if (m_field->set_value(active, _hs_remote_type_long, &temp_value))
			{
				m_value = new_value;
			}
			else
			{
				BOOL save_and_validate = data_exchange->m_bSaveAndValidate;

				data_exchange->m_bSaveAndValidate = FALSE;
				TolerantDDX_Text(data_exchange, IDC_REMOTE_COMMAND_INTEGER, m_value);
				data_exchange->m_bSaveAndValidate = save_and_validate;
			}
		}
	}
}

bool c_remote_command_integer_dialog::create(tag_remote_command_view* view, c_hs_remote_command_field* field)
{
	m_value = 0;
	m_bounds = NULL;

	return c_remote_command_field_dialog::create(view, IDD, field);
}

bool c_remote_command_integer_dialog::size_recursive(tag_remote_command_view* view, CPoint* position)
{
	m_bounds = static_cast<s_hs_remote_long_bounds const*>(m_field->get_bounds(_hs_remote_type_long));

	if (m_bounds)
	{
		CSliderCtrl slider_ctrl;
		HWND slider_hwnd;

		GetDlgItem(IDC_REMOTE_COMMAND_SLIDER, &slider_hwnd);

		if (slider_ctrl.Attach(slider_hwnd))
		{
			slider_ctrl.SetRange(m_bounds->lower, m_bounds->upper, TRUE);
			slider_ctrl.Detach();
		}

		CEdit* edit = static_cast<CEdit*>(GetDlgItem(IDC_REMOTE_COMMAND_INTEGER));

		if (edit)
		{
			edit->SetReadOnly(TRUE);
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
		on_change();
	}
	else
	{
		CDialog::OnHScroll(code, position, scroll_bar);
	}
}
