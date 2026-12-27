/* ---------- headers */

#include "stdafx.h"
#include "guerilla/FieldCComboBox.h"
#include "guerilla/FieldCButton.h"
#include "guerilla/FieldCEdit.h"
#include "guerilla/tag_view.h"

/* ---------- message map */

BEGIN_MESSAGE_MAP(FieldCComboBox, CComboBox)
	ON_WM_SETFOCUS()
END_MESSAGE_MAP()

/* ---------- code */

#undef THIS_FILE
static char THIS_FILE[] = ".\\FieldCComboBox.cpp";

#define new match_debug_new(16)
IMPLEMENT_DYNCREATE(FieldCComboBox, CComboBox)
#undef new

FieldCComboBox::FieldCComboBox()
{
}

FieldCComboBox::~FieldCComboBox()
{
}

void FieldCComboBox::OnSetFocus(CWnd* old_window)
{
	CWnd::OnSetFocus(old_window);

	if (old_window &&
		(old_window->IsKindOf(RUNTIME_CLASS(FieldCEdit)) ||
			old_window->IsKindOf(RUNTIME_CLASS(FieldCComboBox)) ||
			old_window->IsKindOf(RUNTIME_CLASS(FieldCButton))))
	{
		CWnd* window = GetParent();

		while (window && !window->IsKindOf(RUNTIME_CLASS(tag_view)))
		{
			window = window->GetParent();
		}
		if (window)
		{
			((tag_view*)window)->OnFocusChange(this);
		}
	}
}
