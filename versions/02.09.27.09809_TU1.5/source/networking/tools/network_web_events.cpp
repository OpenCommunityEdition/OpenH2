/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_task_xbox.h"
#include "networking/tools/network_web_events.h"
#include "networking/tools/network_webstats.h"
#include "shell/shell.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\tools\\network_web_events.cpp"

enum
{
	k_network_web_event_payload_size = 0x208,
	k_network_web_event_payload_local_cheater_detected_context_maximum_length = 400,
	k_network_web_event_display_name_length = 32
};

/* ---------- types */

#pragma pack(push, 4)

struct s_network_web_event_local_player
{
	s_xuid xuid;
	char gamertag[XONLINE_GAMERTAG_SIZE];
};

struct s_network_web_event_local_payload
{
	s_network_web_event_local_player local_players[k_number_of_controllers];
	byte context[k_network_web_event_payload_local_cheater_detected_context_maximum_length];
	unsigned __int64 machine_id;
};

struct s_network_web_event_remote_payload
{
	unsigned __int64 game_instance;
	s_xuid cheating_player_xuid;
	wchar_t cheating_player_display_name[k_network_web_event_display_name_length];
	s_network_web_event_local_player local_players[k_number_of_controllers];
	unsigned __int64 machine_id;
};

struct s_network_web_event
{
	dword header;
	word version;
	word payload_version;
	dword build_number;
	dword event_type;
	byte payload[k_network_web_event_payload_size];
	dword footer;
};

#pragma pack(pop)

typedef char t_web_event_local_player_layout[sizeof(s_network_web_event_local_player) == 0x1c ? 1 : -1];
typedef char t_web_event_local_payload_layout[sizeof(s_network_web_event_local_payload) == 0x208 ? 1 : -1];
typedef char t_web_event_remote_payload_layout[sizeof(s_network_web_event_remote_payload) == 0xcc ? 1 : -1];
typedef char t_web_event_layout[sizeof(s_network_web_event) == 0x21c ? 1 : -1];

/* ---------- private code */

static void network_web_event_collect_local_players(s_network_web_event_local_player *local_players, long *local_player_count)
{
	match_assert(THIS_FILE, 136, local_players);
	match_assert(THIS_FILE, 137, local_player_count);

	_XONLINE_USER users[k_number_of_controllers];
	*local_player_count = 0;
	online_get_logged_on_users(users);

	for (long controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
	{
		_XONLINE_USER const *user = &users[controller_index];

		if (online_user_is_valid(user))
		{
			local_players[*local_player_count].xuid = user->xuid;
			csstrnzcpy(local_players[*local_player_count].gamertag, user->szGamertag, sizeof(local_players->gamertag));
			++*local_player_count;
		}
	}

	match_assert(THIS_FILE, 156, *local_player_count > 0);
}

static void network_web_event_initialize(s_network_web_event *web_event, dword event_type, void const *payload, long payload_length)
{
	match_assert(THIS_FILE, 167, web_event);
	match_assert(THIS_FILE, 168, payload);
	match_assert(THIS_FILE, 169, payload_length <= k_network_web_event_payload_size);

	csmemset(web_event, 0, sizeof(*web_event));
	web_event->header = 'bnwe';
	web_event->version = 1;
	web_event->payload_version = 1;
	web_event->build_number = BUILD_NUMBER;
	web_event->footer = 'enwe';
	web_event->event_type = event_type;
	csmemcpy(web_event->payload, payload, payload_length);
}

/* ---------- public code */

bool network_web_event_submit_local_cheater_detected(void const *context, long context_length)
{
	bool success = false;

	match_assert(THIS_FILE, 78, context);
	match_assert(THIS_FILE, 79, context_length <= k_network_web_event_payload_local_cheater_detected_context_maximum_length);

	if (online_connection_established())
	{
		s_network_web_event_local_payload payload = { 0 };
		long local_player_count = 0;

		csmemcpy(payload.context, context, context_length);
		network_web_event_collect_local_players(payload.local_players, &local_player_count);
		payload.machine_id = online_get_machine_id();

		s_network_web_event web_event;
		network_web_event_initialize(&web_event, 'lch2', &payload, sizeof(payload));
		success = network_webstats_submit(&web_event, sizeof(web_event), "application/x-halo2event");
	}

	return success;
}

bool network_web_event_submit_remote_cheater_detected(
	unsigned __int64 game_instance,
	s_xuid const *cheating_player_xuid,
	wchar_t const *cheating_player_display_name,
	unsigned __int64 machine_id)
{
	match_assert(THIS_FILE, 105, cheating_player_xuid);
	match_assert(THIS_FILE, 106, cheating_player_display_name);

	bool success = false;

	if (online_connection_established())
	{
		s_network_web_event_remote_payload payload = { 0 };
		long local_player_count = 0;

		payload.game_instance = game_instance;
		payload.cheating_player_xuid = *cheating_player_xuid;
		payload.machine_id = machine_id;
		ustrnzcpy(payload.cheating_player_display_name, cheating_player_display_name, NUMBEROF(payload.cheating_player_display_name));

		network_web_event_collect_local_players(payload.local_players, &local_player_count);

		s_network_web_event web_event;
		network_web_event_initialize(&web_event, 'rch2', &payload, sizeof(payload));
		success = network_webstats_submit(&web_event, sizeof(web_event), "application/x-halo2event");
	}

	return success;
}

void test_web_event_local_cheater(void)
{
	char context[] = "I am a test buffer.";
	network_web_event_submit_local_cheater_detected(context, sizeof(context));
}

void test_web_event_remote_cheater(char const *gamertag)
{
	c_static_wchar_string<256> display_name(gamertag);
	s_xuid xuid;
	xuid.userid = 42;
	network_web_event_submit_remote_cheater_detected(41, &xuid, display_name.get_string(), 1);
}
