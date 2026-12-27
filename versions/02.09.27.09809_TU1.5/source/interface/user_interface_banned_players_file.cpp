/* ---------- headers */

#include "cseries/cseries.h"
#include "generated/matchmaking_dialog_text.inl"
#include "interface/screens/screen_error_dialog.h"
#include "interface/user_interface_banned_players_download.h"
#include "interface/user_interface_banned_players_file.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_cheater.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\user_interface_banned_players_file.cpp"

enum
{
	_banned_player_permanently_suspended_bit = 1,
	k_cheater_sign_out_delay_msec = 20000
};

/* ---------- prototypes */

static bool banned_players_dialog_update(c_screen_error_dialog *dialog, e_ui_error error_code);

/* ---------- globals */

c_user_interface_banned_players_download g_banned_players_download;
static dword g_banned_player_flags;

/* ---------- public code */

void user_interface_banned_players_initialize()
{
	g_banned_players_download.initialize();
}

void user_interface_banned_players_dispose()
{
	g_banned_players_download.dispose();
}

void user_interface_banned_players_set_simulation_type(long simulation_type)
{
	g_banned_players_download.set_simulation_type(simulation_type);
}

void user_interface_banned_players_update()
{
	bool sign_out_cheater = false;
	g_banned_players_download.update();

	if (online_connection_established())
	{
		e_life_cycle_state state = network_life_cycle_get_state();
		g_banned_player_flags = g_banned_players_download.get_ban_flags();
		bool matchmaking = network_life_cycle_matchmaking_is_in_progress();

		if (state == _life_cycle_state_in_match && online_cheater_detected() &&
			network_life_cycle_time_since_match_started() > k_cheater_sign_out_delay_msec)
		{
			sign_out_cheater = true;
		}

		if (matchmaking && (g_banned_player_flags || sign_out_cheater || user_interface_networking_get_match_banned()))
		{
			user_interface_controller_sign_out_all();
			display_error_dialog_ok(
				_user_interface_channel_game_error,
				_ui_error_booted_from_session,
				_console_window,
				NONE,
				NULL,
				banned_players_dialog_update);
		}
	}
}

void user_interface_banned_players_start_download(e_controller_index controller_index)
{
	g_banned_players_download.begin_player_download(controller_index);
}

bool user_interface_banned_players_downloading()
{
	return g_banned_players_download.players_downloading();
}

bool user_interface_banned_players_ready()
{
	return g_banned_players_download.players_ready();
}

void user_interface_banned_machine_start_download(e_controller_index controller_index)
{
	g_banned_players_download.begin_machine_download(controller_index);
}

bool user_interface_banned_machine_downloading()
{
	return g_banned_players_download.machine_downloading();
}

bool user_interface_banned_machine_ready()
{
	return g_banned_players_download.machine_ready();
}

/* ---------- private code */

#define SET_SUSPENSION_TEXT(duration, language) \
	{ \
		wchar_t title[] = MATCHMAKING_TITLE_##language; \
		wchar_t message[] = duration##_SUSPENSION_##language; \
		dialog->set_title_and_message(title, message); \
	}

static bool banned_players_dialog_update(c_screen_error_dialog *dialog, e_ui_error error_code)
{
	bool machine_suspended = (online_cheater_detected() || user_interface_networking_get_match_banned()) &&
		g_banned_player_flags == 0;

	match_assert(THIS_FILE, 166, dialog);
	match_assert(THIS_FILE, 167, error_code == _ui_error_booted_from_session);

	e_language language = get_current_language();
	if (language < 0 || language >= k_language_count)
	{
		language = _language_english;
	}

	if (!TEST_BIT(g_banned_player_flags, _banned_player_permanently_suspended_bit) && !machine_suspended)
	{
		switch (language)
		{
		case _language_japanese:
			SET_SUSPENSION_TEXT(TEMPORARY, JAPANESE);
			break;
		case _language_german:
			SET_SUSPENSION_TEXT(TEMPORARY, GERMAN);
			break;
		case _language_french:
			SET_SUSPENSION_TEXT(TEMPORARY, FRENCH);
			break;
		case _language_spanish:
			SET_SUSPENSION_TEXT(TEMPORARY, SPANISH);
			break;
		case _language_italian:
			SET_SUSPENSION_TEXT(TEMPORARY, ITALIAN);
			break;
		case _language_korean:
			SET_SUSPENSION_TEXT(TEMPORARY, KOREAN);
			break;
		case _language_traditional_chinese:
			SET_SUSPENSION_TEXT(TEMPORARY, TRADITIONAL_CHINESE);
			break;
		default:
			dialog->set_title_and_message(MATCHMAKING_TITLE_ENGLISH, TEMPORARY_SUSPENSION_ENGLISH);
			break;
		}
	}
	else
	{
		switch (language)
		{
		case _language_japanese:
			SET_SUSPENSION_TEXT(PERMANENT, JAPANESE);
			break;
		case _language_german:
			SET_SUSPENSION_TEXT(PERMANENT, GERMAN);
			break;
		case _language_french:
			SET_SUSPENSION_TEXT(PERMANENT, FRENCH);
			break;
		case _language_spanish:
			SET_SUSPENSION_TEXT(PERMANENT, SPANISH);
			break;
		case _language_italian:
			SET_SUSPENSION_TEXT(PERMANENT, ITALIAN);
			break;
		case _language_korean:
			SET_SUSPENSION_TEXT(PERMANENT, KOREAN);
			break;
		case _language_traditional_chinese:
			SET_SUSPENSION_TEXT(PERMANENT, TRADITIONAL_CHINESE);
			break;
		default:
			dialog->set_title_and_message(MATCHMAKING_TITLE_ENGLISH, PERMANENT_SUSPENSION_ENGLISH);
			break;
		}
	}

	return false;
}

#undef SET_SUSPENSION_TEXT
