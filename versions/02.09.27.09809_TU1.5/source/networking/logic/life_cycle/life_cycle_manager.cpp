/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_networking.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/logic/logic_group_session.h"
#include "networking/network_event.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\life_cycle\\life_cycle_manager.cpp"

/* ---------- public code */

void c_life_cycle_state_manager::initialize(
	c_network_message_gateway *message_gateway,
	c_network_observer *observer,
	c_network_session_manager *session_manager,
	c_network_session *squad_session_one,
	c_network_session *squad_session_two,
	c_network_session *group_session,
	c_group_session_request_handler *group_session_request_handler)
{
	csmemset(m_handlers, 0, sizeof(m_handlers));
	m_current_state = _life_cycle_state_none;
	m_message_gateway = message_gateway;
	m_observer = observer;
	m_session_manager = session_manager;
	m_active_squad_session = squad_session_one;
	m_target_squad_session = squad_session_two;
	m_group_session = group_session;
	m_group_session_request_handler = group_session_request_handler;
	m_update_active = false;
	m_state_change_active = false;
	m_pending_state_change = false;
}

void c_life_cycle_state_manager::dispose()
{
}

void c_life_cycle_state_manager::update()
{
	bool update_for_transition = false;

	match_assert(THIS_FILE, 51, !m_update_active);
	m_group_session_request_handler->update();

	do
	{
		if (m_pending_state_change)
		{
			m_pending_state_change = false;
			set_current_state(
				m_pending_state,
				m_pending_state_change_entry_data_size,
				m_pending_state_change_entry_data_size > 0 ? m_pending_state_change_entry_data : NULL);
			update_for_transition = true;
		}
		else
		{
			m_update_active = true;
			update_for_transition = get_current_state_handler()->update();
			m_update_active = false;
		}
	}
	while (update_for_transition || m_pending_state_change);

	match_assert(THIS_FILE, 72, !m_update_active);
	match_assert(THIS_FILE, 73, !m_pending_state_change);
}

void c_life_cycle_state_manager::reset()
{
	m_state_change_active = false;
	m_update_active = false;
	set_current_state(_life_cycle_state_none, 0, NULL);
}

void c_life_cycle_state_manager::request_state_change(
	e_life_cycle_state state,
	long entry_data_size,
	void *entry_data)
{
	match_assert(THIS_FILE, 95, entry_data_size<=k_maximum_state_change_entry_data_size);
	m_pending_state_change = true;
	m_pending_state = state;
	m_pending_state_change_entry_data_size = entry_data_size;
	csmemset(m_pending_state_change_entry_data, 0, sizeof(m_pending_state_change_entry_data));
	if (m_pending_state_change_entry_data_size > 0)
	{
		match_assert(THIS_FILE, 103, entry_data!=NULL);
		csmemcpy(m_pending_state_change_entry_data, entry_data, m_pending_state_change_entry_data_size);
	}
}

void c_life_cycle_state_manager::set_current_state(
	e_life_cycle_state state,
	long entry_data_size,
	void *entry_data)
{
	match_assert(THIS_FILE, 113, !m_update_active);
	match_assert(THIS_FILE, 114, !m_state_change_active);
	match_assert(THIS_FILE, 115, (entry_data_size==0&&entry_data==NULL)||(entry_data_size>0&&entry_data!=NULL));

	m_state_change_active = true;
	if (m_current_state != state)
	{
		match_assert(THIS_FILE, 124, state>=0&&state<k_life_cycle_state_count);
		c_life_cycle_state_handler *from_handler = m_handlers[get_current_state()];
		c_life_cycle_state_handler *to_handler = m_handlers[state];
		match_assert(THIS_FILE, 129, from_handler!=NULL);
		match_assert(THIS_FILE, 130, to_handler!=NULL);
		from_handler->exit(to_handler);
		m_current_state = state;
		to_handler->enter(from_handler, entry_data_size, entry_data);
	}
	m_state_change_active = false;
}

c_life_cycle_state_handler *c_life_cycle_state_manager::get_current_state_handler() const
{
	match_assert(THIS_FILE, 143, m_handlers[get_current_state()]!=NULL);
	return m_handlers[get_current_state()];
}

void c_life_cycle_state_manager::register_state_handler(
	e_life_cycle_state state,
	c_life_cycle_state_handler *handler)
{
	match_assert(THIS_FILE, 151, m_handlers[state]==NULL);
	m_handlers[state] = handler;
}

