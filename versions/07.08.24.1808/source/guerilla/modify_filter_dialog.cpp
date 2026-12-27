/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "guerilla/modify_filter_dialog.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "toolbox/full_iterator.h"

#include <algorithm>

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\modify_filter_dialog.cpp";

#define SOURCE_FILE ".\\modify_filter_dialog.cpp"

/* ---------- message map */

modify_filter_dialog::modify_filter_dialog(CWnd *parent) :
	CDialog(modify_filter_dialog::IDD, parent)
{
}

BEGIN_MESSAGE_MAP(modify_filter_dialog, CDialog)
	ON_NOTIFY(LVN_ITEMCHANGED, IDC_TAG_LIST, OnItemchangedTagList)
	ON_WM_SIZE()
	ON_NOTIFY(LVN_ITEMCHANGED, IDC_FILTER_LIST, OnItemchangedFilterList)
	ON_COMMAND(ID_FILTERS_ACTIVATE, OnFiltersActivate)
	ON_COMMAND(ID_TAGS_ACTIVATE, OnTagsActivate)
	ON_BN_CLICKED(IDC_ADD_FILTER, OnAddFilter)
	ON_BN_CLICKED(IDC_DELETE_FILTER, OnDeleteFilter)
	ON_NOTIFY(LVN_ENDLABELEDIT, IDC_FILTER_LIST, OnEndlabeleditFilterList)
	ON_COMMAND(ID_ADD_FILTER, OnAddFilter)
	ON_COMMAND(ID_DELETE_FILTER, OnDeleteFilter)
END_MESSAGE_MAP()

/* ---------- code */

void modify_filter_dialog::DoDataExchange(CDataExchange *data_exchange)
{
	CDialog::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_FILTER_LIST, filter_list);
	DDX_Control(data_exchange, IDC_TAG_LIST, tag_list);
	DDX_Control(data_exchange, IDC_DELETE_FILTER, delete_button);
	DDX_Control(data_exchange, IDC_ADD_FILTER, add_button);
}

BOOL modify_filter_dialog::OnInitDialog()
{
	CDialog::OnInitDialog();

	SetWindowText(c_string_resource(49).c_str());
	GetDlgItem(IDC_FILTERS_LABEL)->SetWindowText(c_string_resource(50).c_str());
	GetDlgItem(IDC_TAGS_LABEL)->SetWindowText(c_string_resource(51).c_str());
	GetDlgItem(IDC_ADD_FILTER)->SetWindowText(c_string_resource(47).c_str());
	GetDlgItem(IDC_DELETE_FILTER)->SetWindowText(c_string_resource(48).c_str());

	CRect rect;

	tag_list.GetClientRect(&rect);
	tag_list.InsertColumn(0, _T(""), LVCFMT_LEFT, rect.Width() - 20);
	tag_list.SetExtendedStyle(LVS_EX_CHECKBOXES);

	filter_list.GetClientRect(&rect);
	filter_list.InsertColumn(0, _T(""), LVCFMT_LEFT, rect.Width() - 20);

	full_const_iterator<std::vector<tag_filter> > iter(filters.begin(), filters.end());
	long index = 0;

	while (iter)
	{
		filter_list.InsertItem(index++, iter->name);
		++iter;
	}

	tag_group *group = NULL;

	while ((group = tag_group_get_next(group)) != NULL)
	{
		if (group->group_tag == BITMAP_GROUP_TAG ||
			group->group_tag == SCENARIO_GROUP_TAG ||
			group->group_tag == SKY_DEFINITION_TAG ||
			group->group_tag == STRUCTURE_BSP_TAG ||
			group->group_tag == SHADER_DEFINITION_TAG)
		{
			tag_list.InsertItem(LVIF_TEXT | LVIF_PARAM, 0, c_string_resource((long)group->name).c_str(), 0, 0, 0, group->group_tag);
		}
	}

	delete_button.EnableWindow(filter_list.GetSelectedCount() != 0);

	return TRUE;
}

