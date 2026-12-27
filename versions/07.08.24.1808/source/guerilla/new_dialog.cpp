/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "guerilla/new_dialog.h"

/* ---------- message map */

BEGIN_MESSAGE_MAP(new_dialog, CDialog)
END_MESSAGE_MAP()

/* ---------- code */

new_dialog::new_dialog(CWnd* parent) :
	CDialog(new_dialog::IDD, parent)
{
	m_group_tag = NONE;
}

BOOL new_dialog::OnInitDialog()
{
	CDialog::OnInitDialog();

	CString s;

	s.Format(L"%s:", c_string_resource(41).c_str());
	GetDlgItem(529)->SetWindowText(s);
	SetWindowText(c_string_resource(42).c_str());

	return TRUE;
}

void new_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	CDialog::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_NEW_GROUP, m_group_combo_box);

	if (!data_exchange->m_bSaveAndValidate)
	{
		tag_group* group = tag_group_get_next(NULL);

		for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
		{
			// 2007 offers only these groups
			if (group->child_count == 0 &&
				(group->group_tag == 'bitm' || group->group_tag == 'scnr' || group->group_tag == 'sky ' || group->group_tag == 'sbsp' || group->group_tag == 'shad'))
			{
				short index = m_group_combo_box.AddString(c_string_resource((long)group->name).c_str());

				if (index != CB_ERR)
				{
					m_group_combo_box.SetItemData(index, group->group_tag);
				}
			}
		}

		m_group_combo_box.SetCurSel(0);
	}
	else
	{
		short index = m_group_combo_box.GetCurSel();

		if (index != CB_ERR)
		{
			m_group_tag = m_group_combo_box.GetItemData(index);
		}
		else
		{
			m_group_tag = NONE;
		}
	}
}
