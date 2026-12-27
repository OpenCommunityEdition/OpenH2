/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "game/game.h"
#include "game/multiplayer_game_hopper.h"
#include "interface/user_interface_automation.h"
#include "main/levels.h"
#include "memory/bitstream.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_configuration.h"
#include "networking/network_connectivity_model.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_session_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/session/network_session.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

enum
{
	k_maximum_qos_reply_block_size = 1020,
	k_advertisement_deletion_retry_interval_msec = 3000,
	k_gateway_advertisement_update_interval_msec = 60000,
	k_matchmaking_session_slot = 4,
	k_gateway_session_slot = 3,
	k_network_matchmaking_status_version = 2
};

/* ---------- macros */

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\logic_matchmaking_advertisement.cpp"

/* ---------- types */

typedef unsigned __int64 qword;

class c_life_cycle_state_handler_matchmaking;

class c_session_advertiser
{
public:
	c_session_advertiser()
	{
	}

	virtual void initialize(c_life_cycle_state_manager *manager, long session_slot);
	virtual void dispose();
	virtual void update();

protected:
	virtual void get_advertisement_attributes(s_advertisement_attributes *attributes) = 0;
	virtual long get_advertisement_update_gaurantee_interval() = 0;
	virtual long get_qos_reply_block(long maximum_reply_size, byte *reply_block) = 0;
	virtual long get_qos_reply_bandwidth_limit() = 0;
	virtual bool should_be_advertising(bool *out_qos_listener_enabled) = 0;

	bool get_connected() const
	{
		return m_connected;
	}

	s_transport_secure_identifier const *get_advertised_id() const
	{
		s_transport_secure_identifier const *result = NULL;

		if (m_advertising)
		{
			result = &m_advertised_game_session.id;
		}

		return result;
	}

	c_life_cycle_state_manager *m_manager;
	bool m_initialized;
	bool m_connected;
	bool m_advertising;
	long m_advertisement_creation_task;
	unsigned long m_last_advertisement_creation_time;
	long m_advertisement_update_task;
	unsigned long m_last_advertisement_update_time;
	long m_advertisement_deletion_task;
	unsigned long m_last_advertisement_deletion_time;
	bool m_qos_listener_active;
	bool m_qos_listener_enabled;
	unsigned long m_last_qos_update_time;
	long m_session_slot;
	bool m_advertisement_needs_deletion;
	s_advertised_game_session m_advertised_game_session;

private:
	void abort_advertisement_creation();
	void abort_advertisement_update();
	void delete_advertisement();
	void create_advertisement();
	void update_advertisement_creation();
	void update_advertisement_update();
	void update_advertisement_deletion();
	void complete_advertisement_deletion();
	void update_advertisement();
	void update_qos_listener(bool enabled);
};

class c_matchmaking_advertiser : public c_session_advertiser
{
public:
	c_matchmaking_advertiser()
	{
	}

	void initialize(c_life_cycle_state_manager *manager, c_life_cycle_state_handler_matchmaking *handler);
	virtual void dispose();

private:
	virtual void get_advertisement_attributes(s_advertisement_attributes *attributes);
	virtual long get_advertisement_update_gaurantee_interval();
	virtual long get_qos_reply_block(long maximum_reply_size, byte *reply_block);
	virtual long get_qos_reply_bandwidth_limit();
	virtual bool should_be_advertising(bool *out_qos_listener_enabled);

	void build_matchmaking_status(s_network_matchmaking_status_data *status_data);

	c_life_cycle_state_handler_matchmaking *m_handler;
};

class c_gateway_advertiser : public c_session_advertiser
{
public:
	c_gateway_advertiser()
	{
	}

	virtual void initialize(c_life_cycle_state_manager *manager);
	virtual void dispose();
	virtual void update();

private:
	virtual void get_advertisement_attributes(s_advertisement_attributes *attributes);
	virtual long get_advertisement_update_gaurantee_interval();
	virtual long get_qos_reply_block(long maximum_reply_size, byte *reply_block);
	virtual long get_qos_reply_bandwidth_limit();
	virtual bool should_be_advertising(bool *out_qos_listener_enabled);

	void update_gateway_id();
};

struct s_logic_matchmaking_advertisement_globals
{
	s_logic_matchmaking_advertisement_globals()
	{
	}

	bool initialized;
	c_matchmaking_advertiser matchmaking_advertiser;
	c_gateway_advertiser gateway_advertiser;
};

/* ---------- globals */

static s_logic_matchmaking_advertisement_globals g_logic_matchmaking_advertisement_globals;

/* ---------- public code */

void logic_matchmaking_advertisement_initialize(
	c_life_cycle_state_manager *manager,
	c_life_cycle_state_handler_matchmaking *handler)
{
	match_assert(THIS_FILE, 188, !g_logic_matchmaking_advertisement_globals.initialized);
	g_logic_matchmaking_advertisement_globals.matchmaking_advertiser.initialize(manager, handler);
	g_logic_matchmaking_advertisement_globals.gateway_advertiser.initialize(manager);
	g_logic_matchmaking_advertisement_globals.initialized = true;
}

