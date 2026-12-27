/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/session/network_session.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\logic\\network_life_cycle.cpp"

#ifdef _XBOX
#define LOCAL_TRANSPORT_PLATFORM _transport_platform_xbox
#else
#define LOCAL_TRANSPORT_PLATFORM _transport_platform_pc
#endif

/* ---------- types */

struct s_network_life_cycle_globals
{
	bool initialized;
	c_network_message_gateway *message_gateway;
	c_network_observer *observer;
	c_network_session *squad_session;
	c_network_session *game_session;
};

/* ---------- prototypes */

static bool network_life_cycle_create_local_squad(long squad_session_class);

/* ---------- globals */

static s_network_life_cycle_globals life_cycle_globals;

/* ---------- public code */

bool network_life_cycle_initialize(c_network_message_gateway *message_gateway, c_network_observer *observer, c_network_session *squad_session, c_network_session *game_session)
{
	match_assert(THIS_FILE, 52, !life_cycle_globals.initialized);
	match_assert(THIS_FILE, 53, squad_session && game_session);

	life_cycle_globals.message_gateway = message_gateway;
	life_cycle_globals.observer = observer;
	life_cycle_globals.squad_session = squad_session;
	life_cycle_globals.game_session = game_session;
	life_cycle_globals.initialized = true;

	return life_cycle_globals.initialized;
}

void network_life_cycle_dispose()
{
	csmemset(&life_cycle_globals, 0, sizeof(life_cycle_globals));
}

bool network_life_cycle_hosting_system_link_session(c_network_session **session)
{
	bool result = false;

	match_assert(THIS_FILE, 80, life_cycle_globals.initialized);
	match_assert(THIS_FILE, 81, life_cycle_globals.squad_session);

	if (life_cycle_globals.squad_session->is_host() &&
		life_cycle_globals.squad_session->session_class() == _network_session_class_system_link)
	{
		if (session != NULL)
		{
			*session = life_cycle_globals.squad_session;
		}
		result = true;
	}

	return result;
}

bool network_life_cycle_in_live_advertisable_session(c_network_session **session)
{
	bool result = false;

	match_assert(THIS_FILE, 100, life_cycle_globals.initialized);
	match_assert(THIS_FILE, 101, life_cycle_globals.squad_session);

	if (life_cycle_globals.squad_session->established() &&
		life_cycle_globals.squad_session->session_class() == _network_session_class_xbox_live)
	{
		if (session != NULL)
		{
			*session = life_cycle_globals.squad_session;
		}
		result = true;
	}

	return result;
}

bool network_life_cycle_create_offline_squad()
{
	return network_life_cycle_create_local_squad(_network_session_class_offline);
}

bool network_life_cycle_create_system_link_squad()
{
	return network_life_cycle_create_local_squad(_network_session_class_system_link);
}

bool network_life_cycle_join_system_link_squad(long secure_key_flags, s_transport_secure_identifier const *session_id, s_transport_secure_key const *key, s_transport_secure_address const *remote_address)
{
	bool success = false;

	match_assert(THIS_FILE, 137, life_cycle_globals.initialized);
	match_assert(THIS_FILE, 138, life_cycle_globals.squad_session);
	match_assert(THIS_FILE, 139, session_id);
	match_assert(THIS_FILE, 140, key);
	match_assert(THIS_FILE, 141, remote_address);

	if (life_cycle_globals.squad_session->disconnected())
	{
		bool can_join = true;

		if (can_join &&
			life_cycle_globals.squad_session->join_remote_session(
				_network_session_class_system_link,
				0,
				secure_key_flags,
				session_id,
				key,
				remote_address))
		{
			success = true;
		}
		else
		{
			error(_error_silent, "network_life_cycle_join_system_link_squad: squad join attempt failed");
		}
	}
	else
	{
		error(_error_silent, "network_life_cycle_join_system_link_squad: squad already in state/mode %s/%s",
			life_cycle_globals.squad_session->get_state_string(),
			life_cycle_globals.squad_session->get_mode_string());
	}

	return success;
}

