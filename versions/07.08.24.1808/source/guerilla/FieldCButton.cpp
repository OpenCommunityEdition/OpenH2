/* ---------- headers */

#include "stdafx.h"
#include "guerilla/FieldCButton.h"
#include "guerilla/FieldCComboBox.h"
#include "guerilla/FieldCEdit.h"
#include "guerilla/tag_view.h"

/* ---------- message map */

#undef THIS_FILE
static char THIS_FILE[] = ".\\FieldCButton.cpp";

#define new match_debug_new(16)
IMPLEMENT_DYNCREATE(FieldCButton, CButton)
#undef new

BEGIN_MESSAGE_MAP(FieldCButton, CButton)
	ON_WM_SETFOCUS()
END_MESSAGE_MAP()

/* ---------- code */

FieldCButton::FieldCButton()
{
}

FieldCButton::~FieldCButton()
{
}

void FieldCButton::OnSetFocus(CWnd* old_window)
{
	CButton::OnSetFocus(old_window);

	if (old_window)
	{
		if (old_window->IsKindOf(RUNTIME_CLASS(FieldCEdit)) ||
			old_window->IsKindOf(RUNTIME_CLASS(FieldCComboBox)) ||
			old_window->IsKindOf(RUNTIME_CLASS(FieldCButton)))
		{
			CWnd* parent = GetParent();

			while (parent && !parent->IsKindOf(RUNTIME_CLASS(tag_view)))
			{
				parent = parent->GetParent();
			}

			if (parent)
			{
				((tag_view*)parent)->OnFocusChange(this);
			}
		}
	}
}
