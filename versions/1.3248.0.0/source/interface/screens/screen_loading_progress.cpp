#include "mcc/vista.h"

/*
SCREEN_LOADING_PROGRESS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "input/controllers.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_loading_progress.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "main/loading.h"
#include "main/main.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include <windows.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_loading_progress.cpp"

/* ---------- types */

struct s_loading_progress_globals
{
	real initial_progress;
	real progress;
	dword last_time;
	bool error_dialog_displayed;
};

/* ---------- prototypes */

bool map_loading_failed_ok_button_callback(e_controller_index controller);

/* ---------- globals */

s_loading_progress_globals loading_progress_globals;

/* ---------- public code */

void c_screen_loading_progress::render(rectangle2d const *bounds)
{
	c_user_interface_widget::render(bounds);
}

/* ---------- private code */

bool map_loading_failed_ok_button_callback(e_controller_index controller)
{
	bool result = true;
	user_interface_leave_squad(true);
	if (!user_interface_go_back_to_screen(_user_interface_channel_gameshell_screen, _console_window, _screen_single_player_level_select))
	{
		user_interface_controller_sign_out_all();
		main_menu_launch();
	}
	return result;
}
