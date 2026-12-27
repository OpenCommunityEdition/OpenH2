#ifndef __ONLINE_ACCOUNT_XBOX_H__
#define __ONLINE_ACCOUNT_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "networking/online/online.h"
#include "networking/online/online_messaging_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_xbox.h"

/* ---------- constants */

enum
{
	k_halo_state_data_magic = 0xFCF1
};

/* s_halo_state_data_wire::flags. What a player does in the menus is a number of two bits. */
enum
{
	_halo_state_data_in_game_bit = 0,
	_halo_state_data_multiplayer_bit,
	_halo_state_data_menu_activity_low_bit,
	_halo_state_data_menu_activity_high_bit
};

enum e_online_notification_type
{
	_online_notification_title_specific_custom = 0,
	_online_notification_friend_invite,
	_online_notification_game_invite,
	_online_notification_clan_recruit,
	_online_notification_tournament_reminder,
	_online_notification_tournament_game_invite,
	_online_notification_system
};

/* ---------- forward declarations */

struct s_transport_secure_identifier;

/* ---------- types */

struct s_online_notification
{
	e_online_notification_type type;
	dword message_id;
	s_message_summary message_summary;
	bool has_text;
	bool has_voice;
	bool from_alternate_title;
	bool has_title_reserved_flags;
};

/* the presence of a player, for the friends lists of all Bungie titles */
struct s_halo_state_data
{
	e_mgs_player_state player_state;
	e_party_state party_state;
	e_game_state game_state;
	short elapsed_time;
	short remaining_time;
};

struct s_halo_state_data_wire
{
	union
	{
		struct
		{
			word magic;
			byte time;
			byte flags;
		};
		struct
		{
			dword : 28;
			dword party_state : 2;
			dword game_state : 2;
		};
	};
};

/* ---------- prototypes */

bool online_connection_established(void);
unsigned __int64 online_get_machine_id(void);
void online_display_machine_id(void);
void online_logout(void);
bool online_notification_retrieve(e_controller_index controller_index, s_online_notification *notification);
bool online_xuid_is_guest_account(s_xuid const *xuid);
byte online_gamepad_button_to_passcode_byte(byte button);
bool online_account_requires_passcode(_XONLINE_USER *account);
bool online_search_for_stored_game_invite(_XONLINE_ACCEPTED_GAMEINVITE *stored_invite);
short online_xuid_get_guest_account_number(s_xuid const *xuid);
bool online_get_online_user_by_gamertag(char const *gamertag, _XONLINE_USER *account);
void online_set_mgs_title_friend_state_data(s_halo_state_data_wire *user_data_wire, s_halo_state_data const *user_data);
void online_update_player_status(e_controller_index controller_index, s_transport_secure_identifier const *session_id, s_halo_state_data_wire *state_data_wire, dword state_flags);
long online_logon_one_controller(e_controller_index controller_index, _XONLINE_USER *player);
long online_logout_one_controller(e_controller_index controller_index);
void online_transport_shutdown(void *unused);
bool online_service_granted(dword service_id);
bool online_get_recommended_message_available(void);
void online_set_recommended_message_available(bool recommended_message_available);
bool online_logon_task_active_without_error(void);
bool online_logon_task_in_progress(e_online_logon_result *result);
e_online_logon_result online_get_logon_task_result(long task_index);
long online_enumerate_accounts(e_controller_index controller_index, _XONLINE_USER accounts[XONLINE_MAX_STORED_ONLINE_USERS]);
void online_get_logged_on_users(_XONLINE_USER players[k_number_of_controllers]);

/* ---------- globals */

extern long g_logon_task_override_result_code;
extern bool g_override_logon_task;

#endif // __ONLINE_ACCOUNT_XBOX_H__
