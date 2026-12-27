/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/tag_select_custom_list_dialog.h"
#include "tag_files/tag_groups.h"

/* ---------- code */

tag_select_custom_list_dialog::tag_select_custom_list_dialog(const std::deque<c_tag_description>& tags, CWnd* parent) :
	CDialog(tag_select_custom_list_dialog::IDD, parent),
	m_tags(tags)
{
}

void tag_select_custom_list_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	CDialog::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDOK, m_ok_button);
	DDX_Control(data_exchange, IDC_TAG_LIST, m_tag_list);
}

BEGIN_MESSAGE_MAP(tag_select_custom_list_dialog, CDialog)
	ON_NOTIFY(LVN_ITEMCHANGED, IDC_TAG_LIST, OnItemchangedTagList)
END_MESSAGE_MAP()

BOOL tag_select_custom_list_dialog::OnInitDialog()
{
	CDialog::OnInitDialog();

	{
		CRect rect;

		m_tag_list.GetClientRect(&rect);
		m_tag_list.InsertColumn(0, _T(""), LVCFMT_LEFT, rect.Width());
	}
	m_tag_list.SetExtendedStyle(LVS_EX_CHECKBOXES);

	long tag_number;
	long tag_count = m_tags.size();
	for (tag_number = 0; tag_number < tag_count; tag_number++)
	{
		c_tag_description& tag = m_tags.at(tag_number);
		m_tag_list.InsertItem(LVIF_TEXT | LVIF_PARAM, tag_number, tag.name + "." + tag_group_get(tag.group_tag)->name, 0, 0, 0, 0);
	}

	return TRUE;
}

void tag_select_custom_list_dialog::OnOK()
{
	long item_count = m_tag_list.GetItemCount();

	for (long item_index = item_count - 1; item_index >= 0; item_index--)
	{
		if (!m_tag_list.GetCheck(item_index))
		{
			m_tags.erase(m_tags.begin() + item_index);
		}
	}

	CDialog::OnOK();
}

void tag_select_custom_list_dialog::OnItemchangedTagList(NMHDR* header, LRESULT* result)
{
	NMLISTVIEW* list_view = reinterpret_cast<NMLISTVIEW*>(header);

	if ((list_view->uOldState | list_view->uNewState) & LVIS_STATEIMAGEMASK)
	{
		bool checked = m_tag_list.GetCheck(list_view->iItem) != 0;
		POSITION pos = m_tag_list.GetFirstSelectedItemPosition();

		while (pos)
		{
			int item_index = m_tag_list.GetNextSelectedItem(pos);

			m_tag_list.SetCheck(item_index, checked);
		}
	}

	*result = 0;
}
