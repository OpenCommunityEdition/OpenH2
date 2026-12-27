/* ---------- headers */

#include "cseries/cseries.h"
#include "game/multiplayer_game_hopper.h"
#include "game/multiplayer_game_hopper_file.h"
#include "networking/logic/life_cycle/life_cycle_handler_in_game.h"
#include "networking/logic/life_cycle/life_cycle_handler_in_match.h"
#include "networking/logic/life_cycle/life_cycle_handler_joining.h"
#include "networking/logic/life_cycle/life_cycle_handler_matchmaking.h"
#include "networking/logic/life_cycle/life_cycle_handler_none.h"
#include "networking/logic/life_cycle/life_cycle_handler_post_game.h"
#include "networking/logic/life_cycle/life_cycle_handler_post_match.h"
#include "networking/logic/life_cycle/life_cycle_handler_pre_game.h"
#include "networking/logic/life_cycle/life_cycle_handler_start_game.h"
#include "networking/logic/life_cycle/life_cycle_handler_start_match.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/logic/logic_group_session.h"
#include "networking/logic/logic_matchmaking_advertisement.h"
#include "networking/logic/network_leaderboard.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_manager.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\network_life_cycle.cpp"

/* ---------- types */

struct s_network_life_cycle_globals
{
	bool initialized;
	c_life_cycle_state_manager state_manager;
	c_life_cycle_state_handler_none state_handler_none;
	c_life_cycle_state_handler_pre_game state_handler_pre_game;
	c_life_cycle_state_handler_start_game state_handler_start_game;
	c_life_cycle_state_handler_in_game state_handler_in_game;
	c_life_cycle_state_handler_post_game state_handler_post_game;
	c_life_cycle_state_handler_joining state_handler_joining;
	c_life_cycle_state_handler_matchmaking state_handler_matchmaking;
	c_life_cycle_state_handler_start_match state_handler_start_match;
	c_life_cycle_state_handler_in_match state_handler_in_match;
	c_life_cycle_state_handler_post_match state_handler_post_match;
	c_group_session_request_handler group_session_request_handler;
};

/* ---------- globals */

static s_network_life_cycle_globals life_cycle_globals;

/* ---------- prototypes */

static bool network_life_cycle_create_local_squad(long squad_session_class, s_transport_secure_identifier const *session_id, s_transport_secure_key const *key);
static void network_life_cycle_arbitration_forfeit();
static void network_life_cycle_arbitration_forfeit_session(c_network_session *session);
static void network_life_cycle_arbitration_update();

/* ---------- code */

bool network_life_cycle_initialize(
	c_network_message_gateway *message_gateway,
	c_network_observer *observer,
	c_network_session_manager *session_manager,
	c_network_session *squad_session_one,
	c_network_session *squad_session_two,
	c_network_session *group_session)
{
	match_assert(THIS_FILE, 86, !life_cycle_globals.initialized);
	match_assert(THIS_FILE, 87, squad_session_one && squad_session_two && group_session);

	life_cycle_globals.group_session_request_handler.initialize(group_session);
	life_cycle_globals.state_manager.initialize(
		message_gateway,
		observer,
		session_manager,
		squad_session_one,
		squad_session_two,
		group_session,
		&life_cycle_globals.group_session_request_handler);
	life_cycle_globals.state_handler_none.initialize(&life_cycle_globals.state_manager);
	life_cycle_globals.state_handler_pre_game.initialize(&life_cycle_globals.state_manager, &life_cycle_globals.state_handler_matchmaking);
	life_cycle_globals.state_handler_start_game.initialize(&life_cycle_globals.state_manager);
	life_cycle_globals.state_handler_in_game.initialize(&life_cycle_globals.state_manager);
	life_cycle_globals.state_handler_post_game.initialize(&life_cycle_globals.state_manager);
	life_cycle_globals.state_handler_joining.initialize(&life_cycle_globals.state_manager);
	life_cycle_globals.state_handler_matchmaking.initialize(&life_cycle_globals.state_manager);
	life_cycle_globals.state_handler_start_match.initialize(&life_cycle_globals.state_manager);
	life_cycle_globals.state_handler_in_match.initialize(&life_cycle_globals.state_manager);
	life_cycle_globals.state_handler_post_match.initialize(&life_cycle_globals.state_manager);
	logic_matchmaking_advertisement_initialize(&life_cycle_globals.state_manager, &life_cycle_globals.state_handler_matchmaking);
	life_cycle_globals.initialized = true;

	return life_cycle_globals.initialized;
}