void c_life_cycle_state_manager::deregister_state_handler(
	e_life_cycle_state state,
	c_life_cycle_state_handler *handler)
{
	match_assert(THIS_FILE, 159, m_handlers[state]==handler);
	m_handlers[state] = NULL;
}

void c_life_cycle_state_handler::initialize(
	c_life_cycle_state_manager *manager,
	e_life_cycle_state state,
	bool requires_squad_session,
	bool requires_group_session)
{
	m_manager = manager;
	m_state = state;
	m_requires_squad_session = requires_squad_session;
	m_requires_group_session = requires_group_session;
	m_manager->register_state_handler(state, this);
}

void c_life_cycle_state_handler::dispose()
{
	m_manager->deregister_state_handler(m_state, this);
	m_manager = NULL;
}

void c_life_cycle_state_handler::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	NETWORK_EVENT(_network_event_level_message, ("logic:life-cycle: entering state %s", get_state_string()));
	match_assert(THIS_FILE, 190, entry_data_size==0);
	match_assert(THIS_FILE, 191, entry_data==NULL);
	if (!m_requires_group_session)
	{
		c_network_session *group_session = m_manager->get_group_session();
		if (!group_session->disconnected() && !group_session->leaving_session())
		{
			NETWORK_EVENT(_network_event_level_message, ("logic:life-cycle: entering state %s which does not require a group, leaving", get_state_string()));
			group_session->leave_session();
		}
	}
}

void c_life_cycle_state_handler::exit(
	c_life_cycle_state_handler *to)
{
	NETWORK_EVENT(_network_event_level_message, ("logic:life-cycle: exiting state %s", get_state_string()));
}

bool c_life_cycle_state_handler::update()
{
	bool result = false;
	c_network_session *group_session = m_manager->get_group_session();
	c_network_session *squad_session = m_manager->get_active_squad_session();

	if (group_session->dead())
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: found group session dead, reason '%s'", group_session->get_death_reason_string()));
		if (group_session->death_reason() == _network_session_death_reason_booted)
		{
			user_interface_networking_set_xbox_booted_from_session(true);
		}
		group_session->leave_session();
		squad_session->leave_session();
	}

	if (squad_session->dead())
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: found squad session dead, reason '%s'", squad_session->get_death_reason_string()));
		if (squad_session->death_reason() == _network_session_death_reason_booted)
		{
			user_interface_networking_set_xbox_booted_from_session(true);
		}
		group_session->leave_session();
		squad_session->leave_session();
	}

	if (m_requires_group_session)
	{
		if (group_session->disconnected())
		{
			NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: disconnected from group session in life-cycle state requiring group, going to pre-game"));
			m_manager->request_state_change(_life_cycle_state_pre_game, 0, NULL);
		}
		else if (group_session->leaving_session())
		{
			NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: leaving group session in life-cycle state requiring group, going to pre-game"));
			m_manager->request_state_change(_life_cycle_state_pre_game, 0, NULL);
		}
	}
	else if (!group_session->disconnected() && !group_session->leaving_session() && m_state != _life_cycle_state_joining)
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:life-cycle: in state %s which does not require a group, leaving", get_state_string()));
		group_session->leave_session();
		result = true;
	}

	if (m_requires_squad_session)
	{
		if (squad_session->disconnected() || squad_session->leaving_session())
		{
			m_manager->request_state_change(_life_cycle_state_none, 0, NULL);
		}
	}

	return result;
}

bool c_life_cycle_state_handler::is_map_precached(
	c_network_session *session,
	dword *out_peer_not_precached_mask)
{
	bool map_is_precached = true;
	s_network_session_membership const *session_membership = session->get_session_membership(NULL, NULL);
	dword peer_not_precached_mask = 0;

	for (long peer_index = 0; peer_index < session_membership->peer_count; peer_index++)
	{
		switch (session_membership->peers[peer_index].properties.peer_map_status)
		{
		case _network_session_map_status_none:
		case _network_session_map_status_failed:
		case _network_session_map_status_precaching:
			SET_FLAG(peer_not_precached_mask, peer_index, true);
			map_is_precached = false;
			break;

		case _network_session_map_status_precached:
		case _network_session_map_status_loaded:
			break;

		default:
			match_unreachable(THIS_FILE, 313);
			break;
		}
	}

	if (out_peer_not_precached_mask != NULL)
	{
		*out_peer_not_precached_mask = peer_not_precached_mask;
	}

	return map_is_precached;
}
