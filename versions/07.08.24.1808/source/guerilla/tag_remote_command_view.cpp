/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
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

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\tag_remote_command_view.cpp";

#define SOURCE_FILE ".\\tag_remote_command_view.cpp"

/* ---------- types */

/* The layout that the controls of a mixing board ask for. The program shows that there is a class of its own, but not its name. */
class c_remote_command_layout_manager : public c_child_dialog_layout_manager
{
public:
	/* the name is a guess */
	void change_layout(long control_type, CPoint* position)
	{
		switch (control_type)
		{
		case _mixing_board_control_begin_horizontal:
			set_layout_to_horizontal();
			break;
		case _mixing_board_control_begin_vertical:
			set_layout_to_vertical();
			break;
		case _mixing_board_control_end:
			reset_layout_direction(position);
			break;
		}
	}
};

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

#define new match_debug_new(50)
IMPLEMENT_DYNCREATE(tag_remote_command_view, CFormView)
#undef new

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

		match_delete(SOURCE_FILE, 76, board);
	}

	m_boards.clear();
}

void tag_remote_command_view::on_change(c_remote_command_field_dialog* dialog)
{
	dialog->update(m_commands_active, &m_commands_active);
}

bool tag_remote_command_view::commands_active()
{
	return m_commands_active;
}

BOOL tag_remote_command_view::create_field_dialogs(CSize* size, CPoint* position)
{
	BOOL result = TRUE;
	c_remote_command_layout_manager layout_manager;

	for (long board_index = 0, board_count = m_boards.size(); board_index < board_count; board_index++)
	{
		c_hs_remote_tag_commands* board = m_boards.element(board_index);
		tag_document* document = get_tag_document();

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

				if (dialog && dialog->create(this, field) && dialog->size_recursive(this, position))
				{
					CRect bounds;

					dialog->GetWindowRect(&bounds);
					ScreenToClient(&bounds);
					layout_manager.update_position_and_bounds(bounds, size, position);
				}
				else
				{
					result = FALSE;
					break;
				}
			}
		}
	}

	return result;
}

tag_document* tag_remote_command_view::get_tag_document()
{
	return dynamic_cast<tag_document*>(GetDocument());
}

void tag_remote_command_view::OnInitialUpdate()
{
	if (m_boards.size() == 0)
	{
		tag_document* document = get_tag_document();

		if (document)
		{
			unsigned long group_tag = get_tag_document()->m_tag_information.get_group_tag();

			hs_remote_boards_new_for_tag_group(group_tag, &m_boards);
		}
		else
		{
			c_hs_remote_command_document* remote_doc = dynamic_cast<c_hs_remote_command_document*>(GetDocument());

			match_assert(SOURCE_FILE, 171, remote_doc);

			hs_remote_boards_new_for_name(c_string_converter(remote_doc->m_name).get_utf8(), &m_boards);
		}

		CSize size(5, 5);

		if (m_boards.size())
		{
			CPoint position(5, 5);

			BOOL result = create_field_dialogs(&size, &position);

			size.cy += 5;
			SetScrollSizes(MM_TEXT, size);
		}

		CFormView::OnInitialUpdate();
	}
}

BOOL tag_remote_command_view::OnCmdMsg(UINT id, int code, void* extra, AFX_CMDHANDLERINFO* handler_info)
{
	return CFormView::OnCmdMsg(id, code, extra, handler_info) ||
		GetParentFrame()->CCmdTarget::OnCmdMsg(id, code, extra, handler_info);
}
