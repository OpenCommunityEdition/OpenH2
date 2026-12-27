/* ---------- headers */

#include "stdafx.h"
#include "guerilla/explanation_dialog.h"
#include "guerilla/tag_information.h"

/* ---------- constants */

enum
{
	MAXIMUM_EXPLANATION_TITLE_LENGTH = 64
};

/* ---------- message map */

IMPLEMENT_DYNCREATE(explanation_dialog, field_dialog)

BEGIN_MESSAGE_MAP(explanation_dialog, field_dialog)
END_MESSAGE_MAP()

/* ---------- code */

explanation_dialog::explanation_dialog()
{
}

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
			char parsed_field_name[MAXIMUM_EXPLANATION_TITLE_LENGTH + 1];

			this->field_info->get_visible_name(parsed_field_name, MAXIMUM_EXPLANATION_TITLE_LENGTH);
			m_has_title = strlen(parsed_field_name) > 0;
			m_title.SetWindowText(parsed_field_name);

			m_has_explanation = strlen((const char*)this->field_info->field->definition) > 0;
			m_explanation.SetWindowText((const char*)this->field_info->field->definition);
		}

		result = TRUE;
	}

	return result;
}

int explanation_dialog::post_create_initialize(tag_view_interface* view)
{
	CFont title_font;
	LOGFONT lf;
	CRect dialog_bounds;
	CRect border_bounds;
	CRect title_bounds;
	CRect text_bounds;

	GetWindowRect(&dialog_bounds);
	m_indent.GetWindowRect(&border_bounds);
	m_title.GetWindowRect(&title_bounds);
	m_explanation.GetWindowRect(&text_bounds);

	CSize text_offset;
	text_offset = dialog_bounds.Size() - text_bounds.Size();
	CPoint text_insets = text_bounds.TopLeft() - dialog_bounds.TopLeft();

	if (!m_has_title)
	{
		text_insets.y -= title_bounds.Size().cy;
		text_offset.cy -= title_bounds.Size().cy;
	}

	CSize border_offset;
	border_offset = dialog_bounds.Size() - border_bounds.Size();
	long explanation_height = m_has_explanation ? m_explanation.get_preferred_height() : 0;
	long title_height = m_has_title ? title_bounds.Size().cy : 0;
	long window_height = m_has_explanation ? text_offset.cy + explanation_height : text_offset.cy;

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
	m_indent.set_colors(m_color ? m_color : GetSysColor(COLOR_3DLIGHT), GetSysColor(COLOR_3DDKSHADOW), GetSysColor(COLOR_3DHILIGHT));

	return TRUE;
}