void logic_matchmaking_advertisement_dispose()
{
	match_assert(THIS_FILE, 197, g_logic_matchmaking_advertisement_globals.initialized);
	g_logic_matchmaking_advertisement_globals.matchmaking_advertiser.dispose();
	g_logic_matchmaking_advertisement_globals.gateway_advertiser.dispose();
	g_logic_matchmaking_advertisement_globals.initialized = false;
}

void logic_matchmaking_advertisement_update()
{
	match_assert(THIS_FILE, 206, g_logic_matchmaking_advertisement_globals.initialized);
	g_logic_matchmaking_advertisement_globals.matchmaking_advertiser.update();
	g_logic_matchmaking_advertisement_globals.gateway_advertiser.update();
}

void c_session_advertiser::initialize(
	c_life_cycle_state_manager *manager,
	long session_slot)
{
	match_assert(THIS_FILE, 217, !m_initialized);
	match_assert(THIS_FILE, 218, manager!=NULL);

	m_manager = manager;
	m_advertising = false;
	m_advertisement_creation_task = NONE;
	m_last_advertisement_creation_time = 0;
	m_advertisement_update_task = NONE;
	m_last_advertisement_update_time = 0;
	m_advertisement_deletion_task = NONE;
	m_last_advertisement_deletion_time = 0;
	m_session_slot = session_slot;
	m_advertisement_needs_deletion = false;
	m_connected = false;
	m_initialized = true;
}

void c_session_advertiser::dispose()
{
	match_assert(THIS_FILE, 237, m_initialized);
	abort_advertisement_creation();
	abort_advertisement_update();
	m_initialized = false;
}

void c_session_advertiser::abort_advertisement_creation()
{
	if (m_advertisement_creation_task != NONE)
	{
		online_task_dispose(m_advertisement_creation_task);
		m_advertisement_creation_task = NONE;
	}
}

void c_session_advertiser::abort_advertisement_update()
{
	if (m_advertisement_update_task != NONE)
	{
		online_task_dispose(m_advertisement_update_task);
		m_advertisement_update_task = NONE;
	}
}

void c_session_advertiser::delete_advertisement()
{
	if (m_advertising)
	{
		match_assert(THIS_FILE, 270, *((qword *)m_advertised_game_session.id.data)!=0);
		match_assert(THIS_FILE, 271, *((dword *)m_advertised_game_session.key.data)!=0);
		abort_advertisement_update();
		transport_secure_key_discard(m_session_slot);
		m_advertising = false;
	}
}

void c_session_advertiser::create_advertisement()
{
	match_assert(THIS_FILE, 286, get_connected());

	if (m_last_advertisement_creation_time == 0
		|| network_time_since(m_last_advertisement_creation_time) >= g_network_configuration.matchmaking_advertisement.advertisement_creation_retry_interval_msec)
	{
		abort_advertisement_creation();
		abort_advertisement_update();
		delete_advertisement();

		if (!m_advertisement_needs_deletion)
		{
			csmemset(&m_advertised_game_session, 0, sizeof(m_advertised_game_session));
			get_advertisement_attributes(&m_advertised_game_session.attributes);
			m_advertisement_creation_task = online_session_create(&m_advertised_game_session);

			if (m_advertisement_creation_task != NONE)
			{
				NETWORK_EVENT(_network_event_level_message, ("logic:advertiser: initiated advertised session creation"));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:logic: failed to initiate advertised session creation"));
				csmemset(&m_advertised_game_session, 0, sizeof(m_advertised_game_session));
			}

			m_last_advertisement_creation_time = network_time_get();
		}
	}
}

void c_session_advertiser::update_advertisement_creation()
{
	if (m_advertisement_creation_task != NONE)
	{
		match_assert(THIS_FILE, 328, !m_advertising);

		if (online_session_create_complete(m_advertisement_creation_task, &m_advertised_game_session))
		{
			if (*((qword *)m_advertised_game_session.id.data) != 0
				&& *((dword *)m_advertised_game_session.key.data) != 0)
			{
				m_advertising = true;
				m_advertisement_needs_deletion = true;

				if (transport_secure_key_register(
					m_session_slot,
					_transport_platform_xbox,
					true,
					false,
					&m_advertised_game_session.id,
					&m_advertised_game_session.key))
				{
					char address_string[256];
					transport_secure_address_to_string(
						&m_advertised_game_session.host_address,
						address_string,
						sizeof(address_string),
						true,
						true);

					NETWORK_EVENT(_network_event_level_message, (
						"logic:advertiser: created advertised session, slot=%d, id=%s, address=%s",
						m_session_slot,
						transport_secure_identifier_get_string(&m_advertised_game_session.id),
						address_string));

					{
						NETWORK_EVENT(_network_event_level_message, (
							"logic:advertiser: hopper=%d, open=%d, used=%d, needed=%d, skill max/min/avg=%d/%d/%d, join mask=%04x",
							m_advertised_game_session.attributes.title_attributes.hopper,
							m_advertised_game_session.attributes.public_open,
							m_advertised_game_session.attributes.public_filled,
							m_advertised_game_session.attributes.title_attributes.players_needed,
							m_advertised_game_session.attributes.title_attributes.maximum_skill_level,
							m_advertised_game_session.attributes.title_attributes.minimum_skill_level,
							m_advertised_game_session.attributes.title_attributes.average_skill_level,
							m_advertised_game_session.attributes.title_attributes.can_join_mask));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("logic:advertiser: failed to register key for advertised session"));
					m_advertising = false;
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("logic:advertiser: failed to create valid advertised session"));
			}

			abort_advertisement_creation();
		}
	}
}

