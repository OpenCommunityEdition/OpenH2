#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/online_processes/leave_squad_process.h"
#include "interface/screens/screen_xbox_live_task_progress_dialog.h"
#include "interface/user_interface_networking.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\online_processes\\leave_squad_process.cpp"

/* ---------- public code */

void leave_squad_update_function(c_screen_xbox_live_task_progress_dialog *dialog)
{
	e_session_game_mode mode = user_interface_get_session_game_mode();
	bool done;

	match_assert(THIS_FILE, 23, dialog!=NULL);

	dialog->set_message_text(_string_id_leaving_squad);

	switch (mode)
	{
	case _session_game_mode_none:
		done = true;
		break;
	default:
		done = false;
		break;
	}

	if (done)
	{
		dialog->close_dialog();
	}
}
