/* ---------- headers */

#include "stdafx.h"
#include "guerilla/PropTree.h"
#include "guerilla/PropTreeItemTagList.h"
#include "guerilla/file_finder.h"

#undef THIS_FILE
static char THIS_FILE[] = ".\\PropTreeItemTagList.cpp";

/* ---------- code */

CPropTreeItemTagList::CPropTreeItemTagList(unsigned long group_tag) :
	m_group_tag(group_tag)
{
}

bool CPropTreeItemTagList::valid_selection()
{
	return GetItemValue() != GetCount() - 2;
}

void CPropTreeItemTagList::OnCommit()
{
	LPARAM previous_value = GetItemValue();

	CPropTreeItemCombo::OnCommit();

	bool found = false;

	if (GetItemValue() == GetCount() - 1)
	{
		file_finder finder(&m_group_tag, 1);

		finder.set_title(CString("Find tag to replace '") + GetLabelText() + "'");

		if (finder.find())
		{
			found = true;

			CString new_path = finder.get_path();

			if (new_path.ReverseFind('.') != -1)
			{
				new_path = new_path.Left(new_path.ReverseFind('.'));
			}

			InsertString(0, new_path);
			SetItemValue(0);
			Check(TRUE);
		}
		else
		{
			SetItemValue(previous_value);
		}
	}
}