void c_session_advertiser::update_advertisement_update()
{
	if (m_advertisement_update_task != NONE)
	{
		match_assert(THIS_FILE, 396, m_advertising);

		bool succeeded;
		if (online_session_update_complete(m_advertisement_update_task, &succeeded))
		{
			if (!succeeded)
			{
				delete_advertisement();
			}
			else
			{
				char address_string[256];
				transport_secure_address_to_string(
					&m_advertised_game_session.host_address,
					address_string,
					sizeof(address_string),
					true,
					true);

				NETWORK_EVENT(_network_event_level_message, (
					"logic:advertiser: updated advertised session, slot=%d, id=%s, address=%s",
					m_session_slot,
					transport_secure_identifier_get_string(&m_advertised_game_session.id),
					address_string));

				{
					NETWORK_EVENT(_network_event_level_message, (
						"logic:advertiser: hopper=%d, open=%d, used=%d, needed=%d, skill max/min/avg=%d/%d/%d, join mask=%04x",
						m_advertised_game_session.attributes.title_attributes.hopper,
						m_advertised_game_session.attributes.public_open,
						m_advertised_game_session.attributes.public_filled,
						m_advertised_game_session.attributes.title_attributes.players_needed,
						m_advertised_game_session.attributes.title_attributes.maximum_skill_level,
						m_advertised_game_session.attributes.title_attributes.minimum_skill_level,
						m_advertised_game_session.attributes.title_attributes.average_skill_level,
						m_advertised_game_session.attributes.title_attributes.can_join_mask));
				}
			}

			abort_advertisement_update();
		}
	}
}

void c_session_advertiser::update_advertisement_deletion()
{
	if (m_advertisement_deletion_task != NONE)
	{
		bool delete_complete = false;
		e_online_task_status task_status = online_task_get_status(m_advertisement_deletion_task);

		switch (task_status)
		{
		case _online_task_in_progress:
		case _online_task_partial_results_available:
			break;

		case _online_task_complete_success:
			delete_complete = true;
			online_task_dispose(m_advertisement_deletion_task);
			m_advertisement_deletion_task = NONE;
			break;

		case _online_task_complete_failure:
			if (online_session_dispose_has_genuine_failure(m_advertisement_deletion_task))
			{
			}
			else
			{
				delete_complete = true;
			}
			online_task_dispose(m_advertisement_deletion_task);
			m_advertisement_deletion_task = NONE;
			break;

		case _online_task_inactive:
			NETWORK_EVENT(_network_event_level_error, ("logic:advertiser: update_advertisement_deletion() unexpected task not running"));
			online_task_dispose(m_advertisement_deletion_task);
			m_advertisement_deletion_task = NONE;
			break;

		case _online_task_invalid:
			NETWORK_EVENT(_network_event_level_warning, ("logic:advertiser: update_advertisement_deletion() unexpected task invalid"));
			m_advertisement_deletion_task = NONE;
			break;

		default:
			NETWORK_EVENT(_network_event_level_error, ("logic:advertiser: update_advertisement_deletion() unexpected task status %d", task_status));
			m_advertisement_deletion_task = NONE;
			break;
		}

		if (delete_complete)
		{
			complete_advertisement_deletion();
		}
	}

	if (!m_advertising
		&& m_advertisement_needs_deletion
		&& m_advertisement_deletion_task == NONE
		&& get_connected())
	{
		long const retry_interval = k_advertisement_deletion_retry_interval_msec;
		if (m_last_advertisement_deletion_time == 0
			|| network_time_since(m_last_advertisement_deletion_time) >= retry_interval)
		{
			bool session_missing;
			m_advertisement_deletion_task = online_session_dispose(&m_advertised_game_session, &session_missing);

			if (session_missing)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"logic:advertiser: tried to initiate advertised session deletion [%s] but session no longer exists",
					transport_secure_identifier_get_string(&m_advertised_game_session.id)));
				complete_advertisement_deletion();
			}
			else if (m_advertisement_deletion_task != NONE)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"logic:advertiser: initiated advertised session deletion [%s]",
					transport_secure_identifier_get_string(&m_advertised_game_session.id)));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("logic:advertiser: failed to initiate advertised session deletion"));
			}

			m_last_advertisement_deletion_time = network_time_get();
		}
	}
}

