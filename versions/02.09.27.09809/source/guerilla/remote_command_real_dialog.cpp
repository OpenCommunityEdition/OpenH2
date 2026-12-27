/* ---------- headers */

#include "stdafx.h"
#include "guerilla/remote_command_real_dialog.h"
#include "guerilla/tag_remote_command_view.h"
#include "guerilla/tolerant_data_exchange.h"
#include "hs/hs_remote.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(c_remote_command_real_dialog, c_remote_command_field_dialog)

BEGIN_MESSAGE_MAP(c_remote_command_real_dialog, CDialog)
	ON_EN_CHANGE(IDC_REMOTE_COMMAND_VALUE, on_change)
	ON_WM_HSCROLL()
END_MESSAGE_MAP()

/* ---------- code */

void c_remote_command_real_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	c_remote_command_field_dialog::DoDataExchange(data_exchange);

	if (m_bounds)
	{
		int temp_value = (int)((m_value - m_bounds->lower) / (m_bounds->upper - m_bounds->lower) * m_bounds->step_count);

		DDX_Slider(data_exchange, IDC_REMOTE_COMMAND_SLIDER, temp_value);

		real temp_real_value = (real)temp_value / m_bounds->step_count * (m_bounds->upper - m_bounds->lower) + m_bounds->lower;

		if (data_exchange->m_bSaveAndValidate)
		{
			real new_value = temp_real_value;
			bool active = m_view->commands_active();

			if (m_field->set_value(active, _hs_remote_type_real, &new_value))
			{
				m_value = temp_real_value;
			}
			else
			{
				BOOL save_and_validate = data_exchange->m_bSaveAndValidate;

				data_exchange->m_bSaveAndValidate = FALSE;
				temp_value = (int)((m_value - m_bounds->lower) / (m_bounds->upper - m_bounds->lower) * m_bounds->step_count);
				temp_real_value = m_value;
				DDX_Slider(data_exchange, IDC_REMOTE_COMMAND_SLIDER, temp_value);
				data_exchange->m_bSaveAndValidate = save_and_validate;
			}
		}

		BOOL save_and_validate = data_exchange->m_bSaveAndValidate;

		data_exchange->m_bSaveAndValidate = FALSE;
		DDX_Text(data_exchange, IDC_REMOTE_COMMAND_VALUE, temp_real_value);
		data_exchange->m_bSaveAndValidate = save_and_validate;
	}
	else
	{
		real temp_value = m_value;

		TolerantDDX_Text(data_exchange, IDC_REMOTE_COMMAND_VALUE, temp_value);

		if (data_exchange->m_bSaveAndValidate)
		{
			real new_value = temp_value;
			bool active = m_view->commands_active();

			if (m_field->set_value(active, _hs_remote_type_real, &new_value))
			{
				m_value = temp_value;
			}
			else
			{
				BOOL save_and_validate = data_exchange->m_bSaveAndValidate;

				data_exchange->m_bSaveAndValidate = FALSE;
				TolerantDDX_Text(data_exchange, IDC_REMOTE_COMMAND_VALUE, m_value);
				data_exchange->m_bSaveAndValidate = save_and_validate;
			}
		}
	}
}

void c_remote_command_real_dialog::OnHScroll(UINT code, UINT position, CScrollBar* scroll_bar)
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

bool c_remote_command_real_dialog::create(tag_remote_command_view* view, c_hs_remote_command_field* field)
{
	m_value = 0.0f;
	m_bounds = NULL;

	return c_remote_command_field_dialog::create(view, IDD, field);
}

bool c_remote_command_real_dialog::size_recursive(tag_remote_command_view* view, CPoint* position)
{
	m_bounds = (s_hs_remote_real_bounds const*)m_field->get_data(_hs_remote_type_real);
	m_field->get_real(&m_value);

	if (m_bounds)
	{
		CSliderCtrl slider_ctrl;
		HWND slider_hwnd;

		GetDlgItem(IDC_REMOTE_COMMAND_SLIDER, &slider_hwnd);

		if (slider_ctrl.Attach(slider_hwnd))
		{
			slider_ctrl.SetRange(0, m_bounds->step_count, TRUE);

			if (m_bounds->page_size != NONE)
			{
				slider_ctrl.SetPageSize(m_bounds->page_size);
			}

			slider_ctrl.Detach();
		}

		CEdit* edit = (CEdit*)GetDlgItem(IDC_REMOTE_COMMAND_VALUE);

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