void network_life_cycle_dispose()
{
	logic_matchmaking_advertisement_dispose();
	life_cycle_globals.state_handler_none.dispose();
	life_cycle_globals.state_handler_pre_game.dispose();
	life_cycle_globals.state_handler_start_game.dispose();
	life_cycle_globals.state_handler_in_game.dispose();
	life_cycle_globals.state_handler_post_game.dispose();
	life_cycle_globals.state_handler_joining.dispose();
	life_cycle_globals.state_handler_matchmaking.dispose();
	life_cycle_globals.state_handler_start_match.dispose();
	life_cycle_globals.state_handler_in_match.dispose();
	life_cycle_globals.state_handler_post_match.dispose();
	life_cycle_globals.state_manager.dispose();
	life_cycle_globals.group_session_request_handler.dispose();
	life_cycle_globals.initialized = false;
}

bool network_life_cycle_create_offline_squad()
{
	return network_life_cycle_create_local_squad(_network_session_class_offline, NULL, NULL);
}

bool network_life_cycle_create_system_link_squad()
{
	return network_life_cycle_create_local_squad(_network_session_class_system_link, NULL, NULL);
}

bool network_life_cycle_create_xbox_live_squad(
	s_transport_secure_identifier const *session_id,
	s_transport_secure_key const *key)
{
	return network_life_cycle_create_local_squad(_network_session_class_xbox_live, session_id, key);
}

void network_life_cycle_join_online_friend(
	_XONLINE_FRIEND const *online_friend,
	long local_player_count,
	s_player_identifier const *local_players,
	bool joining_via_invite)
{
	network_life_cycle_arbitration_forfeit();
	life_cycle_globals.state_handler_joining.join_online_friend(online_friend, local_player_count, local_players, joining_via_invite);
}

void network_life_cycle_join_game(
	s_network_squad_status_data const *squad_status,
	long local_player_count,
	s_player_identifier const *local_players)
{
	network_life_cycle_arbitration_forfeit();
	life_cycle_globals.state_handler_joining.join_game(squad_status, local_player_count, local_players);
}

bool network_life_cycle_is_join_in_progress()
{
	bool result = false;

	if (life_cycle_globals.initialized &&
		life_cycle_globals.state_manager.get_current_state() == _life_cycle_state_joining)
	{
		result = true;
	}

	return result;
}

e_life_cycle_join_result network_life_cycle_join_result()
{
	return life_cycle_globals.state_handler_joining.get_join_result();
}

void network_life_cycle_join_abort()
{
	if (network_life_cycle_is_join_in_progress())
	{
		life_cycle_globals.state_handler_joining.join_abort();
	}
}

e_life_cycle_state network_life_cycle_get_state()
{
	e_life_cycle_state life_cycle_state = _life_cycle_state_none;

	if (life_cycle_globals.initialized)
	{
		life_cycle_state = life_cycle_globals.state_manager.get_current_state();
	}

	return life_cycle_state;
}

bool network_life_cycle_matchmaking_is_in_progress()
{
	bool matchmaking_in_progress = false;
	e_life_cycle_state life_cycle_state = network_life_cycle_get_state();

	if (life_cycle_state == _life_cycle_state_matchmaking ||
		life_cycle_state == _life_cycle_state_start_match ||
		life_cycle_state == _life_cycle_state_in_match ||
		life_cycle_state == _life_cycle_state_post_match)
	{
		matchmaking_in_progress = true;
	}

	return matchmaking_in_progress;
}

bool network_life_cycle_game_is_in_progress()
{
	bool game_in_progress = false;
	e_life_cycle_state life_cycle_state = network_life_cycle_get_state();

	if (life_cycle_state == _life_cycle_state_in_game || life_cycle_state == _life_cycle_state_in_match)
	{
		game_in_progress = true;
	}

	return game_in_progress;
}

long network_life_cycle_time_since_last_match_played()
{
	long result = NONE;

	if (life_cycle_globals.initialized)
	{
		result = life_cycle_globals.state_handler_in_match.time_since_last_match_finished();
	}

	return result;
}

long network_life_cycle_time_since_match_started()
{
	long result = NONE;

	if (life_cycle_globals.initialized &&
		life_cycle_globals.state_manager.get_current_state() == _life_cycle_state_in_match)
	{
		result = life_cycle_globals.state_handler_in_match.time_since_match_started();
	}

	return result;
}