void c_session_advertiser::complete_advertisement_deletion()
{
	match_assert(THIS_FILE, 544, m_advertisement_deletion_task==NONE);

	NETWORK_EVENT(_network_event_level_message, (
		"logic:advertiser: deleted advertised session, slot=%d, id=%s",
		m_session_slot,
		transport_secure_identifier_get_string(&m_advertised_game_session.id)));

	csmemset(&m_advertised_game_session, 0, sizeof(m_advertised_game_session));
	m_advertisement_needs_deletion = false;
}

void c_session_advertiser::update()
{
	m_connected = online_connection_established();
	bool qos_listener_enabled;
	bool saved_should_be_advertising = should_be_advertising(&qos_listener_enabled);

	match_assert(THIS_FILE, 563, m_initialized);

	if (!m_advertising
		&& m_advertisement_creation_task == NONE
		&& saved_should_be_advertising)
	{
		create_advertisement();
	}

	update_advertisement_creation();
	update_advertisement_update();
	update_advertisement_deletion();

	if (m_advertising && !saved_should_be_advertising)
	{
		delete_advertisement();
		match_assert(THIS_FILE, 582, !m_advertising);
	}

	if (m_advertising && m_advertisement_update_task == NONE)
	{
		match_assert(THIS_FILE, 588, saved_should_be_advertising);
		update_advertisement();
	}

	update_qos_listener(qos_listener_enabled);
}

void c_session_advertiser::update_advertisement()
{
	bool should_update = false;

	match_assert(THIS_FILE, 605, m_advertising);
	match_assert(THIS_FILE, 606, m_advertisement_update_task==NONE);
	match_assert(THIS_FILE, 607, should_be_advertising(NULL));

	s_advertisement_attributes attributes;
	get_advertisement_attributes(&attributes);

	if (m_last_advertisement_update_time == 0)
	{
		should_update = true;
	}

	if (!should_update
		&& (attributes.title_attributes.can_join_mask != m_advertised_game_session.attributes.title_attributes.can_join_mask
			|| attributes.title_attributes.minimum_skill_level != m_advertised_game_session.attributes.title_attributes.minimum_skill_level
			|| attributes.title_attributes.maximum_skill_level != m_advertised_game_session.attributes.title_attributes.maximum_skill_level))
	{
		should_update = true;
	}

	if (network_time_since(m_last_advertisement_update_time) >= get_advertisement_update_gaurantee_interval()
		&& csmemcmp(&m_advertised_game_session.attributes, &attributes, sizeof(s_advertisement_attributes)) != 0)
	{
		should_update = true;
	}

	if (should_update)
	{
		csmemcpy(&m_advertised_game_session.attributes, &attributes, sizeof(s_advertisement_attributes));
		m_advertisement_update_task = online_session_update(&m_advertised_game_session);
		m_last_advertisement_update_time = network_time_get();
	}
}

void c_session_advertiser::update_qos_listener(bool enabled)
{
	if (m_qos_listener_active && !m_advertising)
	{
		transport_qos_listener_terminate(&m_advertised_game_session.id);
		m_qos_listener_active = false;
		NETWORK_EVENT(_network_event_level_status, ("logic:advertiser: terminating listener (slot=%d)", m_session_slot));
	}

	if (m_advertising)
	{
		match_assert(THIS_FILE, 664, should_be_advertising(NULL));

		if (!m_qos_listener_active)
		{
			m_last_qos_update_time = 0;
			if (transport_qos_listener_initiate(&m_advertised_game_session.id))
			{
				transport_qos_listener_set_reply_block(&m_advertised_game_session.id, true, 0, NULL);
				m_qos_listener_active = true;
				m_qos_listener_enabled = true;
				NETWORK_EVENT(_network_event_level_status, ("logic:advertiser: listener initiated and enabled(slot=%d)", m_session_slot));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("logic:advertiser: unable to initiate listener (slot=%d)", m_session_slot));
			}
		}

		if (m_qos_listener_active
			&& (m_last_qos_update_time == 0
				|| m_qos_listener_enabled != enabled
				|| network_time_since(m_last_qos_update_time) >= g_network_configuration.matchmaking_advertisement.qos_listener_update_interval_msec))
		{
			byte reply_block[k_maximum_qos_reply_block_size];
			long reply_size = get_qos_reply_block(sizeof(reply_block), reply_block);
			if (enabled)
			{
				transport_qos_listener_set_reply_block(&m_advertised_game_session.id, true, reply_size, reply_block);
				transport_qos_listener_set_bandwidth_limit(&m_advertised_game_session.id, true, get_qos_reply_bandwidth_limit());
			}
			else
			{
				transport_qos_listener_set_reply_block(&m_advertised_game_session.id, false, 0, NULL);
				transport_qos_listener_set_bandwidth_limit(&m_advertised_game_session.id, false,
					g_network_configuration.matchmaking_advertisement.qos_disabled_reply_bandwidth_bps);
			}
			NETWORK_EVENT(_network_event_level_status, ("logic:advertiser: listener updated and %s (slot=%d)", enabled ? "enabled" : "disabled", m_session_slot));
			m_qos_listener_enabled = enabled;
			m_last_qos_update_time = network_time_get();
		}
	}
}

