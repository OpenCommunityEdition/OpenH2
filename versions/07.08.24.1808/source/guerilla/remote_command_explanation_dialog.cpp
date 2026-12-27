/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/remote_command_explanation_dialog.h"
#include "hs/hs_remote.h"

/* ---------- constants */

enum
{
	MAXIMUM_REMOTE_TEXT_LENGTH = 1024
};

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\remote_command_explanation_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(17)
IMPLEMENT_DYNCREATE(c_remote_command_explanation_dialog, c_remote_command_field_dialog)
#undef new

BEGIN_MESSAGE_MAP(c_remote_command_explanation_dialog, CDialog)
	ON_BN_CLICKED(IDC_REMOTE_COMMAND_COPY_TEXT, OnCopyText)
	ON_BN_CLICKED(IDC_REMOTE_COMMAND_APPEND_TEXT, OnAppendText)
	ON_BN_CLICKED(IDC_REMOTE_COMMAND_EXECUTE, OnExecute)
END_MESSAGE_MAP()

/* ---------- code */

bool c_remote_command_explanation_dialog::create(tag_remote_command_view* view, c_hs_remote_command_field* field)
{
	bool result = false;

	if (c_remote_command_field_dialog::create(view, IDD, field))
	{
		m_title.SubclassWindow(*GetDlgItem(IDC_EXPLANATION_TITLE));
		m_explanation.SubclassWindow(*GetDlgItem(IDC_EXPLANATION));
		m_indent.SubclassWindow(*GetDlgItem(IDC_BLOCK_INDENT));

		CWnd* copy_button = GetDlgItem(IDC_REMOTE_COMMAND_COPY_TEXT);
		CWnd* append_button = GetDlgItem(IDC_REMOTE_COMMAND_APPEND_TEXT);
		CWnd* execute_button = GetDlgItem(IDC_REMOTE_COMMAND_EXECUTE);
		bool has_title;
		bool has_explanation;
		const char* title = field->get_name();
		const char* explanation = field->get_explanation();

		has_title = title && *title;
		has_explanation = explanation && *explanation;

		m_title.SetWindowText(c_string_converter(title).get_wide());
		m_explanation.SetWindowText(c_string_converter(explanation).get_wide());

		{
			CRect dialog_bounds;
			CRect border_bounds;
			CRect title_bounds;
			CRect text_bounds;
			CRect copy_bounds;
			CRect append_bounds;
			CRect execute_bounds;
			CSize border_offset;
			CSize text_offset;
			CSize text_insets;
			short explanation_height;
			short title_height;
			short window_height;
			CFont title_font;
			LOGFONT lf;

			GetWindowRect(dialog_bounds);
			m_indent.GetWindowRect(border_bounds);
			m_title.GetWindowRect(title_bounds);
			m_explanation.GetWindowRect(text_bounds);
			copy_button->GetWindowRect(copy_bounds);
			ScreenToClient(copy_bounds);
			append_button->GetWindowRect(append_bounds);
			ScreenToClient(append_bounds);
			execute_button->GetWindowRect(execute_bounds);
			ScreenToClient(execute_bounds);

			text_offset = dialog_bounds.Size() - text_bounds.Size();
			text_insets = text_bounds.TopLeft() - dialog_bounds.TopLeft();

			if (!has_title)
			{
				text_insets.cy -= title_bounds.Size().cy;
				text_offset.cy -= title_bounds.Size().cy;
			}

			border_offset = dialog_bounds.Size() - border_bounds.Size();

			explanation_height = has_explanation ? m_explanation.get_preferred_height() : 0;
			title_height = has_title ? title_bounds.Size().cy : 0;
			window_height = has_explanation ? text_offset.cy + explanation_height : text_offset.cy;

			copy_button->SetWindowPos(NULL, copy_bounds.left, window_height - dialog_bounds.Height() + copy_bounds.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW);
			append_button->SetWindowPos(NULL, append_bounds.left, window_height - dialog_bounds.Height() + append_bounds.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW);
			execute_button->SetWindowPos(NULL, execute_bounds.left, window_height - dialog_bounds.Height() + execute_bounds.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW);
			SetWindowPos(NULL, 0, 0, dialog_bounds.Size().cx, window_height, SWP_NOMOVE | SWP_NOZORDER | SWP_SHOWWINDOW);
			GetWindowRect(dialog_bounds);

			m_explanation.SetWindowPos(NULL, text_insets.cx, text_insets.cy, text_bounds.Size().cx, explanation_height, SWP_NOZORDER | SWP_SHOWWINDOW);

			GetFont()->GetLogFont(&lf);
			lf.lfWeight = FW_BOLD;
			title_font.CreateFontIndirect(&lf);
			m_title.SetFont(&title_font);
			m_title.set_single_line(TRUE);
			m_title.SetWindowPos(NULL, 0, 0, title_bounds.Size().cx, title_height, SWP_NOMOVE | SWP_NOZORDER | SWP_SHOWWINDOW);

			m_indent.SetWindowPos(NULL, 0, 0, dialog_bounds.Size().cx - border_offset.cx, dialog_bounds.Size().cy - border_offset.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_SHOWWINDOW);
			m_indent.set_colors(GetSysColor(COLOR_3DLIGHT), GetSysColor(COLOR_3DDKSHADOW), GetSysColor(COLOR_3DHILIGHT));
		}

		result = true;
	}

	return result;
}

void c_remote_command_explanation_dialog::OnCopyText()
{
	CStringA command_text;

	m_field->get_string(command_text.GetBuffer(MAXIMUM_REMOTE_TEXT_LENGTH), MAXIMUM_REMOTE_TEXT_LENGTH);
	command_text.ReleaseBuffer();
	copy_text_to_clipboard(CString(command_text));
}

void c_remote_command_explanation_dialog::OnAppendText()
{
	CStringA command_text;

	m_field->get_string(command_text.GetBuffer(MAXIMUM_REMOTE_TEXT_LENGTH), MAXIMUM_REMOTE_TEXT_LENGTH);
	command_text.ReleaseBuffer();

	CString total_command_text = get_text_from_clipboard();

	total_command_text += "\r\n";
	total_command_text += command_text;
	copy_text_to_clipboard(total_command_text);
}

void c_remote_command_explanation_dialog::OnExecute()
{
	on_change();
}
