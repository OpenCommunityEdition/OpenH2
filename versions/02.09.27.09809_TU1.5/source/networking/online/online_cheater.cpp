/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_options.h"
#include "input/controllers.h"
#include "interface/user_interface_controller.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_session_interface.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_bungienet_user.h"
#include "networking/online/online_cheater.h"
#include "networking/session/network_session_membership.h"
#include "networking/tools/network_web_events.h"
#include "networking/transport/transport_security.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\online\\online_cheater.cpp"

enum
{
	k_network_web_event_payload_local_cheater_detected_context_maximum_length = 400,
	k_online_cheater_display_name_length = 32,
	k_online_cheater_remote_report_count = 16
};

/* ---------- types */

struct s_online_cheater_local_report
{
	bool detected;
	bool submitted;
	byte context[k_network_web_event_payload_local_cheater_detected_context_maximum_length];
	long context_length;
};

struct s_online_cheater_remote_report
{
	s_xuid xuid;
	wchar_t display_name[k_online_cheater_display_name_length];
	unsigned __int64 game_instance;
	unsigned __int64 machine_id;
	bool submitted;
};

typedef char t_online_cheater_local_report_layout[sizeof(s_online_cheater_local_report) == 0x198 ? 1 : -1];
typedef char t_online_cheater_remote_report_layout[sizeof(s_online_cheater_remote_report) == 0x68 ? 1 : -1];

/* ---------- globals */

bool test_cheater_show_bnet_logo;
static s_online_cheater_local_report g_online_cheater_local_report;
static s_online_cheater_remote_report g_online_cheater_remote_reports[k_online_cheater_remote_report_count];

/* ---------- code */

void online_cheater_record_local_detection(void const *context, long context_length)
{
	match_assert(THIS_FILE, 66, context);
	match_assert(THIS_FILE, 67, context_length <= k_network_web_event_payload_local_cheater_detected_context_maximum_length);

	g_online_cheater_local_report.detected = true;
	csmemcpy(g_online_cheater_local_report.context, context, context_length);
	g_online_cheater_local_report.context_length = context_length;

	for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
	{
		user_interface_controller_update_network_properties(controller_index);
	}
}

bool online_cheater_detected(void)
{
	return g_online_cheater_local_report.detected;
}

void online_cheater_record_remote_detection(s_xuid const *xuid, wchar_t const *display_name, unsigned __int64 machine_id)
{
	for (long report_index = 0; report_index < k_online_cheater_remote_report_count; report_index++)
	{
		if (online_users_are_identical(&g_online_cheater_remote_reports[report_index].xuid, xuid, true))
		{
			return;
		}

		if (g_online_cheater_remote_reports[report_index].xuid.userid == 0)
		{
			g_online_cheater_remote_reports[report_index].xuid = *xuid;
			ustrnzcpy(
				g_online_cheater_remote_reports[report_index].display_name,
				display_name,
				NUMBEROF(g_online_cheater_remote_reports[report_index].display_name));
			g_online_cheater_remote_reports[report_index].game_instance = game_in_progress() ? game_options_get()->game_instance : 0;
			g_online_cheater_remote_reports[report_index].machine_id = machine_id;
			g_online_cheater_remote_reports[report_index].submitted = false;
			return;
		}
	}
}

void test_cheating_detect(void)
{
	char context[] = "I am a test buffer.";
	online_cheater_record_local_detection(context, sizeof(context));
}

void test_cheater_show_bnet_logo_enable(void)
{
	test_cheater_show_bnet_logo = true;
}

void test_cheater_show_bnet_logo_disable(void)
{
	test_cheater_show_bnet_logo = false;
}

void online_cheater_update(void)
{
	if (!online_connection_established())
	{
		return;
	}

	if (g_online_cheater_local_report.detected && !g_online_cheater_local_report.submitted)
	{
		g_online_cheater_local_report.submitted = network_web_event_submit_local_cheater_detected(
			g_online_cheater_local_report.context,
			g_online_cheater_local_report.context_length);
	}

	c_network_session *session = NULL;
	long local_peer_index = NONE;
	dword player_valid_flags = 0;
	s_network_session_player const *players = NULL;
	s_network_session_peer const *peers = NULL;

	if (network_life_cycle_get_interactive_session(&session) &&
		network_session_get_membership(session, NULL, &local_peer_index, NULL, NULL, NULL, &peers, NULL, &player_valid_flags, &players))
	{
		for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			s_network_session_player const *player = &players[player_index];
			if (TEST_BIT(player_valid_flags, player_index) &&
				player->peer_index != local_peer_index &&
				player->current_player_data.bungienet_user_role == _bungienet_user_cheater)
			{
				online_cheater_record_remote_detection(
					reinterpret_cast<s_xuid const *>(&player->player_identifier),
					player->current_player_data.name,
					transport_secure_address_get_machine_id(&peers[player->peer_index].secure_address));
			}
		}
	}

	for (long report_index = 0; report_index < k_online_cheater_remote_report_count; report_index++)
	{
		s_online_cheater_remote_report *report = &g_online_cheater_remote_reports[report_index];
		if (report->xuid.userid != 0 && !report->submitted)
		{
			report->submitted = network_web_event_submit_remote_cheater_detected(
				report->game_instance,
				&report->xuid,
				report->display_name,
				report->machine_id);
			break;
		}
	}
}
