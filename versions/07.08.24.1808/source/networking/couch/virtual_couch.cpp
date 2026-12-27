/*
VIRTUAL_COUCH.CPP

The couch is the online session (an XSESSION) of the players of the squad, who stay together from game to game. Its host creates it and tells the others about it through the parameters of the squad session.
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_guide.h"
#include "networking/couch/virtual_couch.h"
#include "networking/couch/xsession_manager.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_session_interface.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"

#include <windows.h>

/* ---------- constants */

/* the names are ours */
enum e_virtual_couch_state
{
	_virtual_couch_state_none = 0,
	_virtual_couch_state_ending,
	_virtual_couch_state_host_creating,
	_virtual_couch_state_host_publishing,
	_virtual_couch_state_host_established,
	_virtual_couch_state_host_updating_xuids,
	_virtual_couch_state_member_creating,
	_virtual_couch_state_member_established,
	k_virtual_couch_state_count
};

/* ---------- macros */

#define THIS_FILE "..\\networking\\couch\\virtual_couch.cpp"

/* ---------- prototypes */

static bool virtual_couch_available(void);

/* ---------- globals */

static long g_virtual_couch_state = _virtual_couch_state_none;
static bool g_virtual_couch_xuids_valid = false;
static bool g_virtual_couch_end_requested = false;
static bool g_virtual_couch_created_by_host = false;
static c_xsession_manager g_xsession_manager;
static long g_virtual_couch_membership_update_number = NONE;

/* ---------- public code */

void virtual_couch_initialize(
	c_network_message_gateway *message_gateway,
	long unused)
{
}

void virtual_couch_dispose(
	void)
{
	g_virtual_couch_end_requested = true;

	while (g_virtual_couch_state != _virtual_couch_state_none)
	{
		virtual_couch_update();
		if (g_virtual_couch_state != _virtual_couch_state_none)
		{
			Sleep(0);
		}
	}

	while (g_xsession_manager.busy())
	{
		g_xsession_manager.update();
		if (g_xsession_manager.busy())
		{
			Sleep(0);
		}
	}
}