bool network_life_cycle_squad_is_leader()
{
	bool result = false;
	c_network_session *squad_session = NULL;

	if (network_life_cycle_in_squad_session(&squad_session))
	{
		match_assert(THIS_FILE, 298, squad_session);
		result = squad_session->is_leader();
	}

	return result;
}

bool network_life_cycle_squad_exists()
{
	bool result = false;

	if (life_cycle_globals.initialized)
	{
		c_network_session *squad_session = life_cycle_globals.state_manager.get_active_squad_session();
		if (!squad_session->disconnected() && !squad_session->leaving_session())
		{
			result = true;
		}
	}

	return result;
}

void network_life_cycle_leave_squad(bool immediate)
{
	match_assert(THIS_FILE, 325, life_cycle_globals.initialized);

	c_network_session *squad_session = life_cycle_globals.state_manager.get_active_squad_session();
	if (!squad_session->disconnected())
	{
		NETWORK_EVENT(_network_event_level_message, ("lifecycle: LEAVE-SQUAD (%s)", immediate ? "immediate" : "graceful"));
		network_life_cycle_arbitration_forfeit_session(squad_session);
		if (immediate)
		{
			squad_session->disconnect();
		}
		else
		{
			squad_session->leave_session();
		}
	}
}

void network_life_cycle_leave_group(bool immediate)
{
	match_assert(THIS_FILE, 356, life_cycle_globals.initialized);

	c_network_session *group_session = life_cycle_globals.state_manager.get_group_session();
	if (!group_session->disconnected())
	{
		NETWORK_EVENT(_network_event_level_message, ("lifecycle: LEAVE-GROUP (%s)", immediate ? "immediate" : "graceful"));
		network_life_cycle_arbitration_forfeit_session(group_session);
		if (immediate)
		{
			group_session->disconnect();
		}
		else
		{
			group_session->leave_session();
		}
	}
}

void network_life_cycle_end()
{
	network_life_cycle_leave_group(true);
	network_life_cycle_leave_squad(true);
	life_cycle_globals.state_manager.reset();
}

bool network_life_cycle_squad_is_offline()
{
	bool offline = false;

	match_assert(THIS_FILE, 403, life_cycle_globals.initialized);

	{
		c_network_session *squad_session = life_cycle_globals.state_manager.get_active_squad_session();
		offline = squad_session->established() && squad_session->session_class() == _network_session_class_offline;
	}

	return offline;
}

bool network_life_cycle_initiate_matchmaking()
{
	bool result = false;

	network_life_cycle_arbitration_forfeit();

	{
		c_network_session *group_session;
		if (network_life_cycle_in_group_session(&group_session))
		{
			NETWORK_EVENT(_network_event_level_message, (
				"logic:matchmaking: initiate_matchmaking: tearing down existing group session (mode %d/%s)",
				group_session->session_mode(),
				group_session->get_mode_string()));
			group_session->disconnect();
		}

		match_assert(THIS_FILE, 439, !network_life_cycle_in_group_session(&group_session));

		c_network_session *squad_session;
		if (network_life_cycle_in_squad_session(&squad_session))
		{
			if (squad_session->established() && squad_session->session_class() == _network_session_class_xbox_live)
			{
				if (squad_session->is_leader())
				{
					if (squad_session->session_mode() == _network_session_mode_idle)
					{
						e_network_game_hopper hopper = squad_session->get_hopper();
						e_network_squad_can_play_in_hopper_result hopper_result = network_squad_can_play_in_hopper(squad_session, hopper);
						if (hopper_result == _network_squad_can_play_in_hopper_result_success)
						{
							NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: initiate_matchmaking successfully, hopper %d", hopper));
							life_cycle_globals.state_handler_matchmaking.begin();
							result = true;
						}
						else
						{
							NETWORK_EVENT(_network_event_level_warning, (
								"logic:matchmaking: initiate_matchmaking: failed, squad is unable to play in hopper %d (can_play_in_hopper result: %d/%s)",
								hopper,
								hopper_result,
								network_squad_can_play_in_hopper_string(hopper_result)));
						}
					}
					else
					{
						NETWORK_EVENT(_network_event_level_warning, (
							"logic:matchmaking: initiate_matchmaking: failed, squad session is not idle (mode %d/%s)",
							squad_session->session_mode(),
							squad_session->get_mode_string()));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("logic:matchmaking: initiate_matchmaking: failed, not leader of squad session"));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"logic:matchmaking: initiate_matchmaking: failed, squad session is not established on xbox live (class %d/%s mode %d/%s)",
					squad_session->session_class(),
					c_network_session::get_class_string(squad_session->session_class()),
					squad_session->session_mode(),
					squad_session->get_mode_string()));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("logic:matchmaking: initiate_matchmaking: failed, not in squad session"));
		}
	}

	return result;
}

