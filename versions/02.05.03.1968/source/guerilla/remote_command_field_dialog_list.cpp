/* ---------- headers */

#include "stdafx.h"
#include "guerilla/remote_command_string_dialog.h"
#include "guerilla/remote_command_bool_dialog.h"
#include "guerilla/remote_command_real_dialog.h"
#include "guerilla/remote_command_integer_dialog.h"
#include "guerilla/remote_command_command_dialog.h"

/* ---------- globals */

CRuntimeClass* g_remote_command_field_dialogs[8] =
{
	RUNTIME_CLASS(c_remote_command_string_dialog),
	RUNTIME_CLASS(c_remote_command_bool_dialog),
	RUNTIME_CLASS(c_remote_command_real_dialog),
	RUNTIME_CLASS(c_remote_command_integer_dialog),
	RUNTIME_CLASS(c_remote_command_command_dialog)
};
