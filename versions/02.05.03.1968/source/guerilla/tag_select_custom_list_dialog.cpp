/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/tag_select_custom_list_dialog.h"
#include "tag_files/tag_groups.h"

/* ---------- message map */

BEGIN_MESSAGE_MAP(tag_select_custom_list_dialog, CDialog)
END_MESSAGE_MAP()

/* ---------- code */

tag_select_custom_list_dialog::tag_select_custom_list_dialog(CWnd* parent) :
	CDialog(tag_select_custom_list_dialog::IDD, parent)
{
}

void tag_select_custom_list_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	CDialog::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDOK, m_ok_button);
	DDX_Control(data_exchange, IDC_TAG_LIST, m_tag_list);
}

BOOL tag_select_custom_list_dialog::OnInitDialog()
{
	CRect rect;
	long tag_number;

	CDialog::OnInitDialog();

	m_tag_list.GetClientRect(&rect);
	m_tag_list.InsertColumn(0, "", LVCFMT_LEFT, rect.Width());
	m_tag_list.SetExtendedStyle(LVS_EX_CHECKBOXES);

	for (tag_number = 0; tag_number < (long)m_tags.size(); tag_number++)
	{
		c_tag_description const& tag = m_tags[tag_number];

		m_tag_list.InsertItem(tag_number, path_from_name_and_group(tag.name, tag_group_get(tag.group_tag)));
		m_tag_list.SetCheck(tag_number, TRUE);
	}

	return TRUE;
}

void tag_select_custom_list_dialog::OnOK()
{
	std::deque<c_tag_description> selected_tags;
	long tag_number;

	for (tag_number = 0; tag_number < (long)m_tags.size(); tag_number++)
	{
		if (m_tag_list.GetCheck(tag_number))
		{
			selected_tags.push_back(m_tags[tag_number]);
		}
	}

	m_tags = selected_tags;

	CDialog::OnOK();
}