void c_matchmaking_advertiser::initialize(
	c_life_cycle_state_manager *manager,
	c_life_cycle_state_handler_matchmaking *handler)
{
	c_session_advertiser::initialize(manager, k_matchmaking_session_slot);
	m_handler = handler;
}

void c_matchmaking_advertiser::dispose()
{
	c_session_advertiser::dispose();
}

long c_matchmaking_advertiser::get_advertisement_update_gaurantee_interval()
{
	return g_network_configuration.matchmaking_advertisement.matchmaking_advertisement_update_interval_msec;
}

bool c_matchmaking_advertiser::should_be_advertising(bool *out_qos_listener_enabled)
{
	bool result = false;
	bool qos_listener_enabled = false;

	if (get_connected())
	{
		e_life_cycle_state state = m_manager->get_current_state();
		if (state == _life_cycle_state_matchmaking ||
			state == _life_cycle_state_start_match ||
			state == _life_cycle_state_in_match)
		{
			c_network_session *squad_session = m_manager->get_active_squad_session();
			if (squad_session->is_host() &&
				(squad_session->session_mode() == _network_session_mode_matchmaking_gathering ||
				 squad_session->session_mode() == _network_session_mode_matchmaking_ready ||
				 squad_session->session_mode() == _network_session_mode_matchmaking_disbanding))
			{
				c_network_session *group_session = m_manager->get_group_session();
				if (group_session->is_host())
				{
					e_network_game_hopper hopper = group_session->get_hopper();
					c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(hopper);
					if (hopper != _network_game_hopper_none &&
						hopper_configuration != NULL &&
						group_session->get_maximum_player_count() <= hopper_configuration->get_maximum_player_count())
					{
						result = true;
						if (squad_session->session_mode() == _network_session_mode_matchmaking_gathering &&
							group_session->get_player_space_available() > 0)
						{
							qos_listener_enabled = true;
						}
					}
				}
			}
		}
	}

	if (out_qos_listener_enabled != NULL)
	{
		*out_qos_listener_enabled = qos_listener_enabled;
	}

	return result;
}

void c_matchmaking_advertiser::get_advertisement_attributes(
	s_advertisement_attributes *attributes)
{
	c_network_session *group_session = m_manager->get_group_session();
	e_network_game_hopper hopper = group_session->get_hopper();

	match_assert(THIS_FILE, 801, hopper!=_network_game_hopper_none);
	match_assert(THIS_FILE, 803, should_be_advertising(NULL));

	s_network_matchmaking_status_data matchmaking_status;
	build_matchmaking_status(&matchmaking_status);

	csmemset(attributes, 0, sizeof(s_advertisement_attributes));
	attributes->private_open = 0;
	attributes->public_open = matchmaking_status.player_space_available;
	attributes->private_filled = matchmaking_status.player_space_reserved;
	attributes->public_filled = matchmaking_status.player_space_in_use;
	attributes->title_attributes.hopper = matchmaking_status.hopper;
	attributes->title_attributes.can_join_mask = matchmaking_status.squad_can_join_mask;
	attributes->title_attributes.players_needed = matchmaking_status.player_space_needed;
	attributes->title_attributes.average_skill_level = matchmaking_status.average_skill_level;
	attributes->title_attributes.maximum_skill_level = matchmaking_status.maximum_skill_level;
	attributes->title_attributes.minimum_skill_level = matchmaking_status.adjusted_minimum_skill_level;
	attributes->title_attributes.elapsed_time = matchmaking_status.creation_time;
}

long c_matchmaking_advertiser::get_qos_reply_bandwidth_limit()
{
	return g_network_configuration.matchmaking_advertisement.matchmaking_qos_reply_bandwidth_bps;
}