bool network_life_cycle_get_matchmaking_gathering_player_info(
	long *player_count,
	long *maximum_player_count,
	long *minimum_player_count)
{
	bool result = false;

	if (network_life_cycle_get_matchmaking_result() == _life_cycle_matchmaking_result_in_progress)
	{
		e_life_cycle_matchmaking_progress progress = network_life_cycle_get_matchmaking_progress();
		if (progress == _life_cycle_matchmaking_progress_gathering || progress == _life_cycle_matchmaking_progress_arbitrating)
		{
			result = life_cycle_globals.state_handler_matchmaking.get_gathering_player_info(player_count, maximum_player_count, minimum_player_count);
		}
	}

	return result;
}

e_life_cycle_matchmaking_result network_life_cycle_get_matchmaking_result()
{
	e_life_cycle_matchmaking_result result = _life_cycle_matchmaking_result_unknown_failure;

	match_assert(THIS_FILE, 519, life_cycle_globals.initialized);

	result = life_cycle_globals.state_handler_matchmaking.get_result();
	if (result == _life_cycle_matchmaking_result_success)
	{
		result = life_cycle_globals.state_handler_start_match.get_result();
	}

	return result;
}

e_life_cycle_matchmaking_result network_life_cycle_get_matchmaking_result_for_display()
{
	e_life_cycle_matchmaking_result result = _life_cycle_matchmaking_result_unknown_failure;
	c_network_session *squad_session = life_cycle_globals.state_manager.get_active_squad_session();

	if (squad_session->established())
	{
		result = squad_session->get_matchmaking_result();
	}

	return result;
}

void network_life_cycle_clear_matchmaking_result()
{
	c_network_session *squad_session = life_cycle_globals.state_manager.get_active_squad_session();

	if (squad_session->established() && squad_session->is_leader())
	{
		squad_session->leader_request_parameters_clear_matchmaking_result();
	}
}

c_network_matchmaking_state const *network_life_cycle_get_matchmaking_state()
{
	c_network_matchmaking_state const *matchmaking_state = NULL;
	c_network_session *squad_session = life_cycle_globals.state_manager.get_active_squad_session();
	c_network_session *group_session = life_cycle_globals.state_manager.get_group_session();

	if (squad_session->established())
	{
		switch (squad_session->session_mode())
		{
		case _network_session_mode_matchmaking_start:
		case _network_session_mode_matchmaking_searching:
		case _network_session_mode_matchmaking_joining:
		case _network_session_mode_matchmaking_waiting:
		case _network_session_mode_matchmaking_creating:
			matchmaking_state = squad_session->get_matchmaking_state();
			break;
		case _network_session_mode_matchmaking_gathering:
		case _network_session_mode_matchmaking_ready:
		case _network_session_mode_matchmaking_slave:
			matchmaking_state = group_session->get_matchmaking_state();
			break;
		}
	}

	return matchmaking_state;
}

e_life_cycle_matchmaking_progress network_life_cycle_get_matchmaking_progress()
{
	e_life_cycle_matchmaking_progress result = _life_cycle_matchmaking_progress_none;

	match_assert(THIS_FILE, 597, life_cycle_globals.initialized);

	switch (life_cycle_globals.state_manager.get_current_state())
	{
	case _life_cycle_state_start_match:
		result = _life_cycle_matchmaking_progress_starting;
		break;
	case _life_cycle_state_matchmaking:
		result = life_cycle_globals.state_handler_matchmaking.get_progress();
		break;
	}

	return result;
}

long network_life_cycle_get_matchmaking_countdown()
{
	long result = NONE;

	match_assert(THIS_FILE, 620, life_cycle_globals.initialized);

	if (life_cycle_globals.state_manager.get_current_state() == _life_cycle_state_start_match)
	{
		result = life_cycle_globals.state_handler_start_match.get_countdown_timer();
	}

	return result;
}

