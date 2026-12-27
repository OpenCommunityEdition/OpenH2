/* ---------- headers */

#include "stdafx.h"
#include "cseries/track_memory.h"
#include "guerilla/child_dialog_layout_manager.h"
#include "guerilla/hs_remote_command_document.h"
#include "guerilla/remote_command_bool_dialog.h"
#include "guerilla/remote_command_color_dialog.h"
#include "guerilla/remote_command_command_dialog.h"
#include "guerilla/remote_command_explanation_dialog.h"
#include "guerilla/remote_command_field_dialog.h"
#include "guerilla/remote_command_integer_dialog.h"
#include "guerilla/remote_command_real_dialog.h"
#include "guerilla/remote_command_string_dialog.h"
#include "guerilla/tag_document.h"
#include "guerilla/tag_remote_command_view.h"
#include "hs/remote/hs_remote_types.h"

/* ---------- constants */

#define THIS_FILE ".\\tag_remote_command_view.cpp"

/* ---------- globals */

/* the dialogs for the types of fields; what only changes the layout has none */
static CRuntimeClass* field_dialog_classes[] =
{
	RUNTIME_CLASS(c_remote_command_string_dialog),
	RUNTIME_CLASS(c_remote_command_bool_dialog),
	RUNTIME_CLASS(c_remote_command_real_dialog),
	RUNTIME_CLASS(c_remote_command_integer_dialog),
	RUNTIME_CLASS(c_remote_command_color_dialog),
	RUNTIME_CLASS(c_remote_command_command_dialog),
	RUNTIME_CLASS(c_remote_command_explanation_dialog),
	NULL,
	NULL,
	NULL
};

/* ---------- code */

IMPLEMENT_DYNCREATE(tag_remote_command_view, CFormView)

BEGIN_MESSAGE_MAP(tag_remote_command_view, CFormView)
END_MESSAGE_MAP()

tag_remote_command_view::tag_remote_command_view() :
	CFormView(IDD),
	m_commands_active(false)
{
}

tag_remote_command_view::~tag_remote_command_view()
{
	for (long board_index = 0, board_count = m_boards.size(); board_index < board_count; board_index++)
	{
		c_hs_remote_tag_commands* board = m_boards.element(board_index);
		long control_count = board->get_control_count();

		for (long control_index = 0; control_index < control_count; control_index++)
		{
			c_hs_remote_command_field* field = board->get_control_field(control_index);

			if (field)
			{
				field->close(m_commands_active);
			}
		}

		match_delete(THIS_FILE, 73, board);
	}

	m_boards.resize(0);
}

BOOL tag_remote_command_view::create_field_dialogs(CSize* size, CPoint* position)
{
	BOOL result = TRUE;
	c_child_dialog_layout_manager layout_manager;
	for (long board_index = 0, board_count = m_boards.size(); board_index < board_count; board_index++)
	{
		c_hs_remote_tag_commands* board = m_boards.element(board_index);
		tag_document* document = dynamic_cast<tag_document*>(GetDocument());

		board->set_tag_index(document ? document->m_tag_information.tag_index : NONE);

		long control_count = board->get_control_count();

		for (long control_index = 0; control_index < control_count; control_index++)
		{
			c_hs_remote_command_field* field = board->get_control_field(control_index);
			long type = board->get_control_type(control_index);
			CRuntimeClass* dialog_class = field_dialog_classes[type];

			layout_manager.change_layout(type, position);

			if (dialog_class && field && !field->is_hidden())
			{
				c_remote_command_field_dialog* dialog = (c_remote_command_field_dialog*)dialog_class->CreateObject();

				if (!dialog || !dialog->create(this, field) || !dialog->size_recursive(this, position))
				{
					result = FALSE;
					break;
				}

				CRect bounds;

				dialog->GetWindowRect(&bounds);
				ScreenToClient(&bounds);
				layout_manager.update_position_and_bounds(bounds, size, position);
			}
		}
	}

	return result;
}

void tag_remote_command_view::OnInitialUpdate()
{
	if (m_boards.size() == 0)
	{
		if (dynamic_cast<tag_document*>(GetDocument()))
		{
			unsigned long group_tag = dynamic_cast<tag_document*>(GetDocument())->m_tag_information.get_group_tag();

			hs_remote_boards_new_for_tag_group(group_tag, &m_boards);
		}
		else
		{
			c_hs_remote_command_document* remote_doc = dynamic_cast<c_hs_remote_command_document*>(GetDocument());

			match_assert(THIS_FILE, 168, remote_doc);

			char const* name = remote_doc->get_name();

			hs_remote_boards_new_for_name(name, &m_boards);
		}

		CSize size(5, 5);

		if (m_boards.size())
		{
			CPoint position(5, 5);

			create_field_dialogs(&size, &position);
			size.cy += 5;
			SetScrollSizes(MM_TEXT, size);
		}

		CFormView::OnInitialUpdate();
	}
}

BOOL tag_remote_command_view::OnCmdMsg(UINT id, int code, void* extra, AFX_CMDHANDLERINFO* handler_info)
{
	if (CFormView::OnCmdMsg(id, code, extra, handler_info) ||
		GetParentFrame()->CCmdTarget::OnCmdMsg(id, code, extra, handler_info))
	{
		return TRUE;
	}

	return FALSE;
}

void tag_remote_command_view::on_change(c_remote_command_field_dialog* dialog)
{
	dialog->update(m_commands_active, &m_commands_active);
}

bool tag_remote_command_view::commands_active()
{
	return m_commands_active;
}
