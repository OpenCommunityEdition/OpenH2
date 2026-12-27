#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "life_cycle_manager.h"
#include "networking/logic/life_cycle/life_cycle_handler_matchmaking.h"
#include "networking/logic/logic_matchmaking.h"
#include "networking/network_event.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\life_cycle\\life_cycle_handler_matchmaking.cpp"

/* ---------- public code */

bool c_life_cycle_state_handler_matchmaking::begin()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_matchmaker &matchmaker = m_matchmaker;

	match_assert(THIS_FILE, 33, !matchmaker.matchmaker_in_progress());
	matchmaker.initialize();
	manager->request_state_change(_life_cycle_state_matchmaking, 0, NULL);

	return true;
}

void c_life_cycle_state_handler_matchmaking::abort()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_matchmaker &matchmaker = m_matchmaker;

	if (matchmaker.matchmaker_in_progress())
	{
		matchmaker.abort();
	}
	manager->request_state_change(_life_cycle_state_none, 0, NULL);
}

bool c_life_cycle_state_handler_matchmaking::update()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_matchmaker &matchmaker = m_matchmaker;

	if (matchmaker.matchmaker_failed() || matchmaker.matchmaker_aborted())
	{
		manager->request_state_change(_life_cycle_state_none, 0, NULL);
	}

	return handled;
}

void c_life_cycle_state_handler_matchmaking::initialize(
	c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = true;

	c_life_cycle_state_handler::initialize(manager, _life_cycle_state_matchmaking, requires_squad_session);
}

void c_life_cycle_state_handler_matchmaking::dispose()
{
	c_life_cycle_state_handler::dispose();
}

long c_life_cycle_state_handler_matchmaking::get_status() const
{
	return m_matchmaker.get_status();
}

bool c_life_cycle_state_handler_matchmaking::in_progress() const
{
	return m_matchmaker.matchmaker_in_progress();
}

bool c_life_cycle_state_handler_matchmaking::failed() const
{
	return m_matchmaker.matchmaker_failed();
}

bool c_life_cycle_state_handler_matchmaking::aborted() const
{
	return m_matchmaker.matchmaker_aborted();
}

bool c_life_cycle_state_handler_matchmaking::succeeded() const
{
	return m_matchmaker.matchmaker_succeeded();
}

long c_life_cycle_state_handler_matchmaking::update_matchmaker()
{
	return m_matchmaker.update();
}

void c_life_cycle_state_handler_matchmaking::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	match_assert(THIS_FILE, 102, entry_data_size==0);
	match_assert(THIS_FILE, 103, entry_data==NULL);
	c_life_cycle_state_handler::enter(from, 0, NULL);

	c_matchmaker &matchmaker = m_matchmaker;
	if (matchmaker.matchmaker_in_progress())
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:join: enter matchmaking state from '%s', matchmaking already in progress", from->get_state_string()));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:join: enter matchmaking state from '%s', starting new matchmaking attempt", from->get_state_string()));
		matchmaker.start();
	}
}

void c_life_cycle_state_handler_matchmaking::exit(
	c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);

	c_matchmaker &matchmaker = m_matchmaker;
	if (matchmaker.matchmaker_in_progress())
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:join: exit matchmaking state to '%s', matchmaking still in progress", to->get_state_string()));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:join: exit matchmaking state to '%s', matchmaking ended with status %u", to->get_state_string(), matchmaker.get_status()));
	}
}