void network_life_cycle_abort_matchmaking()
{
	match_assert(THIS_FILE, 638, life_cycle_globals.initialized);

	if (life_cycle_globals.state_manager.get_current_state() == _life_cycle_state_matchmaking)
	{
		network_life_cycle_arbitration_forfeit();
		life_cycle_globals.state_handler_matchmaking.abort();
	}
	else if (life_cycle_globals.state_manager.get_current_state() == _life_cycle_state_start_match)
	{
		NETWORK_EVENT(_network_event_level_warning, ("logic:matchmaking: attempt to abort matchmaking when in start match state, ignoring abort attempt"));
	}
}

bool network_life_cycle_set_pre_game_state()
{
	bool pre_game_state_set = false;

	match_assert(THIS_FILE, 660, life_cycle_globals.initialized);

	if (life_cycle_globals.state_manager.get_current_state() != _life_cycle_state_none)
	{
		if (life_cycle_globals.state_manager.get_current_state() != _life_cycle_state_pre_game)
		{
			c_network_session *session = life_cycle_globals.state_manager.get_active_squad_session();
			if (session->is_leader() && session->leader_request_mode_transition(_network_session_mode_idle))
			{
				pre_game_state_set = true;
			}
		}
		else
		{
			pre_game_state_set = true;
		}
	}

	return pre_game_state_set;
}

bool network_life_cycle_in_squad_session(c_network_session **session)
{
	bool in_squad_session = false;

	if (life_cycle_globals.initialized)
	{
		c_network_session *squad_session = life_cycle_globals.state_manager.get_active_squad_session();
		if (!squad_session->disconnected())
		{
			if (session != NULL)
			{
				*session = squad_session;
			}
			in_squad_session = true;
		}
	}

	return in_squad_session;
}

bool network_life_cycle_in_target_squad_session(c_network_session **session)
{
	bool result = false;

	if (life_cycle_globals.initialized)
	{
		c_network_session *squad_session = life_cycle_globals.state_manager.get_target_squad_session();
		if (!squad_session->disconnected())
		{
			if (session != NULL)
			{
				*session = squad_session;
			}
			result = true;
		}
	}

	return result;
}

bool network_life_cycle_in_group_session(c_network_session **session)
{
	bool in_group_session = false;

	if (life_cycle_globals.initialized)
	{
		c_network_session *group_session = life_cycle_globals.state_manager.get_group_session();
		if (!group_session->disconnected())
		{
			if (session != NULL)
			{
				*session = group_session;
			}
			in_group_session = true;
		}
	}

	return in_group_session;
}

bool network_life_cycle_get_interactive_session(c_network_session **session)
{
	bool result = false;
	e_life_cycle_state state = network_life_cycle_get_state();

	switch (state)
	{
	case _life_cycle_state_pre_game:
	case _life_cycle_state_start_game:
	case _life_cycle_state_in_game:
	case _life_cycle_state_post_game:
	case _life_cycle_state_joining:
		result = network_life_cycle_in_squad_session(session);
		break;
	case _life_cycle_state_matchmaking:
		{
			e_network_game_hopper hopper = network_squad_session_get_hopper();
			result = network_life_cycle_in_squad_session(session);
			if (hopper != _network_game_hopper_none)
			{
				c_hopper_configuration const *hopper_config = multiplayer_game_hoppers_get_hopper_configuration(hopper);
				if (hopper_config != NULL && !hopper_config->is_ranked())
				{
					c_network_session *group_session;
					if (network_life_cycle_in_group_session(&group_session))
					{
						result = true;
						if (session != NULL)
						{
							*session = group_session;
						}
					}
				}
			}
		}
		break;
	case _life_cycle_state_start_match:
	case _life_cycle_state_in_match:
	case _life_cycle_state_post_match:
		result = network_life_cycle_in_group_session(session);
		break;
	}

	return result;
}

bool network_life_cycle_in_game_session(c_network_session **session)
{
	bool result = network_life_cycle_in_group_session(session);

	if (!result)
	{
		result = network_life_cycle_in_squad_session(session);
	}

	return result;
}

bool network_life_cycle_in_session(c_network_session **session)
{
	bool in_session = false;

	switch (network_life_cycle_get_state())
	{
	case _life_cycle_state_pre_game:
	case _life_cycle_state_start_game:
	case _life_cycle_state_in_game:
	case _life_cycle_state_post_game:
	case _life_cycle_state_joining:
	case _life_cycle_state_matchmaking:
		in_session = network_life_cycle_in_squad_session(session);
		break;
	case _life_cycle_state_start_match:
	case _life_cycle_state_in_match:
	case _life_cycle_state_post_match:
		in_session = network_life_cycle_in_group_session(session);
		break;
	}

	return in_session;
}