void virtual_couch_update(
	void)
{
	g_xsession_manager.update();

	if (!g_xsession_manager.busy())
	{
		if (g_virtual_couch_end_requested)
		{
			if (g_virtual_couch_state != _virtual_couch_state_none)
			{
				g_virtual_couch_state = _virtual_couch_state_ending;
			}
			g_virtual_couch_end_requested = false;
		}

		switch (g_virtual_couch_state)
		{
		case _virtual_couch_state_none:
			match_assert(THIS_FILE, 104, !g_xsession_manager.session_valid());

			if (virtual_couch_available())
			{
				if (network_life_cycle_squad_is_virtual_couch_host())
				{
					c_network_session *session = NULL;

					if (network_life_cycle_in_squad_session(&session) && session != NULL)
					{
						s_transport_secure_identifier session_id;
						s_transport_secure_key session_key;

						if (session->get_secure_key(&session_id, &session_key, NULL, NULL))
						{
							long host_peer_index;

							if (session->get_session_membership(NULL, &host_peer_index) != NULL && host_peer_index != NONE)
							{
								g_virtual_couch_created_by_host = true;
								g_xsession_manager.create_session(network_session_class_is_online(network_squad_session_get_session_class()), NULL);
								g_virtual_couch_state = _virtual_couch_state_host_creating;
							}
						}
					}
				}
				else
				{
					s_xsession_info const *session_info;

					if (network_squad_session_get_xsession_info(&session_info) && session_info != NULL)
					{
						g_xsession_manager.create_session(network_session_class_is_online(network_squad_session_get_session_class()), session_info);
						g_virtual_couch_state = _virtual_couch_state_member_creating;
					}
				}
			}
			break;

		case _virtual_couch_state_ending:
			if (g_xsession_manager.session_valid())
			{
				g_xsession_manager.end_session();
			}
			if (network_life_cycle_squad_is_virtual_couch_host())
			{
				network_squad_session_set_xsession_info(NULL);
			}
			g_virtual_couch_state = _virtual_couch_state_none;
			break;

		case _virtual_couch_state_host_creating:
			if (g_xsession_manager.session_valid())
			{
				if (network_squad_session_set_xsession_info(g_xsession_manager.get_session_info()))
				{
					g_virtual_couch_xuids_valid = false;
					g_virtual_couch_state = _virtual_couch_state_host_publishing;
				}
				else
				{
					g_virtual_couch_state = _virtual_couch_state_ending;
				}
			}
			else
			{
				match_assert(THIS_FILE, 206, g_xsession_manager.failed());
				g_virtual_couch_state = _virtual_couch_state_ending;
			}
			break;

		case _virtual_couch_state_host_publishing:
			if (network_life_cycle_squad_is_virtual_couch_host())
			{
				s_xsession_info const *session_info = NULL;

				if (network_squad_session_get_xsession_info(&session_info))
				{
					if (session_info != NULL && csmemcmp(session_info, g_xsession_manager.get_session_info(), sizeof(s_xsession_info)) == 0)
					{
						g_virtual_couch_state = _virtual_couch_state_host_established;
					}
				}
				else
				{
					g_virtual_couch_state = _virtual_couch_state_ending;
				}
			}
			else
			{
				g_virtual_couch_state = _virtual_couch_state_ending;
			}
			break;

		case _virtual_couch_state_host_established:
		{
			long update_number;
			long local_peer_index;
			long player_count;
			dword player_valid_flags;
			s_network_session_player const *players;

			if (network_life_cycle_squad_is_virtual_couch_host() &&
				network_squad_session_get_membership(&update_number, &local_peer_index, NULL, NULL, NULL, NULL, &player_count, &player_valid_flags, &players))
			{
				if (!g_virtual_couch_xuids_valid || g_virtual_couch_membership_update_number != update_number)
				{
					t_xuid xuids[k_network_maximum_players_per_session];
					long xuid_count = 0;
					dword local_player_mask = 0;

					for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
					{
						if (TEST_FLAG(player_valid_flags, player_index))
						{
							SET_FLAG(local_player_mask, xuid_count, players[player_index].peer_index == local_peer_index);
							xuids[xuid_count] = *(t_xuid const *)&players[player_index].player_identifier;
							xuid_count++;
						}
					}

					g_xsession_manager.update_xuids(xuid_count, local_player_mask, xuids);
					g_virtual_couch_membership_update_number = update_number;
					g_virtual_couch_xuids_valid = true;
					g_virtual_couch_state = _virtual_couch_state_host_updating_xuids;
				}
			}
			else
			{
				g_virtual_couch_state = _virtual_couch_state_ending;
			}
			break;
		}

		case _virtual_couch_state_host_updating_xuids:
		{
			t_xuid const *xuids;
			long xuid_count = g_xsession_manager.get_xuids(&xuids);

			g_virtual_couch_state = network_squad_session_set_xuids(xuid_count, xuids) ? _virtual_couch_state_host_established : _virtual_couch_state_ending;
			break;
		}

		case _virtual_couch_state_member_creating:
			if (g_xsession_manager.session_valid())
			{
				g_virtual_couch_xuids_valid = false;
				g_virtual_couch_state = _virtual_couch_state_member_established;
			}
			else
			{
				match_assert(THIS_FILE, 334, g_xsession_manager.failed());
				g_virtual_couch_state = _virtual_couch_state_ending;
			}
			break;

		case _virtual_couch_state_member_established:
			if (!network_life_cycle_squad_is_virtual_couch_host())
			{
				s_xsession_info const *session_info = NULL;
				long update_number;
				long local_peer_index;
				long player_count;
				dword player_valid_flags;
				s_network_session_player const *players;

				if (network_squad_session_get_xsession_info(&session_info) &&
					session_info != NULL &&
					csmemcmp(session_info, g_xsession_manager.get_session_info(), sizeof(s_xsession_info)) == 0 &&
					network_squad_session_get_membership(&update_number, &local_peer_index, NULL, NULL, NULL, NULL, &player_count, &player_valid_flags, &players))
				{
					if (!g_virtual_couch_xuids_valid || g_virtual_couch_membership_update_number != update_number)
					{
						t_xuid xuids[k_network_maximum_players_per_session];
						long xuid_count = 0;
						dword local_player_mask = 0;

						for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
						{
							if (TEST_FLAG(player_valid_flags, player_index))
							{
								SET_FLAG(local_player_mask, xuid_count, players[player_index].peer_index == local_peer_index);
								xuids[xuid_count] = *(t_xuid const *)&players[player_index].player_identifier;
								xuid_count++;
							}
						}

						g_xsession_manager.update_xuids(xuid_count, local_player_mask, xuids);
						g_virtual_couch_membership_update_number = update_number;
						g_virtual_couch_xuids_valid = true;
					}
				}
				else
				{
					g_virtual_couch_state = _virtual_couch_state_ending;
				}
			}
			else
			{
				g_virtual_couch_state = _virtual_couch_state_ending;
			}
			break;

		default:
			match_unreachable(THIS_FILE, 425);
			break;
		}
	}
}

/* ---------- private code */

static bool virtual_couch_available(
	void)
{
	long local_peer_index;
	long peer_count;
	s_network_session_peer const *peers;

	if (!network_squad_session_get_membership(NULL, &local_peer_index, NULL, NULL, &peer_count, &peers, NULL, NULL, NULL))
	{
		return false;
	}

	if (peers[local_peer_index].player_count == 0)
	{
		return false;
	}

	if (network_session_class_is_online(network_squad_session_get_session_class()) && !user_interface_guide_get()->has_multiplayer_privilege())
	{
		return false;
	}

	return true;
}