long c_matchmaking_advertiser::get_qos_reply_block(
	long maximum_reply_size,
	byte *reply_block)
{
	c_bitstream reply_bitstream(reply_block, maximum_reply_size);
	long qos_data_size = 0;
	s_network_matchmaking_status_data matchmaking_status;

	build_matchmaking_status(&matchmaking_status);
	reply_bitstream.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
	matchmaking_status_encode(&reply_bitstream, &matchmaking_status);

	if (!reply_bitstream.overflowed())
	{
		qos_data_size = (reply_bitstream.get_space_used_in_bits() + 7) / 8;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: overflow occured encoding matchmaking status"));
	}

	reply_bitstream.finish_writing(NULL);

	if (qos_data_size > 0 && reply_bitstream.begin_consistency_check())
	{
		s_network_matchmaking_status_data decoded_matchmaking_status;
		csmemset(&decoded_matchmaking_status, 0, sizeof(decoded_matchmaking_status));
		bool decode_success = matchmaking_status_decode(&reply_bitstream, &decoded_matchmaking_status);
		match_assert(THIS_FILE, 862, decode_success);
		match_display_assert(
			THIS_FILE,
			863,
			csmemcmp(&matchmaking_status, &decoded_matchmaking_status, sizeof(matchmaking_status)) == 0,
			"memcmp(&matchmaking_status, &decoded_matchmaking_status, sizeof(matchmaking_status))==0",
			true);
	}

	/* switched off in the original */
	if (false)
	{
		s_transport_unique_identifier host_identifier;
		transport_secure_address_extract_identifier(&matchmaking_status.host_address, &host_identifier);

		NETWORK_EVENT(_network_event_level_verbose, (
			"logic:matchmaking: qos configured, id %02X %02X %02X %02X %02X %02X %02X %02X",
			matchmaking_status.session_id.data[0],
			matchmaking_status.session_id.data[1],
			matchmaking_status.session_id.data[2],
			matchmaking_status.session_id.data[3],
			matchmaking_status.session_id.data[4],
			matchmaking_status.session_id.data[5],
			matchmaking_status.session_id.data[6],
			matchmaking_status.session_id.data[7]));

		{
			NETWORK_EVENT(_network_event_level_verbose, (
				"logic:matchmaking: qos configured, key %02X %02X %02X %02X %02X %02X %02X %02X, %02X %02X %02X %02X %02X %02X %02X %02X",
				matchmaking_status.session_key.data[0],
				matchmaking_status.session_key.data[1],
				matchmaking_status.session_key.data[2],
				matchmaking_status.session_key.data[3],
				matchmaking_status.session_key.data[4],
				matchmaking_status.session_key.data[5],
				matchmaking_status.session_key.data[6],
				matchmaking_status.session_key.data[7],
				matchmaking_status.session_key.data[8],
				matchmaking_status.session_key.data[9],
				matchmaking_status.session_key.data[10],
				matchmaking_status.session_key.data[11],
				matchmaking_status.session_key.data[12],
				matchmaking_status.session_key.data[13],
				matchmaking_status.session_key.data[14],
				matchmaking_status.session_key.data[15]));
		}

		NETWORK_EVENT(_network_event_level_verbose, (
			"logic:matchmaking: qos configured, host-address %02X %02X %02X %02X %02X %02X",
			host_identifier.data[0],
			host_identifier.data[1],
			host_identifier.data[2],
			host_identifier.data[3],
			host_identifier.data[4],
			host_identifier.data[5]));
	}

	return qos_data_size;
}