bool network_life_cycle_in_live_advertisable_session(c_network_session **session)
{
	bool result = false;

	if (life_cycle_globals.initialized)
	{
		c_network_session *squad_session = life_cycle_globals.state_manager.get_active_squad_session();
		if (squad_session->established() && squad_session->session_class() == _network_session_class_xbox_live)
		{
			if (session != NULL)
			{
				*session = squad_session;
			}
			result = true;
		}
	}

	return result;
}

bool network_life_cycle_in_system_link_advertisable_session(c_network_session **session)
{
	bool advertise_session = false;

	if (life_cycle_globals.initialized)
	{
		c_network_session *squad_session = life_cycle_globals.state_manager.get_active_squad_session();
		if (squad_session->is_host() && squad_session->session_class() == _network_session_class_system_link)
		{
			if (session != NULL)
			{
				*session = squad_session;
			}
			advertise_session = true;
		}
	}

	return advertise_session;
}

bool network_life_cycle_get_observer(c_network_observer **observer)
{
	bool success = false;

	if (life_cycle_globals.initialized)
	{
		match_assert(THIS_FILE, 912, observer);
		*observer = life_cycle_globals.state_manager.get_observer();
		success = true;
	}

	return success;
}

static bool network_life_cycle_create_local_squad(
	long squad_session_class,
	s_transport_secure_identifier const *session_id,
	s_transport_secure_key const *key)
{
	bool created_squad = false;

	match_assert(THIS_FILE, 930, life_cycle_globals.initialized);
	match_assert(THIS_FILE, 931, squad_session_class>=0 && squad_session_class<k_network_session_class_count);

	{
		c_network_session *squad_session = life_cycle_globals.state_manager.get_active_squad_session();
		if (squad_session->disconnected())
		{
			s_transport_secure_nonce nonce;
			csmemset(&nonce, 0, sizeof(nonce));
			if (squad_session->create_session(squad_session_class, _transport_platform_xbox, session_id, key, 0, NULL, NULL, &nonce, 0))
			{
				created_squad = true;
				network_session_update_properties(squad_session);
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("logic:create: squad creation failed"));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"logic:create: can't create, squad already in state/mode %s/%s",
				squad_session->get_state_string(),
				squad_session->get_mode_string()));
		}
	}

	return created_squad;
}

static void network_life_cycle_arbitration_forfeit()
{
	s_transport_secure_identifier const *session_id = network_leaderboard_get_arbitrated_session_id();
	if (session_id != NULL)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"logic: [%s] forfeiting arbitrated session due to life cycle action",
			transport_secure_identifier_get_string(session_id)));
		network_leaderboard_abort_arbitration(true);
	}
}

static void network_life_cycle_arbitration_forfeit_session(c_network_session *session)
{
	s_transport_secure_identifier const *session_id = network_leaderboard_get_arbitrated_session_id();
	match_assert(THIS_FILE, 1015, session);

	if (session_id != NULL && csmemcmp(session_id, session->get_session_id(), sizeof(s_transport_secure_identifier)) == 0)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"lifecycle: [%s] voluntarily quitting arbitrated session",
			transport_secure_identifier_get_string(session_id)));
		network_leaderboard_abort_arbitration(true);
	}
}

void network_life_cycle_update()
{
	if (life_cycle_globals.initialized)
	{
		life_cycle_globals.state_manager.update();
		logic_matchmaking_advertisement_update();
		network_life_cycle_arbitration_update();
	}
}

static void network_life_cycle_arbitration_update()
{
	s_transport_secure_identifier const *session_id = network_leaderboard_get_arbitrated_session_id();
	if (session_id != NULL)
	{
		c_network_session_manager *session_manager = life_cycle_globals.state_manager.get_session_manager();
		c_network_session *session = session_manager->get_session(session_id);
		if (session != NULL)
		{
			match_assert(THIS_FILE, 979, !session->disconnected());
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"logic: [%s] arbitrated session no longer exists, aborting arbitration",
				transport_secure_identifier_get_string(session_id)));
			network_leaderboard_abort_arbitration(false);
		}
	}
}
