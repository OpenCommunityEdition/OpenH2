#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/system_headers.h"
#include "achievements/achievement_manager.h"
#include "game/game_time.h"
#include "ime/ime_interface.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_networking.h"
#include "main/main.h"
#include "main/main_game.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/online/online_task_xbox.h"
#include "networking/panorama/panorama_achievements.h"
#include "networking/panorama/panorama_favorites.h"
#include "networking/panorama/panorama_friends.h"
#include "networking/panorama/panorama_presence.h"
#include "networking/panorama/panorama_user_history.h"
#include "networking/panorama/panorama_user_profile.h"
#include "networking/session/network_session.h"
#include "scenario/scenario.h"
#include "shell/shell_xbox.h"
#include "sound/sound_manager.h"
#include "tag_files/string_ids.h"
#include "text/text_group.h"

#include <stdio.h>

/* ---------- prototypes */

class c_panorama_friends *user_interface_friends_get(void); /* user_interface_controller.cpp */
class c_panorama_user_profile *user_interface_user_profile_get(void);

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_guide.cpp"

enum
{
	k_guide_x_button_key_code = 0x5802,
	k_guide_y_button_key_code = 0x5803,
	k_guide_notification_areas = 0xb
};

/* the notifications that the guide listens to */
enum
{
	_guide_notification_ui = 0x9,
	_guide_notification_signin_changed = 0xa,
	_guide_notification_profile_setting_changed = 0xe,
	_guide_notification_unknown15 = 0x15, /* these two: an update is there */
	_guide_notification_unknown16 = 0x16,
	_guide_notification_invite_accepted = 0x2000002,
	_guide_notification_custom_action_pressed = 0x6000003
};

/* ---------- globals */

/* the names of these texts are ours */
static wchar_t const *g_update_command_line_end = L"\"";
static wchar_t const *g_update_command_line_command = L" -cmd:";
static wchar_t const *g_update_command_line_begin = L"/c:\"update_internal.exe -pid:";
static wchar_t const *g_update_file_name = L"update.exe";
static wchar_t const *g_restart_argument = L" -restart_from_update";
static wchar_t const *g_startup_file_name = L"startup.exe ";

/* ---------- private code */

wchar_t *copy_command_line(bool replace_quotes);

/* ---------- public code */

void c_user_interface_guide_state_manager::show_signin(bool online_only, guide_signin_callback new_signin_callback)
{
	match_vassert(THIS_FILE, 440, new_signin_callback != NULL, "signin_callback!=NULL");
	signin_callback = new_signin_callback;

	if (online_only)
	{
		XShowSigninUI(1, 2);
	}
	else
	{
		XShowSigninUI(1, 0);
	}
}

bool c_user_interface_guide_state_manager::has_multiplayer_privilege(void)
{
	int result = false;

	if (XUserCheckPrivilege(0, _xlive_privilege_multiplayer_sessions, &result) != 0)
	{
		result = false;
	}

	return result != 0;
}

void c_user_interface_guide_state_manager::dispose(void)
{
	if (listener != NULL)
	{
		XCloseHandle(listener);
		listener = NULL;
	}

	party_actions_initialized = false;
}

void user_interface_guide_get_string(string_id id, c_static_wchar_string<512> *text)
{
	match_assert(THIS_FILE, 948, text);

	s_user_interface_shared_globals const *ui_shared_globals = user_interface_shared_tag_globals_try_and_get();
	if (ui_shared_globals != NULL)
	{
		string_list_get_normal_string(ui_shared_globals->global_text_strings.index, id, text);
	}
	else
	{
		text->set(L"Default");
	}
}

bool c_user_interface_guide_state_manager::party_action_allowed(long party_action)
{
	bool allowed = true;

	if (party_action == _guide_party_action_boot)
	{
		allowed = user_interface_squad_is_booting_allowed();
	}

	return allowed;
}
