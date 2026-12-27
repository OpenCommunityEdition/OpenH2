/* ---------- headers */

#include "stdafx.h"
#include "guerilla/FieldCEdit.h"
#include "guerilla/FieldCButton.h"
#include "guerilla/FieldCComboBox.h"
#include "guerilla/tag_view.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(FieldCEdit, CEdit)

BEGIN_MESSAGE_MAP(FieldCEdit, CWnd)
	ON_WM_SETFOCUS()
END_MESSAGE_MAP()

/* ---------- code */

FieldCEdit::FieldCEdit()
{
}

FieldCEdit::~FieldCEdit()
{
}

void FieldCEdit::OnSetFocus(CWnd* old_window)
{
	CEdit::OnSetFocus(old_window);

	if (old_window && (old_window->IsKindOf(RUNTIME_CLASS(FieldCEdit)) || old_window->IsKindOf(RUNTIME_CLASS(FieldCComboBox)) || old_window->IsKindOf(RUNTIME_CLASS(FieldCButton))))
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
