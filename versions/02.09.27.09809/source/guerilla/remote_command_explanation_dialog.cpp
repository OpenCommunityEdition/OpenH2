/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/remote_command_explanation_dialog.h"
#include "hs/hs_remote.h"

/* ---------- constants */

enum
{
	MAXIMUM_REMOTE_TEXT_LENGTH = 1024
};

/* ---------- message map */

IMPLEMENT_DYNCREATE(c_remote_command_explanation_dialog, c_remote_command_field_dialog)

BEGIN_MESSAGE_MAP(c_remote_command_explanation_dialog, CDialog)
	ON_BN_CLICKED(IDC_REMOTE_COMMAND_COPY_TEXT, OnCopyText)
	ON_BN_CLICKED(IDC_REMOTE_COMMAND_APPEND_TEXT, OnAppendText)
	ON_BN_CLICKED(IDC_REMOTE_COMMAND_EXECUTE, on_change)
END_MESSAGE_MAP()

/* ---------- code */

bool c_remote_command_explanation_dialog::create(tag_remote_command_view* view, c_hs_remote_command_field* field)
{
	if (c_remote_command_field_dialog::create(view, IDD, field))
	{
		m_title.SubclassWindow(GetDlgItem(IDC_EXPLANATION_TITLE)->GetSafeHwnd());
		m_explanation.SubclassWindow(GetDlgItem(IDC_EXPLANATION)->GetSafeHwnd());
		m_indent.SubclassWindow(GetDlgItem(IDC_BLOCK_INDENT)->GetSafeHwnd());

		CWnd* copy_button = GetDlgItem(IDC_REMOTE_COMMAND_COPY_TEXT);
		CWnd* append_button = GetDlgItem(IDC_REMOTE_COMMAND_APPEND_TEXT);
		CWnd* execute_button = GetDlgItem(IDC_REMOTE_COMMAND_EXECUTE);
		const char* title = field->get_name();
		const char* explanation = static_cast<const char*>(field->get_data(_hs_remote_type_explanation));
		bool has_title = title && *title;
		bool has_explanation = explanation && *explanation;

		m_title.SetWindowText(title);
		m_explanation.SetWindowText(explanation);

		CFont title_font;
		LOGFONT lf;
		CRect dialog_bounds;
		CRect border_bounds;
		CRect title_bounds;
		CRect text_bounds;
		CRect copy_bounds;
		CRect append_bounds;
		CRect execute_bounds;

		GetWindowRect(&dialog_bounds);
		m_indent.GetWindowRect(&border_bounds);
		m_title.GetWindowRect(&title_bounds);
		m_explanation.GetWindowRect(&text_bounds);
		copy_button->GetWindowRect(&copy_bounds);
		ScreenToClient(&copy_bounds);
		append_button->GetWindowRect(&append_bounds);
		ScreenToClient(&append_bounds);
		execute_button->GetWindowRect(&execute_bounds);
		ScreenToClient(&execute_bounds);

		CSize text_offset = CSize(dialog_bounds.Size() - text_bounds.Size());
		CPoint text_insets = text_bounds.TopLeft() - dialog_bounds.TopLeft();

		if (!has_title)
		{
			text_insets.y -= title_bounds.Size().cy;
			text_offset.cy -= title_bounds.Size().cy;
		}

		CSize border_offset = CSize(dialog_bounds.Size() - border_bounds.Size());
		short explanation_height = has_explanation ? m_explanation.get_preferred_height() : 0;
		short title_height = has_title ? title_bounds.Size().cy : 0;
		short window_height = has_explanation ? text_offset.cy + explanation_height : text_offset.cy;

		copy_button->SetWindowPos(NULL, copy_bounds.left, window_height - dialog_bounds.Height() + copy_bounds.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW);
		append_button->SetWindowPos(NULL, append_bounds.left, window_height - dialog_bounds.Height() + append_bounds.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW);
		execute_button->SetWindowPos(NULL, execute_bounds.left, window_height - dialog_bounds.Height() + execute_bounds.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW);
		SetWindowPos(NULL, 0, 0, dialog_bounds.Size().cx, window_height, SWP_NOMOVE | SWP_NOZORDER | SWP_SHOWWINDOW);
		GetWindowRect(&dialog_bounds);

		m_explanation.SetWindowPos(NULL, text_insets.x, text_insets.y, text_bounds.Size().cx, explanation_height, SWP_NOZORDER | SWP_SHOWWINDOW);

		GetFont()->GetLogFont(&lf);
		lf.lfWeight = FW_BOLD;
		title_font.CreateFontIndirect(&lf);
		m_title.SetFont(&title_font);
		m_title.set_single_line(TRUE);
		m_title.SetWindowPos(NULL, 0, 0, title_bounds.Size().cx, title_height, SWP_NOMOVE | SWP_NOZORDER | SWP_SHOWWINDOW);

		m_indent.SetWindowPos(NULL, 0, 0, dialog_bounds.Size().cx - border_offset.cx, dialog_bounds.Size().cy - border_offset.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_SHOWWINDOW);
		m_indent.set_colors(GetSysColor(COLOR_3DLIGHT), GetSysColor(COLOR_3DDKSHADOW), GetSysColor(COLOR_3DHILIGHT));

		return true;
	}

	return false;
}

void c_remote_command_explanation_dialog::OnCopyText()
{
	CString command_text;

	m_field->get_string(command_text.GetBuffer(MAXIMUM_REMOTE_TEXT_LENGTH), MAXIMUM_REMOTE_TEXT_LENGTH);
	command_text.ReleaseBuffer();
	copy_text_to_clipboard(command_text);
}

void c_remote_command_explanation_dialog::OnAppendText()
{
	CString command_text;

	m_field->get_string(command_text.GetBuffer(MAXIMUM_REMOTE_TEXT_LENGTH), MAXIMUM_REMOTE_TEXT_LENGTH);
	command_text.ReleaseBuffer();

	CString total_command_text = get_text_from_clipboard();

	total_command_text += "\r\n";
	total_command_text += command_text;
	copy_text_to_clipboard(total_command_text);
}
