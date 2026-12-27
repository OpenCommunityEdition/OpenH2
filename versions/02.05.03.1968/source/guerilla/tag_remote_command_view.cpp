/* ---------- headers */

#include "stdafx.h"
#include "guerilla/child_dialog_layout_manager.h"
#include "guerilla/remote_command_bool_dialog.h"
#include "guerilla/remote_command_command_dialog.h"
#include "guerilla/remote_command_field_dialog.h"
#include "guerilla/remote_command_integer_dialog.h"
#include "guerilla/remote_command_real_dialog.h"
#include "guerilla/remote_command_string_dialog.h"
#include "guerilla/tag_remote_command_view.h"
#include "hs/remote/hs_remote_glue.h"

/* ---------- globals */

/* the dialogs for the types of fields; what only changes the layout has none */
static CRuntimeClass* field_dialog_classes[] =
{
	RUNTIME_CLASS(c_remote_command_string_dialog),
	RUNTIME_CLASS(c_remote_command_bool_dialog),
	RUNTIME_CLASS(c_remote_command_real_dialog),
	RUNTIME_CLASS(c_remote_command_integer_dialog),
	RUNTIME_CLASS(c_remote_command_command_dialog),
	NULL,
	NULL,
	NULL
};

/* ---------- code */

/* Reconstructed: the linker dropped this function from guerilla.exe of May 2003, only the inline functions it uses are left. This is the version of September 2004,
	without what the interfaces of May 2003 do not have. */
BOOL tag_remote_command_view::create_field_dialogs(CSize* size, CPoint* position)
{
	BOOL result = TRUE;
	c_child_dialog_layout_manager layout_manager;

	for (long field_index = 0, field_count = m_commands->get_field_count(); field_index < field_count; field_index++)
	{
		c_hs_remote_command_field* field = m_commands->get_field(field_index);
		hs_remote_type type = m_commands->get_field_type(field_index);
		CRuntimeClass* dialog_class = field_dialog_classes[type];

		layout_manager.change_layout(type, position);

		if (dialog_class && field)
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

	return result;
}

void tag_remote_command_view::on_change(c_remote_command_field_dialog* dialog)
{
	dialog->update(m_commands_active, &m_commands_active);
}

bool tag_remote_command_view::commands_active()
{
	return m_commands_active;
}
