/* ---------- headers */

#include "stdafx.h"
#include "guerilla/field_function_dialog.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_view.h"

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\field_function_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(13)
IMPLEMENT_DYNCREATE(c_field_function_dialog, field_dialog)
#undef new

BEGIN_MESSAGE_MAP(c_field_function_dialog, field_dialog)
END_MESSAGE_MAP()

/* ---------- code */

c_field_function_dialog::c_field_function_dialog() :
	m_function_dialog(this)
{
}

int c_field_function_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog::create(parent, IDD_TAG_VIEW, field_info, field_info->field->type);
}

BOOL c_field_function_dialog::OnInitDialog()
{
	field_dialog::OnInitDialog();
	if (m_function_dialog.create(field_info->tag_info->tag_index, (c_function_editor_definition*)field_info->field->definition, _T("blah"), this))
	{
		CRect function_rect;

		m_function_dialog.ShowWindow(SW_SHOW);
		m_function_dialog.GetClientRect(function_rect);
		m_function_dialog.MoveWindow(0, 0, function_rect.Width(), function_rect.Height());
		m_function_dialog.set_function((c_function_definition*)field_info->address, can_be_modified());
		SetWindowPos(NULL, 0, 0, function_rect.Width(), function_rect.Height(), SWP_NOMOVE | SWP_NOZORDER | SWP_NOOWNERZORDER);
	}

	return TRUE;
}

int c_field_function_dialog::size_recursive(tag_view_interface* view, CPoint* position)
{
	return field_dialog::size_recursive(view, position) && m_function_dialog.GetSafeHwnd();
}

bool c_field_function_dialog::reset_field_info(field_information* field_info)
{
	bool result = field_dialog::reset_field_info(field_info);

	m_function_dialog.set_function((c_function_definition*)this->field_info->address, can_be_modified());
	return result;
}

void c_field_function_dialog::on_child_size_change(CWnd* child, const CSize& old_size, const CSize& new_size)
{
	CRect function_rect;

	m_function_dialog.GetClientRect(function_rect);
	SetWindowPos(NULL, 0, 0, function_rect.Width(), function_rect.Height(), SWP_NOMOVE | SWP_NOZORDER | SWP_NOOWNERZORDER);

	if (m_field_parent)
	{
		m_field_parent->on_child_size_change(this, old_size, new_size);
	}
}

void c_field_function_dialog::set_modified(bool modified)
{
	if (modified)
	{
		SetModifiedFlag();
	}
}
