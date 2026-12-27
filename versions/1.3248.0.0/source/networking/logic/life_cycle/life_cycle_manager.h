#ifndef __LIFE_CYCLE_MANAGER_H__
#define __LIFE_CYCLE_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_game_definitions.h"

/* ---------- constants */

enum
{
	k_maximum_state_change_entry_data_size = 4
};

extern void (*h2a2_on_disconect)(long reason);

/* ---------- forward declarations */

class c_life_cycle_state_handler;
class c_network_message_gateway;
class c_network_observer;
class c_network_session;
class c_network_session_manager;

/* ---------- types */

class c_life_cycle_state_manager
{
	// MCC registers its between-game handler as state seven.
	enum { k_life_cycle_state_count = ::k_life_cycle_state_count + 1 };

public:
	void initialize(
		c_network_message_gateway *message_gateway,
		c_network_observer *observer,
		c_network_session_manager *session_manager,
		c_network_session *squad_session_one,
		c_network_session *squad_session_two);
	void dispose();
	void update();
	void terminate();
	void request_state_change(e_life_cycle_state state, long entry_data_size, void *entry_data);
	c_life_cycle_state_handler *get_current_state_handler() const;
	void register_state_handler(e_life_cycle_state state, c_life_cycle_state_handler *handler);
	void deregister_state_handler(e_life_cycle_state state, c_life_cycle_state_handler *handler);

	c_network_session_manager *get_session_manager() const
	{
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\life_cycle\\life_cycle_manager.h", 135, m_session_manager!=NULL);
		return m_session_manager;
	}

	void swap_squad_sessions()
	{
		c_network_session *temp = m_active_squad_session;
		m_active_squad_session = m_target_squad_session;
		m_target_squad_session = temp;
	}

	c_network_session *get_active_squad_session() const
	{
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\life_cycle\\life_cycle_manager.h", 139, m_active_squad_session!=NULL);
		return m_active_squad_session;
	}

	c_network_session *get_target_squad_session() const
	{
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\life_cycle\\life_cycle_manager.h", 146, m_target_squad_session!=NULL);
		return m_target_squad_session;
	}

	c_network_observer *get_observer() const
	{
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\life_cycle\\life_cycle_manager.h", 160, m_observer!=NULL);
		return m_observer;
	}

	e_life_cycle_state get_current_state() const
	{
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\life_cycle\\life_cycle_manager.h", 167, m_current_state>=0&&m_current_state<k_life_cycle_state_count);
		return m_current_state;
	}

	bool is_state_change_pending() const
	{
		return m_pending_state_change;
	}

private:
	void set_current_state(e_life_cycle_state state, long entry_data_size, void *entry_data);

	e_life_cycle_state m_current_state;
	c_life_cycle_state_handler *m_handlers[k_life_cycle_state_count];
	c_network_session_manager *m_session_manager;
	c_network_session *m_active_squad_session;
	c_network_session *m_target_squad_session;
	c_network_message_gateway *m_message_gateway;
	c_network_observer *m_observer;
	bool m_state_change_active;
	bool m_update_active;
	bool m_pending_state_change;
	e_life_cycle_state m_pending_state;
	long m_pending_state_change_entry_data_size;
	byte m_pending_state_change_entry_data[k_maximum_state_change_entry_data_size];
};

class c_life_cycle_state_handler
{
public:
	c_life_cycle_state_handler()
	{
	}

	void dispose();
	virtual bool update();
	virtual void enter(c_life_cycle_state_handler *from, long entry_data_size, void *entry_data);
	virtual void exit(c_life_cycle_state_handler *to);
	virtual char const *get_state_string() = 0;

	e_life_cycle_state get_state() const
	{
		return m_state;
	}

protected:
	void initialize(c_life_cycle_state_manager *manager, e_life_cycle_state state, bool requires_squad_session);
	bool is_map_precached(c_network_session *session, dword *out_peer_not_precached_mask);

	c_life_cycle_state_manager *get_manager() const
	{
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\life_cycle\\life_cycle_manager.h", 180, m_manager!=NULL);
		return m_manager;
	}

private:
	e_life_cycle_state m_state;
	c_life_cycle_state_manager *m_manager;
	bool m_requires_squad_session;
	bool m_booted_from_session;
};

#endif // __LIFE_CYCLE_MANAGER_H__
