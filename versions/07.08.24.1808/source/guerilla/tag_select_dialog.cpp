/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/tag_select_dialog.h"
#include "tag_files/tag_groups.h"
#include "guerilla/guerilla_application.h"

/* ---------- message map */

BEGIN_MESSAGE_MAP(tag_select_dialog, CDialog)
	ON_NOTIFY(LVN_ITEMCHANGED, IDC_TAG_LIST, OnItemchangedTagList)
END_MESSAGE_MAP()

/* ---------- code */

tag_select_dialog::tag_select_dialog(CWnd* parent) :
	CDialog(tag_select_dialog::IDD, parent)
{
}

void tag_select_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	CDialog::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDOK, m_ok_button);
	DDX_Control(data_exchange, IDC_TAG_LIST, m_tag_list);
}

BOOL tag_select_dialog::OnInitDialog()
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
		long tag_index = m_tags[tag_number];
		long item_index = m_tag_list.InsertItem(LVIF_TEXT | LVIF_PARAM, tag_number, path_from_name_and_group(tag_get_name(tag_index), tag_group_get(tag_get_group_tag(tag_index))), 0, 0, 0, tag_index);
		m_tag_list.SetCheck(item_index, TRUE);
	}

	return TRUE;
}

void tag_select_dialog::OnItemchangedTagList(NMHDR* header, LRESULT* result)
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

void tag_select_dialog::OnOK()
{
	long item_count = m_tag_list.GetItemCount();

	m_tags.resize(0);
	for (long item_index = 0; item_index < item_count; item_index++)
	{
		if (m_tag_list.GetCheck(item_index))
		{
			m_tags.push_back(m_tag_list.GetItemData(item_index));
		}
	}

	CDialog::OnOK();
}