void c_matchmaking_advertiser::build_matchmaking_status(
	s_network_matchmaking_status_data *status_data)
{
	c_network_session *group_session = m_manager->get_group_session();
	long host_peer_index;
	s_network_session_membership const *session_membership = group_session->get_session_membership(NULL, &host_peer_index);
	e_network_game_hopper hopper = group_session->get_hopper();
	c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(hopper);

	match_assert(THIS_FILE, 897, should_be_advertising(NULL));
	match_assert(THIS_FILE, 898, session_membership!=NULL);
	match_assert(THIS_FILE, 901, hopper!=_network_game_hopper_none);
	match_assert(THIS_FILE, 902, hopper_configuration!=NULL);
	match_assert(THIS_FILE, 903, group_session->get_maximum_player_count()<=hopper_configuration->get_maximum_player_count());

	csmemset(status_data, 0, sizeof(s_network_matchmaking_status_data));
	status_data->protocol = k_network_matchmaking_status_version;
	status_data->platform = _transport_platform_xbox;

	network_get_build_identifiers(
		&status_data->executable_type,
		&status_data->executable_version,
		&status_data->compatible_version);
	status_data->language = group_session->get_language();

	match_assert(THIS_FILE, 916, host_peer_index>=0 && host_peer_index<session_membership->peer_count);

	group_session->get_secure_key(&status_data->session_id, &status_data->session_key, NULL, NULL);
	status_data->host_address = session_membership->peers[host_peer_index].secure_address;
	status_data->hopper = hopper;
	status_data->creation_time = system_seconds() - group_session->get_creation_time();
	status_data->region = network_connectivity_model_get_local_region();
	status_data->connection = network_connectivity_model_get_local_connection();

	s_network_squad_composition squad_composition;
	if (matchmaking_calculate_group_session_squad_composition(group_session, &squad_composition))
	{
		matchmaking_calculate_best_possible_host(
			host_peer_index,
			session_membership,
			NULL,
			&status_data->best_host_estimated_downstream_bandwidth,
			&status_data->best_host_estimated_upstream_bandwidth,
			NULL);

		status_data->player_space_in_use = squad_composition.player_count;
		status_data->player_space_available = group_session->get_maximum_player_count() - squad_composition.player_count;
		status_data->average_skill_level = squad_composition.average_player_skill_level;
		status_data->maximum_skill_level = squad_composition.maximum_player_skill_level;
		status_data->minimum_skill_level = squad_composition.minimum_player_skill_level;
		status_data->squad_can_join_mask = squad_composition.squad_can_join_mask;
		status_data->squad_needed_mask = squad_composition.squad_needed_mask;

		if (status_data->minimum_skill_level != NONE)
		{
			status_data->adjusted_minimum_skill_level = MAX(
				status_data->minimum_skill_level,
				hopper_configuration->get_minimum_match_skill_level(status_data->maximum_skill_level));
		}
		else
		{
			status_data->adjusted_minimum_skill_level = NONE;
		}

		status_data->player_space_needed = status_data->player_space_available;
		status_data->clan_count = 0;

		if (hopper_configuration->is_clan_based())
		{
			status_data->clan_count = squad_composition.squad_count;
			for (long squad_index = 0; squad_index < squad_composition.squad_count; squad_index++)
			{
				match_assert(THIS_FILE, 965, clan_identifier_is_valid(&squad_composition.squad_clan_identifiers[squad_index]));
				status_data->clan_identifiers[squad_index] = squad_composition.squad_clan_identifiers[squad_index];
			}
		}
	}

	match_assert(THIS_FILE, 972, matchmaking_status_verify(status_data));
}

void c_gateway_advertiser::initialize(
	c_life_cycle_state_manager *manager)
{
	c_session_advertiser::initialize(manager, k_gateway_session_slot);
}

void c_gateway_advertiser::dispose()
{
	c_session_advertiser::dispose();
}

long c_gateway_advertiser::get_advertisement_update_gaurantee_interval()
{
	return k_gateway_advertisement_update_interval_msec;
}

void c_gateway_advertiser::update()
{
	c_session_advertiser::update();
	update_gateway_id();
}

void c_gateway_advertiser::update_gateway_id()
{
	if (should_be_advertising(NULL))
	{
		c_network_session *squad_session = m_manager->get_active_squad_session();
		s_transport_secure_identifier const *gateway_id = squad_session->get_gateway_session();
		s_transport_secure_identifier const *advertised_session_id = get_advertised_id();

		if (advertised_session_id != gateway_id
			&& (advertised_session_id == NULL
				|| gateway_id == NULL
				|| csmemcmp(advertised_session_id, gateway_id, sizeof(s_transport_secure_identifier)) != 0))
		{
			NETWORK_EVENT(_network_event_level_message, (
				"logic:advertiser: set gateway session [%s] -> [%s]",
				gateway_id == NULL ? "none" : transport_secure_identifier_get_string(gateway_id),
				advertised_session_id == NULL ? "none" : transport_secure_identifier_get_string(advertised_session_id)));

			squad_session->host_parameters_set_gateway_session(advertised_session_id);
		}
	}
}

bool c_gateway_advertiser::should_be_advertising(bool *out_qos_listener_enabled)
{
	bool result = false;

	if (get_connected()
		&& m_manager->get_current_state() != _life_cycle_state_none)
	{
		c_network_session *squad_session = m_manager->get_active_squad_session();
		if (squad_session->is_host()
			&& squad_session->session_class() != _network_session_class_offline)
		{
			result = true;
		}
	}

	if (out_qos_listener_enabled != NULL)
	{
		*out_qos_listener_enabled = true;
	}

	return result;
}

