/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "guerilla/explanation_dialog.h"
#include "guerilla/tag_information.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\explanation_dialog.cpp";

/* ---------- constants */

enum
{
	MAXIMUM_EXPLANATION_TITLE_LENGTH = 64
};

/* ---------- message map */

#define new match_debug_new(17)
IMPLEMENT_DYNCREATE(explanation_dialog, field_dialog)
#undef new

explanation_dialog::explanation_dialog()
{
}

BEGIN_MESSAGE_MAP(explanation_dialog, field_dialog)
END_MESSAGE_MAP()

/* ---------- code */

void explanation_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_EXPLANATION_TITLE, m_title);
	DDX_Control(data_exchange, IDC_EXPLANATION, m_explanation);
	DDX_Control(data_exchange, IDC_BLOCK_INDENT, m_indent);
	CheckEnablement(data_exchange);
}

int explanation_dialog::create(CWnd* parent, field_information* field_info)
{
	int result = FALSE;

	if (field_dialog::create(parent, explanation_dialog::IDD, field_info, _field_explanation))
	{
		if (this->field_info->field->definition)
		{
			c_string_resource explanation_from_table((long)this->field_info->field->definition);
			wchar_t parsed_field_name[MAXIMUM_EXPLANATION_TITLE_LENGTH + 1];

			this->field_info->get_visible_name(parsed_field_name, MAXIMUM_EXPLANATION_TITLE_LENGTH);
			m_has_title = csstrnlen(parsed_field_name, MAXIMUM_EXPLANATION_TITLE_LENGTH) > 0;
			m_title.SetWindowText(parsed_field_name);

			m_has_explanation = wcslen(explanation_from_table.c_str()) > 0;
			m_explanation.SetWindowText(explanation_from_table.c_str());
		}

		result = TRUE;
	}

	return result;
}

int explanation_dialog::post_create_initialize(tag_view_interface* view)
{
	CRect dialog_bounds;
	CRect border_bounds;
	CRect title_bounds;
	CRect text_bounds;
	CSize border_offset;
	CSize text_offset;
	CSize text_insets;
	long explanation_height;
	long title_height;
	long window_height;
	CFont title_font;
	LOGFONT lf;

	GetWindowRect(dialog_bounds);
	m_indent.GetWindowRect(border_bounds);
	m_title.GetWindowRect(title_bounds);
	m_explanation.GetWindowRect(text_bounds);

	text_offset = dialog_bounds.Size() - text_bounds.Size();
	text_insets = text_bounds.TopLeft() - dialog_bounds.TopLeft();

	if (!m_has_title)
	{
		text_insets.cy -= title_bounds.Size().cy;
		text_offset.cy -= title_bounds.Size().cy;
	}

	border_offset = dialog_bounds.Size() - border_bounds.Size();
	explanation_height = m_has_explanation ? m_explanation.get_preferred_height() : 0;
	title_height = m_has_title ? title_bounds.Size().cy : 0;
	window_height = m_has_explanation ? explanation_height + text_offset.cy : text_offset.cy;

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
	m_indent.set_colors(m_color ? m_color : GetSysColor(COLOR_3DLIGHT), GetSysColor(COLOR_3DDKSHADOW), GetSysColor(COLOR_3DHILIGHT));

	return TRUE;
}
