#include "mcc/vista.h"

/* Finds a game for the user among the servers of the locator service: by the maps and game types that they played most, the connection, friends, favorites and the language. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "math/random_math.h"
#include "networking/logic/logic_matchmaking.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_search.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_time.h"
#include "networking/panorama/panorama.h"
#include "networking/panorama/panorama_favorites.h"
#include "networking/panorama/panorama_friends.h"
#include "networking/panorama/panorama_user_history.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\logic_matchmaking.cpp"

/* ---------- code */

void c_matchmaker::abort()
{
	NETWORK_EVENT(_network_event_level_message, ("matchmaking: aborting..."));

	if (matchmaker_in_progress())
	{
		if (m_status == _matchmaker_status_joining)
		{
			network_life_cycle_join_abort();
		}

		m_status = _matchmaker_status_aborted;
	}

	stop();
}

long c_matchmaker::update()
{
	if (m_state != NULL)
	{
		(this->*m_state)();
	}

	return m_status;
}

bool c_matchmaker::matchmaker_in_progress() const
{
	return m_status >= _matchmaker_status_first_in_progress && m_status <= _matchmaker_status_last_in_progress;
}

bool c_matchmaker::matchmaker_failed() const
{
	return m_status >= _matchmaker_status_first_failure && m_status <= _matchmaker_status_last_failure;
}

/* the best one first */

void c_matchmaker::stop()
{
	if (m_search_started)
	{
		network_search_stop();
		m_search_started = false;
	}

	m_state = NULL;
}

long c_matchmaker::get_status() const
{
	return m_status;
}

bool c_matchmaker::matchmaker_aborted() const
{
	return m_status == _matchmaker_status_aborted;
}

bool c_matchmaker::matchmaker_succeeded() const
{
	return m_status == _matchmaker_status_succeeded;
}