void modify_filter_dialog::OnItemchangedTagList(NMHDR *notification, LRESULT *result)
{
	NM_LISTVIEW *list_notification = (NM_LISTVIEW *)notification;

	if ((list_notification->uOldState | list_notification->uNewState) & LVIS_STATEIMAGEMASK)
	{
		bool checked = tag_list.GetCheck(list_notification->iItem) != 0;
		POSITION pos = tag_list.GetFirstSelectedItemPosition();

		while (pos)
		{
			int item = tag_list.GetNextSelectedItem(pos);

			tag_list.SetCheck(item, checked);
		}
	}

	*result = 0;
}

void modify_filter_dialog::OnItemchangedFilterList(NMHDR *notification, LRESULT *result)
{
	NM_LISTVIEW *list_notification = (NM_LISTVIEW *)notification;

	if ((list_notification->uOldState & LVIS_SELECTED) && !(list_notification->uNewState & LVIS_SELECTED))
	{
		save_tag_selection(list_notification->iItem);
	}

	if (list_notification->uNewState & LVIS_SELECTED)
	{
		tag_filter &filter = filters[list_notification->iItem];
		long count = tag_list.GetItemCount();

		for (long i = 0; i < count; i++)
		{
			unsigned long current_tag = tag_list.GetItemData(i);

			tag_list.SetCheck(i, std::binary_search(filter.group_tags.begin(), filter.group_tags.end(), current_tag));
		}
	}

	delete_button.EnableWindow(filter_list.GetSelectedCount() != 0);
	*result = 0;
}

void modify_filter_dialog::OnSize(UINT type, int width, int height)
{
	CDialog::OnSize(type, width, height);
}

BOOL modify_filter_dialog::PreTranslateMessage(MSG *message)
{
	HACCEL accelerators = LoadAccelerators(AfxGetApp()->m_hInstance, MAKEINTRESOURCE(IDR_MODIFY_FILTER));

	if (accelerators && TranslateAccelerator(m_hWnd, accelerators, message))
	{
		return TRUE;
	}

	return CDialog::PreTranslateMessage(message);
}

void modify_filter_dialog::OnFiltersActivate()
{
	GotoDlgCtrl(&filter_list);
}

void modify_filter_dialog::OnTagsActivate()
{
	GotoDlgCtrl(&tag_list);
}

void modify_filter_dialog::OnAddFilter()
{
	long new_index = filters.size();

	filters.push_back(tag_filter());
	filters.back().name = c_string_resource(84).c_str();

	long new_item = filter_list.InsertItem(new_index, filters.back().name);

	match_assert(SOURCE_FILE, 207, new_index==new_item);

	GotoDlgCtrl(&filter_list);
	filter_list.EditLabel(new_item);
}

void modify_filter_dialog::OnDeleteFilter()
{
	if (filter_list.GetSelectedCount() == 1)
	{
		long index = filter_list.GetNextItem(-1, LVNI_SELECTED);

		if (index != NONE)
		{
			filters.erase(filters.begin() + index);
			filter_list.DeleteItem(index);

			match_assert(SOURCE_FILE, 223, filters.size()==filter_list.GetItemCount());
		}
	}
}

void modify_filter_dialog::OnEndlabeleditFilterList(NMHDR *notification, LRESULT *result)
{
	LV_DISPINFO *display_info = (LV_DISPINFO *)notification;

	*result = 0;

	if (display_info->item.iItem < filters.size() && display_info->item.pszText)
	{
		filters[display_info->item.iItem].name = display_info->item.pszText;
		*result = TRUE;
	}
}

void modify_filter_dialog::save_tag_selection(long filter_index)
{
	if (filter_index != NONE && filter_index < filters.size())
	{
		tag_filter &filter = filters[filter_index];
		long count;

		filter.group_tags.clear();
		count = tag_list.GetItemCount();

		for (long i = 0; i < count; i++)
		{
			if (tag_list.GetCheck(i))
			{
				filter.group_tags.push_back(tag_list.GetItemData(i));
			}
		}

		std::sort(filter.group_tags.begin(), filter.group_tags.end());
	}
}

void modify_filter_dialog::OnOK()
{
	save_tag_selection(filter_list.GetNextItem(-1, LVNI_SELECTED));
	CDialog::OnOK();
}
