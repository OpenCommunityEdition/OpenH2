#ifndef __NETWORK_WEB_EVENTS_H__
#define __NETWORK_WEB_EVENTS_H__
#pragma once

/* ---------- forward declarations */

struct s_xuid;

/* ---------- prototypes */

bool network_web_event_submit_local_cheater_detected(void const *context, long context_length);
bool network_web_event_submit_remote_cheater_detected(
	unsigned __int64 game_instance,
	s_xuid const *cheating_player_xuid,
	wchar_t const *cheating_player_display_name,
	unsigned __int64 machine_id);
void test_web_event_local_cheater(void);
void test_web_event_remote_cheater(char const *gamertag);

#endif // __NETWORK_WEB_EVENTS_H__
