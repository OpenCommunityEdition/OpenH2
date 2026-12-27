/* ---------- headers */

#include "stdafx.h"
#include "guerilla/editor_tag_command_dialog.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_remote_command_builder.h"
#include "tool/tags_interface.h"

/* ---------- constants */

// what the function of a command returns
enum
{
	_editor_tag_command_modified_tag_bit = 1,
	_editor_tag_command_repeat_bit
};

/* ---------- types */

typedef unsigned long (*editor_tag_command_proc)(long tag_index, __int64 field_offset, tag_field const* field);

/* ---------- message map */

IMPLEMENT_DYNCREATE(c_editor_tag_command_dialog, field_dialog)

BEGIN_MESSAGE_MAP(c_editor_tag_command_dialog, field_dialog)
	ON_BN_CLICKED(IDC_REMOTE_COMMAND_EXECUTE, OnExecute)
END_MESSAGE_MAP()

/* ---------- code */

int c_editor_tag_command_dialog::create(CWnd* parent, field_information* new_field_info)
{
	int result = field_dialog::create(parent, IDD, new_field_info, _field_custom);

	if (result)
	{
		CWnd* button = GetDlgItem(IDC_REMOTE_COMMAND_EXECUTE);

		if (button)
		{
			button->SetWindowText(field_info->field->name);
		}
	}

	return result;
}

void c_editor_tag_command_dialog::OnExecute()
{
	bool repeat;

	do
	{
		__int64 field_offset = tag_remote_command_get_field_offset(field_info);

		editor_tag_command_proc proc = (editor_tag_command_proc)field_info->field->definition;

		unsigned long flags = proc(field_info->tag_info->tag_index, field_offset, field_info->field);

		if (TEST_BIT(flags, _editor_tag_command_modified_tag_bit))
		{
			tags_interface::tag_set_modified(field_info->tag_info->tag_index, true);
		}
		repeat = TEST_BIT(flags, _editor_tag_command_repeat_bit);
	}
	while (repeat && check_xbox_connection());
}