long network_life_cycle_get_squad_state()
{
	long squad_state = _network_squad_state_none;

	match_assert(THIS_FILE, 188, life_cycle_globals.initialized);
	match_assert(THIS_FILE, 189, life_cycle_globals.squad_session);

	if (!life_cycle_globals.squad_session->disconnected())
	{
		switch (life_cycle_globals.squad_session->current_local_state())
		{
		case _network_session_state_peer_joining:
			squad_state = _network_squad_state_joining;
			break;
		case _network_session_state_peer_join_abort:
		case _network_session_state_peer_leaving:
		case _network_session_state_host_disband:
		case _network_session_state_host_handoff_leave:
		case _network_session_state_election_failed:
			squad_state = _network_squad_state_leaving;
			break;
		case _network_session_state_peer_established:
		case _network_session_state_host_established:
		case _network_session_state_host_handoff_remain:
		case _network_session_state_host_reestablish:
		case _network_session_state_election:
			squad_state = _network_squad_state_established;
			break;
		default:
			match_unreachable(THIS_FILE, 219);
			break;
		}
	}

	return squad_state;
}

void network_life_cycle_leave_squad(bool graceful)
{
	match_assert(THIS_FILE, 230, life_cycle_globals.initialized);
	match_assert(THIS_FILE, 231, life_cycle_globals.squad_session);

	if (!life_cycle_globals.squad_session->disconnected())
	{
		if (graceful)
		{
			life_cycle_globals.squad_session->leave_session(false);
		}
		else
		{
			life_cycle_globals.squad_session->disconnect();
		}
	}
}

long network_life_cycle_add_local_user_to_squad(char controller_index, s_player_configuration const *player_configuration)
{
	long user_index = NONE;

	match_assert(THIS_FILE, 259, life_cycle_globals.initialized);
	match_assert(THIS_FILE, 260, life_cycle_globals.squad_session);
	match_assert(THIS_FILE, 261, controller_index>=0 && controller_index<k_number_of_controllers);

	if (life_cycle_globals.squad_session->established())
	{
		long user_player_indices[k_number_of_users];
		life_cycle_globals.squad_session->get_local_users(user_player_indices);

		for (long index = 0; index < k_number_of_users; index++)
		{
			if (user_player_indices[index] == NONE)
			{
				user_index = index;
				break;
			}
		}

		if (user_index != NONE)
		{
			if (life_cycle_globals.squad_session->request_player_add(user_index, player_configuration))
			{
			}
			else
			{
				error(_error_silent, "network_life_cycle_add_local_user_to_squad: couldn't add user #%d to squad", user_index);
				user_index = NONE;
			}
		}
		else
		{
			error(_error_silent, "network_life_cycle_add_local_user_to_squad: all local users are already in use");
		}
	}
	else
	{
		error(_error_silent, "network_life_cycle_add_local_user_to_squad: we are not in an established squad (state/mode %s/%s)",
			life_cycle_globals.squad_session->get_state_string(),
			life_cycle_globals.squad_session->get_mode_string());
	}

	return user_index;
}

/* ---------- private code */

static bool network_life_cycle_create_local_squad(long squad_session_class)
{
	bool created_squad = false;

	match_assert(THIS_FILE, 316, life_cycle_globals.initialized);
	match_assert(THIS_FILE, 317, life_cycle_globals.squad_session);
	match_assert(THIS_FILE, 318, squad_session_class>=0 && squad_session_class<k_network_session_class_count);

	if (life_cycle_globals.squad_session->disconnected())
	{
		if (life_cycle_globals.squad_session->create_session(squad_session_class, 0, LOCAL_TRANSPORT_PLATFORM))
		{
			created_squad = true;
		}
		else
		{
			error(_error_silent, "network_life_cycle_create_local_squad: squad creation failed");
		}
	}
	else
	{
		error(_error_silent, "network_life_cycle_create_local_squad: squad already in state/mode %s/%s",
			life_cycle_globals.squad_session->get_state_string(),
			life_cycle_globals.squad_session->get_mode_string());
	}

	return created_squad;
}