void c_gateway_advertiser::get_advertisement_attributes(
	s_advertisement_attributes *attributes)
{
	c_network_session *squad_session = m_manager->get_active_squad_session();
	s_network_session_membership const *session_membership = squad_session->get_session_membership(NULL, NULL);

	match_assert(THIS_FILE, 1060, should_be_advertising(NULL));
	match_assert(THIS_FILE, 1061, session_membership!=NULL);
	match_assert(THIS_FILE, 1062, session_membership->leader_peer_index>=0 && session_membership->leader_peer_index<session_membership->peer_count);

	csmemset(attributes, 0, sizeof(s_advertisement_attributes));

	/* the map and the game are looked up but not advertised */
	e_campaign_id campaign;
	e_map_id map;
	long game_mode;
	{
		char const *map_name;
		if (!squad_session->get_map(&campaign, &map, &map_name))
		{
			map = _map_id_first;
		}
	}

	{
		s_game_variant const *variant = squad_session->get_game_variant();
		if (variant != NULL)
		{
			game_mode = variant->game_engine_index;
		}
		else
		{
			game_mode = _game_engine_type_slayer;
		}
	}

	attributes->private_open = 0;
	attributes->private_filled = 0;
	attributes->public_open = 0;
	attributes->public_filled = 0;
	attributes->title_attributes.hopper = NONE;
	attributes->title_attributes.average_skill_level = NONE;
	attributes->title_attributes.players_needed = squad_session->get_maximum_player_count() - session_membership->player_count;
	attributes->title_attributes.can_join_mask = (1 << attributes->title_attributes.players_needed) - 1;
	attributes->title_attributes.minimum_skill_level = NONE;
	attributes->title_attributes.maximum_skill_level = NONE;
	attributes->title_attributes.elapsed_time = 0;

	if (user_interface_get_automation_mode() == _automation_mode_matchmaking)
	{
		attributes->public_open = squad_session->get_maximum_player_count() - session_membership->player_count;
		attributes->public_filled = session_membership->player_count;
		attributes->title_attributes.can_join_mask = (1 << attributes->title_attributes.players_needed) - 1;
	}
}

long c_gateway_advertiser::get_qos_reply_bandwidth_limit()
{
	long limit = g_network_configuration.matchmaking_advertisement.gateway_out_of_game_qos_reply_bandwidth_bps;

	match_assert(THIS_FILE, 1123, should_be_advertising(NULL));

	if (m_manager->get_current_state() == _life_cycle_state_in_game
		|| m_manager->get_current_state() == _life_cycle_state_in_match)
	{
		limit = g_network_configuration.matchmaking_advertisement.gateway_in_game_qos_reply_bandwidth_bps;
	}

	return limit;
}

long c_gateway_advertiser::get_qos_reply_block(
	long maximum_reply_size,
	byte *reply_block)
{
	long reply_size = 0;
	s_network_squad_status_data game_status;

	if (network_squad_session_build_status(&game_status))
	{
		c_bitstream bitstream(reply_block, maximum_reply_size);

		bitstream.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
		squad_status_encode(&bitstream, &game_status);

		if (!bitstream.overflowed())
		{
			reply_size = (bitstream.get_space_used_in_bits() + 7) / 8;
			bitstream.finish_writing(NULL);

			if (reply_size > 0 && bitstream.begin_consistency_check())
			{
				s_network_squad_status_data decoded_game_status;
				csmemset(&decoded_game_status, 0, sizeof(decoded_game_status));
				bool decode_success = squad_status_decode(&bitstream, &decoded_game_status);
				match_assert(THIS_FILE, 1162, decode_success);
				match_display_assert(
					THIS_FILE,
					1163,
					csmemcmp(&game_status, &decoded_game_status, sizeof(game_status)) == 0,
					"memcmp(&game_status, &decoded_game_status, sizeof(game_status))==0",
					true);
			}

			/* switched off in the original */
			if (false)
			{
				s_transport_unique_identifier host_identifier;
				transport_secure_address_extract_identifier(&game_status.host_address, &host_identifier);

				NETWORK_EVENT(_network_event_level_verbose, (
					"logic:matchmaking: qos configured, id %02X %02X %02X %02X %02X %02X %02X %02X",
					game_status.session_id.data[0],
					game_status.session_id.data[1],
					game_status.session_id.data[2],
					game_status.session_id.data[3],
					game_status.session_id.data[4],
					game_status.session_id.data[5],
					game_status.session_id.data[6],
					game_status.session_id.data[7]));

				{
					NETWORK_EVENT(_network_event_level_verbose, (
						"logic:matchmaking: qos configured, key %02X %02X %02X %02X %02X %02X %02X %02X, %02X %02X %02X %02X %02X %02X %02X %02X",
						game_status.session_key.data[0],
						game_status.session_key.data[1],
						game_status.session_key.data[2],
						game_status.session_key.data[3],
						game_status.session_key.data[4],
						game_status.session_key.data[5],
						game_status.session_key.data[6],
						game_status.session_key.data[7],
						game_status.session_key.data[8],
						game_status.session_key.data[9],
						game_status.session_key.data[10],
						game_status.session_key.data[11],
						game_status.session_key.data[12],
						game_status.session_key.data[13],
						game_status.session_key.data[14],
						game_status.session_key.data[15]));
				}

				NETWORK_EVENT(_network_event_level_verbose, (
					"logic:matchmaking: qos configured, host-address %02X %02X %02X %02X %02X %02X",
					host_identifier.data[0],
					host_identifier.data[1],
					host_identifier.data[2],
					host_identifier.data[3],
					host_identifier.data[4],
					host_identifier.data[5]));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("logic:session: overflow occured encoding squad status"));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("logic: matchmaking: failed to build game status when updating qos reply block"));
	}

	return reply_size;
}
